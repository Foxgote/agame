extends SceneTree

const SCENE := preload("res://paired_plains.tscn")
const STEP := 1.0 / 120.0
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func advance(pair: Control, ticks: int, jump := false, relax := false) -> void:
	for _i in ticks:
		pair.advance_pair(STEP, 0.0, jump, false, relax, false)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var pair := SCENE.instantiate()
	pair.set_physics_process(false)
	pair.set_process(false)
	var test_id := str(Time.get_ticks_usec())
	pair.tuning_command_path = ProjectSettings.globalize_path("res://.godot/jump-relax-command-" + test_id + ".json")
	pair.tuning_status_path = ProjectSettings.globalize_path("res://.godot/jump-relax-status-" + test_id + ".json")
	pair.live_stream_path = ProjectSettings.globalize_path("res://.godot/jump-relax-stream-" + test_id + ".csv")
	root.add_child(pair)
	await process_frame
	pair.reset_pair()
	advance(pair, 360)

	var clock_start: Dictionary = pair.clockwork.body_state(0)
	var parkour_start: Dictionary = pair.parkour.armed_frame()
	check(clock_start.grounded and parkour_start.support, "both rigs settle on the Plains")

	advance(pair, 8, true)
	advance(pair, 4)
	var airborne_clock: Dictionary = pair.clockwork.body_state(0)
	var airborne_parkour: Dictionary = pair.parkour.armed_frame()
	check(airborne_clock.position.y < clock_start.position.y and airborne_clock.velocity.y < 0,
			"Clockwork has upward momentum before X")
	check(airborne_parkour.hip_position.y < parkour_start.hip_position.y and airborne_parkour.hip_velocity.y < 0,
			"Parkour has upward momentum before X")

	advance(pair, 12, false, true)
	var relaxed_clock: Dictionary = pair.clockwork.body_state(0)
	var relaxed_parkour: Dictionary = pair.parkour.armed_frame()
	check(relaxed_clock.stability < 0, "holding X puts Clockwork into its fall state")
	check(relaxed_parkour.phase == "Relax" and not relaxed_parkour.clockwork_root_active,
			"holding X releases the Parkour root controller into Relax")
	check(not relaxed_clock.grounded and not relaxed_parkour.support,
			"both rigs remain airborne while X is held")
	check(is_finite(relaxed_parkour.hip_velocity.x) and is_finite(relaxed_parkour.hip_velocity.y),
			"Parkour ragdoll velocity remains finite")

	var landed := false
	for _i in 720:
		pair.advance_pair(STEP, 0.0, false, false, false, false)
		var clock_state: Dictionary = pair.clockwork.body_state(0)
		var parkour_state: Dictionary = pair.parkour.armed_frame()
		if clock_state.grounded and parkour_state.support and parkour_state.phase != "Relax":
			landed = true
			break
	check(landed, "releasing X in midair lets both rigs land and Parkour recover")

	var test_paths := [pair.tuning_command_path, pair.tuning_status_path, pair.live_stream_path]
	pair.free()
	for path in test_paths:
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(path)
	print("Paired jump-to-Relax checks: ", failures, " failures")
	quit(1 if failures else 0)
