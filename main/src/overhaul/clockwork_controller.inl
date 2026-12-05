// Clockwork movement policy for the existing twelve-point XPBD body.
// Included by armed_control.cpp to share the established native build lists.
// The old controller and its parity shim remain independently selectable.
// Source: pb2_body.cpp Body::pose, Body::turn, Body::control, Body::integrate.
namespace overhaul {

void Body::drive_clockwork(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &in) {
	auto &a = *armed;
	auto &t = a.tuning;
	const bool has_gravity = gravity.length() > 1e-6;
	const Vec up = has_gravity ? gravity.unit() * -1 : Vec{0, -1};
	const Vec right = up.perp(), down = up * -1;
	const double fraction = dt * 30.0;
	const double move = std::clamp(in.move, -1.0, 1.0);
	const Vec hip = points[Hip].p, chest = points[Chest].p;
	const Vec spine = (chest - hip).unit();
	const double upright = spine.dot(up);
	if (!a.clockwork_initialized) {
		a.clockwork_initialized = true;
		a.clockwork_carry_used = a.clockwork_carry_active = false;
		a.clockwork_recovery_age = a.clockwork_jump_lock = a.clockwork_head_impact = 0;
		a.clockwork_sit = 0;
		a.clockwork_takeoff_remaining = 0;
		a.recovering = false;
		a.has_relax_pose = false;
		a.has_target = false;
		a.phase = ArmedPhase::Air;
		phase = 0;
	}
	// No shadow simulation or after-the-fact position/velocity correction.
	a.clockwork_plains_mode = false;
	a.clockwork_root_active = false;
	a.wall = -1;
	a.hand_contact = a.foot_contact = false;
	a.clockwork_command_delta = {};
	a.clockwork_limb_delta = {};
	const Vec cursor_delta = in.cursor - chest;
	if (cursor_delta.length() > 1) a.aim = cursor_delta.unit();
	if (!in.relax && !a.recovering && std::abs((in.cursor - hip).dot(right)) > 1)
		a.facing = (in.cursor - hip).dot(right) > 0 ? 1 : -1;
	const bool loaded = has_gravity && facts.load_normal.dot(up) > .45;
	a.since_load = loaded ? 0 : a.since_load + dt;
	bool head_loaded = false;
	for (int id : {Neck, Head}) head_loaded |= has_gravity && touching(hits[id], up);
	for (int j = 0; j < 2; ++j) {
		a.boot_age[j] = has_gravity && touching(hits[definition.feet[j]], up) ? 0 : a.boot_age[j] + dt;
	}
	const bool foot_support = has_gravity && facts.supported;
	a.boot_ready = foot_support && a.boot_age[0] < .065 && a.boot_age[1] < .065 &&
		upright > .72 && !head_loaded;
	if (in.relax || a.clockwork_head_impact > 90 ||
			(loaded && (head_loaded || upright < .45))) {
		a.recovering = true;
		a.clockwork_recovery_age = 0;
	}
	if (!in.relax && a.recovering && a.boot_ready && facts.velocity.dot(up) < 45) {
		a.recovering = false;
		a.land_time = .075;
	}
	if (!in.relax && a.recovering && loaded && !head_loaded &&
			points[Hip].v.length() < 240) {
		a.clockwork_recovery_age += dt;
	}
	a.land_time = std::max(0.0, a.land_time - dt);
	a.clockwork_jump_lock = std::max(0.0, a.clockwork_jump_lock - dt);
	bool standing = !in.relax && !a.recovering && foot_support && upright > .55 &&
		facts.velocity.dot(up) < 45;
	const bool active = !in.relax && !a.recovering;
	if (!t.clockwork_low_carry) a.clockwork_carry_active = false;
	if (standing) {
		a.clockwork_carry_used = a.clockwork_carry_active = false;
		a.self_boost_charge = std::min(1.0, a.self_boost_charge + 12 * dt);
	}

	// Legacy Low integration advances relaxed atoms by 1.25 times their
	// native velocity. Map that change of travel speed to real velocities
	// once per supported flight, not once per X press and not every tick.
	// This is an explicit, optional compatibility assist, NOT established
	// original-Flash self-boost parity. The solver subsequently owns momentum.
	if (in.relax && has_gravity && t.clockwork_low_carry &&
			!a.clockwork_carry_used && !loaded && facts.contacts == 0) {
		for (auto &p : points) if (p.inverse_mass > 0) p.v = p.v * 1.25;
		a.clockwork_command_delta += facts.velocity * .25;
		a.clockwork_carry_used = a.clockwork_carry_active = true;
		++a.clockwork_carry_events;
	}

	// Source Clockwork ground law in 30 Hz native units, evaluated on the
	// actual body's velocity. The normal solver resolves traction/contact.
	a.clockwork_sit = in.crouch
		? std::min(1.0, a.clockwork_sit + .5 / 14 * 5 * fraction)
		: std::max(0.0, a.clockwork_sit - .3 * fraction);
	const Vec tangent = standing && facts.support_normal.length() > .5
		? facts.support_normal.perp() : right;
	const double along = facts.velocity.dot(tangent) / 30;
	const double gain = clockwork_ground_gain(fraction);
	Vec locomotion{};
	bool launched = false;
	if (standing) {
		const double after_brake = clockwork_ground_brake(along, fraction);
		double requested = after_brake + move * (2 - a.clockwork_sit * .75) * 1.5 * gain *
			(t.run_acceleration / 1600);
		if (in.jump && a.clockwork_jump_lock <= 0) {
			requested = clockwork_ground_brake(along, 1 - std::min(1.0, fraction));
			if (requested * move > 0 && std::abs(requested) > .3) requested += move;
			requested += move * (2 - a.clockwork_sit * .75) * 1.5 * (t.run_acceleration / 1600);
			locomotion += up * std::max(0.0, t.jump_speed - facts.velocity.dot(up));
			a.clockwork_jump_lock = 1.0 / 30.0;
			standing = false;
			launched = true;
		}
		locomotion += tangent * ((requested - along) * 30);
	} else if (active && facts.velocity.dot(right) * move < 90) {
		locomotion += right * (move * .4 * fraction * 30 * (t.air_acceleration / 145));
	}
	impulse(locomotion);
	a.clockwork_command_delta += locomotion;
	a.move_authority = active ? 1 : 0;
	a.spin_authority = 0;
	a.phase = in.relax ? ArmedPhase::Relax : a.recovering ? ArmedPhase::Prepare :
		standing ? (a.land_time > 0 ? ArmedPhase::Land : ArmedPhase::Ground) : ArmedPhase::Air;
	jump_held = in.jump;

	// Procedural Clockwork targets, generated from motion and contact rather
	// than a frozen X-entry pose. Hip is the reference, not another body.
	HumanoidPose pose{}, delta{};
	std::array<double, 12> strengths{};
	for (size_t i = 0; i < pose.size(); ++i) pose[i] = points[i].p;
	const auto &rest = definition.points;
	auto length = [&](int i, int j) { return (rest[i].rest - rest[j].rest).length(); };
	const Vec ref_velocity = facts.velocity + a.clockwork_command_delta;
	const double vx = ref_velocity.dot(right) / 30, vy = ref_velocity.dot(down) / 30;
	const bool brace_recovery = a.recovering && !in.relax && loaded && !head_loaded &&
		a.clockwork_recovery_age > .10;
	const double recovery_strength = brace_recovery
		? std::min(.45, .16 + a.clockwork_recovery_age * .35) : 0;
	const bool pose_body = active || brace_recovery;
	if (pose_body) {
		const double body_gain = active ? 1 : recovery_strength;
		Vec base = hip + down * 32;
		if (standing || brace_recovery) {
			// Only actual foot contacts establish the support plane.
			for (int foot : definition.feet) {
				if (!touching(hits[foot], up)) continue;
				const Vec sole = points[foot].p + down * points[foot].radius;
				base += up * (sole - base).dot(up);
				break;
			}
		}
		pose[Hip] = base + up * (32 - 14 * a.clockwork_sit);
		const Vec trunk_axis = (up * (19 - 7 * a.clockwork_sit) +
			right * (vx + std::sin(phase) * .5)).unit();
		pose[Chest] = pose[Hip] + trunk_axis * length(Hip, Chest);
		const Vec neck_axis = (up * 4 + right * (vx * .3)).unit();
		pose[Neck] = pose[Chest] + neck_axis * length(Chest, Neck);
		const Vec head_axis = (up * (9 + a.aim.dot(right) * a.facing * 5) +
			right * (a.aim.dot(down) * a.facing * 5)).unit();
		pose[Head] = pose[Neck] + head_axis * length(Neck, Head);
		strengths[Hip] = .8 * body_gain;
		strengths[Chest] = .7 * body_gain;
		strengths[Neck] = strengths[Head] = .9 * body_gain;
		if (standing) phase -= .2 * (2 - a.clockwork_sit * .75) * move * fraction;
		const double offset = std::sin(phase) * 13, lift = std::cos(phase) * 10 * std::abs(move);
		for (int j = 0; j < 2; ++j) {
			const int foot = definition.feet[j], knee = foot - 1;
			Vec endpoint;
			if (standing) {
				const double sign = j == 0 ? 1 : -1;
				const double stride = a.clockwork_sit > .001
					? sign * (10 + std::sin(phase) * std::abs(move)) * a.facing
					: sign * offset;
				endpoint = base + right * stride + up * (points[foot].radius - sign * lift * (1 - a.clockwork_sit));
			} else if (launched) {
				endpoint = base + right * (-vx + (j == 0 ? -5 : 5));
			} else {
				// Exact source airborne endpoint law, in the gravity frame.
				Vec offset_local = j == 0
					? Vec{vx * 5 * (vy + 5) * .1, 16 + (vy + 5) * 2}
					: Vec{vx * 2 * vy * .1, 21};
				offset_local = limited(offset_local, 31);
				endpoint = base + up * 31 + right * offset_local.x + down * offset_local.y;
			}
			reach(pose, Hip, knee, foot, endpoint, length(Hip, knee), length(knee, foot), -a.facing);
			strengths[knee] = strengths[foot] = (standing ? .6 : .8) * body_gain;
		}
	}

	// The reference aims BOTH hands, even with negative stability. During
	// Relax they follow the live chest rather than an upright skeleton.
	for (int j = 0; j < 2; ++j) {
		const int elbow = definition.arms[j].elbow, hand = definition.arms[j].hand;
		const double u = length(Chest, elbow), l = length(elbow, hand);
		reach(pose, Chest, elbow, hand, pose[Chest] + a.aim * ((j == 0 ? .6 : .98) * (u + l)),
			u, l, a.facing);
		strengths[elbow] = strengths[hand] = 1;
	}
	// Translate TurnBone's nonlinear source response into a single velocity
	// servo. Legacy direct position corrections are NOT additional impulses.
	// The rate is the exponential equivalent of its per-30-Hz position gain.
	// Internal shape drive is mass-balanced; contacts can still redirect COM.
	double mass = 0;
	Vec mean{};
	a.pose_error = 0;
	for (size_t i = 0; i < points.size(); ++i) {
		auto &p = points[i];
		a.target[i] = pose[i];
		if (p.inverse_mass <= 0) continue;
		const double m = 1 / p.inverse_mass;
		mass += m;
		if (strengths[i] <= 0) continue;
		const double strength = strengths[i] > .5 ? 1 : strengths[i];
		const double weight = .5 * strength * strength;
		const double response = -30 * std::log1p(-weight);
		const double velocity_damping = -30 * std::log(.8);
		const Vec error = pose[i] - p.p;
		const Vec anchor_velocity = !pose_body && i >= FreeElbow ? points[Chest].v : ref_velocity;
		const Vec desired = anchor_velocity + error * response;
		const double blend = 1 - std::exp(-dt * (2 * response + velocity_damping));
		delta[i] = limited((desired - p.v) * blend, 9000 * dt);
		mean += delta[i] * m;
		a.pose_error += error.dot(error);
	}
	if (mass > 0) mean = mean * (1 / mass);
	for (size_t i = 0; i < points.size(); ++i)
		if (points[i].inverse_mass > 0) points[i].v += delta[i] - mean;
	a.pose_error = std::sqrt(a.pose_error / points.size());
	a.pose_authority = active ? 1 : recovery_strength;
	authority = a.pose_authority;

	// Negative stability in Clockwork is localized drive, not angular
	// velocity tracking. Preserve its head couple and upper/lower roll,
	// adapting equal-atom delta-v to unequal masses. Aiming has no sweep latch.
	const bool free_motion = !loaded && facts.contacts == 0;
	if ((in.relax || a.recovering) && free_motion) {
		const double native_to_physical = 30 * (a.clockwork_carry_active ? 1.25 : 1);
		const Vec head_delta = a.aim.perp() * (-a.facing * fraction * native_to_physical);
		const double inv_sum = points[Head].inverse_mass + points[Neck].inverse_mass;
		if (inv_sum > 0) {
			const Vec j = head_delta * (2 / inv_sum);
			points[Head].v += j * points[Head].inverse_mass;
			points[Neck].v += j * -points[Neck].inverse_mass;
		}
		a.spin_authority = 1;
		if (in.relax && move != 0) {
			const Vec roll = (hip - chest).unit().perp() * (-move * .25 * fraction * native_to_physical);
			double upper_mass = 0, lower_mass = 0;
			for (int id : {Chest, Neck, Head}) upper_mass += rest[id].mass;
			for (int id : {Hip, FreeKnee, FreeFoot, LeadKnee, LeadFoot}) lower_mass += rest[id].mass;
			for (int id : {Chest, Neck, Head}) points[id].v += roll;
			for (int id : {Hip, FreeKnee, FreeFoot, LeadKnee, LeadFoot}) points[id].v += roll * (-upper_mass / lower_mass);
			// Source BODY horizontal drive is a distinct, intentional COM input.
			const Vec chest_drive = right * (move * .5 * fraction * native_to_physical);
			points[Chest].v += chest_drive;
			if (mass > 0) a.clockwork_limb_delta = chest_drive * (rest[Chest].mass / mass);
		}
	}
	// Clockwork recovery braces against support rather than forcing airborne
	// orientation. The first pass uses slow, contact-gated pose recovery;
	// stronger source bracing impulses can be evaluated separately.
	a.has_target = false;
	(void)terrain;
}
} // namespace overhaul
