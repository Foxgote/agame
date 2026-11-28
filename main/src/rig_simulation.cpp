#include "rig_simulation.h"
#include <algorithm>
#include <cmath>

using namespace godot;

void RigSimulation::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_atom", "position", "mass", "radius", "pinned"), &RigSimulation::add_atom);
	ClassDB::bind_method(D_METHOD("add_segment", "a", "b", "rest_length", "stiffness", "capsule_radius"), &RigSimulation::add_segment, DEFVAL(0.0));
	ClassDB::bind_method(D_METHOD("set_rail", "center", "radius"), &RigSimulation::set_rail);
	ClassDB::bind_method(D_METHOD("apply_force", "atom", "force"), &RigSimulation::apply_force);
	ClassDB::bind_method(D_METHOD("set_drag", "atom", "target"), &RigSimulation::set_drag);
	ClassDB::bind_method(D_METHOD("step", "seconds", "gravity", "floor_y"), &RigSimulation::step);
	ClassDB::bind_method(D_METHOD("get_positions"), &RigSimulation::get_positions);
}

int RigSimulation::add_atom(Vector2 position, double mass, double radius, bool pinned) {
	ERR_FAIL_COND_V(mass <= 0 || radius <= 0, -1);
	atoms.push_back({ position, position, {}, pinned ? 0.0 : 1.0 / mass, radius, radius });
	return static_cast<int>(atoms.size()) - 1;
}

void RigSimulation::add_segment(int a, int b, double rest_length, double stiffness, double capsule_radius) {
	ERR_FAIL_INDEX(a, static_cast<int>(atoms.size()));
	ERR_FAIL_INDEX(b, static_cast<int>(atoms.size()));
	ERR_FAIL_COND(a == b || rest_length <= 0 || !std::isfinite(capsule_radius) || capsule_radius < 0);
	Vector2 direction = (atoms[b].position - atoms[a].position).normalized();
	segments.push_back({ a, b, rest_length, std::clamp(stiffness, 0.0, 1.0), capsule_radius, direction.is_zero_approx() ? Vector2(1, 0) : direction });
	// A capsule clears a flat floor when both of its end circles clear it.
	atoms[a].floor_radius = std::max(atoms[a].floor_radius, capsule_radius);
	atoms[b].floor_radius = std::max(atoms[b].floor_radius, capsule_radius);
}

void RigSimulation::set_rail(Vector2 center, double radius) {
	ERR_FAIL_COND(!std::isfinite(radius) || radius < 0);
	rail_center = center;
	rail_radius = radius;
}

// In side view the transverse test rail is a circle. Project its center onto
// the link to find the contact point, even when both joint circles miss.
void RigSimulation::solve_rail_contact(int ia, int ib, double radius) {
	Atom &a = atoms[ia], &b = atoms[ib];
	Vector2 axis = b.position - a.position;
	double length_sq = axis.length_squared();
	double t = ia == ib ? 0.0 : 0.5;
	if (length_sq > 1e-8) {
		t = std::clamp((rail_center - a.position).dot(axis) / length_sq, 0.0, 1.0);
	}
	double u = 1.0 - t;
	Vector2 separation = a.position + axis * t - rail_center;
	double distance = separation.length();
	double depth = rail_radius + radius - distance;
	if (depth <= 0) {
		return;
	}

	double wa = ia == dragged ? 0.0 : a.inverse_mass;
	double wb = ib == dragged ? 0.0 : b.inverse_mass;
	double weight = u * u * wa + t * t * wb;
	if (weight < 1e-8) {
		return;
	}

	Vector2 normal;
	if (distance > 0.0001) {
		normal = separation / distance;
	} else {
		Vector2 old_offset = a.previous * u + b.previous * t - rail_center;
		normal = length_sq > 1e-8 ? Vector2(axis.y, -axis.x).normalized() : old_offset.normalized();
		if (normal.is_zero_approx()) {
			normal = Vector2(0, -1);
		}
		if (normal.dot(old_offset) < 0) {
			normal = -normal;
		}
	}
	Vector2 motion = (a.position - a.previous) * u + (b.position - b.previous) * t;
	double history_shift = depth + std::min(0.0, static_cast<double>(motion.dot(normal)));
	Vector2 share_a = normal * (u * wa / weight), share_b = normal * (t * wb / weight);
	a.position += share_a * depth;
	b.position += share_b * depth;
	// Remove inward normal velocity while retaining motion along the rail.
	a.previous += share_a * history_shift;
	b.previous += share_b * history_shift;
}

void RigSimulation::apply_force(int atom, Vector2 force) {
	ERR_FAIL_INDEX(atom, static_cast<int>(atoms.size()));
	atoms[atom].force += force;
}

void RigSimulation::set_drag(int atom, Vector2 target) {
	ERR_FAIL_COND(atom < -1 || atom >= static_cast<int>(atoms.size()));
	dragged = atom;
	drag_position = target;
}

void RigSimulation::step(double seconds, Vector2 gravity, double floor_y) {
	ERR_FAIL_COND(seconds <= 0 || seconds > 0.1);
	const int passes = 8;
	const double damping = std::exp(-0.9 * seconds);
	// Verlet integration keeps the previous position as the velocity history.
	for (int i = 0; i < static_cast<int>(atoms.size()); ++i) {
		Atom &atom = atoms[i];
		if (atom.inverse_mass > 0) {
			Vector2 displacement = (atom.position - atom.previous) * damping;
			atom.previous = atom.position;
			if (i == dragged) {
				atom.position = drag_position;
				if (rail_radius > 0) {
					Vector2 offset = atom.position - rail_center;
					if (offset.length() < rail_radius + atom.radius) {
						Vector2 normal = offset.is_zero_approx() ? Vector2(0, -1) : offset.normalized();
						atom.position = rail_center + normal * (rail_radius + atom.radius);
					}
				}
				atom.position.y = std::min<double>(atom.position.y, floor_y - atom.floor_radius);
				atom.previous = atom.position;
			} else {
				Vector2 acceleration = gravity + atom.force * atom.inverse_mass;
				atom.position += displacement + acceleration * (seconds * seconds);
			}
		}
		atom.force = {};
	}
	for (int pass = 0; pass < passes; ++pass) {
		for (const Segment &link : segments) {
			Atom &a = atoms[link.a], &b = atoms[link.b];
			double wa = link.a == dragged ? 0.0 : a.inverse_mass;
			double wb = link.b == dragged ? 0.0 : b.inverse_mass;
			if (wa + wb == 0) {
				continue;
			}
			Vector2 delta = b.position - a.position;
			double distance = delta.length();
			Vector2 axis = distance > 0.0001 ? delta / distance : link.rest_direction;
			// A lighter atom takes more of the length correction. A pin takes none.
			Vector2 correction = axis * ((distance - link.length) * link.stiffness / (wa + wb));
			a.position += correction * wa;
			b.position -= correction * wb;
		}
		if (rail_radius > 0) {
			for (const Segment &link : segments) {
				if (link.capsule_radius > 0) {
					solve_rail_contact(link.a, link.b, link.capsule_radius);
				}
			}
			for (int i = 0; i < static_cast<int>(atoms.size()); ++i) {
				solve_rail_contact(i, i, atoms[i].radius);
			}
		}
		for (Atom &atom : atoms) {
			double surface = floor_y - atom.floor_radius;
			if (atom.inverse_mass > 0 && atom.position.y >= surface) {
				atom.position.y = surface;
				if (pass == passes - 1) {
					atom.previous.y = std::max<double>(atom.previous.y, surface);
					atom.previous.x += (atom.position.x - atom.previous.x) * .18;
				}
			}
		}
	}
}

PackedVector2Array RigSimulation::get_positions() const {
	PackedVector2Array result;
	for (const Atom &atom : atoms) {
		result.push_back(atom.position);
	}
	return result;
}
