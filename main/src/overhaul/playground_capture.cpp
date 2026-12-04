#include "playground_node.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void OverhaulPlayground::toggle_capture() {
	if (capture.is_valid()) {
		finish_capture();
		return;
	}
	auto *project = ProjectSettings::get_singleton();
	const String checkout = project->globalize_path("res://").path_join("../..").simplify_path();
	const String dir = FileAccess::file_exists(checkout.path_join("main/CMakeLists.txt"))
			? checkout.path_join("captures") : project->globalize_path("user://captures");
	capture_path = String();
	if (DirAccess::make_dir_recursive_absolute(dir) != OK) {
		capture_status = "Could not create captures folder";
		return;
	}
	auto *time = Time::get_singleton();
	const String stamp = time->get_datetime_string_from_system().replace(":", "-");
	const String prefix = course_checkpoint ? "parkour-" : (is_armed_mode() ? "armed-" : "xpbd-");
	const String name = prefix + stamp + "-" + String::num_int64(OS::get_singleton()->get_process_id()) +
			"-" + String::num_uint64(time->get_ticks_usec()) + ".csv";
	const String path = dir.path_join(name);
	capture = FileAccess::open(path, FileAccess::WRITE);
	if (capture.is_null()) {
		capture_status = "Could not open capture file";
		return;
	}
	PackedStringArray header{ "seconds", "tick", "hz", "reset", "move", "jump", "crouch", "relax", "plant",
		"gravity_x", "gravity_y", "center_x", "center_y", "vx", "vy", "orientation", "spin", "contacts",
		"boot_support", "support_nx", "support_ny", "authority", "motor_use", "max_stretch", "gripping",
		"grip_arm", "grip_surface", "grip_x", "grip_y", "grip_load", "grip_slipped" };
	for (size_t i = 0; i < body.particles().size(); ++i) {
		const String prefix = "p" + String::num_uint64(i) + "_";
		for (const char *field : { "x", "y", "vx", "vy", "surfaces" }) header.push_back(prefix + String(field));
		if (is_armed_mode()) header.push_back(prefix + String("normals"));
	}
	if (is_armed_mode()) for (const char *key : {"phase","move_authority","spin_authority","pose_authority","aim_x","aim_y","facing","wall","wall_hand","wall_foot","feet_ready","launches","pose_rms_px","cursor_x","cursor_y","shots","dummy_hits","self_boost_charge","self_boosts"}) header.push_back(key);
	if (course_checkpoint) {
		header.push_back("checkpoint_x");
		header.push_back("checkpoint_y");
	}
	if (!capture->store_csv_line(header)) {
		capture.unref();
		capture_status = "Could not write capture header";
		return;
	}
	capture_path = path;
	capture_seconds = 0;
	capture_reset = false;
	capture_status = String();
}

void OverhaulPlayground::finish_capture() {
	if (capture.is_null()) return;
	capture->flush();
	capture_status = capture->get_error() == OK ? "Saved   " + capture_path.get_file() : String("Could not finish writing capture");
	UtilityFunctions::print(capture_status, " (", capture_path, ")");
	capture.unref();
}

void OverhaulPlayground::capture_tick(double dt, const overhaul::Input &input) {
	const auto &f = body.state();
	const auto &grip = body.hand_plant();
	auto number = [](double value) { return String::num(value, 6); };
	auto whole = [](int64_t value) { return String::num_int64(value); };
	const int previous_second = int(capture_seconds);
	capture_seconds += dt;
	PackedStringArray row{ number(capture_seconds), whole(ticks), whole(hz), whole(capture_reset), number(input.move),
		whole(input.jump), whole(input.crouch), whole(input.relax), whole(input.plant), number(gravity().x), number(gravity().y),
		number(f.center.x), number(f.center.y), number(f.velocity.x), number(f.velocity.y), number(f.orientation), number(f.spin),
		whole(f.contacts), whole(f.supported), number(f.support_normal.x), number(f.support_normal.y), number(body.motor_authority()),
		number(f.motor_use), number(f.max_stretch), whole(grip.attached), whole(grip.arm), whole(grip.surface),
		number(grip.anchor.x), number(grip.anchor.y), number(grip.load), whole(grip.overloaded) };
	for (size_t i = 0; i < body.particles().size(); ++i) {
		const auto &p = body.particles()[i];
		row.push_back(number(p.p.x));
		row.push_back(number(p.p.y));
		row.push_back(number(p.v.x));
		row.push_back(number(p.v.y));
		const auto &hits = body.contacts()[i];
		String surfaces;
		String normals;
		for (int k = 0; k < hits.count; ++k) {
			if (k) surfaces += "|";
			surfaces += whole(hits.contacts[k].surface);
			if (is_armed_mode()) {
				if (k) normals += "|";
				normals += number(hits.contacts[k].normal.x) + "/" + number(hits.contacts[k].normal.y);
			}
		}
		row.push_back(surfaces);
		if (is_armed_mode()) row.push_back(normals);
	}
	if (const auto *a=body.armed_state()) {
		row.append_array(PackedStringArray{overhaul::phase_names[int(a->phase)], number(a->move_authority),number(a->spin_authority),
			number(a->pose_authority),number(a->aim.x),number(a->aim.y),whole(a->facing),whole(a->wall),whole(a->hand_contact),
			whole(a->foot_contact),whole(a->boot_ready),whole(a->launches),number(a->pose_error),number(input.cursor.x),number(input.cursor.y),
			whole(shots),whole(dummy_hits),number(a->self_boost_charge),whole(a->self_boosts)});
	}
	if (course_checkpoint) {
		row.push_back(number(course_checkpoint->x));
		row.push_back(number(course_checkpoint->y));
	}
	capture_reset = false;
	const bool written = capture->store_csv_line(row);
	if (int(capture_seconds) != previous_second) capture->flush();
	if (!written || capture->get_error() != OK) {
		capture_status = "Recording stopped after a write error";
		UtilityFunctions::push_warning(capture_status, " (", capture_path, ")");
		capture.unref();
	}
}
