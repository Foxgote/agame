#include "physics_test_chamber.h"

#include <godot_cpp/classes/config_file.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cmath>

using namespace godot;

namespace {

using pb2_motion::CourseTuning;

struct Setting {
	const char *key;
	float CourseTuning::*member;
	float minimum;
	float maximum;
};

constexpr Setting SETTINGS[] = {
	{ "ground_acceleration", &CourseTuning::ground_acceleration, 0.0f, 100.0f },
	{ "air_acceleration", &CourseTuning::air_acceleration, 0.0f, 100.0f },
	{ "gravity", &CourseTuning::gravity, 0.01f, 20.0f },
	{ "run_speed", &CourseTuning::run_speed, 0.01f, 60.0f },
	{ "air_steering_speed", &CourseTuning::air_steering_speed, 0.0f, 60.0f },
	{ "jump_speed", &CourseTuning::jump_speed, 0.01f, 60.0f },
	{ "wall_kick_speed", &CourseTuning::wall_kick_speed, 0.0f, 60.0f },
	{ "ground_brake", &CourseTuning::ground_brake, 0.0f, 1.0f },
	{ "ragdoll_spin", &CourseTuning::ragdoll_spin, 0.0f, 20.0f },
	{ "ragdoll_floor_retention", &CourseTuning::ragdoll_floor_retention, 0.0f, 1.0f },
	{ "ragdoll_recovery_speed", &CourseTuning::ragdoll_recovery_speed, 0.01f, 2000.0f },
};
constexpr const char *TUNING_PATH = "res://switchyard_tuning.cfg";
constexpr const char *CAPTURE_DIR = "user://captures";

String csv_flag(bool p_enabled) {
	return p_enabled ? "1" : "0";
}

} // namespace

bool PhysicsTestChamber::reload_course_tuning() {
	if (!platformer_course) {
		return false;
	}
	Ref<ConfigFile> config;
	config.instantiate();
	const Error error = config->load(TUNING_PATH);
	if (error != OK) {
		course_capture_status = "Could not read switchyard_tuning.cfg";
		UtilityFunctions::push_warning(course_capture_status, " (error ", error, ")");
		return false;
	}

	CourseTuning loaded;
	for (const Setting &setting : SETTINGS) {
		const Variant raw = config->get_value("motion", setting.key, loaded.*(setting.member));
		const bool numeric = raw.get_type() == Variant::FLOAT || raw.get_type() == Variant::INT;
		const float value = numeric ? static_cast<float>(raw) : 0.0f;
		if (!numeric ||
				!std::isfinite(value) || value < setting.minimum || value > setting.maximum) {
			course_capture_status = String("Invalid tuning value for ") + setting.key;
			UtilityFunctions::push_warning(course_capture_status);
			return false;
		}
		loaded.*(setting.member) = value;
	}

	if (course_capture.is_valid()) {
		stop_course_capture();
	}
	course_tuning = loaded;
	gravity.y = pb2_motion::to_pixels_per_second_squared(course_tuning.gravity);
	course_capture_status = "Tuning loaded";
	return true;
}

String PhysicsTestChamber::start_course_capture() {
	if (!platformer_course || course_body == nullptr) {
		return String();
	}
	if (course_capture.is_valid()) {
		return course_capture->get_path();
	}
	ProjectSettings *project = ProjectSettings::get_singleton();
	const String capture_dir = project->globalize_path(CAPTURE_DIR);
	if (DirAccess::make_dir_recursive_absolute(capture_dir) != OK) {
		course_capture_status = "Could not create captures folder";
		return String();
	}

	Time *time = Time::get_singleton();
	const String stamp = time->get_datetime_string_from_system().replace(":", "-") + "-" +
			String::num_uint64(time->get_ticks_usec());
	const String base_path = capture_dir.path_join("switchyard-" + stamp);
	const String csv_path = base_path + String(".csv");
	course_capture = FileAccess::open(csv_path, FileAccess::WRITE);
	if (course_capture.is_null() || !course_capture->store_csv_line({
				"tick", "time_s", "move", "jump", "duck", "fall", "reset", "ragdoll", "grounded", "crouched",
				"x_px", "y_px", "vx_px_s", "vy_px_s", "jump_height_px", "checkpoint", "complete",
				"weapon_slot", "shots_fired", "projectile_impacts", "active_projectiles", "target_hp" })) {
		course_capture.unref();
		course_capture_status = "Could not open capture CSV";
		return String();
	}

	Ref<ConfigFile> snapshot;
	snapshot.instantiate();
	for (const Setting &setting : SETTINGS) {
		snapshot->set_value("motion", setting.key, course_tuning.*(setting.member));
	}
	snapshot->set_value("simulation", "physics_ticks_per_second", Engine::get_singleton()->get_physics_ticks_per_second());
	snapshot->set_value("simulation", "reference_ticks_per_second", pb2_motion::REFERENCE_TICK_RATE);
	snapshot->set_value("simulation", "world_scale", pb2_motion::REFERENCE_WORLD_SCALE);
	if (snapshot->save(base_path + String(".cfg")) != OK) {
		course_capture.unref();
		DirAccess::remove_absolute(csv_path);
		course_capture_status = "Could not save capture tuning";
		return String();
	}
	course_capture_tick = 0;
	course_capture_time = 0.0;
	return csv_path;
}

void PhysicsTestChamber::stop_course_capture() {
	if (course_capture.is_null()) {
		return;
	}
	const String path = course_capture->get_path();
	course_capture->flush();
	course_capture_status = course_capture->get_error() == OK
			? "Capture saved to user://captures"
			: "Could not finish saving capture";
	UtilityFunctions::print(course_capture_status, " (", path, ")");
	course_capture.unref();
}

void PhysicsTestChamber::record_course_frame(float p_delta, float p_direction, bool p_jump, bool p_duck, bool p_fall) {
	const Dictionary state = get_course_state();
	const Vector2 position = state["position"];
	const Vector2 velocity = state["velocity"];
	course_capture_time += p_delta;
	const bool written = course_capture->store_csv_line({
		String::num_int64(++course_capture_tick), String::num(course_capture_time, 6), String::num(p_direction, 0),
		csv_flag(p_jump), csv_flag(p_duck), csv_flag(p_fall), csv_flag(course_capture_reset), csv_flag(ragdoll_mode),
		csv_flag(grounded), csv_flag(crouched), String::num(position.x, 3), String::num(position.y, 3),
		String::num(velocity.x, 3), String::num(velocity.y, 3), String::num(course_jump_height, 3),
		csv_flag(course_checkpoint), csv_flag(course_complete),
		String::num_int64(course_weapon + 1), String::num_int64(course_shots), String::num_int64(course_impacts),
		String::num_uint64(projectiles.size()), String::num(training_target.health, 3),
	});
	if (!written) {
		course_capture.unref();
		course_capture_status = "Capture stopped after a write error";
		UtilityFunctions::push_warning(course_capture_status);
	}
}
