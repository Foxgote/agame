#include "solver.h"
#include <algorithm>
#include <utility>

namespace overhaul {
namespace {
constexpr double tau = 6.283185307179586;
double angle(Vec a, Vec b) {
	return std::atan2(a.cross(b), a.dot(b));
}
double wrap(double a) {
	return std::remainder(a, tau);
}
double approach(double a, double b, double step) {
	return a + std::clamp(b - a, -step, step);
}
double clockwork_brake(double speed) {
	return std::copysign(std::max(0.0, std::abs(speed) * (5.0 / 6) - 15.0), speed);
}
bool directly_linked(const Rig &rig, int a, int b) {
	return std::any_of(rig.links.begin(), rig.links.end(), [a, b](const Link &link) {
		return (link.a == a && link.b == b) || (link.a == b && link.b == a);
	});
}
} //namespace

Rig humanoid() {
	enum { Hip, Chest, Neck, Head, LeftKnee, LeftBoot, RightKnee, RightBoot, LeftElbow, LeftHand, RightElbow, RightHand };
	Rig r;
	// Hip, chest, neck, head, then knee/boot and elbow/hand pairs.
	r.points = { { { 0, 0 }, 5, 6 }, { { 0, -22 }, 6, 7 }, { { 0, -30 }, 1.2, 4 }, { { 1, -39 }, 2.6, 7 },
		{ { -2, 13 }, 2.2, 4 }, { { -9, 27 }, 1.4, 5 }, { { 9, 13 }, 2.2, 4 }, { { 7, 27 }, 1.4, 5 },
		{ { -8, -9 }, 1.1, 3.5 }, { { -5, 3 }, .7, 3 }, { { 8, -12 }, 1.1, 3.5 }, { { 16, -19 }, .7, 3 } };
	r.hip = Hip;
	r.chest = Chest;
	r.feet = { LeftBoot, RightBoot };
	r.arms = { Rig::Arm{ LeftElbow, LeftHand }, Rig::Arm{ RightElbow, RightHand } };
	auto link = [&](int a, int b, double radius) {
		r.links.push_back({ a, b, (r.points[a].rest - r.points[b].rest).length(), .00000015, radius });
	};
	link(Hip, Chest, 4);
	link(Chest, Neck, 3);
	link(Neck, Head, 3);
	link(Hip, LeftKnee, 3);
	link(LeftKnee, LeftBoot, 3);
	link(Hip, RightKnee, 3);
	link(RightKnee, RightBoot, 3);
	link(Chest, LeftElbow, 2.5);
	link(LeftElbow, LeftHand, 2.5);
	link(Chest, RightElbow, 2.5);
	link(RightElbow, RightHand, 2.5);
	auto joint = [&](int a, int b, int c, double lo, double hi, double torque, double gait, double tuck, bool rest_relative = false) {
		double rest = angle(r.points[b].rest - r.points[a].rest, r.points[c].rest - r.points[b].rest);
		if (!rest_relative) { lo -= rest; hi -= rest; }
		r.joints.push_back({ a, b, c, rest, lo, hi, .000004, torque, gait, tuck });
	};
	joint(Hip, Chest, Neck, -.65, .65, 100000, 0, .10);
	joint(Chest, Neck, Head, -.8, .8, 60000, 0, -.12);
	joint(Chest, Hip, LeftKnee, -1.9, 1.25, 210000, .62, -.82);
	joint(Hip, LeftKnee, LeftBoot, -.08, 2.5, 155000, -.36, 1.35);
	joint(Chest, Hip, RightKnee, -1.9, 1.25, 210000, -.62, -.82);
	joint(Hip, RightKnee, RightBoot, -.08, 2.5, 155000, .36, 1.35);
	// Shoulder turns cross the -pi/pi seam. Store limits as excursions from rest.
	joint(Hip, Chest, LeftElbow, -1.6, 1.6, 48000, -.42, .22, true);
	joint(Chest, LeftElbow, LeftHand, -1.5, 1.5, 30000, .18, -.36, true);
	joint(Hip, Chest, RightElbow, -1.6, 1.6, 48000, .42, -.22, true);
	joint(Chest, RightElbow, RightHand, -1.5, 1.5, 30000, -.18, .36, true);
	return r;
}

Rig clockwork_physical_rig() {
	Rig r=humanoid();
	// Reference dimensions and starting geometry, but every point has mass.
	const int ids[]={0,5,7,9,11,1,2,3};
	const Vec offsets[]={{0,0},{-5,31},{5,31},{-5,7},{5,7},{0,-23},{0,-29},{0,-38}};
	const double radii[]={7,6,6,3,3,8,8,8};
	for(int i=0;i<8;++i)r.points[ids[i]]={offsets[i],1,radii[i]};
	// Lump 20% of the mass of each endpoint pair at the physical bend;
	// preserve total mass and approximately the reference inertia.
	for(int tip:{5,7,9,11}){
		const bool leg=tip<8;const int anchor=leg?0:1,mid=tip-1;
		const Vec a=r.points[anchor].rest,b=r.points[tip].rest,axis=b-a;
		const double l=leg?16:15;
		const Vec bend=(a+b)*.5+axis.unit().perp()*((leg?-1:1)*std::sqrt(std::max(0.0,l*l-axis.dot(axis)*.25)));
		r.points[mid]={bend,.2,leg?3.4:2.8};
		r.points[anchor].mass-=.1;r.points[tip].mass-=.1;
	}
	for(auto &l:r.links){
		l.length=(r.points[l.a].rest-r.points[l.b].rest).length();
		if(l.a==1&&l.b==2)l.length=4;
		if(l.a==0&&l.b==1)l.radius=6.5;
		if(l.a==1&&l.b==2)l.radius=5;
		if(l.a==2&&l.b==3)l.radius=6;
		l.compliance=1.5e-7;
	}
	for(auto &j:r.joints){
		j.rest=angle(r.points[j.b].rest-r.points[j.a].rest,r.points[j.c].rest-r.points[j.b].rest);
		// Preserve anatomical bend direction and actual joints. The old
		// reference can rotate its inferred shoulder/hip freely.
		double lo=-3.141592653589793,hi=3.141592653589793;
		if(j.b==4||j.b==6){lo=0;hi=2.65;}
		if(j.b==8||j.b==10){lo=-2.85;hi=0;}
		if(j.b==1&&j.c==2){lo=-1.25;hi=1.25;}
		if(j.b==2&&j.c==3){lo=-1.5;hi=1.5;}
		j.lower=lo-j.rest;j.upper=hi-j.rest;
	}
	return r;
}

Body::Body(Rig rig) :
		definition(std::move(rig)), points(definition.points.size()), hits(points.size()), safe(points.size()), lengths(definition.links.size()), limits(definition.joints.size()), motors(limits.size()), targets(limits.size()), target_rates(limits.size()) {
	reset({});
}
void Body::reset(Vec origin) {
	if (armed) {
		auto poses = armed->poses;
		const auto settings = armed->tuning;
		*armed = ArmedControl{};
		armed->poses = poses;
		armed->tuning = settings;
		armed->clockwork_root_position = origin + Vec{ 0, 35 };
	}
	for (int i = 0; i < int(points.size()); ++i) {
		const auto &p = definition.points[i];
		points[i] = { origin + p.rest, origin + p.rest, {}, p.mass > 0 ? 1 / p.mass : 0, p.radius };
		hits[i].count = 0;
	}
	for (int i = 0; i < int(targets.size()); ++i) {
		targets[i] = definition.joints[i].rest;
	}
	facts = {};
	plant = {};
	grip_lambda = {};
	overload_time = 0;
	authority = 1;
	phase = jump_age = 0;
	jump_held = jumping = false;
	exact_world.reset();
	if (armed && armed->tuning.clockwork_exact && points.size()==12) {
		exact_world.emplace(clockwork_compat::Vec{origin.x,origin.y+34});
		sync_clockwork_exact(true);
	} else {
		measure({}, {});
	}
}
void Body::impulse(Vec dv) {
	if (exact_world) {
		auto &b=exact_world->bodies[0];
		const clockwork_compat::Vec native{dv.x/30,dv.y/30};
		b.velocity+=native;
		for(auto &atom:b.atoms)atom.velocity+=native;
		sync_clockwork_exact(false);
		return;
	}
	for (auto &p : points) {
		if (p.inverse_mass > 0) {
			p.v += dv;
		}
	}
}

void solve_distance(Point &a, Point &b, const Link &link, Vec rest_axis, double dt, double &lambda) {
	const double w = a.inverse_mass + b.inverse_mass;
	if (w == 0) {
		return;
	}
	const Vec ab = b.p - a.p;
	const double n = ab.length(), alpha = link.compliance / (dt * dt);
	const Vec axis = n > 1e-9 ? ab * (1 / n) : rest_axis.unit();
	const double dl = (link.length - n - alpha * lambda) / (w + alpha);
	lambda += dl;
	a.p += axis * (-a.inverse_mass * dl);
	b.p += axis * (b.inverse_mass * dl);
}

void Body::solve_joint(int i, double dt) {
	const auto &j = definition.joints[i];
	Point &a = points[j.a], &b = points[j.b], &c = points[j.c];
	const Vec ab = b.p - a.p, bc = c.p - b.p;
	const double ab2 = ab.dot(ab), bc2 = bc.dot(bc);
	if (ab2 < 1e-8 || bc2 < 1e-8) {
		return;
	}
	const Vec ga = ab.perp() * (1 / ab2), gc = bc.perp() * (1 / bc2), gb = (ga + gc) * -1;
	const double w = a.inverse_mass * ga.dot(ga) + b.inverse_mass * gb.dot(gb) + c.inverse_mass * gc.dot(gc);
	if (w < 1e-12) {
		return;
	}
	auto apply = [&](double dl) {
		a.p += ga * (a.inverse_mass * dl);
		b.p += gb * (b.inverse_mass * dl);
		c.p += gc * (c.inverse_mass * dl);
	};
	const double current_angle = angle(ab, bc);
	auto limit_error = [&](int side) {
		const double excursion = wrap(side * current_angle - j.rest);
		return side * (excursion - std::clamp(excursion, j.lower, j.upper));
	};
	const bool physical=armed&&armed->tuning.clockwork_physical;
	const int side = armed ? armed->facing : 1;
	double error = limit_error(side);
	if(physical){
		// A facing change is an animation/control choice, not a physical
		// impact. Both signed flexions are admissible in the 2D projection.
		const double max_angle=j.b==4||j.b==6?2.65:j.b==8||j.b==10?2.85:j.b==2&&j.c==3?1.5:j.b==1&&j.c==2?1.25:3.141592653589793;
		error=current_angle-std::clamp(current_angle,-max_angle,max_angle);
	}
	if (!physical && armed && armed->limit_facing[i] != side) {
		// Turning the artwork must not project a knee instantly across its passive stop.
		if (error == 0) armed->limit_facing[i] = side;
		else {
			const double old_error = limit_error(armed->limit_facing[i]);
			if (std::abs(old_error)<std::abs(error)) error=old_error;
		}
	}
	if (error != 0) {
		// The passive limit wins over the active motor on this iteration.
		const double old = limits[i];
		const double trial = old - error / w;
		limits[i] = error < 0 ? std::max(0.0, trial) : std::min(0.0, trial);
		apply(limits[i] - old);
		return;
	}
	limits[i] = 0;
	const double cap = motor_cap(j, dt);
	if (cap == 0) {
		return;
	}
	const double alpha = j.compliance / (dt * dt);
	const double rate = (ga.dot(a.p - a.previous) + gb.dot(b.p - b.previous) + gc.dot(c.p - c.previous)) / dt;
	const double measured = armed ? current_angle : j.rest + wrap(current_angle-j.rest);
	const double dl = (-wrap(measured - targets[i]) - alpha * motors[i] - j.damping_time * (rate - target_rates[i])) /
			(w * (1 + j.damping_time / dt) + alpha);
	const double next = std::clamp(motors[i] + dl, -cap, cap);
	apply(next - motors[i]);
	motors[i] = next;
}

void Body::measure(Vec gravity, const std::vector<Surface> &terrain) {
	facts = {};
	double mass = 0;
	for (const Point &p : points) {
		if (p.inverse_mass > 0) {
			const double m = 1 / p.inverse_mass;
			mass += m;
			facts.center += p.p * m;
			facts.velocity += p.v * m;
		}
	}
	facts.momentum = facts.velocity;
	if (mass > 0) {
		facts.center = facts.center * (1 / mass);
		facts.velocity = facts.velocity * (1 / mass);
	}
	double inertia = 0, angular_momentum = 0;
	for (const Point &p : points) {
		if (p.inverse_mass > 0) {
			const Vec arm = p.p - facts.center;
			inertia += arm.dot(arm) / p.inverse_mass;
			angular_momentum += arm.cross(p.v - facts.velocity) / p.inverse_mass;
		}
	}
	facts.spin = inertia > 1e-9 ? angular_momentum / inertia : 0;
	const Vec spine = points[definition.chest].p - points[definition.hip].p;
	facts.orientation = std::atan2(spine.y, spine.x);
	const Vec up = gravity.unit() * -1;
	for (int i = 0; i < int(points.size()); ++i) {
		facts.contacts += hits[i].count;
		for (int k = 0; k < hits[i].count; ++k) {
			const auto &h = hits[i].contacts[k];
			if (h.surface >= int(terrain.size()) || h.normal.dot(up) <= .45 || h.depth <= 1e-8) {
				continue;
			}
			const auto &surface = terrain[h.surface];
			const Vec edge = surface.b - surface.a;
			const double along = std::clamp((points[i].p - surface.a).dot(edge) / std::max(1e-12, edge.dot(edge)), 0.0, 1.0);
			if ((points[i].p - (surface.a + edge * along)).length() <= points[i].radius + .15) {
				facts.load_normal += h.normal;
				if (i == definition.feet[0] || i == definition.feet[1]) {
					facts.support_normal += h.normal;
					facts.traction = std::max(facts.traction, surface.material.static_friction);
				}
			}
		}
	}
	if (armed && armed->tuning.clockwork_physical && up.dot(up) > .5) {
		// A resting sole may have no penetration correction this tick.
		for (int i : definition.feet) {
			const auto &p = points[i];
			for (const auto &surface : terrain) {
				const Vec edge = surface.b - surface.a;
				const double length2 = edge.dot(edge);
				if (length2 < 1e-12) continue;
				Vec normal = edge.unit().perp();
				if (normal.dot(up) < 0) normal = normal * -1;
				if (normal.dot(up) < .55 || p.v.dot(normal) > 45) continue;
				const double t = (p.p - surface.a).dot(edge) / length2;
				if (t < 0 || t > 1) continue;
				const double gap = (p.p - surface.a - edge * t).dot(normal) - p.radius;
				if (gap >= -.5 && gap <= 1.5) {
					facts.load_normal += normal;
					facts.support_normal += normal;
					facts.traction = std::max(facts.traction, surface.material.static_friction);
				}
			}
		}
	}
	facts.supported = facts.support_normal.dot(facts.support_normal) > 0;
	facts.support_normal = facts.support_normal.unit();
	facts.load_normal = facts.load_normal.unit();
	for (const auto &l : definition.links) {
		facts.max_stretch = std::max(facts.max_stretch, std::abs((points[l.b].p - points[l.a].p).length() - l.length));
	}
}

void Body::drive(double dt, Vec gravity, const Input &in) {
	authority = approach(authority, in.relax ? 0 : 1, dt * (in.relax ? 16 : tuning.authority_rate));
	const Vec spine = (points[definition.chest].p - points[definition.hip].p).unit();
	const Vec up = gravity.unit() * -1;
	const Vec normal = facts.supported ? facts.support_normal : up;
	const Vec tangent = (normal.dot(normal) > 0 ? normal : spine).perp();
	const double along = facts.velocity.dot(tangent);
	const double movement = std::clamp(in.move, -1.0, 1.0);
	const double wish = movement * tuning.speed * (in.crouch ? .48 : 1);
	double turn_accel = 0;
	if (in.relax) {
		turn_accel = movement * tuning.angular_assist;
	} else {
		// A bounded external arcade assist. A boost already faster than the request coasts.
		if (facts.supported || movement != 0) {
			const double bound = (facts.supported ? tuning.ground_accel * facts.traction : tuning.air_accel) * dt;
			if (movement == 0 || along * movement < wish * movement) {
				impulse(tangent * (std::clamp(wish - along, -bound, bound) * authority));
			}
		}
		if (in.jump && !jump_held && facts.supported) {
			impulse(normal * std::max(0.0, tuning.jump_speed - facts.velocity.dot(normal)));
			jumping = true;
			jump_age = 0;
		}
		if (!in.jump && jump_held && jumping) {
			const double early = std::max(0.0, 1 - jump_age / std::max(dt, tuning.jump_cut_window));
			impulse(up * (-tuning.jump_cut_fraction * early * std::max(0.0, facts.velocity.dot(up))));
			jumping = false;
		}
		if ((!plant.attached || facts.supported) && facts.load_normal.dot(facts.load_normal) > 0) {
			turn_accel = std::clamp(62 * angle(spine, facts.load_normal) - tuning.angular_damping * facts.spin,
								 -tuning.angular_assist, tuning.angular_assist) *
					authority;
		}
	}
	if (in.relax || (!in.jump && facts.supported)) {
		jumping = false;
	}
	jump_held = in.jump;
	if (jumping) {
		jump_age += dt;
	}
	for (auto &p : points) {
		if (p.inverse_mass > 0) {
			p.v += (p.p - facts.center).perp() * (turn_accel * dt);
		}
	}
	phase = std::remainder(phase + along * dt * .085, tau);
	for (int i = 0; i < int(targets.size()); ++i) {
		const auto &j = definition.joints[i];
		const double gait = j.gait * std::sin(phase) * std::min(1.0, std::abs(along) / 100);
		double request = gait + (in.crouch ? j.tuck : 0);
		if (plant.arm >= 0) {
			const auto &arm = definition.arms[plant.arm];
			if (j.c == arm.elbow) request = wrap(reach_angles[0] - j.rest);
			if (j.c == arm.hand) request = wrap(reach_angles[1] - j.rest);
		}
		const double next = j.rest + std::clamp(request, j.lower, j.upper);
		target_rates[i] = wrap(next - targets[i]) / dt;
		targets[i] = next;
	}
}

void Body::solve_contacts(const std::vector<Surface> &terrain) {
	for (int i = 0; i < int(points.size()); ++i) {
		auto &p = points[i];
		if (p.inverse_mass > 0) {
			p.p = slide_disk(safe[i], p.p, p.radius, terrain, hits[i]);
		}
	}
	for (const auto &l : definition.links) {
		Point &a = points[l.a], &b = points[l.b];
		const int samples = std::max(1, int(std::ceil(l.length / (2 * l.radius))));
		for (int k = 1; k < samples; ++k) {
			const double t = double(k) / samples, u = 1 - t;
			const Vec start = safe[l.a] * u + safe[l.b] * t, end = a.p * u + b.p * t;
			PointContacts shaft;
			const Vec delta = slide_disk(start, end, l.radius, terrain, shaft) - end;
			if (!shaft.count) {
				continue;
			}
			const double w = u * u * a.inverse_mass + t * t * b.inverse_mass;
			if (w == 0) {
				continue;
			}
			a.p += delta * (u * a.inverse_mass / w);
			b.p += delta * (t * b.inverse_mass / w);
		}
	}
	// A shaft projection can push a joint toward a different face of a corner.
	for (int i = 0; i < int(points.size()); ++i) {
		auto &p = points[i];
		if (p.inverse_mass > 0) {
			p.p = slide_disk(safe[i], p.p, p.radius, terrain, hits[i]);
		}
		safe[i] = p.p;
	}
}

void Body::solve_self_contacts() {
	for (int i = 0; i < int(points.size()); ++i) {
		auto &a = points[i];
		for (int j = i + 1; j < int(points.size()); ++j) {
			auto &b = points[j];
			if (directly_linked(definition, i, j)) {
				continue;
			}
			const double weight = a.inverse_mass + b.inverse_mass;
			const double rest_distance = (definition.points[j].rest - definition.points[i].rest).length();
			const double minimum = std::min(a.radius + b.radius, rest_distance);
			if (weight == 0 || minimum <= 0) {
				continue;
			}
			Vec delta = b.p - a.p;
			const double distance = delta.length();
			if (distance >= minimum) {
				continue;
			}
			if (distance > 1e-9) {
				delta = delta * (1 / distance);
			} else {
				delta = (definition.points[j].rest - definition.points[i].rest).unit();
				if (delta.length() == 0) {
					delta = { 1, 0 };
				}
			}
			const double correction = minimum - distance;
			a.p += delta * (-correction * a.inverse_mass / weight);
			b.p += delta * (correction * b.inverse_mass / weight);
		}
	}
}

void Body::step(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &in) {
	if (!(dt > 0) || !std::isfinite(dt)) {
		return;
	}
	// Exact profile is the sole dynamics authority. The 12 points are a
	// read-only presentation of eight solved atoms and four derived bends.
	// It is deliberately scoped to the fixed 120 Hz Clockwork Plains room.
	if (exact_world && armed && armed->tuning.clockwork_exact) {
		if (std::abs(dt-1.0/120)>1e-10 || gravity.x!=0 || gravity.y!=450) return;
		exact_world->step(in.move,in.jump,in.crouch,in.relax,in.fire,{in.cursor.x,in.cursor.y});
		sync_clockwork_exact(false);
		armed->phase=in.relax?ArmedPhase::Relax:armed->recovering?ArmedPhase::Prepare:
			facts.supported?ArmedPhase::Ground:ArmedPhase::Air;
		return;
	}
	// Re-evaluate previous contacts against the current gravity before consuming them.
	measure(gravity, terrain);
	const bool physical = armed && armed->tuning.clockwork_physical;
	const bool new_clockwork = armed && (armed->tuning.clockwork_controller || physical);
	if (physical) {
		drive_clockwork_physical(dt, gravity, terrain, in);
	} else if (new_clockwork) {
		drive_clockwork(dt, gravity, terrain, in);
	} else if (armed) {
		drive_armed(dt, gravity, terrain, in);
	} else {
		prepare_plant(terrain, in);
		drive(dt, gravity, in);
	}
	const bool clockwork_relax = armed && !new_clockwork && armed->clockwork_plains_mode && in.relax;
	// Low carry converts native velocity to displacement/sec. The physical
	// rig needs a separate effective acceleration: its pose and constraint
	// dynamics do not reproduce the reference root/atom momentum transfer.
	// Calibrated against the held jump-X and turning traces; leave active
	// gravity, the legacy controller and the exact reference unchanged.
	constexpr double physical_ragdoll_gravity_scale = .86;
	const Vec step_gravity = new_clockwork && armed->clockwork_carry_active
		? gravity * (physical ? physical_ragdoll_gravity_scale : 1.25) : gravity;
	if (new_clockwork) armed->clockwork_head_impact = 0;
	if (armed) {
		for (size_t i = 0; i < points.size(); ++i) {
			points[i].radius = definition.points[i].radius;
		}
		if (clockwork_relax) {
			constexpr int parkour_points[] = { 0, 5, 7, 9, 11, 1, 2, 3 };
			constexpr double clockwork_radii[] = { 7, 6, 6, 3, 3, 8, 8, 8 };
			for (size_t i = 0; i < std::size(parkour_points); ++i) {
				points[parkour_points[i]].radius = clockwork_radii[i];
			}
		}
	}
	for (int i = 0; i < int(points.size()); ++i) {
		auto &p = points[i];
		safe[i] = p.previous = p.p;
		hits[i].count = 0;
		if (p.inverse_mass > 0) {
			p.v += step_gravity * dt;
			p.p += p.v * dt;
		}
	}
	solve_contacts(terrain);
	std::fill(lengths.begin(), lengths.end(), 0);
	std::fill(limits.begin(), limits.end(), 0);
	std::fill(motors.begin(), motors.end(), 0);
	for (int pass = 0; pass < tuning.iterations; ++pass) {
		for (int i = 0; i < int(definition.links.size()); ++i) {
			const auto &l = definition.links[i];
			solve_distance(points[l.a], points[l.b], l, definition.points[l.b].rest - definition.points[l.a].rest, dt, lengths[i]);
		}
		if (physical) solve_clockwork_physical_pose(dt);
		for (int i = 0; i < int(definition.joints.size()); ++i) {
			solve_joint(i, dt);
		}
		if (plant.attached) {
			solve_plant(dt);
		}
		solve_contacts(terrain);
		if (armed && armed->tuning.atom_self_collision) {
			solve_self_contacts();
		}
	}
	for (int i = 0; i < int(points.size()); ++i) {
		auto &p = points[i];
		if (p.inverse_mass == 0) {
			continue;
		}
		const Vec incoming = p.v;
		p.v = (p.p - p.previous) * (1 / dt);
		for (int k = 0; k < hits[i].count; ++k) {
			const auto &h = hits[i].contacts[k];
			const double vn = p.v.dot(h.normal);
			const auto &material = terrain[h.surface].material;
			const double approach_speed = -incoming.dot(h.normal);
			if (new_clockwork && (i == 2 || i == 3)) {
				armed->clockwork_head_impact = std::max(armed->clockwork_head_impact, approach_speed);
			}
			const double rebound = physical
					? std::max(0.0,approach_speed)*(armed->recovering||in.relax?armed->tuning.parity_restitution:0)
					: clockwork_relax ? std::max(0.0, approach_speed) * .5
					: approach_speed > 45 ? material.restitution * approach_speed : 0;
			if (physical && approach_speed>0) {
				// Restitution uses pre-impact velocity, not penetration correction.
				p.v += h.normal*(rebound-vn);
			} else p.v += h.normal * std::max(0.0, rebound - vn);
			if (physical) {
				const Vec tangent=h.normal.perp();
				const double slip=p.v.dot(tangent);
				const double carry=armed->clockwork_carry_active?armed->tuning.parity_carry:1;
				const double braked=std::copysign(std::max(0.0,std::abs(slip)*5/6-15*carry),slip);
				// Ground drive already applies its own braking during active stance.
				if (armed->recovering || in.relax) p.v += tangent * (braked - slip);
			} else if (clockwork_relax) {
				if (std::abs(h.normal.x) > .5) {
					p.v.y = clockwork_brake(p.v.y);
				} else {
					p.v.x = clockwork_brake(p.v.x);
				}
			} else {
				const Vec tangent = h.normal.perp();
				const double normal_impulse_per_mass = std::max(h.depth / dt, rebound - vn);
				const double slip = p.v.dot(tangent);
				const double kinetic = material.kinetic_friction * normal_impulse_per_mass;
				p.v += tangent * (std::abs(slip) <= material.static_friction * normal_impulse_per_mass ? -slip : std::clamp(-slip, -kinetic, kinetic));
			}
		}
	}
	if (armed && armed->tuning.atom_self_collision) {
		for (int i = 0; i < int(points.size()); ++i) {
			const auto &a = points[i];
			for (int j = i + 1; j < int(points.size()); ++j) {
				const auto &b = points[j];
				const double weight = a.inverse_mass + b.inverse_mass;
				if (weight == 0 || directly_linked(definition, i, j)) {
					continue;
				}
				const Vec delta = b.p - a.p;
				const double rest_distance = (definition.points[j].rest - definition.points[i].rest).length();
				const double minimum = std::min(a.radius + b.radius, rest_distance);
				const double distance = delta.length();
				if (minimum <= 0 || distance > minimum + 1e-3) {
					continue;
				}
				const Vec normal = distance > 1e-9 ? delta.unit()
						: (definition.points[j].rest - definition.points[i].rest).unit();
				const double closing_speed = (b.v - a.v).dot(normal);
				if (closing_speed < 0) {
					const double impulse = -closing_speed / weight;
					points[i].v += normal * (-impulse * a.inverse_mass);
					points[j].v += normal * (impulse * b.inverse_mass);
				}
			}
		}
	}
	measure(gravity, terrain);
	for (int i = 0; i < int(motors.size()); ++i) {
		const double cap = motor_cap(definition.joints[i], dt);
		if (cap > 0) {
			facts.motor_use = std::max(facts.motor_use, std::abs(motors[i]) / cap);
		}
	}
	finish_plant(dt);
	if (physical) ++armed->physical_steps;
	if (new_clockwork) {
		// Compatibility telemetry only: derived from the solved body. Never
		// correct positions, velocities or support after contact resolution.
		const Vec up = gravity.unit() * -1;
		armed->clockwork_root_position = points[definition.hip].p - up * 34;
		armed->clockwork_root_velocity = points[definition.hip].v * (1.0 / 30);
		armed->clockwork_supported = facts.supported;
	}
	if (armed && !new_clockwork && armed->clockwork_plains_mode && armed->clockwork_root_active &&
			armed->wall < 0 && !plant.attached &&
			armed->push_time <= 0) {
		const double motor_use = facts.motor_use;
		const Vec target_hip = armed->clockwork_root_position - Vec{ 0, 35 };
		const Vec position_delta = target_hip - points[definition.hip].p;
		const Vec velocity_delta = armed->clockwork_root_velocity * 30 - points[definition.hip].v;
		for (auto &p : points) {
			p.p += position_delta;
			p.previous += position_delta;
			p.v += velocity_delta;
		}
		measure(gravity, terrain);
		facts.supported = armed->clockwork_supported;
		facts.support_normal = facts.supported ? Vec{ 0, -1 } : Vec{};
		facts.traction = facts.supported ? 1 : 0;
		facts.motor_use = motor_use;
	}
}

} // namespace overhaul

#include "clockwork_compat_world.inl"
