extends SceneTree

const SCENE := preload("res://clockwork_plains.tscn")
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", message)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var sandbox: Node = SCENE.instantiate()
	root.add_child(sandbox)
	await physics_frame

	check(is_equal_approx(sandbox.body_state(0).position.x, 640), "player spawns in the center of the plain")
	for x in [20.0, 640.0, 1260.0]:
		check(sandbox.surface_fraction(Vector2(x, 500), Vector2(x, 700)) < 1, "continuous flat ground at x=%s" % x)
	for y in [0.0, 300.0, 600.0]:
		check(sandbox.surface_fraction(Vector2(-5100, y), Vector2(-4900, y)) < 1, "left wall blocks the edge at y=%s" % y)
		check(sandbox.surface_fraction(Vector2(4900, y), Vector2(5100, y)) < 1, "right wall blocks the edge at y=%s" % y)
	for y in [150.0, 300.0, 600.0]:
		check(sandbox.surface_fraction(Vector2(20, y), Vector2(1260, y)) >= 1, "open air without obstacles at y=%s" % y)

	sandbox.free()
	print("Clockwork plains checks: ", failures, " failures")
	quit(1 if failures else 0)
