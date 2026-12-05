#pragma once

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>

namespace switchyard_paths {

inline godot::String capture_directory() {
	auto *project = godot::ProjectSettings::get_singleton();
	const godot::String checkout = project->globalize_path("res://").path_join("../..").simplify_path();
	if (godot::FileAccess::file_exists(checkout.path_join("main/CMakeLists.txt"))) {
		return checkout.path_join("captures");
	}
	return project->globalize_path("user://captures");
}

} // namespace switchyard_paths
