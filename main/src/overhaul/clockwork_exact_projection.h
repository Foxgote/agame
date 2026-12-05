#pragma once
// Exact Clockwork compatibility projection, independently transcribed from
// pb2_body.cpp Body::chains. This is the first kernel for a parity profile;
// the live 12-point controller is NOT using it yet.
//
// A hard distance projection at equal inverse mass and zero XPBD compliance
// has the same mathematical solution. Preserve the source's midpoint form,
// divisor, branch predicates and floating-point operation order for parity.
// The source also changes velocities independently of position correction;
// these corrections are not ordinary XPBD velocity reconstruction.
#include <algorithm>
#include <array>
#include <cmath>

namespace overhaul::clockwork_exact {

enum AtomID { Toe, Leg1, Leg2, Arm1, Arm2, Chest, Neck, Head, Count };
enum class Relation { Fixed, Minimum, Maximum };
struct Constraint {
	int a, b;
	Relation relation;
	double length, damping;
	bool attachment = false;
};
inline constexpr std::array<Constraint, 20> constraints{{
	{Toe,Leg1,Relation::Maximum,31,1,true}, {Toe,Leg2,Relation::Maximum,31,1,true},
	{Toe,Leg1,Relation::Minimum,20,1}, {Toe,Leg2,Relation::Minimum,20,1},
	{Toe,Leg1,Relation::Fixed,29,.1}, {Toe,Leg2,Relation::Fixed,29,.1},
	{Chest,Arm1,Relation::Maximum,30,1,true}, {Chest,Arm2,Relation::Maximum,30,1,true},
	{Chest,Arm1,Relation::Minimum,15,1}, {Chest,Arm2,Relation::Minimum,15,1},
	{Toe,Chest,Relation::Fixed,23,1,true}, {Toe,Neck,Relation::Fixed,27,1},
	{Chest,Neck,Relation::Fixed,4,1,true}, {Neck,Head,Relation::Fixed,9,1,true},
	{Chest,Leg1,Relation::Minimum,50,1}, {Chest,Leg2,Relation::Minimum,50,1},
	{Leg1,Leg2,Relation::Minimum,5,.4}, {Leg1,Leg2,Relation::Maximum,30,1},
	{Leg1,Leg2,Relation::Maximum,30,.4}, {Toe,Head,Relation::Minimum,36,1}
}};

template<class V> struct Particle {
	V position{}, velocity{}; // velocity is in reference units per 1/30 s
};
template<class V> double magnitude(V v) {
	// Reference pb2::Vec::length uses hypot, not sqrt(dot(v,v)).
	return std::hypot(v.x,v.y);
}
inline bool active(const Constraint &c, double n) {
	return c.relation == Relation::Fixed ||
		(c.relation == Relation::Minimum && n < c.length) ||
		(c.relation == Relation::Maximum && n > c.length);
}
template<class V, class Linked, class Solid>
void project(std::array<Particle<V>,Count> &p, double tick_scale, bool lite,
		Linked linked, Solid solid) {
	for (int pass=0; pass<4; ++pass) {
		for (const auto &c: constraints) {
			if (!linked(c.a,c.b)) continue;
			auto &a=p[c.a], &b=p[c.b];
			const V difference=a.position-b.position;
			const double n=magnitude(difference);
			if (!active(c,n)) continue;
			const V center=(a.position+b.position)*.5;
			const double divisor=std::max(1.0,n);
			const V force=difference*((n-c.length)*c.damping*(lite?.125:.5)*tick_scale/divisor);
			b.velocity=b.velocity+force;
			a.velocity=a.velocity-force;
			if (c.damping==1) {
				const V half=(a.position-center)*(c.length/divisor);
				a.position=center+half;
				b.position=center-half;
			}
			if (tick_scale==1 && c.relation!=Relation::Minimum &&
					(n>c.length+10 || n>c.length*1.5+5 || n<c.length*.75-5) && solid(center)) {
				a.position=a.position+(center-b.position);
				b.position=center;
				a.velocity=a.velocity*.5;
				b.velocity=b.velocity*.5;
			}
		}
		const bool stress=std::any_of(constraints.begin(),constraints.end(),[&](const Constraint &c) {
			const double n=magnitude(p[c.a].position-p[c.b].position);
			const double error=std::abs(n-c.length);
			return linked(c.a,c.b) && c.damping==1 && active(c,n) &&
				error>15 && error>c.length*.5;
		});
		if (!stress) break;
	}
}
} // namespace overhaul::clockwork_exact
