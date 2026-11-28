#include "physics_test_chamber.h"

#include <godot_cpp/classes/character_body2d.hpp>
#include <godot_cpp/classes/collision_shape2d.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/rectangle_shape2d.hpp>
#include <godot_cpp/classes/static_body2d.hpp>
#include <godot_cpp/classes/theme_db.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>

#include <algorithm>
#include <cmath>

using namespace godot;

namespace {

using namespace pb2_motion;
constexpr float PLAYER_WIDTH = 32.0f;
constexpr float STANDING_HEIGHT = 94.0f;
constexpr float CROUCH_HEIGHT = 57.0f;
constexpr float CROUCH_MOBILITY = 0.625f;

const Vector2 START(94.0f, 620.0f);
const Vector2 CHECKPOINT(752.0f, 414.0f);
const Rect2 CHECKPOINT_PAD(702, 414, 126, 36);
const Vector2 FINISH(1170.0f, 275.0f);
const Color INK = Color::hex(0x0d171dff);
const Color TEXT = Color::hex(0xe5ecdeff);
const Color MUTED = Color::hex(0xa3b4b6ff);
const Color AMBER = Color::hex(0xffc673ff);
const Color MINT = Color::hex(0x91e0c7ff);

CollisionShape2D *add_rectangle(CollisionObject2D *p_body, const Vector2 &p_size, const Vector2 &p_offset) {
	Ref<RectangleShape2D> shape;
	shape.instantiate();
	shape->set_size(p_size);
	CollisionShape2D *collider = memnew(CollisionShape2D);
	collider->set_shape(shape);
	collider->set_position(p_offset);
	p_body->add_child(collider);
	return collider;
}

} // namespace

bool PhysicsTestChamber::is_platformer_course() const {
	return platformer_course;
}

void PhysicsTestChamber::set_platformer_course(bool p_enabled) {
	if (!is_node_ready()) {
		platformer_course = p_enabled;
	}
}

Dictionary PhysicsTestChamber::get_course_state() const {
	Dictionary state;
	if (course_body == nullptr || particles.empty()) {
		return state;
	}
	const Particle &pelvis = particles[PELVIS];
	state["position"] = ragdoll_mode ? pelvis.position : course_body->get_position();
	state["velocity"] = ragdoll_mode ? (pelvis.position - pelvis.previous_position) / fixed_step : course_body->get_velocity();
	state["ragdoll"] = ragdoll_mode;
	state["grounded"] = grounded;
	state["crouched"] = crouched;
	state["checkpoint"] = course_checkpoint;
	state["complete"] = course_complete;
	state["jump_height"] = course_jump_height;
	state["weapon_slot"] = course_weapon + 1;
	state["weapon_name"] = get_course_weapon_name();
	state["shots_fired"] = course_shots;
	state["projectile_impacts"] = course_impacts;
	state["active_projectiles"] = static_cast<int64_t>(projectiles.size());
	state["target_health"] = training_target.health;
	state["target_position"] = particles[training_target.particle_index].position;
	return state;
}

void PhysicsTestChamber::setup_course() {
	if (course_body == nullptr) {
		// Both the runner collider and the particle contacts use this layout.
		platforms = {
			Rect2(28, 620, 306, 54), Rect2(352, 553, 130, 36),
			Rect2(524, 484, 132, 36), CHECKPOINT_PAD,
			Rect2(874, 345, 131, 36), Rect2(1047, 275, 205, 40),
			Rect2(154, 500, 110, 53), Rect2(28, 338, 20, 282),
		};
		for (const Rect2 &platform : platforms) {
			StaticBody2D *surface = memnew(StaticBody2D);
			surface->set_position(platform.get_center());
			add_rectangle(surface, platform.size, Vector2());
			add_child(surface);
		}
		course_body = memnew(CharacterBody2D);
		course_body->set_name("Runner");
		course_body->set_collision_layer(0);
		course_body->set_floor_snap_length(2.0f);
		course_collider = add_rectangle(course_body, Vector2(PLAYER_WIDTH, STANDING_HEIGHT),
				Vector2(0.0f, -STANDING_HEIGHT / 2.0f));
		add_child(course_body);
		gravity = Vector2(0.0f, to_pixels_per_second_squared(course_tuning.gravity));
		reload_course_tuning();
	}

	course_checkpoint = false;
	course_complete = false;
	course_facing = 1.0f;
	respawn_course(START);
	reset_course_armory();
	course_capture_reset = true;
	queue_redraw();
}

void PhysicsTestChamber::respawn_course(const Vector2 &p_feet) {
	course_body->set_position(p_feet - Vector2(0.0f, 0.1f));
	course_body->set_velocity(Vector2());
	set_course_crouched(!course_has_clearance(p_feet, STANDING_HEIGHT));
	ragdoll_mode = false;
	grounded = true;
	gait_time = 0.0f;
	course_jump_buffer = 0.0f;
	course_airborne_jump = false;
	course_jump_height = 0.0f;
	course_recovery_time = 0.0f;

	constraints.clear();
	if (particles.size() < PARTICLE_COUNT) {
		particles.resize(PARTICLE_COUNT);
	}
	const Color suit = Color::hex(0x49788aff);
	const Color joints = Color::hex(0x1b3a44ff);
	const auto joint = [&](ParticleIndex p_index, float p_radius, float p_mass, const Color &p_color) {
		particles[p_index] = { p_feet, p_feet, p_feet, p_radius, 1.0f / p_mass, p_color };
	};
	joint(HEAD, 9.5f, 0.65f, AMBER);
	joint(TORSO, 11.0f, 1.5f, suit);
	joint(PELVIS, 8.0f, 1.2f, suit);
	joint(LEFT_UPPER_ARM, 4.0f, 0.35f, joints);
	joint(LEFT_LOWER_ARM, 5.0f, 0.35f, AMBER);
	joint(RIGHT_UPPER_ARM, 4.0f, 0.35f, joints);
	joint(RIGHT_LOWER_ARM, 5.0f, 0.35f, AMBER);
	joint(LEFT_UPPER_LEG, 5.0f, 0.6f, suit);
	joint(LEFT_LOWER_LEG, 5.0f, 0.55f, joints);
	joint(RIGHT_UPPER_LEG, 5.0f, 0.6f, suit);
	joint(RIGHT_LOWER_LEG, 5.0f, 0.55f, joints);
	sync_course_rig(Vector2(), fixed_step);
}

void PhysicsTestChamber::update_course(float p_delta) {
	Input *input = Input::get_singleton();
	const bool left = input->is_physical_key_pressed(KEY_A) || input->is_physical_key_pressed(KEY_LEFT);
	const bool right = input->is_physical_key_pressed(KEY_D) || input->is_physical_key_pressed(KEY_RIGHT);
	const float direction = static_cast<float>(right) - static_cast<float>(left);
	const bool jump = course_jump_buffer > 0.0f || input->is_physical_key_pressed(KEY_SPACE) ||
			input->is_physical_key_pressed(KEY_W) || input->is_physical_key_pressed(KEY_UP);
	const bool duck = input->is_physical_key_pressed(KEY_S) || input->is_physical_key_pressed(KEY_DOWN);
	const bool fall = input->is_physical_key_pressed(KEY_X);
	course_jump_buffer = std::max(0.0f, course_jump_buffer - p_delta);

	if (fall && !ragdoll_mode) {
		begin_course_ragdoll(p_delta);
	}
	if (ragdoll_mode) {
		update_course_ragdoll(p_delta, direction, fall);
	} else {
		move_course_runner(p_delta, direction, jump, duck);
		integrate_particles(p_delta, PARTICLE_COUNT);
		solve_platform_collisions(PARTICLE_COUNT);
	}
	update_course_weapons(p_delta);
	if (course_capture.is_valid()) {
		record_course_frame(p_delta, direction, jump, duck, fall);
	}
	course_capture_reset = false;

	const Vector2 position = ragdoll_mode ? particles[PELVIS].position : course_body->get_position();
	if (position.y > 784.0f || position.x < -70.0f || position.x > 1350.0f) {
		respawn_course(course_checkpoint ? CHECKPOINT : START);
		course_capture_reset = true;
	}
}

void PhysicsTestChamber::move_course_runner(float p_delta, float p_direction, bool p_jump, bool p_duck) {
	const Vector2 feet = course_body->get_position();
	Vector2 velocity = course_body->get_velocity();
	const bool wants_crouch = p_duck || (crouched && !course_has_clearance(feet, STANDING_HEIGHT));
	if (wants_crouch != crouched && (!wants_crouch || grounded)) {
		set_course_crouched(wants_crouch);
	}
	if (p_direction != 0.0f) {
		course_facing = p_direction;
	}

	bool launched = false;
	const float air_limit = to_pixels_per_second(course_tuning.air_steering_speed);
	if (grounded) {
		const float mobility = crouched ? CROUCH_MOBILITY : 1.0f;
		if (p_direction != 0.0f) {
			velocity.x = Math::move_toward(velocity.x, p_direction * to_pixels_per_second(course_tuning.run_speed) * mobility,
					to_pixels_per_second_squared(course_tuning.ground_acceleration) * mobility * p_delta);
		} else {
			velocity.x *= std::pow(course_tuning.ground_brake, p_delta * REFERENCE_TICK_RATE);
			if (std::abs(velocity.x) < 3.0f) {
				velocity.x = 0.0f;
			}
		}
		if (p_jump && !crouched) {
			velocity.y = -to_pixels_per_second(course_tuning.jump_speed);
			if (p_direction * velocity.x > 0.3f) {
				velocity.x += p_direction * to_pixels_per_second(1.1f);
			}
			launched = true;
		}
	} else if (p_direction != 0.0f && p_direction * velocity.x < air_limit) {
		velocity.x = Math::move_toward(velocity.x, p_direction * air_limit,
				to_pixels_per_second_squared(course_tuning.air_acceleration) * p_delta);
	}

	if (!launched) {
		velocity.y = std::min(velocity.y + gravity.y * p_delta, to_pixels_per_second(MAX_REFERENCE_SPEED));
	}
	course_body->set_velocity(velocity);
	course_body->move_and_slide();
	grounded = course_body->is_on_floor();

	if (p_jump && !launched && !grounded && course_tuning.wall_kick_speed > 0.0f && course_body->is_on_wall_only()) {
		const float wall_normal = course_body->get_wall_normal().x;
		// Kick when approaching the wall with momentum near the jump's apex.
		if (velocity.x * wall_normal < -to_pixels_per_second(4.0f) &&
				velocity.y > -to_pixels_per_second(8.0f) && velocity.y < to_pixels_per_second(4.0f)) {
			const float kick = to_pixels_per_second(course_tuning.wall_kick_speed);
			course_body->set_velocity(Vector2(wall_normal * kick, -kick));
			launched = true;
		}
	}

	const Vector2 new_feet = course_body->get_position();
	if (launched) {
		course_jump_origin = feet.y;
		course_jump_height = 0.0f;
		course_airborne_jump = true;
		course_jump_buffer = 0.0f;
	}
	if (course_airborne_jump) {
		course_jump_height = std::max(course_jump_height, course_jump_origin - new_feet.y);
		course_airborne_jump = !grounded;
	}
	if (grounded) {
		course_checkpoint = course_checkpoint || (std::abs(new_feet.y - CHECKPOINT.y) < 1.0f &&
				new_feet.x >= CHECKPOINT_PAD.position.x && new_feet.x <= CHECKPOINT_PAD.get_end().x);
		course_complete = course_complete || (std::abs(new_feet.y - FINISH.y) < 1.0f && new_feet.x >= FINISH.x);
		gait_time += std::abs(new_feet.x - feet.x) / 27.0f;
	}
	sync_course_rig(course_body->get_real_velocity(), p_delta);
}

void PhysicsTestChamber::sync_course_rig(const Vector2 &p_velocity, float p_delta) {
	const Vector2 feet = course_body->get_position();
	const float stride = grounded ? std::min(std::abs(p_velocity.x) / to_pixels_per_second(course_tuning.run_speed), 1.0f) : 0.0f;
	const float swing = std::sin(gait_time) * stride;
	const float tuck = grounded ? 0.0f : std::clamp(-p_velocity.y / 100.0f, 0.0f, 1.0f);
	const float hips = crouched ? -24.0f : -42.0f;
	const float lean = crouched ? 9.0f : 4.0f * stride;
	const std::array<Vector2, PARTICLE_COUNT> pose = {
		Vector2(lean + 2.0f, hips - (crouched ? 23.0f : 41.0f)),
		Vector2(lean, hips - (crouched ? 14.0f : 23.0f)),
		Vector2(-2.0f, hips),
		Vector2(-4.0f - swing * 7.0f, hips - 10.0f),
		Vector2(2.0f - swing * 13.0f, hips + 2.0f),
		Vector2(6.0f + swing * 7.0f, hips - 11.0f),
		Vector2(13.0f + swing * 13.0f, hips - 3.0f - tuck * 6.0f),
		Vector2(-4.0f + swing * 11.0f - tuck * 8.0f, (hips - 5.0f) / 2.0f - tuck * 8.0f),
		Vector2(-8.0f + swing * 21.0f - tuck * 13.0f, -5.0f - std::max(0.0f, swing) * 9.0f - tuck * 10.0f),
		Vector2(5.0f - swing * 11.0f + tuck * 11.0f, (hips - 5.0f) / 2.0f - tuck * 13.0f),
		Vector2(7.0f - swing * 21.0f + tuck * 11.0f, -5.0f - std::max(0.0f, -swing) * 9.0f - tuck * 19.0f),
	};
	for (size_t index = 0; index < PARTICLE_COUNT; ++index) {
		Particle &particle = particles[index];
		const Vector2 target = feet + Vector2(course_facing * pose[index].x, pose[index].y);
		const Vector2 body_motion = p_velocity * p_delta;
		const Vector2 pose_motion = (target - particle.position - body_motion).limit_length(90.0f * p_delta);
		particle.position = target;
		particle.previous_position = target - body_motion - pose_motion;
	}
	if (constraints.empty()) {
		for (size_t index = 0; index < PARTICLE_COUNT; ++index) {
			particles[index].previous_position = particles[index].position;
		}
		connect_skeleton();
	}
}

void PhysicsTestChamber::begin_course_ragdoll(float p_delta) {
	ragdoll_mode = true;
	course_airborne_jump = false;
	course_recovery_time = 0.0f;
	// Freeze the current bone lengths so switching poses never snaps a limb.
	for (DistanceConstraint &constraint : constraints) {
		constraint.rest_length = particles[constraint.first].position.distance_to(particles[constraint.second].position);
	}
	for (size_t index = 0; index < PARTICLE_COUNT; ++index) {
		Particle &particle = particles[index];
		const Vector2 offset = particle.position - particles[PELVIS].position;
		particle.previous_position -= Vector2(-offset.y, offset.x) * (course_facing * course_tuning.ragdoll_spin * p_delta);
	}
}

void PhysicsTestChamber::update_course_ragdoll(float p_delta, float p_direction, bool p_fall) {
	const Vector2 pivot = particles[PELVIS].position;
	for (size_t index = 0; index < PARTICLE_COUNT; ++index) {
		Particle &particle = particles[index];
		const Vector2 offset = particle.position - pivot;
		const Vector2 acceleration = Vector2(115.0f, 0.0f) + Vector2(-offset.y, offset.x) * 3.2f;
		particle.previous_position -= acceleration * (p_direction * p_delta * p_delta);
	}
	step_simulation(p_delta);

	course_recovery_time = p_fall ? 0.0f : course_recovery_time + p_delta;
	const Particle &pelvis = particles[PELVIS];
	Vector2 feet;
	if (course_recovery_time >= 0.14f &&
			pelvis.position.distance_to(pelvis.previous_position) < course_tuning.ragdoll_recovery_speed * p_delta &&
			find_course_recovery(feet)) {
		const float measured_jump = course_jump_height;
		respawn_course(feet);
		course_jump_height = measured_jump;
	}
}

bool PhysicsTestChamber::find_course_recovery(Vector2 &r_feet) const {
	const Vector2 pelvis = particles[PELVIS].position;
	float best_distance = 36.0f;
	for (const Rect2 &platform : platforms) {
		if (platform.size.x <= PLAYER_WIDTH) {
			continue;
		}
		const bool has_contact = std::any_of(particles.begin(), particles.begin() + PARTICLE_COUNT, [&](const Particle &p_particle) {
			return p_particle.position.x >= platform.position.x && p_particle.position.x <= platform.get_end().x &&
					std::abs(platform.position.y - (p_particle.position.y + p_particle.radius)) < 3.0f;
		});
		if (!has_contact) {
			continue;
		}
		const float inset = PLAYER_WIDTH / 2.0f;
		const Vector2 feet(std::clamp(pelvis.x, platform.position.x + inset, platform.get_end().x - inset),
				platform.position.y);
		const float distance = std::abs(pelvis.x - feet.x);
		if (distance < best_distance && course_has_clearance(feet, CROUCH_HEIGHT)) {
			best_distance = distance;
			r_feet = feet;
		}
	}
	return best_distance < 36.0f;
}

bool PhysicsTestChamber::course_has_clearance(const Vector2 &p_feet, float p_height) const {
	const Rect2 hull(p_feet - Vector2(PLAYER_WIDTH / 2.0f, p_height), Vector2(PLAYER_WIDTH, p_height));
	return std::none_of(platforms.begin(), platforms.end(), [&](const Rect2 &p_platform) {
		return hull.grow(-0.25f).intersects(p_platform);
	});
}

void PhysicsTestChamber::set_course_crouched(bool p_crouched) {
	crouched = p_crouched;
	const float height = crouched ? CROUCH_HEIGHT : STANDING_HEIGHT;
	Ref<RectangleShape2D> shape = course_collider->get_shape();
	shape->set_size(Vector2(PLAYER_WIDTH, height));
	course_collider->set_position(Vector2(0.0f, -height / 2.0f));
}

void PhysicsTestChamber::draw_course() {
	const Ref<Font> font = ThemeDB::get_singleton()->get_fallback_font();
	const auto caption = [&](const Vector2 &p_position, const String &p_text, int p_size, const Color &p_color) {
		draw_string(font, p_position, p_text, HORIZONTAL_ALIGNMENT_LEFT, -1, p_size, p_color);
	};
	draw_rect(Rect2(0, 0, 1280, 720), INK);
	draw_rect(Rect2(18, 112, 1244, 552), Color::hex(0x14262dff));
	for (float x = 26.0f; x < 1262.0f; x += 32.0f) {
		draw_line(Vector2(x, 113), Vector2(x, 663), Color::hex(0x1b3038ff));
	}
	for (float y = 135.0f; y < 664.0f; y += 32.0f) {
		draw_line(Vector2(18, y), Vector2(1262, y), Color::hex(0x1b3038ff));
	}
	draw_rect(Rect2(18, 112, 1244, 552), Color::hex(0x36505aff), false);
	for (float x = 336.0f; x < 1248.0f; x += 22.0f) {
		draw_line(Vector2(x, 650), Vector2(x + 10, 660), Color::hex(0x8b633cff), 2.0f, true);
	}

	for (const Rect2 &platform : platforms) {
		draw_rect(platform, Color::hex(0x263f47ff));
		draw_rect(Rect2(platform.position + Vector2(3, 6), platform.size - Vector2(6, 9)),
				Color::hex(0x36505aff), false);
		draw_line(platform.position, Vector2(platform.get_end().x, platform.position.y), MINT, 2.0f);
		for (float x = platform.position.x + 9.0f; x < platform.get_end().x - 6.0f; x += 28.0f) {
			draw_circle(Vector2(x, platform.position.y + 12.0f), 2.0f, INK);
		}
	}
	caption(Vector2(154, 490), "LOW CLEARANCE", 13, MUTED);
	caption(Vector2(88, 647), "START", 13, TEXT);
	caption(Vector2(716, 438), "CHECKPOINT", 13, course_checkpoint ? MINT : MUTED);
	caption(Vector2(1140, 301), "EXIT", 13, course_complete ? MINT : TEXT);
	draw_line(FINISH, FINISH - Vector2(0, 76), course_complete ? MINT : AMBER, 3.0f, true);
	PackedVector2Array pennant;
	pennant.push_back(FINISH - Vector2(0, 76));
	pennant.push_back(FINISH + Vector2(39, -64));
	pennant.push_back(FINISH - Vector2(0, 52));
	draw_colored_polygon(pennant, course_complete ? MINT : AMBER);

	if (particles.empty()) {
		return;
	}
	const auto bone = [&](ParticleIndex p_from, ParticleIndex p_to, float p_width, const Color &p_color) {
		const Vector2 from = particles[p_from].position;
		const Vector2 to = particles[p_to].position;
		draw_line(from, to, INK, p_width + 4.0f, true);
		draw_circle(to, (p_width + 4.0f) * 0.5f, INK, true, -1.0f, true);
		draw_line(from, to, p_color, p_width, true);
		draw_circle(to, p_width * 0.5f, p_color, true, -1.0f, true);
	};
	const Color far_limb = Color::hex(0x355864ff);
	const Color near_limb = Color::hex(0x76a4a4ff);
	bone(PELVIS, LEFT_UPPER_LEG, 9, far_limb);
	bone(LEFT_UPPER_LEG, LEFT_LOWER_LEG, 8, far_limb);
	bone(TORSO, LEFT_UPPER_ARM, 8, far_limb);
	bone(LEFT_UPPER_ARM, LEFT_LOWER_ARM, 6, far_limb);
	bone(PELVIS, TORSO, 20, particles[TORSO].color);
	bone(PELVIS, RIGHT_UPPER_LEG, 10, near_limb);
	bone(RIGHT_UPPER_LEG, RIGHT_LOWER_LEG, 9, near_limb);
	bone(TORSO, RIGHT_UPPER_ARM, 8, near_limb);
	bone(RIGHT_UPPER_ARM, RIGHT_LOWER_ARM, 7, AMBER);
	const Vector2 head = particles[HEAD].position;
	const Vector2 head_axis = (head - particles[TORSO].position).normalized();
	const Vector2 visor = Vector2(-head_axis.y, head_axis.x) * course_facing;
	draw_circle(head, 12.0f, INK, true, -1.0f, true);
	draw_circle(head, 9.5f, AMBER, true, -1.0f, true);
	draw_line(head + visor * 2.0f, head + visor * 8.5f, INK, 4.5f, true);
	draw_line(head + visor * 5.0f, head + visor * 8.5f, MINT, 2.0f, true);
	draw_course_weapons();

	if (course_debug) {
		const Color debug_color = Color::hex(0xffd18dbf);
		for (const DistanceConstraint &constraint : constraints) {
			draw_line(particles[constraint.first].position, particles[constraint.second].position, debug_color);
		}
		for (const Particle &particle : particles) {
			draw_circle(particle.position, particle.radius, debug_color, false, 1.0f, true);
		}
		if (!ragdoll_mode) {
			const Vector2 size(PLAYER_WIDTH, crouched ? CROUCH_HEIGHT : STANDING_HEIGHT);
			draw_rect(Rect2(course_body->get_position() - Vector2(size.x / 2.0f, size.y), size), MINT, false);
		}
	}

	const Vector2 velocity = ragdoll_mode
			? (particles[PELVIS].position - particles[PELVIS].previous_position) / fixed_step
			: course_body->get_velocity();
	const char *motion = ragdoll_mode ? (course_recovery_time > 0.0f ? "RECOVERING" : "RAGDOLL")
			: (!grounded ? "AIRBORNE" : (crouched ? "CROUCHED" : "GROUNDED"));
	caption(Vector2(25, 56), "SWITCHYARD", 37, TEXT);
	caption(Vector2(28, 85), "Reach the exit above the yard.", 16, MUTED);
	caption(Vector2(350, 36), "WEAPON " + String::num_int64(course_weapon + 1) + " / 9", 14, MUTED);
	caption(Vector2(350, 62), get_course_weapon_name(), 21, TEXT);
	caption(Vector2(350, 88), "1-9 / Wheel  Select     LMB  Fire", 14, MUTED);
	caption(Vector2(657, 44), course_complete ? "COURSE COMPLETE" : motion, 15, course_complete ? MINT : AMBER);
	caption(Vector2(657, 75), "vx " + String::num_int64(std::lround(velocity.x)) +
			"   vy " + String::num_int64(std::lround(velocity.y)) + " px/s", 17, TEXT);
	if (course_capture.is_valid()) {
		caption(Vector2(657, 96), "Recording   " + String::num(course_capture_time, 1) + " s", 13, AMBER);
	} else if (!course_capture_status.is_empty()) {
		caption(Vector2(657, 96), course_capture_status, 13, MUTED);
	}
	caption(Vector2(1034, 44), "JUMP HEIGHT", 14, MUTED);
	caption(Vector2(1034, 75), String::num_int64(std::lround(course_jump_height)) + " px", 23, TEXT);
	caption(Vector2(27, 697), "A / D  Move      W / Space  Jump      S  Duck      Hold X  Ragdoll      H  Collider view      R  Restart",
			16, TEXT);
	caption(Vector2(935, 697), "T  Reload tuning      P  Record run", 16, TEXT);
}
