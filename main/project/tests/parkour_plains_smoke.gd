extends SceneTree

const SCENE := preload("res://parkour_plains.tscn")
const STEP := 1.0 / 120.0
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func tick(room: OverhaulPlayground, move: float) -> Dictionary:
	room.advance(STEP, move, false, false, false)
	return room.armed_frame()

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var room: OverhaulPlayground = SCENE.instantiate()
	root.add_child(room)
	room.set_process(false)
	var room_ui: Node2D = room.get_node("Room")
	room_ui.set_process(false)
	var initial := room.armed_frame()
	check(initial.surfaces.size() == 3, "plain has a floor and two side walls")
	if initial.surfaces.size() == 3:
		var floor: Rect2 = initial.surfaces[0]
		check(is_zero_approx(floor.size.y) and is_equal_approx(floor.position.y, 646.0),
				"floor remains flat at the Clockwork plains height")
		check(is_equal_approx(floor.position.x, -5000.0) and is_equal_approx(floor.end.x, 5000.0),
				"flat floor matches the Clockwork Plains map bounds")
		var left_wall: Rect2 = initial.surfaces[1]
		var right_wall: Rect2 = initial.surfaces[2]
		check(is_zero_approx(left_wall.size.x) and is_equal_approx(left_wall.position.x, -5000.0) and
				is_equal_approx(left_wall.position.y, -2000.0) and is_equal_approx(left_wall.end.y, 646.0),
				"left wall reaches from the top of the test map to the floor")
		check(is_zero_approx(right_wall.size.x) and is_equal_approx(right_wall.position.x, 5000.0) and
				is_equal_approx(right_wall.position.y, -2000.0) and is_equal_approx(right_wall.end.y, 646.0),
				"right wall reaches from the top of the test map to the floor")
	for i in 240:
		tick(room, 0)
	var start := room.armed_frame()
	check(start.support, "Parkour rig settles onto the plain")
	for i in 32:
		tick(room, 1)
	var running := room.armed_frame()
	var run_distance: float = running.center.x - start.center.x
	check(run_distance >= 32 and run_distance <= 42 and running.velocity.x >= 180 and running.velocity.x <= 220,
			"run distance and speed stay near the measured Clockwork trace")
	for i in 30:
		tick(room, 0)
	var stopped := room.armed_frame()
	check(absf(stopped.velocity.x) < 2 and stopped.center.x - start.center.x < 55,
			"neutral input coasts to a stop within the Clockwork range")
	for i in 32:
		tick(room, -1)
	var reversed := room.armed_frame()
	check(reversed.velocity.x <= -180 and reversed.velocity.x >= -220 and
			reversed.center.x - start.center.x >= 5 and reversed.center.x - start.center.x <= 19,
			"reverse input follows the measured Clockwork turnaround")
	room.set_course_checkpoint(Vector2(4700, 611))
	room.reset()
	for i in 240:
		tick(room, 0)
	for i in 240:
		tick(room, 1)
	var at_edge := room.armed_frame()
	check(at_edge.center.x < 5050 and at_edge.center.y < 800,
			"the right wall prevents running off the end of the plain")
	room.free()
	print("Parkour plains checks: ", failures, " failures")
	quit(1 if failures else 0)
