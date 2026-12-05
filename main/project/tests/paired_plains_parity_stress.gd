extends SceneTree

const SCENE := preload("res://paired_plains.tscn")
const STEP := 1.0 / 120.0
const INPUT_CHANGES := 100000
const POSITION_EPSILON := 0.0
const VELOCITY_EPSILON := 0.0

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var pair = SCENE.instantiate()
	pair.set_physics_process(false)
	pair.set_process(false)
	var test_id := str(Time.get_ticks_usec())
	pair.tuning_command_path = ProjectSettings.globalize_path("res://.godot/parity-command-" + test_id + ".json")
	pair.tuning_status_path = ProjectSettings.globalize_path("res://.godot/parity-status-" + test_id + ".json")
	pair.live_stream_path = ProjectSettings.globalize_path("res://.godot/parity-stream-" + test_id + ".csv")
	root.add_child(pair)
	await process_frame
	pair.reset_pair()
	for i in 360:
		pair.advance_pair(STEP, 0, false, false, false, false)

	var clock_start: Vector2 = pair.clockwork.body_state(0).position
	var parkour_start: Vector2 = pair.parkour.armed_frame().hip_position
	var rng := RandomNumberGenerator.new()
	rng.seed = 0xC10C2026
	var move_options: Array[float] = [-1.0, 0.0, 1.0]
	var failed := false
	var simulated_ticks := 0

	for change_index in INPUT_CHANGES:
		var move: float = move_options[rng.randi_range(0, 2)]
		var horizontal_offset: float = pair.clockwork.body_state(0).position.x - clock_start.x
		# Keep the player away from the NPCs in the Clockwork Plains map.
		if horizontal_offset < -400:
			move = 1.0
		elif horizontal_offset > 400:
			move = -1.0
		var jump := rng.randi_range(0, 7) == 0
		var crouch := rng.randi_range(0, 3) == 0
		var relax := false
		var hold_ticks := rng.randi_range(12, 30)
		for hold_index in hold_ticks:
			pair.advance_pair(STEP, move, jump, crouch, relax, false)
			simulated_ticks += 1
			var clock_state: Dictionary = pair.clockwork.body_state(0)
			var parkour_state: Dictionary = pair.parkour.armed_frame()
			var clock_delta: Vector2 = clock_state.position - clock_start
			var parkour_delta: Vector2 = parkour_state.hip_position - parkour_start
			var clock_velocity: Vector2 = clock_state.velocity
			var parkour_velocity: Vector2 = parkour_state.clockwork_root_velocity
			var position_error := clock_delta.distance_to(parkour_delta)
			var velocity_error := clock_velocity.distance_to(parkour_velocity)
			var support_mismatch := bool(clock_state.grounded) != bool(parkour_state.support)
			if position_error > POSITION_EPSILON or velocity_error > VELOCITY_EPSILON or support_mismatch:
				printerr(
						"Parity failed at input %d tick %d (%s, jump %s, crouch %s): position error %.9f, velocity error %.9f, support mismatch %s; clock=%s/%s parkour=%s/%s" %
						[change_index, simulated_ticks, move, jump, crouch, position_error, velocity_error, support_mismatch,
						 clock_delta, clock_velocity, parkour_delta, parkour_velocity])
				failed = true
				break
		if failed:
			break

	var test_paths := [pair.tuning_command_path, pair.tuning_status_path, pair.live_stream_path]
	pair.free()
	for path in test_paths:
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(path)
	if failed:
		quit(1)
		return
	print("Clockwork parity stress passed: %d input changes, %d ticks, exact root position/velocity/support." %
			[INPUT_CHANGES, simulated_ticks])
	quit(0)
