#pragma once

namespace pb2_motion {

constexpr float REFERENCE_TICK_RATE = 30.0f;
constexpr float REFERENCE_WORLD_SCALE = 1.6f;
constexpr float GROUND_MOVE_ACCELERATION = 3.3f;
constexpr float AIR_MOVE_ACCELERATION = 0.44f;
constexpr float MAX_REFERENCE_SPEED = 20.0f;
constexpr float JUMP_INITIAL_SPEED = 10.0f;
constexpr float REFERENCE_GRAVITY = 0.5f;

// The reference expresses speed and acceleration per nominal Flash tick.
constexpr float to_pixels_per_second(float p_speed) {
	return p_speed * REFERENCE_WORLD_SCALE * REFERENCE_TICK_RATE;
}

constexpr float to_pixels_per_second_squared(float p_acceleration) {
	return to_pixels_per_second(p_acceleration) * REFERENCE_TICK_RATE;
}

struct CourseTuning {
	float ground_acceleration = GROUND_MOVE_ACCELERATION;
	float air_acceleration = AIR_MOVE_ACCELERATION;
	float gravity = REFERENCE_GRAVITY;
	float run_speed = 12.0f;
	float air_steering_speed = 3.0f;
	float jump_speed = JUMP_INITIAL_SPEED;
	float wall_kick_speed = 7.0f;
	float ground_brake = 0.70f;
	float ragdoll_spin = 1.5f;
	float ragdoll_floor_retention = 0.86f;
	float ragdoll_recovery_speed = 190.0f;
};

} // namespace pb2_motion
