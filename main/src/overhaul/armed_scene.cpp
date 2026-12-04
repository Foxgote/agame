#include "playground_node.h"
#include <algorithm>
using namespace godot;
using namespace overhaul;
namespace {
Vector2 cast_vec(Vec v) {
	return Vector2(v.x, v.y);
}
} //namespace

void OverhaulPlayground::set_armed_mode(bool enabled) {
	if (enabled == is_armed_mode()) {
		return;
	}
	if (enabled) {
		body.enable_armed();
		configure_armed_terrain();
		debug = false;
	} else {
		body = Body(humanoid());
		terrain = playground();
		debug = true;
	}
	reset();
}

void OverhaulPlayground::set_armed_freefall(bool enabled) {
	if (enabled == armed_freefall) {
		return;
	}
	armed_freefall = enabled;
	if (is_armed_mode()) {
		configure_armed_terrain();
		reset();
	}
}

void OverhaulPlayground::configure_armed_terrain() {
	if (!is_armed_mode()) {
		return;
	}
	if (armed_freefall) {
		terrain.clear();
	} else {
		terrain = { { { 210, 170 }, { 210, 610 }, {}, false, true }, { { 210, 610 }, { 1160, 610 } },
			{ { 1160, 610 }, { 1160, 170 }, {}, false, true }, { { 1160, 170 }, { 210, 170 } } };
	}
}

Dictionary OverhaulPlayground::rig_description() const {
	Dictionary d;
	PackedStringArray ids;
	PackedVector2Array rest;
	Array links, joints;
	for (const auto *name : particle_names) {
		ids.push_back(name);
	}
	for (const auto &p : body.rig().points) {
		rest.push_back(cast_vec(p.rest));
	}
	for (const auto &l : body.rig().links) {
		links.push_back(Vector2i(l.a, l.b));
	}
	for (const auto &j : body.rig().joints) {
		Array bounds;
		bounds.push_back(j.a);
		bounds.push_back(j.b);
		bounds.push_back(j.c);
		bounds.push_back(j.rest);
		bounds.push_back(j.lower);
		bounds.push_back(j.upper);
		joints.push_back(bounds);
	}
	d["ids"] = ids;
	d["rest"] = rest;
	d["links"] = links;
	d["joints"] = joints;
	return d;
}

bool OverhaulPlayground::install_poses(const Array &poses) {
	if (!is_armed_mode() || poses.size() != PoseCount) {
		return false;
	}
	std::array<HumanoidPose, PoseCount> incoming;
	for (int i = 0; i < PoseCount; ++i) {
		if (poses[i].get_type() != Variant::PACKED_VECTOR2_ARRAY) {
			return false;
		}
		PackedVector2Array p = poses[i];
		if (p.size() != int(incoming[i].size())) {
			return false;
		}
		for (int j = 0; j < p.size(); ++j) {
			if (!p[j].is_finite()) {
				return false;
			}
			incoming[i][j] = { p[j].x, p[j].y };
		}
	}
	body.set_poses(incoming);
	return true;
}

Dictionary OverhaulPlayground::armed_frame() const {
	Dictionary d = sample();
	const auto *a = body.armed_state();
	if (!a) {
		return d;
	}
	PackedVector2Array pose, physical, target;
	Array surfaces, normals;
	const double alpha = std::clamp(accumulator * hz, 0.0, 1.0);
	for (const auto &p : body.particles()) {
		pose.push_back(cast_vec(p.previous * (1 - alpha) + p.p * alpha));
		physical.push_back(cast_vec(p.p));
	}
	for (auto p : a->target) {
		target.push_back(cast_vec(p));
	}
	for (const auto &s : terrain) {
		surfaces.push_back(Rect2(cast_vec(s.a), cast_vec(s.b - s.a)));
	}
	if (debug) {
		for (size_t i = 0; i < body.contacts().size(); ++i) {
			const auto &h = body.contacts()[i];
			for (int k = 0; k < h.count; ++k) {
				normals.push_back(Rect2(pose[i], cast_vec(h.contacts[k].normal) * 12));
			}
		}
	}
	d["points"] = pose;
	d["physical"] = physical;
	d["targets"] = target;
	d["surfaces"] = surfaces;
	d["normals"] = normals;
	d["phase"] = phase_names[int(a->phase)];
	const Vector2 sight = cursor - physical[11];
	d["aim"] = sight.length_squared() > 1 ? sight.normalized() : cast_vec(a->aim);
	d["facing"] = a->facing;
	d["wall"] = a->wall;
	d["wall_hand"] = a->hand_contact;
	d["wall_foot"] = a->foot_contact;
	d["launches"] = a->launches;
	d["feet_ready"] = a->boot_ready;
	d["move_authority"] = a->move_authority;
	d["spin_authority"] = a->spin_authority;
	d["pose_authority"] = a->pose_authority;
	d["pose_error"] = a->pose_error;
	d["overlay"] = debug;
	d["shots"] = shots;
	d["dummy_hits"] = dummy_hits;
	d["capture_status"] = capture_status;
	d["gravity"] = cast_vec(gravity());
	return d;
}

void OverhaulPlayground::set_armed_tuning(const godot::String &name, double value) {
	auto *a = body.armed_control();
	if (!a || !std::isfinite(value)) {
		return;
	}
	auto &tuning = a->tuning;
	if (name == "run_speed") tuning.run_speed = std::clamp(value, 0.0, 800.0);
	else if (name == "run_acceleration") tuning.run_acceleration = std::clamp(value, 0.0, 8000.0);
	else if (name == "air_acceleration") tuning.air_acceleration = std::clamp(value, 0.0, 3000.0);
	else if (name == "jump_speed") tuning.jump_speed = std::clamp(value, 0.0, 800.0);
	else if (name == "push_out") tuning.push_out = std::clamp(value, 0.0, 800.0);
	else if (name == "push_up") tuning.push_up = std::clamp(value, 0.0, 800.0);
	else if (name == "turn_speed") tuning.turn_speed = std::clamp(value, 0.0, 25.0);
	else if (name == "turn_acceleration") tuning.turn_acceleration = std::clamp(value, 0.0, 100.0);
	else if (name == "air_roll_speed") tuning.air_roll_speed = std::clamp(value, 0.0, 20.0);
	else if (name == "air_roll_acceleration") tuning.air_roll_acceleration = std::clamp(value, 0.0, 100.0);
	else if (name == "ragdoll_pose_retention") tuning.ragdoll_pose_retention = std::clamp(value, 0.0, .4);
	else if (name == "brace_duration") tuning.brace_duration = std::clamp(value, .05, 3.0);
}

void OverhaulPlayground::reset_armed_tuning() {
	auto *a = body.armed_control();
	if (a) {
		a->tuning = overhaul::ArmedTuning{};
	}
}

void OverhaulPlayground::report_shot(bool hit) {
	if (is_armed_mode()) {
		++shots;
		if (hit) ++dummy_hits;
	}
}
