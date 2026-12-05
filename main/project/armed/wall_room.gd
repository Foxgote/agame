extends Node2D

const Library = preload("pose_library.gd")
const MilkyView = preload("milky_view.gd")
const TARGET := Vector2(425,575)
const TARGET_RADIUS := 17.0
const FLOOR_Y := 610.0
var library := Library.new()
var skin := MilkyView.new()
@onready var lab: OverhaulPlayground = get_parent()
var state := {}
var hud := Label.new()
var layer := CanvasLayer.new()
var header := ColorRect.new()
var note := ""
var shot_start := Vector2.ZERO
var shot_end := Vector2.ZERO
var flash := 0.0
var hit := false
var hit_target := Vector2.ZERO
var editor: Control
var last_tick := 0
var tuning_panel := PanelContainer.new()
var tuning_visible := false
var freefall_mode := false
var live_tuning := {}
var tuning_controls := {}

func _ready() -> void:
	freefall_mode=lab.is_armed_freefall()
	add_child(skin)
	add_child(layer)
	header.color=Color("#142027")
	header.mouse_filter=Control.MOUSE_FILTER_IGNORE
	layer.add_child(header)
	header.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	header.offset_bottom=99
	layer.add_child(hud)
	hud.position=Vector2(24,14)
	hud.add_theme_font_size_override("font_size",17)
	build_tuning_panel()
	apply_tuning_profile()
	reload_poses()

func get_tuning_profile() -> Dictionary:
	return {}

func apply_tuning_profile() -> void:
	var profile:=get_tuning_profile()
	for key: String in profile:
		lab.set_armed_tuning(key,float(profile[key]))
		live_tuning[key]=float(profile[key])

func build_tuning_panel() -> void:
	live_tuning.clear()
	tuning_controls.clear()
	tuning_panel.visible=false
	tuning_panel.position=Vector2(990,110)
	tuning_panel.custom_minimum_size=Vector2(260,390)
	tuning_panel.mouse_filter=Control.MOUSE_FILTER_STOP
	var surface:=StyleBoxFlat.new()
	surface.bg_color=Color("#1c2b30")
	surface.set_content_margin(SIDE_TOP,10)
	surface.set_content_margin(SIDE_BOTTOM,10)
	surface.set_content_margin(SIDE_LEFT,12)
	surface.set_content_margin(SIDE_RIGHT,12)
	tuning_panel.add_theme_stylebox_override("panel",surface)
	var scroll:=ScrollContainer.new()
	scroll.custom_minimum_size=Vector2(260,390)
	scroll.horizontal_scroll_mode=ScrollContainer.SCROLL_MODE_DISABLED
	tuning_panel.add_child(scroll)
	layer.add_child(tuning_panel)
	var box:=VBoxContainer.new()
	scroll.add_child(box)
	var heading:=Label.new()
	heading.text="Live tuning"
	heading.add_theme_font_size_override("font_size",21)
	box.add_child(heading)
	add_slider(box,"Gait speed","run_speed",200,100,500,5)
	add_slider(box,"Clockwork ground-drive scale","run_acceleration",1600,500,5000,50)
	add_slider(box,"Clockwork air-steer scale","air_acceleration",145,0,600,5)
	add_slider(box,"X directional air boost","relax_air_acceleration",0,0,600,10)
	add_slider(box,"Relax horizontal drag","relax_horizontal_drag",180,0,600,10)
	add_slider(box,"Jump speed","jump_speed",240,100,600,5)
	add_slider(box,"Wall push outward","push_out",305,100,600,5)
	add_slider(box,"Wall push upward","push_up",365,100,700,5)
	add_slider(box,"Gun self-boost strength","shot_boost_speed",180,0,600,10)
	add_slider(box,"Mouse flip speed","turn_speed",7.5,0,20,.1)
	add_slider(box,"Mouse flip acceleration","turn_acceleration",27,0,80,1)
	add_check(box,"Use mouse sweep assist","mouse_sweep_assist",true)
	add_check(box,"Sample-timed steering (trial)","sampled_steering",false)
	add_check(box,"Prevent atom overlap","atom_self_collision",false)
	add_slider(box,"Mouse sweep influence","mouse_sweep_gain",.2,0,1.4,.01)
	add_slider(box,"A/D ragdoll roll","air_roll_speed",5.5,0,15,.1)
	add_slider(box,"A/D roll acceleration","air_roll_acceleration",45,0,80,1)
	add_slider(box,"Forward-facing A/D roll","forward_air_roll_scale",.35,0,1,.05)
	add_slider(box,"Uniform Relax fallback","ragdoll_pose_retention",.02,0,.4,.01)
	add_check(box,"Use regional Relax profile","relaxed_region_profile",true)
	add_slider(box,"Relax pelvis/chest","relax_pelvis_chest_weight",.03,0,1,.005)
	add_slider(box,"Relax neck/head","relax_neck_head_weight",.025,0,1,.005)
	add_slider(box,"Relax knees","relax_knee_weight",.02,0,1,.005)
	add_slider(box,"Relax feet","relax_foot_weight",.02,0,1,.005)
	add_slider(box,"Relax free arm","relax_free_arm_weight",.015,0,1,.005)
	add_slider(box,"Relax weapon arm","relax_weapon_arm_weight",.12,0,1,.01)
	add_slider(box,"Wall brace duration","brace_duration",.72,.05,2,.01)
	var reset:=Button.new()
	reset.text="Reset tuning"
	reset.pressed.connect(reset_tuning)
	box.add_child(reset)
	var close:=Button.new()
	close.text="Close tuning"
	close.pressed.connect(func(): tuning_visible=false; tuning_panel.visible=false)
	box.add_child(close)

func add_check(parent: VBoxContainer,title: String,key: String,initial: bool) -> void:
	var button:=CheckButton.new()
	button.text=title
	button.button_pressed=initial
	button.toggled.connect(func(enabled):
		set_live_tuning(key,1.0 if enabled else 0.0))
	live_tuning[key]=1.0 if initial else 0.0
	tuning_controls[key]=button
	parent.add_child(button)

func add_slider(parent: VBoxContainer,title: String,key: String,initial: float,min_value: float,max_value: float,step: float) -> void:
	var profile:=get_tuning_profile()
	if profile.has(key):
		initial=float(profile[key])
		step=minf(step,.001)
	var label:=Label.new()
	label.text="%s: %.2f"%[title,initial]
	parent.add_child(label)
	var slider:=HSlider.new()
	slider.min_value=min_value
	slider.max_value=max_value
	slider.step=step
	slider.value=initial
	slider.value_changed.connect(func(value):
		set_live_tuning(key,value))
	live_tuning[key]=initial
	tuning_controls[key]={"slider":slider,"label":label,"title":title}
	parent.add_child(slider)

func can_set_live_tuning(key: String,value: float) -> bool:
	if not is_finite(value) or not tuning_controls.has(key):
		return false
	var control: Variant=tuning_controls[key]
	if control is CheckButton:
		return is_equal_approx(value,0.0) or is_equal_approx(value,1.0)
	if control is Dictionary:
		var slider: HSlider=control["slider"]
		return value>=slider.min_value and value<=slider.max_value
	return false

func set_live_tuning(key: String,value: float) -> bool:
	if not can_set_live_tuning(key,value):
		push_error("Rejected live tuning value for %s: %s" % [key,value])
		return false
	var control: Variant=tuning_controls[key]
	var applied_value := value
	if control is CheckButton:
		var enabled := value>=0.5
		control.set_pressed_no_signal(enabled)
		applied_value=1.0 if enabled else 0.0
	else:
		var slider: HSlider=control["slider"]
		var label: Label=control["label"]
		slider.set_value_no_signal(value)
		applied_value=slider.value
		label.text="%s: %.2f"%[control["title"],applied_value]
	lab.set_armed_tuning(key,applied_value)
	live_tuning[key]=applied_value
	return true

func reset_tuning() -> void:
	lab.reset_armed_tuning()
	apply_tuning_profile()
	tuning_panel.queue_free()
	tuning_panel=PanelContainer.new()
	build_tuning_panel()
	layout_tuning_panel()
	tuning_panel.visible=true

func layout_tuning_panel() -> void:
	pass

func reload_poses(path: String = "") -> bool:
	var ids: PackedStringArray=lab.rig_description().ids
	if not library.read(ids,path) or not library.install(lab):
		note=library.error
		if library.data.is_empty() and library.read(ids,Library.DEFAULT):
			library.install(lab)
			note+=" Using built-in poses."
		return false
	note=""
	return true

func _process(delta: float) -> void:
	if editor: return
	state=lab.armed_frame()
	if state.tick<last_tick:
		flash=0
	last_tick=state.tick
	skin.show_pose(state.points,state.aim,state.facing,state.wall>=0)
	update_camera(delta)
	flash=maxf(0,flash-delta)
	var capture: String = "REC  ·  P to save" if state.recording else state.capture_status
	var phase: String = state.phase
	if phase=="Wall brace": phase="Braced  ·  press Jump"
	elif phase=="Push-off": phase="Push-off  ·  hold X and aim down"
	hud.text=controls_text(phase,capture)
	if state.dummy_hits: hud.text+="     Hits  %d"%state.dummy_hits
	if note: hud.text+="\n"+note
	queue_redraw()

func update_camera(_delta: float) -> void:
	var camera:=get_viewport().get_camera_2d()
	if camera:
		if freefall_mode: camera.position=state.center
		else: camera.position.x=clampf(state.center.x+100,518,825)

func controls_text(phase: String, capture: String) -> String:
	if freefall_mode:
		return "Free-fall control test   /   %s     %s\nA/D  Air steer and roll     X + mouse  Tumble\nG  Gravity     R  Reset     H  Rig     P  Record     F3  Tuning" % [phase,capture]
	return "Armed wall jump   /   %s     %s\nA/D  Move     Space  Jump     X + mouse  Tumble     Click  Fire\nP  Record     H  Rig     R  Reset     F2  Poses     F3  Tuning     T  Reload" % [phase,capture]

func _unhandled_input(event: InputEvent) -> void:
	if editor: return
	if event is InputEventMouseButton and event.button_index==MOUSE_BUTTON_LEFT and event.pressed:
		lab.set_cursor(lab.get_local_mouse_position())
		fire()
	elif event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:
			KEY_F2: open_editor()
			KEY_F3:
				tuning_visible=not tuning_visible
				tuning_panel.visible=tuning_visible
			KEY_T:
				if reload_poses(): note="Saved poses loaded."
			_: return
	else: return
	get_viewport().set_input_as_handled()

func open_editor() -> void:
	if editor: return
	lab.set_process(false)
	lab.set_process_unhandled_input(false)
	editor=preload("res://rig_builder/pose_editor.gd").new()
	editor.setup(lab.rig_description(),true)
	layer.add_child(editor)
	editor.closed.connect(func():
		editor.queue_free()
		editor=null
		reload_poses()
		lab.set_process(true)
		lab.set_process_unhandled_input(true))

func range_targets() -> PackedVector2Array:
	return PackedVector2Array([TARGET])

func fire() -> bool:
	var s:=lab.armed_frame()
	shot_start=s.physical[11]
	var aim: Vector2=s.aim
	shot_end=shot_start+aim*1800
	for wall: Rect2 in s.surfaces:
		var cross_point=Geometry2D.segment_intersects_segment(shot_start,shot_end,wall.position,wall.end)
		if cross_point!=null: shot_end=cross_point
	hit=false
	for target in range_targets():
		var offset:=target-shot_start
		var along:=offset.dot(aim)
		var miss:=offset.length_squared()-along*along
		if miss<=TARGET_RADIUS*TARGET_RADIUS:
			var distance:=along-sqrt(maxf(0,TARGET_RADIUS*TARGET_RADIUS-miss))
			if distance>=0 and distance<=shot_start.distance_to(shot_end):
				shot_end=shot_start+aim*distance
				hit_target=target
				hit=true
	lab.report_shot(hit)
	if lab.apply_shot_boost(aim): note="Gun boost along shot direction"
	flash=.13
	queue_redraw()
	return hit

func _draw() -> void:
	if state.is_empty(): return
	var mint:=Color("#80e1c6")
	var amber:=Color("#ffbc79")
	if freefall_mode:
		draw_rect(Rect2(-100000,-100000,200000,200000),Color("#142027"))
	else:
		draw_rect(Rect2(-300,-100,2100,1100),Color("#142027"))
		draw_rect(Rect2(210,170,950,440),Color("#1c2a32"))
		draw_rect(Rect2(210,FLOOR_Y,950,32),Color("#36494e"))
		for face: Rect2 in state.surfaces:
			draw_line(face.position,face.end,Color("#86a7ab"),3,true)
		draw_line(Vector2(210,395),Vector2(210,553),amber,4,true)
		draw_string(ThemeDB.fallback_font,Vector2(223,375),"Back-jump into this wall",HORIZONTAL_ALIGNMENT_LEFT,-1,13,amber)
		draw_line(TARGET+Vector2.DOWN*14,Vector2(TARGET.x,FLOOR_Y),Color("#a0adae"),5)
		draw_circle(TARGET,TARGET_RADIUS,Color("#344a52"),true,-1,true)
		draw_circle(TARGET,TARGET_RADIUS,amber if flash>0 and hit else mint,false,2,true)
		draw_circle(TARGET,5,amber if flash>0 and hit else mint,true,-1,true)
		if flash>0: draw_line(shot_start,shot_end,Color(amber,clampf(flash/.10,0,1)),2,true)
	draw_rig(mint,amber)

func draw_rig(mint: Color, amber: Color) -> void:
	if state.overlay:
		var p: PackedVector2Array=state.points
		var t: PackedVector2Array=state.targets
		for bone: Vector2i in lab.rig_description().links:
			draw_line(t[bone.x],t[bone.y],Color(mint,.7),1,true)
		for point in p: draw_circle(point,2,amber)
		for normal: Rect2 in state.normals: draw_line(normal.position,normal.end,amber,1,true)
