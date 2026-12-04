#include "pb2_body.h"
#include <algorithm>
#include <limits>

namespace pb2 {
namespace {
constexpr double GRAVITY = 0.5;
// Maximum correction of the playground's upright reference while it reacquires a pose.
constexpr double ROOT_CORRECTION_PER_REFERENCE_TICK = 12;
constexpr double MISS = std::numeric_limits<double>::infinity();
struct Link {
	Bone a, b;
	int type;
	double length, damping;
	bool attachment = false;
};
// create_player / Connect. 0 = fixed, 1 = minimum, 2 = maximum.
constexpr Link LINKS[] = {
	{ TOE, LEG1, 2, 31, 1, true }, { TOE, LEG2, 2, 31, 1, true }, { TOE, LEG1, 1, 20, 1 }, { TOE, LEG2, 1, 20, 1 },
	{ TOE, LEG1, 0, 29, .1 }, { TOE, LEG2, 0, 29, .1 }, { BODY, ARM1, 2, 30, 1, true }, { BODY, ARM2, 2, 30, 1, true },
	{ BODY, ARM1, 1, 15, 1 }, { BODY, ARM2, 1, 15, 1 }, { TOE, BODY, 0, 23, 1, true }, { TOE, HEAD_START, 0, 27, 1 },
	{ BODY, HEAD_START, 0, 4, 1, true }, { HEAD_START, HEAD_END, 0, 9, 1, true }, { BODY, LEG1, 1, 50, 1 }, { BODY, LEG2, 1, 50, 1 },
	{ LEG1, LEG2, 1, 5, .4 }, { LEG1, LEG2, 2, 30, 1 }, { LEG1, LEG2, 2, 30, .4 }, { TOE, HEAD_END, 1, 36, 1 }
};
bool active(const Link &link, double n) {
	return link.type == 0 || (link.type == 1 && n < link.length) || (link.type == 2 && n > link.length);
}
bool solid(Vec p, const Room &room) {
	return std::any_of(room.begin(), room.end(), [&](Box b) {
		return p.x >= b.x && p.x <= b.x + b.w && p.y >= b.y && p.y <= b.y + b.h;
	});
}
double brake(double v, double amount) {
	return std::copysign(std::max(0.0, std::abs(v) - amount), v);
}
double retain(double per_tick, double fraction) {
	return fraction == 1 ? per_tick : std::pow(per_tick, fraction);
}
// If a reference tick maps v to drag*v + drive, the drive over a
// fractional tick scales by this geometric sum. This keeps terminal speed.
constexpr double GROUND_DRAG = 5.0 / 6;
double ground_gain(double fraction) {
	return fraction == 1 ? 1 : (1 - retain(GROUND_DRAG, fraction)) / (1 - GROUND_DRAG);
}
double ground_brake(double speed, double fraction) {
	return brake(speed * retain(GROUND_DRAG, fraction), 1.5 * ground_gain(fraction));
}
// Point sweep against an expanded static box. The first entered face supplies the normal.
double sweep(Vec p, Vec d, Box b, Vec &normal) {
	// Most atom, link and droplet sweeps span only a few pixels of the room.
	const Vec end = p + d;
	if ((p.x < b.x && end.x < b.x) || (p.x > b.x + b.w && end.x > b.x + b.w) ||
			(p.y < b.y && end.y < b.y) || (p.y > b.y + b.h && end.y > b.y + b.h)) return MISS;
	double enter = -MISS, leave = MISS;
	auto slab = [&](double origin, double motion, double lo, double hi, Vec axis) {
		if (std::abs(motion) < 1e-12) {
			return origin >= lo && origin <= hi;
		}
		double a = (lo - origin) / motion, z = (hi - origin) / motion;
		if (a > z) {
			std::swap(a, z);
		}
		if (a > enter) {
			enter = a;
			normal = axis * (motion > 0 ? -1 : 1);
		}
		leave = std::min(leave, z);
		return enter <= leave;
	};
	if (!slab(p.x, d.x, b.x, b.x + b.w, { 1, 0 }) || !slab(p.y, d.y, b.y, b.y + b.h, { 0, 1 }) || leave < 0 || enter > 1) {
		return MISS;
	}
	return std::max(0.0, enter);
}
Box expanded(Box b, double r) {
	return { b.x - r, b.y - r, b.w + 2 * r, b.h + 2 * r };
}

constexpr double SKIN = .0001;

// Slide each displacement, including joint corrections, on the solid faces.
void slide_atom(Atom &atom, Vec start, Vec target, const Room &room) {
	Vec motion = target - start;
	for (int pass = 0; pass < 3; ++pass) {
		Vec normal;
		double first = MISS;
		for (Box raw : room) {
			Box b = expanded(raw, atom.radius);
			if ((start.x <= b.x && motion.x <= 0) || (start.x >= b.x + b.w && motion.x >= 0) ||
					(start.y <= b.y && motion.y <= 0) || (start.y >= b.y + b.h && motion.y >= 0)) {
				continue;
			}
			Vec face;
			double t = sweep(start, motion, b, face);
			if (t < first && motion.dot(face) < 0) {
				first = t;
				normal = face;
			}
		}
		if (first > 1) {
			break;
		}
		start += motion * first + normal * SKIN;
		motion = motion * (1 - first);
		motion -= normal * motion.dot(normal);
		atom.velocity -= normal * std::min(0.0, atom.velocity.dot(normal));
	}
	atom.pos = start + motion;
}

struct JointPath {
	Vec from_a, from_b; // Directions toward each other, or toward the exposed edge.
	double length;
};

// If the atoms are on opposite faces, a straight pull drives both deeper
// into the slab. Follow the shortest route along its outside corner(s).
JointPath around_box(const Atom &a, const Atom &b, Box box, JointPath direct) {
	Box outer = expanded(box, std::max(a.radius, b.radius) + .01);
	Vec corners[] = { { outer.x, outer.y }, { outer.x + outer.w, outer.y },
		{ outer.x + outer.w, outer.y + outer.h }, { outer.x, outer.y + outer.h } };
	bool visible_a[4], visible_b[4];
	for (int i = 0; i < 4; ++i) {
		visible_a[i] = trace_box(a.pos, corners[i] - a.pos, box, a.radius - SKIN) > 1;
		visible_b[i] = trace_box(b.pos, corners[i] - b.pos, box, b.radius - SKIN) > 1;
	}
	double shortest = MISS;
	JointPath result = direct;
	for (int i = 0; i < 4; ++i) {
		for (int j = 0; j < 4; ++j) {
			if (!visible_a[i] || !visible_b[j] || std::abs(i - j) == 2) {
				continue;
			}
			Vec first = corners[i] - a.pos, last = corners[j] - b.pos;
			double length = first.length() + (corners[j] - corners[i]).length() + last.length();
			if (length < shortest) {
				shortest = length;
				result = {first, last, length};
			}
		}
	}
	return result;
}
} //namespace

double trace_box(Vec p, Vec d, Box b, double r, Vec *normal) {
	Vec face;
	double t = sweep(p, d, expanded(b, r), face);
	if (normal) *normal = face;
	return t;
}
SurfaceHit resolve_surface_hit(Vec point, Vec face, const Room &room, bool beam, Vec &velocity, double &power) {
	const double normal_speed = velocity.dot(face);
	const double tangent_speed = (velocity - face * normal_speed).length();
	SurfaceHit outcome = SurfaceHit::pass;
	if (beam) {
		power *= .35;
	} else if (normal_speed < 0 && -normal_speed < tangent_speed * .5) {
		velocity -= face * (2 * normal_speed);
		power *= .5;
		outcome = SurfaceHit::bounce;
	} else {
		Vec probe = point + velocity * std::min(.816, .57 * power);
		for (Box box : room) {
			if (trace_box(probe, {}, box) == 0) return SurfaceHit::stop;
		}
		power *= .7;
	}
	return power < .4 ? SurfaceHit::stop : outcome;
}
double trace_circle(Vec p, Vec d, Vec center, double r) {
	Vec offset = p - center;
	double c = offset.dot(offset) - r * r, a = d.dot(d), b = offset.dot(d);
	if (c <= 0) {
		return 0;
	}
	double disc = b * b - a * c;
	if (a < 1e-12 || b >= 0 || disc < 0) {
		return MISS;
	}
	double t = (-b - std::sqrt(disc)) / a;
	return t <= 1 ? t : MISS;
}
Body::Body(Vec spawn) :
		pos(spawn) {
	const Vec offsets[COUNT] = { { 0, -34 }, { -5, -3 }, { 5, -3 }, { -5, -27 }, { 5, -27 }, { 0, -57 }, { 0, -63 }, { 0, -72 } };
	const double radii[COUNT] = { 7, 6, 6, 3, 3, 8, 8, 8 };
	for (int i = 0; i < COUNT; ++i) {
		atoms[i] = { spawn + offsets[i], {}, radii[i], spawn + offsets[i] };
	}
}

bool Body::linked(Bone a, Bone b) const {
	if ((broken_groups & 1u) && ((a <= LEG2) != (b <= LEG2))) return false;
	return detached == 0 || (!is_detached(a) && !is_detached(b)) || (a >= HEAD_START && b >= HEAD_START);
}
Vec Body::limb_origin(Bone limb) const {
	if (is_detached(limb)) {
		return loose_limbs[limb - LEG1].root.pos;
	}
	return atoms[limb <= LEG2 ? TOE : BODY].pos;
}
bool Body::sever(Bone bone, Vec launch) {
	if (is_detached(bone) || bone == TOE || bone == BODY) {
		return false;
	}
	if (bone >= HEAD_START) {
		detached |= (1u << HEAD_START) | (1u << HEAD_END);
		atoms[HEAD_START].velocity += launch * .85;
		atoms[HEAD_END].velocity += launch;
		hp = 0;
		stability = -.5;
	} else {
		auto &part = loose_limbs[bone - LEG1];
		part.root = atoms[bone <= LEG2 ? TOE : BODY];
		part.root.radius = bone <= LEG2 ? 3.4 : 2.8;
		part.root.stored = part.root.pos;
		part.length = std::max(1.0, (part.root.pos - atoms[bone].pos).length());
		detached |= 1u << bone;
		part.root.velocity += launch * .8;
		atoms[bone].velocity += launch;
	}
	return true;
}
double Body::feet_y() const {
	if (is_detached(LEG1)) {
		return is_detached(LEG2) ? atoms[TOE].pos.y : atoms[LEG2].pos.y;
	}
	return is_detached(LEG2) ? atoms[LEG1].pos.y : (atoms[LEG1].pos.y + atoms[LEG2].pos.y) * .5;
}
void Body::turn(Bone bone, Vec target, double strength) {
	if (is_detached(bone)) {
		return;
	}
	// TurnBone at GSPEED=GSPEED2=1.
	if (strength > .5) {
		strength = 1;
	}
	double weight = std::min(1.0, strength * strength * .5);
	Atom &a = atoms[bone];
	a.pos += (target - a.pos) * (tick_scale == 1 ? weight : 1 - retain(1 - weight, tick_scale));
	if (lite && weight > .2) {
		a.stored += (target - a.pos) * weight;
	}
	a.velocity += (target - a.pos) * (weight * tick_scale);
	if (tick_scale == 1) {
		a.velocity = (a.velocity * 4 + velocity) * .2;
	} else {
		a.velocity = velocity + (a.velocity - velocity) * retain(.8, tick_scale);
	}
}

void Body::chains(const Room &room) {
	for (int pass = 0; pass < 4; ++pass) {
		for (const Link &link : LINKS) {
			if (!linked(link.a, link.b)) {
				continue;
			}
			Atom &a = atoms[link.a], &b = atoms[link.b];
			Vec difference = a.pos - b.pos;
			double n = difference.length();
			if (!active(link, n)) {
				continue;
			}
			Vec center = (a.pos + b.pos) * .5;
			double divisor = std::max(1.0, n);
			Vec force = difference * ((n - link.length) * link.damping * (lite ? .125 : .5) * tick_scale / divisor);
			b.velocity += force;
			a.velocity -= force;
			if (link.damping == 1) {
				Vec half = (a.pos - center) * (link.length / divisor);
				a.pos = center + half;
				b.pos = center - half;
			}
			if (tick_scale == 1 && link.type != 1 && (n > link.length + 10 || n > link.length * 1.5 + 5 || n < link.length * .75 - 5) && solid(center, room)) {
				// Physics2 compresses stressed links inside a solid and dissipates velocity.
				a.pos += center - b.pos;
				b.pos = center;
				a.velocity = a.velocity * .5;
				b.velocity = b.velocity * .5;
			}
		}
		bool stress = std::any_of(std::begin(LINKS), std::end(LINKS), [&](const Link &link) {
			double n = (atoms[link.a].pos - atoms[link.b].pos).length();
			double error = std::abs(n - link.length);
			return linked(link.a, link.b) && link.damping == 1 && active(link, n) && error > 15 && error > link.length * .5;
		});
		if (!stress) {
			break;
		}
	}
}

void Body::integrate(const Room &room, bool predict) {
	predicted = lite && predict;
	const double step = lite ? 2 : tick_scale;
	auto advance_atom = [&](Atom &a, bool attached) {
		if (predicted) {
			a.pos = a.stored + a.velocity;
			return;
		}
		Vec start = a.pos;
		a.stored = start;
		// In free flight Low advances 1 velocity unit on a full solve and
		// 1.5 on the following predicted sample. Preserve their mean travel.
		double carry = tick_scale < 1 && stability < 0 ? 1.25 : 1;
		a.pos += a.velocity * (step * carry);
		bool supported = false;
		for (Box box : room) {
			if (a.pos.x >= box.x && a.pos.x <= box.x + box.w && a.pos.y + a.radius + 1 >= box.y && a.pos.y <= box.y + box.h) {
				supported = true;
			}
		}
		if (!supported) {
			a.velocity.y += GRAVITY * step;
		}
		for (Box raw : room) {
			Box b = expanded(raw, a.radius);
			Vec normal;
			double t = sweep(start, a.pos - start, b, normal);
			if (t > 1) {
				continue;
			}
			const double distances[] = { a.pos.x - b.x, b.x + b.w - a.pos.x, a.pos.y - b.y, b.y + b.h - a.pos.y };
			if (t == 0) {
				auto edge = std::min_element(std::begin(distances), std::end(distances));
				if (*edge < 0) {
					continue;
				}
				const Vec normals[] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
				normal = normals[edge - distances];
			}
			const double incoming = -a.velocity.dot(normal);
			if (normal.x != 0) {
				a.pos.x = normal.x < 0 ? b.x : b.x + b.w;
			} else {
				a.pos.y = normal.y < 0 ? b.y : b.y + b.h;
			}
			if (incoming <= 0) {
				continue;
			}
			a.velocity += normal * (incoming * 1.5);
			if (normal.x != 0) {
				a.velocity.y = brake(a.velocity.y * 5 / 6, GRAVITY);
			} else {
				a.velocity.x = brake(a.velocity.x * 5 / 6, GRAVITY);
			}
			if (incoming > 3) {
				++wall_hits;
			}
			if (attached && stability < 0 && incoming > 18) {
				hp = std::max(0.0, hp - incoming * incoming * .05);
			}
		}
	};
	for (int i = 0; i < COUNT; ++i) {
		advance_atom(atoms[i], !is_detached(i));
	}
	for (int i = LEG1; i <= ARM2; ++i) {
		if (is_detached(i)) {
			advance_atom(loose_limbs[i - LEG1].root, false);
		}
	}
}

// Pose, link and actor corrections can move an atom after its velocity sweep.
// In the clock scene, clip that remaining path against the same solid faces.
void Body::constrain_atom_motion(const Room &room) {
	for (Atom &a : atoms) {
		Vec start = a.stored;
		// The Flash spawn places foot centers three pixels inside the floor's
		// expanded box. Start the sweep on the nearest valid face.
		for (Box raw : room) {
			Box b = expanded(raw, a.radius);
			double depths[] = { start.x - b.x, b.x + b.w - start.x, start.y - b.y, b.y + b.h - start.y };
			auto nearest = std::min_element(std::begin(depths), std::end(depths));
			if (*nearest > 0) {
				const Vec normals[] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
				start += normals[nearest - depths] * (*nearest + .0001);
			}
		}
		slide_atom(a, start, a.pos, room);
	}

	// The pose and the contact sweep both run after the Flash chain solve.
	// Close the physical attachments here while each correction can still slide.
	Vec lo = atoms[0].pos, hi = lo;
	double padding = 20; // A folded 16 px shin can extend beyond both end atoms.
	for (const Atom &a : atoms) {
		lo.x = std::min(lo.x, a.pos.x);
		lo.y = std::min(lo.y, a.pos.y);
		hi.x = std::max(hi.x, a.pos.x);
		hi.y = std::max(hi.y, a.pos.y);
		padding = std::max(padding, a.radius);
	}
	bool near_terrain = std::any_of(room.begin(), room.end(), [&](Box b) {
		return lo.x <= b.x + b.w + padding && hi.x >= b.x - padding && lo.y <= b.y + b.h + padding && hi.y >= b.y - padding;
	});
	static const Room empty;
	const Room &solids = near_terrain ? room : empty;
	for (int pass = 0; pass < 12; ++pass) {
		bool corrected = false;
		for (const Link &link : LINKS) {
			if (!link.attachment || !linked(link.a, link.b)) {
				continue;
			}
			Atom &a = atoms[link.a], &b = atoms[link.b];
			Vec span = b.pos - a.pos;
			JointPath path{span, span * -1, span.length()};
			for (Box box : solids) {
				if (trace_box(a.pos, span, box, std::min(a.radius, b.radius) - SKIN) <= 1) {
					path = around_box(a, b, box, path);
					break;
				}
			}
			double stretch = path.length - link.length;
			if (stretch <= .25) {
				continue;
			}
			corrected = true;
			double pull = std::min(4.0, stretch * .5);
			Vec da = path.from_a.unit(), db = path.from_b.unit();
			slide_atom(a, a.pos, a.pos + da * std::min(pull, path.from_a.length()), solids);
			slide_atom(b, b.pos, b.pos + db * std::min(pull, path.from_b.length()), solids);
			double separating = -(a.velocity.dot(da) + b.velocity.dot(db));
			if (separating > 0) {
				a.velocity += da * (separating * .5);
				b.velocity += db * (separating * .5);
			}
		}
		if (!corrected) {
			break;
		}
	}
	for (int i = LEG1; i <= ARM2; ++i) {
		if (!is_detached(i)) {
			continue;
		}
		auto &part = loose_limbs[i - LEG1];
		Atom &tip = atoms[i];
		Vec axis = tip.pos - part.root.pos;
		Vec direction = axis.unit();
		Vec adjustment = direction * ((axis.length() - part.length) * .5);
		slide_atom(part.root, part.root.pos, part.root.pos + adjustment, room);
		slide_atom(tip, tip.pos, tip.pos - adjustment, room);
		Vec relative = direction * ((tip.velocity - part.root.velocity).dot(direction) * .5);
		tip.velocity -= relative;
		part.root.velocity += relative;
	}
	fit_limb_bends(solids);
}

void Body::solve(const Room &room) {
	chains(room);
	if (!predicted) {
		if (tick_scale < 1) {
			fit_limb_bends(room);
		}
		collide_connectors(room);
	}
	if (lite) {
		for (Atom &a : atoms) {
			Vec solved = a.pos;
			a.pos = (solved + a.stored) * .5;
			a.stored = solved;
		}
	}
}

std::array<BodySegment, 11> Body::segments() const {
	std::array<BodySegment, 11> result{};
	int n = 0;
	for (Bone limb : { ARM1, ARM2, LEG1, LEG2 }) {
		const bool leg = limb == LEG1 || limb == LEG2;
		Vec start = limb_origin(limb), end = atoms[limb].pos;
		Vec axis = end - start;
		double half = axis.length() * .5;
		double length = leg ? 16 : 15;
		Vec normal = Vec{ -axis.y, axis.x }.unit();
		Vec bend = (start + end) * .5 + normal * (bend_scale[n / 2] * (leg ? -side : side) * std::sqrt(std::max(0.0, length * length - half * half)));
		double radius = leg ? 3.4 : 2.8;
		Bone anchor = leg ? TOE : BODY;
		result[n++] = { start, bend, radius, limb, anchor };
		result[n++] = { bend, end, radius, limb, anchor };
	}
	const bool split = (broken_groups & 1u) != 0;
	result[n++] = { atoms[TOE].pos, split ? atoms[TOE].pos : atoms[BODY].pos, split ? 0.0 : 6.5, BODY, TOE };
	result[n++] = { atoms[BODY].pos, is_detached(HEAD_START) ? atoms[BODY].pos : atoms[HEAD_START].pos, is_detached(HEAD_START) ? 0.0 : 5.0, BODY, HEAD_START };
	result[n++] = { atoms[HEAD_START].pos, atoms[HEAD_END].pos, 6, HEAD_END, HEAD_START };
	return result;
}

// Elbows and knees are inferred from their two end atoms. Fold the bend
// toward the clear chord before letting a virtual joint push the whole limb.
void Body::fit_limb_bends(const Room &room) {
	bend_scale.fill(1);
	if (room.empty()) {
		return;
	}
	auto limbs = segments();
	for (size_t i = 0; i < bend_scale.size(); ++i) {
		const auto &first = limbs[2*i], &second = limbs[2*i+1];
		Vec mid = (first.from + second.to) * .5, bend = first.to - mid;
		auto clear = [&](double scale) {
			Vec joint = mid + bend * scale;
			return std::none_of(room.begin(), room.end(), [&](Box box) {
				return trace_box(first.from, joint - first.from, box, first.radius - SKIN) <= 1 ||
						trace_box(second.to, joint - second.to, box, second.radius - SKIN) <= 1;
			});
		};
		if (clear(1)) {
			continue;
		}
		if (!clear(0)) {
			if (clear(-1)) {
				bend_scale[i] = -1;
			}
			continue;
		}
		double lo = 0, hi = 1;
		for (int pass = 0; pass < 7; ++pass) {
			double middle = (lo + hi) * .5;
			if (clear(middle)) {
				lo = middle;
			} else {
				hi = middle;
			}
		}
		bend_scale[i] = lo;
	}
}

// The PB2 atom contacts handle the ends. Resolve a platform edge in the gap
// only when both supporting atoms are clear of that platform.
void Body::collide_connectors(const Room &room) {
	auto bridges = segments();
	for (Box box : room) {
		Vec corner{ box.x, box.y }, extent{ box.w, box.h };
		auto touches = [&](const Atom &a) {
			Vec nearest{ std::clamp(a.pos.x, box.x, box.x + box.w), std::clamp(a.pos.y, box.y, box.y + box.h) };
			return (a.pos - nearest).dot(a.pos - nearest) <= a.radius * a.radius;
		};
		for (const auto &s : bridges) {
			if (s.radius <= 0) {
				continue;
			}
			Atom &anchor = s.limb >= LEG1 && s.limb <= ARM2 && is_detached(s.limb) ? loose_limbs[s.limb - LEG1].root : atoms[s.anchor];
			Atom &tip = atoms[s.limb];
			if (touches(anchor) || touches(tip) || trace_box(s.from, s.to - s.from, box, s.radius) > 1) {
				continue;
			}
			Vec axis = s.to - s.from, center = corner + extent * .5, normal;
			double depth = MISS;
			// Separating axes for a rectangle and a rounded segment.
			auto project = [&](Vec dir) {
				double length = dir.length();
				if (length < 1e-8) {
					return;
				}
				dir = dir * (1 / length);
				double a = (s.from - center).dot(dir), b = (s.to - center).dot(dir);
				double span = (std::abs(dir.x) * extent.x + std::abs(dir.y) * extent.y) * .5 + s.radius;
				double positive = span - std::min(a, b), negative = span + std::max(a, b);
				double overlap = std::min(positive, negative);
				if (overlap < depth) {
					depth = overlap;
					normal = positive < negative ? dir : dir * -1;
				}
			};
			project({ 1, 0 });
			project({ 0, 1 });
			project({ -axis.y, axis.x });
			for (Vec vertex : { corner, corner + Vec{ extent.x, 0 }, corner + Vec{ 0, extent.y }, corner + extent }) {
				double t = std::clamp((vertex - s.from).dot(axis) / std::max(1e-12, axis.dot(axis)), 0.0, 1.0);
				project(s.from + axis * t - vertex);
			}
			if (depth <= 0) {
				continue;
			}
			for (Atom *a : { &anchor, &tip }) {
				a->pos += normal * depth;
				a->velocity -= normal * std::min(0.0, a->velocity.dot(normal));
			}
			++connector_contacts;
			bridges = segments();
			// Both halves share the same physical anchors. Their saved pose is
			// stale after a correction; solve this box again on the next step.
			break;
		}
	}
}

double trace_capsule(Vec start, Vec delta, const BodySegment &segment, double bullet_radius) {
	Vec axis = segment.to - segment.from;
	double radius = segment.radius + bullet_radius;
	double t = std::min(trace_circle(start, delta, segment.from, radius), trace_circle(start, delta, segment.to, radius));
	double length = axis.length();
	if (length < 1e-8) {
		return t;
	}
	axis = axis * (1 / length);
	Vec normal = { -axis.y, axis.x }, offset = start - segment.from;
	return std::min(t, trace_box({ offset.dot(axis), offset.dot(normal) }, { delta.dot(axis), delta.dot(normal) }, { 0, -radius, length, 2 * radius }));
}

void collide_bodies(Body &first, Body &second) {
	for (int i : { TOE, LEG1, LEG2, BODY, HEAD_END }) {
		for (int j : { TOE, LEG1, LEG2, BODY, HEAD_END }) {
			Atom &a = first.atoms[i], &b = second.atoms[j];
			Vec axis = a.pos - b.pos;
			double n = axis.length(), span = a.radius + b.radius;
			if (n <= 1 || n >= span) {
				continue;
			}
			Vec push = axis * (10 / n * (span - n) / span);
			Vec pa = push * (b.radius / span), pb = push * (a.radius / span);
			a.pos += pa;
			a.velocity += pa;
			b.pos -= pb;
			b.velocity -= pb;
			Vec mean = (a.velocity + b.velocity) * .5;
			a.velocity = (a.velocity * 3 + mean) * .25;
			b.velocity = (b.velocity * 3 + mean) * .25;
		}
	}
}

bool Body::supports_landing(const Box &box, double root_x) const {
	// Within a leg length of either edge, the root alone cannot prove contact.
	const double right = box.x + box.w;
	if (root_x >= box.x + 31 && root_x <= right - 31) return true;
	const BodySegment surface{{box.x, box.y}, {right, box.y}, 0, TOE, TOE};
	for (Bone foot : {LEG1, LEG2}) {
		const Atom &a = atoms[foot];
		if (!is_detached(foot) && a.stored.y <= box.y + SKIN &&
				trace_capsule(a.stored, a.pos - a.stored, surface, a.radius + SKIN) <= 1) return true;
	}
	return false;
}

bool Body::walk_up_step(int from, Vec travel, const Room &room, const Controls &in) {
	if (from < 0 || in.jump || in.fall || velocity.y < 0 || travel.x * in.move <= 0 ||
			atoms[BODY].pos.y >= atoms[TOE].pos.y || (is_detached(LEG1) && is_detached(LEG2))) return false;

	constexpr double reach = 31; // Length of an attached leg.
	constexpr double half_width = 10; // Same lateral clearance as the upright sweep.
	const Box &floor = room[from];
	const double direction = travel.x > 0 ? 1 : -1;
	const double next_x = pos.x + travel.x;
	for (int i = 0; i < static_cast<int>(room.size()); ++i) {
		const Box &step = room[i];
		const double height = floor.y - step.y;
		const double edge = direction > 0 ? step.x : step.x + step.w;
		const double distance = direction * (edge - pos.x);
		const double next_distance = direction * (edge - next_x);
		if (height <= 0 || height > reach || distance < half_width - SKIN || next_distance >= reach ||
				pos.x < floor.x || pos.x > floor.x + floor.w || edge < floor.x || edge > floor.x + floor.w) continue;

		// Check the entire stride, including the room to stand over the lip.
		// Shrink the clearance height only as far as the current crouch permits.
		const double landing_x = edge + direction * std::min(half_width, step.w * .5);
		const double left = std::min({pos.x, landing_x, next_x}) - half_width;
		const double right = std::max({pos.x, landing_x, next_x}) + half_width;
		const double head_y = step.y + sit * 14 + 1 - 82;
		bool blocked = std::any_of(room.begin(), room.end(), [&](const Box &obstacle) {
			return &obstacle != &floor && &obstacle != &step && obstacle.x < right && obstacle.x + obstacle.w > left &&
					obstacle.y < floor.y && obstacle.y + obstacle.h > head_y;
		});
		if (blocked) continue;

		const double fraction = std::clamp((reach - next_distance) / (reach - half_width), 0.0, 1.0);
		const double floor_y = floor.y + sit * 14 + 1;
		const double target_y = floor_y - height * fraction;
		// Each tick advances along the approach. A late contact or fast run
		// must still lift clear of the side before carrying the root across it.
		pos.y = std::max(target_y, pos.y - ROOT_CORRECTION_PER_REFERENCE_TICK * tick_scale);
		bool on_top = pos.y <= floor_y - height + SKIN;
		const double climbed = std::clamp((floor_y - pos.y) / height, 0.0, 1.0);
		const double clear_x = edge - direction * (reach - climbed * (reach - half_width));
		const double advance = std::max(0.0, direction * (clear_x - pos.x));
		pos.x += direction * (on_top ? std::abs(travel.x) : std::min(std::abs(travel.x), advance));
		stand = true;
		velocity = {ground_brake(velocity.x, tick_scale), 0};
		support_box = on_top ? i : from;
		stepping_up = !on_top;
		if (on_top) ++ledges;
		return true;
	}
	return false;
}

void Body::collide_root(int index, int previous_support, Vec previous, const Room &room, const Controls &in) {
	const Box &b = room[index];
	double l = b.x - 10, r = b.x + b.w + 10, top = b.y + sit * 14, bottom = b.y + b.h + 82;
	if (pos.x >= l + 1 && pos.x <= r - 1 && pos.y >= bottom - 14 && pos.y <= bottom + sit * 14) {
		ceiling = true;
	}
	double width = r - l, height = bottom - top;
	if (tick_scale == 1) {
		l += std::min(0.0, velocity.x * 2);
		r += std::max(0.0, velocity.x * 2);
		top += std::min(0.0, velocity.y * 2);
		bottom += std::max(0.0, velocity.y * 2);
	} else if (!in.fall && velocity.y >= 0 && pos.y >= top && index == previous_support && pos.y <= top + 2) {
		// Low's last supported sample can precede the edge of its two-tick
		// reach by a whole sample. Center the finer samples within that
		// interval so the trailing foot supplies the same mean push-off.
		double reach = 2 - .5 * (1 - tick_scale);
		double trailing_foot = std::clamp(velocity.x * reach, -31.0, 31.0);
		l += std::min(0.0, trailing_foot);
		r += std::max(0.0, trailing_foot);
	} else if (previous_support < 0 && velocity.y >= 0 && previous.y < top + 2 && pos.y >= top &&
			pos.x >= b.x - 40 && pos.x <= b.x + b.w + 40 && supports_landing(b, pos.x)) {
		// An actual foot may reach the lip even when the root hull misses it.
		l = std::min(l, pos.x);
		r = std::max(r, pos.x);
	}
	if (pos.x < l || pos.x > r || pos.y < top || pos.y > bottom) {
		return;
	}
	Vec inward;
	if (in.recovery != RecoveryTrial::reference && index != previous_support) {
		// An upside-down body or a stance change can start inside the upright hull.
		// Use the entered face, or the nearest exit if there was no crossing.
		const Box hull{l, top, r - l, bottom - top};
		Vec normal;
		Vec travel = pos - previous;
		bool started_inside = previous.x > l && previous.x < r && previous.y > top && previous.y < bottom;
		if (started_inside || sweep(previous, travel, hull, normal) > 1 || travel.dot(normal) >= 0) {
			const double depths[] = {pos.x - l, r - pos.x, pos.y - top, bottom - pos.y};
			const Vec normals[] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
			auto closest = std::min_element(std::begin(depths), std::end(depths));
			normal = normals[closest - depths];
			double correction = ROOT_CORRECTION_PER_REFERENCE_TICK * tick_scale;
			if (*closest > correction) {
				pos += normal * correction;
				velocity -= normal * std::min(0.0, velocity.dot(normal));
				return;
			}
		}
		if (normal.y < 0 && !supports_landing(b, pos.x)) return;
		inward = normal * -1;
	} else if (pos.y < top + 42) {
		inward.y = 1;
		if (pos.x < l + 10 || pos.x > r - 10) {
			double side_dir = pos.x > (l + r) * .5 ? -1 : 1;
			double probe = pos.x + side_dir * 15;
			if (solid({ probe, top - 75 }, room) || solid({ probe, top - 35 }, room)) {
				inward = { side_dir, 0 };
			}
		}
		if (inward.y && tick_scale < 1 && previous_support < 0 && velocity.y >= 0 && !supports_landing(b, pos.x)) return;
		if (inward.y && pos.y > top + 15) {
			velocity.x *= .8;
			++ledges;
		}
	} else if (pos.y > bottom - 100) {
		inward.y = -1;
		if (pos.x > r - 20) {
			inward = { -1, 0 };
		}
		if (pos.x < l + 20) {
			inward = { 1, 0 };
		}
	} else {
		Vec old = pos - velocity - Vec{ 0, 41 };
		if (width > height) {
			inward = { std::clamp(old.x, l + height * .5, r - height * .5) - old.x, top + height * .5 - old.y };
		} else {
			inward = { l + width * .5 - old.x, std::clamp(old.y, top + width * .5, bottom - width * .5) - old.y };
		}
	}
	bool wall = std::abs(inward.x) > std::abs(inward.y);
	double speed = std::abs(wall ? velocity.x : velocity.y);
	if (speed > 3) {
		++wall_hits;
	}
	if (speed > 17) {
		hp = std::max(0.0, hp - speed * speed * .1);
		double damage = speed * speed * .05;
		Bone hit = wall ? BODY : (inward.y < 0 ? HEAD_END : LEG1);
		damage_limb(hit, damage, atoms[hit].pos, velocity * .25);
		if (wall) {
			damage_limb(LEG1, damage, atoms[LEG1].pos, velocity * .25);
		}
	}
	if (wall) {
		if (speed > 14) {
			stability -= speed * .2;
		}
		double away = inward.x > 0 ? -1 : 1;
		if (in.jump && bottom > pos.y + 30 && in.move != -away && speed > 6 && speed < 16 && velocity.y > -8 && velocity.y < 4) {
			velocity = { away * 7, std::min(-7.0, velocity.y) };
			turn(LEG1, pos + Vec{ -velocity.x * 2 - 5, 0 }, 1);
			turn(LEG2, pos + Vec{ -velocity.x * 2 + 5, 0 }, 1);
			++kicks;
		} else {
			if (speed >= 4) {
				velocity.y *= .9;
			}
			pos.x = away < 0 ? l - 1 : r + 1;
			velocity.x = away * std::max(0.0, away * velocity.x);
		}
	} else {
		if (inward.y < 0 && speed > 12) {
			stability -= speed * .2;
		}
		if (inward.y >= 0 && speed > 17) {
			stability -= speed * .05;
		}
		if (!stand) {
			velocity.x = ground_brake(velocity.x, tick_scale);
		}
		if (inward.y < 0) {
			pos.y = bottom + 2;
			velocity.y = std::max(0.0, velocity.y) * 1.25;
		} else {
			stand = true;
			support_box = index;
			pos.y = top + 1;
			velocity.y = 0;
		}
	}
}

void Body::pose(const Controls &in) {
	double moving = in.move * (in.blades ? 1.1 : 1.0) * (stability < .5 ? .4 : 1.0);
	turn(TOE, pos + Vec{ 0, -34 }, .2 + .6 * stability);
	idle_time += .1 * tick_scale;
	turn(BODY, { atoms[TOE].pos.x + velocity.x + std::sin(idle_time), pos.y - 53 + sit * 7 }, .1 + .6 * stability);
	Vec head = atoms[BODY].pos + Vec{ velocity.x * .3 + side * (in.fire ? 2 : 0), -4 };
	turn(HEAD_START, head, .1 + .8 * stability);
	turn(HEAD_END, head + Vec{ aim.y * side * 5, -9 - aim.x * side * 5 }, .1 + .8 * stability);
	if (stand) {
		if (moving == 0) {
			phase += std::sin(phase - .3) * .5 * tick_scale;
		}
		const double offset = (1 - stability) * 10 + std::sin(phase) * 13;
		const double lift = std::cos(phase) * 10 * std::abs(moving);
		if (sit == 0) {
			turn(LEG1, pos + Vec{ offset, -3 + lift }, .4 + .2 * stability);
			turn(LEG2, pos + Vec{ -offset, -3 - lift }, .4 + .2 * stability);
		} else {
			Bone front = atoms[LEG1].pos.x * side > atoms[LEG2].pos.x * side ? LEG1 : LEG2;
			Bone back = front == LEG1 ? LEG2 : LEG1;
			double stride = moving == 0 ? side * 15 : std::sin(phase) * 10 + side * 10;
			double step = std::min(std::cos(phase), 0.0) * 5 * std::abs(moving);
			turn(front, pos + Vec{ stride, -3 + step - sit * 14 }, .4 + .2 * stability);
			turn(back, pos + Vec{ moving == 0 ? -side * 15 : -std::sin(phase) * 10 - side * 5, -3 - step - sit * 14 }, .4 + .2 * stability);
		}
		double drive_gain = ground_gain(tick_scale);
		if (in.jump && !ceiling) {
			velocity.y = -8 * stability - (in.blades ? 2 : 0);
			if (tick_scale < 1) {
				takeoff_speed = -velocity.y;
				takeoff_remaining = 1;
				// Match reference-tick ballistic travel under fractional Euler steps.
				velocity.y -= GRAVITY * (1 - tick_scale) * .5;
				velocity.x = ground_brake(velocity.x, 1 - tick_scale);
				drive_gain = 1;
			}
			pos.y -= 1;
			if (moving * velocity.x > 0 && std::abs(velocity.x) > .3) {
				velocity.x += moving;
			}
			turn(LEG1, pos + Vec{ -velocity.x - 5, 0 }, stability);
			turn(LEG2, pos + Vec{ -velocity.x + 5, 0 }, stability);
		}
		phase -= .2 * (2 - sit * .75) * moving * tick_scale;
		velocity.x += moving * (2 - sit * .75) * 1.5 * drive_gain;
	} else {
		Vec first = { velocity.x * 5 * (velocity.y + 5) * .1, 16 + (velocity.y + 5) * 2 };
		Vec second = { velocity.x * 2 * velocity.y * .1, 21 };
		if (first.length() > 31) {
			first = first.unit() * 31;
		}
		if (second.length() > 31) {
			second = second.unit() * 31;
		}
		turn(LEG1, pos + Vec{ 0, -31 } + first, .8 * stability);
		turn(LEG2, pos + Vec{ 0, -31 } + second, .8 * stability);
		if (takeoff_remaining <= 0 && velocity.x * moving < 3) {
			velocity.x += moving * .4 * tick_scale;
		}
	}
}

// PlayerLogic resolves the upright colliders as well as contacts between separate atoms.
static void collide_actors(Body &a, Body &b) {
	if (b.stability <= 0 || b.hp <= 0 || a.hp <= 0 || a.stability <= 0) {
		return;
	}
	double dx = b.pos.x - a.pos.x, dy = b.pos.y - a.pos.y;
	if (std::abs(dx) >= 30 || a.pos.y - a.sit * 14 <= b.pos.y - 82 || b.pos.y - b.sit * 14 <= a.pos.y - 82) {
		return;
	}
	if (std::abs(dx) * 2.5 > std::abs(dy) && dy < 50 - a.sit * 14) {
		double center = (a.pos.x + b.pos.x) * .5, mean = (a.velocity.x + b.velocity.x) * .5;
		double side = dx > 0 ? 1 : -1;
		a.pos.x = center - side * 15;
		b.pos.x = center + side * 15;
		a.velocity.x = mean - side * .1;
		b.velocity.x = mean + side * .1;
		return;
	}
	Body &upper = dy > 0 ? a : b, &lower = dy > 0 ? b : a;
	if (upper.velocity.y < lower.velocity.y) {
		return;
	}
	double center = (a.pos.y - 41 + a.sit * 7 + b.pos.y - 41 + b.sit * 7) * .5;
	upper.pos.y = center + upper.sit * 7;
	if (!lower.stand) {
		lower.pos.y = center + 82 - upper.sit * 7;
	}
	upper.velocity.y = lower.velocity.y = (a.velocity.y + b.velocity.y) * .5;
	if (!upper.stand) {
		upper.velocity.x = lower.velocity.x + ground_brake(upper.velocity.x - lower.velocity.x, upper.tick_scale);
	}
	upper.stand = true;
}

void Body::control(const Controls &in, const Room &room, const std::array<Body *, 2> &neighbors) {
	aim = (in.aim - atoms[BODY].pos).unit();
	if (aim.length() == 0) {
		aim = { side, 0 };
	}
	if (stability > -.1) {
		side = in.aim.x > pos.x ? 1 : -1;
	}
	bool was_grounded = stand;
	int previous_support = support_box;
	const bool was_stepping = stepping_up;
	stepping_up = false;
	support_box = -1;
	stand = false;
	ceiling = false;
	if (hp <= 0) {
		stability = -.5;
	}
	const double voluntary_cap = in.recovery == RecoveryTrial::shallow ? -.05 : -.1;
	if (in.fall && in.recovery != RecoveryTrial::reference) {
		stability = std::min(stability, voluntary_cap);
	}
	if (stability >= 0 && hp > 0) {
		Vec travel = velocity * tick_scale;
		const bool recovering_pose = stability > 0 && stability < .2;
		if (in.recovery != RecoveryTrial::reference && recovering_pose) {
			sit = 1;
			Vec offset = atoms[TOE].pos + Vec{0, 24} - pos;
			const double gap = offset.length();
			if (gap > 0) {
				double gain = std::min(1 - retain(stability, tick_scale), ROOT_CORRECTION_PER_REFERENCE_TICK * tick_scale / gap);
				travel += offset * gain;
			}
		}
		if (tick_scale < 1) {
			if (was_grounded && in.move == 0 && !in.jump) {
				// Low travels at the previous speed before it brakes. Recover
				// that distance as the substeps ease down to a stop.
				double drag = retain(GROUND_DRAG, tick_scale);
				double correction = (ground_gain(tick_scale) - tick_scale) / (1 - drag);
				travel.x += (velocity.x - ground_brake(velocity.x, tick_scale)) * correction;
			}
			if (takeoff_remaining > 0 && velocity.y < 0 && !in.fall) {
				// The second Low contact raises the root by 2*launch - 2 pixels,
				// then launches a held jump again. Sweep the extra extension.
				travel.y -= std::max(0.0, takeoff_speed - 2) * tick_scale;
				if (takeoff_remaining <= tick_scale && in.jump) {
					travel.y -= 1;
				}
			}
			// Sweep the upright foot reference with the controller's actual
			// width and overhead clearance. collide_root handles the response.
			double first = 1;
			for (Box box : room) {
				Box hull{ box.x - 10, box.y + sit * 14, box.w + 20, box.h + 82 - sit * 14 };
				Vec face;
				double t = sweep(pos, travel, hull, face);
				if (t > 0 && t < first) {
					if (face.y < 0 && previous_support < 0 && !supports_landing(box, pos.x + t * travel.x)) continue;
					first = t;
				}
			}
			travel = travel * first;
		}
		if (in.recovery == RecoveryTrial::reference || !was_grounded || !walk_up_step(previous_support, travel, room, in)) {
			Vec previous = pos;
			pos += travel;
			velocity.y += GRAVITY * tick_scale;
			for (int i = 0; i < static_cast<int>(room.size()); ++i) {
				collide_root(i, previous_support, previous, room, in);
			}
			// The stride supplied support on the input tick, even though the
			// lifting foot reference is already above the old floor.
			if (was_stepping && in.jump && !in.fall && !stand && velocity.y >= 0) {
				stand = true;
				support_box = previous_support;
			}
		}
		for (Body *other : neighbors) {
			collide_actors(*this, *other);
		}
		if (takeoff_remaining > 0) {
			takeoff_remaining -= tick_scale;
			if (stand || ceiling || velocity.y >= 0 || in.fall || stability < 0) {
				takeoff_remaining = 0;
			} else if (takeoff_remaining <= 0) {
				// Add the change in launch velocity so recoil and thrust survive.
				velocity.y += (in.jump ? 0 : takeoff_speed) - GRAVITY;
				double move = in.move * (in.blades ? 1.1 : 1.0) * (stability < .5 ? .4 : 1.0);
				velocity.x = ground_brake(velocity.x, 1);
				if (in.jump && move * velocity.x > 0 && std::abs(velocity.x) > .3) {
					velocity.x += move;
				}
				velocity.x += move * (2 - sit * .75) * 1.5;
			}
		}
		if (in.recovery == RecoveryTrial::reference && stability > 0 && stability < .2) {
			sit = 1;
			double keep = retain(stability, tick_scale);
			pos = pos * keep + (atoms[TOE].pos + Vec{ 0, 24 }) * (1 - keep);
		}
		if (velocity.dot(velocity) > 400) {
			double keep = retain(.9, tick_scale);
			stability = stability * keep - .5 * (1 - keep);
		}
		if (in.crouch && sit < 1) {
			sit = std::min(1.0, sit + GRAVITY / 14 * 5 * tick_scale);
			if (stand) {
				pos.y += GRAVITY * 5 * tick_scale;
			}
		} else if (!in.crouch && !ceiling) {
			sit = std::max(0.0, sit - .3 * tick_scale);
		}
		pose(in);
	} else {
		takeoff_remaining = 0;
		pos = { atoms[TOE].pos.x, feet_y() };
		velocity = atoms[TOE].velocity;
		sit = 1;
	}
	if (hp <= 0) {
		return;
	}
	if (in.blades && in.fire) {
		melee_phase += .4 * tick_scale;
		double reach1 = std::min(30.0, 25 + std::sin(melee_phase) * 20);
		double reach2 = std::min(30.0, 25 - std::sin(melee_phase) * 20);
		turn(ARM1, atoms[BODY].pos + aim.rotated(.1 - std::sin(melee_phase) * .3) * reach1, .6);
		turn(ARM2, atoms[BODY].pos + aim.rotated(-.1 - std::cos(melee_phase) * .3) * reach2, .6);
		if (!stand && atoms[BODY].velocity.y < 0 && boost > 0) {
			double kick = tick_scale == 1 ? .33 * boost : (1 - retain(1 - .45 * .33, tick_scale)) * boost / .45;
			boost = std::max(0.0, boost - .45 * kick);
			velocity += aim * (2 * kick);
			for (int i : { BODY, HEAD_START, HEAD_END }) {
				atoms[i].velocity += aim * (4 * kick);
			}
			for (int i : { ARM1, ARM2 }) {
				atoms[i].velocity += aim * (2 * kick);
			}
		}
	} else if (!in.blades) {
		turn(ARM1, atoms[BODY].pos + aim * (30 * in.grip), 1);
		turn(ARM2, atoms[BODY].pos + aim * 30, 1);
	} else {
		turn(ARM1, atoms[BODY].pos + Vec{ 5 + velocity.x * 2 * std::sin(phase * .5), 25 + velocity.y }, .3);
		turn(ARM2, atoms[BODY].pos + Vec{ -5 - velocity.x * 2 * std::sin(phase * .5), 25 - velocity.y }, .3);
	}
	if (stability <= 0) {
		Vec torque = { aim.y * side * tick_scale, -aim.x * side * tick_scale };
		atoms[HEAD_END].velocity += torque;
		atoms[HEAD_START].velocity -= torque;
	}
	if (stand) {
		boost = std::min(boost + .4 * tick_scale, stability);
	}
	if (in.fall) {
		stability = std::min(voluntary_cap, stability);
		Vec axis = (atoms[TOE].pos - atoms[BODY].pos).unit();
		Vec roll = { axis.y * in.move * .25 * tick_scale, -axis.x * in.move * .25 * tick_scale };
		for (int i : { HEAD_START, HEAD_END, BODY }) {
			atoms[i].velocity += roll;
		}
		atoms[BODY].velocity.x += in.move * .5 * tick_scale;
		for (int i : { TOE, LEG1, LEG2 }) {
			atoms[i].velocity -= roll;
		}
	}
	double recovery = feet_y() > atoms[BODY].pos.y - 70 ? 2 : 1;
	if (stability < 0 && !in.fall && atoms[TOE].velocity.length() < 4 * recovery) {
		stability += .02 * tick_scale;
		Vec hip = atoms[TOE].pos;
		auto obstructed = [&](Vec from, Vec delta) {
			return std::any_of(room.begin(), room.end(), [&](Box box) { return trace_box(from, delta, box) <= 1; });
		};
		if (!obstructed(hip, { 0, -20 }) &&
				(obstructed(hip + Vec{ 30, 0 }, { -60, 60 }) || obstructed(hip - Vec{ 30, 0 }, { 90, 60 }))) {
			const double supported_gain = in.recovery == RecoveryTrial::faster_support ? .08 : .04;
			stability += recovery * supported_gain * tick_scale;
			sit = 1;
		}
		for (int i : { LEG1, LEG2, ARM1, ARM2, TOE }) {
			const Atom &a = atoms[i];
			if (is_detached(i) || !solid(a.pos + Vec{ 0, a.radius + 5 }, room)) {
				continue;
			}
			for (int j : { TOE, BODY }) {
				atoms[j].velocity.y -= .5 * tick_scale;
			}
			for (int j : { ARM1, HEAD_START, HEAD_END }) {
				if (!is_detached(j)) atoms[j].velocity.y -= tick_scale;
			}
			if (!is_detached(ARM2)) atoms[ARM2].velocity.y += tick_scale;
			if (!is_detached(LEG1)) atoms[LEG1].velocity += Vec{ -.3, .5 } * tick_scale;
			if (!is_detached(LEG2)) atoms[LEG2].velocity += Vec{ .3, .5 } * tick_scale;
			break;
		}
	} else if (stability >= 0 && stability < 1) {
		stability += std::max(.1, stability) * .1 * tick_scale;
	}
	stability = std::clamp(stability, -.5, 1.0);
}

int Body::damage_group(int bone) {
	if (bone >= HEAD_START) return 1;
	if (bone == LEG1 || bone == LEG2) return 2;
	if (bone == ARM1 || bone == ARM2) return 3;
	return 0;
}
void Body::damage_limb(Bone bone, double loss, Vec point, Vec kick, double bullet_power, Flow flow) {
	const int group = damage_group(bone);
	limb_hp[group] = std::max(0.0, limb_hp[group] - loss);
	if (!track_wounds || loss <= 0) return;
	if (bullet_power > 0) {
		if (group == 0) blood[BODY] += bullet_power * 2;
		if (group == 1) blood[HEAD_START] += bullet_power * 4;
		if (group == 2) {
			blood[LEG1] += bullet_power * 2;
			blood[LEG2] += bullet_power * 2;
		}
		if (group == 3) {
			blood[ARM1] += bullet_power * 2;
			blood[ARM2] += bullet_power * 2;
		}
	}
	const unsigned flag = 1u << group;
	const bool broke = limb_hp[group] <= 0 && !(broken_groups & flag);
	if (broke) {
		broken_groups |= flag;
		if (group == 0) {
			hp = 0;
			stability = -.5;
			atoms[BODY].velocity += kick;
		} else if (group == 1) {
			sever(HEAD_END, kick);
		} else {
			sever(group == 2 ? LEG1 : ARM1, kick);
			sever(group == 2 ? LEG2 : ARM2, kick);
		}
	}
	wounds.push_back({ bone, point, kick.unit(), loss, broke, flow });
}
void Body::hit(int bone, Vec impact, Vec bullet_velocity, double power, double knockback, const Room &room) {
	++shot_hits;
	last_hit = bone;
	last_impact = impact;
	int group = damage_group(bone);
	const double damage[] = { 27, 55, 30, 20 }, destabilize[] = { .1, .19, .15, .05 };
	Vec step = bullet_velocity * (std::sqrt(power) * .1);
	if (is_detached(bone)) {
		atoms[bone].velocity += step * knockback;
		return;
	}
	const bool was_alive = hp > 0;
	if (was_alive) {
		velocity += step * (.66 * knockback);
	}
	hp = std::max(0.0, hp - power * damage[group]);
	stability -= power * destabilize[group];
	for (int i = 0; i < COUNT; ++i) {
		if (is_detached(i)) continue;
		Atom &a = atoms[i];
		Vec distance = a.pos - impact;
		if (distance.dot(distance) >= 900) {
			continue;
		}
		a.velocity += step * knockback;
		if (std::none_of(room.begin(), room.end(), [&](Box b) { return trace_box(a.pos, step, b) <= 1; })) {
			a.pos += step;
		}
	}
	double amount = power * (group == 1 ? 5 : 2);
	if (was_alive) amount = std::min(7.0, amount);
	damage_limb(static_cast<Bone>(bone), power * 25, impact, bullet_velocity.unit() * (8 * power), power,
			{bullet_velocity * (std::sqrt(power) * .5), amount, 1});
	if (hp <= 0) {
		stability = -.5;
	}
}
bool Body::blast(Vec origin, double radius, double power, double damage, const Room &room) {
	bool damaged = false;
	for (int i = 0; i < COUNT; ++i) {
		Atom &a = atoms[i];
		Vec offset = a.pos - origin;
		double distance = std::max(.5, offset.length());
		if (distance >= radius) {
			continue;
		}
		if (std::any_of(room.begin(), room.end(), [&](Box box) { return trace_box(origin, offset, box) <= 1; })) {
			continue;
		}
		double wave = power * std::sqrt((radius - distance) / radius) / distance;
		Vec impulse = offset * (wave / std::max(5.0, std::sqrt(a.radius)));
		a.velocity += impulse * 7;
		if (is_detached(i)) continue;
		velocity += impulse;
		stability -= power * .025;
		// PB2's wave deals hit-point damage on torso, feet and head-end material atoms.
		if (wave < radius * .75 && (i == TOE || i == BODY || i == HEAD_END || i == LEG1 || i == LEG2)) {
			damaged = true;
			double loss = std::max(.1, damage / 6);
			hp = std::max(0.0, hp - loss);
			damage_limb(static_cast<Bone>(i), loss, a.pos, impulse * 7, 0, {offset * (wave * 7), 2, std::min(1.0, damage / 50)});
		}
	}
	return damaged;
}
} // namespace pb2
