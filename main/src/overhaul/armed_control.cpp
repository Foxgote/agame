#include "solver.h"
#include <algorithm>

namespace overhaul {
namespace {
enum PointID { Hip,
	Chest,
	Neck,
	Head,
	FreeKnee,
	FreeFoot,
	LeadKnee,
	LeadFoot,
	FreeElbow,
	FreeHand,
	WeaponElbow,
	WeaponHand };
constexpr double tau = 6.283185307179586;
constexpr double coyote_duration = .12;
double signed_angle(Vec a, Vec b) {
	return std::atan2(a.cross(b), a.dot(b));
}
Vec nearest(const Surface &s, Vec p) {
	const Vec edge = s.b - s.a;
	return s.a + edge * std::clamp((p - s.a).dot(edge) / std::max(1e-9, edge.dot(edge)), 0.0, 1.0);
}
bool touching(const PointContacts &hits, Vec normal, int surface = -1) {
	for (int k = 0; k < hits.count; ++k) {
		const auto &h = hits.contacts[k];
		if ((surface < 0 || h.surface == surface) && h.normal.dot(normal) > .65) {
			return true;
		}
	}
	return false;
}
Vec limited(Vec v, double length) {
	const double n = v.length();
	return n > length ? v * (length / n) : v;
}
// Solve just the selected chain. The passive joint limits and terrain still run after prediction.
void reach(HumanoidPose &p, int base, int mid, int tip, Vec end, double u, double l, double bend) {
	const Vec delta = end - p[base];
	if (delta.length() < 1e-5) {
		return;
	}
	const Vec axis = delta.unit();
	const double d = std::clamp(delta.length(), std::abs(u - l) + .001, u + l - .001);
	const double a = (u * u - l * l + d * d) / (2 * d);
	p[mid] = p[base] + axis * a + axis.perp() * (bend * std::sqrt(std::max(0.0, u * u - a * a)));
	p[tip] = p[base] + axis * d;
}
} // namespace

void Body::enable_armed() {
	armed.emplace();
	for (auto &pose : armed->poses) {
		for (size_t i = 0; i < pose.size(); ++i) {
			pose[i] = definition.points[i].rest;
		}
	}
}

void Body::update_wall(double dt, Vec up, bool standing, bool relaxed, const std::vector<Surface> &terrain) {
	auto &a = *armed;
	const Vec hip = points[definition.hip].p, chest = points[definition.chest].p;
	const double upright = (chest - hip).unit().dot(up);
	// Torso sweep allowance over one tick, limited to a normal arm's reach. Tangent ends also matter.
	const int old_wall = a.wall;
	a.wall = -1;
	a.hand_contact = a.foot_contact = false;
	for (int i = 0; i < int(terrain.size()); ++i) {
		const auto &s = terrain[i];
		if (!s.wall_jump) {
			continue;
		}
		const Vec edge = s.b - s.a, axis = edge.unit();
		Vec n = axis.perp();
		if ((chest - s.a).dot(n) < 0) {
			n = n * -1;
		}
		const Vec torso = (hip + chest) * .5;
		const double distance = (torso - nearest(s, torso)).length();
		if (a.spent_wall == i && distance > 36) {
			a.spent_wall = -1;
		}
		if (up.dot(up) < .5 || relaxed || standing || (a.recovering && !a.post_relax_wall_window) ||
				a.spent_wall == i || a.push_time > 0 || std::abs(n.dot(up)) > .3 || upright < .25) {
			continue;
		}
		const double reach = old_wall == i ? 25 : 15 + std::clamp(-facts.velocity.dot(n) * dt, 0.0, 5.0);
		if (distance > reach || (old_wall != i && facts.velocity.dot(n) > 12)) {
			continue;
		}
		if ((torso - s.a).dot(axis) < 16 || (s.b - torso).dot(axis) < 16) {
			continue;
		}
		a.wall = i;
		a.wall_normal = n;
		a.hand_contact = touching(hits[FreeHand], n, i) && (points[FreeHand].p - nearest(s, points[FreeHand].p)).length() < points[FreeHand].radius + .55;
		a.foot_contact = touching(hits[FreeFoot], n, i) && (points[FreeFoot].p - nearest(s, points[FreeFoot].p)).length() < points[FreeFoot].radius + .55;
		break;
	}
	if (a.wall >= 0) {
		a.wall_time = (a.wall == old_wall ? a.wall_time : 0) + dt;
		if (a.wall_time > a.tuning.brace_duration) {
			a.spent_wall = a.wall;
			a.wall = -1;
		}
	}
}

bool Body::apply_shot_boost(Vec direction, Vec up) {
	if (!armed || up.length() < .5 || facts.supported ||
			facts.velocity.dot(up) <= 0 || direction.length() < 1e-9 || armed->self_boost_charge <= 0) {
		return false;
	}
	auto &a = *armed;
	a.uphill_surface = -1;
	const double kick = .33 * a.self_boost_charge;
	impulse(direction.unit() * (2 * kick * a.tuning.shot_boost_speed));
	a.self_boost_charge = std::max(0.0, a.self_boost_charge - .45 * kick);
	++a.self_boosts;
	return true;
}

// Follow only a walkable continuation of the ramp a boot actually loaded.
// A separate platform across a gap cannot supply a crest jump.
std::optional<Body::CrestFloor> Body::crest_floor(double dt, Vec up, const std::vector<Surface> &terrain) {
	auto &ramp_id = armed->uphill_surface;
	const Vec right = up.perp();
	const double vx = facts.velocity.dot(right);
	const Vec forward = right * (vx < 0 ? -1 : 1);
	for (int foot : definition.feet) {
		const auto &boot = points[foot];
		for (int k = 0; k < hits[foot].count; ++k) {
			const auto &hit = hits[foot].contacts[k];
			if (hit.normal.dot(up) <= .45 || hit.depth <= 1e-8) continue;
			const auto &s = terrain[hit.surface];
			Vec along = (s.b - s.a).unit();
			if (along.dot(forward) < 0) along = along * -1;
			if (along.dot(up) > .04 && along.dot(forward) > .45 &&
					(boot.p - nearest(s, boot.p)).length() <= boot.radius + .15) {
				ramp_id = hit.surface;
			}
		}
	}
	if (ramp_id < 0) return {};
	const auto &ramp = terrain[ramp_id];
	const Vec edge = ramp.b - ramp.a;
	const Vec lip = edge.dot(up) > 0 ? ramp.b : ramp.a;
	const Vec uphill = edge.dot(up) > 0 ? edge : edge * -1;
	const double run = uphill.dot(forward);
	if (run <= 0 || facts.velocity.dot(up) > std::abs(vx) * uphill.dot(up) / run + 35) {
		ramp_id = -1;
		return {};
	}
	const double step = std::abs(vx) * dt;
	const double past_lip = (facts.center - lip).dot(forward);
	// One stance-width beyond the join is enough for the trailing foot to cross.
	if (past_lip > 24 + step) ramp_id = -1;
	if (ramp_id < 0 || past_lip < -16 - step) return {};
	for (const auto &s : terrain) {
		Vec next;
		if ((s.a - lip).length() < .01) next = s.b - s.a;
		else if ((s.b - lip).length() < .01) next = s.a - s.b;
		else continue;
		const Vec tangent = next.unit();
		if (tangent.dot(forward) < .99) continue;
		Vec normal = tangent.perp();
		if (normal.dot(up) < 0) normal = normal * -1;
		double gap = 1e9;
		for (int foot : definition.feet) {
			const auto &boot = points[foot];
			const double along = (boot.p - lip).dot(tangent);
			if (along < -step || along > next.length()) continue;
			const double separation = (boot.p - lip).dot(normal) - boot.radius;
			if (separation >= -boot.radius && separation <= boot.radius) gap = std::min(gap, separation);
		}
		if (gap < 1e9) return CrestFloor{normal, std::max(0.0, gap), s.material.static_friction};
	}
	return {};
}

void Body::drive_armed(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &in) {
	auto &a = *armed;
	const bool released_relax = !in.relax && a.phase == ArmedPhase::Relax;
	const bool entering_relax = in.relax && a.phase != ArmedPhase::Relax;
	const Vec up = gravity.unit() * -1;
	const bool has_gravity = up.dot(up) > .5;
	const Vec right = has_gravity ? up.perp() : Vec{ 1, 0 };
	const Vec hip = points[definition.hip].p, chest = points[definition.chest].p;
	const Vec spine = (chest - hip).unit();
	const double upright = spine.dot(up);
	const Vec sight = in.cursor - chest;
	double aim_sweep_rate = 0;
	const bool cursor_moved = a.has_cursor_sample && (in.cursor - a.previous_cursor).length() > .5;
	const Vec previous_aim = a.aim;
	if (sight.length() > 1) {
		a.aim = sight.unit();
		if (a.has_aim_sample && cursor_moved) {
			const double aim_delta = signed_angle(previous_aim, a.aim);
			if (std::abs(aim_delta) < .35) aim_sweep_rate = aim_delta / dt;
		}
		a.has_aim_sample = true;
	}
	a.previous_cursor = in.cursor;
	a.has_cursor_sample = true;
	if (!in.relax && !a.recovering && std::abs(a.aim.dot(right)) > .12) {
		a.facing = a.aim.dot(right) > 0 ? 1 : -1;
	}

	const bool loaded = facts.load_normal.dot(facts.load_normal) > .5;
	a.since_load = loaded ? 0 : a.since_load + dt;
	for (int j = 0; j < 2; ++j) {
		const int boot = definition.feet[j];
		a.boot_age[j] = facts.supported && touching(hits[boot], up) ? 0 : a.boot_age[j] + dt;
	}
	const bool feet = a.boot_age[0] < .065 && a.boot_age[1] < .065 && facts.supported;
	bool obstructed = false;
	for (int i : { Hip, Chest, Neck, Head }) {
		obstructed |= touching(hits[i], up) || touching(hits[i], up * -1);
	}
	a.boot_ready = feet && !obstructed && upright > .72 && (hip - (points[FreeFoot].p + points[LeadFoot].p) * .5).dot(up) > 13;
	const bool jump_pressed = in.jump && !jump_held;
	jump_held = in.jump;
	a.buffer = jump_pressed ? .16 : std::max(0.0, a.buffer - dt);
	a.push_time = std::max(0.0, a.push_time - dt);
	a.land_time = std::max(0.0, a.land_time - dt);
	const bool was_ground = a.phase == ArmedPhase::Ground || a.phase == ArmedPhase::Land;
	std::optional<CrestFloor> crest;
	if (was_ground && has_gravity && upright > .62 && !a.recovering && !in.relax && !obstructed) {
		crest = crest_floor(dt, up, terrain);
	} else {
		a.uphill_surface = -1;
	}
	const bool foot_support = facts.supported || crest;
	const bool descending_to_support = foot_support &&
			(a.phase != ArmedPhase::Air || facts.velocity.dot(up) <= 0);
	a.since_foot_support = descending_to_support ? 0 : a.since_foot_support + dt;
	bool standing = !a.recovering && upright > .62 && (facts.supported || crest || (was_ground && a.since_load < .055));
	if (in.relax || (loaded && a.push_time <= 0 && (upright < .55 || obstructed))) {
		a.recovering = true;
		standing = false;
	}
	if (!in.relax && a.recovering && a.boot_ready) {
		a.recovering = false;
		a.land_time = .075;
		standing = true;
	}
	if (in.relax) {
		a.post_relax_wall_window = false;
	} else if (released_relax && a.recovering) {
		a.post_relax_wall_window = true;
	}
	if (!a.recovering) {
		a.post_relax_wall_window = false;
	}
	if (entering_relax) {
		// Seed X's fall pose from the current body shape instead of snapping to Prepare.
		const Vec local_right = spine.perp();
		for (size_t i = 0; i < points.size(); ++i) {
			const Vec offset = points[i].p - hip;
			a.relax_pose[i] = { offset.dot(local_right) * a.facing, -offset.dot(spine) };
		}
		a.has_relax_pose = true;
		a.has_target = false;
	} else if (released_relax) {
		a.has_relax_pose = false;
		a.has_target = false;
	}
	update_wall(dt, up, standing, in.relax, terrain);
	const double move = std::clamp(in.move, -1.0, 1.0);
	a.move_authority = 0;
	a.spin_authority = 0;
	if (in.relax) {
		a.phase = ArmedPhase::Relax;
		a.buffer = 0;
		standing = false;
	} else if (a.wall >= 0) {
		a.phase = a.hand_contact && a.foot_contact ? ArmedPhase::Brace : ArmedPhase::Reach;
		if (a.buffer > 0 && a.phase == ArmedPhase::Brace) {
			// Build a velocity change from independent normal and wall-tangent components.
			const Vec n = a.wall_normal, tangent = (up - n * up.dot(n)).unit();
			impulse(n * std::max(0.0, a.tuning.push_out - facts.velocity.dot(n)) + tangent * std::max(0.0, a.tuning.push_up - facts.velocity.dot(tangent)));
			a.spent_wall = a.wall;
			a.wall = -1;
			a.buffer = 0;
			a.push_time = .14;
			++a.launches;
			a.recovering = false;
			a.post_relax_wall_window = false;
			a.phase = ArmedPhase::Push;
		} else {
			const Vec n = a.wall_normal, tangent = (up - n * up.dot(n)).unit();
			impulse(n * std::clamp(-42 - facts.velocity.dot(n), -1800 * dt, 1800 * dt) + tangent * std::clamp(-18 - facts.velocity.dot(tangent), -1250 * dt, 1250 * dt));
		}
	} else if (!in.relax && !a.recovering && upright > .62 && a.buffer > 0 &&
			((foot_support && (a.phase != ArmedPhase::Air || facts.velocity.dot(up) <= 0)) ||
					a.since_foot_support < coyote_duration)) {
		const double along = facts.velocity.dot(right);
		impulse(up * std::max(0.0, a.tuning.jump_speed - facts.velocity.dot(up)) + right * (move * std::max(0.0, 210 - along * move)));
		a.since_foot_support = coyote_duration;
		a.buffer = 0;
		a.land_time = 0;
		standing = false;
		a.phase = ArmedPhase::Air;
	} else if (standing) {
		a.phase = a.land_time > 0 ? ArmedPhase::Land : ArmedPhase::Ground;
		a.move_authority = 1;
		const Vec normal = crest ? crest->normal : facts.support_normal;
		const Vec tangent = (facts.supported || crest) ? normal.perp() : right;
		const double along = facts.velocity.dot(tangent), wish = a.tuning.run_speed * move;
		const double traction = crest ? crest->traction : facts.traction;
		if (crest) {
			// Remove the lift inherited from the slope, carrying tangent speed across the seam.
			// Close a small sole gap through the normal collision step.
			const double toward_floor = -std::min(crest->gap / dt, 60.0);
			impulse(normal * std::min(0.0, toward_floor - facts.velocity.dot(normal)));
		} else if (facts.supported) {
			const double normal_speed = facts.velocity.dot(facts.support_normal);
			const double absorb = std::clamp(-normal_speed * (1 - std::exp(-55 * dt)), -8000 * dt, 8000 * dt);
			impulse(facts.support_normal * absorb);
		}
		if (move == 0 || along * move < wish * move) {
			impulse(tangent * std::clamp(wish - along, -a.tuning.run_acceleration * traction * dt, a.tuning.run_acceleration * traction * dt));
		}
	} else {
		a.phase = a.recovering ? ArmedPhase::Prepare : (a.push_time > 0 ? ArmedPhase::Push : ArmedPhase::Air);
	}
	if (standing) {
		a.self_boost_charge = std::min(1.0, a.self_boost_charge + 12 * dt);
	}
	if (a.wall < 0 && !standing && a.since_load > .035 && facts.contacts == 0 && move != 0) {
		a.move_authority = a.tuning.air_acceleration / a.tuning.run_acceleration * (in.relax || a.recovering ? .45 : 1);
		const double budget = a.tuning.run_acceleration * dt * a.move_authority;
		if (facts.velocity.dot(right) * move < a.tuning.run_speed) {
			impulse(right * (move * budget));
		}
	}
	if (in.relax && a.tuning.mouse_sweep_assist && a.since_load > .055 && facts.contacts == 0 &&
			std::abs(aim_sweep_rate) > .5) {
		a.mouse_sweep_target = std::clamp(aim_sweep_rate * a.tuning.mouse_sweep_gain,
				-a.tuning.turn_speed, a.tuning.turn_speed);
		a.mouse_sweep_active = true;
	} else if (!in.relax || !a.tuning.mouse_sweep_assist || a.since_load <= .055 || facts.contacts > 0) {
		a.mouse_sweep_active = false;
	}
	if (in.relax && a.since_load > .055 && facts.contacts == 0) {
		a.spin_authority = 1;
		const Vec down = has_gravity ? up * -1 : Vec{ 0, 1 };
		const double steer = a.aim.dot(down);
		const double wanted = a.mouse_sweep_active ? a.mouse_sweep_target : a.tuning.turn_speed * steer;
		const double directional_roll_scale = move * a.facing > 0 ? a.tuning.forward_air_roll_scale : 1;
		const double roll_wanted = wanted + move * a.tuning.air_roll_speed * directional_roll_scale;
		// Neutral aim coasts; an impact can already have supplied more spin than the player requests.
		if (std::abs(steer) > .08 || a.mouse_sweep_active || move != 0) {
			const double roll_acceleration = std::abs(move) > 0
					? a.tuning.air_roll_acceleration * directional_roll_scale
					: a.tuning.turn_acceleration;
			const double spin_step = std::clamp(roll_wanted - facts.spin, -roll_acceleration * dt, roll_acceleration * dt);
			for (auto &p : points) {
				if (p.inverse_mass > 0) {
					p.v += (p.p - facts.center).perp() * spin_step;
				}
			}
		}
	}
	a.pose_authority = in.relax ? a.tuning.ragdoll_pose_retention : (a.recovering ? (loaded ? .66 : .22) : 1);
	authority = a.pose_authority;
	phase = std::remainder(phase + (standing ? facts.velocity.dot(right) * dt * .075 : 0), tau);
	track_armed_pose(dt, up, in, terrain);
}

void Body::track_armed_pose(double dt, Vec up, const Input &in, const std::vector<Surface> &terrain) {
	auto &a = *armed;
	const int slot = a.phase == ArmedPhase::Ground ? IdlePose : a.wall >= 0 ? BracePose
			: a.phase == ArmedPhase::Push									? PushPose
			: a.phase == ArmedPhase::Land									? LandPose
			: in.relax													? JumpPose
			: a.recovering													? PreparePose
																			: JumpPose;
	auto local = in.relax && a.has_relax_pose ? a.relax_pose : a.poses[slot];
	const Vec hip = points[Hip].p, chest = points[Chest].p, spine = (chest - hip).unit();
	const bool body_relative = in.relax || (a.recovering && a.since_load > .025) || up.dot(up) < .5;
	Vec local_up = body_relative ? spine : up;
	if (!body_relative && a.recovering) {
		const double lift = std::clamp(signed_angle(spine, up), -.44, .44);
		local_up = spine * std::cos(lift) + spine.perp() * std::sin(lift);
	}
	const Vec right = local_up.perp();
	for (auto &v : local) {
		v = right * (v.x * a.facing) - local_up * v.y;
	}
	const Vec root = local[Hip];
	for (auto &v : local) {
		v += hip - root;
	}
	const auto &rest = definition.points;
	auto length = [&](int i, int j) { return (rest[i].rest - rest[j].rest).length(); };
	if (a.phase == ArmedPhase::Ground) {
		const double pace = std::min(1.0, std::abs(facts.velocity.dot(right)) / a.tuning.run_speed);
		for (int foot : definition.feet) {
			const double cycle = phase + (foot == FreeFoot ? 0 : tau * .5);
			Vec step = right * (7 * std::sin(cycle) * pace) + local_up * (3.5 * std::max(0.0, std::cos(cycle)) * pace);
			reach(local, Hip, foot - 1, foot, local[foot] + step, length(Hip, foot - 1), length(foot - 1, foot), -a.facing);
		}
	}
	// The weapon chain keeps its aiming bend while the cursor sets its direction.
	const double u = length(Chest, WeaponElbow), l = length(WeaponElbow, WeaponHand);
	reach(local, Chest, WeaponElbow, WeaponHand, local[Chest] + a.aim * (.91 * (u + l)), u, l, a.facing);
	if (a.wall >= 0) {
		const auto &s = terrain[a.wall];
		for (int tip : { FreeHand, FreeFoot }) {
			const int base = tip == FreeHand ? Chest : Hip, mid = tip - 1;
			Vec desired = nearest(s, local[tip]) + a.wall_normal * (points[tip].radius - 1.5);
			const double bend = (local[mid] - local[base]).cross(local[tip] - local[mid]) > 0 ? -1 : 1;
			reach(local, base, mid, tip, desired, length(base, mid), length(mid, tip), bend);
		}
	} else if (!in.relax && a.recovering && facts.supported && spine.dot(up) > .50) {
		// When one sole takes weight, extend the other toward the same floor before granting full drive.
		const Vec n = facts.support_normal;
		for (int foot : definition.feet) {
			const auto &hits_here = hits[foot];
			if (!touching(hits_here, n)) {
				continue;
			}
			const int other = foot == FreeFoot ? LeadFoot : FreeFoot;
			const Vec sole = points[foot].p - n * points[foot].radius;
			local[other] += n * std::clamp((sole - local[other]).dot(n) + points[other].radius - 2.5, -8.0, 0.0);
		}
	}
	// Small head look offset respects the passive neck limit, also during relaxation.
	local[Head] += a.aim * 1.4;
	Vec center{};
	double mass = 0;
	for (size_t i = 0; i < local.size(); ++i) {
		center += local[i] * rest[i].mass;
		mass += rest[i].mass;
	}
	center = center * (1 / mass);
	HumanoidPose dv{};
	Vec mean{};
	double angular_impulse = 0, inertia = 0;
	a.pose_error = 0;
	for (size_t i = 0; i < local.size(); ++i) {
		Vec relative = local[i] - center;
		if (a.has_target && !body_relative) {
			const double blend = 1 - std::exp(-dt * (a.wall >= 0 ? 45.0 : 26.0));
			relative = a.previous_target[i] + (relative - a.previous_target[i]) * blend;
		}
		a.target[i] = facts.center + relative;
		const Vec error = a.target[i] - points[i].p;
		const bool aiming = i == WeaponElbow || i == WeaponHand;
		double weight = aiming ? std::max(.57, authority) : authority;
		if (in.relax && a.tuning.relaxed_region_profile) {
			const int point = static_cast<int>(i);
			if (point == Hip || point == Chest) weight = a.tuning.relax_pelvis_chest_weight;
			else if (point == Neck || point == Head) weight = a.tuning.relax_neck_head_weight;
			else if (point == FreeKnee || point == LeadKnee) weight = a.tuning.relax_knee_weight;
			else if (point == FreeFoot || point == LeadFoot) weight = a.tuning.relax_foot_weight;
			else if (point == FreeElbow || point == FreeHand) weight = a.tuning.relax_free_arm_weight;
			else weight = a.tuning.relax_weapon_arm_weight;
		}
		const Vec target_rate = a.has_target ? limited((relative - a.previous_target[i]) * (1 / dt), 180) : Vec{};
		a.previous_target[i] = relative;
		const Vec rate_error = target_rate - (points[i].v - facts.velocity);
		dv[i] = limited(error * 1550 + rate_error * 55, 14000) * (dt * weight);
		mean += dv[i] * rest[i].mass;
		const Vec arm = points[i].p - facts.center;
		angular_impulse += arm.cross(dv[i]) * rest[i].mass;
		inertia += arm.dot(arm) * rest[i].mass;
		a.pose_error += error.dot(error);
	}
	mean = mean * (1 / mass);
	for (size_t i = 0; i < local.size(); ++i) {
		// While free, the arm can change shape but cannot act as an uncommanded flywheel motor.
		const Vec rotation = body_relative && inertia > 0 ? (points[i].p - facts.center).perp() * (angular_impulse / inertia) : Vec{};
		points[i].v += dv[i] - mean - rotation;
	}
	a.pose_error = std::sqrt(a.pose_error / local.size());
	for (size_t i = 0; i < targets.size(); ++i) {
		const auto &j = definition.joints[i];
		const double desired = signed_angle(local[j.b] - local[j.a], local[j.c] - local[j.b]);
		const double offset = std::remainder(desired * a.facing - j.rest, tau);
		const double next = a.facing * (j.rest + std::clamp(offset, j.lower, j.upper));
		target_rates[i] = a.has_target ? std::clamp(std::remainder(next - targets[i], tau) / dt, -12.0, 12.0) : 0;
		targets[i] = next;
	}
	a.has_target = true;
}
} // namespace overhaul
