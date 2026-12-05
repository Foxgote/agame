#include "solver.h"
#include <algorithm>
#include <limits>

namespace overhaul {
namespace {
Vec nearest_point(const Surface &surface, Vec p) {
	const Vec edge = surface.b - surface.a;
	const double t = (p - surface.a).dot(edge) / std::max(1e-12, edge.dot(edge));
	return surface.a + edge * std::clamp(t, 0.0, 1.0);
}

double signed_angle(Vec a, Vec b) {
	return std::atan2(a.cross(b), a.dot(b));
}

// Preserve the authored elbow bend while aiming the palm at the anchor.
std::array<double, 2> reach_pose(Vec spine, Vec aim, Vec upper, Vec lower) {
	const double u = upper.length(), l = lower.length();
	if (u < 1e-6 || l < 1e-6 || aim.length() < 1e-6) {
		return { signed_angle(spine, upper), signed_angle(upper, lower) };
	}
	const double d = std::clamp(aim.length(), std::abs(u - l) + 1e-8, u + l - 1e-8);
	const double cosine = (d * d + u * u - l * l) / (2 * d * u);
	const double bend = -std::copysign(std::acos(std::clamp(cosine, -1.0, 1.0)), upper.cross(lower));
	const Vec direction = aim.unit();
	const Vec axis = direction * std::cos(bend) + direction.perp() * std::sin(bend);
	return { signed_angle(spine, axis), signed_angle(axis, direction * d - axis * u) };
}
} // namespace

void Body::prepare_plant(const std::vector<Surface> &terrain, const Input &in) {
	grip_lambda = {};
	if (!in.plant || (in.relax && !plant.overloaded)) {
		plant = {};
		overload_time = 0;
		return;
	}
	if (plant.overloaded) {
		return;
	}
	if (plant.attached && (plant.surface >= int(terrain.size()) || !terrain[plant.surface].handhold)) {
		plant = {};
		overload_time = 0;
	}
	const Vec shoulder = points[definition.chest].p;
	if (!plant.attached) {
		plant = {};
		bool best_touch = false;
		double best_distance = std::numeric_limits<double>::max();
		for (int s = 0; s < int(terrain.size()); ++s) {
			if (!terrain[s].handhold) continue;
			for (int i = 0; i < int(definition.arms.size()); ++i) {
				const auto &arm = definition.arms[i];
				if (arm.hand < 0 || arm.elbow < 0) continue;
				const Point &palm = points[arm.hand];
				const Vec face = nearest_point(terrain[s], palm.p);
				const double gap = (palm.p - face).length() - palm.radius;
				const auto &contacts = hits[arm.hand];
				const bool touching = gap <= .15 && std::any_of(contacts.contacts.begin(), contacts.contacts.begin() + contacts.count,
						[s](const Contact &h) { return h.surface == s; });
				if (!touching) {
					const auto &rest = definition.points;
					const double reach = (rest[arm.elbow].rest - rest[definition.chest].rest).length() + (rest[arm.hand].rest - rest[arm.elbow].rest).length();
					if ((face - shoulder).length() > reach + palm.radius) continue;
				}
				if ((best_touch && !touching) || (best_touch == touching && gap >= best_distance)) continue;
				best_distance = gap;
				best_touch = touching;
				plant.arm = i;
				plant.surface = s;
				plant.attached = touching;
				plant.anchor = touching ? palm.p : face + (palm.p - face).unit() * palm.radius;
			}
		}
	}
	if (plant.arm < 0) return;

	const auto &arm = definition.arms[plant.arm];
	const Vec upper = definition.points[arm.elbow].rest - definition.points[definition.chest].rest;
	const Vec lower = definition.points[arm.hand].rest - definition.points[arm.elbow].rest;
	reach_angles = reach_pose(shoulder - points[definition.hip].p, plant.anchor - shoulder, upper, lower);
}

double Body::motor_cap(const Joint &joint, double dt) const {
	// Physical parity uses a bounded passive rest-angle spring only while
	// unstable; active movement remains driven by endpoint velocities.
	if (armed && armed->tuning.clockwork_controller) return 0;
	if (armed && armed->tuning.clockwork_physical) {
		if (!armed->recovering) return 0;
		return joint.torque * joint.effort * armed->tuning.parity_joint_spring * dt * dt;
	}
	double effort = joint.effort * authority;
	if (armed && (joint.c == definition.arms[1].elbow || joint.c == definition.arms[1].hand)) {
		effort = joint.effort * std::max(.58, authority);
	}
	if (plant.attached) {
		const auto &arm = definition.arms[plant.arm];
		if (joint.c == arm.elbow || joint.c == arm.hand) effort *= .45;
	}
	return joint.torque * effort * dt * dt;
}

void Body::solve_plant(double dt) {
	Point &palm = points[definition.arms[plant.arm].hand];
	if (palm.inverse_mass == 0) return;
	const double alpha = std::max(0.0, tuning.grip_compliance) / (dt * dt);
	Vec next = grip_lambda + (plant.anchor - palm.p - grip_lambda * alpha) * (1 / (palm.inverse_mass + alpha));
	const double force_budget = std::max(0.0, tuning.grip_force) * dt * dt;
	const double length = next.length();
	if (length > force_budget) next = next * (force_budget / length);
	palm.p += (next - grip_lambda) * palm.inverse_mass;
	grip_lambda = next;
}

void Body::finish_plant(double dt) {
	if (!plant.attached) return;
	const double budget = std::max(0.0, tuning.grip_force) * dt * dt;
	plant.load = budget > 0 ? grip_lambda.length() / budget : 1;
	const double drift = (points[definition.arms[plant.arm].hand].p - plant.anchor).length();
	overload_time = plant.load >= .99 && drift > 4 ? overload_time + dt : 0;
	if (overload_time >= .06 || drift > 20) {
		plant = {};
		plant.overloaded = true;
		overload_time = 0;
	}
}
} // namespace overhaul
