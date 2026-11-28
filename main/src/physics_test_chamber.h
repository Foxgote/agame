/* Original particle-based 2D physics experiment. */

#pragma once

#include "platformer_tuning.h"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace godot {
class CharacterBody2D;
class Label;
class CollisionShape2D;
}

class PhysicsTestChamber : public godot::Node2D {
	GDCLASS(PhysicsTestChamber, Node2D);

	struct Particle {
		godot::Vector2 position;
		godot::Vector2 previous_position;
		godot::Vector2 frame_start_position;
		float radius = 8.0f;
		float inverse_mass = 1.0f;
		godot::Color color;
	};

	struct DistanceConstraint {
		size_t first = 0;
		size_t second = 0;
		float rest_length = 0.0f;
		float stiffness = 1.0f;
	};

	struct Projectile {
		godot::Vector2 position;
		godot::Vector2 velocity;
		float radius = 3.5f;
		float lifetime = 1.8f;
		float damage = 34.0f;
		float impact = 520.0f;
		float blast_radius = 0.0f;
		godot::Color color;
		bool beam = false;
	};

	struct ShotEffect {
		godot::Vector2 start;
		godot::Vector2 end;
		godot::Color color;
		float radius;
		float lifetime;
	};

	struct TrainingTarget {
		size_t particle_index = 0;
		float health = 100.0f;
		bool broken = false;
	};

protected:
	static void _bind_methods();
	void _notification(int p_what);

private:
	static constexpr int COURSE_WEAPON_COUNT = 9;

	enum ParticleIndex {
		HEAD,
		TORSO,
		PELVIS,
		LEFT_UPPER_ARM,
		LEFT_LOWER_ARM,
		RIGHT_UPPER_ARM,
		RIGHT_LOWER_ARM,
		LEFT_UPPER_LEG,
		LEFT_LOWER_LEG,
		RIGHT_UPPER_LEG,
		RIGHT_LOWER_LEG,
		PARTICLE_COUNT,
	};

	enum MilkyTextureIndex {
		MILKY_HEAD,
		MILKY_EYES,
		MILKY_UP_TORSO,
		MILKY_DOWN_TORSO,
		MILKY_UP_ARM,
		MILKY_DOWN_ARM,
		MILKY_HAND_FRONT,
		MILKY_HAND_BACK,
		MILKY_THIGH,
		MILKY_CRUS,
		MILKY_FOOT,
		MILKY_TAIL,
		MILKY_TEXTURE_COUNT,
	};

	std::vector<Particle> particles;
	std::vector<DistanceConstraint> constraints;
	std::vector<godot::Rect2> platforms;
	std::vector<Projectile> projectiles;
	std::array<godot::Ref<godot::Texture2D>, MILKY_TEXTURE_COUNT> milky_textures;
	godot::Label *status_label = nullptr;
	TrainingTarget training_target;
	int dragged_particle = -1;
	bool ragdoll_mode = false;
	bool crouched = false;
	bool grounded = false;
	bool hitbox_overlay_visible = false;
	bool milky_visual_loaded = false;
	float gait_time = 0.0f;
	float shot_cooldown_remaining = 0.0f;
	float fixed_step = 1.0f / 60.0f;
	float support_height = 650.0f;
	godot::Vector2 gravity;

	bool platformer_course = false;
	godot::CharacterBody2D *course_body = nullptr;
	godot::CollisionShape2D *course_collider = nullptr;
	bool course_checkpoint = false;
	bool course_complete = false;
	bool course_airborne_jump = false;
	bool course_debug = false;
	float course_facing = 1.0f;
	float course_jump_buffer = 0.0f;
	float course_jump_origin = 0.0f;
	float course_jump_height = 0.0f;
	float course_recovery_time = 0.0f;
	pb2_motion::CourseTuning course_tuning;
	godot::Ref<godot::FileAccess> course_capture;
	godot::String course_capture_status;
	int64_t course_capture_tick = 0;
	double course_capture_time = 0.0;
	bool course_capture_reset = false;
	int course_weapon = 0;
	int course_shots = 0;
	int course_impacts = 0;
	bool course_trigger_pressed = false;
	float course_target_reset_time = 0.0f;
	std::vector<ShotEffect> course_shot_effects;

	void create_character(const godot::Vector2 &p_origin);
	void connect_skeleton();
	void add_particle(const godot::Vector2 &p_position, float p_radius, float p_mass, const godot::Color &p_color);
	void connect_particles(size_t p_first, size_t p_second, float p_stiffness = 0.9f);
	void add_platform(const godot::Rect2 &p_rect);
	void step_simulation(float p_delta);
	void integrate_particles(float p_delta, size_t p_first = 0);
	void update_projectiles(float p_delta);
	void load_milky_textures();
	void draw_milky_character();
	void draw_milky_centered_sprite(MilkyTextureIndex p_texture, const godot::Vector2 &p_center,
			float p_rotation, const godot::Color &p_modulate);
	void draw_milky_bone_sprite(MilkyTextureIndex p_texture, const godot::Vector2 &p_center,
			const godot::Vector2 &p_axis, const godot::Color &p_modulate,
			float p_rotation_offset = 0.0f);
	void solve_constraints();
	void solve_particle_collisions();
	void solve_platform_collisions(size_t p_first = 0);
	void apply_controls(float p_delta);
	bool is_connected(size_t p_first, size_t p_second) const;
	void set_particle_displacement(size_t p_index, const godot::Vector2 &p_displacement);
	void update_status();
	void spawn_impact(const godot::Vector2 &p_position, float p_radius, float p_strength);

	void setup_course();
	void respawn_course(const godot::Vector2 &p_feet);
	void update_course(float p_delta);
	void move_course_runner(float p_delta, float p_direction, bool p_jump, bool p_duck);
	void sync_course_rig(const godot::Vector2 &p_velocity, float p_delta);
	void begin_course_ragdoll(float p_delta);
	void update_course_ragdoll(float p_delta, float p_direction, bool p_fall);
	bool find_course_recovery(godot::Vector2 &r_feet) const;
	bool course_has_clearance(const godot::Vector2 &p_feet, float p_height) const;
	void set_course_crouched(bool p_crouched);
	void record_course_frame(float p_delta, float p_direction, bool p_jump, bool p_duck, bool p_fall);
	void reset_course_armory();
	void reset_course_target();
	void update_course_weapons(float p_delta);
	void fire_course_weapon(const godot::Vector2 &p_target);
	void draw_course_weapons();
	godot::String get_course_weapon_name() const;
	void draw_course();

public:
	void _draw();
	void _physics_process(double p_delta);
	void _unhandled_input(const godot::Ref<godot::InputEvent> &p_event);
	void fire_at(const godot::Vector2 &p_target);
	void reset_chamber();
	bool is_platformer_course() const;
	void set_platformer_course(bool p_enabled);
	godot::Dictionary get_course_state() const;
	bool reload_course_tuning();
	godot::String start_course_capture();
	void stop_course_capture();
};
