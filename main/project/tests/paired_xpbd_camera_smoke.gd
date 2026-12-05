extends SceneTree

const SCENE := preload("res://paired_clockwork_xpbd.tscn")
const STEP := 1.0 / 120.0
const OFFSET := Vector2(100, -120)
var failures := 0

func _initialize() -> void:
	call_deferred("run")

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func check_cameras(pair: Node) -> void:
	var reference: Dictionary = pair.clockwork.body_state(0)
	var candidate: Dictionary = pair.parkour.armed_frame()
	var reference_hip: Vector2 = reference.atoms[0]
	var candidate_hip: Vector2 = candidate.physical[0]
	check(pair.clock_camera.position.is_equal_approx(reference_hip + OFFSET), "Clockwork camera follows its own hip on both axes")
	check(pair.parkour_camera.position.is_equal_approx(candidate_hip + OFFSET), "XPBD camera follows its own hip on both axes")
	check(pair.clock_camera.zoom.is_equal_approx(pair.parkour_camera.zoom), "paired cameras retain equal zoom")
	check((pair.clock_camera.position - pair.parkour_camera.position).is_equal_approx(reference_hip - candidate_hip), "camera separation equals simulated hip separation")
	check(pair.shared_cursor.is_equal_approx(Vector2(1200, 420)), "explicit shared world aim is preserved")

func run() -> void:
	var pair = SCENE.instantiate()
	pair.set_physics_process(false)
	pair.set_process(false)
	var prefix := ProjectSettings.globalize_path("res://.godot/paired-camera-test-" + str(Time.get_ticks_usec()))
	pair.tuning_command_path = prefix + "-command.json"
	pair.tuning_status_path = prefix + "-status.json"
	pair.live_stream_path = prefix + "-stream.csv"
	root.add_child(pair)
	await process_frame
	pair.reset_pair()
	var aim := Vector2(1200, 420)
	var max_separation := 0.0
	for i in 480:
		var moving := 1.0 if i >= 120 and i < 340 else 0.0
		var jumping := i >= 200 and i < 224
		var relaxing := i >= 216 and i < 330
		pair.advance_pair(STEP, moving, jumping, false, relaxing, false, aim)
		if i % 10 == 0:
			check_cameras(pair)
			max_separation = maxf(max_separation, pair.clock_camera.position.distance_to(pair.parkour_camera.position))
	check(max_separation > 1.0, "test exercises diverging character positions")
	pair.reset_pair()
	check_cameras(pair)
	var cleanup := [pair.tuning_command_path, pair.tuning_status_path, pair.live_stream_path]
	pair.free()
	for path in cleanup:
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(path)
	print("Paired XPBD camera checks: ", failures, " failures")
	quit(1 if failures else 0)
