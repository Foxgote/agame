#include "overhaul/solver.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace overhaul;
namespace {
int failures = 0;
void check(bool ok, const char *message) {
	if (!ok) {
		++failures;
		std::cerr << "FAIL " << message << '\n';
	}
}
void distance_checks() {
	Point a{ { 0, 0 }, {}, {}, .25, 2 }, b{ { 20, 0 }, {}, {}, 1, 2 };
	Link link{ 0, 1, 10, 0, 2 };
	double lambda = 0;
	solve_distance(a, b, link, { 1, 0 }, .01, lambda);
	check(std::abs(a.p.x - 2) < 1e-8 && std::abs(b.p.x - 12) < 1e-8, "unequal masses conserve the weighted center");
	a.p = b.p = {};
	a.inverse_mass = 0;
	lambda = 0;
	solve_distance(a, b, link, { 1, 0 }, .01, lambda);
	check(a.p.x == 0 && b.p.x == 10, "coincident endpoints and fixed anchor");
	b.inverse_mass = 0;
	b.p.x = 24;
	solve_distance(a, b, link, { 1, 0 }, .01, lambda);
	check(b.p.x == 24, "both endpoints fixed");
	b.inverse_mass = 1;
	lambda = 0;
	link.compliance = .0001;
	solve_distance(a, b, link, { 1, 0 }, .01, lambda);
	check(b.p.x > 10 && b.p.x < 24, "finite compliance permits load-dependent stretch");
}
void collision_checks() {
	std::vector<Surface> corner{ { { 0, -100 }, { 0, 100 } }, { { -100, 50 }, { 100, 50 } } };
	PointContacts hit;
	Vec p = slide_disk({ -80, 0 }, { 800, 200 }, 3, corner, hit);
	check(p.x <= -2.99 && p.y <= 47.01 && hit.count == 2, "high-speed disk remains on original side of both thin faces");
	hit.count = 0;
	p = slide_disk({ -25, -23 }, { 25, -23 }, 4, { { { 0, -20 }, { 0, 20 } } }, hit);
	check(hit.count == 1 && (p - Vec{ 0, -20 }).length() >= 3.99 && p.y < -23, "glancing sweep around a rounded endpoint");
}
void motion_checks(int hz) {
	const double dt = 1.0 / hz;
	const Vec down{ 0, 450 };
	std::vector<Surface> floor{ { { -3000, 650 }, { 3000, 650 } } };
	Body body(humanoid());
	body.reset({ 100, 600 });
	auto run = [&](int n, Input input) {
		for (int i = 0; i < n; ++i) {
			body.step(dt, down, floor, input);
		}
	};
	run(hz * 3, {});
	auto standing = body.state();
	check(standing.supported && body.particles()[1].p.y < body.particles()[0].p.y - 12, "stands upright on feet");
	run(hz, { 1 });
	const double distance = body.state().center.x - standing.center.x;
	const double launch = body.state().center.y;
	double top = launch;
	for (int i = 0; i < hz; ++i) {
		body.step(dt, down, floor, { 0, true });
		top = std::min(top, body.state().center.y);
	}
	std::cout << hz << " Hz: run " << distance << " px, jump " << launch - top << " px, standing error " << standing.max_stretch << " px\n";
	check(distance > 80 && launch - top > 25, "responsive ground drive and takeoff");
	run(2 * hz, {});
	run(hz, { 1, false, false, true });
	check(body.motor_authority() == 0 && body.state().max_stretch < 3, "relaxed structure holds its links");
	for (const Joint &j : body.rig().joints) {
		const auto &p = body.particles();
		const Vec ab = p[j.b].p - p[j.a].p, bc = p[j.c].p - p[j.b].p;
		const double offset = std::remainder(std::atan2(ab.cross(bc), ab.dot(bc)) - j.rest, 2 * std::acos(-1.0));
		check(offset >= j.lower - .07 && offset <= j.upper + .07, "passive anatomy still limits a spinning ragdoll");
	}
	run(4 * hz, {});
	check(body.state().supported && body.motor_authority() > .99, "release restores foot support");
	const double standing_hip = body.particles()[body.rig().hip].p.y;
	run(2 * hz, {0, false, true});
	check(body.particles()[body.rig().hip].p.y > standing_hip + 3, "crouch lowers the physical pelvis");
}
void vectors_and_perf() {
	Body body(humanoid());
	body.impulse({ 1200, -240 });
	for (int i = 0; i < 180; ++i) {
		body.step(1. / 120, {}, {}, { 0, false, false, true });
	}
	check((body.state().velocity - Vec{ 1200, -240 }).length() < .1, "fast zero-G drift retains momentum");
	auto terrain = playground();
	body.reset({ 800, 440 });
	std::vector<double> times;
	double peak_error = 0;
	for (int i = 0; i < 1800; ++i) {
		Vec dirs[] = { { 0, 450 }, { 450, 0 }, { 0, -450 }, { -450, 0 }, {} };
		Input input{ std::sin(i * .04), i % 113 == 0, i % 240 < 60, i % 173 < 45 };
		const auto t = std::chrono::steady_clock::now();
		body.step(1. / 120, dirs[(i / 360) % 5], terrain, input);
		times.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count());
		peak_error = std::max(peak_error, body.state().max_stretch);
		for (const auto &p : body.particles()) {
			check(std::isfinite(p.v.length()) && p.v.length() < 12000, "finite bounded mixed-gravity trace");
		}
	}
	std::sort(times.begin(), times.end());
	std::cout << "1 body, " << terrain.size() << " surfaces, 1800 ticks: median " << times[900] << " us, p95 " << times[1710]
			  << " us, worst " << times.back() << " us, max bone error " << peak_error << " px\n";
}

void backflip_to_walk(int hz) {
	const std::vector<Surface> floor{ { { -4000, 650 }, { 4000, 650 } } };
	const Vec gravity{ 0, 450 };
	const double dt = 1.0 / hz, tau = 2 * std::acos(-1.0);
	const double release = .075 + (hz == 120 ? .24 : .30);
	Body body(humanoid());
	body.reset({ 0, 610 });
	for (int i = 0; i < 2 * hz; ++i) body.step(dt, gravity, floor, {});
	double previous_angle = body.state().orientation, rotation = 0, landing_rotation = 0;
	int walking_ticks = 0;
	bool airborne = false, landed = false;
	double walked_at = 0;
	for (int i = 0; i < 2 * hz; ++i) {
		const double t = i * dt;
		const bool relax = t >= .075 && t < release;
		const Vec previous_center = body.state().center;
		body.step(dt, gravity, floor, { relax ? -1.0 : double(t > release), i < hz/3, false, relax });
		const auto &state = body.state();
		check((state.center - previous_center).length() < 420 * dt, "continuous center during flip and recovery");
		rotation += std::remainder(state.orientation - previous_angle, tau);
		previous_angle = state.orientation;
		if (!state.supported) airborne = true;
		if (airborne && state.supported && !landed) {
			landed = true;
			landing_rotation = rotation;
		}
		const auto &rig = body.rig();
		const bool upright = body.particles()[rig.hip].p.y - body.particles()[rig.chest].p.y > 13;
		walking_ticks = landed && state.supported && upright && state.velocity.x > 65 ? walking_ticks + 1 : 0;
		if (walking_ticks == 5) {
			walked_at = (i + 1) * dt;
			break;
		}
	}
	check(landing_rotation <= -tau && walked_at > 0 && walked_at < 1.6, "full airborne backflip into sustained forward walking");
	std::cout << hz << " Hz backflip: " << -landing_rotation * 360 / tau << " deg by boot contact, walking at " << walked_at << " s\n";
}

void hand_plant_checks(int hz) {
	const double dt = 1.0 / hz;
	const Input grip{ 0, false, false, false, true };
	std::vector<Surface> ledge{ { { 12, -12 }, { 25, -12 }, {}, true } };
	Rig rotated = humanoid();
	for (auto &p : rotated.points) p.rest = p.rest.perp();
	const std::vector<Surface> wall{ { ledge[0].a.perp(), ledge[0].b.perp(), {}, true } };
	Body body(humanoid());
	Body sideways(rotated);
	body.impulse({ 0, 40 });
	sideways.impulse({ -40, 0 });
	bool palm_contact = false, reached = false;
	for (int i = 0; i < hz && !body.hand_plant().attached; ++i) {
		std::array<bool, 2> touching{};
		for (int a = 0; a < int(touching.size()); ++a) {
			touching[a] = body.contacts()[body.rig().arms[a].hand].count > 0;
		}
		body.step(dt, {}, ledge, grip);
		sideways.step(dt, {}, wall, grip);
		const auto &plant = body.hand_plant();
		check(plant.attached == sideways.hand_plant().attached && (body.state().center.perp() - sideways.state().center).length() < .01,
				"rotating the rig and ledge preserves palm acquisition");
		if (plant.attached) palm_contact = touching[plant.arm];
		else if (plant.arm >= 0) reached = true;
	}
	check(palm_contact && reached, "reaching precedes a real palm contact on the marked ledge");
	if (!body.hand_plant().attached) return;
	Body tumble = body;
	tumble.step(dt, {}, ledge, { 0, false, false, true, true });
	check(!tumble.hand_plant().attached && tumble.motor_authority() < 1, "X interrupts a planted arm");

	// Remove external contacts for one step to isolate what releasing E does to momentum.
	Body release = body;
	release.impulse({ 140, -80 });
	const Vec velocity_before = release.state().velocity + Vec{ 140, -80 };
	release.step(dt, {}, {}, {});
	check(!release.hand_plant().attached && (release.state().velocity - velocity_before).length() < .001, "free release preserves linear momentum");

	body.tuning.grip_force = 10;
	body.impulse({ 100, -350 });
	for (int i = 0; i < hz/2 && !body.hand_plant().overloaded; ++i) body.step(dt, {}, ledge, grip);
	check(body.hand_plant().overloaded && !body.hand_plant().attached, "overloaded finite grip slips");
	body.step(dt, {}, ledge, grip);
	check(body.hand_plant().overloaded, "held E leaves a slipped grip disarmed");
	body.step(dt, {}, ledge, {});
	check(!body.hand_plant().overloaded, "release rearms a slipped grip");

	ledge[0].handhold = false;
	body.reset({});
	body.impulse({ 0, 40 });
	Body ordinary = body;
	for (int i = 0; i < hz; ++i) {
		body.step(dt, {}, ledge, grip);
		ordinary.step(dt, {}, ledge, {});
		check(body.hand_plant().arm < 0 && (body.state().center - ordinary.state().center).length() < 1e-9, "E leaves ordinary contact alone");
	}
}

void rotation_and_materials() {
	const Vec down{ 0, 450 };
	auto floor = std::vector<Surface>{ { { -2000, 650 }, { 2000, 650 } } };
	auto wall = floor;
	wall[0].a = wall[0].a.perp();
	wall[0].b = wall[0].b.perp();
	Rig rotated = humanoid();
	for (auto &p : rotated.points) {
		p.rest = p.rest.perp();
	}
	Body a(humanoid()), b(rotated);
	a.reset({ 100, 600 });
	b.reset(Vec{ 100, 600 }.perp());
	for (int i = 0; i < 450; ++i) {
		Input input{ double(i > 180), i > 230 && i < 263, false, i >= 310 && i < 330 };
		a.step(1. / 120, down, floor, input);
		b.step(1. / 120, down.perp(), wall, input);
		if (i == 150) {
			check(b.state().supported && b.state().support_normal.x > .98, "boot support on a vertical wall in sideways gravity");
		}
		check((a.state().center.perp() - b.state().center).length() < .01, "rotating the room and gravity rotates the trajectory");
	}
	auto distance = [&](Material mat) {
		floor[0].material = mat;
		a.reset({ 0, 600 });
		for (int i = 0; i < 240; ++i) {
			a.step(1. / 120, down, floor, {});
		}
		const double x = a.state().center.x;
		for (int i = 0; i < 60; ++i) {
			a.step(1. / 120, down, floor, { 1 });
		}
		return a.state().center.x - x;
	};
	const double hard = distance({}), slick = distance({ .07, .045, 0 });
	check(hard > slick * 1.5, "boot traction differs on slippery material");
	std::cout << "First half second on ordinary / slick floor: " << hard << " / " << slick << " px\n";

	// Start sideways in a slot too short for the requested standing pose.
	const std::vector<Surface> slot{ { { -300, -20 }, { 300, -20 } }, { { -300, 34 }, { 300, 34 } } };
	b.reset({ 0, 4 });
	for (int i = 0; i < 480; ++i) {
		b.step(1. / 120, down, slot, { 0, false, i > 200, i > 100 && i < 200 });
		check(b.state().motor_use <= 1.00001 && b.state().max_stretch < 4, "obstructed motor stays finite and capped");
		for (const Point &p : b.particles()) {
			check(p.p.y >= -20 + p.radius - .03 && p.p.y <= 34 - p.radius + .03, "remains inside the slot");
		}
	}
}
} //namespace
int main() {
	distance_checks();
	collision_checks();
	motion_checks(120);
	motion_checks(60);
	for (int hz : { 120, 60 }) {
		backflip_to_walk(hz);
		hand_plant_checks(hz);
	}
	rotation_and_materials();
	vectors_and_perf();
	std::cout << failures << " failures\n";
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
