extends SceneTree

var sandbox: Node
var failures := 0
var aim := Vector2(1000, 590)

func _initialize() -> void:
	call_deferred("_run")

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message, " ", state().position, " ", state().velocity)

func state(id := 0) -> Dictionary:
	return sandbox.body_state(id)

func step(move := 0, jump := false, fall := false, fire := false) -> void:
	sandbox.advance_tick(move, jump, false, fall, fire, aim)

func reset(slot := 1) -> void:
	sandbox.reset_sandbox()
	sandbox.equip(slot)
	for i in 24:
		step()

func jump_height(slot: int, boost: bool, hold := false) -> float:
	reset(slot)
	var start: float = state().position.y
	var apex := start
	step(0, true)
	check(is_equal_approx(state().velocity.y, -10.0 if slot == 0 else -8.0), "launch speed")
	for i in 55:
		step(0, hold and i < 10, false, boost)
		apex = minf(apex, state().position.y)
	return start - apex

func wall_blade_rise(thrust: bool) -> float:
	reset(0)
	aim = Vector2(30, 100)
	for i in 35: step(-1)
	var start: float = state().atoms[5].y
	var top := start
	var nearest_hand := INF
	for i in 30:
		step(-1, i < 8, i >= 3, thrust)
		var atoms: PackedVector2Array = state().atoms
		top = minf(top, atoms[5].y)
		nearest_hand = minf(nearest_hand, minf(atoms[3].x, atoms[4].x))
	check(nearest_hand <= 38 and state().stability < 0, "ragdoll reached the left wall")
	return start - top

func _run() -> void:
	sandbox = load("res://orbital_sandbox.tscn").instantiate()
	root.add_child(sandbox)
	sandbox.set_physics_process(false)
	reset()
	for id in 3:
		check(state(id).atoms.size() == 8 and state(id).grounded, "eight supported atoms per actor")
		check(state(id).lite_physics and state(id).segments.size() == 22, "Low physics and eleven body capsules")
	check(state().skin == "Milky" and state(1).skin == "PB2", "Milky and PB2 share the atom rig")
	var phase: bool = state().predicted_atoms
	check(state(1).predicted_atoms != phase and state(2).predicted_atoms == phase, "actors have staggered Low phases")
	step()
	check(state().predicted_atoms != phase, "Low physics alternates on the next tick")

	aim = Vector2(106, 100)
	var gun_jump := jump_height(1, false)
	var blade_jump := jump_height(0, false)
	var boosted := jump_height(0, true)
	var held_jump := jump_height(0, false, true)
	print("Jump heights, tap / blades / blade thrust / held blades: ", gun_jump, " / ", blade_jump, " / ", boosted, " / ", held_jump)
	check(gun_jump == 15 and blade_jump == 19 and held_jump > blade_jump + 30, "steady-clock floor contact and held jump")
	check(gun_jump > 0 and blade_jump > gun_jump and boosted > blade_jump, "jump and blade thrust ordering")

	reset()
	for i in 35:
		step(1)
	check(state().ledge_steps > 0, "ran up the first ledge")
	reset(0)
	for i in 11: step(1)
	for i in 90:
		var p: Dictionary = state()
		var approaching: bool = p.position.x + p.velocity.x <= 44 and p.velocity.x < -6.0
		step(0 if approaching else -1, approaching)
		if state().wall_kicks > 0:
			break
	check(state().wall_kicks > 0 and state().velocity.y < 0, "released into a wall kick")
	var free_rise := wall_blade_rise(false)
	var thrust_rise := wall_blade_rise(true)
	check(thrust_rise > free_rise + 5, "X and upward blade thrust raised the body along the wall")
	check(state().connector_contacts > 0, "wall contacts reached a connector between atoms")

	reset()
	aim = Vector2(900, 590)
	for i in 10: step()
	var right: PackedVector2Array = state().atoms
	aim = Vector2(-400, 590)
	for i in 10: step()
	var left: PackedVector2Array = state().atoms
	check(right[4].x > right[5].x and left[4].x < left[5].x, "aim turned the weapon arm")
	for i in 35: step(1, false, true)
	check(state().stability < 0, "X released the pose")
	for i in 150: step()
	check(state().stability > 0.5, "recovered from ragdoll")

	reset()
	for slot in range(1, 10):
		sandbox.equip(slot)
		aim = state(1).atoms[5]
		step(0, false, false, true)
		for i in 60: step()
	check(state().shots == 9, "all nine guns fired")
	check(state(1).hit_count > 0 and state(1).hp < 100 and state(1).last_hit >= 0, "projectiles hit an enemy atom")
	check(state().impacts > 0, "resolved impacts")

	# Sightline crosses the far arm between its two physical endpoint atoms.
	sandbox.reset_sandbox()
	sandbox.equip(5)
	aim = Vector2(446, 600)
	for i in 35: step()
	step(0, false, false, true)
	for i in 9: step()
	check(state(1).last_hit_connector and state(1).last_hit == 3 and state(1).hp < 100,
			"inter-joint contact transfers damage to the arm")

	aim = Vector2(446, 523)
	reset(7)
	step(0, false, false, true)
	for i in 10: step()
	check(state(1).hp < 100 and state().impacts == 0, "CS-BNG flyby damages a nearby enemy before impact")

	reset(7)
	aim = Vector2(106, 50)
	step(0, false, false, true)
	check(sandbox.get_node("BngFire").playing, "CS-BNG fire sound")
	var blast_seen := false
	for i in 56:
		step(0, false, false, i == 30)
		blast_seen = blast_seen or state().bng_blasts > 0
	check(blast_seen and sandbox.get_node("BngImpact").playing, "CS-BNG impact animation and sound")
	check(state().shots == 1 and state().bng_blasts == 0, "CS-BNG reload and effect lifetime")
	step()
	step(0, false, false, true)
	check(state().shots == 2, "CS-BNG ready after 58 ticks")

	var reference: Dictionary
	for fps in [30, 60, 120]:
		sandbox.reset_sandbox()
		for i in fps: sandbox.advance_clock(1.0 / fps)
		var result := state()
		check(result.tick == 30, "one second of accumulated time")
		if not reference.is_empty():
			check(reference.atoms == result.atoms and reference.velocity == result.velocity, "same 30 Hz tick stream")
		reference = result
	if "--capture" in OS.get_cmdline_user_args():
		reset()
		var path: String = sandbox.record()
		check(not path.is_empty(), "opened per-atom CSV")
		for i in 30: step(1, i == 5, i >= 18, i == 12)
		check(sandbox.record() == path, "closed the same CSV")
		var file := FileAccess.open(path, FileAccess.READ)
		if file:
			var width := file.get_csv_line().size()
			var rows := 0
			while file.get_position() < file.get_length():
				check(file.get_csv_line().size() == width, "consistent CSV columns")
				rows += 1
			check(rows == 30 * 3 * 8, "one record per actor and atom each tick")
		else:
			check(false, "reopened the saved capture")
	quit(1 if failures else 0)
