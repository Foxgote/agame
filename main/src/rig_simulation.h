#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <vector>

// One preview instance owns one arbitrary rig. Units are pixels, seconds and mass units.
class RigSimulation : public godot::RefCounted {
	GDCLASS(RigSimulation, godot::RefCounted)

	struct Atom {
		godot::Vector2 position, previous, force;
		double inverse_mass, radius, floor_radius;
	};
	struct Segment {
		int a, b;
		double length, stiffness, capsule_radius;
		godot::Vector2 rest_direction;
	};
	std::vector<Atom> atoms;
	std::vector<Segment> segments;
	int dragged = -1;
	godot::Vector2 drag_position;
	godot::Vector2 rail_center;
	double rail_radius = 0;
	void solve_rail_contact(int a, int b, double radius);

protected:
	static void _bind_methods();

public:
	int add_atom(godot::Vector2 position, double mass, double radius, bool pinned);
	void add_segment(int a, int b, double rest_length, double stiffness, double capsule_radius = 0);
	void set_rail(godot::Vector2 center, double radius);
	void apply_force(int atom, godot::Vector2 force);
	void set_drag(int atom, godot::Vector2 target);
	void step(double seconds, godot::Vector2 gravity, double floor_y);
	godot::PackedVector2Array get_positions() const;
};
