#include "overhaul/solver.h"
#include "pb2_body.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <stdexcept>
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
// Replay the paired Godot capture, not a fixed-cursor surrogate. The reference
// coordinates are read ONLY for scoring. The independent solver sees input and
// the same plains terrain; no reference position is fed back to its dynamics.
int replay_capture(const char *path,int start_tick,const overhaul::ArmedTuning &t){
	std::ifstream file(path);if(!file){std::cerr<<"Cannot open capture: "<<path<<'\n';return 2;}
	auto split=[](const std::string &line){std::vector<std::string> out;std::stringstream stream(line);std::string field;while(std::getline(stream,field,',')){if(!field.empty()&&field.back()=='\r')field.pop_back();out.push_back(field);}return out;};
	std::string line;if(!std::getline(file,line))return 2;
	const auto header=split(line);
	auto column=[&](const char *name){auto it=std::find(header.begin(),header.end(),name);if(it==header.end())throw std::runtime_error(std::string("Missing capture column: ")+name);return size_t(it-header.begin());};
	const auto tick_col=column("pair_tick"),step_col=column("xpbd_steps"),profile_col=column("physical_profile"),reset_col=column("reset");
	const auto move_col=column("move"),jump_col=column("jump"),crouch_col=column("crouch"),relax_col=column("relax"),plant_col=column("plant"),fire_col=column("fire"),aim_x=column("aim_x"),aim_y=column("aim_y");
	const auto xp_x=column("xp_x_0"),xp_y=column("xp_y_0"),xc_x=column("xp_x_1"),xc_y=column("xp_y_1"),ref_x=column("ref_x_0"),ref_y=column("ref_y_0"),rc_x=column("ref_x_1"),rc_y=column("ref_y_1");
	const auto phase_col=column("parkour_phase"),support_col=column("parkour_support"),vx_col=column("parkour_vx"),vy_col=column("parkour_vy");
	overhaul::Body xp(overhaul::clockwork_physical_rig());xp.enable_armed();xp.armed_control()->tuning=t;
	int frames=0,last_tick=-1,last_step=-1,release=-1,releases=0,passed=0,failed=0,incomplete=0,premature=0;
	bool was_relax=false,recovered=false;double release_x=0,alignment=0,hip_sq=0,angle_sq=0,recorded_hip_sq=0,recorded_angle_sq=0;
	auto finish_release=[&](int end){if(release<0)return;if(!recovered){if(end-release>=240){++failed;std::cout<<"FAIL recovery at tick "<<release<<'\n';}else{++incomplete;std::cout<<"INCOMPLETE recovery window at tick "<<release<<'\n';}}release=-1;};
	while(std::getline(file,line)){
		if(line.empty())continue;
		const auto row=split(line);if(row.size()!=header.size())throw std::runtime_error("Capture row width does not match header");
		auto n=[&](size_t c){const double v=std::stod(row[c]);if(!std::isfinite(v))throw std::runtime_error("Nonfinite capture value");return v;};
		const int tick=int(n(tick_col)),steps=int(n(step_col));if(tick<start_tick)continue;
		if(n(profile_col)!=1)throw std::runtime_error("Not an independent XPBD capture");
		overhaul::Input in;in.move=n(move_col);in.jump=n(jump_col)!=0;in.crouch=n(crouch_col)!=0;in.relax=n(relax_col)!=0;in.plant=n(plant_col)!=0;in.fire=n(fire_col)!=0;in.cursor={n(aim_x),n(aim_y)};
		const bool reset=n(reset_col)!=0;
		if(frames&&tick!=last_tick+1)throw std::runtime_error("Noncontiguous paired ticks");
		if(frames&&!reset&&steps!=last_step+1)throw std::runtime_error("Expected one 120 Hz XPBD step per paired tick");
		if(!frames||reset){
			finish_release(tick);was_relax=false;
			if(reset){xp.reset({640,612});std::cout<<"RESET "<<tick<<'\n';}
			else{
				// Rolling captures often omit the reset. Recreate a settled start
				// from the captured XPBD hip, never from the reference body.
				if(in.move!=0||in.jump||in.relax||in.crouch||row[phase_col]!="Ground"||n(support_col)!=1||std::hypot(n(vx_col),n(vy_col))>5)
					throw std::runtime_error("Select a settled Ground tick or recorded reset as the replay start");
				xp.reset({n(xp_x),612});
				for(int k=0;k<240;++k)xp.step(dt,{0,450},terrain,in);
				std::cout<<"SETTLED START "<<tick<<" (reconstructed; not an exact state checkpoint)\n";
			}
			alignment=xp.particles()[0].p.x-n(ref_x);
		}
		if(in.relax&&!was_relax)finish_release(tick);
		if(!in.relax&&was_relax){release=tick;release_x=xp.particles()[0].p.x;recovered=false;++releases;}
		xp.step(dt,{0,450},terrain,in);
		check(!xp.exact_state()&&xp.armed_state()->tuning.clockwork_physical,"capture solver bypass");
		const auto &p=xp.particles();const auto &a=*xp.armed_state();
		for(const auto &q:p)check(q.inverse_mass>0&&std::isfinite(q.p.x)&&std::isfinite(q.p.y)&&std::isfinite(q.v.x)&&std::isfinite(q.v.y),"invalid capture particle");
		const overhaul::Vec refhip{n(ref_x)+alignment,n(ref_y)},refaxis{n(rc_x)-n(ref_x),n(rc_y)-n(ref_y)};
		const overhaul::Vec axis=p[1].p-p[0].p,recorded_axis{n(xc_x)-n(xp_x),n(xc_y)-n(xp_y)};
		const double err=(p[0].p-refhip).length(),deg=std::atan2(refaxis.cross(axis),refaxis.dot(axis))*180/pi;
		hip_sq+=err*err;angle_sq+=deg*deg;
		const double record_err=(overhaul::Vec{n(xp_x),n(xp_y)}-refhip).length(),record_deg=std::atan2(refaxis.cross(recorded_axis),refaxis.dot(recorded_axis))*180/pi;
		recorded_hip_sq+=record_err*record_err;recorded_angle_sq+=record_deg*record_deg;
		if(release>=0&&!recovered){
			const double upright=axis.unit().dot({0,-1});
			if(a.phase==overhaul::ArmedPhase::Ground&&upright<.7)++premature;
			if(upright>=std::cos(15*pi/180)&&p[0].p.y<626&&xp.state().supported){
				recovered=true;++passed;std::cout<<"RECOVERED tick "<<release<<" in "<<(tick-release)*dt<<" s; hip dx "<<p[0].p.x-release_x<<" px\n";
			}
		}
		was_relax=in.relax;last_tick=tick;last_step=steps;++frames;
	}
	if(!frames)throw std::runtime_error("No capture rows at selected tick");
	finish_release(last_tick+1);
	std::cout<<"CAPTURE frames "<<frames<<" hip_rms_px "<<std::sqrt(hip_sq/frames)<<" torso_rms_deg "<<std::sqrt(angle_sq/frames)
		<<" recorded_hip_rms_px "<<std::sqrt(recorded_hip_sq/frames)<<" recorded_torso_rms_deg "<<std::sqrt(recorded_angle_sq/frames)<<'\n';
	std::cout<<"RECOVERY "<<passed<<'/'<<releases<<" passed; "<<failed<<" failed; "<<incomplete<<" incomplete; premature_ground_frames "<<premature<<'\n';
	return failed||premature||!releases||incomplete?1:0;
}
// Reconstructed input schedules from paired-plains 2026-12-06T03-08-58
// and 03-09-07. Exact button transitions, sparse world cursor keyframes.
// This is an independent reference comparison, not a full CSV state replay.
int jump_x_benchmark(const overhaul::ArmedTuning &t){
	double loss=0;
	int releases=0,recovered=0,invalid=0;
	for(int test=0;test<3;++test){
		overhaul::Body xp(overhaul::clockwork_physical_rig());
		xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({640,612});
		pb2::Body ref({640,646}),distant({8000,8000});ref.lite=false;ref.tick_scale=.25;
		double sum=0,angles=0,minx=1e9,minr=1e9,rotx=0,rotr=0,ax=0,ar=0;
		double normal_x=1e9,normal_r=1e9,start_x=0,start_r=0;
		int n=0,release=-1;bool was=false,ready=false;
		for(int k=-240;k<(test==2?289:test==1?799:717);++k){
			overhaul::Input in;in.cursor={test?1677.:1680.,556};
			if(test==2){
				// Dec 6 03:19:39: stationary held jump and X, 12 ticks apart.
				in.cursor={740.,522.};in.jump=k>=65&&k<177;in.relax=k>=77&&k<179;
			}else if(test){
				constexpr int ts[]={0,189,213,289,330,390,473,483,523,585,630,690,799};
				constexpr double xs[]={1677,1677,1679,1713,1747,1792,1792,1783,1751,1682,1630,1569,1569};
				for(int j=1;j<13;++j)if(k>=ts[j-1]&&k<ts[j]){in.cursor.x=xs[j-1]+(xs[j]-xs[j-1])*(k-ts[j-1])/(ts[j]-ts[j-1]);break;}
				in.jump=(k>=189&&k<209)||(k>=473&&k<487);
				in.move=k>=199&&k<291?1:k>=473&&k<523?-1:0;
				in.relax=(k>=213&&k<289)||(k>=483&&k<585);
			}else{
				in.jump=(k>=129&&k<217)||(k>=339&&k<361);
				in.relax=k>=357&&k<457;
			}
			pb2::Controls old{in.move,in.jump,in.crouch,in.relax,false,false,{in.cursor.x,in.cursor.y},.9};
			ref.integrate(room,false);ref.solve(room);ref.control(old,room,{&distant,&distant});ref.constrain_atom_motion(room);
			xp.step(dt,{0,450},terrain,in);
			check(!xp.exact_state()&&xp.armed_state()->physical_steps==static_cast<unsigned long long>(k+241),"jump-X solver bypass");
			const auto &p=xp.particles();
			for(const auto &q:p)check(q.inverse_mass>0&&std::isfinite(q.p.x)&&std::isfinite(q.p.y)&&std::isfinite(q.v.x)&&std::isfinite(q.v.y),"invalid jump-X particle");
			const auto h=ref.atoms[pb2::TOE].pos,c=ref.atoms[pb2::BODY].pos;
			const double xx=std::atan2(p[1].p.x-p[0].p.x,p[0].p.y-p[1].p.y),rr=std::atan2(c.x-h.x,h.y-c.y);
			if(k>=0){sum+=std::pow(p[0].p.x-h.x,2)+std::pow(p[0].p.y-h.y,2);angles+=std::pow(std::remainder(xx-rr,2*pi)*180/pi,2);++n;}
			if(!test&&k==128){start_x=p[0].p.y;start_r=h.y;}
			if(!test&&k>=129&&k<339){normal_x=std::min(normal_x,p[0].p.y);normal_r=std::min(normal_r,h.y);}
			if(in.relax){
				if(!was){if(release>=0&&!ready)++invalid;release=-1;rotx=rotr=0;minx=minr=1e9;}
				else{rotx+=std::remainder(xx-ax,2*pi);rotr+=std::remainder(rr-ar,2*pi);}
				minx=std::min(minx,p[0].p.y);minr=std::min(minr,h.y);
			}
			if(was&&!in.relax){release=k;ready=false;++releases;std::cout<<"X release "<<test<<':'<<k<<" apex_y "<<minx<<'/'<<minr<<" turn_deg "<<rotx*180/pi<<'/'<<rotr*180/pi<<'\n';}
			if(release>=0&&!ready&&std::abs(xx)<=15*pi/180&&p[0].p.y<626&&xp.state().supported){ready=true;++recovered;std::cout<<"upright after "<<(k-release)*dt<<" s\n";}
			was=in.relax;ax=xx;ar=rr;
		}
		if(release>=0&&!ready)++invalid;
		if(!test)std::cout<<"normal jump rise "<<start_x-normal_x<<'/'<<start_r-normal_r<<'\n';
		const double pos=std::sqrt(sum/n),rot=std::sqrt(angles/n);loss+=pos+.25*rot;
		std::cout<<"jump-X case "<<test<<" hip_rms_px "<<pos<<" torso_rms_deg "<<rot<<'\n';
	}
	std::cout<<"JUMP_X_LOSS "<<loss/3<<" recovered "<<recovered<<'/'<<releases<<'\n';
	return invalid||recovered!=releases?1:0;
}

}
int main(int argc,char **argv){
	overhaul::ArmedTuning t;t.clockwork_physical=true;
	if(argc==2&&std::string(argv[1])=="--jump-x")return jump_x_benchmark(t);
	if(argc==2&&std::string(argv[1])=="--recovery-latency"){
		int cases=0,passed=0;double total=0,worst=0;
		for(int dir:{-1,1})for(int aim:{-1,1})for(int hold:{18,60,120}){
			overhaul::Body xp(overhaul::clockwork_physical_rig());xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({640,612});
			overhaul::Input in;in.cursor={640.+aim*120,550};
			auto step=[&](){xp.step(dt,{0,450},terrain,in);};
			for(int k=0;k<120;++k)step();
			in.move=dir;in.jump=true;for(int k=0;k<12;++k)step();
			in.relax=true;in.jump=false;for(int k=0;k<hold;++k)step();
			in.relax=false;int contact=-1,ready=-1,streak=0;
			for(int k=0;k<360;++k){
				if(contact<0&&(xp.state().supported||xp.state().load_normal.dot({0,-1})>.45))contact=k;
				step();const auto &a=*xp.armed_state();const auto &p=xp.particles();
				const bool walking=contact>=0&&!a.recovering&&a.clockwork_stability>=.5&&a.phase==overhaul::ArmedPhase::Ground&&(p[1].p-p[0].p).unit().dot({0,-1})>.7&&xp.state().velocity.x*dir>=100;
				streak=walking?streak+1:0;
				if(streak>=6){ready=k-5;break;}
			}
			++cases;if(ready>=0){++passed;const double elapsed=(ready-contact)*dt;total+=elapsed;worst=std::max(worst,elapsed);std::cout<<"LATENCY "<<dir<<' '<<aim<<' '<<hold<<' '<<elapsed<<'\n';}else std::cout<<"LATENCY FAIL "<<dir<<' '<<aim<<' '<<hold<<'\n';
		}
		std::cout<<"RECOVERY_LATENCY "<<passed<<'/'<<cases<<" mean_s "<<total/std::max(1,passed)<<" worst_s "<<worst<<'\n';return passed==cases?0:1;
	}
	if(argc==2&&std::string(argv[1])=="--grounded-recovery"){
		int cases=0,frames=0;
		for(int move:{-1,0,1})for(int aim:{-1,1}){
			overhaul::Body xp(overhaul::clockwork_physical_rig());xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({640,612});
			overhaul::Input in;in.cursor={640.+aim*120,550};
			auto step=[&](){xp.step(dt,{0,450},terrain,in);};
			for(int k=0;k<120;++k)step();
			in.move=move;in.jump=true;for(int k=0;k<12;++k)step();
			in.relax=true;for(int k=0;k<18;++k)step();
			check(xp.state().load_normal.dot({0,-1})<.45,"test must release X in flight");
			in.relax=false;in.jump=false;in.move=0;bool landed=false;int airborne=0;
			for(int k=0;k<360;++k){
				landed=landed||xp.state().load_normal.dot({0,-1})>.45||xp.state().supported;
				step();
				if(!landed){
					const auto &a=*xp.armed_state();
					check(a.recovering&&a.clockwork_stability<0&&!a.boot_ready,"airborne recovery activated before contact");
					for(int i:{1,2,3,4,5,6,7})check(a.physical_pose_weight[i]==0,"airborne torso/leg pose drive activated before contact");
					++airborne;
				}
			}
			check(landed&&airborne>=10,"insufficient pre-contact samples");
			const auto &p=xp.particles();check(!xp.armed_state()->recovering&&xp.state().supported&&(p[1].p-p[0].p).unit().dot({0,-1})>.7,"grounded recovery did not finish");
			++cases;frames+=airborne;
		}
		std::cout<<"GROUNDED_RECOVERY "<<cases<<" cases; "<<frames<<" pre-contact frames; no premature pose drive\n";return 0;
	}
	if(argc==2&&std::string(argv[1])=="--walk-oscillation"){
		double angular=0,tilt=0,accel=0,height=0;int n=0;
		for(int dir:{-1,1})for(int aim:{-1,1}){
			overhaul::Body xp(overhaul::clockwork_physical_rig());xp.enable_armed();xp.armed_control()->tuning=t;xp.reset({640,612});
			overhaul::Input in;in.cursor={640.+aim*120,550};double last=0,prev=0;
			for(int k=0;k<720;++k){
				in.move=k<120?0:k<360?dir:k<600?-dir:0;xp.step(dt,{0,450},terrain,in);
				const auto &p=xp.particles();const double angle=std::atan2(p[1].p.x-p[0].p.x,p[0].p.y-p[1].p.y)*180/pi,da=std::remainder(angle-last,360.);
				if(k>=122&&k<600){angular+=da*da;tilt+=angle*angle;accel+=(da-prev)*(da-prev);height+=(p[0].p.y-613)*(p[0].p.y-613);++n;}
				last=angle;prev=da;
			}
		}
		const double step_rms=std::sqrt(angular/n),tilt_rms=std::sqrt(tilt/n);
		std::cout<<"WALK angular_step_rms "<<step_rms<<" tilt_rms "<<tilt_rms<<" angular_acceleration_rms "<<std::sqrt(accel/n)<<" hip_height_rms "<<std::sqrt(height/n)<<'\n';
		return step_rms>.55||tilt_rms>20?1:0;
	}
	if(argc>=3&&std::string(argv[1])=="--capture"){
		try{return replay_capture(argv[2],argc>=4?std::stoi(argv[3]):-1,t);}
		catch(const std::exception &e){std::cerr<<"INVALID capture: "<<e.what()<<'\n';return 2;}
	}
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
	if(argc==2&&(std::string(argv[1])=="--recovery"||std::string(argv[1])=="--recovery-2s")){
		const int recovery_seconds=std::string(argv[1])=="--recovery-2s"?2:1;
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
			in.relax=false;in.move=0;step(hz*recovery_seconds);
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
