extends SceneTree

var course: Node
var failures := 0
var capture_run := false
var capture_path := ""


func _initialize() -> void:
	call_deferred("_run")


func _check(condition: bool, message: String) -> void:
	if not condition and not capture_run:
		failures += 1
		printerr("FAIL: ", message, " | ", _state())


func _state() -> Dictionary:
	return course.call("get_course_state")


func _key(code: Key, pressed: bool) -> void:
	var event := InputEventKey.new()
	event.keycode = code
	event.physical_keycode = code
	event.pressed = pressed
	Input.parse_input_event(event)
	Input.flush_buffered_events()


func _frames(count: int) -> void:
	for frame in range(count):
		await physics_frame


func _run() -> void:
	course = ClassDB.instantiate(&"PhysicsTestChamber") as Node
	if course == null:
		printerr("Switchyard needs the built C++ extension")
		quit(1)
		return
	course.set("platformer_course", true)
	root.add_child(course)
	capture_run = "--capture" in OS.get_cmdline_user_args()
	if capture_run:
		capture_path = str(course.call("start_course_capture"))
		if capture_path.is_empty():
			printerr("Could not start benchmark recording")
			quit(1)
			return
	await _frames(3)
	_check(_state().grounded, "runner starts on the floor")

	_key(KEY_W, true)
	await _frames(4)
	_key(KEY_W, false)
	await _frames(45)
	_check(_state().jump_height > 157.0 and _state().jump_height < 170.0, "standing jump reaches its expected height")
	await _frames(45)
	_check(_state().grounded, "standing jump lands back on the floor")

	_key(KEY_W, true)
	await _frames(4)
	_key(KEY_W, false)
	await _frames(5)
	_key(KEY_X, true)
	await _frames(2)
	_check(_state().ragdoll and _state().velocity.y < -250.0, "ragdoll inherits upward momentum")
	_key(KEY_X, false)
	await _frames(15)
	_check(_state().ragdoll, "releasing X in midair waits for a surface")
	await _frames(100)
	_check(not _state().ragdoll and _state().grounded, "rig recovers after landing")
	_key(KEY_X, true)
	await _frames(65)
	_check(_state().ragdoll, "holding X keeps the rig limp even on the floor")
	_key(KEY_X, false)
	await _frames(30)
	_check(not _state().ragdoll, "releasing X on the floor restores control")

	course.call("reset_chamber")
	await _frames(3)
	_key(KEY_D, true)
	await _frames(25)
	_key(KEY_D, false)
	_check(_state().position.x < 140.0, "standing collider stops at the low tunnel")
	_key(KEY_A, true)
	await _frames(3)
	_key(KEY_W, true)
	await _frames(12)
	_check(not _state().grounded and _state().velocity.x > 250.0 and _state().velocity.y < 0.0,
		"jumping into the left wall kicks the runner back to the right")
	_key(KEY_A, false)
	_key(KEY_W, false)

	course.call("reset_chamber")
	await _frames(3)
	_key(KEY_S, true)
	_key(KEY_D, true)
	await _frames(21)
	_key(KEY_S, false)
	await _frames(2)
	_check(_state().crouched and _state().position.x > 170.0, "tunnel forces crouch while overhead is blocked")
	await _frames(19)
	_key(KEY_D, false)
	await _frames(30)
	_check(not _state().crouched and _state().position.x > 315.0, "runner stands after clearing the tunnel")

	for height in [553.0, 484.0, 414.0, 345.0, 275.0]:
		_key(KEY_W, true)
		await _frames(2)
		_key(KEY_W, false)
		_key(KEY_D, true)
		await _frames(60)
		_key(KEY_D, false)
		await _frames(20)
		_check(_state().grounded and absf(_state().position.y - height) < 1.0, "lands on the course platform")

	_check(_state().checkpoint, "landing on the middle platform activates the checkpoint")
	_key(KEY_D, true)
	await _frames(16)
	_check(_state().complete, "crossing the exit completes the course")
	for frame in range(100):
		if _state().position.x < 900.0:
			break
		await physics_frame
	_key(KEY_D, false)
	await _frames(5)
	_check(_state().grounded and absf(_state().position.y - 414.0) < 1.0, "falling returns to the checkpoint")

	_key(KEY_R, true)
	await _frames(4)
	_key(KEY_R, false)
	_check(_state().position.x < 100.0 and not _state().checkpoint and not _state().complete,
		"restart clears course progress")

	for slot in range(1, 10):
		course.call("reset_chamber")
		await _frames(3)
		var slot_key := (KEY_1 + slot - 1) as Key
		_key(slot_key, true)
		_key(slot_key, false)
		_check(_state().weapon_slot == slot, "number key selects weapon slot %d" % slot)
		course.call("fire_at", _state().target_position)
		await _frames(40)
		_check(_state().shots_fired == 1 and _state().projectile_impacts > 0 and _state().target_health < 100.0,
			"weapon in slot %d can hit and damage the target" % slot)

	course.call("reset_chamber")
	await _frames(3)
	_key(KEY_9, true)
	_key(KEY_9, false)
	course.call("fire_at", Vector2(263.0, 620.0))
	await _frames(38)
	_check(_state().target_health < 100.0 and _state().target_health > 15.0,
		"rocket floor impact damages the nearby target with falloff")

	if capture_run:
		course.call("stop_course_capture")
		var checkout := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
		if not capture_path.begins_with(checkout.path_join("captures")):
			failures += 1
			printerr("FAIL: Switchyard capture is not in the repository captures folder")
	elif failures == 0:
		print("Switchyard movement, ragdoll, course, and weapons smoke checks passed")
	quit(0 if failures == 0 else 1)
