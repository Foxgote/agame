extends SceneTree

const SCENE := preload("res://paired_plains.tscn")
const STEP := 1.0 / 120.0
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var pair = SCENE.instantiate()
	pair.set_physics_process(false)
	pair.set_process(false)
	var test_id := str(Time.get_ticks_usec())
	pair.tuning_command_path = ProjectSettings.globalize_path("res://.godot/paired-live-tuning-test-" + test_id + ".json")
	pair.tuning_status_path = ProjectSettings.globalize_path("res://.godot/paired-live-status-test-" + test_id + ".json")
	pair.live_stream_path = ProjectSettings.globalize_path("res://.godot/paired-live-stream-test-" + test_id + ".csv")
	root.add_child(pair)
	await process_frame
	pair.reset_pair()
	pair.parkour_room.call("set_paired_tuning_visible", true)
	var tuning_panel: Control = pair.parkour_room.get("tuning_panel")
	check(tuning_panel.visible and is_equal_approx(tuning_panel.position.x, 370),
			"Parkour live tuning is placed inside its paired viewport")
	pair.parkour_room.call("reset_tuning")
	tuning_panel = pair.parkour_room.get("tuning_panel")
	check(tuning_panel.visible and is_equal_approx(tuning_panel.position.x, 370),
			"resetting tuning keeps the panel inside its paired viewport")
	pair.parkour_room.call("set_paired_tuning_visible", false)
	var command_file := FileAccess.open(pair.tuning_command_path, FileAccess.WRITE)
	check(command_file != null, "test can create a live tuning command")
	if command_file:
		command_file.store_string(JSON.stringify({"sequence": 1, "values": {"relax_horizontal_drag": 250}}))
		command_file.close()
	pair.poll_live_tuning_bridge()
	var live_tuning: Dictionary = pair.parkour_room.get("live_tuning")
	check(is_equal_approx(float(live_tuning.relax_horizontal_drag), 250.0),
			"live tuning command updates Parkour immediately")
	var status_file := FileAccess.open(pair.tuning_status_path, FileAccess.READ)
	check(status_file != null, "bridge publishes a live tuning acknowledgement")
	if status_file:
		var bridge_status: Dictionary = JSON.parse_string(status_file.get_as_text())
		check(bridge_status.sequence == 1 and is_equal_approx(float(bridge_status.values.relax_horizontal_drag), 250.0),
				"bridge acknowledgement reports the applied value")
		status_file.close()
	for i in 240:
		pair.advance_pair(STEP, 0, false, false, false, false)
	var clock_start: Vector2 = pair.clockwork.body_state(0).position
	var parkour_start: Vector2 = pair.parkour.armed_frame().center
	for i in 60:
		pair.advance_pair(STEP, 1, false, false, false, false)
	var clock_end: Vector2 = pair.clockwork.body_state(0).position
	var parkour_end: Vector2 = pair.parkour.armed_frame().center
	check(clock_end.x > clock_start.x + 20, "shared right input advances Clockwork")
	check(parkour_end.x > parkour_start.x + 20, "shared right input advances Parkour")
	check(clock_end.y < 700 and parkour_end.y < 700, "both simulations remain inside the Plains floor bounds")
	var clock_tick: int = pair.clockwork.body_state(0).tick
	var parkour_tick: int = pair.parkour.armed_frame().tick
	check(clock_tick == parkour_tick,
			"both simulations advance once per shared 120 Hz input sample (%d vs %d)" % [clock_tick, parkour_tick])
	pair.toggle_pair_capture()
	pair.advance_pair(STEP, 0, false, false, false, false)
	var capture_path: String = pair.capture_path
	pair.toggle_pair_capture()
	var checkout := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	check(capture_path.begins_with(checkout.path_join("captures")),
			"paired capture is saved in the repository captures folder")
	var absolute_path := capture_path
	if absolute_path.begins_with("user://"):
		absolute_path = ProjectSettings.globalize_path(absolute_path)
	var capture := FileAccess.open(absolute_path, FileAccess.READ)
	check(capture != null, "paired capture is written")
	if capture:
		var header := capture.get_csv_line()
		var row := capture.get_csv_line()
		var drag_index := header.find("tuning_relax_horizontal_drag")
		check(header.find("clock_x") >= 0 and header.find("parkour_x") >= 0 and drag_index >= 0,
				"paired capture has named Clockwork and Parkour columns")
		check(row.size() == header.size(), "paired capture writes both states in one row")
		if drag_index >= 0 and row.size() == header.size():
			check(is_equal_approx(float(row[drag_index]), 250.0), "paired capture records the live Relax drag setting")
		capture.close()
	if FileAccess.file_exists(absolute_path):
		check(DirAccess.remove_absolute(absolute_path) == OK, "paired test capture is cleaned up")
	for i in 1205:
		pair.advance_pair(STEP, 0, false, false, false, false)
	check(pair.live_stream_rows.size() == 1200, "live stream retains no more than 1200 ticks")
	pair._process(0.5)
	check(FileAccess.file_exists(pair.live_stream_path), "scheduled refresh writes the bounded live stream")
	var stream_file := FileAccess.open(pair.live_stream_path, FileAccess.READ)
	check(stream_file != null, "bounded live stream snapshot is readable")
	if stream_file:
		var header := stream_file.get_csv_line()
		var tick_index := header.find("pair_tick")
		var first_row := stream_file.get_csv_line()
		var first_tick := int(first_row[tick_index]) if tick_index >= 0 and first_row.size() > tick_index else -1
		var last_tick := first_tick
		var line_count := 2
		while not stream_file.eof_reached():
			var fields := stream_file.get_csv_line()
			if fields.size() == 1 and fields[0].is_empty():
				continue
			line_count += 1
			if tick_index >= 0 and fields.size() > tick_index:
				last_tick = int(fields[tick_index])
		check(line_count == 1201, "live stream file has %d lines instead of the bounded header and tick window" % line_count)
		check(first_tick == pair.pair_tick - 1199 and last_tick == pair.pair_tick,
				"live stream rows are ordered from the oldest retained tick to the newest")
		stream_file.close()
	for path in [pair.tuning_command_path, pair.tuning_status_path, pair.live_stream_path]:
		if FileAccess.file_exists(path):
			check(DirAccess.remove_absolute(path) == OK, "paired live test file is cleaned up")
	pair.toggle_pair_capture()
	for i in 1205:
		pair.advance_pair(STEP, 0, false, false, false, false)
	pair.toggle_pair_capture()
	var bounded_capture_path: String = pair.capture_path
	if bounded_capture_path.begins_with("user://"):
		bounded_capture_path = ProjectSettings.globalize_path(bounded_capture_path)
	var bounded_capture := FileAccess.open(bounded_capture_path, FileAccess.READ)
	check(bounded_capture != null, "P capture writes a rolling-window snapshot")
	if bounded_capture:
		var capture_line_count := 0
		while not bounded_capture.eof_reached():
			var fields := bounded_capture.get_csv_line()
			if fields.size() == 1 and fields[0].is_empty():
				continue
			capture_line_count += 1
		check(capture_line_count == 1201,
				"P capture contains only one header plus the latest 1200 ticks")
		bounded_capture.close()
	if FileAccess.file_exists(bounded_capture_path):
		check(DirAccess.remove_absolute(bounded_capture_path) == OK, "bounded paired capture test file is cleaned up")
	pair.free()
	print("Paired plains checks: ", failures, " failures")
	quit(1 if failures else 0)
