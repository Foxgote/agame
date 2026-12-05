// Independent XPBD controller. No pb2 body, reference trajectory, or shadow root.
// All motion is generated from this body's state, input and solved contacts.
namespace overhaul {

void Body::drive_clockwork_physical(double dt,Vec gravity,const std::vector<Surface>& terrain,const Input& in){
	auto &a=*armed;auto &t=a.tuning;
	const Vec up=gravity.length()>1e-6?gravity.unit()*-1:Vec{0,-1},right=up.perp(),down=up*-1;
	const bool has_gravity=gravity.length()>1e-6;
	const double fraction=dt*30,move=std::clamp(in.move,-1.0,1.0);
	const Vec hip=points[Hip].p,chest=points[Chest].p;
	if(!a.clockwork_initialized){
		a.clockwork_initialized=true;a.recovering=false;a.clockwork_stability=1;
		a.clockwork_sit=0;a.phase=ArmedPhase::Air;phase=0;
	}
	a.clockwork_plains_mode=false;a.clockwork_root_active=false;
	a.clockwork_command_delta={};a.clockwork_limb_delta={};
	a.physical_pose_weight.fill(0);a.physical_pose_lambda.fill(Vec{});
	a.wall=-1;a.hand_contact=a.foot_contact=false;
	const Vec sight=in.cursor-chest;
	if(sight.length()>1)a.aim=sight.unit();
	if(a.clockwork_stability>-.1&&std::abs((in.cursor-hip).dot(right))>1)
		a.facing=(in.cursor-hip).dot(right)>0?1:-1;
	const bool loaded=has_gravity&&facts.load_normal.dot(up)>.45;
	// A head-first landing is still a valid recovery contact. Do not
	// disable recovery just because the head is touching the floor.
	const bool foot_support=has_gravity&&facts.supported;
	a.since_load=loaded?0:a.since_load+dt;
	a.since_foot_support=foot_support?0:a.since_foot_support+dt;
	// Real support can alternate between feet during gait. Do not require
	// simultaneous contact, or substitute a virtual floor/root collider.
	// Determine whether the physical legs can reach a nearby supporting surface.
	// This is a stance controller, not a second collision body. All position
	// changes still pass through the particle/contact solve.
	double floor_gap=1e9; Vec floor_normal{}; Vec floor_point{};
	if(has_gravity){
		for(const auto &surface:terrain){
			const Vec e=surface.b-surface.a;const double l=e.dot(e);if(l<1e-12)continue;
			Vec n=e.unit().perp();if(n.dot(up)<0)n=n*-1;if(n.dot(up)<.65)continue;
			const double t=(hip-surface.a).dot(e)/l;if(t<0||t>1)continue;
			const Vec q=surface.a+e*t;const double gap=(hip-q).dot(n);
			if(gap>=0&&gap<floor_gap){floor_gap=gap;floor_point=q;floor_normal=n;}
		}
	}
	const bool reachable=floor_gap<43&&floor_gap>12;
	const bool near_support=foot_support||(reachable&&a.clockwork_jump_lock<=0&&facts.velocity.dot(up)<90);
	// Recovery is a grounded action: do not gain stability before a load contact.
	// A brief contact grace period allows natural bouncing during get-up.
	// Undo the carry unit conversion before comparing to 4/8 px per 30 Hz tick.
	Vec native_hip_velocity=points[Hip].v;
	if(a.clockwork_carry_active){
		native_hip_velocity.x/=t.parity_carry;
		native_hip_velocity.y/=t.parity_carry_vertical;
	}
	const double recovery=((points[FreeFoot].p+points[LeadFoot].p)*.5-chest).dot(up)<70?2:1;
	const bool slow=native_hip_velocity.length()<120*recovery;
	// Source probes look down to nearby ground and up for headroom. Here
	// query the same real terrain; do not create an invisible support body.
	bool headroom=true;
	for(const auto &surface:terrain){
		const Vec e=surface.b-surface.a;
		const double det=up.cross(e);
		if(std::abs(det)<1e-9)continue;
		const Vec d=surface.a-hip;
		const double distance=d.cross(e)/det, along=d.cross(up)/det;
		if(distance>=0&&distance<=20&&along>=0&&along<=1){headroom=false;break;}
	}
	const bool nearby_ground=has_gravity&&floor_gap<=60&&headroom;
	if(in.relax){a.clockwork_stability=std::min(-.1,a.clockwork_stability);a.clockwork_recovery_age=0;}
	else if(a.clockwork_stability>=0&&a.clockwork_head_impact>150&&loaded){a.clockwork_stability=-.1;a.clockwork_recovery_age=0;}
	else if(a.clockwork_stability<0){
		if(loaded||foot_support)a.clockwork_recovery_age+=dt;
		if(slow&&a.clockwork_recovery_age>=.033&&a.since_load<.08){
			a.clockwork_stability+= 2.0*(.02+(nearby_ground?recovery*.04:0))*fraction;
			// Cross the full walking-authority threshold once grounded recovery qualifies.
			if(a.clockwork_stability>=0)a.clockwork_stability=.65;
			if(nearby_ground)a.clockwork_sit=1;
		}
	}else{
		const double recovery_rate=a.clockwork_recovery_age>0?.45:.1;
		a.clockwork_stability=std::min(1.0,a.clockwork_stability+std::max(.1,a.clockwork_stability)*recovery_rate*fraction);
		if(a.clockwork_stability>=1)a.clockwork_recovery_age=0;
	}
	a.recovering=a.clockwork_stability<0;
	const bool active=!in.relax&&!a.recovering;
	const bool brace=!in.relax&&a.recovering&&a.clockwork_recovery_age>=.033&&(loaded||foot_support);
	bool standing=active&&near_support&&a.clockwork_jump_lock<=0&&facts.velocity.dot(up)<90&&has_gravity;
	// Stability can recover before the actual torso is upright. Keep stance
	// actuators engaged (they perform the physical get-up), but don't expose
	// a ready-to-jump state or a completed Ground transition until it is.
	const bool was_getting_up=a.phase==ArmedPhase::Relax||a.phase==ArmedPhase::Prepare;
	const bool settling=!in.relax&&(a.recovering||was_getting_up)&&nearby_ground&&
		(chest-hip).unit().dot(up)<.7;
	a.boot_ready=standing&&foot_support&&!settling;
	a.clockwork_sit=(in.crouch||in.relax||a.recovering)?std::min(1.0,a.clockwork_sit+(.5/14)*5*fraction)
		:std::max(0.0,a.clockwork_sit-.3*fraction);
	const double strength=std::clamp(a.clockwork_stability,0.0,1.0);
	// Low's displacement multiplier is represented as a change of effective
	// velocity units at the unstable-state boundary. Reverse the conversion
	// on recovery; toggling X in one unstable interval cannot stack boosts.
	const bool carry=t.clockwork_low_carry&&a.physical_was_unstable;
	a.physical_was_unstable=a.recovering;
	if(carry!=a.clockwork_carry_active){
		const double ratio_x=carry?t.parity_carry:1/t.parity_carry;
		const double ratio_y=carry?t.parity_carry_vertical:1/t.parity_carry_vertical;
		for(auto &p:points)if(p.inverse_mass>0)
			p.v={p.v.x*ratio_x,p.v.y*ratio_y};
		a.clockwork_command_delta+=Vec{
			facts.velocity.x*(ratio_x-1),
			facts.velocity.y*(ratio_y-1)};
		a.clockwork_carry_active=carry;
		if(carry)++a.clockwork_carry_events;
	}
	Vec velocity=facts.velocity+a.clockwork_command_delta;
	auto command=[&](Vec dv){impulse(dv);velocity+=dv;a.clockwork_command_delta+=dv;};
	// The first reference 30 Hz sample has an extra takeoff displacement.
	// Give the actual particles a bounded temporary launch impulse, then
	// remove only the remaining explicit extra velocity, not all momentum.
	if(a.physical_takeoff_time>0){
		a.physical_takeoff_time-=dt;
		if(a.physical_takeoff_time<=0||in.relax||loaded){
			if(!loaded)command(up*(-std::min(a.physical_extra_takeoff,std::max(0.0,velocity.dot(up)))));
			a.physical_extra_takeoff=0;a.physical_takeoff_time=0;
		}
	}
	a.clockwork_jump_lock=std::max(0.0,a.clockwork_jump_lock-dt);
	const double movement=move*(strength<.5?.4:1);
	const Vec tangent=reachable?floor_normal.perp():foot_support&&facts.support_normal.length()>.5?facts.support_normal.perp():right;
	if(in.jump&&!jump_held)a.buffer=.15;
	else a.buffer=std::max(0.,a.buffer-dt);
	bool launched=false;
	if(standing){
		const double along=velocity.dot(tangent)/30;
		const double requested=clockwork_ground_brake(along,fraction)+movement*(2-a.clockwork_sit*.75)*1.5*clockwork_ground_gain(fraction)*(t.run_acceleration/1600)*1.055;
		command(tangent*((requested-along)*30));
		if(!settling&&(in.jump||a.buffer>0)&&a.clockwork_jump_lock<=0&&(foot_support||floor_gap<=39)){
			a.buffer=0;
			if(movement*along>0&&std::abs(along)>.3)command(tangent*(movement*30));
			const double jump_strength=std::max(.65,strength);
			const double extra=t.parity_takeoff_extension*jump_strength;
			// Physical gameplay launch: 320 px/s at the nominal 240 setting.
			const double physical_launch=t.jump_speed*(4.0/3)*jump_strength;
			command(up*std::max(0.0,physical_launch+extra-velocity.dot(up)));
			a.physical_extra_takeoff=extra;a.physical_takeoff_time=1.0/30;
			a.clockwork_jump_lock=.16;a.since_foot_support=1;standing=false;launched=true;
		}else if(reachable){
			// Critically damped stance-height actuator. Only actual contact
			// supplies an upward reaction; without contact use gravity/downward
			// drive to regain reach. Never applies during a launched jump.
			const double wanted=34-14*a.clockwork_sit;
			const double gap_error=wanted-floor_gap;
			const double vertical=velocity.dot(up);
			const double acc=18*18*gap_error-36*vertical;
			const double dv=std::clamp(acc*dt,-45.,foot_support?45.:0.);
			command(up*dv);
		}
	}else if(active&&velocity.dot(right)*movement<90){
		command(right*(movement*.4*fraction*30*t.air_acceleration/145));
	}
	if(standing)a.self_boost_charge=std::min(1.0,a.self_boost_charge+12*dt);
	a.phase=in.relax?ArmedPhase::Relax:(a.recovering||settling)?ArmedPhase::Prepare:standing?ArmedPhase::Ground:ArmedPhase::Air;
	a.move_authority=active?1:0;a.spin_authority=0;
	// Source-style aim/roll input is a generalized impulse, not an angular
	// speed servo. Match the desired equal-endpoint linear and angular impulse
	// per unit mass and inertia, then distribute it over ALL 12 real masses.
	HumanoidPose dv{};
	if(a.recovering){
		const double scale=30*fraction*(carry?t.parity_carry:1)*t.parity_rotation;
		const Vec head_kick=a.aim.perp()*(-a.facing*scale);
		dv[Head]+=head_kick;dv[Neck]+=head_kick*-1;
		if(in.relax){
			const Vec roll=(hip-chest).unit().perp()*(-move*.25*scale);
			for(int i:{Chest,Neck,Head})dv[i]+=roll;
			for(int i:{Hip,FreeFoot,LeadFoot})dv[i]+=roll*-1;
			dv[Chest]+=right*(move*.5*scale);
		}else if((loaded||foot_support)&&slow&&a.clockwork_recovery_age>=.033){
			// Supported bracing kick, not a forced airborne upright target.
			dv[Hip]+=up*(.5*scale);dv[Chest]+=up*(.5*scale);
			dv[FreeHand]+=up*scale;dv[Neck]+=up*scale;dv[Head]+=up*scale;
			dv[WeaponHand]+=down*scale;
			dv[FreeFoot]+=right*(-.3*scale);
			dv[FreeFoot]+=down*(.5*scale);dv[LeadFoot]+=right*(.3*scale)+down*(.5*scale);
		}
		constexpr int ends[]={Hip,Chest,Neck,Head,FreeFoot,LeadFoot,FreeHand,WeaponHand};
		Vec center{},mean{};for(int i:ends){center+=points[i].p;mean+=dv[i];}
		center=center*(1.0/8);mean=mean*(1.0/8);
		double ref_I=0,ref_L=0;for(int i:ends){const Vec arm=points[i].p-center;ref_I+=arm.dot(arm);ref_L+=arm.cross(dv[i]-mean);}
		for(int tip:{FreeFoot,LeadFoot,FreeHand,WeaponHand})dv[tip-1]=(dv[tip]+dv[tip<8?Hip:Chest])*.5;
		double mass=0,I=0,L=0;Vec actual{};
		for(size_t i=0;i<points.size();++i){const double m=1/points[i].inverse_mass;mass+=m;actual+=dv[i]*m;const Vec arm=points[i].p-facts.center;I+=m*arm.dot(arm);L+=m*arm.cross(dv[i]);}
		actual=actual*(1/mass);
		const double dw=ref_I>1e-9&&I>1e-9?ref_L/ref_I-L/I:0;
		for(size_t i=0;i<points.size();++i)points[i].v+=dv[i]+mean-actual+(points[i].p-facts.center).perp()*dw;
		a.clockwork_limb_delta=mean;a.spin_authority=1;velocity+=mean;
	}
	// Procedural targets relative to actual hip/chest. Source velocities
	// choose posture, but XPBD relative constraints create the motion.
	HumanoidPose pose{};for(size_t i=0;i<points.size();++i)pose[i]=points[i].p;
	auto length=[&](int i,int j){for(const auto &l:definition.links)if(l.a==i&&l.b==j)return l.length;return (definition.points[i].rest-definition.points[j].rest).length();};
	auto set=[&](int i,int anchor,double weight){a.physical_pose_anchor[i]=anchor;a.physical_pose_weight[i]=weight;a.physical_pose_offset[i]=pose[i]-pose[anchor];};
	const double vx=velocity.dot(right)/30,vy=velocity.dot(down)/30;
	if(active||brace){
		// Give the supported get-up more pose authority without changing normal gait.
		const double pose_strength=brace?.65:(settling?std::max(.85,strength):std::max(.55,strength));
		Vec base=hip+down*(34-14*a.clockwork_sit);
		if((standing||brace)&&reachable)base+=up*(floor_point.dot(up)-base.dot(up));
		pose[Chest]=hip+(up*(19-7*a.clockwork_sit)+right*(vx*.6)).unit()*length(Hip,Chest);
		pose[Neck]=pose[Chest]+(up*4+right*(vx*.3)).unit()*length(Chest,Neck);
		pose[Head]=pose[Neck]+(up*(9+a.aim.dot(right)*a.facing*5)+right*(a.aim.dot(down)*a.facing*5)).unit()*length(Neck,Head);
		set(Chest,Hip,.65*pose_strength);set(Neck,Chest,.5*pose_strength);set(Head,Neck,.5*pose_strength);
		if(standing)phase-=.2*(2-a.clockwork_sit*.75)*movement*fraction;
		for(int j=0;j<2;++j){
			const int foot=definition.feet[j],knee=foot-1;Vec endpoint;
			const double sign=j==0?1:-1;
			if(standing||brace)endpoint=base+right*(std::abs(movement)>.01?sign*std::sin(phase)*13:sign*5)+up*(points[foot].radius+std::max(0.0,-sign*std::cos(phase)*10*std::abs(movement)*(1-a.clockwork_sit)));
			else if(launched)endpoint=base+right*(-vx+(j==0?-5:5));
			else{
				const Vec off=limited(j==0?Vec{vx*5*(vy+5)*.1,16+(vy+5)*2}:Vec{vx*2*vy*.1,21},31);
				endpoint=base+up*31+right*off.x+down*off.y;
			}
			reach(pose,Hip,knee,foot,endpoint,length(Hip,knee),length(knee,foot),-a.facing);
			set(foot,Hip,.65*pose_strength);set(knee,Hip,.3*pose_strength);
		}
	}
	for(int j=0;j<2;++j){
		const int elbow=definition.arms[j].elbow,hand=definition.arms[j].hand;
		const double u=length(Chest,elbow),l=length(elbow,hand);
		reach(pose,Chest,elbow,hand,pose[Chest]+a.aim*((j==0?.9:1)*(u+l)),u,l,a.facing);
		set(hand,Chest,.5);set(elbow,Chest,.18);
	}
	// Relative velocity damping is a balanced pair impulse. No global
	// velocity reset; unsupported body motion remains physically free.
	for(size_t i=0;i<points.size();++i){
		a.target[i]=pose[i];
		const double weight=a.physical_pose_weight[i];
		if(weight<=0)continue;
		auto &p=points[i];auto &q=points[a.physical_pose_anchor[i]];
		const double w=p.inverse_mass+q.inverse_mass;
		if(w<=0)continue;
		const Vec rate=a.physical_pose_history?limited((a.physical_pose_offset[i]-a.physical_previous_offset[i])*(1/dt),180)*.25:Vec{};
		const double damping=1-std::exp(-25*t.parity_pose_damping*dt);
		const Vec impulse_delta=(rate-(p.v-q.v))*(damping/w);
		p.v+=impulse_delta*p.inverse_mass;q.v+=impulse_delta*-q.inverse_mass;
	}
	a.physical_previous_offset=a.physical_pose_offset;a.physical_pose_history=true;
	a.pose_authority=active?strength:0;authority=a.pose_authority;
	jump_held=in.jump;
	(void)terrain;
}

void Body::solve_clockwork_physical_pose(double dt){
	auto &a=*armed;
	// Vector relative-position XPBD constraint C=(p_i-p_anchor)-offset.
	// Its gradients are +I and -I, so corrections respect inverse masses.
	// Choose alpha from the desired one-step response k=w/(w+alpha).
	// Accumulated lambda prevents multiplying response by solver iterations.
	for(size_t i=0;i<points.size();++i){
		const double weight=a.physical_pose_weight[i];
		if(weight<=0)continue;
		auto &p=points[i];auto &q=points[a.physical_pose_anchor[i]];
		const double w=p.inverse_mass+q.inverse_mass;
		if(w<=0)continue;
		const double k=std::clamp(1-std::pow(1-weight,30*dt*a.tuning.parity_pose_rate),1e-6,.95);
		const double alpha=w*(1-k)/k;
		auto &lambda=a.physical_pose_lambda[i];
		const Vec c=p.p-q.p-a.physical_pose_offset[i];
		const Vec dl=(c+lambda*alpha)*(-1/(w+alpha));
		lambda+=dl;p.p+=dl*p.inverse_mass;q.p+=dl*-q.inverse_mass;
	}
}
} // namespace overhaul
