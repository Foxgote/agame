#include "playground_node.h"

#include <algorithm>
#include <chrono>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/theme_db.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;
using overhaul::Vec;
namespace {
const Vec gravities[] = { { 0, 450 }, { 450, 0 }, { 0, -450 }, { -450, 0 }, { 0, 0 } };
const char *gravity_names[] = { "Down", "Right", "Up", "Left", "Zero" };
Vector2 view(Vec p) {
	return Vector2(p.x, p.y);
}
} //namespace

void OverhaulPlayground::_bind_methods() {
	ClassDB::bind_method(D_METHOD("advance", "seconds", "move", "jump", "crouch", "relax", "plant", "fire"), &OverhaulPlayground::advance, DEFVAL(false), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("sample"), &OverhaulPlayground::sample);
	ClassDB::bind_method(D_METHOD("reset"), &OverhaulPlayground::reset);
	ClassDB::bind_method(D_METHOD("set_armed_mode","enabled"), &OverhaulPlayground::set_armed_mode);
	ClassDB::bind_method(D_METHOD("is_armed_mode"), &OverhaulPlayground::is_armed_mode);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL,"armed_mode"), "set_armed_mode","is_armed_mode");
	ClassDB::bind_method(D_METHOD("set_armed_freefall","enabled"), &OverhaulPlayground::set_armed_freefall);
	ClassDB::bind_method(D_METHOD("is_armed_freefall"), &OverhaulPlayground::is_armed_freefall);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL,"armed_freefall"), "set_armed_freefall","is_armed_freefall");
	ClassDB::bind_method(D_METHOD("install_armed_course", "endpoints", "braceable", "spawn"), &OverhaulPlayground::install_armed_course);
	ClassDB::bind_method(D_METHOD("set_course_checkpoint", "spawn"), &OverhaulPlayground::set_course_checkpoint);
	ClassDB::bind_method(D_METHOD("set_cursor","point"), &OverhaulPlayground::set_cursor);
	ClassDB::bind_method(D_METHOD("rig_description"), &OverhaulPlayground::rig_description);
	ClassDB::bind_method(D_METHOD("install_poses","poses"), &OverhaulPlayground::install_poses);
	ClassDB::bind_method(D_METHOD("armed_frame"), &OverhaulPlayground::armed_frame);
	ClassDB::bind_method(D_METHOD("set_armed_tuning","name","value"), &OverhaulPlayground::set_armed_tuning);
	ClassDB::bind_method(D_METHOD("reset_armed_tuning"), &OverhaulPlayground::reset_armed_tuning);
	ClassDB::bind_method(D_METHOD("report_shot","hit"), &OverhaulPlayground::report_shot);
	ClassDB::bind_method(D_METHOD("apply_shot_boost","direction"), &OverhaulPlayground::apply_shot_boost);
}

Vec OverhaulPlayground::gravity() const {
	return gravities[gravity_mode];
}

void OverhaulPlayground::reset() {
	body.reset(course_checkpoint.value_or(is_armed_mode() ? (armed_freefall ? Vec{640,360} : Vec{300,575}) : Vec{350,610}));
	capture_reset = capture.is_valid();
	accumulator = dropped_seconds = step_us = 0;
	ticks = 0;
	shots = dummy_hits = 0;
	pending_jump = false;
	pending_cursor = false;
	queue_redraw();
}

void OverhaulPlayground::_ready() {
	reset();
}

void OverhaulPlayground::_exit_tree() {
	finish_capture();
}

void OverhaulPlayground::_unhandled_input(const Ref<InputEvent> &event) {
	Ref<InputEventKey> key = event;
	if (key.is_null() || !key->is_pressed() || key->is_echo()) {
		return;
	}
	switch (key->get_physical_keycode()) {
		case KEY_P:
			toggle_capture();
			break;
		case KEY_G:
			if(!body.exact_state()) gravity_mode = (gravity_mode + 1) % 5;
			break;
		case KEY_F:
			if(!body.exact_state()) hz = hz == 120 ? 60 : 120;
			break;
		case KEY_H:
			debug = !debug;
			break;
		case KEY_R:
			reset();
			break;
		case KEY_SPACE:
		case KEY_W:
		case KEY_UP:
			pending_jump = true;
			break;
		default:
			return;
	}
	queue_redraw();
}

void OverhaulPlayground::_process(double delta) {
	if (is_armed_mode()) {
		const Vector2 pointer = get_viewport()->get_mouse_position();
		cursor = get_local_mouse_position();
		pending_cursor |= pointer != last_viewport_cursor;
		last_viewport_cursor = pointer;
	}
	auto input = Input::get_singleton();
	auto held = [&](Key k) { return input->is_physical_key_pressed(k); };
	const double move = int(held(KEY_D) || held(KEY_RIGHT)) - int(held(KEY_A) || held(KEY_LEFT));
	advance(delta, move, held(KEY_SPACE) || held(KEY_W) || held(KEY_UP), held(KEY_S) || held(KEY_DOWN), held(KEY_X), held(KEY_E), input->is_mouse_button_pressed(MOUSE_BUTTON_LEFT));
}

void OverhaulPlayground::advance(double seconds, double move, bool jump, bool crouch, bool relax, bool plant, bool fire) {
	if (seconds <= 0 || !std::isfinite(seconds)) {
		return;
	}
	accumulator += seconds;
	const double dt = 1.0 / hz;
	const int count = std::min(8, int(std::min(9.0, (accumulator + 1e-10) / dt)));
	if (count) {
		const auto start = std::chrono::steady_clock::now();
		for (int i = 0; i < count; ++i) {
			const overhaul::Input input{ move, jump || pending_jump, crouch, relax, plant, {cursor.x,cursor.y}, pending_cursor, fire };
			body.step(dt, gravity(), terrain, input);
			pending_cursor = false;
			pending_jump = false;
			++ticks;
			if (capture.is_valid()) capture_tick(dt, input);
		}
		step_us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / count;
		accumulator = std::max(0.0, accumulator - count * dt);
		if (accumulator >= dt) {
			double remainder = std::fmod(accumulator, dt);
			dropped_seconds += accumulator - remainder;
			accumulator = remainder;
		}
	}
	queue_redraw();
}

Dictionary OverhaulPlayground::sample() const {
	Dictionary d;
	const auto &f = body.state();
	d["center"] = view(f.center);
	d["velocity"] = view(f.velocity);
	d["momentum"] = view(f.momentum);
	d["orientation"] = f.orientation;
	d["angular_velocity"] = f.spin;
	d["contacts"] = f.contacts;
	d["support"] = f.supported;
	d["support_normal"] = view(f.support_normal);
	d["traction"] = f.traction;
	d["motor_use"] = f.motor_use;
	d["authority"] = body.motor_authority();
	d["stretch"] = f.max_stretch;
	d["tick"] = ticks;
	d["hz"] = hz;
	d["dropped_seconds"] = dropped_seconds;
	d["step_us"] = step_us;
	d["particles"] = int(body.particles().size());
	const auto &grip = body.hand_plant();
	d["gripping"] = grip.attached;
	d["grip_arm"] = grip.arm;
	d["grip_surface"] = grip.surface;
	d["grip_anchor"] = view(grip.anchor);
	d["grip_load"] = grip.load;
	d["grip_slipped"] = grip.overloaded;
	d["recording"] = capture.is_valid();
	d["capture_path"] = capture_path;
	return d;
}

void OverhaulPlayground::_draw() {
	if (is_armed_mode()) return; // The armed scene and its editor share the segmented sprite renderer.
	const Color bg = Color::hex(0x141c25ff), steel = Color::hex(0x3d4e5aff), light = Color::hex(0xa9b9bcff);
	const Color cyan = Color::hex(0x66e7c8ff), amber = Color::hex(0xffb56cff), white = Color::hex(0xeaf3edff);
	const Ref<Font> font = ThemeDB::get_singleton()->get_fallback_font();
	auto label = [&](float x, float y, const String &s, int size, Color color) {
		draw_string(font, { x, y }, s, HORIZONTAL_ALIGNMENT_LEFT, -1, size, color);
	};
	draw_rect({ 0, 0, 1280, 720 }, bg);
	for (const auto &surface : terrain) {
		draw_line(view(surface.a), view(surface.b), steel, 8, true);
		draw_line(view(surface.a), view(surface.b), surface.material.kinetic_friction < .1 ? cyan : light, 2, true);
		if (surface.handhold) {
			draw_line(view(surface.a), view(surface.b), amber, 3, true);
			label(surface.a.x, surface.a.y - 13, "Hold E to plant a hand", 15, amber);
		}
	}
	label(892, 630, "Low friction", 15, cyan);
	const auto &ps = body.particles();
	const auto &rig = body.rig();
	double blend = std::clamp(accumulator * hz, 0.0, 1.0);
	auto pos = [&](int i) { return view(ps[i].previous * (1 - blend) + ps[i].p * blend); };
	for (const auto &l : rig.links) {
		draw_line(pos(l.a), pos(l.b), steel, float(l.radius * 2 + 3), true);
		draw_line(pos(l.a), pos(l.b), white, float(l.radius * 2), true);
	}
	for (int i = 0; i < int(ps.size()); ++i) {
		const bool foot = (i == rig.feet[0] || i == rig.feet[1]);
		draw_circle(pos(i), ps[i].radius, foot ? amber : white);
		if (debug) {
			draw_circle(pos(i), ps[i].radius + 1, cyan, false, 1, true);
			auto &h = body.contacts()[i];
			for (int k = 0; k < h.count; ++k) {
				draw_line(pos(i), pos(i) + view(h.contacts[k].normal * 18), amber, 2, true);
			}
		}
	}
	const auto &grip = body.hand_plant();
	if (grip.attached) {
		draw_circle(view(grip.anchor), 8, amber, false, 2, true);
		label(718, 107, "Hand planted    Load  " + String::num(grip.load * 100, 0) + "%", 16, amber);
	} else if (grip.overloaded) {
		label(718, 107, "Grip slipped    Release E to rearm", 16, amber);
	}
	if (debug) {
		for (int i = 0; i < int(rig.joints.size()); ++i) {
			auto &j = rig.joints[i];
			Vector2 request = (pos(j.b) - pos(j.a)).normalized().rotated(body.pose_targets()[i]);
			draw_line(pos(j.b), pos(j.b) + request * (pos(j.c) - pos(j.b)).length(), Color(cyan, .55f), 1, true);
		}
		Vec com{};
		double mass = 0;
		for (int i = 0; i < int(ps.size()); ++i) {
			com += Vec{ pos(i).x, pos(i).y } * rig.points[i].mass;
			mass += rig.points[i].mass;
		}
		draw_circle(view(com * (1 / mass)), 3, amber);
	}
	label(28, 44, "Articulation lab", 28, white);
	label(28, 79, "A/D   Move      W / Space   Jump      S   Crouch      X + A/D   Tumble", 18, light);
	const char *support = body.state().supported ? "Boot supported" : (grip.attached ? "Hand supported" : "Free");
	label(718, 44, String::num_int64(hz) + " Hz     Gravity  " + gravity_names[gravity_mode] + "     " + support, 20, cyan);
	label(718, 79, "G  Gravity     F  60 / 120 Hz     H  Debug     R  Reset     P  Capture", 16, light);
	if (capture.is_valid()) {
		label(28, 107, "Recording   " + String::num(capture_seconds, 1) + " s     P to save", 16, amber);
	} else if (!capture_status.is_empty()) {
		label(28, 107, capture_status, 16, light);
	}
	if (debug) {
		const auto &f = body.state();
		label(28, 696, "Motor authority  " + String::num(body.motor_authority() * 100, 0) + "%     Peak load  " + String::num(f.motor_use * 100, 0) + "%     Bone error  " + String::num(f.max_stretch, 2) + " px     Contacts  " + String::num_int64(f.contacts) + "     Step  " + String::num(step_us / 1000, 2) + " ms     Dropped  " + String::num(dropped_seconds, 2) + " s", 16, light);
	}
}
