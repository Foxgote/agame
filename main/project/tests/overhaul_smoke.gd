extends SceneTree

var errors := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		errors += 1
		printerr("FAIL ", message)

func key(code: Key) -> void:
	var event := InputEventKey.new()
	event.physical_keycode = code
	event.keycode = code
	event.pressed = true
	root.push_input(event, true)
	event.pressed = false
	root.push_input(event, true)

func _initialize() -> void:
	call_deferred("run")

func check_capture(lab) -> void:
	lab.reset()
	key(KEY_P)
	var path: String = lab.sample().capture_path
	check(lab.sample().recording and path.get_file().begins_with("xpbd-"), "P starts an XPBD CSV")
	if not lab.sample().recording: return
	key(KEY_SPACE)
	lab.advance(3.0/120, 1, false, false, true, true)
	key(KEY_R)
	key(KEY_F)
	lab.advance(1.0/60, -1, false, true, false)
	key(KEY_F)
	key(KEY_P)
	check(not lab.sample().recording, "second P stops recording")
	var file := FileAccess.open(path, FileAccess.READ)
	check(file != null, "saved capture is readable")
	if file == null: return
	var header := file.get_csv_line()
	for field in ["seconds", "tick", "hz", "reset", "jump", "plant", "center_x", "grip_load", "p11_surfaces"]:
		check(header.has(field), "capture column " + field)
		if not header.has(field): return
	var count := 0
	while file.get_position() < file.get_length():
		var row := file.get_csv_line()
		check(row.size() == header.size(), "complete per-particle row")
		if row.size() != header.size(): break
		count += 1
		var after_reset := count == 4
		check(row[header.find("tick")].to_int() == (1 if after_reset else count), "simulation tick across reset")
		check(row[header.find("reset")].to_int() == int(after_reset), "reset explicitly marked")
		check(row[header.find("hz")].to_int() == (60 if after_reset else 120), "actual rate per row")
		check(row[header.find("jump")].to_int() == int(count == 1), "records the consumed jump press")
		check(row[header.find("plant")].to_int() == int(not after_reset), "records held E")
		var elapsed := (5.0 if after_reset else float(count)) / 120.0
		check(absf(row[header.find("seconds")].to_float() - elapsed) < .000002, "continuous recording time")
	check(count == 4, "one row per physics tick across a batched frame")
	file.close()
	DirAccess.remove_absolute(path)

func jump_to_ledge(lab, hz: int) -> void:
	var dt := 1.0 / hz
	for hang_ticks in [int(hz * .12), 2 * hz]:
		lab.reset()
		for i in 2 * hz:
			lab.advance(dt, 0, false, false, false)
		var caught := -1
		var anchor := Vector2.ZERO
		var unsupported := 0
		for i in 3 * hz:
			lab.advance(dt, -1 if caught < 0 else 0, i * dt < .34, false, false, true)
			var s: Dictionary = lab.sample()
			if caught < 0 and s.gripping:
				caught = i
				anchor = s.grip_anchor
			if caught >= 0:
				check(s.gripping and s.grip_anchor == anchor and s.grip_load <= 1.00001, "finite grip stays on its original anchor")
				if not s.support: unsupported += 1
				if i - caught == hang_ticks:
					var before: Vector2 = s.velocity
					lab.advance(dt, 0, false, false, false)
					var after: Dictionary = lab.sample()
					check(not after.gripping, "release E detaches on the next fixed tick")
					if hang_ticks < hz:
						check(before.length() > 15 and before.distance_to(after.velocity) < 20, "letting go carries swing velocity into flight")
						print(hz, " Hz hand plant at ", snappedf((caught+1)*dt,.01), " s, release speed ", snappedf(before.length(),.1), " -> ", snappedf(after.velocity.length(),.1), " px/s")
					break
		check(caught >= 0 and unsupported >= hang_ticks, "a jump from spawn can hang by one hand with boots clear")

func run() -> void:
	var lab = load("res://overhaul_playground.tscn").instantiate()
	var reference = load("res://clock_sandbox.tscn").instantiate()
	root.add_child(lab)
	root.add_child(reference)
	lab.set_process(false)
	reference.set_physics_process(false)
	for hold in [4, 32]:
		lab.reset()
		reference.reset_sandbox()
		reference.equip(7)
		for t in 180:
			lab.advance(1.0/120, 0, false, false, false)
			reference.advance_tick(0, false, false, false, false, Vector2(106,700))
		var start: float = lab.sample().center.y
		var old_start: float = reference.body_state(0).position.y
		var top := start
		var old_top := old_start
		for t in 150:
			lab.advance(1.0/120, 0, t < hold, false, false)
			reference.advance_tick(0, t < hold, false, false, false, Vector2(106,700))
			top = minf(top, lab.sample().center.y)
			old_top = minf(old_top, reference.body_state(0).position.y)
		print(hold, " ticks held: prototype COM ", snappedf(start-top,.1), " px, reference root ", snappedf(old_start-old_top,.1), " px")
		check(start-top > (40 if hold == 32 else 8), "playable jump")
		check(absf((start-top) - (old_start-old_top)) < 5, "armed reference jump envelope")
	lab.reset()
	reference.reset_sandbox()
	reference.equip(7)
	for t in 180:
		lab.advance(1.0/120, 0, false, false, false)
		reference.advance_tick(0, false, false, false, false, Vector2(106,700))
	var x: float = lab.sample().center.x
	var old_x: float = reference.body_state(0).position.x
	for t in 32:
		lab.advance(1.0/120, 1, false, false, false)
		reference.advance_tick(1, false, false, false, false, Vector2(106,700))
	print("First 32 run ticks: prototype ", snappedf(lab.sample().center.x-x,.1), " px, reference ", snappedf(reference.body_state(0).position.x-old_x,.1), " px")
	check(absf((lab.sample().center.x-x) - (reference.body_state(0).position.x-old_x)) < 4, "grounded acceleration from rest")
	reference.free()
	check_capture(lab)
	jump_to_ledge(lab, 120)
	key(KEY_F)
	jump_to_ledge(lab, 60)
	key(KEY_F)
	var endpoints := []
	for fps in [30,60,120,144]:
		lab.reset()
		for frame in fps*2: lab.advance(1.0/fps, 1, false, false, false)
		check(lab.sample().tick == 240, "fixed steps independent of render rate")
		endpoints.append(lab.sample().center)
		check(endpoints[0].distance_to(endpoints.back()) < .01, "same simulated trajectory")
	key(KEY_F)
	lab.reset()
	lab.advance(.5, 0, false, false, false)
	check(lab.sample().hz == 60 and lab.sample().tick == 8 and lab.sample().dropped_seconds > .35, "overload time is bounded and counted")
	key(KEY_F)
	key(KEY_G)
	lab.reset()
	for t in 12: lab.advance(1.0/120, 0, false, false, false)
	check(lab.sample().velocity.x > 30, "gravity key selects rightward acceleration")
	for i in 4: key(KEY_G)
	lab.reset()
	for t in 150: lab.advance(1.0/120, 0, false, false, false)
	key(KEY_SPACE)
	lab.advance(1.0/240, 0, false, false, false)
	lab.advance(1.0/240, 0, false, false, false)
	check(lab.sample().velocity.y < -100, "brief jump input survives a render without a sim step")
	lab.reset()
	for t in 120: lab.advance(1.0/120, 0, false, false, false)
	if DisplayServer.get_name() != "headless":
		await process_frame
		await RenderingServer.frame_post_draw
		var img := root.get_texture().get_image()
		check(img != null and not img.is_empty(), "playground produces a rendered frame")
		if img != null and OS.has_environment("OVERHAUL_TEST_IMAGE"):
			img.save_png(OS.get_environment("OVERHAUL_TEST_IMAGE"))
	key(KEY_P)
	var exit_path: String = lab.sample().capture_path
	lab.advance(1.0/120, 0, false, false, false)
	lab.free()
	if not exit_path.is_empty():
		check(FileAccess.get_file_as_string(exit_path).strip_edges().split("\n").size() == 2, "leaving the scene saves the last recorded tick")
		DirAccess.remove_absolute(exit_path)
	else:
		check(false, "started a second independent capture")
	print("Overhaul scene checks: ", errors, " failures")
	quit(1 if errors else 0)
