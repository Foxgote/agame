#include "atom_sandbox.h"
#include "switchyard_armory.h"
#include <algorithm>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/theme_db.hpp>

using namespace godot;
using namespace pb2;
namespace {
constexpr double PI_D = 3.14159265358979323846;
Vector2 screen(Vec v) {
	return Vector2(v.x, v.y);
}
double down_angle(Vec axis) {
	return std::atan2(axis.y, axis.x) - PI_D * .5;
}
Vec spine_axis(const Body &body) {
	if (!(body.broken_groups & 1)) return body.atoms[TOE].pos - body.atoms[BODY].pos;
	Vec down = body.is_detached(HEAD_START) ? Vec{0, 1} : (body.atoms[BODY].pos - body.atoms[HEAD_START].pos).unit();
	return down * 23;
}
double mix(double a, double b, double t) {
	return a + (b - a) * t;
}
Color shot_color(int slot) {
	if (slot == 7) {
		return Color::hex(0x7cff8fff);
	}
	return slot ? Color::hex(switchyard::WEAPONS[slot - 1].color) : Color::hex(0x69e9ffff);
}
} //namespace
void AtomSandbox::draw_part(int part, Vec anchor, double angle, double side, Color tint) {
	if (skin.is_null()) {
		return;
	}
	draw_set_transform(screen(anchor), angle, Vector2(side, 1));
	draw_texture_rect_region(skin, Rect2(-48, -48, 96, 96), Rect2(part * 288, 0, 288, 288), tint);
	draw_set_transform(Vector2(), 0, Vector2(1, 1));
}
void AtomSandbox::draw_limb(const Body &b, Bone end, bool leg, Color tint) {
	Vec anchor = b.limb_origin(end), axis = b.atoms[end].pos - anchor;
	double rotation = down_angle(axis), side = b.side;
	if (end == LEG2 || end == ARM2) {
		anchor.x += 2;
	}
	auto part = [&](int id, double x, double y, double degrees) {
		draw_part(id, anchor + Vec{ x * side, y }.rotated(rotation), rotation + degrees * side * PI_D / 180, side, tint);
	};
	if (!leg) {
		// ArmBone uses a two-segment interpolation indexed by hand distance.
		double frame = std::clamp(axis.length() * 2, 1.0, 60.0) / 30;
		bool bent = frame < 1;
		double t = bent ? frame : frame - 1;
		part(3, .3, 0, bent ? mix(61.3, 42.3, t) : mix(42.3, 0, t));
		part(4, bent ? mix(-14.6, -13.1, t) : mix(-13.1, -3.05, t),
				bent ? mix(3.5, 7.5, t) : mix(7.5, 13.7, t), bent ? mix(-63.3, -54.3, t) : mix(-54.3, 0, t));
		return;
	}
	// LegBone key poses for the normal-knee skin.
	struct Pose {
		double foot_x, foot_y, foot_rot, knee_x, knee_y, knee_rot, hip_rot;
	};
	constexpr Pose keys[] = { { -8.35, 9.75, 3.4, 9.1, 7.85, 85.3, -55.4 },
		{ -7.9, 13.25, 14, 8.7, 6.75, 65, -55.4 }, { -6.9, 20.75, 6.8, 5.35, 8.95, 40.4, -39.4 },
		{ -4.35, 29.95, 0, -.3, 14.1, 6.3, 8.5 } };
	double frame = std::clamp(axis.length() / 31 * 120, 1.0, 120.0);
	int k = frame < 60 ? 0 : (frame < 90 ? 1 : 2);
	double t = k == 0 ? frame / 60 : (frame - (k == 1 ? 60 : 90)) / 30;
	const auto &a = keys[k], &z = keys[k + 1];
	part(7, mix(a.foot_x, z.foot_x, t), mix(a.foot_y, z.foot_y, t), mix(a.foot_rot, z.foot_rot, t));
	part(5, 0, 0, mix(a.hip_rot, z.hip_rot, t));
	part(6, mix(a.knee_x, z.knee_x, t), mix(a.knee_y, z.knee_y, t), mix(a.knee_rot, z.knee_rot, t));
}
void AtomSandbox::draw_milky(const Body &b) {
	const auto segments = b.segments();
	auto sprite = [&](MilkyPart part, Vec center, double angle, Vec size, Color tint) {
		const Ref<Texture2D> &tex = milky_parts[part];
		if (tex.is_valid()) {
			draw_set_transform(screen(center), angle, Vector2(b.side, 1));
			draw_texture_rect(tex, Rect2(screen(size * -.5), screen(size)), false, tint);
		}
	};
	auto limb = [&](Bone limb, bool leg, bool front, Color tint) {
		for (size_t i = 0; i < 8; ++i) {
			const BodySegment &s = segments[i];
			if (s.limb != limb) {
				continue;
			}
			Vec axis = s.to - s.from;
			double angle = down_angle(axis);
			MilkyPart part = leg ? (i % 2 ? SHIN : THIGH) : (i % 2 ? FOREARM : UPPER_ARM);
			double width = leg && part == THIGH ? 10 : 7;
			sprite(part, (s.from + s.to) * .5, angle, { width, axis.length() + 4 }, tint);
			if (i % 2) {
				sprite(leg ? FOOT : (front ? HAND_FRONT : HAND_BACK), s.to, angle + (leg ? b.side * PI_D / 6 : 0),
						leg ? Vec{ 9, 13 } : Vec{ 9, 6 }, tint);
			}
		}
	};
	Color white(1, 1, 1), grey(.877, .877, .877);
	Vec shoulder = b.atoms[BODY].pos, hip = b.atoms[TOE].pos, spine = spine_axis(b);
	Vec head = b.atoms[HEAD_END].pos, neck = b.atoms[HEAD_START].pos;
	double angle = down_angle(spine);
	limb(ARM1, false, false, Color(.755, .755, .755));
	limb(LEG1, true, false, Color(.717, .717, .717));
	sprite(TAIL, hip + spine.unit() * 3, angle + b.side * .4115, { 72, 30 }, white);
	sprite(PELVIS, hip - spine * .22, angle, { 17, 16 }, grey);
	sprite(CHEST, shoulder + spine * .27, angle, { 26, 20 }, grey);
	sprite(HEAD, head * .72 + neck * .28, down_angle(neck - head), { 23, 23 }, grey);
	sprite(EYES, head * .72 + neck * .28, down_angle(neck - head), { 23, 23 }, white);
	limb(LEG2, true, true, grey);
	limb(ARM2, false, true, white);
	draw_set_transform({}, 0, Vector2(1, 1));
}

void AtomSandbox::draw_bng_effects() {
	if (orb.is_valid()) {
		for (const Round &r : rounds) {
			if (r.slot == 7) {
				glow->draw_set_transform(screen(r.p), std::atan2(r.velocity.y, r.velocity.x));
				glow->draw_texture_rect(orb, Rect2(-40, -40, 80, 80), false);
			}
		}
	}
	if (blast_atlas.is_valid()) {
		constexpr int cell = 332;
		for (const Blast &b : blasts) {
			int frame = b.frame / steps_per_reference_tick();
			glow->draw_set_transform(screen(b.center), b.rotation);
			glow->draw_texture_rect_region(blast_atlas, Rect2(-cell / 2, -cell / 2, cell, cell),
					Rect2((frame % 7) * cell, (frame / 7) * cell, cell, cell));
		}
	}
}

void AtomSandbox::draw_body(const Body &b, int id) {
	const auto &a = b.atoms;
	const Color tint = id ? Color(.94, .73, .64) : Color(1, 1, 1);
	Vec spine = spine_axis(b);
	double spine_angle = down_angle(spine);
	if (id == 0 && milky) {
		draw_milky(b);
	} else {
		draw_limb(b, ARM1, false, tint.darkened(.24));
		draw_limb(b, LEG1, true, tint.darkened(.24));
		draw_part(0, a[HEAD_START].pos, down_angle(a[HEAD_START].pos - a[HEAD_END].pos), b.side, tint);
		draw_part(1, a[BODY].pos + spine.unit() * 24, spine_angle, b.side, tint);
		draw_part(2, a[TOE].pos, spine_angle, b.side, tint);
		draw_limb(b, LEG2, true, tint);
		draw_limb(b, ARM2, false, tint);
	}
	if (b.hp > 0 && !b.is_detached(ARM2)) {
		int weapon = id ? 1 : slot;
		if (weapon) {
			Vec grip = a[ARM2].pos;
			if (ray_range && id == 0 && weapon == 9) {
				draw_set_transform(screen(grip), std::atan2(b.aim.y, b.aim.x), Vector2(1, b.side));
				if (ray_clip.is_valid()) {
					Ref<Texture2D> frame = ray_clip->get_frame_texture("default", ray_frame() - 1);
					// Registration of the archive's 109 x 40 stage-pixel frames.
					if (frame.is_valid()) draw_texture(frame, Vector2(-20, -23), tint);
				} else if (ray_sprite.is_valid()) {
					const double width = 40;
					const double height = width * ray_sprite->get_height() / std::max(1, ray_sprite->get_width());
					draw_texture_rect(ray_sprite, Rect2(-12, -height * .5, width, height), false, tint);
				}
				draw_set_transform({}, 0, Vector2(1, 1));
			} else if (gun_sprites.is_valid()) {
				draw_set_transform(screen(grip), std::atan2(b.aim.y, b.aim.x), Vector2(1, b.side));
				if (weapon == 7 && bng_gun.is_valid()) {
					int frame = cooldown[id][7] ? std::min(59, 60 - cooldown[id][7] / steps_per_reference_tick()) : 1;
					draw_texture_rect_region(bng_gun, Rect2(-14, -18, 76, 33), Rect2((frame % 10) * 76, (frame / 10) * 33, 76, 33), tint);
				} else {
					draw_texture_rect_region(gun_sprites, Rect2(-48, -48, 144, 96), Rect2((weapon - 1) * 432, 0, 432, 288), tint);
				}
				draw_set_transform(Vector2(), 0, Vector2(1, 1));
			}
		} else {
			for (int hand : { ARM1, ARM2 }) {
				Vec dir = (a[hand].pos - a[BODY].pos).unit();
				draw_line(screen(a[hand].pos), screen(a[hand].pos + dir * 20), Color::hex(0x6ad2ffff), 4, true);
				draw_line(screen(a[hand].pos), screen(a[hand].pos + dir * 19), Color(1, 1, 1), 1.4, true);
			}
		}
	}
	Vec bar = b.is_detached(HEAD_END) ? a[BODY].pos + Vec{ -15, -24 } : a[HEAD_END].pos + Vec{ -15, -19 };
	draw_rect(Rect2(screen(bar), Vector2(30, 3)), Color(.1, .13, .15));
	draw_rect(Rect2(screen(bar), Vector2(30 * b.hp / b.max_hp, 3)), id ? Color::hex(0xef986eff) : Color::hex(0x91e0c7ff));
	if (overlay) {
		Color capsule(.28, .9, .85, .34);
		for (const auto &s : b.segments()) {
			if (s.radius <= 0) continue;
			draw_line(screen(s.from), screen(s.to), capsule, s.radius * 2, true);
			draw_circle(screen(s.from), s.radius, capsule);
			draw_circle(screen(s.to), s.radius, capsule);
		}
		for (int i = 0; i < COUNT; ++i) {
			draw_circle(screen(a[i].pos), a[i].radius, Color(.4, 1, .94, .8), false, 1, true);
			draw_line(screen(a[i].pos), screen(a[i].pos + a[i].velocity * 2), Color(1, .7, .25), 1, true);
		}
	}
}
void AtomSandbox::_draw() {
	const Ref<Font> font = ThemeDB::get_singleton()->get_fallback_font();
	auto label = [&](int x, int y, const String &s, int size, Color c) {
		draw_string(font, Vector2(x, y), s, HORIZONTAL_ALIGNMENT_LEFT, -1, size, c);
	};
	Color text = Color::hex(0xe4f0efff), muted = Color::hex(0xa6bec4ff), mint = Color::hex(0x80d9c4ff);
	draw_rect(Rect2(0, 0, 1280, 720), Color::hex(0x101b25ff));
	draw_rect(Rect2(20, 96, 1240, 560), Color::hex(0x172734ff));
	for (int i = 0; i < 165; ++i) {
		int x = 35 + (i * 431 + i * i * 7) % 1200, y = 112 + (i * 137 + i * i * 13) % 523;
		draw_circle(Vector2(x, y), i % 7 == 0 ? 1.3 : .7, Color(.69, .82, .88, .48));
	}
	for (Box b : room) {
		Rect2 rect(b.x, b.y, b.w, b.h);
		draw_rect(rect, Color::hex(0x344d59ff));
		draw_rect(rect, Color::hex(0x65818bff), false, 1);
		draw_line(rect.position, rect.position + Vector2(b.w, 0), mint, 2);
		for (double x = std::max(b.x + 10, 10.0); x < std::min(b.x + b.w - 5, 1270.0); x += 32) {
			draw_circle(Vector2(x, b.y + 8), 1.6, Color(.08, .13, .16));
		}
	}
	for (int i = 0; i < 3; ++i) {
		draw_body(bodies[i], i);
	}
	for (const auto &t : trails) {
		if (t.ray && ray_bolt.is_valid()) continue;
		Color c = t.ray ? Color::hex(0xfff1ceff) : shot_color(t.slot);
		c.a = t.ticks * .24 / steps_per_reference_tick();
		draw_line(screen(t.from), screen(t.to), c, 2, true);
		if (t.blast > 0 && t.slot != 7) {
			draw_circle(screen(t.to), t.blast * .7, c, false, 1.5, true);
		}
	}
	for (const auto &r : rounds) {
		if (r.slot == 7) {
			continue;
		}
		if (r.ray && ray_bolt.is_valid()) {
			draw_set_transform(screen(r.p), std::atan2(r.velocity.y, r.velocity.x) + PI_D);
			draw_texture(ray_bolt, -ray_bolt->get_size() * .5);
			draw_set_transform({}, 0);
			continue;
		}
		draw_circle(screen(r.p), std::max(2.0, r.radius), r.ray ? Color::hex(0xffffffff) : shot_color(r.slot));
	}
	label(24, 40, empty_plains ? "CLOCKWORK PLAINS" : "SWITCHYARD", 31, text);
	label(26, 68, (milky ? String("Milky") : String("PB2")) +
			(empty_plains ? String("  /  Empty plains") : String()) +
			(steps_per_reference_tick() == 1 ? "  /  Orbital sandbox" : "  /  Clock sandbox"), 16, muted);
	String gun_name = slot ? String(switchyard::WEAPONS[slot - 1].name) : String("PSI blades");
	if (ray_range && slot == 9) gun_name = "Ray Gun C-01y";
	if (slot == 7) gun_name = "CS-BNG";
	label(365, 36, gun_name, 21, text);
	label(365, 64, "0  Blades     1-9  Guns     Mouse  Aim / fire", 15, muted);
	String clock_label = steps_per_reference_tick() == 1 ? String("Low physics   30 Hz") : "120 Hz   Movement v" + String::num_int64(CLOCK_MOVEMENT_REVISION);
	label(790, 38, clock_label + "   HP " + String::num(bodies[0].hp, 0) + "   Stability " + String::num(bodies[0].stability, 2), 18, mint);
	label(790, 65, hostile ? "Enemy fire on" : "Enemy fire off", 15, muted);
	label(25, 698, "A/D  Move     W/Space  Jump     S  Crouch     Hold X  Fall     F  Enemy fire     H  Hitboxes     M  Skin     P  Capture     R  Reset", 15, text);
	if (!status.is_empty()) {
		label(1038, 65, status, 13, muted);
	}
}
