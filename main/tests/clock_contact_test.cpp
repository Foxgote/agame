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
			std::cout << "First descent lands at " << b.pos.x << ", " << b.pos.y << " after " << air_steps << " ticks\n";
			require(b.pos.y > 600, "run-off caught the middle platform across a visible gap");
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
int main() {
	penetration();
	range_damage();
	snagged_hand();
	descending_ledge();
	descending_foot_contact();
	std::cout << "Platform contact checks passed\n";
}
