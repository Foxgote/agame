extends "wall_room.gd"

const Course = preload("parkour_course.gd")
const SPAWN_OFFSET := Vector2(0,-35)
# Floodworks keeps its course-tuned run profile; flat plains uses shared defaults.
const CALIBRATED_TUNING := {
	"run_speed": 245.0,
	"run_acceleration": 2550.0,
	"air_roll_speed": 1.3577767512585464,
	"mouse_sweep_gain": 0.4966616560272723,
	"turn_acceleration": 38.58818388950881,
	"relax_air_acceleration": 300.0,
	"atom_self_collision": 1.0,
}
var course := Course.new()
var checkpoint := 0
var finished := false
var look_ahead := 0.0

func get_tuning_profile() -> Dictionary:
	return CALIBRATED_TUNING

func _ready() -> void:
	super()
	add_child(course)
	course.z_index=-1
	if not lab.install_armed_course(course.endpoints,course.braceable,Course.PADS[0]+SPAWN_OFFSET):
		push_error("Could not install the Floodworks collision course.")
		return
	get_window().title="Switchyard · Floodworks"

func select_pad(index: int, retry: bool) -> void:
	checkpoint=clampi(index,0,Course.PADS.size()-1)
	course.mark_pad(checkpoint)
	lab.set_course_checkpoint(Course.PADS[checkpoint]+SPAWN_OFFSET)
	if retry:
		lab.reset()
		look_ahead=0
		finished=false
		flash=0
		note=""

func _process(delta: float) -> void:
	super(delta)
	if editor or state.is_empty(): return
	var center: Vector2=state.center
	if (center.x<1715 and center.y>Course.PIT_LINE) or center.y>Course.BOTTOM+60 or center.x < -100 or center.x>Course.WIDTH+100:
		select_pad(checkpoint,true)
		return
	if state.support:
		for i in Course.PADS.size():
			var pad: Vector2=Course.PADS[i]
			if absf(center.x-pad.x)<44 and absf(center.y-(pad.y-38))<24 and i!=checkpoint:
				select_pad(i,false)
				break
		if center.x>=Course.FINISH_X: finished=true

func _unhandled_input(event: InputEvent) -> void:
	if editor: return
	if event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:
			KEY_BRACKETLEFT: select_pad(checkpoint-1,true)
			KEY_BRACKETRIGHT: select_pad(checkpoint+1,true)
			KEY_R: select_pad(checkpoint,true)
			_:
				super(event)
				return
		get_viewport().set_input_as_handled()
		return
	super(event)

func update_camera(delta: float) -> void:
	var camera:=get_viewport().get_camera_2d()
	if not camera: return
	look_ahead=lerpf(look_ahead,clampf(state.velocity.x*.34,-90,90),1-exp(-5*delta))
	var center: Vector2=state.center
	var half_view:=minf(get_viewport_rect().size.x/(2*camera.zoom.x),Course.WIDTH*.5)
	camera.position=Vector2(clampf(center.x+look_ahead,half_view,Course.WIDTH-half_view),center.y-60)

func controls_text(phase: String, capture: String) -> String:
	var location: String="Course complete" if finished else Course.STATIONS[checkpoint]
	return "Floodworks   /   %s     ·     %s     %s\nA/D  Move / air-steer     Space  Jump     X + A/D  Air boost     X + mouse  Tumble     Click  Fire\nR  Retry pad     [ / ]  Change pad     P  Record     H  Rig     F2  Poses     F3  Tuning" % [location,phase,capture]

func range_targets() -> PackedVector2Array:
	return PackedVector2Array(Course.TARGETS)

func _draw() -> void:
	if state.is_empty(): return
	if flash>0:
		var color:=Color(Course.AMBER,clampf(flash/.10,0,1))
		draw_line(shot_start,shot_end,color,2,true)
		if hit: draw_circle(hit_target,TARGET_RADIUS,color,false,3,true)
	draw_rig(Course.MINT,Course.AMBER)
