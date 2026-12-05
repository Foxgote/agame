extends "wall_room.gd"

const GROUND_Y := 646.0
const EXTENT := 5000.0
const WALL_TOP := -2000.0
const WALL_WIDTH := 50.0
const SPAWN := Vector2(640, 611)
var paired_display := false

func _ready() -> void:
	super()
	var endpoints := PackedVector2Array([
		Vector2(-EXTENT, GROUND_Y), Vector2(EXTENT, GROUND_Y),
		Vector2(-EXTENT, WALL_TOP), Vector2(-EXTENT, GROUND_Y),
		Vector2(EXTENT, WALL_TOP), Vector2(EXTENT, GROUND_Y),
	])
	if not lab.install_armed_course(endpoints, PackedByteArray([0, 0, 0]), SPAWN):
		push_error("Could not install the bounded Parkour plains.")

func configure_paired_display() -> void:
	paired_display = true
	hud.hide()
	header.hide()
	layout_tuning_panel()

func set_paired_tuning_visible(enabled: bool) -> void:
	tuning_visible = enabled
	tuning_panel.visible = enabled

func layout_tuning_panel() -> void:
	if not paired_display:
		return
	tuning_panel.position = Vector2(370, 8)
	tuning_panel.custom_minimum_size = Vector2(260, 340)
	var scroll := tuning_panel.get_child(0) as ScrollContainer
	scroll.custom_minimum_size = Vector2(260, 320)

func update_camera(_delta: float) -> void:
	var camera := get_viewport().get_camera_2d()
	if camera:
		camera.position.x = state.center.x + 100

func controls_text(phase: String, capture: String) -> String:
	return "Parkour plains   /   %s     %s\nA/D  Move / air-steer     Space  Jump     X + mouse  Tumble     Click  Fire\nR  Reset     H  Rig     F2  Poses     F3  Tuning" % [phase, capture]

func _draw() -> void:
	if state.is_empty():
		return
	var mint := Color("#80e1c6")
	var amber := Color("#ffbc79")
	var grid_minor := Color("#20323a")
	var grid_major := Color("#2a4149")
	draw_rect(Rect2(-EXTENT, -2000, EXTENT * 2, GROUND_Y + 2000), Color("#172734"))
	draw_rect(Rect2(-EXTENT - WALL_WIDTH, WALL_TOP, WALL_WIDTH, GROUND_Y - WALL_TOP), Color("#344d59"))
	draw_rect(Rect2(EXTENT, WALL_TOP, WALL_WIDTH, GROUND_Y - WALL_TOP), Color("#344d59"))
	draw_rect(Rect2(-EXTENT - WALL_WIDTH, WALL_TOP, WALL_WIDTH, GROUND_Y - WALL_TOP), Color("#65818b"), false, 1)
	draw_rect(Rect2(EXTENT, WALL_TOP, WALL_WIDTH, GROUND_Y - WALL_TOP), Color("#65818b"), false, 1)
	for x in range(-int(EXTENT), int(EXTENT) + 1, 64):
		var grid_color := grid_major if posmod(x, 256) == 0 else grid_minor
		draw_line(Vector2(x, -2000), Vector2(x, GROUND_Y), grid_color, 1, true)
	for y in range(-2000, int(GROUND_Y), 64):
		var grid_color := grid_major if posmod(y, 256) == 0 else grid_minor
		draw_line(Vector2(-EXTENT, y), Vector2(EXTENT, y), grid_color, 1, true)
	draw_rect(Rect2(-EXTENT, GROUND_Y, EXTENT * 2, 10000), Color("#344d59"))
	draw_rect(Rect2(-EXTENT, GROUND_Y, EXTENT * 2, 10000), Color("#65818b"), false, 1)
	draw_line(Vector2(-EXTENT, GROUND_Y), Vector2(EXTENT, GROUND_Y), Color("#80d9c4"), 2, true)
	draw_rig(mint, amber)
