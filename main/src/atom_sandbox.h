#pragma once
#include "pb2_body.h"
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/dictionary.hpp>

class AtomSandbox : public godot::Node2D {
	GDCLASS(AtomSandbox, Node2D)
	static constexpr int CLOCK_MOVEMENT_REVISION = 3;
	struct Round {
		pb2::Vec p, velocity;
		int owner, slot, life;
		double radius, power, knockback, blast;
		bool beam;
	};
	struct Trail {
		pb2::Vec from, to;
		int slot, ticks;
		double blast;
	};
	pb2::Room room;
	std::array<pb2::Vec, 3> spawns{};
	std::array<pb2::Body, 3> bodies;
	std::array<std::array<int, 10>, 3> cooldown{};
	std::vector<Round> rounds;
	std::vector<Trail> trails;
	struct Blast {
		pb2::Vec center;
		int frame;
		double rotation;
	};
	std::vector<Blast> blasts;
	godot::Node2D *glow = nullptr;
	godot::AudioStreamPlayer *bng_fire = nullptr, *bng_impact = nullptr;
	godot::Ref<godot::Texture2D> orb, blast_atlas, bng_gun;
	enum MilkyPart { HEAD,
		EYES,
		CHEST,
		PELVIS,
		UPPER_ARM,
		FOREARM,
		HAND_FRONT,
		HAND_BACK,
		THIGH,
		SHIN,
		FOOT,
		TAIL,
		PART_COUNT };
	std::array<godot::Ref<godot::Texture2D>, PART_COUNT> milky_parts;
	bool milky = true;
	godot::Ref<godot::Texture2D> skin, gun_sprites;
	godot::Ref<godot::FileAccess> capture;
	godot::String status;
	double accumulator = 0;
	int64_t tick = 0;
	int slot = 0, shots = 0, impacts = 0;
	bool overlay = false, hostile = false, pending_jump = false, pending_fire = false, pending_fall = false, previous_fire = false;
	void fire(int owner, int weapon, pb2::Vec aim);
	void projectiles();
	void capture_tick(const std::array<pb2::Controls, 3> &inputs);
	void draw_body(const pb2::Body &body, int id);
	void draw_milky(const pb2::Body &body);
	void draw_bng_effects();
	void draw_part(int part, pb2::Vec anchor, double rotation, double side, godot::Color tint);
	void draw_limb(const pb2::Body &body, pb2::Bone end, bool leg, godot::Color tint);

protected:
	static void _bind_methods();
	virtual int steps_per_reference_tick() const { return 1; }

public:
	void _ready() override;
	void _physics_process(double delta) override;
	void advance_clock(double delta);
	void _unhandled_input(const godot::Ref<godot::InputEvent> &event) override;
	void _draw() override;
	void reset_sandbox();
	void advance_tick(double move, bool jump, bool duck, bool fall, bool fire, godot::Vector2 aim);
	godot::Dictionary body_state(int index) const;
	void equip(int weapon);
	godot::String record();
};

class ClockSandbox : public AtomSandbox {
	GDCLASS(ClockSandbox, AtomSandbox)
	int previous_hz = 0, previous_max_steps = 0;

protected:
	static void _bind_methods() {}
	int steps_per_reference_tick() const override { return 4; }

public:
	void _enter_tree() override;
	void _exit_tree() override;
};
