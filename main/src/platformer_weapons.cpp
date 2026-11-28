#include "physics_test_chamber.h"
#include "switchyard_armory.h"

#include <godot_cpp/classes/input.hpp>

#include <algorithm>
#include <cmath>

using namespace godot;

namespace {

using switchyard::Weapon;
using switchyard::WEAPONS;

const Vector2 TARGET_ORIGIN(300.0f, 601.9f);
constexpr float TARGET_RADIUS = 18.0f;
constexpr float TARGET_MASS = 5.0f;
const Color OUTLINE = Color::hex(0x0d171dff);
const Color TARGET_COLOR = Color::hex(0xd99663ff);

} // namespace

String PhysicsTestChamber::get_course_weapon_name() const {
	static_assert(WEAPONS.size() == COURSE_WEAPON_COUNT);
	return WEAPONS[course_weapon].name;
}

void PhysicsTestChamber::reset_course_armory() {
	course_weapon = 0;
	course_shots = 0;
	course_impacts = 0;
	course_trigger_pressed = false;
	shot_cooldown_remaining = 0.0f;
	projectiles.clear();
	course_shot_effects.clear();
	reset_course_target();
}

void PhysicsTestChamber::reset_course_target() {
	training_target = { PARTICLE_COUNT, 100.0f, false };
	const Particle target = { TARGET_ORIGIN, TARGET_ORIGIN, TARGET_ORIGIN, TARGET_RADIUS, 1.0f / TARGET_MASS, TARGET_COLOR };
	if (particles.size() == PARTICLE_COUNT) {
		particles.push_back(target);
	} else {
		particles[training_target.particle_index] = target;
	}
	course_target_reset_time = 0.0f;
}

void PhysicsTestChamber::update_course_weapons(float p_delta) {
	shot_cooldown_remaining = std::max(0.0f, shot_cooldown_remaining - p_delta);
	for (ShotEffect &effect : course_shot_effects) {
		effect.lifetime -= p_delta;
	}
	course_shot_effects.erase(std::remove_if(course_shot_effects.begin(), course_shot_effects.end(),
			[](const ShotEffect &p_effect) { return p_effect.lifetime <= 0.0f; }), course_shot_effects.end());

	if (course_trigger_pressed ||
			(WEAPONS[course_weapon].automatic && Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_LEFT))) {
		fire_course_weapon(get_local_mouse_position());
	}
	course_trigger_pressed = false;
	update_projectiles(p_delta);

	const Vector2 position = particles[training_target.particle_index].position;
	if (training_target.broken || position.y > 695.0f || position.x < -40.0f || position.x > 1320.0f) {
		course_target_reset_time += p_delta;
		if (course_target_reset_time >= 1.1f) {
			reset_course_target();
		}
	}
}

void PhysicsTestChamber::fire_course_weapon(const Vector2 &p_target) {
	if (ragdoll_mode || particles.size() < PARTICLE_COUNT || shot_cooldown_remaining > 0.0f) {
		return;
	}
	const Weapon &weapon = WEAPONS[course_weapon];
	const Vector2 hand = particles[RIGHT_LOWER_ARM].position;
	Vector2 aim = (p_target - hand).normalized();
	if (aim.is_zero_approx()) {
		aim = Vector2(course_facing, 0.0f);
	}
	const Color color = Color::hex(weapon.color);
	for (int pellet = 0; pellet < weapon.pellets; ++pellet) {
		float angle = 0.0f;
		if (weapon.pellets > 1) {
			angle = Math::lerp(-weapon.spread, weapon.spread,
					static_cast<float>(pellet) / static_cast<float>(weapon.pellets - 1));
		} else if (weapon.spread > 0.0f) {
			angle = std::sin(static_cast<float>(course_shots) * 2.4f) * weapon.spread;
		}
		Projectile projectile;
		projectile.position = hand;
		projectile.velocity = aim.rotated(angle) * weapon.speed;
		projectile.radius = weapon.radius;
		projectile.damage = weapon.damage;
		projectile.impact = weapon.impact;
		projectile.blast_radius = weapon.blast_radius;
		projectile.color = color;
		projectile.beam = weapon.beam;
		projectiles.push_back(projectile);
	}
	const Vector2 muzzle = hand + aim * weapon.barrel_length;
	course_shot_effects.push_back({ muzzle, muzzle, color, 9.0f, 0.08f });
	++course_shots;
	shot_cooldown_remaining = weapon.cooldown;
}

void PhysicsTestChamber::draw_course_weapons() {
	const Particle &target = particles[training_target.particle_index];
	if (!training_target.broken) {
		draw_circle(target.position, target.radius + 2.0f, OUTLINE, true, -1.0f, true);
		draw_circle(target.position, target.radius, target.color, true, -1.0f, true);
		draw_circle(target.position, target.radius * 0.56f, OUTLINE, false, 2.0f, true);
		draw_circle(target.position, 3.5f, OUTLINE, true, -1.0f, true);
		const Vector2 bar = target.position - Vector2(19.0f, target.radius + 12.0f);
		draw_rect(Rect2(bar, Vector2(38.0f, 3.0f)), OUTLINE);
		draw_rect(Rect2(bar, Vector2(38.0f * training_target.health / 100.0f, 3.0f)), Color::hex(0xa7ead0ff));
	}

	const Vector2 cursor = get_local_mouse_position();
	if (!ragdoll_mode) {
		const Weapon &weapon = WEAPONS[course_weapon];
		const Vector2 hand = particles[RIGHT_LOWER_ARM].position;
		const Vector2 aim = (cursor - hand).normalized();
		const Vector2 muzzle = hand + aim * weapon.barrel_length;
		const float width = std::clamp(weapon.radius + 5.0f, 7.0f, 11.0f);
		draw_line(hand - aim * 4.0f, muzzle, OUTLINE, width + 4.0f, true);
		draw_line(hand, muzzle, Color::hex(0x69868cff), width, true);
		draw_line(muzzle - aim * 9.0f, muzzle, Color::hex(weapon.color), 3.5f, true);
		if (Rect2(18, 112, 1244, 552).has_point(cursor)) {
			draw_circle(cursor, 7.0f, Color::hex(0xe5ecdebc), false, 1.5f, true);
		}
	}
	for (const Projectile &projectile : projectiles) {
		const Vector2 tail = projectile.velocity.normalized() * (projectile.radius < 3.0f ? 14.0f : 9.0f);
		draw_line(projectile.position - tail, projectile.position, projectile.color, projectile.radius, true);
		draw_circle(projectile.position, projectile.radius, projectile.color, true, -1.0f, true);
	}
	for (const ShotEffect &effect : course_shot_effects) {
		Color glow = effect.color;
		glow.a = std::min(1.0f, effect.lifetime * 10.0f);
		if (effect.start != effect.end) {
			draw_line(effect.start, effect.end, glow, 3.0f, true);
		}
		const float ring = effect.radius * (1.0f - effect.lifetime * 2.2f);
		draw_circle(effect.end, ring, glow, false, 1.5f, true);
	}
}
