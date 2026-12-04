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
		if (up.dot(up) < .5 || relaxed || standing || a.recovering || a.spent_wall == i || a.push_time > 0 || std::abs(n.dot(up)) > .3 || upright < .25) {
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

void Body::drive_armed(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &in) {
	auto &a = *armed;
	const Vec up = gravity.unit() * -1;
	const bool has_gravity = up.dot(up) > .5;
	const Vec right = has_gravity ? up.perp() : Vec{ 1, 0 };
	const Vec hip = points[definition.hip].p, chest = points[definition.chest].p;
	const Vec spine = (chest - hip).unit();
	const double upright = spine.dot(up);
	const Vec sight = in.cursor - chest;
	if (sight.length() > 1) {
		a.aim = sight.unit();
	}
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
	bool standing = !a.recovering && upright > .62 && (facts.supported || (was_ground && a.since_load < .055));
	if (in.relax || (loaded && (upright < .55 || obstructed))) {
		a.recovering = true;
		standing = false;
	}
	if (!in.relax && a.recovering && a.boot_ready) {
		a.recovering = false;
		a.land_time = .075;
		standing = true;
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
			a.phase = ArmedPhase::Push;
		} else {
			const Vec n = a.wall_normal, tangent = (up - n * up.dot(n)).unit();
			impulse(n * std::clamp(-42 - facts.velocity.dot(n), -1800 * dt, 1800 * dt) + tangent * std::clamp(-18 - facts.velocity.dot(tangent), -1250 * dt, 1250 * dt));
		}
	} else if (standing && a.buffer > 0 && facts.supported) {
		const double along = facts.velocity.dot(right);
		impulse(up * std::max(0.0, a.tuning.jump_speed - facts.velocity.dot(up)) + right * (move * std::max(0.0, 210 - along * move)));
		a.buffer = 0;
		a.land_time = 0;
		standing = false;
		a.phase = ArmedPhase::Air;
	} else if (standing) {
		a.phase = a.land_time > 0 ? ArmedPhase::Land : ArmedPhase::Ground;
		a.move_authority = 1;
		const Vec tangent = facts.supported ? facts.support_normal.perp() : right;
		const double along = facts.velocity.dot(tangent), wish = a.tuning.run_speed * move;
		const double traction = facts.supported ? facts.traction : 0;
		if (facts.supported) {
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
	if (a.wall < 0 && !standing && a.since_load > .035 && facts.contacts == 0 && move != 0) {
		a.move_authority = a.tuning.air_acceleration / a.tuning.run_acceleration * (in.relax || a.recovering ? .45 : 1);
		const double budget = a.tuning.run_acceleration * dt * a.move_authority;
		if (facts.velocity.dot(right) * move < a.tuning.run_speed) {
			impulse(right * (move * budget));
		}
	}
	if (in.relax && a.since_load > .055 && facts.contacts == 0) {
		a.spin_authority = 1;
		const Vec down = has_gravity ? up * -1 : Vec{ 0, 1 };
		const double steer = a.aim.dot(down);
		const double wanted = a.tuning.turn_speed * steer;
		const double roll_wanted = wanted + move * a.tuning.air_roll_speed;
		// Neutral aim coasts; an impact can already have supplied more spin than the player requests.
		if (std::abs(steer) > .08 || move != 0) {
			const double roll_acceleration = std::abs(move) > 0 ? a.tuning.air_roll_acceleration : a.tuning.turn_acceleration;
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
			: a.recovering													? PreparePose
																			: JumpPose;
	auto local = a.poses[slot];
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
		const double weight = aiming ? std::max(.57, authority) : authority;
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
