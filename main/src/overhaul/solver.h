#pragma once

#include "clockwork_compat_core.h"
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace overhaul {

struct Vec {
	double x = 0, y = 0;
	Vec operator+(Vec b) const { return { x + b.x, y + b.y }; }
	Vec operator-(Vec b) const { return { x - b.x, y - b.y }; }
	Vec operator*(double k) const { return { x * k, y * k }; }
	Vec &operator+=(Vec b) {
		x += b.x;
		y += b.y;
		return *this;
	}
	double dot(Vec b) const { return x * b.x + y * b.y; }
	double cross(Vec b) const { return x * b.y - y * b.x; }
	Vec perp() const { return { -y, x }; }
	double length() const { return std::sqrt(dot(*this)); }
	Vec unit() const {
		double n = length();
		return n > 1e-9 ? *this * (1 / n) : Vec{};
	}
};

struct ParticleDef {
	Vec rest;
	double mass, radius;
}; // Zero mass designates a fixed point.
struct Link {
	int a, b;
	double length, compliance, radius;
};
struct Joint {
	int a, b, c;
	double rest, lower, upper, compliance, torque;
	double gait, tuck; // Signed angle offsets in radians.
	double damping_time = .035, effort = 1;
};
struct Rig {
	std::vector<ParticleDef> points;
	std::vector<Link> links;
	std::vector<Joint> joints;
	int hip = -1, chest = -1;
	std::array<int, 2> feet{ -1, -1 };
	struct Arm { int elbow = -1, hand = -1; };
	std::array<Arm, 2> arms{};
};
Rig humanoid();
Rig clockwork_physical_rig();
struct Material {
	double static_friction = .9, kinetic_friction = .65, restitution = 0;
};
struct Surface {
	Vec a, b;
	Material material{};
	bool handhold = false;
	bool wall_jump = false;
};
std::vector<Surface> playground();
struct Input {
	double move = 0;
	bool jump = false, crouch = false, relax = false, plant = false;
	Vec cursor{};
	bool cursor_updated = true;
	bool fire = false;
};
struct Tuning {
	int iterations = 10;
	double speed = 255, ground_accel = 1110, air_accel = 270, jump_speed = 278;
	double jump_cut_window = .16, jump_cut_fraction = .9;
	double authority_rate = 5, angular_assist = 35, angular_damping = 9;
	double grip_force = 36000, grip_compliance = .000035;
};
struct HandPlant {
	int arm = -1, surface = -1;
	Vec anchor;
	double load = 0;
	bool attached = false, overloaded = false;
};
struct Point {
	Vec p, previous, v;
	double inverse_mass, radius;
};
struct Contact {
	int surface;
	Vec normal;
	double depth;
};
struct PointContacts {
	std::array<Contact, 4> contacts{};
	int count = 0;
	void add(int surface, Vec normal, double depth);
};
struct Facts {
	Vec center, velocity, momentum, support_normal, load_normal;
	double orientation = 0, spin = 0, max_stretch = 0, motor_use = 0, traction = 0;
	int contacts = 0;
	bool supported = false;
};

enum class ArmedPhase { Ground, Air, Reach, Brace, Push, Relax, Prepare, Land };
enum PoseSlot { IdlePose, JumpPose, BracePose, PushPose, PreparePose, LandPose, PoseCount };
using HumanoidPose = std::array<Vec, 12>;
inline constexpr const char *particle_names[] = {"hip","chest","neck","head","free_knee","free_foot","lead_knee","lead_foot","free_elbow","free_hand","weapon_elbow","weapon_hand"};
inline constexpr const char *phase_names[] = {"Ground","Air","Wall reach","Wall brace","Push-off","Relax","Prepare","Landing"};
struct ArmedTuning {
	// Explicit experimental policy; never selected by terrain shape.
	bool clockwork_controller = false;
	bool clockwork_exact = false;
	bool clockwork_physical = false;
	// Physical coefficients, not reference transforms.
	double parity_pose_rate = .625, parity_pose_damping = 1.35, parity_rotation = 1.0;
	double parity_joint_spring = .125;
	double parity_restitution = .5, parity_carry = 1.25, parity_carry_vertical = 1.25;
	double parity_takeoff_extension = 180;
	bool clockwork_low_carry = true;
	double run_speed = 200;
	double run_acceleration = 1600;
	double air_acceleration = 145;
	double relax_air_acceleration = 0;
	double relax_horizontal_drag = 180;
	double jump_speed = 240;
	double push_out = 305;
	double push_up = 365;
	double turn_speed = 7.5;
	double turn_acceleration = 27;
	bool mouse_sweep_assist = true;
	bool sampled_steering = false;
	bool atom_self_collision = false;
	double mouse_sweep_gain = .2;
	double air_roll_speed = 5.5;
	double air_roll_acceleration = 45;
	double forward_air_roll_scale = .35;
	double shot_boost_speed = 180;
	double ragdoll_pose_retention = .02;
	bool relaxed_region_profile = true;
	double relax_pelvis_chest_weight = .03;
	double relax_neck_head_weight = .025;
	double relax_knee_weight = .02;
	double relax_foot_weight = .02;
	double relax_free_arm_weight = .015;
	double relax_weapon_arm_weight = .12;
	double brace_duration = .72;
};
struct ArmedControl {
	// New Clockwork policy owns commands, not a second physical position.
	bool clockwork_initialized = false, clockwork_carry_used = false, clockwork_carry_active = false;
	int clockwork_carry_events = 0;
	double clockwork_recovery_age = 0, clockwork_head_impact = 0, clockwork_jump_lock = 0;
	Vec clockwork_command_delta{}, clockwork_limb_delta{};
	std::array<Vec,12> physical_pose_offset{}, physical_pose_lambda{}, physical_previous_offset{};
	std::array<double,12> physical_pose_weight{};
	std::array<int,12> physical_pose_anchor{};
	bool physical_pose_history = false, physical_was_unstable = false;
	double physical_extra_takeoff = 0, physical_takeoff_time = 0;
	unsigned long long physical_steps = 0;
	std::array<HumanoidPose, PoseCount> poses;
	std::array<int, 10> limit_facing{1,1,1,1,1,1,1,1,1,1};
	HumanoidPose target{}, previous_target{}, relax_pose{};
	ArmedPhase phase = ArmedPhase::Prepare;
	Vec aim{1,0}, wall_normal{};
	ArmedTuning tuning;
	double move_authority = 0, spin_authority = 0, pose_authority = 0, pose_error = 0;
	double mouse_sweep_target = 0;
	double wall_time = 0, buffer = 0, push_time = 0, land_time = 0, since_load = 1, since_foot_support = 1, self_boost_charge = 0;
	std::array<double, 2> boot_age{1,1};
	int facing = 1, wall = -1, spent_wall = -1, launches = 0, self_boosts = 0;
	int uphill_surface = -1;
	bool recovering = true, boot_ready = false, hand_contact = false, foot_contact = false, has_target = false;
	Vec previous_cursor{};
	Vec sampled_cursor{}, sampled_sight{};
	double cursor_elapsed = 0, sampled_rate = 0, relax_release_elapsed = 0;
	double clockwork_sit = 0;
	Vec clockwork_root_position{}, clockwork_root_velocity{};
	double clockwork_takeoff_remaining = 0, clockwork_takeoff_speed = 0, clockwork_stability = 1;
	bool clockwork_supported = false, clockwork_ceiling = false, clockwork_root_active = true;
	bool clockwork_plains_mode = false;
	bool has_pointer_sample = false, gesture_seen = false;
	bool has_aim_sample = false, has_cursor_sample = false, mouse_sweep_active = false, has_relax_pose = false;
	bool post_relax_wall_window = false;
};

// Kept independent of Godot so fixtures exercise the same solver as the scene.
class Body {
public:
	explicit Body(Rig rig);
	void reset(Vec origin);
	void step(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &input);
	const Rig &rig() const { return definition; }
	const std::vector<Point> &particles() const { return points; }
	const std::vector<PointContacts> &contacts() const { return hits; }
	const std::vector<double> &pose_targets() const { return targets; }
	const Facts &state() const { return facts; }
	const HandPlant &hand_plant() const { return plant; }
	double motor_authority() const { return authority; }
	void impulse(Vec delta_velocity);
	Tuning tuning;
	void enable_armed();
	bool apply_shot_boost(Vec direction, Vec up);
	void set_poses(const std::array<HumanoidPose, PoseCount> &poses) { armed->poses = poses; }
	const ArmedControl *armed_state() const { return armed ? &*armed : nullptr; }
	const clockwork_compat::World *exact_state() const { return exact_world ? &*exact_world : nullptr; }
	ArmedControl *armed_control() { return armed ? &*armed : nullptr; }

private:
	Rig definition;
	std::vector<Point> points;
	std::vector<PointContacts> hits;
	std::vector<Vec> safe;
	std::vector<double> lengths, limits, motors, targets, target_rates;
	Facts facts;
	std::optional<ArmedControl> armed;
	std::optional<clockwork_compat::World> exact_world;
	void sync_clockwork_exact(bool initial);
	HandPlant plant;
	Vec grip_lambda;
	double overload_time = 0;
	std::array<double, 2> reach_angles{};
	double authority = 1, phase = 0, jump_age = 0;
	bool jump_held = false, jumping = false;
	void measure(Vec gravity, const std::vector<Surface> &terrain);
	void drive(double dt, Vec gravity, const Input &input);
	void drive_armed(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &input);
	void drive_clockwork(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &input);
	void drive_clockwork_physical(double dt, Vec gravity, const std::vector<Surface> &terrain, const Input &input);
	void solve_clockwork_physical_pose(double dt);
	void solve_self_contacts();
	struct CrestFloor { Vec normal; double gap, traction; };
	std::optional<CrestFloor> crest_floor(double dt, Vec up, const std::vector<Surface> &terrain);
	void update_wall(double dt, Vec up, bool standing, bool relaxed, const std::vector<Surface> &terrain);
	void track_armed_pose(double dt, Vec up, const Input &input, const std::vector<Surface> &terrain);
	void solve_joint(int i, double dt);
	void solve_contacts(const std::vector<Surface> &terrain);
	void prepare_plant(const std::vector<Surface> &terrain, const Input &input);
	void solve_plant(double dt);
	void finish_plant(double dt);
	double motor_cap(const Joint &joint, double dt) const;
};

// These two primitives are shared with the focused solver checks.
void solve_distance(Point &a, Point &b, const Link &link, Vec rest_axis, double dt, double &lambda);
Vec slide_disk(Vec start, Vec target, double radius, const std::vector<Surface> &terrain, PointContacts &hits);

} // namespace overhaul
