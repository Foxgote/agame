#include "overhaul/clockwork_exact_projection.h"
#include "overhaul/solver.h"
#include "pb2_body.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>

namespace exact=overhaul::clockwork_exact;
static bool same(double a,double b) { return a==b; }
static bool same(overhaul::Vec a,pb2::Vec b) { return same(a.x,b.x)&&same(a.y,b.y); }

static int chain_parity() {
	std::mt19937_64 rng(0xC10C2026);
	std::uniform_real_distribution<double> shift(-120,120), speed(-20,20);
	size_t trials=0;
	for (double scale:{.25,.5,1.0}) {
		for (int i=0;i<4096;++i) {
			pb2::Body reference({640,400});
			reference.lite=false;
			reference.tick_scale=scale;
			std::array<exact::Particle<overhaul::Vec>,exact::Count> candidate{};
			for (int j=0;j<exact::Count;++j) {
				auto &atom=reference.atoms[j];
				atom.pos += pb2::Vec{shift(rng),shift(rng)};
				atom.velocity={speed(rng),speed(rng)};
				candidate[j]={{atom.pos.x,atom.pos.y},{atom.velocity.x,atom.velocity.y}};
			}
			reference.solve({});
			exact::project(candidate,scale,false,[](int,int){return true;},
				[](overhaul::Vec){return false;});
			for (int j=0;j<exact::Count;++j) {
				if (!same(candidate[j].position,reference.atoms[j].pos) ||
						!same(candidate[j].velocity,reference.atoms[j].velocity)) {
					std::cerr<<std::setprecision(17)<<"CHAIN FAIL trial "<<trials
						<<" scale "<<scale<<" atom "<<j<<" position "
						<<candidate[j].position.x<<','<<candidate[j].position.y<<" vs "
						<<reference.atoms[j].pos.x<<','<<reference.atoms[j].pos.y
						<<" velocity "<<candidate[j].velocity.x<<','<<candidate[j].velocity.y
						<<" vs "<<reference.atoms[j].velocity.x<<','<<reference.atoms[j].velocity.y<<'\n';
					return 1;
				}
			}
			++trials;
		}
	}
	std::cout<<"PASS exact unconstrained-room chain positions and velocities: "<<trials
		<<" trials, 30/60/120 Hz, non-lite reference\n";
	return 0;
}

// This gate intentionally measures actual candidate physics rather than its
// compatibility telemetry. It is expected to fail for the current v1 body.
// Do not relax tolerances or add post-step copies to make it pass.
static int full_parity() {
	constexpr int map[exact::Count]={0,5,7,9,11,1,2,3};
	pb2::Body reference({640,645}), distant({8000,8000});
	reference.lite=false;
	reference.tick_scale=.25;
	overhaul::Body candidate(overhaul::humanoid());
	candidate.enable_armed();
	candidate.armed_control()->tuning.clockwork_controller=true;
	candidate.reset({640,611});
	const pb2::Room room{{-5000,646,10000,1000}};
	const std::vector<overhaul::Surface> terrain{{{-5000,646},{5000,646}}};
	bool failed=false;
	double max_position=0,max_velocity=0,max_angle=0;
	int first=-1;
	auto check=[&](int tick){
		for(int i=0;i<exact::Count;++i){
			const auto &r=reference.atoms[i];
			const auto &p=candidate.particles()[map[i]];
			const double ep=std::hypot(p.p.x-r.pos.x,p.p.y-r.pos.y);
			const double ev=std::hypot(p.v.x-r.velocity.x*30,p.v.y-r.velocity.y*30);
			max_position=std::max(max_position,ep);max_velocity=std::max(max_velocity,ev);
			if((ep!=0||ev!=0)&&first<0){
				first=tick;
				std::cerr<<std::setprecision(17)<<"FIRST FULL MISMATCH tick "<<tick<<" atom "<<i
					<<" position error "<<ep<<" px, velocity error "<<ev<<" px/s\n";
			}
			failed |= ep!=0 || ev!=0;
		}
		// Compare orientations of every endpoint-defined visible limb chord.
		constexpr int chords[][2]={{0,1},{0,2},{0,5},{5,3},{5,4},{5,6},{6,7}};
		for(const auto &c:chords){
			const auto r=reference.atoms[c[1]].pos-reference.atoms[c[0]].pos;
			const auto p=candidate.particles()[map[c[1]]].p-candidate.particles()[map[c[0]]].p;
			const double angle=std::abs(std::remainder(std::atan2(p.y,p.x)-std::atan2(r.y,r.x),
				6.2831853071795864769));
			max_angle=std::max(max_angle,angle);failed |= angle!=0;
		}
		if(reference.stand!=candidate.state().supported){
			if(!failed)std::cerr<<"FIRST FULL MISMATCH support at tick "<<tick<<'\n';
			failed=true;
		}
	};
	check(0);
	for(int tick=1;tick<=720;++tick){
		pb2::Controls old;
		overhaul::Input in;
		old.move=in.move=tick>240&&tick<410?1:0;
		old.jump=in.jump=tick>=300&&tick<312;
		old.fall=in.relax=tick>=312&&tick<380;
		// Shared world-space cursor samples, not a body-relative correction.
		const double theta=tick>=312&&tick<380?-(tick-312)*.055:-.5;
		old.aim={640+120*std::cos(theta),550+120*std::sin(theta)};
		in.cursor={old.aim.x,old.aim.y};
		reference.integrate(room,false);
		reference.solve(room);
		reference.control(old,room,{&distant,&distant});
		reference.constrain_atom_motion(room);
		candidate.step(1.0/120,{0,450},terrain,in);
		check(tick);
	}
	std::cout<<"FULL parity "<<(failed?"FAIL":"PASS")<<": max position error "<<max_position
		<<" px, velocity error "<<max_velocity<<" px/s, chord angle error "<<max_angle<<" rad\n";
	return failed?1:0;
}
int main(int argc,char **argv){
	if(argc==2 && std::string(argv[1])=="--full")return full_parity();
	return chain_parity();
}
