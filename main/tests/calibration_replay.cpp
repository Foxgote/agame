#include "overhaul/solver.h"
#include "pb2_body.h"

#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct InputRow {
	double move = 0;
	bool jump = false, relax = false, fire = false;
	double aim_x = 0, aim_y = 0;
	bool sample = false;
};

[[noreturn]] void fail(const std::string &message) {
	std::cerr << "ERROR " << message << '\n';
	std::exit(2);
}

std::vector<std::string> csv_fields(const std::string &line) {
	std::vector<std::string> fields;
	std::stringstream stream(line);
	std::string field;
	while (std::getline(stream, field, ',')) {
		if (!field.empty() && field.back() == '\r') field.pop_back();
		fields.push_back(field);
	}
	return fields;
}

bool finite(double value) {
	return std::isfinite(value);
}

double bounded(const std::string &name, const std::string &text, double lo, double hi) {
	char *end = nullptr;
	errno = 0;
	double value = std::strtod(text.c_str(), &end);
	if (errno != 0 || end == text.c_str() || *end != '\0' || !finite(value) || value < lo || value > hi) {
		fail("invalid option " + name + "=" + text);
	}
	return value;
}

bool boolean(const std::string &name, const std::string &text) {
	if (text == "0") return false;
	if (text == "1") return true;
	fail("invalid option " + name + "=" + text);
}

std::array<overhaul::HumanoidPose, overhaul::PoseCount> read_poses(const std::string &path) {
	std::array<overhaul::HumanoidPose, overhaul::PoseCount> poses{};
	std::ifstream file(path);
	if (!file) fail("cannot open POSES.txt");
	for (int row = 0; row < overhaul::PoseCount; ++row) {
		std::string line;
		if (!std::getline(file, line) || line.empty()) fail("POSES.txt must contain exactly 6 rows");
		std::istringstream stream(line);
		for (int point = 0; point < 12; ++point) {
			std::string xs, ys;
			if (!(stream >> xs >> ys)) fail("POSES.txt row has too few coordinates");
			char *ex = nullptr, *ey = nullptr;
			errno = 0;
			double x = std::strtod(xs.c_str(), &ex);
			double y = std::strtod(ys.c_str(), &ey);
			if (errno != 0 || ex == xs.c_str() || *ex != '\0' || ey == ys.c_str() || *ey != '\0' || !finite(x) || !finite(y)) {
				fail("POSES.txt contains invalid coordinates");
			}
			poses[row][point] = { x, y };
		}
		double extra_x, extra_y;
		if (stream >> extra_x >> extra_y) fail("POSES.txt row has too many coordinates");
	}
	std::string extra;
	if (std::getline(file, extra) && !extra.empty()) fail("POSES.txt must contain exactly 6 rows");
	return poses;
}

std::vector<InputRow> read_inputs(const std::string &path) {
	std::ifstream file(path);
	if (!file) fail("cannot open INPUT.csv");
	std::string header;
	if (!std::getline(file, header)) fail("INPUT.csv is empty");
	const std::array<std::string, 7> expected{
		"move", "jump", "relax", "fire", "aim_x", "aim_y", "sample"
	};
	const auto fields = csv_fields(header);
	if (fields.size() != expected.size()) fail("INPUT.csv has invalid header");
	for (size_t i = 0; i < fields.size(); ++i) {
		if (fields[i] != expected[i]) fail("INPUT.csv has invalid header");
	}

	std::vector<InputRow> rows;
	std::string line;
	size_t line_number = 1;
	while (std::getline(file, line)) {
		++line_number;
		if (line.empty()) fail("INPUT.csv contains an empty row");
		const auto values = csv_fields(line);
		if (values.size() != 7) fail("INPUT.csv row " + std::to_string(line_number) + " has invalid column count");

		char *end = nullptr;
		errno = 0;
		double move = std::strtod(values[0].c_str(), &end);
		if (errno != 0 || end == values[0].c_str() || *end != '\0' || !finite(move) || move < -1 || move > 1) {
			fail("INPUT.csv row " + std::to_string(line_number) + " has invalid move");
		}
		if (values[1] != "0" && values[1] != "1") fail("INPUT.csv row " + std::to_string(line_number) + " has invalid jump");
		if (values[2] != "0" && values[2] != "1") fail("INPUT.csv row " + std::to_string(line_number) + " has invalid relax");
		if (values[3] != "0" && values[3] != "1") fail("INPUT.csv row " + std::to_string(line_number) + " has invalid fire");
		double aim_x = std::strtod(values[4].c_str(), &end);
		double aim_y = std::strtod(values[5].c_str(), &end);
		// Reparse each aim field separately so trailing text is rejected.
		errno = 0;
		aim_x = std::strtod(values[4].c_str(), &end);
		if (errno != 0 || end == values[4].c_str() || *end != '\0' || !finite(aim_x)) fail("INPUT.csv has invalid aim_x");
		aim_y = std::strtod(values[5].c_str(), &end);
		if (errno != 0 || end == values[5].c_str() || *end != '\0' || !finite(aim_y)) fail("INPUT.csv has invalid aim_y");
		if (values[6] != "0" && values[6] != "1") fail("INPUT.csv row " + std::to_string(line_number) + " has invalid sample");
		rows.push_back({ move, values[1] == "1", values[2] == "1", values[3] == "1", aim_x, aim_y, values[6] == "1" });
	}
	return rows;
}

double nominal_angle(const overhaul::Vec &from, const overhaul::Vec &to) {
	return std::atan2(to.y - from.y, to.x - from.x);
}

double mean(double a, double b) {
	return (a + b) * .5;
}

} // namespace

int main(int argc, char **argv) {
	if (argc < 3) {
		std::cerr << "usage: calibration_replay INPUT.csv POSES.txt [name=value ...]\n";
		return 2;
	}

	int hz = 120;
	int freefall = 0;
	bool override_clock_lite = false, clock_lite = false, warmup_aim_from_input = false;
	double clock_grip = .6;
	overhaul::ArmedTuning tuning{};
	for (int i = 3; i < argc; ++i) {
		const std::string option(argv[i]);
		const size_t equals = option.find('=');
		if (equals == std::string::npos || equals == 0 || equals + 1 == option.size()) fail("invalid option " + option);
		const std::string name = option.substr(0, equals);
		const std::string text = option.substr(equals + 1);
		if (name == "hz") {
			if (text != "60" && text != "120") fail("hz must be 60 or 120");
			hz = std::stoi(text);
		} else if (name == "freefall") {
			if (text != "0" && text != "1") fail("freefall must be 0 or 1");
			freefall = std::stoi(text);
		} else if (name == "clock_lite") {
			clock_lite = boolean(name, text);
			override_clock_lite = true;
		} else if (name == "clock_grip") {
			clock_grip = bounded(name, text, 0, 1);
		} else if (name == "warmup_aim") {
			warmup_aim_from_input = boolean(name, text);
		} else if (name == "sampled_steering") {
			tuning.sampled_steering = boolean(name, text);
		} else if (name == "mouse_sweep_assist") {
			tuning.mouse_sweep_assist = boolean(name, text);
		} else if (name == "relaxed_region_profile") {
			tuning.relaxed_region_profile = boolean(name, text);
		} else if (name == "mouse_sweep_gain") tuning.mouse_sweep_gain = bounded(name, text, 0, 2);
		else if (name == "turn_speed") tuning.turn_speed = bounded(name, text, 0, 30);
		else if (name == "turn_acceleration") tuning.turn_acceleration = bounded(name, text, 0, 100);
		else if (name == "air_roll_speed") tuning.air_roll_speed = bounded(name, text, 0, 30);
		else if (name == "air_roll_acceleration") tuning.air_roll_acceleration = bounded(name, text, 0, 200);
		else if (name == "forward_air_roll_scale") tuning.forward_air_roll_scale = bounded(name, text, 0, 2);
		else if (name == "air_acceleration") tuning.air_acceleration = bounded(name, text, 0, 1000);
		else if (name == "run_speed") tuning.run_speed = bounded(name, text, 0, 1000);
		else if (name == "run_acceleration") tuning.run_acceleration = bounded(name, text, 0, 10000);
		else if (name == "jump_speed") tuning.jump_speed = bounded(name, text, 0, 1000);
		else if (name == "push_out") tuning.push_out = bounded(name, text, 0, 1000);
		else if (name == "push_up") tuning.push_up = bounded(name, text, 0, 1000);
		else if (name == "shot_boost_speed") tuning.shot_boost_speed = bounded(name, text, 0, 1000);
		else if (name == "ragdoll_pose_retention") tuning.ragdoll_pose_retention = bounded(name, text, 0, 1);
		else if (name == "relax_pelvis_chest_weight") tuning.relax_pelvis_chest_weight = bounded(name, text, 0, 1);
		else if (name == "relax_neck_head_weight") tuning.relax_neck_head_weight = bounded(name, text, 0, 1);
		else if (name == "relax_knee_weight") tuning.relax_knee_weight = bounded(name, text, 0, 1);
		else if (name == "relax_foot_weight") tuning.relax_foot_weight = bounded(name, text, 0, 1);
		else if (name == "relax_free_arm_weight") tuning.relax_free_arm_weight = bounded(name, text, 0, 1);
		else if (name == "relax_weapon_arm_weight") tuning.relax_weapon_arm_weight = bounded(name, text, 0, 1);
		else if (name == "brace_duration") tuning.brace_duration = bounded(name, text, 0, 10);
		else fail("unknown option " + name);
	}

	const auto poses = read_poses(argv[2]);
	const auto rows = read_inputs(argv[1]);

	std::cerr << "hz=" << hz << " freefall=" << freefall
		<< " clock_lite=" << (override_clock_lite ? clock_lite : (hz != 30 && hz > 30))
		<< " clock_grip=" << clock_grip
		<< " warmup_aim=" << warmup_aim_from_input
		<< " mouse_sweep_gain=" << tuning.mouse_sweep_gain
		<< " turn_speed=" << tuning.turn_speed
		<< " turn_acceleration=" << tuning.turn_acceleration
		<< " air_roll_speed=" << tuning.air_roll_speed
		<< " air_roll_acceleration=" << tuning.air_roll_acceleration
		<< " forward_air_roll_scale=" << tuning.forward_air_roll_scale
		<< " air_acceleration=" << tuning.air_acceleration
		<< " run_speed=" << tuning.run_speed
		<< " run_acceleration=" << tuning.run_acceleration
		<< " jump_speed=" << tuning.jump_speed
		<< " push_out=" << tuning.push_out
		<< " push_up=" << tuning.push_up
		<< " shot_boost_speed=" << tuning.shot_boost_speed
		<< " ragdoll_pose_retention=" << tuning.ragdoll_pose_retention
		<< " mouse_sweep_assist=" << tuning.mouse_sweep_assist
		<< " sampled_steering=" << tuning.sampled_steering
		<< " relaxed_region_profile=" << tuning.relaxed_region_profile
		<< " relax_pelvis_chest_weight=" << tuning.relax_pelvis_chest_weight
		<< " relax_neck_head_weight=" << tuning.relax_neck_head_weight
		<< " relax_knee_weight=" << tuning.relax_knee_weight
		<< " relax_foot_weight=" << tuning.relax_foot_weight
		<< " relax_free_arm_weight=" << tuning.relax_free_arm_weight
		<< " relax_weapon_arm_weight=" << tuning.relax_weapon_arm_weight
		<< " brace_duration=" << tuning.brace_duration << '\n';

	const double dt = 1.0 / hz;
	const overhaul::Vec armed_gravity{ 0, 720 };
	std::vector<overhaul::Surface> floor;
	pb2::Room room;
	if (!freefall) {
		floor.push_back({ { -3000, 650 }, { 3000, 650 } });
		room.push_back({ -3000, 650, 6000, 3000 });
	}
	overhaul::Body armed(overhaul::humanoid());
	armed.enable_armed();
	armed.set_poses(poses);
	armed.armed_control()->tuning = tuning;
	const overhaul::Vec armed_origin = freefall ? overhaul::Vec{ 640, 360 } : overhaul::Vec{ 0, 615 };
	armed.reset(armed_origin);

	const pb2::Vec pb2_origin = freefall ? pb2::Vec{ 640, 360 } : pb2::Vec{ 0, 650 };
	pb2::Body clock(pb2_origin);
	clock.tick_scale = 30.0 / hz;
	clock.lite = override_clock_lite ? clock_lite : (hz != 30 && hz > 30);
	pb2::Body distant({ 8000, 8000 });
	const pb2::Vec default_aim = freefall ? pb2::Vec{ 641, 360 } : pb2::Vec{ 1, 650 };
	const pb2::Vec warmup_aim = warmup_aim_from_input && !rows.empty()
			? pb2::Vec{ rows.front().aim_x, rows.front().aim_y }
			: default_aim;

	const pb2::Controls idle{};
	overhaul::Input idle_armed{};
	if (warmup_aim_from_input && !rows.empty()) {
		idle_armed.cursor = { warmup_aim.x, warmup_aim.y };
	}
	for (int warmup = 0; warmup < 3 * hz; ++warmup) {
		armed.step(dt, armed_gravity, floor, idle_armed);
		clock.integrate(room, false);
		clock.solve(room);
		pb2::Controls pb_idle{};
		pb_idle.aim = warmup_aim;
		pb_idle.grip = clock_grip;
		pb_idle.move = 0;
		pb_idle.jump = pb_idle.crouch = pb_idle.fall = pb_idle.fire = pb_idle.blades = false;
		clock.control(pb_idle, room, { &distant, &distant });
		if (hz > 30) clock.constrain_atom_motion(room);
	}

	std::cout << "tick,"
		<< "armed_x,armed_y,armed_vx,armed_vy,armed_spin,armed_angle,armed_support,armed_phase,armed_stretch,"
		<< "armed_hip_x,armed_hip_y,armed_chest_x,armed_chest_y,armed_head_x,armed_head_y,"
		<< "armed_foot_x,armed_foot_y,armed_hand_x,armed_hand_y,"
		<< "armed_neck_x,armed_neck_y,armed_free_knee_x,armed_free_knee_y,"
		<< "armed_free_foot_x,armed_free_foot_y,armed_lead_knee_x,armed_lead_knee_y,"
		<< "armed_lead_foot_x,armed_lead_foot_y,armed_free_elbow_x,armed_free_elbow_y,"
		<< "armed_free_hand_x,armed_free_hand_y,armed_weapon_elbow_x,armed_weapon_elbow_y,"
		<< "armed_weapon_hand_x,armed_weapon_hand_y,"
		<< "clock_root_x,clock_root_y,clock_vx,clock_vy,clock_mean_x,clock_mean_y,"
		<< "clock_toe_x,clock_toe_y,clock_body_x,clock_body_y,clock_head_x,clock_head_y,"
		<< "clock_leg_x,clock_leg_y,clock_arm_x,clock_arm_y,clock_angle,clock_stand,clock_stability\n";

	std::cout << std::setprecision(17);
	bool previous_fire = false;
	pb2::Vec held_aim = warmup_aim;
	for (size_t tick = 0; tick < rows.size(); ++tick) {
		const InputRow &row = rows[tick];
		if (row.sample) held_aim = { row.aim_x, row.aim_y };

		overhaul::Input in;
		in.move = row.move;
		in.jump = row.jump;
		in.relax = row.relax;
		in.cursor = { held_aim.x, held_aim.y };
		in.cursor_updated = row.sample;

		if (row.fire && !previous_fire) {
			const auto *state = armed.armed_state();
			if (state) {
				const auto &particles = armed.particles();
				const overhaul::Vec chest = particles[1].p;
				const overhaul::Vec direction = (in.cursor - chest).unit();
				armed.apply_shot_boost(direction, { 0, -1 });
			}
		}
		armed.step(dt, armed_gravity, floor, in);
		previous_fire = row.fire;

		pb2::Controls controls;
		controls.move = row.move;
		controls.jump = row.jump;
		controls.crouch = false;
		controls.fall = row.relax;
		controls.fire = row.fire;
		controls.blades = false;
		controls.aim = held_aim;
		controls.grip = clock_grip;
		clock.integrate(room, false);
		clock.solve(room);
		clock.control(controls, room, { &distant, &distant });
		if (hz > 30) clock.constrain_atom_motion(room);

		const auto &particles = armed.particles();
		const auto *state = armed.armed_state();
		pb2::Vec centroid{};
		for (int i = 0; i < pb2::COUNT; ++i) {
			centroid += clock.atoms[i].pos;
		}
		centroid = centroid * (1.0 / pb2::COUNT);

		const overhaul::Vec hip = particles[0].p;
		const overhaul::Vec chest = particles[1].p;
		const overhaul::Vec head = particles[3].p;
		const overhaul::Vec foot = particles[7].p;
		const overhaul::Vec hand = particles[11].p;
		const pb2::Vec leg{ mean(clock.atoms[pb2::LEG1].pos.x, clock.atoms[pb2::LEG2].pos.x),
							mean(clock.atoms[pb2::LEG1].pos.y, clock.atoms[pb2::LEG2].pos.y) };
		const pb2::Vec arm{ mean(clock.atoms[pb2::ARM1].pos.x, clock.atoms[pb2::ARM2].pos.x),
							mean(clock.atoms[pb2::ARM1].pos.y, clock.atoms[pb2::ARM2].pos.y) };

		const double clock_vx = clock.velocity.x * 30;
		const double clock_vy = clock.velocity.y * 30;
		const double clock_angle = nominal_angle(
			overhaul::Vec{ clock.atoms[pb2::TOE].pos.x, clock.atoms[pb2::TOE].pos.y },
			overhaul::Vec{ clock.atoms[pb2::BODY].pos.x, clock.atoms[pb2::BODY].pos.y });

		std::cout << tick << ','
			<< armed.state().center.x << ',' << armed.state().center.y << ','
			<< armed.state().velocity.x << ',' << armed.state().velocity.y << ','
			<< armed.state().spin << ',' << armed.state().orientation << ','
			<< (armed.state().supported ? 1 : 0) << ','
			<< static_cast<int>(state->phase) << ',' << armed.state().max_stretch << ','
			<< hip.x << ',' << hip.y << ',' << chest.x << ',' << chest.y << ','
			<< head.x << ',' << head.y << ',' << foot.x << ',' << foot.y << ','
			<< hand.x << ',' << hand.y << ','
			<< particles[2].p.x << ',' << particles[2].p.y << ','
			<< particles[4].p.x << ',' << particles[4].p.y << ','
			<< particles[5].p.x << ',' << particles[5].p.y << ','
			<< particles[6].p.x << ',' << particles[6].p.y << ','
			<< particles[7].p.x << ',' << particles[7].p.y << ','
			<< particles[8].p.x << ',' << particles[8].p.y << ','
			<< particles[9].p.x << ',' << particles[9].p.y << ','
			<< particles[10].p.x << ',' << particles[10].p.y << ','
			<< particles[11].p.x << ',' << particles[11].p.y << ','
			<< clock.pos.x << ',' << clock.pos.y << ',' << clock_vx << ',' << clock_vy << ','
			<< centroid.x << ',' << centroid.y << ','
			<< clock.atoms[pb2::TOE].pos.x << ',' << clock.atoms[pb2::TOE].pos.y << ','
			<< clock.atoms[pb2::BODY].pos.x << ',' << clock.atoms[pb2::BODY].pos.y << ','
			<< clock.atoms[pb2::HEAD_END].pos.x << ',' << clock.atoms[pb2::HEAD_END].pos.y << ','
			<< leg.x << ',' << leg.y << ',' << arm.x << ',' << arm.y << ','
			<< clock_angle << ',' << (clock.stand ? 1 : 0) << ',' << clock.stability << '\n';
	}
	return 0;
}
