extends SceneTree

const SCENE := preload("res://paired_plains.tscn")
const STEP := 1.0 / 120.0
const CLOCK_PARTS := [0, 1, 2, 3, 4, 5, 6, 7]
const PARKOUR_PARTS := [0, 5, 7, 9, 11, 1, 2, 3]
const CLOCK_RADII := [7.0, 6.0, 6.0, 3.0, 3.0, 8.0, 8.0, 8.0]
const PART_NAMES := ["hip", "left foot", "right foot", "left hand", "right hand", "torso", "neck", "head"]
const DROP_CLOCK_SPAWN := Vector2(640, 200)
const DROP_PARKOUR_HIP := Vector2(640, 166)
const FLOOR_Y := 646.0
var failures := 0
var max_drift := [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]
var max_tick := [0, 0, 0, 0, 0, 0, 0, 0]
var first_mismatch := ""

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func measure(clock_atoms: PackedVector2Array, parkour_points: PackedVector2Array,
		clock_start: PackedVector2Array, parkour_start: PackedVector2Array, tick: int) -> void:
	for i in PART_NAMES.size():
		var clock_delta: Vector2 = clock_atoms[CLOCK_PARTS[i]] - clock_start[CLOCK_PARTS[i]]
		var parkour_delta: Vector2 = parkour_points[PARKOUR_PARTS[i]] - parkour_start[PARKOUR_PARTS[i]]
		var error: float = clock_delta.distance_to(parkour_delta)
		if error > 0.0 and first_mismatch.is_empty():
			first_mismatch = "%s at tick %d: %.9f px" % [PART_NAMES[i], tick, error]
		if error > max_drift[i]:
			max_drift[i] = error
			max_tick[i] = tick

func clock_touches_floor(atoms: PackedVector2Array) -> bool:
	for i in CLOCK_PARTS.size():
		if atoms[CLOCK_PARTS[i]].y + CLOCK_RADII[i] >= FLOOR_Y - 0.25:
			return true
	return false

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var pair := SCENE.instantiate()
	pair.set_physics_process(false)
	pair.set_process(false)
	var test_id := str(Time.get_ticks_usec())
	pair.tuning_command_path = ProjectSettings.globalize_path("res://.godot/drop-tracking-command-" + test_id + ".json")
	pair.tuning_status_path = ProjectSettings.globalize_path("res://.godot/drop-tracking-status-" + test_id + ".json")
	pair.live_stream_path = ProjectSettings.globalize_path("res://.godot/drop-tracking-stream-" + test_id + ".csv")
	root.add_child(pair)
	await process_frame

	check(pair.clockwork.set_player_spawn(DROP_CLOCK_SPAWN), "Clockwork accepts the matched high-drop spawn")
	pair.parkour.set_course_checkpoint(DROP_PARKOUR_HIP)
	pair.reset_pair()
	var clock_start: Dictionary = pair.clockwork.body_state(0)
	var parkour_start: Dictionary = pair.parkour.armed_frame()
	var clock_start_atoms: PackedVector2Array = clock_start.atoms
	var parkour_start_points: PackedVector2Array = parkour_start.physical
	check(clock_start_atoms[0] == parkour_start_points[0],
			"Clockwork hip and Parkour hip start at the same point")
	check(clock_start_atoms[1].y < FLOOR_Y and parkour_start_points[5].y < FLOOR_Y,
			"both rigs start above the Plains floor")

	var clock_impact_tick := -1
	var parkour_impact_tick := -1
	var tick := 0
	while tick < 600:
		tick += 1
		pair.advance_pair(STEP, 0.0, false, false, true, false)
		var clock_state: Dictionary = pair.clockwork.body_state(0)
		var parkour_state: Dictionary = pair.parkour.armed_frame()
		measure(clock_state.atoms, parkour_state.physical,
				clock_start_atoms, parkour_start_points, tick)
		if clock_impact_tick < 0 and clock_touches_floor(clock_state.atoms):
			clock_impact_tick = tick
		if parkour_impact_tick < 0 and int(parkour_state.contacts) > 0:
			parkour_impact_tick = tick
	check(clock_impact_tick > 0, "Clockwork ragdoll contacts the floor")
	check(parkour_impact_tick > 0, "Parkour ragdoll contacts the floor")
	if not first_mismatch.is_empty():
		failures += 1
		printerr("FAIL zero-tolerance body tracking: ", first_mismatch)

	var test_paths := [pair.tuning_command_path, pair.tuning_status_path, pair.live_stream_path]
	pair.free()
	for path in test_paths:
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(path)
	print("Paired high-drop body tracking: Clockwork impact tick ", clock_impact_tick,
			", Parkour impact tick ", parkour_impact_tick, "; zero-tolerance drift by point:")
	for i in PART_NAMES.size():
		print("  ", PART_NAMES[i], ": ", snappedf(max_drift[i], 0.001), " px at tick ", max_tick[i])
	print("Checks: ", failures, " failures")
	quit(1 if failures else 0)
