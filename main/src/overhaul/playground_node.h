#pragma once

#include "solver.h"
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/variant/dictionary.hpp>

class OverhaulPlayground : public godot::Node2D {
	GDCLASS(OverhaulPlayground, godot::Node2D)
	overhaul::Body body{ overhaul::humanoid() };
	std::vector<overhaul::Surface> terrain = overhaul::playground();
	std::optional<overhaul::Vec> course_checkpoint;
	int hz = 120, gravity_mode = 0;
	double accumulator = 0, dropped_seconds = 0, step_us = 0;
	int64_t ticks = 0;
	bool debug = true, pending_jump = false, armed_freefall = false;
	godot::Vector2 cursor{650, 490};
	godot::Vector2 last_viewport_cursor{};
	bool pending_cursor = false;
	int shots = 0, dummy_hits = 0;
	overhaul::Vec gravity() const;
	godot::Ref<godot::FileAccess> capture;
	godot::String capture_path, capture_status;
	double capture_seconds = 0;
	bool capture_reset = false;
	void toggle_capture();
	void finish_capture();
	void capture_tick(double dt, const overhaul::Input &input);
	void configure_armed_terrain();

protected:
	static void _bind_methods();

public:
	void _ready() override;
	void _exit_tree() override;
	void _process(double delta) override;
	void _draw() override;
	void _unhandled_input(const godot::Ref<godot::InputEvent> &event) override;
	void reset();
	void advance(double seconds, double move, bool jump, bool crouch, bool relax, bool plant = false, bool fire = false);
	godot::Dictionary sample() const;
	void set_armed_mode(bool enabled);
	bool is_armed_mode() const { return body.armed_state() != nullptr; }
	void set_armed_freefall(bool enabled);
	bool is_armed_freefall() const { return armed_freefall; }
	bool install_armed_course(const godot::PackedVector2Array &endpoints, const godot::PackedByteArray &braceable, godot::Vector2 spawn);
	void set_course_checkpoint(godot::Vector2 spawn);
	void set_cursor(godot::Vector2 point) { cursor = point; pending_cursor = true; }
	godot::Dictionary rig_description() const;
	bool install_poses(const godot::Array &poses);
	godot::Dictionary armed_frame() const;
	void set_armed_tuning(const godot::String &name, double value);
	void reset_armed_tuning();
	void report_shot(bool hit);
	bool apply_shot_boost(godot::Vector2 direction);
};
