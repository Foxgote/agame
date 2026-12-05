extends Control

const CLOCKWORK_SCENE := preload("res://clockwork_plains.tscn")
const PARKOUR_SCENE := preload("res://parkour_plains.tscn")
@export var candidate_scene: PackedScene
@export var candidate_label := "PARKOUR"
const VIEW_SIZE := Vector2i(640, 360)
# Same scale and framing, independent physical hip targets.
const PHYSICAL_CAMERA_OFFSET := Vector2(100, -120)
const LIVE_STREAM_LIMIT := 1200
const LIVE_STREAM_WRITE_INTERVAL := 0.5
const TUNING_KEYS := [
	"run_speed", "run_acceleration", "air_acceleration", "relax_air_acceleration", "relax_horizontal_drag",
	"jump_speed", "push_out", "push_up", "shot_boost_speed", "turn_speed", "turn_acceleration",
	"mouse_sweep_assist", "sampled_steering", "atom_self_collision", "mouse_sweep_gain",
	"air_roll_speed", "air_roll_acceleration", "forward_air_roll_scale", "ragdoll_pose_retention",
	"relaxed_region_profile", "relax_pelvis_chest_weight", "relax_neck_head_weight", "relax_knee_weight",
	"relax_foot_weight", "relax_free_arm_weight", "relax_weapon_arm_weight", "brace_duration", "clockwork_low_carry"]

var clockwork: Node
var parkour: OverhaulPlayground
var clock_camera: Camera2D
var parkour_camera: Camera2D
var parkour_room: Node
var clock_viewport: SubViewport
var parkour_viewport: SubViewport
var pair_capture_active := false
var capture_path := ""
var capture_start_tick := 0
var pair_tick := 0
var capture_reset := false
var live_stream_rows: Array[PackedStringArray] = []
var live_stream_next_index := 0
var live_stream_elapsed := 0.0
var live_stream_path := ""
var status_label := Label.new()
var bridge_status_label := Label.new()
var parity_left: Node2D
var parity_right: Node2D
var parity_error := Label.new()
var parity_max := 0.0
var parity_sum := 0.0
var parity_ticks := 0
var shared_cursor := Vector2.ZERO
var shared_fire := false
var tuning_visible := false
var tuning_command_path := ""
var tuning_status_path := ""
var tuning_poll_elapsed := 0.0
var last_tuning_sequence := -1
var last_tuning_command := ""
var last_tuning_snapshot := ""
var last_bridge_error := ""

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	if tuning_command_path.is_empty():
		tuning_command_path = ProjectSettings.globalize_path("res://.godot/paired-live-tuning.json")
	if tuning_status_path.is_empty():
		tuning_status_path = ProjectSettings.globalize_path("res://.godot/paired-live-status.json")
	if live_stream_path.is_empty():
		live_stream_path = ProjectSettings.globalize_path("res://.godot/paired-live-stream.csv")
	_create_header()

	var clock_container := _create_viewport_container(Vector2(0, 180))
	clock_viewport = clock_container.get_child(0) as SubViewport
	clockwork = CLOCKWORK_SCENE.instantiate()
	clockwork.set_process(false)
	clockwork.set_physics_process(false)
	clockwork.set_process_unhandled_input(false)
	clock_viewport.add_child(clockwork)
	clockwork.set_process(false)
	clockwork.set_physics_process(false)
	clockwork.set_process_unhandled_input(false)
	clock_camera = Camera2D.new()
	clock_camera.position = Vector2(640, 425)
	clock_camera.zoom = Vector2(0.7, 0.7)
	clockwork.add_child(clock_camera)
	clock_camera.make_current()

	var parkour_container := _create_viewport_container(Vector2(640, 180))
	parkour_viewport = parkour_container.get_child(0) as SubViewport
	var scene := candidate_scene if candidate_scene != null else PARKOUR_SCENE
	parkour = scene.instantiate() as OverhaulPlayground
	parkour.set_process(false)
	parkour.set_process_unhandled_input(false)
	parkour_viewport.add_child(parkour)
	parkour.set_process(false)
	parkour.set_process_unhandled_input(false)
	parkour_room = parkour.get_node("Room")
	parkour_room.set_process_unhandled_input(false)
	parkour_room.call("configure_paired_display")
	parkour_camera = parkour.get_node("Camera") as Camera2D
	parkour_camera.zoom = Vector2(0.7, 0.7)
	if candidate_scene != null and candidate_label != "CLOCKWORK EXACT":
		var view_script := preload("res://armed/parity_view.gd")
		parity_left = view_script.new()
		parity_right = view_script.new()
		clock_viewport.add_child(parity_left)
		parkour_viewport.add_child(parity_right)
		clockwork.hide()
		parkour_room.hide()
		parity_error.position = Vector2(20, 650)
		parity_error.add_theme_font_size_override("font_size", 16)
		add_child(parity_error)
		_update_parity_view(false)
	_update_pair_cameras()
	_ensure_tuning_command_file()
	write_live_stream_snapshot()
	_publish_tuning_status("scene")

func _create_viewport_container(at: Vector2) -> SubViewportContainer:
	var container := SubViewportContainer.new()
	container.position = at
	container.size = Vector2(VIEW_SIZE)
	container.stretch = true
	container.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(container)
	var subviewport := SubViewport.new()
	subviewport.size = VIEW_SIZE
	subviewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	container.add_child(subviewport)
	return container

func _create_header() -> void:
	var title := Label.new()
	title.text = "PAIRED PLAINS  /  SAME INPUT TO BOTH"
	title.position = Vector2(20, 24)
	title.add_theme_font_size_override("font_size", 25)
	add_child(title)
	var left_title := Label.new()
	left_title.text = "CLOCKWORK"
	left_title.position = Vector2(18, 145)
	left_title.add_theme_font_size_override("font_size", 20)
	add_child(left_title)
	var right_title := Label.new()
	right_title.text = candidate_label
	right_title.position = Vector2(658, 145)
	right_title.add_theme_font_size_override("font_size", 20)
	add_child(right_title)
	var instructions := Label.new()
	instructions.text = "A/D move   Space jump   X fall / Relax   R reset both   P paired CSV   F3 Parkour tuning"
	instructions.position = Vector2(20, 558)
	instructions.add_theme_font_size_override("font_size", 18)
	add_child(instructions)
	status_label.position = Vector2(20, 600)
	status_label.add_theme_font_size_override("font_size", 15)
	add_child(status_label)
	bridge_status_label.text = "Live control bridge ready; command file: .godot/paired-live-tuning.json"
	bridge_status_label.position = Vector2(20, 624)
	bridge_status_label.add_theme_font_size_override("font_size", 15)
	add_child(bridge_status_label)
	var divider := ColorRect.new()
	divider.position = Vector2(638, 180)
	divider.size = Vector2(4, 360)
	divider.color = Color("#80d9c4")
	divider.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(divider)

func _process(delta: float) -> void:
	live_stream_elapsed += delta
	if live_stream_elapsed >= LIVE_STREAM_WRITE_INTERVAL:
		live_stream_elapsed = fmod(live_stream_elapsed, LIVE_STREAM_WRITE_INTERVAL)
		if write_live_stream_snapshot():
			_publish_tuning_status("stream")
		if pair_capture_active and not _write_bounded_snapshot(capture_path, capture_start_tick):
			pair_capture_active = false
			status_label.text = "Paired capture stopped after a write error."
	tuning_poll_elapsed += delta
	if tuning_poll_elapsed < 0.1:
		return
	tuning_poll_elapsed = fmod(tuning_poll_elapsed, 0.1)
	poll_live_tuning_bridge()
	_publish_tuning_status_if_changed()

func _input(event: InputEvent) -> void:
	if not event is InputEventKey or not event.pressed or event.echo:
		return
	match event.physical_keycode:
		KEY_R:
			reset_pair()
			get_viewport().set_input_as_handled()
		KEY_P:
			toggle_pair_capture()
			get_viewport().set_input_as_handled()
		KEY_F3:
			tuning_visible = not tuning_visible
			parkour_room.call("set_paired_tuning_visible", tuning_visible)
			get_viewport().set_input_as_handled()

func _physics_process(delta: float) -> void:
	advance_pair(delta,
		float(Input.is_physical_key_pressed(KEY_D) or Input.is_physical_key_pressed(KEY_RIGHT)) -
				float(Input.is_physical_key_pressed(KEY_A) or Input.is_physical_key_pressed(KEY_LEFT)),
		Input.is_physical_key_pressed(KEY_SPACE) or Input.is_physical_key_pressed(KEY_W) or Input.is_physical_key_pressed(KEY_UP),
		Input.is_physical_key_pressed(KEY_S) or Input.is_physical_key_pressed(KEY_DOWN),
		Input.is_physical_key_pressed(KEY_X),
		Input.is_physical_key_pressed(KEY_E), null, Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT))

func advance_pair(delta: float, move: float, jump: bool, crouch: bool, relax: bool, plant: bool, shared_aim: Variant = null, trigger: bool = false) -> void:
	var clock_aim: Vector2 = _shared_mouse_aim() if shared_aim == null else shared_aim
	var exact := candidate_scene != null
	clockwork.advance_tick(move, jump, crouch, relax, trigger if exact else false, clock_aim)
	shared_cursor = clock_aim
	shared_fire = trigger if exact else false
	parkour.set_cursor(clock_aim if exact else parkour.get_local_mouse_position())
	parkour.advance(delta, move, jump, crouch, relax, plant, trigger if exact else false)
	pair_tick += 1
	_update_pair_cameras()
	_update_parity_view(true)
	_append_live_stream_row(_make_pair_row(move, jump, crouch, relax, plant))
	capture_reset = false

# With independent view origins, sample the hovered pane in world coordinates.
# Both simulations still receive exactly the same absolute aim point.
func _shared_mouse_aim() -> Vector2:
	if parity_right != null:
		var container := parkour_viewport.get_parent() as SubViewportContainer
		if container.get_global_rect().has_point(get_global_mouse_position()):
			return parkour.get_local_mouse_position()
	return clockwork.get_local_mouse_position()

func _update_pair_cameras() -> void:
	if parity_left != null and parity_right != null:
		var reference: Dictionary = clockwork.body_state(0)
		var physical: Dictionary = parkour.armed_frame()
		var points: PackedVector2Array = physical.physical
		if reference.atoms.size() > 0 and points.size() > 0:
			clock_camera.position = Vector2(reference.atoms[0]) + PHYSICAL_CAMERA_OFFSET
			parkour_camera.position = points[0] + PHYSICAL_CAMERA_OFFSET
			# Make the camera transform current before the next input sample.
			clock_camera.force_update_scroll()
			parkour_camera.force_update_scroll()
		return
	# Preserve the camera policy in the older and exact comparison scenes.
	clock_camera.position.x = clockwork.body_state(0).position.x + 100
	if candidate_scene != null:
		parkour_camera.position = clock_camera.position

# Render both bodies with the same assets and scale. Reference points are
# consumed only by the display and scoring paths, never by the physical solver.
func _reference_points(a: Dictionary) -> PackedVector2Array:
	var p := PackedVector2Array()
	p.resize(12)
	var mapping := [0,5,7,9,11,1,2,3]
	for i in 8:
		p[mapping[i]] = a.atoms[i]
	var bends := [8,10,4,6]
	for i in 4:
		p[bends[i]] = a.segments[i*4+1]
	return p

func _update_parity_view(count: bool) -> void:
	if parity_left == null or parity_right == null:
		return
	var a: Dictionary = clockwork.body_state(0)
	var b: Dictionary = parkour.armed_frame()
	var ref_points := _reference_points(a)
	var candidate: PackedVector2Array = b.physical
	parity_left.call("display",ref_points,a.aim_direction,a.facing)
	parity_right.call("display",candidate,b.aim,b.facing)
	var sum := 0.0
	var max_error := 0.0
	var angle_error := 0.0
	for i in 12:
		var d := ref_points[i].distance_to(candidate[i])
		sum += d*d
		max_error = maxf(max_error,d)
	for edge in [[0,1],[1,2],[2,3],[0,4],[4,5],[0,6],[6,7],[1,8],[8,9],[1,10],[10,11]]:
		var ref_axis := ref_points[edge[1]]-ref_points[edge[0]]
		var xp_axis := candidate[edge[1]]-candidate[edge[0]]
		angle_error = maxf(angle_error,absf(rad_to_deg(ref_axis.angle_to(xp_axis))))
	if count:
		parity_max = maxf(parity_max,max_error)
		parity_sum += sum/12.0
		parity_ticks += 1
	var actual := bool(b.get("clockwork_physical",false)) and not bool(b.get("clockwork_exact",true))
	parity_error.text = "XPBD %s | current RMS %.2f px | max %.2f px | angle %.1f deg | run RMS %.2f px" % [
		"ACTIVE" if actual else "INVALID",sqrt(sum/12),parity_max,angle_error,sqrt(parity_sum/maxi(1,parity_ticks))]

func _append_live_stream_row(row: PackedStringArray) -> void:
	if live_stream_rows.size() < LIVE_STREAM_LIMIT:
		live_stream_rows.push_back(row)
		return
	live_stream_rows[live_stream_next_index] = row
	live_stream_next_index = (live_stream_next_index + 1) % LIVE_STREAM_LIMIT

func reset_pair() -> void:
	clockwork.reset_sandbox()
	parkour.reset()
	parity_max = 0.0
	parity_sum = 0.0
	parity_ticks = 0
	_update_parity_view(false)
	_update_pair_cameras()
	capture_reset = true

func _ensure_tuning_command_file() -> void:
	if FileAccess.file_exists(tuning_command_path):
		return
	var dir_error := DirAccess.make_dir_recursive_absolute(tuning_command_path.get_base_dir())
	if dir_error != OK:
		_report_bridge_error("Could not create the live tuning command directory: " + str(dir_error))
		return
	var command_file := FileAccess.open(tuning_command_path, FileAccess.WRITE)
	if command_file == null:
		_report_bridge_error("Could not create live tuning command file: " + str(FileAccess.get_open_error()))
		return
	command_file.store_string(JSON.stringify({"sequence": 0, "values": {}}, "\t"))
	if command_file.get_error() != OK:
		_report_bridge_error("Could not write live tuning command file: " + str(command_file.get_error()))
	command_file.close()

func poll_live_tuning_bridge() -> void:
	var command_file := FileAccess.open(tuning_command_path, FileAccess.READ)
	if command_file == null:
		_report_bridge_error("Could not read live tuning command file: " + str(FileAccess.get_open_error()))
		return
	var content := command_file.get_as_text()
	command_file.close()
	if content == last_tuning_command:
		return
	last_tuning_command = content
	var command: Variant = JSON.parse_string(content)
	if typeof(command) != TYPE_DICTIONARY:
		_report_bridge_error("Live tuning command must contain an integer sequence and a values object.")
		return
	var raw_sequence: Variant = command.get("sequence")
	if (typeof(raw_sequence) != TYPE_INT and typeof(raw_sequence) != TYPE_FLOAT) or not is_finite(float(raw_sequence)) or float(raw_sequence) != floor(float(raw_sequence)) or typeof(command.get("values")) != TYPE_DICTIONARY:
		_report_bridge_error("Live tuning command must contain an integer sequence and a values object.")
		return
	var sequence := int(raw_sequence)
	if sequence <= last_tuning_sequence:
		return
	var requested: Dictionary = command.values
	var updates := {}
	for key in requested:
		if not TUNING_KEYS.has(key):
			_report_bridge_error("Unknown live tuning key: " + str(key))
			return
		var raw: Variant = requested[key]
		var value: float
		if typeof(raw) == TYPE_BOOL:
			value = 1.0 if raw else 0.0
		elif typeof(raw) == TYPE_INT or typeof(raw) == TYPE_FLOAT:
			value = float(raw)
		else:
			_report_bridge_error("Live tuning values must be numeric or boolean: " + str(key))
			return
		if not parkour_room.call("can_set_live_tuning", str(key), value):
			_report_bridge_error("Live tuning value is outside the F3 control range: " + str(key))
			return
		updates[key] = value
	for key in updates:
		if not parkour_room.call("set_live_tuning", str(key), updates[key]):
			_report_bridge_error("Could not apply live tuning key: " + str(key))
			return
	last_tuning_sequence = sequence
	last_bridge_error = ""
	bridge_status_label.text = "Live tuning command %d applied at pair tick %d." % [sequence, pair_tick]
	_publish_tuning_status("bridge")

func _publish_tuning_status_if_changed() -> void:
	var values: Dictionary = parkour_room.get("live_tuning")
	var snapshot := JSON.stringify(values)
	if snapshot != last_tuning_snapshot:
		_publish_tuning_status("ui")

func _publish_tuning_status(source: String) -> void:
	var values: Dictionary = parkour_room.get("live_tuning")
	var snapshot := JSON.stringify(values)
	var status_file := FileAccess.open(tuning_status_path, FileAccess.WRITE)
	if status_file == null:
		_report_bridge_error("Could not write live tuning status: " + str(FileAccess.get_open_error()))
		return
	status_file.store_string(JSON.stringify({
		"source": source,
		"sequence": last_tuning_sequence,
		"pair_tick": pair_tick,
		"values": values,
		"live_stream": "project/.godot/paired-live-stream.csv",
		"live_stream_limit_ticks": LIVE_STREAM_LIMIT,
		"live_stream_rows": live_stream_rows.size(),
		"capture_active": pair_capture_active,
		"capture_path": capture_path
	}, "\t"))
	if status_file.get_error() != OK:
		_report_bridge_error("Could not write live tuning status: " + str(status_file.get_error()))
		status_file.close()
		return
	status_file.close()
	last_tuning_snapshot = snapshot

func _report_bridge_error(message: String) -> void:
	bridge_status_label.text = message
	if last_bridge_error != message:
		push_error(message)
		last_bridge_error = message

func toggle_pair_capture() -> void:
	if pair_capture_active:
		pair_capture_active = false
		if not _write_bounded_snapshot(capture_path, capture_start_tick):
			status_label.text = "Could not finish paired capture."
			return
		status_label.text = "Saved bounded paired capture: " + capture_path
		print(status_label.text)
		_publish_tuning_status("capture")
		return
	var directory := _capture_directory()
	var dir_error := DirAccess.make_dir_recursive_absolute(directory)
	if dir_error != OK:
		status_label.text = "Could not create paired capture directory."
		push_error(status_label.text)
		return
	capture_path = directory.path_join("paired-plains-%s-%d.csv" % [
		Time.get_datetime_string_from_system().replace(":", "-"), Time.get_ticks_usec()])
	capture_start_tick = pair_tick
	pair_capture_active = true
	status_label.text = "Recording a rolling paired capture (max %d ticks)." % LIVE_STREAM_LIMIT
	if not _write_bounded_snapshot(capture_path, capture_start_tick):
		pair_capture_active = false
		status_label.text = "Could not create paired capture."
		return
	_publish_tuning_status("capture")

func _capture_directory() -> String:
	var checkout := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	if FileAccess.file_exists(checkout.path_join("main/CMakeLists.txt")):
		return checkout.path_join("captures")
	return ProjectSettings.globalize_path("user://captures")

func _capture_header() -> PackedStringArray:
	var header := PackedStringArray([
		"seconds", "pair_tick", "reset", "move", "jump", "crouch", "relax", "plant",
		"clock_x", "clock_y", "clock_vx", "clock_vy", "clock_grounded",
		"parkour_x", "parkour_y", "parkour_vx", "parkour_vy", "parkour_phase", "parkour_support"])
	for key in TUNING_KEYS:
		header.push_back("tuning_" + key)
	if parity_left != null:
		header.append_array(PackedStringArray(["aim_x","aim_y","fire","xpbd_steps","physical_profile"]))
		for i in 12:
			for field in ["ref_x","ref_y","xp_x","xp_y"]:
				header.push_back(field+"_"+str(i))
	return header

func _make_pair_row(move: float, jump: bool, crouch: bool, relax: bool, plant: bool) -> PackedStringArray:
	var clock_state: Dictionary = clockwork.body_state(0)
	var parkour_state: Dictionary = parkour.armed_frame()
	var tuning: Dictionary = parkour_room.get("live_tuning")
	var row := PackedStringArray([
		str(snappedf(float(pair_tick) / 120.0, 0.000001)), str(pair_tick), str(int(capture_reset)),
		str(move), str(int(jump)), str(int(crouch)), str(int(relax)), str(int(plant)),
		str(snappedf(clock_state.position.x, 0.000001)), str(snappedf(clock_state.position.y, 0.000001)),
		str(snappedf(clock_state.velocity.x, 0.000001)), str(snappedf(clock_state.velocity.y, 0.000001)),
		str(int(clock_state.grounded)),
		str(snappedf(parkour_state.center.x, 0.000001)), str(snappedf(parkour_state.center.y, 0.000001)),
		str(snappedf(parkour_state.velocity.x, 0.000001)), str(snappedf(parkour_state.velocity.y, 0.000001)),
		str(parkour_state.phase), str(int(parkour_state.support))])
	for key in TUNING_KEYS:
		row.push_back(str(tuning.get(key, "")))
	if parity_left != null:
		row.append_array(PackedStringArray([str(shared_cursor.x),str(shared_cursor.y),str(int(shared_fire)),str(parkour_state.get("physical_solver_steps",0)),str(int(parkour_state.get("clockwork_physical",false)))]))
		var rp := _reference_points(clock_state)
		var xp: PackedVector2Array = parkour_state.physical
		for i in 12:
			row.append_array(PackedStringArray([str(rp[i].x),str(rp[i].y),str(xp[i].x),str(xp[i].y)]))
	return row

func write_live_stream_snapshot() -> bool:
	if not _write_bounded_snapshot(live_stream_path):
		_report_bridge_error("Could not refresh the bounded paired live stream.")
		return false
	return true

func _write_bounded_snapshot(path: String, since_tick: int = -1) -> bool:
	var output := FileAccess.open(path, FileAccess.WRITE)
	if output == null:
		var open_error := "Could not write paired stream file %s: %s" % [path, FileAccess.get_open_error()]
		push_error(open_error)
		return false
	output.store_csv_line(_capture_header())
	var oldest_index := live_stream_next_index if live_stream_rows.size() == LIVE_STREAM_LIMIT else 0
	for i in live_stream_rows.size():
		var row := live_stream_rows[(oldest_index + i) % live_stream_rows.size()]
		if since_tick >= 0 and row[1].to_int() < since_tick:
			continue
		output.store_csv_line(row)
	var write_error := output.get_error()
	output.close()
	if write_error != OK:
		push_error("Paired stream write failed for %s: %s" % [path,write_error])
		return false
	return true

func _exit_tree() -> void:
	write_live_stream_snapshot()
	if pair_capture_active:
		_write_bounded_snapshot(capture_path,capture_start_tick)
		pair_capture_active = false
