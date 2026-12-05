#include "overhaul/solver.h"
#include "pb2_body.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {
constexpr double dt = 1.0 / 120;
void require(bool value, const char *message) {
	if (!value) {
		std::cerr << "FAIL: " << message << '\n';
		std::exit(1);
	}
}
void finite(const overhaul::Body &b) {
	for (const auto &p : b.particles()) {
		require(std::isfinite(p.p.x) && std::isfinite(p.p.y) &&
			std::isfinite(p.v.x) && std::isfinite(p.v.y), "nonfinite particle");
	}
}
overhaul::Body make_body(bool carry) {
	overhaul::Body b(overhaul::humanoid());
	b.enable_armed();
	b.armed_control()->tuning.clockwork_controller = true;
	b.armed_control()->tuning.clockwork_low_carry = carry;
	b.reset({640, 611});
	return b;
}
void flight_invariants() {
	auto b = make_body(false);
	overhaul::Input in;
	in.relax = true;
	in.cursor = {800, 500};
	b.impulse({130, -240});
	for (int i = 0; i < 60; ++i) {
		b.step(dt, {0, 450}, {}, in);
		finite(b);
		require(!b.armed_state()->clockwork_root_active, "new mode ran a shadow root");
	}
	require(std::abs(b.state().velocity.x - 130) < .001, "internal freefall drive changed horizontal COM");
	require(std::abs(b.state().velocity.y - (-240 + 450 * .5)) < .001, "freefall lost gravity or generated vertical COM impulse");
	require(b.armed_state()->clockwork_carry_events == 0, "disabled carry ran");

	auto c = make_body(true);
	c.impulse({130, -240});
	c.step(dt, {0, 450}, {}, in);
	require(c.armed_state()->clockwork_carry_events == 1, "first X did not convert Low travel");
	require(std::abs(c.state().velocity.x - 162.5) < .001, "incorrect one-time Low carry conversion");
	in.relax = false;
	c.step(dt, {0, 450}, {}, in);
	in.relax = true;
	for (int i = 0; i < 40; ++i) {
		in.relax = i % 2 == 0;
		c.step(dt, {0, 450}, {}, in);
		finite(c);
	}
	require(c.armed_state()->clockwork_carry_events == 1, "repeated airborne X generated extra boosts");
	require(std::abs(c.state().velocity.x - 162.5) < .001, "repeat X changed horizontal COM");
	require(std::abs(c.state().velocity.y - (-300 + 562.5 * 42 * dt)) < .001,
		"Low carry gravity or momentum mismatch");
}
void comparison(double move, bool use_x, bool carry) {
	pb2::Body ref({640,645}), distant({8000,8000});
	ref.lite = false;
	ref.tick_scale = .25;
	const pb2::Room room{{-5000,646,10000,1000}};
	auto b = make_body(carry);
	const std::vector<overhaul::Surface> terrain{{{-5000,646},{5000,646}}};
	pb2::Controls old;
	overhaul::Input input;
	double ref_min = 1e9, xp_min = 1e9, stretch = 0;
	for (int tick = 0; tick < 720; ++tick) {
		old.move = input.move = tick >= 240 && tick < 400 ? move : 0;
		old.jump = input.jump = tick >= 300 && tick < 312;
		old.fall = input.relax = use_x && tick >= 312 && tick < 380;
		const double angle = tick >= 312 && tick < 380 ? -(tick-312)*.055 : -.5;
		old.aim = ref.atoms[pb2::BODY].pos + pb2::Vec{std::cos(angle),std::sin(angle)}*120;
		input.cursor = b.particles()[1].p + overhaul::Vec{std::cos(angle),std::sin(angle)}*120;
		ref.integrate(room,false);
		ref.solve(room);
		ref.control(old,room,{&distant,&distant});
		ref.constrain_atom_motion(room);
		b.step(dt,{0,450},terrain,input);
		finite(b);
		stretch = std::max(stretch,b.state().max_stretch);
		if (tick >= 300 && tick < 450) {
			ref_min = std::min(ref_min,ref.atoms[pb2::TOE].pos.y);
			xp_min = std::min(xp_min,b.particles()[0].p.y);
		}
		if (tick == 311 || tick == 312 || tick == 379 || tick == 380) {
			std::cout << "move=" << move << " X=" << use_x << " carry=" << carry << " tick=" << tick
				<< " clock hip=" << ref.atoms[pb2::TOE].pos.x << ',' << ref.atoms[pb2::TOE].pos.y
				<< " native hip velocity*30=" << ref.atoms[pb2::TOE].velocity.x*30 << ',' << ref.atoms[pb2::TOE].velocity.y*30
				<< " xp hip=" << b.particles()[0].p.x << ',' << b.particles()[0].p.y
				<< " xp COM velocity=" << b.state().velocity.x << ',' << b.state().velocity.y
				<< " xp spin=" << b.state().spin << '\n';
		}
	}
	std::cout << "case move=" << move << " X=" << use_x << " carry=" << carry
		<< " minimum hip y (absolute): clock=" << ref_min << " xp=" << xp_min
		<< " max stretch=" << stretch << " final support=" << b.state().supported
		<< " phase=" << overhaul::phase_names[int(b.armed_state()->phase)] << '\n';
}
}
int main() {
	flight_invariants();
	for (double move : {-1.0,0.0,1.0}) {
		comparison(move,false,false);
		comparison(move,true,false);
		comparison(move,true,true);
	}
	std::cout << "Clockwork XPBD flight invariants passed; comparison values are measurements, NOT parity assertions.\n";
}
