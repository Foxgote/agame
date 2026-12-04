extends SceneTree

var failures := 0

func check(ok: bool, label: String) -> void:
	if not ok:
		printerr("FAIL ", label)
		failures += 1

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var yard = load("res://physics_switchyard.tscn").instantiate()
	root.add_child(yard)
	var sandbox = yard.sandbox
	sandbox.set_physics_process(false)
	var key := InputEventKey.new()
	key.physical_keycode = KEY_V
	key.pressed = true
	for i in [0, 1, 3]:
		check(yard.trial == i and sandbox.body_state(0).slot == 9, "trial selection and loadout")
		for t in 80: sandbox.advance_tick(0, false, false, false, false, Vector2.RIGHT * 800)
		for t in 3: sandbox.advance_tick(0, false, false, true, false, Vector2.RIGHT * 800)
		check(is_equal_approx(sandbox.body_state(0).stability, -.1), "held X deficit in trial %d" % i)
		for t in 160: sandbox.advance_tick(0, false, false, false, false, Vector2.RIGHT * 800)
		check("ms" in yard.display.text, "release timer reports the first zero crossing")
		var capture: String = sandbox.record()
		sandbox.advance_tick(0, false, false, false, false, Vector2.ZERO)
		yard._unhandled_key_input(key)
		check(sandbox.body_state(0).tick == 0 and yard.release_tick < 0, "trial switch resets both timer and world")
		var expected_dir := ProjectSettings.globalize_path("res://../../captures").simplify_path()
		check(capture.get_base_dir().simplify_path() == expected_dir and capture.get_file().begins_with("recovery120-%d-" % i),
			"capture identifies its trial in the checkout")
		var file := FileAccess.open(capture, FileAccess.READ)
		check(file != null, "saved playground capture")
		if file != null:
			var header := file.get_csv_line()
			var row := file.get_csv_line()
			check(row.size() == header.size(), "complete sample saved before trial reset")
			check(row[header.find("movement_revision")] == ("4" if i == 0 else "6"), "capture identifies the recovery solver")
			file.close()
			DirAccess.remove_absolute(capture)
	check(yard.trial == 0, "cycles back to the reference")
	yard.free()
	print("Physics Switchyard checks: ", failures, " failures")
	quit(1 if failures else 0)
