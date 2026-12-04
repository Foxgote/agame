#include "pb2_body.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace pb2;

static void require(bool ok, const char *reason) {
	if (!ok) {
		std::cerr << reason << '\n';
		std::exit(1);
	}
}

static void step(Body &b, const Room &room, const Controls &input) {
	Body distant({ 8000, 8000 });
	b.integrate(room, false);
	b.solve(room);
	b.control(input, room, { &distant, &distant });
	b.constrain_atom_motion(room);
}

static void snagged_hand() {
	// Player atoms at clock tick 18758: the leading hand is outside the
	// right corner and the other is pressed against the underside.
	Room room{ { 330, 554, 120, 18 } };
	Body b({ 460, 554 });
	b.lite = false;
	b.tick_scale = .25;
	b.stand = true;
	b.velocity = { -3.3, -10.1875 };
	const Vec positions[COUNT] = { { 463.6003, 550.4117 }, { 458.0290, 573.1903 }, { 457.9629, 573.7843 },
		{ 455.1916, 562.3041 }, { 452.1438, 575.0001 }, { 454.7318, 527.0932 }, { 454.4048, 529.0539 }, { 452.1793, 519.7025 } };
	const Vec velocities[COUNT] = { { 2.6486, -13.7333 }, { -13.4313, -14.0588 }, { -5.1285, -12.8843 },
		{ 3.3821, -6.9427 }, { .0167, 0 }, { 1.1516, -10.2950 }, { -1.0491, -9.5211 }, { -2.0837, -11.2790 } };
	for (int i = 0; i < COUNT; ++i) {
		b.atoms[i].pos = b.atoms[i].stored = positions[i];
		b.atoms[i].velocity = velocities[i];
	}
	Controls input;
	input.move = -1;
	input.blades = true;
	input.aim = { 677, 291 };
	for (int t = 0; t < 84; ++t) {
		input.jump = t < 46;
		step(b, room, input);
		auto length = [&](Bone a, Bone z) { return (b.atoms[a].pos - b.atoms[z].pos).length(); };
		require(std::max(length(BODY, ARM1), length(BODY, ARM2)) <= 30.5, "arm pulled apart at lip");
		require(std::max(length(TOE, LEG1), length(TOE, LEG2)) <= 31.5, "leg pulled apart at lip");
		require(length(BODY, TOE) <= 23.5 && length(BODY, HEAD_START) <= 4.5 && length(HEAD_START, HEAD_END) <= 9.5,
				"spine or neck pulled apart at lip");
		for (const Atom &a : b.atoms) {
			require(trace_box(a.pos, {}, room[0], a.radius - .001) > 1, "atom inside platform");
		}
		for (const auto &s : b.segments()) {
			require(trace_box(s.from, s.to - s.from, room[0], -.01) > 1, "segment crosses platform");
		}
	}
	require(b.atoms[ARM2].pos.y < 551, "hand stayed underneath platform");
}

static void descending_ledge() {
	Room room{ { 506, 458, 122, 22 }, { 330, 554, 120, 18 }, { 207, 615, 96, 31 }, { 16, 646, 1248, 20 } };
	Body b({ 614.546, 459 });
	b.lite = false;
	b.tick_scale = .25;
	Controls input;
	input.aim = { 0, 450 };
	for (int i = 0; i < 90; ++i) {
		step(b, room, input);
	}
	input.move = -1;
	int air_steps = 0;
	for (int i = 0; i < 300; ++i) {
		step(b, room, input);
		if (!b.stand) {
			++air_steps;
		} else if (air_steps) {
			require(std::abs(b.pos.y - 616) < .01 && air_steps >= 98 && air_steps <= 102,
					"run-off must clear the middle lip and land on the lower step");
			return;
		}
	}
	require(false, "run-off never landed");
}

static void descending_foot_contact() {
	const Room room{{330, 554, 120, 18}};
	const Controls input{};
	Body distant({8000, 8000});
	auto replay = [&](Vec root, double vx, Vec left, Vec right, bool detached) {
		Body b(root);
		b.lite = false;
		b.tick_scale = .25;
		b.velocity = {vx, 9.75};
		if (detached) b.sever(LEG2, {});
		b.atoms[LEG1].pos = b.atoms[LEG1].stored = left;
		b.atoms[LEG2].pos = b.atoms[LEG2].stored = right;
		b.control(input, room, {&distant, &distant});
		return b;
	};
	// Last airborne sample before the false grounding in each December 3 capture.
	const auto first = replay({310.774591, 552.84375}, -8.786164, {286.768932, 540.800447}, {293.887878, 543.154963}, false);
	const auto second = replay({311.474197, 552.84375}, -8.786164, {287.47529, 540.935516}, {294.506248, 543.190631}, false);
	require(!first.stand && !second.stand && first.velocity.y > 9.75 && second.velocity.y > 9.75,
			"an empty platform lip arrested descent");
	const Vec sole{331, 548};
	require(replay({323, 552.84375}, -8, {300, 541}, sole, false).stand, "attached trailing foot missed the top");
	require(!replay({323, 552.84375}, -8, {300, 541}, sole, true).stand, "a severed foot grounded its former owner");
}

static void range_damage() {
	Body target;
	target.track_wounds = true;
	target.hit(BODY, target.atoms[BODY].pos, {60, 0}, 2.1, 1, {});
	require(std::abs(target.hp - 43.3) < .001 && std::abs(target.limb_hp[0] - 7.5) < .001 &&
			std::abs(target.blood[BODY] - 4.2) < .001, "single upgraded torso pellet differs from the Flash measurement");
	Body arm;
	Body upgraded;
	upgraded.track_wounds = true;
	upgraded.hit(ARM1, upgraded.atoms[ARM1].pos, {60, 0}, 2.1, 1, {});
	require(upgraded.is_detached(ARM1) && upgraded.is_detached(ARM2) && std::abs(upgraded.hp - 58) < .001,
			"arm region can break with positive main health");
	arm.track_wounds = true;
	for (int i = 0; i < 2; ++i) arm.hit(ARM1, arm.atoms[ARM1].pos, {60, 0}, .6, 1, {});
	require(!arm.is_detached(ARM1) && arm.limb_hp[3] == 10, "weak hits must accumulate before separation");
	arm.hit(ARM1, arm.atoms[ARM1].pos, {60, 0}, .6, 1, {});
	require(arm.is_detached(ARM1) && arm.is_detached(ARM2) && arm.wounds.back().broke, "third weak hit must break the region");
	require(std::abs(arm.blood[ARM1] - 3.6) < .001 && arm.blood[ARM1] == arm.blood[ARM2], "arm wounds must bleed on both arm atoms");
	Body blast;
	blast.track_wounds = true;
	blast.blast({22, -30}, 176, 12, 140, {});
	blast.blast({22, -30}, 176, 12, 140, {});
	require(blast.shot_hits == 0 && blast.broken_groups != 0, "BNG splash alone must break a region");
}

static void penetration() {
	Vec velocity{60, 0};
	double power = 2.1;
	Room thin{{100, 0, 18, 80}};
	require(resolve_surface_hit({100, 40}, {-1, 0}, thin, false, velocity, power) == SurfaceHit::pass &&
			std::abs(power - 1.47) < 1e-6, "ray passes a thin platform at reduced power");
	power = 2.1;
	Room thick{{100, 0, 80, 80}};
	require(resolve_surface_hit({100, 40}, {-1, 0}, thick, false, velocity, power) == SurfaceHit::stop, "thick cover stops a ray");
	velocity = {10, 55};
	require(resolve_surface_hit({100, 40}, {-1, 0}, thick, false, velocity, power) == SurfaceHit::bounce &&
			velocity.x == -10 && velocity.y == 55 && power == 1.05, "graze reflects the incoming velocity");
	power = .5;
	require(resolve_surface_hit({100, 40}, {-1, 0}, thin, true, velocity, power) == SurfaceHit::stop, "beam falls below cutoff at a wall");
}
static void recovery_trials() {
	Body distant({8000, 8000});
	const Room floor{{-200, 60, 400, 10}};
	Controls input;
	input.fall = true;
	input.aim = {200, 30};
	Body start({0, 60});
	start.lite = false;
	start.tick_scale = .25;
	start.velocity = {4, 0};
	start.atoms[TOE].velocity = {2, 0};
	auto on_press = [&](RecoveryTrial trial) {
		Body b = start;
		input.recovery = trial;
		b.control(input, floor, {&distant, &distant});
		return b;
	};
	const auto reference = on_press(RecoveryTrial::reference);
	const auto immediate = on_press(RecoveryTrial::immediate);
	require(reference.stability == -.1 && immediate.stability == -.1 && immediate.pos.x == start.atoms[TOE].pos.x &&
			reference.pos.x != immediate.pos.x, "only the immediate trial gates the upright motor on first press");
	require(on_press(RecoveryTrial::shallow).stability == -.05, "shallow voluntary deficit");
	start.stability = -.42;
	require(on_press(RecoveryTrial::shallow).stability == -.42, "tapping X cleared an existing impact");
	input.fall = false;
	auto recover = [&](RecoveryTrial trial, const Room &room) {
		Body b({0, 60});
		b.tick_scale = .25;
		b.stability = -.3;
		input.recovery = trial;
		b.control(input, room, {&distant, &distant});
		return b.stability;
	};
	require(recover(RecoveryTrial::faster_support, floor) > recover(RecoveryTrial::immediate, floor) &&
			recover(RecoveryTrial::faster_support, {}) == recover(RecoveryTrial::immediate, {}),
			"faster supported recovery should only increase the terrain-assisted gain");
}

static void inverted_platform_recovery() {
	// Trial 3, tick 9585. The feet are over the ledge and the head is below the pelvis.
	const Room room{{414, 270, 106, 18}};
	Body b({527.130401, 223.781974});
	b.lite = false;
	b.tick_scale = .25;
	b.stability = -.1;
	b.side = -1;
	b.sit = 1;
	b.velocity = Vec{-2.058072, .349350} * 4;
	const Vec positions[COUNT] = {{527.163199,254.501876}, {524.217730,223.574543}, {533.457356,224.147575},
		{542.981544,288.264038}, {552.967566,294.903545}, {528.985713,277.523409}, {529.091325,281.551424}, {528.919911,290.615542}};
	const Vec velocities[COUNT] = {{-2.045799,.290162}, {-3.392962,.312226}, {-3.143081,.062634},
		{-1.513299,.393137}, {-1.479088,.346137}, {-1.487233,.327426}, {-1.310504,.398888}, {.691418,.408414}};
	for (int i = 0; i < COUNT; ++i) {
		b.atoms[i].pos = b.atoms[i].stored = positions[i];
		b.atoms[i].velocity = velocities[i] * 4;
	}
	Controls in;
	in.recovery = RecoveryTrial::faster_support;
	in.move = -1;
	in.aim = {912, 526};
	int walking = 0;
	for (int i = 0; i < 150; ++i) {
		const Vec last_root = b.pos;
		const double last_torso = b.atoms[BODY].pos.y;
		step(b, room, in);
		require((b.pos - last_root).length() < 6, "recovering root teleported through the ledge");
		require(b.atoms[BODY].pos.y - last_torso < 4, "pose pulled the torso down after recovery");
		if (b.stand && b.atoms[BODY].pos.y + 8 < b.atoms[TOE].pos.y && b.pos.x < last_root.x) ++walking;
	}
	require(walking >= 10, "upside-down recovery failed to flow into walking");
}

static void rising_past_step() {
	// Tick 7302. The player jumped alongside the tall step, below its top face.
	const Room step_box{{1130, 560, 44, 86}};
	Body distant({8000, 8000});
	Body b({1119.9, 602.581586});
	b.lite = false;
	b.tick_scale = .25;
	b.velocity = Vec{.23, -1.45} * 4;
	Controls in;
	in.recovery = RecoveryTrial::faster_support;
	in.jump = true;
	in.move = 1;
	b.control(in, step_box, {&distant, &distant});
	require(!b.stand && b.pos.x <= 1120 && b.pos.y > 600 && b.velocity.y < 0,
			"a side contact put the jumping player on the top face");
}

static void walk_up_low_step() {
	const Box floor{16, 646, 1248, 20}, step_box{207, 615, 96, 31};
	const Room stairs{step_box, floor}; // Also exercise a different box order from Switchyard.
	Controls input;
	input.recovery = RecoveryTrial::faster_support;
	input.aim = {500, 560};
	auto walk = [&](const Room &room, int direction, bool duck = false, bool jump_midway = false) {
		Body b({direction > 0 ? 106.0 : 404.0, 646});
		b.lite = false;
		b.tick_scale = .25;
		input.crouch = duck;
		input.jump = false;
		input.move = 0;
		for (int i = 0; i < 70; ++i) step(b, room, input);
		input.move = direction;
		for (int i = 0; i < 240; ++i) {
			double y = b.pos.y;
			step(b, room, input);
			if (jump_midway && y - b.pos.y > 1 && !input.jump) {
				input.jump = true;
				step(b, room, input);
				require(b.velocity.y < -4, "jump input was lost partway up the step");
				return b;
			}
			require(y - b.pos.y <= 3.01, "step moved the root up in a single snap");
			if (b.ledges && (direction > 0 ? b.pos.x > 217 : b.pos.x < 293)) break;
		}
		require(!jump_midway, "jump test never reached the step");
		return b;
	};
	for (int direction : {-1, 1}) {
		auto b = walk(stairs, direction);
		require(b.ledges == 1 && b.stand && std::abs(b.pos.y - 616) < .01, "grounded walk failed at the 31 px step");
	}
	walk(stairs, 1, false, true);
	const Room low_ceiling{floor, step_box, {207, 516, 96, 24}};
	require(walk(low_ceiling, 1).ledges == 0, "walked up under an obstructed ceiling");
	require(walk(low_ceiling, 1, true).ledges == 1, "crouched stride ignored sufficient headroom");
	require(walk({floor, {207, 590, 96, 56}}, 1).ledges == 0, "walk treated a tall wall as a step");
	require(walk({{16, 646, 180, 20}, step_box}, 1).ledges == 0, "walk climbed across an unsupported gap");
}

int main() {
	walk_up_low_step();
	rising_past_step();
	inverted_platform_recovery();
	recovery_trials();
	penetration();
	range_damage();
	snagged_hand();
	descending_ledge();
	descending_foot_contact();
	std::cout << "Platform contact checks passed\n";
}
