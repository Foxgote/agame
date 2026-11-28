#pragma once
#include <array>
#include <cmath>
#include <vector>

namespace pb2 {

// Flash Number uses double. Coordinates and velocities here are in stage units and units/tick.
struct Vec {
	double x = 0, y = 0;
	Vec operator+(Vec b) const { return { x + b.x, y + b.y }; }
	Vec operator-(Vec b) const { return { x - b.x, y - b.y }; }
	Vec operator*(double s) const { return { x * s, y * s }; }
	Vec &operator+=(Vec b) {
		x += b.x;
		y += b.y;
		return *this;
	}
	Vec &operator-=(Vec b) {
		x -= b.x;
		y -= b.y;
		return *this;
	}
	double dot(Vec b) const { return x * b.x + y * b.y; }
	double length() const { return std::hypot(x, y); }
	Vec unit() const {
		const double n = length();
		return n > 1e-9 ? *this * (1 / n) : Vec{};
	}
	Vec rotated(double a) const { return { x * std::cos(a) - y * std::sin(a), x * std::sin(a) + y * std::cos(a) }; }
};
struct Box {
	double x, y, w, h;
};
using Room = std::vector<Box>;
enum Bone { TOE,
	LEG1,
	LEG2,
	ARM1,
	ARM2,
	BODY,
	HEAD_START,
	HEAD_END,
	COUNT };
struct Atom {
	Vec pos, velocity;
	double radius;
	Vec stored;
};
struct BodySegment {
	Vec from, to;
	double radius;
	Bone limb, anchor;
};
struct Controls {
	double move = 0;
	bool jump = false, crouch = false, fall = false, fire = false, blades = false;
	Vec aim;
	double grip = .6;
};
struct Body {
	std::array<Atom, COUNT> atoms{};
	Vec pos, velocity, aim{ 1, 0 };
	double hp = 100, max_hp = 100, stability = 1, sit = 0, phase = 0, idle_time = 0, melee_phase = 0, boost = 0, side = 1;
	std::array<double, 4> limb_hp{ 60, 40, 50, 40 }; // torso, head, legs, arms
	bool stand = false, ceiling = false;
	bool lite = true, predicted = false;
	// Velocities stay in PB2 units per 1/30 s. A 120 Hz step advances 0.25 of that interval.
	double tick_scale = 1;
	int connector_contacts = 0;
	int wall_hits = 0, kicks = 0, ledges = 0, shot_hits = 0;
	int last_hit = -1;
	bool last_hit_connector = false;
	Vec last_impact;
	explicit Body(Vec spawn = {});
	void integrate(const Room &room, bool predict);
	void solve(const Room &room);
	void constrain_atom_motion(const Room &room);
	std::array<BodySegment, 11> segments() const;
	void control(const Controls &input, const Room &room, const std::array<Body *, 2> &neighbors);
	void hit(int bone, Vec point, Vec bullet_velocity, double power, double knockback, const Room &room);
	void blast(Vec origin, double radius, double power, double damage, const Room &room);
	void turn(Bone bone, Vec target, double strength);

private:
	// The Low reference pushes off the floor across two 30 Hz samples.
	// The clock scene sweeps the extension between those samples at 120 Hz.
	double takeoff_remaining = 0, takeoff_speed = 0;
	int support_box = -1;
	void collide_root(int index, int previous_support, double previous_y, const Room &room, const Controls &input);
	void pose(const Controls &input);
	void chains(const Room &room);
	void collide_connectors(const Room &room);
	void fit_limb_bends(const Room &room);
	std::array<double, 4> bend_scale{ 1, 1, 1, 1 };
};
void collide_bodies(Body &first, Body &second);
double trace_box(Vec start, Vec delta, Box box, double radius = 0);
double trace_circle(Vec start, Vec delta, Vec center, double radius);
double trace_capsule(Vec start, Vec delta, const BodySegment &segment, double radius);

} // namespace pb2
