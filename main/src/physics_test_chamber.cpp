/* Original particle-based 2D physics experiment. */

#include "physics_test_chamber.h"

#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

using namespace godot;

namespace {
using namespace pb2_motion;
constexpr float COLLISION_CELL_SIZE = 48.0f;
constexpr int CONSTRAINT_ITERATIONS = 7;
constexpr float PROJECTILE_SPEED = 1150.0f;
constexpr float PROJECTILE_COOLDOWN = 0.18f;
constexpr float MILKY_PREFAB_UNITY_UNIT_PIXELS = 30.0f;
constexpr float MILKY_SOURCE_PIXELS_PER_UNIT = 8.0f;
constexpr float MILKY_SPRITE_SCALE = MILKY_PREFAB_UNITY_UNIT_PIXELS / MILKY_SOURCE_PIXELS_PER_UNIT;

int64_t cell_key(int p_x, int p_y) {
	return (static_cast<int64_t>(static_cast<uint32_t>(p_x)) << 32) |
			static_cast<uint32_t>(p_y);
}

bool segment_circle_fraction(const Vector2 &p_start, const Vector2 &p_end,
		const Vector2 &p_center, float p_radius, float &r_fraction) {
	Vector2 segment = p_end - p_start;
	Vector2 offset = p_start - p_center;
	float c = offset.length_squared() - p_radius * p_radius;
	if (c <= 0.0f) {
		r_fraction = 0.0f;
		return true;
	}

	float a = segment.length_squared();
	if (a <= 0.000001f) {
		return false;
	}
	float b = 2.0f * offset.dot(segment);
	float discriminant = b * b - 4.0f * a * c;
	if (discriminant < 0.0f) {
		return false;
	}

	float fraction = (-b - std::sqrt(discriminant)) / (2.0f * a);
	if (fraction < 0.0f || fraction > 1.0f) {
		return false;
	}
	r_fraction = fraction;
	return true;
}

bool segment_rect_fraction(const Vector2 &p_start, const Vector2 &p_end,
		const Rect2 &p_rect, float p_expansion, float &r_fraction) {
	Vector2 lower = p_rect.position - Vector2(p_expansion, p_expansion);
	Vector2 upper = p_rect.position + p_rect.size + Vector2(p_expansion, p_expansion);
	Vector2 segment = p_end - p_start;
	float minimum_fraction = 0.0f;
	float maximum_fraction = 1.0f;

	auto clip_axis = [&](float p_origin, float p_delta, float p_minimum, float p_maximum) {
		if (std::abs(p_delta) <= 0.000001f) {
			return p_origin >= p_minimum && p_origin <= p_maximum;
		}
		float first = (p_minimum - p_origin) / p_delta;
		float second = (p_maximum - p_origin) / p_delta;
		if (first > second) {
			std::swap(first, second);
		}
		minimum_fraction = std::max(minimum_fraction, first);
		maximum_fraction = std::min(maximum_fraction, second);
		return minimum_fraction <= maximum_fraction;
	};

	if (!clip_axis(p_start.x, segment.x, lower.x, upper.x) ||
			!clip_axis(p_start.y, segment.y, lower.y, upper.y)) {
		return false;
	}
	r_fraction = minimum_fraction;
	return true;
}
} // namespace

void PhysicsTestChamber::_bind_methods() {
	ClassDB::bind_method(D_METHOD("reset_chamber"), &PhysicsTestChamber::reset_chamber);
	ClassDB::bind_method(D_METHOD("fire_at", "target"), &PhysicsTestChamber::fire_at);
	ClassDB::bind_method(D_METHOD("is_platformer_course"), &PhysicsTestChamber::is_platformer_course);
	ClassDB::bind_method(D_METHOD("set_platformer_course", "enabled"), &PhysicsTestChamber::set_platformer_course);
	ClassDB::bind_method(D_METHOD("get_course_state"), &PhysicsTestChamber::get_course_state);
	ClassDB::bind_method(D_METHOD("reload_course_tuning"), &PhysicsTestChamber::reload_course_tuning);
	ClassDB::bind_method(D_METHOD("start_course_capture"), &PhysicsTestChamber::start_course_capture);
	ClassDB::bind_method(D_METHOD("stop_course_capture"), &PhysicsTestChamber::stop_course_capture);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "platformer_course"), "set_platformer_course", "is_platformer_course");
}

void PhysicsTestChamber::_notification(int p_what) {
	if (p_what == NOTIFICATION_READY) {
		set_physics_process(true);
		set_texture_filter(CanvasItem::TEXTURE_FILTER_NEAREST);
		if (!platformer_course) {
			load_milky_textures();
		}
		reset_chamber();
	} else if (p_what == NOTIFICATION_EXIT_TREE && course_capture.is_valid()) {
		stop_course_capture();
	}
}

void PhysicsTestChamber::_draw() {
	if (platformer_course) {
		draw_course();
		return;
	}

	draw_rect(Rect2(Vector2(-100.0f, -100.0f), Vector2(1500.0f, 900.0f)), Color(0.055f, 0.075f, 0.105f));

	for (int x = 0; x < 1280; x += 48) {
		draw_line(Vector2(static_cast<float>(x), 0.0f), Vector2(static_cast<float>(x), 720.0f), Color(0.09f, 0.13f, 0.18f), 1.0f);
	}
	for (int y = 0; y < 720; y += 48) {
		draw_line(Vector2(0.0f, static_cast<float>(y)), Vector2(1280.0f, static_cast<float>(y)), Color(0.09f, 0.13f, 0.18f), 1.0f);
	}

	for (const Rect2 &platform : platforms) {
		draw_rect(platform, Color(0.19f, 0.27f, 0.34f));
		draw_rect(platform, Color(0.35f, 0.44f, 0.52f), false, 2.0f);
	}

	if (milky_visual_loaded && particles.size() >= PARTICLE_COUNT) {
		draw_milky_character();
	} else {
		for (const DistanceConstraint &constraint : constraints) {
			draw_line(
					particles[constraint.first].position,
					particles[constraint.second].position,
					Color(0.66f, 0.73f, 0.79f, 0.8f),
					3.0f);
		}
		for (size_t index = 0; index < std::min(particles.size(), static_cast<size_t>(PARTICLE_COUNT)); ++index) {
			const Particle &particle = particles[index];
			draw_circle(particle.position, particle.radius, particle.color);
			draw_arc(particle.position, particle.radius, 0.0f, static_cast<float>(Math_TAU), 20,
					Color(0.07f, 0.09f, 0.12f), 1.5f);
		}
	}

	if (hitbox_overlay_visible) {
		for (size_t index = 0; index < std::min(particles.size(), static_cast<size_t>(PARTICLE_COUNT)); ++index) {
			const Particle &particle = particles[index];
			draw_circle(particle.position, particle.radius, Color(1.0f, 0.68f, 0.2f, 0.12f));
			draw_arc(particle.position, particle.radius, 0.0f, static_cast<float>(Math_TAU), 24,
					Color(1.0f, 0.78f, 0.38f, 0.9f), 1.4f);
		}
	}
	for (size_t index = PARTICLE_COUNT; index < particles.size(); ++index) {
		const Particle &particle = particles[index];
		draw_circle(particle.position, particle.radius, particle.color);
		draw_arc(particle.position, particle.radius, 0.0f, static_cast<float>(Math_TAU), 24,
				Color(0.07f, 0.09f, 0.12f), 1.5f);
	}

	if (!training_target.broken && training_target.particle_index < particles.size()) {
		const Particle &target = particles[training_target.particle_index];
		float health_ratio = std::clamp(training_target.health / 100.0f, 0.0f, 1.0f);
		Vector2 bar_position = target.position + Vector2(-24.0f, -target.radius - 14.0f);
		draw_rect(Rect2(bar_position, Vector2(48.0f, 6.0f)), Color(0.12f, 0.14f, 0.17f));
		draw_rect(Rect2(bar_position, Vector2(48.0f * health_ratio, 6.0f)),
				Color(0.35f + (1.0f - health_ratio) * 0.45f, 0.78f * health_ratio, 0.34f));
	}

	if (particles.size() >= PARTICLE_COUNT) {
		Vector2 hand = particles[RIGHT_LOWER_ARM].position;
		Vector2 aim = get_local_mouse_position() - hand;
		if (aim.length_squared() > 0.0001f) {
			aim = aim.normalized();
			Vector2 muzzle = hand + aim * 16.0f;
			draw_line(hand, muzzle + aim * 20.0f, Color(0.12f, 0.14f, 0.17f), 8.0f);
			draw_line(hand, muzzle + aim * 20.0f, Color(0.76f, 0.81f, 0.86f), 3.0f);
		}
	}

	for (const Projectile &projectile : projectiles) {
		draw_circle(projectile.position, projectile.radius, Color(1.0f, 0.82f, 0.38f));
	}

	Vector2 aim_position = get_local_mouse_position();
	draw_arc(aim_position, 8.0f, 0.0f, static_cast<float>(Math_TAU), 20,
			Color(0.93f, 0.9f, 0.62f), 1.5f);
}

void PhysicsTestChamber::_physics_process(double p_delta) {
	float delta = static_cast<float>(p_delta);
	if (delta <= 0.0f) {
		return;
	}

	fixed_step = delta;
	if (platformer_course) {
		update_course(delta);
		queue_redraw();
		return;
	}

	shot_cooldown_remaining = std::max(0.0f, shot_cooldown_remaining - delta);
	apply_controls(delta);
	step_simulation(delta);
	update_projectiles(delta);
	update_status();
	queue_redraw();
}

void PhysicsTestChamber::_unhandled_input(const Ref<InputEvent> &p_event) {
	Ref<InputEventKey> key_event = p_event;
	if (platformer_course) {
		if (key_event.is_valid() && key_event->is_pressed() && !key_event->is_echo()) {
			const Key key = key_event->get_physical_keycode();
			if (key >= KEY_1 && key <= KEY_9) {
				course_weapon = key - KEY_1;
				return;
			}
			switch (key) {
				case KEY_R:
					reset_chamber();
					break;
				case KEY_H:
					course_debug = !course_debug;
					break;
				case KEY_T:
					reload_course_tuning();
					break;
				case KEY_P:
					if (course_capture.is_valid()) {
						stop_course_capture();
					} else {
						start_course_capture();
					}
					break;
				case KEY_W:
				case KEY_UP:
				case KEY_SPACE:
					course_jump_buffer = 0.10f;
					break;
				default:
					break;
			}
		}
		Ref<InputEventMouseButton> mouse_event = p_event;
		if (mouse_event.is_valid() && mouse_event->is_pressed()) {
			if (mouse_event->get_button_index() == MOUSE_BUTTON_LEFT) {
				course_trigger_pressed = true;
			} else if (mouse_event->get_button_index() == MOUSE_BUTTON_WHEEL_UP) {
				course_weapon = (course_weapon + 1) % COURSE_WEAPON_COUNT;
			} else if (mouse_event->get_button_index() == MOUSE_BUTTON_WHEEL_DOWN) {
				course_weapon = (course_weapon + COURSE_WEAPON_COUNT - 1) % COURSE_WEAPON_COUNT;
			}
		}
		return;
	}

	if (key_event.is_valid() && key_event->is_pressed() && !key_event->is_echo()) {
		switch (key_event->get_keycode()) {
			case KEY_R:
				reset_chamber();
				break;
			case KEY_H:
				hitbox_overlay_visible = !hitbox_overlay_visible;
				break;
			case KEY_X:
				ragdoll_mode = !ragdoll_mode;
				break;
			case KEY_C:
				crouched = !crouched;
				break;
			case KEY_SPACE:
				if (grounded && !ragdoll_mode) {
					float jump_velocity = JUMP_INITIAL_SPEED * REFERENCE_WORLD_SCALE * REFERENCE_TICK_RATE;
					for (size_t index = 0; index < PARTICLE_COUNT; ++index) {
						set_particle_displacement(index,
								particles[index].position - particles[index].previous_position +
								Vector2(0.0f, -jump_velocity * fixed_step));
					}
					grounded = false;
				}
				break;
			default:
				break;
		}
		return;
	}

	Ref<InputEventMouseButton> mouse_event = p_event;
	if (!mouse_event.is_valid()) {
		return;
	}

	Viewport *viewport = get_viewport();
	if (viewport == nullptr) {
		return;
	}

	Vector2 mouse_position(mouse_event->get_position().x, mouse_event->get_position().y);
	if (mouse_event->get_button_index() == MOUSE_BUTTON_LEFT) {
		if (mouse_event->is_pressed()) {
			fire_at(mouse_position);
		}
	} else if (mouse_event->get_button_index() == MOUSE_BUTTON_MIDDLE) {
		if (mouse_event->is_pressed()) {
			float closest_distance = 42.0f;
			dragged_particle = -1;
			for (size_t index = 0; index < particles.size(); ++index) {
				float distance = particles[index].position.distance_to(mouse_position);
				if (distance < closest_distance) {
					closest_distance = distance;
					dragged_particle = static_cast<int>(index);
				}
			}
		} else {
			dragged_particle = -1;
		}
	} else if (mouse_event->is_pressed() && mouse_event->get_button_index() == MOUSE_BUTTON_RIGHT) {
		spawn_impact(mouse_position, 190.0f, 420.0f);
	}
}

void PhysicsTestChamber::load_milky_textures() {
	static const std::array<String, MILKY_TEXTURE_COUNT> texture_paths = {
		"res://assets/milky/milkyheadback.png",
		"res://assets/milky/milkyeyeopen.png",
		"res://assets/milky/milkytorso.png",
		"res://assets/milky/milkydowntorso.png",
		"res://assets/milky/milkyuparm.png",
		"res://assets/milky/mildownarm.png",
		"res://assets/milky/milkyhandf.png",
		"res://assets/milky/milkyhandb.png",
		"res://assets/milky/milkythigh.png",
		"res://assets/milky/milkycrus.png",
		"res://assets/milky/milkyfoot.png",
		"res://assets/milky/milkytail.png",
	};

	milky_visual_loaded = true;
	for (size_t index = 0; index < texture_paths.size(); ++index) {
		milky_textures[index] = ResourceLoader::get_singleton()->load(texture_paths[index], "Texture2D");
		if (milky_textures[index].is_null()) {
			milky_visual_loaded = false;
			UtilityFunctions::push_error(String("Could not load Milky texture: ") + texture_paths[index]);
		}
	}
}

void PhysicsTestChamber::draw_milky_centered_sprite(MilkyTextureIndex p_texture,
		const Vector2 &p_center, float p_rotation, const Color &p_modulate) {
	const Ref<Texture2D> &texture = milky_textures[p_texture];
	if (texture.is_null()) {
		return;
	}

	float texture_width = static_cast<float>(texture->get_width());
	float texture_height = static_cast<float>(texture->get_height());
	draw_set_transform(p_center, p_rotation,
			Vector2(MILKY_SPRITE_SCALE, MILKY_SPRITE_SCALE));
	draw_texture(texture, Vector2(-texture_width * 0.5f, -texture_height * 0.5f), p_modulate);
	draw_set_transform(Vector2(), 0.0f, Vector2(1.0f, 1.0f));
}

void PhysicsTestChamber::draw_milky_bone_sprite(MilkyTextureIndex p_texture,
		const Vector2 &p_center, const Vector2 &p_axis, const Color &p_modulate,
		float p_rotation_offset) {
	const Ref<Texture2D> &texture = milky_textures[p_texture];
	if (texture.is_null() || p_axis.length_squared() <= 0.000001f) {
		return;
	}

	float texture_width = static_cast<float>(texture->get_width());
	float texture_height = static_cast<float>(texture->get_height());
	float rotation = p_axis.angle() - static_cast<float>(Math_PI * 0.5) + p_rotation_offset;
	draw_set_transform(p_center, rotation, Vector2(MILKY_SPRITE_SCALE, MILKY_SPRITE_SCALE));
	draw_texture(texture, Vector2(-texture_width * 0.5f, -texture_height * 0.5f), p_modulate);
	draw_set_transform(Vector2(), 0.0f, Vector2(1.0f, 1.0f));
}

void PhysicsTestChamber::draw_milky_character() {
	const Particle &head = particles[HEAD];
	const Particle &torso = particles[TORSO];
	const Particle &pelvis = particles[PELVIS];
	const Particle &left_upper_arm = particles[LEFT_UPPER_ARM];
	const Particle &left_lower_arm = particles[LEFT_LOWER_ARM];
	const Particle &right_upper_arm = particles[RIGHT_UPPER_ARM];
	const Particle &right_lower_arm = particles[RIGHT_LOWER_ARM];
	const Particle &left_upper_leg = particles[LEFT_UPPER_LEG];
	const Particle &left_lower_leg = particles[LEFT_LOWER_LEG];
	const Particle &right_upper_leg = particles[RIGHT_UPPER_LEG];
	const Particle &right_lower_leg = particles[RIGHT_LOWER_LEG];
	const Color head_tint(0.877f, 0.877f, 0.877f, 1.0f);
	const Color torso_tint(0.877f, 0.877f, 0.877f, 1.0f);
	const Color back_arm_tint(0.755f, 0.755f, 0.755f, 1.0f);
	const Color back_leg_tint(0.717f, 0.717f, 0.717f, 1.0f);
	const Color front_tint(1.0f, 1.0f, 1.0f, 1.0f);
	const Color front_leg_tint(0.877f, 0.877f, 0.877f, 1.0f);
	const Vector2 body_axis = pelvis.position - torso.position;
	if (body_axis.length_squared() <= 0.000001f) {
		return;
	}
	const Vector2 body_down = body_axis.normalized();
	const Vector2 body_right(body_down.y, -body_down.x);
	const float body_rotation = body_axis.angle() - static_cast<float>(Math_PI * 0.5);
	const float unity_unit_pixels = MILKY_PREFAB_UNITY_UNIT_PIXELS;
	const float tail_rotation_offset = static_cast<float>(Math_PI) * 23.577244f / 180.0f;
	const float foot_rotation_offset = static_cast<float>(Math_PI) / 6.0f;

	const auto prefab_position = [unity_unit_pixels](float p_x, float p_y) {
		return Vector2(p_x * unity_unit_pixels, -p_y * unity_unit_pixels);
	};
	const auto follow_particle = [&](const Particle &p_particle, const Vector2 &p_rest_position,
										 const Vector2 &p_prefab_position) {
		return p_particle.position + body_right * (p_prefab_position.x - p_rest_position.x) +
				body_down * (p_prefab_position.y - p_rest_position.y);
	};

	const Vector2 left_arm_up = follow_particle(left_upper_arm, Vector2(-4.0f, -15.0f),
			prefab_position(-0.118f, 0.7008f));
	const Vector2 left_arm_down = follow_particle(left_lower_arm, Vector2(-4.0f, 15.0f),
			prefab_position(-0.118f, -0.2984f));
	const Vector2 left_hand = follow_particle(left_lower_arm, Vector2(-4.0f, 15.0f),
			prefab_position(-0.118f, -0.992f));
	const Vector2 right_arm_up = follow_particle(right_upper_arm, Vector2(4.0f, -15.0f),
			prefab_position(-0.118f, 0.7008f));
	const Vector2 right_arm_down = follow_particle(right_lower_arm, Vector2(4.0f, 15.0f),
			prefab_position(-0.118f, -0.2984f));
	const Vector2 right_hand = follow_particle(right_lower_arm, Vector2(4.0f, 15.0f),
			prefab_position(-0.118f, -0.992f));
	const Vector2 left_thigh = follow_particle(left_upper_leg, Vector2(-9.0f, 28.0f),
			prefab_position(-0.119f, -0.4504f));
	const Vector2 left_crus = follow_particle(left_lower_leg, Vector2(-10.0f, 56.0f),
			prefab_position(-0.005f, -1.2008f));
	const Vector2 left_foot = follow_particle(left_lower_leg, Vector2(-10.0f, 56.0f),
			prefab_position(0.157f, -1.932f));
	const Vector2 right_thigh = follow_particle(right_upper_leg, Vector2(9.0f, 28.0f),
			prefab_position(-0.119f, -0.4504f));
	const Vector2 right_crus = follow_particle(right_lower_leg, Vector2(10.0f, 56.0f),
			prefab_position(-0.005f, -1.2008f));
	const Vector2 right_foot = follow_particle(right_lower_leg, Vector2(10.0f, 56.0f),
			prefab_position(0.157f, -1.932f));
	const Vector2 left_arm_axis = left_lower_arm.position - left_upper_arm.position;
	const Vector2 right_arm_axis = right_lower_arm.position - right_upper_arm.position;
	const Vector2 left_leg_axis = left_lower_leg.position - left_upper_leg.position;
	const Vector2 right_leg_axis = right_lower_leg.position - right_upper_leg.position;

	draw_milky_bone_sprite(MILKY_DOWN_ARM, left_arm_down, left_arm_axis, back_arm_tint);
	draw_milky_bone_sprite(MILKY_UP_ARM, left_arm_up, left_upper_arm.position - torso.position,
			back_arm_tint);
	draw_milky_bone_sprite(MILKY_HAND_BACK, left_hand, left_arm_axis, back_arm_tint);
	draw_milky_bone_sprite(MILKY_FOOT, left_foot, left_leg_axis, back_leg_tint, foot_rotation_offset);
	draw_milky_bone_sprite(MILKY_CRUS, left_crus, left_leg_axis, back_leg_tint);
	draw_milky_bone_sprite(MILKY_THIGH, left_thigh, left_upper_leg.position - pelvis.position,
			back_leg_tint);

	draw_milky_bone_sprite(MILKY_TAIL, pelvis.position + body_down * 4.59f, body_axis, front_tint,
			tail_rotation_offset);
	draw_milky_bone_sprite(MILKY_DOWN_TORSO, torso.position + body_axis * 0.81818f,
			body_axis, torso_tint);
	draw_milky_bone_sprite(MILKY_UP_TORSO, torso.position + body_axis * 0.09091f,
			body_axis, torso_tint);
	draw_milky_centered_sprite(MILKY_HEAD, head.position, body_rotation, head_tint);
	draw_milky_centered_sprite(MILKY_EYES, head.position, body_rotation, front_tint);

	draw_milky_bone_sprite(MILKY_FOOT, right_foot, right_leg_axis, front_leg_tint, foot_rotation_offset);
	draw_milky_bone_sprite(MILKY_CRUS, right_crus, right_leg_axis, front_leg_tint);
	draw_milky_bone_sprite(MILKY_THIGH, right_thigh, right_upper_leg.position - pelvis.position,
			front_leg_tint);
	draw_milky_bone_sprite(MILKY_UP_ARM, right_arm_up, right_upper_arm.position - torso.position,
			front_tint);
	draw_milky_bone_sprite(MILKY_DOWN_ARM, right_arm_down, right_arm_axis, front_tint);
	draw_milky_bone_sprite(MILKY_HAND_FRONT, right_hand, right_arm_axis, front_tint);
}

void PhysicsTestChamber::reset_chamber() {
	if (platformer_course) {
		setup_course();
		return;
	}

	particles.clear();
	constraints.clear();
	platforms.clear();
	projectiles.clear();
	gravity = Vector2(0.0f, REFERENCE_GRAVITY * REFERENCE_WORLD_SCALE *
			REFERENCE_TICK_RATE * REFERENCE_TICK_RATE);
	dragged_particle = -1;
	shot_cooldown_remaining = 0.0f;
	ragdoll_mode = false;
	crouched = false;
	grounded = false;
	gait_time = 0.0f;
	support_height = 650.0f;
	training_target.health = 100.0f;
	training_target.broken = false;

	add_platform(Rect2(Vector2(0.0f, 650.0f), Vector2(1280.0f, 70.0f)));
	add_platform(Rect2(Vector2(885.0f, 515.0f), Vector2(270.0f, 22.0f)));
	create_character(Vector2(510.0f, 470.0f));
	add_particle(Vector2(1020.0f, 490.0f), 22.0f, 4.0f, Color(0.9f, 0.55f, 0.24f));
	training_target.particle_index = particles.size() - 1;

	if (status_label != nullptr) {
		status_label->queue_free();
	}
	CanvasLayer *hud = memnew(CanvasLayer);
	hud->set_name("HUD");
	add_child(hud);
	status_label = memnew(Label);
	status_label->set_name("Instructions");
	status_label->set_position(Vector2(18.0f, 16.0f));
	status_label->add_theme_color_override("font_color", Color(0.91f, 0.94f, 0.98f));
	status_label->add_theme_font_size_override("font_size", 16);
	hud->add_child(status_label);
	update_status();
	queue_redraw();
}

void PhysicsTestChamber::add_platform(const Rect2 &p_rect) {
	platforms.push_back(p_rect);
}

void PhysicsTestChamber::add_particle(const Vector2 &p_position, float p_radius, float p_mass, const Color &p_color) {
	Particle particle;
	particle.position = p_position;
	particle.previous_position = p_position;
	particle.frame_start_position = p_position;
	particle.radius = p_radius;
	particle.inverse_mass = p_mass > 0.0f ? 1.0f / p_mass : 0.0f;
	particle.color = p_color;
	particles.push_back(particle);
}

void PhysicsTestChamber::connect_particles(size_t p_first, size_t p_second, float p_stiffness) {
	DistanceConstraint constraint;
	constraint.first = p_first;
	constraint.second = p_second;
	constraint.rest_length = particles[p_first].position.distance_to(particles[p_second].position);
	constraint.stiffness = p_stiffness;
	constraints.push_back(constraint);
}

void PhysicsTestChamber::create_character(const Vector2 &p_origin) {
	const Color body_color(0.72f, 0.38f, 0.34f);
	const Color leg_color(0.36f, 0.31f, 0.48f);
	const Color skin_color(0.84f, 0.68f, 0.53f);

	add_particle(p_origin + Vector2(0.0f, -60.0f), 11.0f, 0.7f, skin_color);
	add_particle(p_origin + Vector2(0.0f, -33.0f), 14.0f, 1.2f, body_color);
	add_particle(p_origin, 12.0f, 1.0f, body_color);
	add_particle(p_origin + Vector2(-4.0f, -15.0f), 8.0f, 0.6f, body_color);
	add_particle(p_origin + Vector2(-4.0f, 15.0f), 7.0f, 0.45f, skin_color);
	add_particle(p_origin + Vector2(4.0f, -15.0f), 8.0f, 0.6f, body_color);
	add_particle(p_origin + Vector2(4.0f, 15.0f), 7.0f, 0.45f, skin_color);
	add_particle(p_origin + Vector2(-9.0f, 28.0f), 9.0f, 0.8f, leg_color);
	add_particle(p_origin + Vector2(-10.0f, 56.0f), 8.0f, 0.65f, leg_color);
	add_particle(p_origin + Vector2(9.0f, 28.0f), 9.0f, 0.8f, leg_color);
	add_particle(p_origin + Vector2(10.0f, 56.0f), 8.0f, 0.65f, leg_color);

	connect_skeleton();
	connect_particles(HEAD, LEFT_UPPER_ARM, 0.25f);
	connect_particles(HEAD, RIGHT_UPPER_ARM, 0.25f);
	connect_particles(LEFT_UPPER_ARM, PELVIS, 0.15f);
	connect_particles(RIGHT_UPPER_ARM, PELVIS, 0.15f);
}

void PhysicsTestChamber::connect_skeleton() {
	connect_particles(HEAD, TORSO);
	connect_particles(TORSO, PELVIS);
	connect_particles(TORSO, LEFT_UPPER_ARM);
	connect_particles(LEFT_UPPER_ARM, LEFT_LOWER_ARM);
	connect_particles(TORSO, RIGHT_UPPER_ARM);
	connect_particles(RIGHT_UPPER_ARM, RIGHT_LOWER_ARM);
	connect_particles(PELVIS, LEFT_UPPER_LEG);
	connect_particles(LEFT_UPPER_LEG, LEFT_LOWER_LEG);
	connect_particles(PELVIS, RIGHT_UPPER_LEG);
	connect_particles(RIGHT_UPPER_LEG, RIGHT_LOWER_LEG);

}

void PhysicsTestChamber::apply_controls(float p_delta) {
	if (particles.size() < PARTICLE_COUNT || ragdoll_mode) {
		return;
	}

	Input *input = Input::get_singleton();
	float direction = 0.0f;
	if (input->is_physical_key_pressed(KEY_A)) {
		direction -= 1.0f;
	}
	if (input->is_physical_key_pressed(KEY_D)) {
		direction += 1.0f;
	}

	if (direction != 0.0f) {
		gait_time += direction * p_delta * 8.25f;
	}

	Particle &pelvis = particles[PELVIS];
	Vector2 pelvis_displacement = pelvis.position - pelvis.previous_position;
	float reference_delta = p_delta * REFERENCE_TICK_RATE;
	float maximum_displacement = MAX_REFERENCE_SPEED * REFERENCE_WORLD_SCALE * reference_delta;
	if (direction != 0.0f) {
		float reference_speed = pelvis_displacement.x /
				(REFERENCE_WORLD_SCALE * reference_delta);
		float reference_acceleration = grounded ? GROUND_MOVE_ACCELERATION : AIR_MOVE_ACCELERATION;
		if (grounded || direction * reference_speed < 3.0f) {
			pelvis_displacement.x += direction * reference_acceleration *
					REFERENCE_WORLD_SCALE * reference_delta * reference_delta;
		}
	} else {
		pelvis_displacement.x *= std::pow(0.98f, reference_delta);
	}
	pelvis_displacement.x = std::clamp(pelvis_displacement.x, -maximum_displacement, maximum_displacement);
	set_particle_displacement(PELVIS, pelvis_displacement);

	if (grounded) {
		float target_height = support_height - (crouched ? 48.0f : 56.0f);
		float correction = std::clamp((target_height - pelvis.position.y) * 0.15f, -4.0f, 4.0f);
		pelvis.position.y += correction;
		pelvis.previous_position.y += correction;
	}

	std::array<Vector2, PARTICLE_COUNT> pose_offsets = crouched
			? std::array<Vector2, PARTICLE_COUNT>{
					Vector2(0.0f, -44.0f), Vector2(0.0f, -18.0f), Vector2(0.0f, 0.0f),
					Vector2(-20.0f, -18.0f), Vector2(-37.0f, 0.0f), Vector2(20.0f, -18.0f),
					Vector2(37.0f, 0.0f), Vector2(-9.0f, 15.0f), Vector2(-20.0f, 40.0f),
					Vector2(9.0f, 15.0f), Vector2(20.0f, 40.0f)}
			: std::array<Vector2, PARTICLE_COUNT>{
					Vector2(0.0f, -60.0f), Vector2(0.0f, -33.0f), Vector2(0.0f, 0.0f),
					Vector2(-4.0f, -15.0f), Vector2(-4.0f, 15.0f), Vector2(4.0f, -15.0f),
					Vector2(4.0f, 15.0f), Vector2(-9.0f, 20.0f), Vector2(-10.0f, 48.0f),
					Vector2(9.0f, 20.0f), Vector2(10.0f, 48.0f)};
	float leg_swing = direction != 0.0f ? std::sin(gait_time) * 13.0f * REFERENCE_WORLD_SCALE : 0.0f;
	float step_lift = direction != 0.0f ? std::cos(gait_time) * 5.0f * 2.0f *
			1.1f * REFERENCE_WORLD_SCALE : 0.0f;
	pose_offsets[LEFT_UPPER_LEG].x += leg_swing;
	pose_offsets[LEFT_LOWER_LEG].x += leg_swing;
	pose_offsets[RIGHT_UPPER_LEG].x -= leg_swing;
	pose_offsets[RIGHT_LOWER_LEG].x -= leg_swing;
	pose_offsets[LEFT_LOWER_LEG].y += step_lift;
	pose_offsets[RIGHT_LOWER_LEG].y -= step_lift;
	for (size_t index = 0; index < PARTICLE_COUNT; ++index) {
		if (index == PELVIS) {
			continue;
		}
		Particle &particle = particles[index];
		Vector2 displacement = particle.position - particle.previous_position;
		Vector2 pose_error = particles[PELVIS].position + pose_offsets[index] - particle.position;
		displacement += pose_error * (150.0f * p_delta * p_delta) - displacement * (12.0f * p_delta);
		set_particle_displacement(index, displacement);
	}
}

void PhysicsTestChamber::step_simulation(float p_delta) {
	integrate_particles(p_delta);
	for (int iteration = 0; iteration < CONSTRAINT_ITERATIONS; ++iteration) {
		solve_constraints();
		if (!platformer_course) {
			solve_particle_collisions();
		}
		solve_platform_collisions();
	}
}

void PhysicsTestChamber::fire_at(const Vector2 &p_target) {
	if (platformer_course) {
		fire_course_weapon(p_target);
		return;
	}

	if (particles.size() < PARTICLE_COUNT || shot_cooldown_remaining > 0.0f) {
		return;
	}

	Vector2 hand = particles[RIGHT_LOWER_ARM].position;
	Vector2 direction = p_target - hand;
	if (direction.length_squared() <= 0.0001f) {
		direction = Vector2(1.0f, 0.0f);
	} else {
		direction = direction.normalized();
	}

	Projectile projectile;
	projectile.position = hand + direction * 24.0f;
	projectile.velocity = direction * PROJECTILE_SPEED;
	projectiles.push_back(projectile);
	shot_cooldown_remaining = PROJECTILE_COOLDOWN;
}

void PhysicsTestChamber::update_projectiles(float p_delta) {
	for (auto projectile = projectiles.begin(); projectile != projectiles.end();) {
		projectile->lifetime -= p_delta;
		if (projectile->lifetime <= 0.0f) {
			projectile = projectiles.erase(projectile);
			continue;
		}

		Vector2 start = projectile->position;
		Vector2 end = start + (projectile->beam ? projectile->velocity.normalized() * 1800.0f : projectile->velocity * p_delta);
		float closest_fraction = 1.0f;
		int hit_particle = -1;
		bool hit_solid = false;

		for (const Rect2 &platform : platforms) {
			float fraction = 0.0f;
			if (segment_rect_fraction(start, end, platform, projectile->radius, fraction) &&
					fraction < closest_fraction) {
				closest_fraction = fraction;
				hit_particle = -1;
				hit_solid = true;
			}
		}

		for (size_t index = PARTICLE_COUNT; index < particles.size(); ++index) {
			const Particle &particle = particles[index];
			if (index != training_target.particle_index ||
					particle.inverse_mass <= 0.0f || particle.radius <= 0.0f) {
				continue;
			}
			float fraction = 0.0f;
			if (segment_circle_fraction(start, end, particle.position,
						projectile->radius + particle.radius, fraction) &&
					fraction < closest_fraction) {
				closest_fraction = fraction;
				hit_particle = static_cast<int>(index);
				hit_solid = false;
			}
		}

		const bool hit = hit_particle >= 0 || hit_solid;
		const Vector2 contact = start.lerp(end, closest_fraction);
		if (platformer_course && (hit || projectile->beam)) {
			course_shot_effects.push_back({
				projectile->beam ? start : contact, contact, projectile->color,
				std::max(projectile->radius * 3.0f, projectile->blast_radius), projectile->beam ? 0.16f : 0.23f,
			});
			if (hit) {
				++course_impacts;
			}
		}

		if (hit && !training_target.broken && training_target.particle_index < particles.size()) {
			const size_t target_index = training_target.particle_index;
			Particle &target = particles[target_index];
			Vector2 impact_direction = projectile->velocity.normalized();
			float damage_scale = hit_particle >= 0 ? 1.0f : 0.0f;
			if (hit_solid && projectile->blast_radius > 0.0f) {
				const Vector2 offset = target.position - contact;
				const float distance = offset.length();
				const bool covered = std::any_of(platforms.begin(), platforms.end(), [&](const Rect2 &p_platform) {
					float fraction = 0.0f;
					return segment_rect_fraction(contact, target.position, p_platform, 0.0f, fraction) && fraction < 1.0f;
				});
				if (!covered && distance > 0.001f && distance < projectile->blast_radius) {
					damage_scale = 1.0f - distance / projectile->blast_radius;
					impact_direction = offset / distance;
				}
			}
			if (damage_scale > 0.0f) {
				training_target.health = std::max(0.0f, training_target.health - projectile->damage * damage_scale);
				const Vector2 displacement = target.position - target.previous_position +
						impact_direction * (projectile->impact * damage_scale * target.inverse_mass * p_delta);
				set_particle_displacement(target_index, displacement);
				if (training_target.health <= 0.0f) {
					training_target.broken = true;
					target.inverse_mass = 0.0f;
					target.radius = 0.0f;
				}
			}
		}

		if (hit || projectile->beam) {
			projectile = projectiles.erase(projectile);
			continue;
		}

		projectile->position = end;
		++projectile;
	}
}

void PhysicsTestChamber::integrate_particles(float p_delta, size_t p_first) {
	if (p_first == 0) {
		grounded = false;
	}
	for (size_t index = p_first; index < particles.size(); ++index) {
		Particle &particle = particles[index];
		if (particle.inverse_mass == 0.0f) {
			continue;
		}
		if (static_cast<int>(index) == dragged_particle) {
			Viewport *viewport = get_viewport();
			if (viewport != nullptr) {
				Vector2 target(viewport->get_mouse_position().x, viewport->get_mouse_position().y);
				particle.position = target;
				particle.previous_position = target;
				particle.frame_start_position = target;
			}
			continue;
		}

		particle.frame_start_position = particle.position;
		Vector2 displacement = (particle.position - particle.previous_position) * 0.995f;
		particle.previous_position = particle.position;
		particle.position += displacement + gravity * (p_delta * p_delta);
	}
}

void PhysicsTestChamber::solve_constraints() {
	for (const DistanceConstraint &constraint : constraints) {
		Particle &first = particles[constraint.first];
		Particle &second = particles[constraint.second];
		Vector2 delta = second.position - first.position;
		float distance = delta.length();
		float inverse_mass_sum = first.inverse_mass + second.inverse_mass;
		if (distance <= 0.0001f || inverse_mass_sum <= 0.0f) {
			continue;
		}

		float correction_scale = ((distance - constraint.rest_length) / distance) *
				constraint.stiffness;
		Vector2 correction = delta * correction_scale;
		Vector2 first_correction = correction * (first.inverse_mass / inverse_mass_sum);
		Vector2 second_correction = correction * (second.inverse_mass / inverse_mass_sum);
		first.position += first_correction;
		second.position -= second_correction;
		if (!platformer_course) {
			first.previous_position += first_correction;
			second.previous_position -= second_correction;
		}
	}
}

void PhysicsTestChamber::solve_particle_collisions() {
	std::unordered_map<int64_t, std::vector<size_t>> grid;
	grid.reserve(particles.size() * 2);
	for (size_t index = 0; index < particles.size(); ++index) {
		const Vector2 &position = particles[index].position;
		int cell_x = static_cast<int>(std::floor(position.x / COLLISION_CELL_SIZE));
		int cell_y = static_cast<int>(std::floor(position.y / COLLISION_CELL_SIZE));
		grid[cell_key(cell_x, cell_y)].push_back(index);
	}

	for (size_t first_index = 0; first_index < particles.size(); ++first_index) {
		Particle &first = particles[first_index];
		int cell_x = static_cast<int>(std::floor(first.position.x / COLLISION_CELL_SIZE));
		int cell_y = static_cast<int>(std::floor(first.position.y / COLLISION_CELL_SIZE));

		for (int offset_y = -1; offset_y <= 1; ++offset_y) {
			for (int offset_x = -1; offset_x <= 1; ++offset_x) {
				auto found = grid.find(cell_key(cell_x + offset_x, cell_y + offset_y));
				if (found == grid.end()) {
					continue;
				}
				for (size_t second_index : found->second) {
					if (second_index <= first_index || is_connected(first_index, second_index)) {
						continue;
					}
					Particle &second = particles[second_index];
					Vector2 delta = second.position - first.position;
					float distance = delta.length();
					float minimum_distance = first.radius + second.radius;
					float inverse_mass_sum = first.inverse_mass + second.inverse_mass;
					if (distance >= minimum_distance || inverse_mass_sum <= 0.0f) {
						continue;
					}

					Vector2 normal = distance > 0.0001f ? delta / distance : Vector2(1.0f, 0.0f);
					Vector2 correction = normal * (minimum_distance - distance);
					Vector2 first_correction = correction * (first.inverse_mass / inverse_mass_sum);
					Vector2 second_correction = correction * (second.inverse_mass / inverse_mass_sum);
					first.position -= first_correction;
					first.previous_position -= first_correction;
					second.position += second_correction;
					second.previous_position += second_correction;
				}
			}
		}
	}
}

void PhysicsTestChamber::solve_platform_collisions(size_t p_first) {
	for (size_t index = p_first; index < particles.size(); ++index) {
		Particle &particle = particles[index];
		if (particle.inverse_mass == 0.0f) {
			continue;
		}
		for (const Rect2 &platform : platforms) {
			float left = platform.position.x;
			float right = platform.position.x + platform.size.x;
			float top = platform.position.y;
			float bottom = platform.position.y + platform.size.y;
			bool crossed_top = particle.frame_start_position.y + particle.radius <= top &&
					particle.position.y + particle.radius > top;
			if (crossed_top) {
				if (platformer_course) {
					float fraction = (top - particle.radius - particle.frame_start_position.y) /
							(particle.position.y - particle.frame_start_position.y);
					float contact_x = Math::lerp(particle.frame_start_position.x, particle.position.x, fraction);
					crossed_top = contact_x >= left && contact_x <= right &&
							particle.position.x >= left && particle.position.x <= right;
				} else {
					crossed_top = std::max(particle.frame_start_position.x, particle.position.x) + particle.radius >= left &&
							std::min(particle.frame_start_position.x, particle.position.x) - particle.radius <= right;
				}
			}
			if (crossed_top) {
				particle.position.y = top - particle.radius;
				particle.previous_position.y = particle.position.y;
				if (platformer_course) {
					particle.previous_position.x = Math::lerp(particle.position.x, particle.previous_position.x,
							course_tuning.ragdoll_floor_retention);
				}
				if (index == LEFT_LOWER_LEG || index == RIGHT_LOWER_LEG) {
					grounded = true;
					support_height = top;
				}
				continue;
			}

			float closest_x = std::clamp(particle.position.x, platform.position.x, platform.position.x + platform.size.x);
			float closest_y = std::clamp(particle.position.y, platform.position.y, platform.position.y + platform.size.y);
			Vector2 closest_point(closest_x, closest_y);
			Vector2 delta = particle.position - closest_point;
			float distance = delta.length();
			Vector2 normal;
			if (distance > 0.0001f) {
				if (distance >= particle.radius) {
					bool is_foot = index == LEFT_LOWER_LEG || index == RIGHT_LOWER_LEG;
					if (is_foot && distance <= particle.radius + 4.0f && delta.y < 0.0f) {
						grounded = true;
						support_height = top;
					}
					continue;
				}
				normal = delta / distance;
			} else {
				float to_left = std::abs(particle.position.x - left);
				float to_right = std::abs(right - particle.position.x);
				float to_top = std::abs(particle.position.y - top);
				float to_bottom = std::abs(bottom - particle.position.y);
				float nearest = std::min(std::min(to_left, to_right), std::min(to_top, to_bottom));
				if (crossed_top || nearest == to_top) {
					normal = Vector2(0.0f, -1.0f);
					distance = top - particle.position.y;
				} else if (nearest == to_bottom) {
					normal = Vector2(0.0f, 1.0f);
					distance = particle.position.y - bottom;
				} else if (nearest == to_left) {
					normal = Vector2(-1.0f, 0.0f);
					distance = left - particle.position.x;
				} else {
					normal = Vector2(1.0f, 0.0f);
					distance = particle.position.x - right;
				}
			}

			Vector2 correction = normal * (particle.radius - distance);
			if (normal.y < -0.5f && distance < 0.0f) {
				correction.y = top - particle.radius - particle.position.y;
			} else if (normal.y > 0.5f && distance < 0.0f) {
				correction.y = bottom + particle.radius - particle.position.y;
			} else if (normal.x < -0.5f && distance < 0.0f) {
				correction.x = left - particle.radius - particle.position.x;
			} else if (normal.x > 0.5f && distance < 0.0f) {
				correction.x = right + particle.radius - particle.position.x;
			}
			particle.position += correction;
			particle.previous_position += correction;
			float normal_velocity = (particle.position - particle.previous_position).dot(normal);
			if (normal_velocity < 0.0f) {
				particle.previous_position += normal * normal_velocity;
				if (platformer_course && normal.y < -0.5f) {
					particle.previous_position.x = Math::lerp(particle.position.x, particle.previous_position.x,
							course_tuning.ragdoll_floor_retention);
				}
			}
			if (normal.y < -0.5f && (index == LEFT_LOWER_LEG || index == RIGHT_LOWER_LEG)) {
				grounded = true;
				support_height = top;
			}
		}
	}
}

bool PhysicsTestChamber::is_connected(size_t p_first, size_t p_second) const {
	for (const DistanceConstraint &constraint : constraints) {
		if ((constraint.first == p_first && constraint.second == p_second) ||
				(constraint.first == p_second && constraint.second == p_first)) {
			return true;
		}
	}
	return false;
}

void PhysicsTestChamber::set_particle_displacement(size_t p_index, const Vector2 &p_displacement) {
	if (p_index >= particles.size()) {
		return;
	}
	particles[p_index].previous_position = particles[p_index].position - p_displacement;
}

void PhysicsTestChamber::update_status() {
	if (status_label == nullptr) {
		return;
	}
	Vector2 pelvis_velocity =
			(particles[PELVIS].position - particles[PELVIS].previous_position) / std::max(fixed_step, 0.0001f);
	status_label->set_text(
			String("PARTICLE PHYSICS LAB") +
			"\nA/D move   SPACE jump   X ragdoll   C crouch   H hitboxes" +
			"\nLMB fire   MMB drag a particle   RMB radial impulse   R reset" +
			"\nCharacter: " + (milky_visual_loaded ? String("Milky sprites on ragdoll rig") :
					String("debug particle rig")) +
			"\nParticles: " + String::num_int64(static_cast<int64_t>(particles.size())) +
			"   Constraints: " + String::num_int64(static_cast<int64_t>(constraints.size())) +
			"   Mode: " + (ragdoll_mode ? "free" : "controlled") +
			"\nTraining target: " + (training_target.broken ? String("broken") :
					String::num(training_target.health, 0) + "/100") +
			"   Projectiles: " + String::num_int64(static_cast<int64_t>(projectiles.size())) +
			"\nPelvis: " + String::num(particles[PELVIS].position.x, 1) +
			", " + String::num(particles[PELVIS].position.y, 1) +
			"   Velocity: " + String::num(pelvis_velocity.x, 1) +
			", " + String::num(pelvis_velocity.y, 1) + " px/s");
}

void PhysicsTestChamber::spawn_impact(const Vector2 &p_position, float p_radius, float p_strength) {
	for (Particle &particle : particles) {
		Vector2 offset = particle.position - p_position;
		float distance = offset.length();
		if (distance <= 0.001f || distance >= p_radius) {
			continue;
		}
		float falloff = 1.0f - distance / p_radius;
		Vector2 impulse = offset / distance * (p_strength * falloff);
		Vector2 displacement = particle.position - particle.previous_position +
				impulse * (fixed_step * particle.inverse_mass);
		particle.previous_position = particle.position - displacement;
	}
}
