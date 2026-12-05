// 120 Hz Clockwork Plains schedule and Overhaul Body view adapter.
namespace overhaul::clockwork_compat {
World::World(Vec player_root) :
	room{{-5000,646,10000,10000},{-5050,-2000,50,2646},{5000,-2000,50,2646}} {
	bodies={AtomBody(player_root),AtomBody({-2000,646}),AtomBody({3000,646})};
	for(auto &b:bodies){b.tick_scale=.25;b.lite=false;}
	bodies[0].hp=bodies[0].max_hp=500;
	bodies[0].limb_hp.fill(420);
}
void World::step(double move,bool jump,bool crouch,bool relax,bool trigger,Vec aim) {
	pistol_cooldown=std::max(0,pistol_cooldown-1);
	std::array<Controls,3> inputs{};
	inputs[0]={std::clamp(move,-1.0,1.0),jump,crouch,relax,trigger,false,aim,.9};
	for(int id=1;id<3;++id){inputs[id].aim=bodies[0].atoms[BODY].pos;inputs[id].grip=.9;}
	for(size_t i=0;i<bodies.size();++i){
		for(size_t j=i+1;j<bodies.size();++j)collide_bodies(bodies[i],bodies[j]);
		bodies[i].integrate(room,false);
	}
	for(auto &b:bodies)b.solve(room);
	// Slot 1 pistol's movement-side fire event. Projectile impacts and
	// damage are not simulated by this profile; no weapon boost is invented.
	auto &player=bodies[0];
	if(trigger&&!previous_fire&&pistol_cooldown==0&&player.hp>0&&!player.is_detached(ARM2)){
		const Vec direction=(aim-player.atoms[BODY].pos).unit();
		if(direction.length()!=0){
			if(player.stability>0&&!player.stand)player.velocity-=direction*(1.3*.2);
			pistol_cooldown=32;
			++shots;
		}
	}
	for(int id=0;id<3;++id)bodies[id].control(inputs[id],room,{&bodies[(id+1)%3],&bodies[(id+2)%3]});
	previous_fire=trigger;
	for(auto &b:bodies)b.constrain_atom_motion(room);
}
} // namespace overhaul::clockwork_compat

namespace overhaul {
void Body::sync_clockwork_exact(bool initial) {
	const auto &b=exact_world->bodies[0];
	const auto segments=b.segments();
	constexpr int map[clockwork_compat::COUNT]={0,5,7,9,11,1,2,3};
	auto convert=[](clockwork_compat::Vec v){return Vec{v.x,v.y};};
	auto publish=[&](int index,Vec pos,Vec vel,double inv_mass,double radius){
		auto &p=points[index];
		const Vec previous=initial?pos:p.p;
		p={pos,previous,vel,inv_mass,radius};
		hits[index].count=0;
	};
	for(int i=0;i<clockwork_compat::COUNT;++i){
		const auto &atom=b.atoms[i];
		publish(map[i],convert(atom.pos),convert(atom.velocity)*30,1,atom.radius);
	}
	// The four visual bends are kinematic geometry, not physical masses.
	constexpr int mids[4]={8,10,4,6};
	for(int i=0;i<4;++i){
		const Vec pos=convert(segments[i*2].to);
		const Vec vel=initial?Vec{}:(pos-points[mids[i]].p)*120;
		publish(mids[i],pos,vel,0,definition.points[mids[i]].radius);
	}
	measure({0,450},{});
	facts.supported=b.stand;
	facts.support_normal=b.stand?Vec{0,-1}:Vec{};
	facts.traction=b.stand?1:0;
	// Count is legacy cumulative collision telemetry, not XPBD contact count.
	facts.contacts=0;
	facts.max_stretch=0; // Fixed twelve-point lengths do not apply.
	auto &a=*armed;
	a.clockwork_root_position=convert(b.pos);
	a.clockwork_root_velocity=convert(b.velocity);
	a.clockwork_root_active=b.stability>=0;
	a.clockwork_supported=b.stand;
	a.clockwork_ceiling=b.ceiling;
	a.clockwork_stability=b.stability;
	a.clockwork_sit=b.sit;
	a.facing=b.side<0?-1:1;
	a.aim=convert(b.aim);
	a.recovering=b.stability<0;
	a.wall=-1;
	a.boot_ready=b.stand&&b.stability>=0;
	a.pose_authority=std::clamp(b.stability,0.0,1.0);
	authority=a.pose_authority;
	a.self_boost_charge=b.boost;
	for(size_t i=0;i<points.size();++i)a.target[i]=points[i].p;
}
} // namespace overhaul
