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

void forward_air_roll_checks(int hz) {
	const double dt = 1.0 / hz;
	auto spin_after_roll = [&](int facing, double move, double forward_scale) {
		Body body(humanoid());
		body.enable_armed();
		body.reset({});
		auto *armed = body.armed_control();
		armed->facing = facing;
		armed->tuning.turn_speed = 0;
		armed->tuning.mouse_sweep_assist = false;
		armed->tuning.forward_air_roll_scale = forward_scale;
		for (int i = 0; i < hz / 3; ++i) {
			body.step(dt, { 0, 450 }, {}, { move, false, false, true });
		}
		return body.state().spin;
	};
	const double forward_right = std::abs(spin_after_roll(1, 1, .35));
	const double full_forward_right = std::abs(spin_after_roll(1, 1, 1));
	const double backward_right = std::abs(spin_after_roll(1, -1, .35));
	const double full_backward_right = std::abs(spin_after_roll(1, -1, 1));
	const double forward_left = std::abs(spin_after_roll(-1, -1, .35));
	const double backward_left = std::abs(spin_after_roll(-1, 1, .35));
	check(forward_right < full_forward_right * .5 && forward_left < backward_left * .5,
			"forward A/D input reduces relaxed air-roll authority for either facing");
	check(std::abs(backward_right - full_backward_right) < .05,
			"backward A/D input keeps full relaxed air-roll authority");
}

void relax_release_wall_jump(int hz) {
	const double dt = 1.0 / hz;
	const Vec gravity{ 0, 450 };
	const std::vector<Surface> wall{ { { 250, 170 }, { 250, 900 }, {}, false, true } };
	Rig wall_rig = humanoid();
	for (auto &point : wall_rig.points) point.rest.x = -point.rest.x;
	for (auto &joint : wall_rig.joints) {
		const double lower = joint.lower;
		joint.lower = -joint.upper;
		joint.upper = -lower;
		joint.rest = -joint.rest;
	}
	Body body(wall_rig);
	body.enable_armed();
	body.reset({ 235, 500 });
	body.step(dt, gravity, wall, {});
	check(body.armed_state()->wall < 0, "ordinary airborne recovery does not gain a wall-cling window");
	const Input relax{ 0, false, false, true };
	body.step(dt, gravity, wall, relax);
	body.step(dt, gravity, wall, relax);
	check(body.armed_state()->wall < 0, "holding X suppresses wall cling");
	for (int i = 0; i < hz / 2 &&
			(body.armed_state()->wall < 0 || !body.armed_state()->hand_contact || !body.armed_state()->foot_contact); ++i) {
		body.step(dt, gravity, wall, {});
	}
	const auto *armed = body.armed_state();
	check(armed->wall == 0 && armed->hand_contact && armed->foot_contact && armed->phase == ArmedPhase::Brace,
			"releasing X permits a valid hand-and-foot wall cling during recovery");
	if (armed->wall < 0 || !armed->hand_contact || !armed->foot_contact) return;
	const int launches = armed->launches;
	for (int i = 0; i < hz / 5 && body.armed_state()->launches == launches; ++i) {
		body.step(dt, gravity, wall, { 0, i == 0 });
	}
	armed = body.armed_state();
	check(armed->launches == launches + 1 && armed->phase == ArmedPhase::Push &&
			body.state().velocity.x < 0 && body.state().velocity.y < 0,
			"fresh jump input launches from the post-X wall cling");
	for (int i = 0; i < hz / 3 && armed->phase != ArmedPhase::Air; ++i) {
		body.step(dt, gravity, wall, {});
		armed = body.armed_state();
	}
	check(armed->phase == ArmedPhase::Air && !armed->recovering,
			"wall jump transitions from push to active air instead of recovery prepare");
}

void armed_shot_boost_checks(int hz) {
	const double dt = 1.0 / hz;
	const Vec gravity{ 0, 450 }, up{ 0, -1 };
	const std::vector<Surface> floor{ { { -1000, 650 }, { 1000, 650 } } };
	Body body(humanoid());
	body.enable_armed();
	body.reset({ 100, 610 });
	for (int i = 0; i < 3 * hz; ++i) body.step(dt, gravity, floor, {});
	auto *armed = body.armed_control();
	armed->tuning.mouse_sweep_assist = false;
	check(armed->self_boost_charge > .99 && body.state().supported,
			"standing replenishes gun self-boost charge");
	check(!body.apply_shot_boost({ 1, 0 }, up), "grounded shots cannot self-boost");
	for (int i = 0; i < hz / 6 && body.state().supported; ++i) {
		body.step(dt, gravity, floor, { 0, true });
	}
	for (int i = 0; i < hz / 6 && body.state().supported; ++i) {
		body.step(dt, gravity, floor, {});
	}
	check(armed->phase == ArmedPhase::Air && !body.state().supported && body.state().velocity.dot(up) > 0,
			"jump creates rising airborne state before X updates");
	if (armed->phase != ArmedPhase::Air || body.state().supported || body.state().velocity.dot(up) <= 0) return;

	const double charge = armed->self_boost_charge;
	Body baseline = body;
	const Vec direction{ .6, -.8 };
	Body x_held = body;
	check(body.apply_shot_boost(direction, up), "rising jump shot self-boosts without X");
	x_held.step(dt, gravity, floor, { 0, false, false, true });
	check(x_held.apply_shot_boost(direction, up), "rising jump shot also self-boosts while X is held");
	body.step(dt, gravity, floor, { 0, false, false, true });
	baseline.step(dt, gravity, floor, { 0, false, false, true });
	const Vec delta = body.state().velocity - baseline.state().velocity;
	check(delta.dot(direction) > 90 && std::abs(delta.cross(direction)) < .1,
			"self-boost velocity follows the gun aim direction");
	check(body.armed_state()->self_boosts == 1 && body.armed_state()->self_boost_charge < charge,
			"firing spends charge and records one self-boost");
}

void armed_x_momentum_checks(int hz) {
	const double dt = 1.0 / hz;
	const Vec gravity{ 0, 450 };
	const std::vector<Surface> floor{ { { -1000, 650 }, { 1000, 650 } } };
	Body airborne(humanoid());
	airborne.enable_armed();
	airborne.reset({ 100, 610 });
	for (int i = 0; i < 3 * hz; ++i) airborne.step(dt, gravity, floor, {});
	airborne.step(dt, gravity, floor, { 1, true });
	airborne.step(dt, gravity, floor, { 1 });
	if (airborne.state().supported || airborne.state().velocity.y >= 0) {
		check(false, "jump is airborne before X momentum test");
		return;
	}

	Body x_fall = airborne;
	Body no_x = airborne;
	x_fall.step(dt, gravity, floor, { 0, false, false, true });
	no_x.step(dt, gravity, floor, {});
	const Vec velocity_delta = x_fall.state().velocity - no_x.state().velocity;
	check(velocity_delta.length() < 12,
			"pressing X preserves jump momentum apart from gravity and external contact");
	check(x_fall.armed_state()->phase == ArmedPhase::Relax,
			"X enters the loose fall state instead of the recovery pose");
	const double angle_delta = std::remainder(
			x_fall.state().orientation - no_x.state().orientation, 6.283185307179586);
	check(std::abs(angle_delta) < .1,
			"X entry does not add an artificial body rotation");
	for (int i = 0; i < hz / 2; ++i) {
		x_fall.step(dt, gravity, floor, { 0, false, false, true });
		no_x.step(dt, gravity, floor, {});
	}
	check(x_fall.state().velocity.x < no_x.state().velocity.x - 20,
			"holding X gradually bleeds horizontal momentum like the Clockwork fall state");
}

void armed_x_air_acceleration_checks(int hz) {
	const double dt = 1.0 / hz;
	const Vec gravity{ 0, 450 };
	const std::vector<Surface> floor{ { { -1000, 650 }, { 1000, 650 } } };
	Body airborne(humanoid());
	airborne.enable_armed();
	airborne.reset({ 100, 610 });
	for (int i = 0; i < 3 * hz; ++i) airborne.step(dt, gravity, floor, {});
	airborne.step(dt, gravity, floor, { 0, true });
	airborne.step(dt, gravity, floor, {});
	if (airborne.state().supported || airborne.state().velocity.y >= 0) {
		check(false, "jump is airborne before X air-acceleration test");
		return;
	}

	Body boosted_x = airborne, neutral_x = airborne;
	Body boosted_no_x = airborne, neutral_no_x = airborne;
	boosted_x.armed_control()->tuning.relax_air_acceleration = 300;
	boosted_no_x.armed_control()->tuning.relax_air_acceleration = 300;
	for (int i = 0; i < hz * 7 / 10; ++i) {
		boosted_x.step(dt, gravity, floor, { 1, false, false, true });
		neutral_x.step(dt, gravity, floor, { 1, false, false, true });
		boosted_no_x.step(dt, gravity, floor, { 1 });
		neutral_no_x.step(dt, gravity, floor, { 1 });
	}
	check(boosted_x.state().center.x - neutral_x.state().center.x > 40,
			"X and directional input add horizontal air acceleration");
	check(std::abs(boosted_no_x.state().center.x - neutral_no_x.state().center.x) < .01,
			"X air acceleration remains inactive when X is released");
}

void armed_relax_recovery_checks(int hz) {
	const double dt = 1.0 / hz;
	const Vec gravity{ 0, 450 };
	const std::vector<Surface> floor{ { { -1000, 650 }, { 1000, 650 } } };
	Body body(humanoid());
	body.enable_armed();
	body.reset({ 100, 610 });
	for (int i = 0; i < 3 * hz; ++i) body.step(dt, gravity, floor, {});
	body.step(dt, gravity, floor, { 0, true });
	body.step(dt, gravity, floor, {});
	if (body.state().supported || body.state().velocity.y >= 0) {
		check(false, "jump is airborne before X recovery test");
		return;
	}

	for (int i = 0; i < hz / 4; ++i) {
		const Vec cursor = body.state().center + Vec{ 0, 200 };
		body.step(dt, gravity, floor, { 0, false, false, true, false, cursor });
	}
	const double spin_before_release = std::abs(body.state().spin);
	check(spin_before_release > 2, "X input can establish a tumbling state");
	const auto relax_targets = body.pose_targets();
	body.step(dt, gravity, floor, {});
	double release_pose_error = 0;
	for (int i = 0; i < 8; ++i) {
		release_pose_error += std::abs(std::remainder(body.pose_targets()[i] - relax_targets[i], 6.283185307179586));
	}
	release_pose_error /= 8;
	check(!body.state().supported && body.armed_state()->has_relax_pose && release_pose_error < .1,
			"releasing X in the air retains the relaxed body pose instead of snapping to Prepare");
	for (int i = 1; i < 2 * hz; ++i) body.step(dt, gravity, floor, {});
	check(std::abs(body.state().spin) < 1,
			"releasing X without steering brakes spin during recovery");
	check(!body.armed_state()->recovering && !body.armed_state()->has_relax_pose,
			"recovery pose can right the body after X is released");
}

void self_collision_checks() {
	Rig overlapping;
	overlapping.points.resize(12);
	overlapping.points[0] = { { 0, 0 }, 0, 5 };
	overlapping.points[1] = { { 20, 0 }, 1, 5 };
	for (int i = 2; i < int(overlapping.points.size()); ++i) {
		overlapping.points[i] = { { 100 + 30.0 * i, 100 }, 0, 1 };
	}
	overlapping.hip = 0;
	overlapping.chest = 1;
	overlapping.feet = { 5, 7 };
	Body separated(overlapping);
	separated.enable_armed();
	separated.armed_control()->tuning.atom_self_collision = true;
	separated.impulse({ -2000, 0 });
	separated.step(1.0 / 120, {}, {}, { 0, false, false, true });
	check((separated.particles()[1].p - separated.particles()[0].p).length() >= 10 - .01,
			"non-linked atoms cannot collapse into each other");

	overlapping.links.push_back({ 0, 1, 20, .00000015, 1 });
	Body linked(overlapping);
	linked.enable_armed();
	linked.armed_control()->tuning.atom_self_collision = true;
	linked.impulse({ -2000, 0 });
	linked.step(1.0 / 120, {}, {}, { 0, false, false, true });
	check((linked.particles()[1].p - linked.particles()[0].p).length() > 19,
			"self-collision does not fight a linked bone");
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
		forward_air_roll_checks(hz);
		relax_release_wall_jump(hz);
		armed_shot_boost_checks(hz);
		armed_x_momentum_checks(hz);
		armed_x_air_acceleration_checks(hz);
		armed_relax_recovery_checks(hz);
		self_collision_checks();
		hand_plant_checks(hz);
	}
	rotation_and_materials();
	vectors_and_perf();
	std::cout << failures << " failures\n";
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
