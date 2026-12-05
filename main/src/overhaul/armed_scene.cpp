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
		course_checkpoint.reset();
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
	course_checkpoint.reset();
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

bool OverhaulPlayground::install_armed_course(const PackedVector2Array &endpoints, const PackedByteArray &braceable, Vector2 spawn) {
	if (!is_armed_mode() || armed_freefall || braceable.is_empty() || endpoints.size() != 2 * braceable.size() || !spawn.is_finite()) {
		return false;
	}
	std::vector<Surface> course;
	course.reserve(braceable.size());
	for (int64_t i = 0; i < braceable.size(); ++i) {
		const Vector2 from = endpoints[2 * i], to = endpoints[2 * i + 1];
		if (!from.is_finite() || !to.is_finite() || from.is_equal_approx(to)) {
			return false;
		}
		course.push_back({ { from.x, from.y }, { to.x, to.y }, {}, false, braceable[i] != 0 });
	}
	terrain.swap(course);
	course_checkpoint = Vec{ spawn.x, spawn.y };
	reset();
	return true;
}

void OverhaulPlayground::set_course_checkpoint(Vector2 spawn) {
	if (course_checkpoint && spawn.is_finite()) {
		course_checkpoint = Vec{ spawn.x, spawn.y };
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
		pose.push_back(cast_vec((body.exact_state() || a->tuning.clockwork_physical) ? p.p : p.previous * (1 - alpha) + p.p * alpha));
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
	d["hip_position"] = cast_vec(body.particles()[0].p);
	d["hip_velocity"] = cast_vec(body.particles()[0].v);
	d["clockwork_root_position"] = cast_vec(a->clockwork_root_position);
	d["clockwork_root_velocity"] = cast_vec(a->clockwork_root_velocity);
	d["clockwork_root_active"] = a->clockwork_root_active;
	d["clockwork_controller"] = a->tuning.clockwork_controller;
	d["clockwork_exact"] = body.exact_state()!=nullptr;
	d["clockwork_physical"] = a->tuning.clockwork_physical;
	d["physical_solver_steps"] = int64_t(a->physical_steps);
	d["clockwork_low_carry"] = a->tuning.clockwork_low_carry;
	d["clockwork_carry_active"] = a->clockwork_carry_active;
	d["clockwork_carry_events"] = a->clockwork_carry_events;
	d["clockwork_head_impact"] = a->clockwork_head_impact;
	d["clockwork_command_delta"] = cast_vec(a->clockwork_command_delta);
	d["clockwork_limb_delta"] = cast_vec(a->clockwork_limb_delta);
	d["targets"] = target;
	d["surfaces"] = surfaces;
	d["normals"] = normals;
	d["phase"] = phase_names[int(a->phase)];
	const Vector2 sight = cursor - physical[11];
	d["aim"] = (body.exact_state() || a->tuning.clockwork_physical) ? cast_vec(a->aim) : (sight.length_squared() > 1 ? sight.normalized() : cast_vec(a->aim));
	if (const auto *world=body.exact_state()) {
		const auto &b=world->bodies[0];
		PackedVector2Array atoms,velocities,segments;
		for(const auto &atom:b.atoms){atoms.push_back(Vector2(atom.pos.x,atom.pos.y));velocities.push_back(Vector2(atom.velocity.x,atom.velocity.y));}
		for(const auto &seg:b.segments()){segments.push_back(Vector2(seg.from.x,seg.from.y));segments.push_back(Vector2(seg.to.x,seg.to.y));}
		d["exact_atoms"]=atoms;
		d["exact_native_velocities"]=velocities;
		d["exact_segments"]=segments;
		d["exact_stability"]=b.stability;
		d["exact_wall_hits"]=b.wall_hits;
		d["exact_connector_contacts"]=b.connector_contacts;
		d["exact_shots"]=world->shots;
	}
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
	d["relax_air_acceleration"] = a->tuning.relax_air_acceleration;
	d["relax_horizontal_drag"] = a->tuning.relax_horizontal_drag;
	d["atom_self_collision"] = a->tuning.atom_self_collision;
	d["sampled_steering"] = a->tuning.sampled_steering;
	d["mouse_sweep_gain"] = a->tuning.mouse_sweep_gain;
	d["sampled_sweep_rate"] = a->sampled_rate;
	d["overlay"] = debug;
	d["shots"] = shots;
	d["dummy_hits"] = dummy_hits;
	d["self_boost_charge"] = a->self_boost_charge;
	d["self_boosts"] = a->self_boosts;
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
	if (name == "clockwork_physical") {
		const bool enabled=value>=.5;
		if(tuning.clockwork_physical!=enabled){
			auto settings=tuning;
			settings.clockwork_physical=enabled;
			settings.clockwork_exact=false;
			body=Body(enabled?clockwork_physical_rig():humanoid());
			body.enable_armed();
			body.armed_control()->tuning=settings;
			reset();
		}
		return;
	}
	if (name == "clockwork_exact") {
		const bool enabled=value>=.5;
		if(tuning.clockwork_exact!=enabled){
			tuning.clockwork_exact=enabled;
			if(enabled){hz=120;gravity_mode=0;}
			reset();
		}
	}
	else if (name == "clockwork_controller") {
		if (tuning.clockwork_controller != (value >= .5)) {
			tuning.clockwork_controller = value >= .5;
			a->clockwork_initialized = false;
		}
	}
	else if (name == "clockwork_low_carry") {
		tuning.clockwork_low_carry = value >= .5;
		if (!tuning.clockwork_low_carry) a->clockwork_carry_active = false;
	}
	else if (name == "parity_pose_rate") tuning.parity_pose_rate = std::clamp(value, 0.0, 10.0);
	else if (name == "parity_pose_damping") tuning.parity_pose_damping = std::clamp(value, 0.0, 10.0);
	else if (name == "parity_rotation") tuning.parity_rotation = std::clamp(value, 0.0, 5.0);
	else if (name == "parity_joint_spring") tuning.parity_joint_spring = std::clamp(value, 0.0, 5.0);
	else if (name == "parity_restitution") tuning.parity_restitution = std::clamp(value, 0.0, 1.0);
	else if (name == "parity_carry") tuning.parity_carry = std::clamp(value, 0.1, 4.0);
	else if (name == "parity_carry_vertical") tuning.parity_carry_vertical = std::clamp(value, 0.1, 4.0);
	else if (name == "parity_takeoff_extension") tuning.parity_takeoff_extension = std::clamp(value, 0.0, 500.0);
	else if (name == "run_speed") tuning.run_speed = std::clamp(value, 0.0, 800.0);
	else if (name == "run_acceleration") tuning.run_acceleration = std::clamp(value, 0.0, 8000.0);
	else if (name == "air_acceleration") tuning.air_acceleration = std::clamp(value, 0.0, 3000.0);
	else if (name == "relax_air_acceleration") tuning.relax_air_acceleration = std::clamp(value, 0.0, 3000.0);
	else if (name == "relax_horizontal_drag") tuning.relax_horizontal_drag = std::clamp(value, 0.0, 3000.0);
	else if (name == "jump_speed") tuning.jump_speed = std::clamp(value, 0.0, 800.0);
	else if (name == "push_out") tuning.push_out = std::clamp(value, 0.0, 800.0);
	else if (name == "push_up") tuning.push_up = std::clamp(value, 0.0, 800.0);
	else if (name == "turn_speed") tuning.turn_speed = std::clamp(value, 0.0, 25.0);
	else if (name == "turn_acceleration") tuning.turn_acceleration = std::clamp(value, 0.0, 100.0);
	else if (name == "mouse_sweep_assist") tuning.mouse_sweep_assist = value >= .5;
	else if (name == "atom_self_collision") tuning.atom_self_collision = value >= .5;
	else if (name == "sampled_steering") {
		tuning.sampled_steering = value >= .5;
		a->has_pointer_sample = a->gesture_seen = false;
		a->cursor_elapsed = a->sampled_rate = 0;
	}
	else if (name == "mouse_sweep_gain") tuning.mouse_sweep_gain = std::clamp(value, 0.0, 1.4);
	else if (name == "air_roll_speed") tuning.air_roll_speed = std::clamp(value, 0.0, 20.0);
	else if (name == "air_roll_acceleration") tuning.air_roll_acceleration = std::clamp(value, 0.0, 100.0);
	else if (name == "forward_air_roll_scale") tuning.forward_air_roll_scale = std::clamp(value, 0.0, 1.0);
	else if (name == "shot_boost_speed") tuning.shot_boost_speed = std::clamp(value, 0.0, 1000.0);
	else if (name == "ragdoll_pose_retention") tuning.ragdoll_pose_retention = std::clamp(value, 0.0, .4);
	else if (name == "relaxed_region_profile") tuning.relaxed_region_profile = value >= .5;
	else if (name == "relax_pelvis_chest_weight") tuning.relax_pelvis_chest_weight = std::clamp(value, 0.0, 1.0);
	else if (name == "relax_neck_head_weight") tuning.relax_neck_head_weight = std::clamp(value, 0.0, 1.0);
	else if (name == "relax_knee_weight") tuning.relax_knee_weight = std::clamp(value, 0.0, 1.0);
	else if (name == "relax_foot_weight") tuning.relax_foot_weight = std::clamp(value, 0.0, 1.0);
	else if (name == "relax_free_arm_weight") tuning.relax_free_arm_weight = std::clamp(value, 0.0, 1.0);
	else if (name == "relax_weapon_arm_weight") tuning.relax_weapon_arm_weight = std::clamp(value, 0.0, 1.0);
	else if (name == "brace_duration") tuning.brace_duration = std::clamp(value, .05, 3.0);
}

void OverhaulPlayground::reset_armed_tuning() {
	auto *a = body.armed_control();
	if (a) {
		const bool exact=a->tuning.clockwork_exact,physical=a->tuning.clockwork_physical;
		a->tuning = overhaul::ArmedTuning{};
		a->tuning.clockwork_exact=exact;
		a->tuning.clockwork_physical=physical;
	}
}

void OverhaulPlayground::report_shot(bool hit) {
	if (is_armed_mode()) {
		++shots;
		if (hit) ++dummy_hits;
	}
}

bool OverhaulPlayground::apply_shot_boost(Vector2 direction) {
	return body.apply_shot_boost({ direction.x, direction.y }, gravity().unit() * -1);
}
