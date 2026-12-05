extends SceneTree

const SCENE := preload("res://parkour_plains.tscn")
const STEP := 1.0 / 120.0
const FLOOR_Y := 646.0
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var room: OverhaulPlayground = SCENE.instantiate()
	root.add_child(room)
	room.set_process(false)
	room.get_node("Room").set_process(false)
	room.set_course_checkpoint(Vector2(640, 200))
	room.reset()

	var start: Dictionary = room.armed_frame()
	check(is_equal_approx(start.hip_position.y, 200.0), "drop starts at the requested height")
	check(start.surfaces.size() == 3, "drop uses the Plains floor and side walls")

	var impact_tick := -1
	var frame: Dictionary
	var max_fall_speed := 0.0
	for tick in 360:
		room.advance(STEP, 0.0, false, false, true)
		frame = room.armed_frame()
		max_fall_speed = maxf(max_fall_speed, frame.velocity.y)
		if frame.contacts > 0:
			impact_tick = tick + 1
			break
	check(impact_tick > 0, "X-held ragdoll makes ground contact after the drop")
	check(frame.phase == "Relax", "ragdoll remains in Relax at impact")
	check(frame.center.y < FLOOR_Y + 82.0, "impact does not tunnel through the floor")
	check(max_fall_speed > 100.0, "drop builds meaningful downward speed before impact")

	for _tick in 20:
		room.advance(STEP, 0.0, false, false, true)
	var held: Dictionary = room.armed_frame()
	check(held.phase == "Relax" and held.contacts > 0,
			"holding X keeps the body limp and grounded after impact")

	room.advance(STEP, 0.0, false, false, false)
	var released: Dictionary = room.armed_frame()
	check(released.phase != "Relax" and released.clockwork_root_active,
			"releasing X restores Parkour control after the drop")

	room.reset()
	var midair_start: Dictionary = room.armed_frame()
	for _tick in 60:
		room.advance(STEP, 0.0, false, false, true)
	var midair_relax: Dictionary = room.armed_frame()
	check(midair_relax.phase == "Relax" and midair_relax.contacts == 0 and
			midair_relax.center.y < FLOOR_Y - 80.0,
			"X is released before the falling body reaches the ground")

	room.advance(STEP, 0.0, false, false, false)
	var midair_release: Dictionary = room.armed_frame()
	check(midair_release.phase != "Relax" and midair_release.clockwork_root_active and
			midair_release.contacts == 0,
			"releasing X midair exits Relax before ground contact")

	var midair_landed := false
	for _tick in 360:
		room.advance(STEP, 0.0, false, false, false)
		frame = room.armed_frame()
		if frame.contacts > 0:
			midair_landed = true
			break
	check(midair_landed and frame.center.y < FLOOR_Y + 82.0,
			"the released body reaches the floor without tunneling")
	check(midair_start.hip_position.y < FLOOR_Y, "second drop starts above the same Plains floor")

	room.free()
	print("Parkour Plains Relax drop checks: ", failures, " failures; impact tick ", impact_tick,
			", peak downward speed ", snappedf(max_fall_speed, 2), " px/s.")
	quit(1 if failures else 0)
