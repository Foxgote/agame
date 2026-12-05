#include "overhaul/solver.h"
#include "pb2_body.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>

namespace {
constexpr int map[8]={0,5,7,9,11,1,2,3};
constexpr int bends[4]={8,10,4,6};
const pb2::Room room{{-5000,646,10000,10000},{-5050,-2000,50,2646},{5000,-2000,50,2646}};
void require(bool ok,int tick,const char *what,int id=-1) {
	if(!ok){std::cerr<<"FAIL tick "<<tick<<" actor/point "<<id<<" "<<what<<"\n";std::exit(1);}
}
template<class A,class B> bool same(A a,B b){return a.x==b.x&&a.y==b.y;}
struct Oracle {
	std::array<pb2::Body,3> actors;
	explicit Oracle(pb2::Vec spawn):actors{pb2::Body(spawn),pb2::Body({-2000,646}),pb2::Body({3000,646})}{
		for(auto &b:actors){b.lite=false;b.tick_scale=.25;}
		actors[0].hp=actors[0].max_hp=500;
		actors[0].limb_hp.fill(420);
	}
	void step(const overhaul::Input &in){
		std::array<pb2::Controls,3> controls{};
		controls[0]={in.move,in.jump,in.crouch,in.relax,false,false,{in.cursor.x,in.cursor.y},.9};
		for(int i=1;i<3;++i){controls[i].aim=actors[0].atoms[pb2::BODY].pos;controls[i].grip=.9;}
		for(size_t i=0;i<actors.size();++i){
			for(size_t j=i+1;j<actors.size();++j)pb2::collide_bodies(actors[i],actors[j]);
			actors[i].integrate(room,false);
		}
		for(auto &b:actors)b.solve(room);
		for(int i=0;i<3;++i)actors[i].control(controls[i],room,{&actors[(i+1)%3],&actors[(i+2)%3]});
		for(auto &b:actors)b.constrain_atom_motion(room);
	}
};
void check(const Oracle &oracle,const overhaul::Body &body,int tick) {
	const auto *world=body.exact_state();
	require(world!=nullptr,tick,"profile missing");
	for(int actor=0;actor<3;++actor){
		const auto &r=oracle.actors[actor];const auto &c=world->bodies[actor];
		require(same(r.pos,c.pos)&&same(r.velocity,c.velocity),tick,"root",actor);
		require(r.stability==c.stability&&r.sit==c.sit&&r.side==c.side&&r.phase==c.phase&&r.boost==c.boost,tick,"controller state",actor);
		require(r.stand==c.stand&&r.ceiling==c.ceiling&&r.wall_hits==c.wall_hits&&r.connector_contacts==c.connector_contacts,tick,"contact state",actor);
		for(int i=0;i<8;++i){
			require(same(r.atoms[i].pos,c.atoms[i].pos)&&same(r.atoms[i].velocity,c.atoms[i].velocity)&&same(r.atoms[i].stored,c.atoms[i].stored),tick,"atom state",i);
			if(actor==0){
				const auto &p=body.particles()[map[i]];
				require(same(r.atoms[i].pos,p.p)&&same(r.atoms[i].velocity*30,p.v),tick,"published endpoint",i);
			}
		}
		const auto rs=r.segments();const auto cs=c.segments();
		for(size_t i=0;i<rs.size();++i){
			require(same(rs[i].from,cs[i].from)&&same(rs[i].to,cs[i].to),tick,"segment endpoint",int(i));
		}
		if(actor==0)for(int i=0;i<4;++i)require(same(rs[i*2].to,body.particles()[bends[i]].p),tick,"published bend",i);
	}
	require(body.state().supported==oracle.actors[0].stand,tick,"published support");
}
void run(pb2::Vec spawn,int mode){
	Oracle oracle(spawn);
	overhaul::Body body(overhaul::humanoid());
	body.enable_armed();
	body.armed_control()->tuning.clockwork_exact=true;
	body.reset({spawn.x,spawn.y-34});
	std::mt19937_64 rng(0xC10C2026+mode);
	overhaul::Input in;
	check(oracle,body,0);
	const int ticks=mode==3?20000:1800;
	for(int t=1;t<=ticks;++t){
		if(mode==0){in.relax=true;in.move=0;in.cursor={800,480};}
		else if(mode==3){
			if(t%19==1){in.move=int(rng()%3)-1;in.jump=rng()%8==0;in.crouch=rng()%4==0;in.relax=rng()%3==0;
				in.cursor={double(int(rng()%10000)-5000),double(int(rng()%2800)-2000)};}
		}else{
			const int cycle=t%300;
			in.move=mode==1?1:-1;in.jump=cycle>=30&&cycle<42;
			in.relax=cycle>=42&&cycle<130;in.crouch=cycle>=170&&cycle<210;
			const double angle=(mode==1?1:-1)*cycle*.055;
			in.cursor={640+120*std::cos(angle),550+120*std::sin(angle)};
		}
		oracle.step(in);
		body.step(1.0/120,{0,450},{},in);
		check(oracle,body,t);
	}
	std::cout<<"PASS case "<<mode<<" "<<ticks<<" exact ticks (all endpoints, velocities, stored, segments, roots, contacts)\n";
}
}
int main(){
	run({640,200},0);
	run({640,646},1);
	run({640,646},2);
	run({640,646},3);
	std::cout<<"PASS Clockwork compatibility differential check\n";
}
