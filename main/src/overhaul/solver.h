#pragma once

#include <array>
#include <cmath>
#include <vector>

namespace overhaul {

struct Vec {
	double x = 0, y = 0;
	Vec operator+(Vec b) const { return { x + b.x, y + b.y }; }
	Vec operator-(Vec b) const { return { x - b.x, y - b.y }; }
	Vec operator*(double k) const { return { x * k, y * k }; }
	Vec &operator+=(Vec b) {
		x += b.x;
		y += b.y;
		return *this;
	}
	double dot(Vec b) const { return x * b.x + y * b.y; }
	double cross(Vec b) const { return x * b.y - y * b.x; }
	Vec perp() const { return { -y, x }; }
	double length() const { return std::sqrt(dot(*this)); }
	Vec unit() const {
		double n = length();
		return n > 1e-9 ? *this * (1 / n) : Vec{};
	}
};

struct ParticleDef {
	Vec rest;
	double mass, radius;
}; // Zero mass designates a fixed point.
struct Link {
	int a, b;
	double length, compliance, radius;
};
struct Joint {
	int a, b, c;
	double rest, lower, upper, compliance, torque;
	double gait, tuck; // Signed angle offsets in radians.
	double damping_time = .035, effort = 1;
};
struct Rig {
	std::vector<ParticleDef> points;
	std::vector<Link> links;
	std::vector<Joint> joints;
	int hip = -1, chest = -1;
	std::array<int, 2> feet{ -1, -1 };
	struct Arm { int elbow = -1, hand = -1; };
	std::array<Arm, 2> arms{};
};
Rig humanoid();
struct Material {
	double static_friction = .9, kinetic_friction = .65, restitution = 0;
};
struct Surface {
	Vec a, b;
	Material material{};
	bool handhold = false;
};
std::vector<Surface> playground();
struct Input {
	double move = 0;
	bool jump = false, crouch = false, relax = false, plant = false;
};
struct Tuning {
	int iterations = 10;
	double speed = 255, ground_accel = 1110, air_accel = 270, jump_speed = 278;
	double jump_cut_window = .16, jump_cut_fraction = .9;
	double authority_rate = 5, angular_assist = 35, angular_damping = 9;
	double grip_force = 36000, grip_compliance = .000035;
};
struct HandPlant {
	int arm = -1, surface = -1;
	Vec anchor;
	double load = 0;
	bool attached = false, overloaded = false;
};
struct Point {
	Vec p, previous, v;
	double inverse_mass, radius;
};
struct Contact {
	int surface;
	Vec normal;
	double depth;
};
struct PointContacts {
	std::array<Contact, 4> contacts{};
	int count = 0;
	void add(int surface, Vec normal, double depth);
};
struct Facts {
	Vec center, velocity, momentum, support_normal, load_normal;
	double orientation = 0, spin = 0, max_stretch = 0, motor_use = 0, traction = 0;
	int contacts = 0;
	bool supported = false;
};

// Kept independent of Godot so fixtures exercise the same solver as the scene.
class Body {
public:
	explicit Body(Rig rig);
	void reset(Vec origin);
	void step(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &input);
	const Rig &rig() const { return definition; }
	const std::vector<Point> &particles() const { return points; }
	const std::vector<PointContacts> &contacts() const { return hits; }
	const std::vector<double> &pose_targets() const { return targets; }
	const Facts &state() const { return facts; }
	const HandPlant &hand_plant() const { return plant; }
	double motor_authority() const { return authority; }
	void impulse(Vec delta_velocity);
	Tuning tuning;

private:
	Rig definition;
	std::vector<Point> points;
	std::vector<PointContacts> hits;
	std::vector<Vec> safe;
	std::vector<double> lengths, limits, motors, targets, target_rates;
	Facts facts;
	HandPlant plant;
	Vec grip_lambda;
	double overload_time = 0;
	std::array<double, 2> reach_angles{};
	double authority = 1, phase = 0, jump_age = 0;
	bool jump_held = false, jumping = false;
	void measure(Vec gravity, const std::vector<Surface> &terrain);
	void drive(double dt, Vec gravity, const Input &input);
	void solve_joint(int i, double dt);
	void solve_contacts(const std::vector<Surface> &terrain);
	void prepare_plant(const std::vector<Surface> &terrain, const Input &input);
	void solve_plant(double dt);
	void finish_plant(double dt);
	double motor_cap(const Joint &joint, double dt) const;
};

// These two primitives are shared with the focused solver checks.
void solve_distance(Point &a, Point &b, const Link &link, Vec rest_axis, double dt, double &lambda);
Vec slide_disk(Vec start, Vec target, double radius, const std::vector<Surface> &terrain, PointContacts &hits);

} // namespace overhaul
