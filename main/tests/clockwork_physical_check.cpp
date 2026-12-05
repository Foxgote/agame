#include "overhaul/solver.h"
#include "pb2_body.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
namespace {
constexpr double dt=1.0/120,pi=3.141592653589793;
constexpr int map[8]={0,5,7,9,11,1,2,3},bends[4]={8,10,4,6};
constexpr int edges[][2]={{0,1},{1,2},{2,3},{0,4},{4,5},{0,6},{6,7},{1,8},{8,9},{1,10},{10,11}};
const pb2::Room room{{-5000,646,10000,10000},{-5050,-2000,50,2646},{5000,-2000,50,2646}};
const std::vector<overhaul::Surface> terrain{{{-5000,646},{5000,646}},{{-5000,-2000},{-5000,646}},{{5000,-2000},{5000,646}}};
void check(bool ok,const char *why){if(!ok){std::cerr<<"INVALID "<<why<<'\n';std::exit(2);}}
struct Score {
	double squares=0,angles=0,maximum=0,angle_max=0,hip_square=0;int frames=0,contact_mismatch=0;
	double rms()const{return std::sqrt(squares/std::max(1,frames*12));}
	double angular()const{return std::sqrt(angles/std::max(1,frames*11));}
};
Score run(int scenario,const overhaul::ArmedTuning &t,bool holdout){
	const bool drop=scenario<2;
	const double spawn_y=drop?(holdout?285:200):646;
	pb2::Body ref({640,spawn_y}),distant({8000,8000});
	ref.lite=false;ref.tick_scale=.25;
	overhaul::Body xp(overhaul::clockwork_physical_rig());xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({640,spawn_y-34});
	for(const auto &p:xp.particles())check(p.inverse_mass>0,"not twelve physical masses");
	Score score;
	const int frames=drop?420:600;
	int ref_impact=-1,xp_impact=-1;double ref_apex=1e9,xp_apex=1e9;
	for(int k=0;k<=frames;++k){
		if(k){
			overhaul::Input in;
			const int start=holdout?150:120;
			in.move=drop?(scenario==1?(holdout?-1:1):0):(scenario==2?0:(scenario==3||scenario==5)?1:-1);
			in.jump=!drop&&k>=start&&k<start+(holdout?6:12);
			in.relax=drop||((scenario>=4)&&k>=start+(holdout?19:12)&&k<start+(holdout?65:80));
			const double angle=scenario==1||scenario>=4?(holdout?-.071:.055)*(k-start):-.35;
			in.cursor={640+120*std::cos(angle),spawn_y-80+120*std::sin(angle)};
			pb2::Controls old{in.move,in.jump,in.crouch,in.relax,false,false,{in.cursor.x,in.cursor.y},.9};
			ref.integrate(room,false);ref.solve(room);ref.control(old,room,{&distant,&distant});ref.constrain_atom_motion(room);
			xp.step(dt,{0,450},terrain,in);
			check(!xp.exact_state(),"reference compatibility bypass");
			check(xp.armed_state()->physical_steps==static_cast<unsigned long long>(k),"XPBD solver not executed");
			if(ref.wall_hits>0&&ref_impact<0)ref_impact=k;
			if(xp.state().contacts>0&&xp_impact<0)xp_impact=k;
			if(k>=start){ref_apex=std::min(ref_apex,ref.atoms[pb2::TOE].pos.y);xp_apex=std::min(xp_apex,xp.particles()[0].p.y);}
		}
		std::array<overhaul::Vec,12> p{};
		for(int i=0;i<8;++i)p[map[i]]={ref.atoms[i].pos.x,ref.atoms[i].pos.y};
		auto seg=ref.segments();
		for(int i=0;i<4;++i)p[bends[i]]={seg[2*i].to.x,seg[2*i].to.y};
		++score.frames;
		for(int i=0;i<12;++i){
			const auto &q=xp.particles()[i];
			check(std::isfinite(q.p.x)&&std::isfinite(q.p.y)&&std::isfinite(q.v.x)&&std::isfinite(q.v.y),"nonfinite particle");
			const double d=(q.p-p[i]).length();
			score.squares+=d*d;score.maximum=std::max(score.maximum,d);
			if(i==0)score.hip_square+=d*d;
		}
		for(const auto &e:edges){
			const auto u=p[e[1]]-p[e[0]],v=xp.particles()[e[1]].p-xp.particles()[e[0]].p;
			const double deg=std::abs(std::atan2(u.cross(v),u.dot(v)))*180/pi;
			score.angles+=deg*deg;score.angle_max=std::max(score.angle_max,deg);
		}
		score.contact_mismatch+=ref.stand!=xp.state().supported;
	}
	std::cout<<"case "<<scenario<<" rms_px "<<score.rms()<<" max_px "<<score.maximum<<" rms_deg "<<score.angular()<<" max_deg "<<score.angle_max
		<<" support_mismatch "<<score.contact_mismatch<<" first_impact "<<ref_impact<<' '<<xp_impact
		<<" hip_apex "<<ref_apex<<' '<<xp_apex<<'\n';
	return score;
}
}
int main(int argc,char **argv){
	overhaul::ArmedTuning t;t.clockwork_physical=true;
	if(argc==2&&std::string(argv[1])=="--playable"){
		int failures=0;
		for(int dir:{-1,1})for(int aim:{-1,1})for(bool relax:{false,true}){
			overhaul::Body xp(overhaul::clockwork_physical_rig());
			xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({640,612});
			overhaul::Input in;in.cursor={640.+aim*120,550};
			unsigned long long tick=0;
			auto step=[&](int n){for(int i=0;i<n;++i){
				xp.step(dt,{0,450},terrain,in);++tick;
				check(!xp.exact_state()&&xp.armed_state()->physical_steps==tick,"solver bypass");
				for(const auto &p:xp.particles())check(p.inverse_mass>0&&std::isfinite(p.p.x)&&std::isfinite(p.p.y)&&std::isfinite(p.v.x)&&std::isfinite(p.v.y),"invalid particle");
			}};
			step(120);const double start=xp.particles()[0].p.x;
			in.move=dir;step(120);const double travel=dir*(xp.particles()[0].p.x-start);
			const double y=xp.particles()[0].p.y;
			in.jump=true;step(12);in.jump=false;in.relax=relax;
			double miny=xp.particles()[0].p.y;
			for(int k=0;k<60;++k){step(1);miny=std::min(miny,xp.particles()[0].p.y);}
			in.relax=false;in.move=0;step(600);
			const double stability=xp.armed_state()->clockwork_stability;
			const bool ok=travel>100&&y-miny>35&&stability>=.5;
			std::cout<<"dir "<<dir<<" aim "<<aim<<" X "<<relax<<" travel "<<travel<<" rise "<<y-miny<<" recovered "<<stability<<" "<<(ok?"PASS":"FAIL")<<'\n';
			failures+=!ok;
		}
		return failures?1:0;
	}
	if(argc==2&&std::string(argv[1])=="--recovery"){
		// Same finite room and spawn height as the Godot playground, including
		// wall-adjacent spawns. Exercise both runtime step rates, eight fixed
		// cursor directions, three X hold times, and ground/air releases.
		const std::vector<overhaul::Surface> box{
			{{210,170},{210,610},{},false,true},{{210,610},{1160,610}},
			{{1160,610},{1160,170},{},false,true},{{1160,170},{210,170}}};
		int failures=0,total=0;
		for(int hz:{60,120})for(int pos:{225,300,640,1135})
		for(int dir:{-1,0,1})for(int aim:{0,1,2,3,4,5,6,7})
		for(int hold:{30,120,360})for(bool jump:{false,true}){
			overhaul::Body xp(overhaul::clockwork_physical_rig());
			xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({double(pos),575});
			overhaul::Input in;in.cursor={pos+120*std::cos(aim*pi/4),550+120*std::sin(aim*pi/4)};
			unsigned long long ticks=0;
			auto step=[&](int n){for(int i=0;i<n;++i){
				xp.step(1.0/hz,{0,450},box,in);++ticks;
				check(!xp.exact_state()&&xp.armed_state()->physical_steps==ticks,"solver bypass");
				for(const auto &p:xp.particles())check(p.inverse_mass>0&&std::isfinite(p.p.x)&&std::isfinite(p.p.y)&&std::isfinite(p.v.x)&&std::isfinite(p.v.y),"invalid particle");
			}};
			step(hz/2);in.move=dir;
			if(jump){in.jump=true;step(hz/10);in.jump=false;}
			in.relax=true;step(hold*hz/120);
			check(xp.armed_state()->recovering,"X did not enter relax");
			in.relax=false;in.move=0;step(hz);
			const auto &p=xp.particles();
			const double upright=(p[1].p-p[0].p).unit().dot({0,-1});
			const double x=p[0].p.x;
			// Drive away from the nearest wall, not into it.
			const int walk=x<680?1:-1;in.move=walk;step(hz/2);
			const double travel=walk*(xp.particles()[0].p.x-x);
			const double stability=xp.armed_state()->clockwork_stability;
			const bool ok=upright>=.7&&travel>=40&&stability>=.5&&!xp.armed_state()->recovering;
			++total;if(!ok){++failures;if(failures<=12)std::cerr<<"FAIL recovery hz="<<hz<<" spawn="<<pos<<" dir="<<dir<<" aim="<<aim<<" hold="<<hold<<" jump="<<jump<<" upright="<<upright<<" travel="<<travel<<" stability="<<stability<<'\n';}
		}
		std::cout<<"RECOVERY "<<total-failures<<'/'<<total<<" passed; "<<failures<<" failed\n";
		return failures?1:0;
	}
	bool holdout=false,gate=false;
	for(int i=1;i<argc;++i){
		const std::string k=argv[i];if(k=="--holdout"){holdout=true;continue;}if(k=="--gate"){gate=true;continue;}
		check(i+1<argc,"missing parameter");const double x=std::stod(argv[++i]);check(std::isfinite(x),"bad parameter");
		if(k=="--pose")t.parity_pose_rate=std::clamp(x,.1,5.);
		else if(k=="--damping")t.parity_pose_damping=std::clamp(x,0.,5.);
		else if(k=="--rotation")t.parity_rotation=std::clamp(x,0.,5.);
		else if(k=="--bounce")t.parity_restitution=std::clamp(x,0.,1.);
		else if(k=="--carry")t.parity_carry=std::clamp(x,1.,1.6);
		else if(k=="--takeoff")t.parity_takeoff_extension=std::clamp(x,0.,240.);
		else check(false,"unknown parameter");
	}
	double loss=0,maximum=0,angle_max=0;std::cout<<std::setprecision(12);
	for(int i=0;i<6;++i){const auto s=run(i,t,holdout);loss+=s.rms()+.25*s.angular()+.01*s.contact_mismatch;maximum=std::max(maximum,s.maximum);angle_max=std::max(angle_max,s.angle_max);}
	std::cout<<"LOSS "<<loss/6<<" MAX_PX "<<maximum<<" MAX_DEG "<<angle_max<<'\n';
	// Strict visual target; a measurement run is not a parity pass.
	if(gate&&(maximum>1||angle_max>1))return 1;
}
