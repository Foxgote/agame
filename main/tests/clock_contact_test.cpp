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
			require(std::abs(b.pos.y - 555) < .01, "missed the middle platform on the way down");
			require(air_steps >= 75 && air_steps <= 81, "96 px descent changed duration");
			return;
		}
	}
	require(false, "run-off never landed");
}

int main() {
	snagged_hand();
	descending_ledge();
	std::cout << "Platform contact checks passed\n";
}
