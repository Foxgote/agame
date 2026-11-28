#include "atom_sandbox.h"
#include "switchyard_armory.h"
#include <algorithm>
#include <godot_cpp/classes/canvas_item_material.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/xml_parser.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;
using namespace pb2;
namespace {
Vector2 screen(Vec v) {
	return Vector2(v.x, v.y);
}
constexpr const char *BONE_NAMES[] = { "toe", "leg1", "leg2", "arm1", "arm2", "body", "head_start", "head_end" };
struct Ballistics {
	double power, speed, spread, grip;
	int count;
};
constexpr int BNG_LIFETIME = 45; // maxbulletlife 30 times the class-five multiplier.
// Slot seven uses the campaign's upgrade-three CS-BNG.
constexpr Ballistics GUNS[] = { { 1.3, 60, .1, .9, 1 }, { .6, 60, .08, 1, 1 }, { .7, 60, .05, .6, 1 },
	{ 1.1, 60, .2, .9, 3 }, { 5, 60, 0, .4, 1 }, { 1, 60, .1, .7, 1 }, { 4, 30, .02, .6, 1 }, { 4, 60, 0, .4, 1 }, { 2.5, 25, .1, .6, 1 } };
} //namespace
void ClockSandbox::_enter_tree() {
	Engine *engine = Engine::get_singleton();
	if (!engine->is_editor_hint()) {
		previous_hz = engine->get_physics_ticks_per_second();
		previous_max_steps = engine->get_max_physics_steps_per_frame();
		int hz = 30 * steps_per_reference_tick();
		engine->set_physics_ticks_per_second(hz);
		engine->set_max_physics_steps_per_frame(std::max(previous_max_steps, int(std::ceil(double(previous_max_steps) * hz / previous_hz))));
	}
}
void ClockSandbox::_exit_tree() {
	if (previous_hz) {
		Engine::get_singleton()->set_physics_ticks_per_second(previous_hz);
		Engine::get_singleton()->set_max_physics_steps_per_frame(previous_max_steps);
		previous_hz = 0;
	}
}
void AtomSandbox::_bind_methods() {
	ClassDB::bind_method(D_METHOD("reset_sandbox"), &AtomSandbox::reset_sandbox);
	ClassDB::bind_method(D_METHOD("advance_tick", "move", "jump", "crouch", "fall", "fire", "aim"), &AtomSandbox::advance_tick);
	ClassDB::bind_method(D_METHOD("advance_clock", "delta"), &AtomSandbox::advance_clock);
	ClassDB::bind_method(D_METHOD("body_state", "index"), &AtomSandbox::body_state);
	ClassDB::bind_method(D_METHOD("equip", "slot"), &AtomSandbox::equip);
	ClassDB::bind_method(D_METHOD("record"), &AtomSandbox::record);
}
void AtomSandbox::_ready() {
	auto texture = [](const String &path) -> Ref<Texture2D> {
		if (ResourceLoader::get_singleton()->exists(path)) {
			return ResourceLoader::get_singleton()->load(path);
		}
		Ref<Image> image = Image::load_from_file(path);
		return image.is_valid() ? Ref<Texture2D>(ImageTexture::create_from_image(image)) : Ref<Texture2D>();
	};
	skin = texture("res://assets/pb2/atom_skin.png");
	gun_sprites = texture("res://assets/pb2/guns.png");
	const char *parts[] = { "milkyheadback", "milkyeyeopen", "milkytorso", "milkydowntorso", "milkyuparm", "mildownarm",
		"milkyhandf", "milkyhandb", "milkythigh", "milkycrus", "milkyfoot", "milkytail" };
	for (int i = 0; i < PART_COUNT; ++i) {
		milky_parts[i] = texture(String("res://assets/milky/") + parts[i] + ".png");
	}
	orb = texture("res://assets/pb2/bng_orb.png");
	blast_atlas = texture("res://assets/pb2/bng_blast.png");
	bng_gun = texture("res://assets/pb2/bng_gun.png");
	bng_fire = Object::cast_to<AudioStreamPlayer>(get_node_or_null("BngFire"));
	bng_impact = Object::cast_to<AudioStreamPlayer>(get_node_or_null("BngImpact"));
	glow = memnew(Node2D);
	Ref<CanvasItemMaterial> material;
	material.instantiate();
	material->set_blend_mode(CanvasItemMaterial::BLEND_MODE_ADD);
	glow->set_material(material);
	add_child(glow);
	glow->connect("draw", callable_mp(this, &AtomSandbox::draw_bng_effects));
	Ref<XMLParser> parser;
	parser.instantiate();
	ERR_FAIL_COND_MSG(parser->open("res://assets/pb2/switchyard.xml") != OK, "Cannot open the shared PB2 room.");
	size_t actor = 0;
	while (parser->read() == OK) {
		if (parser->get_node_type() != XMLParser::NODE_ELEMENT) {
			continue;
		}
		String name = parser->get_node_name();
		auto value = [&](const String &key) { return parser->get_named_attribute_value(key).to_float(); };
		if (name == "box") {
			room.push_back({ value("x"), value("y"), value("w"), value("h") });
		}
		if ((name == "player" || name == "enemy") && actor < spawns.size()) {
			spawns[actor++] = { value("x"), value("y") };
		}
	}
	ERR_FAIL_COND_MSG(actor != spawns.size() || room.empty(), "Invalid Switchyard room geometry or actor list.");
	reset_sandbox();
}
void AtomSandbox::reset_sandbox() {
	if (capture.is_valid()) {
		record();
	}
	for (size_t i = 0; i < bodies.size(); ++i) {
		bodies[i] = Body(spawns[i]);
		bodies[i].tick_scale = 1.0 / steps_per_reference_tick();
		bodies[i].lite = steps_per_reference_tick() == 1;
	}
	// Defaults observed on normal difficulty in the original custom-map player.
	bodies[0].hp = bodies[0].max_hp = 500;
	bodies[0].limb_hp.fill(420);
	slot = 1;
	tick = 0;
	shots = 0;
	impacts = 0;
	accumulator = 0;
	cooldown = {};
	rounds.clear();
	trails.clear();
	blasts.clear();
	if (bng_fire) {
		bng_fire->stop();
	}
	if (bng_impact) {
		bng_impact->stop();
	}
	if (glow) {
		glow->queue_redraw();
	}
	pending_fire = false;
	previous_fire = false;
	pending_jump = false;
	pending_fall = false;
	queue_redraw();
}
void AtomSandbox::equip(int weapon) {
	slot = std::clamp(weapon, 0, 9);
}
void AtomSandbox::_unhandled_input(const Ref<InputEvent> &event) {
	Ref<InputEventKey> key = event;
	if (key.is_valid() && key->is_pressed() && !key->is_echo()) {
		Key code = key->get_physical_keycode();
		if (code >= KEY_0 && code <= KEY_9) {
			equip(code - KEY_0);
		}
		if (code == KEY_QUOTELEFT) {
			equip(0);
		}
		if (code == KEY_H) {
			overlay = !overlay;
		}
		if (code == KEY_M) {
			milky = !milky;
		}
		if (code == KEY_F) {
			hostile = !hostile;
		}
		if (code == KEY_R) {
			reset_sandbox();
		}
		if (code == KEY_P) {
			record();
		}
		if (code == KEY_SPACE || code == KEY_W || code == KEY_UP) {
			pending_jump = true;
		}
		if (code == KEY_X && steps_per_reference_tick() > 1) {
			pending_fall = true;
		}
	}
	Ref<InputEventMouseButton> mouse = event;
	if (mouse.is_valid() && mouse->is_pressed()) {
		if (mouse->get_button_index() == MOUSE_BUTTON_LEFT) {
			pending_fire = true;
		}
		if (mouse->get_button_index() == MOUSE_BUTTON_WHEEL_UP) {
			equip((slot + 1) % 10);
		}
		if (mouse->get_button_index() == MOUSE_BUTTON_WHEEL_DOWN) {
			equip((slot + 9) % 10);
		}
	}
}
void AtomSandbox::_physics_process(double dt) {
	advance_clock(dt);
}
void AtomSandbox::advance_clock(double dt) {
	Input *input = Input::get_singleton();
	auto held = [&](Key k) { return input->is_physical_key_pressed(k); };
	const double step_seconds = 1.0 / (30 * steps_per_reference_tick());
	accumulator += dt;
	while (accumulator + 1e-10 >= step_seconds) {
		accumulator -= step_seconds;
		double move = int(held(KEY_D) || held(KEY_RIGHT)) - int(held(KEY_A) || held(KEY_LEFT));
		advance_tick(move, pending_jump || held(KEY_W) || held(KEY_SPACE) || held(KEY_UP), held(KEY_S) || held(KEY_DOWN),
				pending_fall || held(KEY_X), pending_fire || input->is_mouse_button_pressed(MOUSE_BUTTON_LEFT), get_local_mouse_position());
		pending_jump = pending_fire = pending_fall = false;
	}
}

void AtomSandbox::fire(int owner, int weapon, Vec target) {
	Body &body = bodies[owner];
	int &reload = cooldown[owner][weapon];
	if (body.hp <= 0 || reload > 0) {
		return;
	}
	Vec aim = (target - body.atoms[BODY].pos).unit();
	if (aim.length() == 0) {
		return;
	}
	if (weapon == 0) {
		rounds.push_back({ body.atoms[BODY].pos, aim * 10, owner, 0, 6 * steps_per_reference_tick(), 2, 3.5, 1, 0, false });
		reload = 8;
	} else {
		const auto &spec = GUNS[weapon - 1];
		const auto &gun = switchyard::WEAPONS[weapon - 1];
		Vec origin = body.atoms[ARM2].pos;
		if (weapon == 7) {
			origin += aim * 25;
		}
		// The barrel cannot reach through a thin block at point blank range.
		for (Box b : room) {
			if (trace_box(body.atoms[BODY].pos, origin - body.atoms[BODY].pos, b) <= 1) {
				origin = body.atoms[BODY].pos;
			}
		}
		for (int pellet = 0; pellet < spec.count; ++pellet) {
			double sample = std::fmod((shots + 1) * .61803398875 + pellet * .38196601125, 1.0);
			double spread = spec.spread * ((pellet + sample) / spec.count - .5);
			rounds.push_back({ origin, aim.rotated(spread) * spec.speed, owner, weapon, (weapon == 7 ? BNG_LIFETIME : 60) * steps_per_reference_tick(), gun.radius * .5,
					spec.power, 1, weapon == 7 ? 44 * spec.power : (weapon == 9 ? 50 * spec.power : 0), gun.beam });
		}
		if (weapon == 7) {
			if (bng_fire) {
				bng_fire->play();
			}
			reload = 58;
			// PlayerLogic caps per-pellet recoil at three and distributes it across the rig.
			Vec kick = rounds.back().velocity.unit() * -3;
			body.atoms[ARM1].velocity += kick * 5 + Vec{ 0, -9 };
			body.atoms[ARM2].velocity += kick * 5;
			body.atoms[BODY].velocity += kick * 2;
			for (Bone i : { TOE, HEAD_START, HEAD_END }) {
				body.atoms[i].velocity += kick;
			}
		} else {
			reload = std::max(1, int(std::round(gun.cooldown * 30)));
		}
		double power = spec.power * spec.count;
		if (body.stability > 0 && (!body.stand || power > 5)) {
			body.velocity -= aim * (power * .2);
		}
	}
	reload *= steps_per_reference_tick();
	++shots;
}

void AtomSandbox::projectiles() {
	const int steps = steps_per_reference_tick();
	for (Blast &blast : blasts) {
		blast.frame += 2;
	}
	blasts.erase(std::remove_if(blasts.begin(), blasts.end(), [steps](const Blast &b) { return b.frame >= 28 * steps; }), blasts.end());
	for (auto &trail : trails) {
		--trail.ticks;
	}
	trails.erase(std::remove_if(trails.begin(), trails.end(), [](const Trail &t) { return t.ticks <= 0; }), trails.end());
	for (auto it = rounds.begin(); it != rounds.end();) {
		Round &r = *it;
		Vec travel = r.beam ? r.velocity.unit() * 1800 : r.velocity * (1.0 / steps);
		double closest = 2;
		int victim = -1, bone = -1;
		bool connector = false;
		for (Box b : room) {
			closest = std::min(closest, trace_box(r.p, travel, b, r.radius));
		}
		for (int id = 0; id < int(bodies.size()); ++id) {
			if (id == r.owner) {
				continue;
			}
			for (int i = 0; i < COUNT; ++i) {
				const auto &a = bodies[id].atoms[i];
				double f = trace_circle(r.p, travel, a.pos, a.radius + r.radius);
				if (f < closest) {
					closest = f;
					victim = id;
					bone = i;
					connector = false;
				}
			}
			for (const BodySegment &segment : bodies[id].segments()) {
				double f = trace_capsule(r.p, travel, segment, r.radius);
				if (f < closest) {
					closest = f;
					victim = id;
					bone = segment.limb;
					connector = true;
				}
			}
		}
		Vec end = r.p + travel * std::min(1.0, closest);
		if (closest <= 1) {
			++impacts;
			if (victim >= 0) {
				bodies[victim].hit(bone, end, r.velocity, r.power, r.knockback, room);
				bodies[victim].last_hit_connector = connector;
			}
			if (r.blast > 0) {
				bool rocket = r.slot == 9;
				Vec origin = end - r.velocity * (rocket || victim >= 0 ? .5 : 1);
				if (r.slot == 7) {
					blasts.push_back({ end - r.velocity * .5, 0, std::fmod(tick * 2.399963, 6.283185) });
					if (bng_impact) {
						bng_impact->play();
					}
				}
				for (auto &body : bodies) {
					body.blast(origin, r.blast, r.power * (rocket ? 5 : 3), r.power * (rocket ? 40 : 35), room);
				}
			}
		} else if (r.slot == 7 && r.life <= (BNG_LIFETIME - 3) * steps && (r.life - 1) % steps == 0) {
			for (Body &body : bodies) {
				body.blast(end, 80, .5 * r.power, 15 * r.power, room);
			}
		}
		trails.push_back({ r.p, end, r.slot, (r.beam ? 4 : 2) * steps, closest <= 1 ? r.blast : 0 });
		r.p = end;
		if (r.slot == 9) {
			r.velocity = r.velocity * (steps == 1 ? 1.02 : std::pow(1.02, 1.0 / steps));
		}
		if (closest <= 1 || --r.life <= 0 || r.beam) {
			it = rounds.erase(it);
		} else {
			++it;
		}
	}
}

void AtomSandbox::advance_tick(double move, bool jump, bool duck, bool fall, bool trigger, Vector2 aim) {
	++tick;
	for (auto &inventory : cooldown) {
		for (int &reload : inventory) {
			reload = std::max(0, reload - 1);
		}
	}
	std::array<Controls, 3> inputs{};
	inputs[0] = { std::clamp(move, -1.0, 1.0), jump, duck, fall, trigger, slot == 0, { aim.x, aim.y } };
	for (int id = 1; id < 3; ++id) {
		inputs[id].aim = bodies[0].atoms[BODY].pos;
		inputs[id].fire = hostile && bodies[0].hp > 0 && (tick + id * 17 * steps_per_reference_tick()) % (42 * steps_per_reference_tick()) == 0;
	}
	// MainTimeline runs Physics (including Physics2), BulletLogic, then PlayerLogic.
	for (size_t i = 0; i < bodies.size(); ++i) {
		bool predict = bodies[i].lite && (i % 2 == size_t((tick - 1) % 2));
		if (!predict) {
			for (size_t j = i + 1; j < bodies.size(); ++j) {
				collide_bodies(bodies[i], bodies[j]);
			}
		}
		bodies[i].integrate(room, predict);
	}
	for (Body &body : bodies) {
		body.solve(room);
	}
	projectiles();
	for (int id = 0; id < 3; ++id) {
		int weapon = id == 0 ? slot : 1;
		if (inputs[id].fire && (id != 0 || !previous_fire || weapon == 0 || weapon == 7 || switchyard::WEAPONS[weapon - 1].automatic)) {
			fire(id, weapon, inputs[id].aim);
		}
		inputs[id].grip = weapon ? GUNS[weapon - 1].grip : 1;
		bodies[id].control(inputs[id], room, { &bodies[(id + 1) % 3], &bodies[(id + 2) % 3] });
	}
	previous_fire = trigger;
	if (steps_per_reference_tick() > 1) {
		for (Body &body : bodies) {
			body.constrain_atom_motion(room);
		}
	}
	if (glow) {
		glow->queue_redraw();
	}
	if (capture.is_valid()) {
		capture_tick(inputs);
	}
	queue_redraw();
}

Dictionary AtomSandbox::body_state(int index) const {
	Dictionary state;
	if (index < 0 || index >= int(bodies.size())) {
		return state;
	}
	const Body &b = bodies[index];
	PackedVector2Array positions, velocities;
	for (const Atom &a : b.atoms) {
		positions.push_back(screen(a.pos));
		velocities.push_back(screen(a.velocity));
	}
	state["atoms"] = positions;
	state["atom_velocity"] = velocities;
	PackedVector2Array connectors;
	for (const BodySegment &segment : b.segments()) {
		connectors.push_back(screen(segment.from));
		connectors.push_back(screen(segment.to));
	}
	state["segments"] = connectors;
	state["lite_physics"] = b.lite;
	state["predicted_atoms"] = b.predicted;
	state["connector_contacts"] = b.connector_contacts;
	state["skin"] = index == 0 && milky ? "Milky" : "PB2";
	state["bng_blasts"] = int(blasts.size());
	state["position"] = screen(b.pos);
	state["velocity"] = screen(b.velocity);
	state["hp"] = b.hp;
	state["stability"] = b.stability;
	state["grounded"] = b.stand;
	state["tick"] = tick;
	state["physics_hz"] = 30 * steps_per_reference_tick();
	state["seconds"] = double(tick) / (30 * steps_per_reference_tick());
	state["shots"] = shots;
	state["impacts"] = impacts;
	state["last_hit"] = b.last_hit;
	state["last_hit_connector"] = b.last_hit_connector;
	state["last_impact"] = screen(b.last_impact);
	state["hit_count"] = b.shot_hits;
	state["wall_hits"] = b.wall_hits;
	state["wall_kicks"] = b.kicks;
	state["ledge_steps"] = b.ledges;
	state["slot"] = index == 0 ? slot : 1;
	state["crouch"] = b.sit;
	state["boost"] = b.boost;
	return state;
}
String AtomSandbox::record() {
	if (capture.is_valid()) {
		String path = capture->get_path();
		capture->flush();
		capture.unref();
		status = "Saved in user://captures";
		UtilityFunctions::print("Atom capture: ", path);
		return path;
	}
	String dir = ProjectSettings::get_singleton()->globalize_path("user://captures");
	if (DirAccess::make_dir_recursive_absolute(dir) != OK) {
		status = "Cannot create capture directory";
		return {};
	}
	String prefix = steps_per_reference_tick() == 1 ? "atoms-" : "clock120-";
	String path = dir.path_join(prefix + Time::get_singleton()->get_datetime_string_from_system().replace(":", "-") + "-" +
			String::num_uint64(Time::get_singleton()->get_ticks_usec()) + ".csv");
	capture = FileAccess::open(path, FileAccess::WRITE);
	if (capture.is_null()) {
		status = "Cannot open capture";
		return {};
	}
	capture->store_csv_line({ "tick", "actor", "atom", "x", "y", "vx_per_tick", "vy_per_tick", "root_x", "root_y", "root_vx", "root_vy",
			"health", "stability", "grounded", "move", "jump", "duck", "x_fall", "fire", "aim_x", "aim_y", "weapon", "body_hits", "last_hit_atom", "wall_contacts", "total_shots", "total_impacts",
			"torso_hp", "head_hp", "legs_hp", "arms_hp", "crouch", "side", "blade_boost", "wall_kicks", "ledge_steps", "lite_physics", "predicted_atoms", "last_hit_connector", "last_impact_x", "last_impact_y", "physics_hz", "seconds", "movement_revision" });
	status = "Recording";
	return path;
}
void AtomSandbox::capture_tick(const std::array<Controls, 3> &inputs) {
	for (int id = 0; id < 3; ++id) {
		const Body &b = bodies[id];
		const Controls &in = inputs[id];
		for (int j = 0; j < COUNT; ++j) {
			const Atom &a = b.atoms[j];
			if (!capture->store_csv_line({ String::num_int64(tick), String::num_int64(id), BONE_NAMES[j],
						String::num(a.pos.x, 6), String::num(a.pos.y, 6), String::num(a.velocity.x * b.tick_scale, 6), String::num(a.velocity.y * b.tick_scale, 6),
						String::num(b.pos.x, 6), String::num(b.pos.y, 6), String::num(b.velocity.x * b.tick_scale, 6), String::num(b.velocity.y * b.tick_scale, 6),
						String::num(b.hp, 4), String::num(b.stability, 5), String::num_int64(b.stand), String::num(in.move, 0),
						String::num_int64(in.jump), String::num_int64(in.crouch), String::num_int64(in.fall), String::num_int64(in.fire),
						String::num(in.aim.x, 3), String::num(in.aim.y, 3), String::num_int64(id ? 1 : slot), String::num_int64(b.shot_hits),
						b.last_hit < 0 ? "" : BONE_NAMES[b.last_hit], String::num_int64(b.wall_hits), String::num_int64(shots), String::num_int64(impacts),
						String::num(b.limb_hp[0], 4), String::num(b.limb_hp[1], 4), String::num(b.limb_hp[2], 4), String::num(b.limb_hp[3], 4),
						String::num(b.sit, 4), String::num(b.side, 0), String::num(b.boost, 4), String::num_int64(b.kicks), String::num_int64(b.ledges),
						String::num_int64(b.lite), String::num_int64(b.predicted),
						String::num_int64(b.last_hit_connector), String::num(b.last_impact.x, 4), String::num(b.last_impact.y, 4),
						String::num_int64(30 * steps_per_reference_tick()), String::num(double(tick) / (30 * steps_per_reference_tick()), 8),
						String::num_int64(steps_per_reference_tick() == 1 ? 1 : CLOCK_MOVEMENT_REVISION) })) {
				capture.unref();
				status = "Capture write failed";
				return;
			}
		}
	}
}
