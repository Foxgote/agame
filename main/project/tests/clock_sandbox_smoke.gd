extends SceneTree

const SCENE := preload("res://clock_sandbox.tscn")
var failures := 0
var sandbox: Node

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func step(move := 0.0, jump := false, fall := false, fire := false, aim := Vector2(106, 700)) -> void:
	sandbox.advance_tick(move, jump, false, fall, fire, aim)

func key(code: Key, down: bool) -> void:
	var event := InputEventKey.new()
	event.keycode = code
	event.physical_keycode = code
	event.pressed = down
	Input.parse_input_event(event)
	Input.flush_buffered_events()

func _initialize() -> void:
	call_deferred("run")

func check_running_and_jumping() -> void:
	for slot in [7, 0]:
		sandbox.reset_sandbox()
		sandbox.equip(slot)
		for i in 60: step()
		var start: Vector2 = sandbox.body_state(0).position
		for i in 32: step(1)
		var running: Dictionary = sandbox.body_state(0)
		var reference_run := 37.05 if slot == 7 else 43.16
		check(absf(running.position.x - start.x - reference_run) < 3, "flat running distance after 8 reference ticks")
		for hold_ticks in [4, 32]:
			sandbox.reset_sandbox()
			sandbox.equip(slot)
			for i in 60: step()
			var floor_y: float = sandbox.body_state(0).position.y
			var apex := floor_y
			var landing := 0
			for i in 240:
				step(0, i < hold_ticks)
				var state: Dictionary = sandbox.body_state(0)
				apex = minf(apex, state.position.y)
				if apex < floor_y - 2 and state.grounded and state.velocity.y >= 0 and state.position.y >= floor_y - 1:
					landing = i + 1
					break
			# Measurements from the same inputs on level ground in the 30 Hz scene.
			var height := 15.0 if slot == 7 else 19.0
			var flight := 10 if slot == 7 else 11
			if hold_ticks > 4:
				height = 84.0 if slot == 7 else 125.0
				flight = 37 if slot == 7 else 45
			check(absf(floor_y - apex - height) < 1, "tap/held jump height with slot %s" % slot)
			check(absi(landing - flight * 4) <= 4, "tap/held landing within one reference tick")

func check_ledge_walkoff() -> void:
	sandbox.reset_sandbox()
	sandbox.equip(7)
	for i in 60: step()
	for i in 32: step(1)
	var on_platform := false
	for i in 150:
		step(1, i < 24)
		var state: Dictionary = sandbox.body_state(0)
		if state.grounded and absf(state.position.y - 555) < 1:
			on_platform = true
			break
	check(on_platform, "reached the first floating platform")
	if not on_platform: return
	for i in 60: step()

	var edge: Dictionary = sandbox.body_state(0)
	for i in 180:
		step(-1)
		var current: Dictionary = sandbox.body_state(0)
		if not current.grounded: break
		edge = current
	# The left face is x=330, with 10 px of foot clearance. The trailing
	# foot should still contribute drive as the root passes x=320.
	check(edge.position.x < 318 and edge.velocity.x < -3, "carried running speed past the ledge")
	for i in 35: step(-1 if i < 12 else 0)
	var after: Dictionary = sandbox.body_state(0)
	var displacement: Vector2 = after.position - edge.position
	check(not after.grounded and absf(displacement.x - edge.velocity.x * 9) < 1, "held then released direction keeps sideways carry")
	check(absf(displacement.y - 18) < 3, "walk-off follows the measured falling arc after 0.30 seconds")

func run() -> void:
	var old_hz := Engine.physics_ticks_per_second
	var old_limit := Engine.max_physics_steps_per_frame
	sandbox = SCENE.instantiate()
	# This test fast-forwards physics. The orbital smoke test covers audio playback.
	sandbox.get_node("BngFire").free()
	sandbox.get_node("BngImpact").free()
	root.add_child(sandbox)
	check(Engine.physics_ticks_per_second == 120, "scene sets Godot's physics clock")
	# Exercise the actual engine callback before testing explicit time slices.
	await physics_frame
	var first: int = sandbox.body_state(0).tick
	for i in 24: await physics_frame
	check(sandbox.body_state(0).tick - first == 24, "one simulation step per engine physics frame")
	sandbox.set_physics_process(false)
	var reference := PackedVector2Array()
	for fps in [30, 60, 120, 144]:
		sandbox.reset_sandbox()
		key(KEY_D, true)
		for i in range(fps / 2):
			sandbox.advance_clock(1.0 / fps)
		key(KEY_D, false)
		key(KEY_X, true)
		for i in range(fps / 2):
			sandbox.advance_clock(1.0 / fps)
		key(KEY_X, false)
		var state: Dictionary = sandbox.body_state(0)
		check(state.tick == 120 and is_equal_approx(state.seconds, 1), "one second at %s FPS" % fps)
		check(not state.predicted_atoms and not state.lite_physics, "solves every tick")
		check(state.stability < 0 and state.atoms[5].x > 125, "recorded input reaches the physical body")
		check(reference.is_empty() or state.atoms == reference, "pose independent of frame grouping")
		reference = state.atoms

	check_running_and_jumping()
	check_ledge_walkoff()
	sandbox.reset_sandbox()
	sandbox.equip(0)
	for i in 60: step()
	var floor_y: float = sandbox.body_state(0).atoms[5].y
	step(1, true)
	for i in 12: step(1, false, false, true, Vector2(650, 130))
	var before: Dictionary = sandbox.body_state(0)
	step(1, false, true, true, Vector2(650, 130))
	var entered: Dictionary = sandbox.body_state(0)
	check(entered.stability < 0 and entered.atoms[5].y < floor_y - 10, "blade jump enters airborne X")
	for i in 24: step(1, false, true, true, Vector2(650, 130))
	var carried: Vector2 = sandbox.body_state(0).atoms[5] - before.atoms[5]
	check(carried.x > 0 and carried.y < -10, "boost carries the ragdoll forward and up")

	sandbox.reset_sandbox()
	sandbox.equip(7)
	for i in 60: step()
	step(0, true, false, true)
	var blast := false
	var highest := floor_y
	var escaped := false
	for i in 231:
		step(0, false, true, true)
		var state: Dictionary = sandbox.body_state(0)
		blast = blast or state.bng_blasts > 0
		highest = minf(highest, state.atoms[5].y)
		for p in state.atoms:
			escaped = escaped or p.y > 646.01 or p.y < 107.99 or p.x < 33.99 or p.x > 1246.01
	check(blast and floor_y - highest > 20, "downward BNG shot boosts the ragdoll")
	check(not escaped, "boosted body stays within the room")
	check(sandbox.body_state(0).shots == 1, "BNG cooldown lasts 58 reference ticks")
	step(0, false, true, true)
	check(sandbox.body_state(0).shots == 2, "BNG can fire again after 232 clock steps")

	var path: String = sandbox.record()
	for i in 4: step()
	check(sandbox.record() == path and path.get_file().begins_with("clock120-"), "separate clock capture")
	var checkout := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	check(path.begins_with(checkout.path_join("captures")),
			"clock capture is saved in the repository captures folder")
	var csv := FileAccess.open(path, FileAccess.READ)
	if csv:
		var header := csv.get_csv_line()
		var row_count := 0
		var times := {}
		while csv.get_position() < csv.get_length():
			var row := csv.get_csv_line()
			if row.size() != header.size():
				check(false, "complete CSV row")
				break
			check(row[header.find("physics_hz")] == "120", "capture identifies its clock")
			check(row[header.find("movement_revision")] == "4", "capture identifies its movement tuning")
			times[row[header.find("seconds")]] = true
			row_count += 1
		check(row_count == 4 * 3 * 8 and times.size() == 4, "one sample per actor and atom per step")
		csv.close()
		DirAccess.remove_absolute(path)
	else:
		check(false, "readable capture")
	sandbox.reset_sandbox()
	sandbox.free()
	check(Engine.physics_ticks_per_second == old_hz and Engine.max_physics_steps_per_frame == old_limit,
			"leaving the scene restores the project's clock")
	print("120 Hz clock checks: ", failures, " failures")
	quit(1 if failures else 0)
