#include "solver.h"
#include <algorithm>

namespace overhaul {
namespace {
constexpr double skin = .0001;
struct Hit {
	double t = 2, overlap = 0;
	Vec n;
	int surface = -1;
};

void consider(Hit &hit, double t, Vec n, Vec motion, int id) {
	if (t >= 0 && t <= 1 && t < hit.t && motion.dot(n) < -1e-10) {
		hit = { t, 0, n, id };
	}
}

void cast(Vec p, Vec d, double radius, const Surface &s, int id, Hit &hit) {
	const Vec end = p + d;
	if (std::min(p.x, end.x) > std::max(s.a.x, s.b.x) + radius || std::max(p.x, end.x) < std::min(s.a.x, s.b.x) - radius ||
			std::min(p.y, end.y) > std::max(s.a.y, s.b.y) + radius || std::max(p.y, end.y) < std::min(s.a.y, s.b.y) - radius) {
		return;
	}
	const Vec axis = s.b - s.a;
	const double length = axis.length();
	const Vec along = axis.unit(), normal = along.perp();
	const Vec offset = p - s.a;
	const Vec nearest = s.a + along * std::clamp(offset.dot(along), 0.0, length);
	const Vec separation = p - nearest;
	const double distance = separation.length();
	if (distance < radius - skin * .1) {
		const double overlap = radius - distance;
		if (hit.t > 0 || overlap > hit.overlap) {
			Vec n = distance > 1e-9 ? separation * (1 / distance) : normal;
			if (n.dot(n) == 0) {
				n = { 1, 0 };
			}
			hit = { 0, overlap, n, id };
		}
		return;
	}
	const double closing = d.dot(normal);
	if (std::abs(closing) > 1e-10) {
		const Vec n = closing < 0 ? normal : normal * -1;
		const double t = (radius - offset.dot(n)) / d.dot(n);
		const double axial = (offset + d * t).dot(along);
		if (axial >= 0 && axial <= length) {
			consider(hit, t, n, d, id);
		}
	}
	const double dd = d.dot(d);
	if (dd < 1e-16) {
		return;
	}
	for (Vec tip : { s.a, s.b }) {
		const Vec rel = p - tip;
		const double b = rel.dot(d), c = rel.dot(rel) - radius * radius;
		const double disc = b * b - dd * c;
		if (b >= 0 || disc < 0 || c < 0) {
			continue;
		}
		const double t = c / (-b + std::sqrt(disc));
		consider(hit, t, (rel + d * t).unit(), d, id);
	}
}
} //namespace

void PointContacts::add(int surface, Vec normal, double depth) {
	for (int i = 0; i < count; ++i) {
		if (contacts[i].surface == surface) {
			contacts[i].normal = normal;
			contacts[i].depth = std::max(contacts[i].depth, depth);
			return;
		}
	}
	if (count < int(contacts.size())) {
		contacts[count++] = { surface, normal, depth };
	}
}

Vec slide_disk(Vec p, Vec target, double radius, const std::vector<Surface> &terrain, PointContacts &hits) {
	Vec motion = target - p;
	for (int pass = 0; pass < 4; ++pass) {
		Hit hit;
		for (int i = 0; i < int(terrain.size()); ++i) {
			cast(p, motion, radius, terrain[i], i, hit);
		}
		if (hit.surface < 0) {
			return p + motion;
		}
		p += motion * hit.t + hit.n * (skin + hit.overlap);
		motion = motion * (1 - hit.t);
		const double blocked = std::max(0.0, -motion.dot(hit.n));
		motion += hit.n * blocked;
		hits.add(hit.surface, hit.n, blocked + hit.overlap);
	}
	return p; // Bounded fallback in a corner: discard unresolved travel.
}

std::vector<Surface> playground() {
	return {
		{ { 28, 126 }, { 1252, 126 } }, { { 28, 126 }, { 28, 650 } }, { { 1252, 126 }, { 1252, 650 } },
		{ { 28, 650 }, { 390, 650 } }, { { 390, 650 }, { 555, 584 } }, { { 555, 584 }, { 710, 584 } },
		{ { 710, 584 }, { 850, 650 } }, { { 850, 650 }, { 1090, 650 }, { .07, .045, 0 } }, { { 1090, 650 }, { 1252, 650 } },
		{ { 78, 586 }, { 175, 586 } }, { { 217, 560 }, { 322, 560 }, {}, true }, { { 840, 546 }, { 982, 546 } }
	};
}
} // namespace overhaul
