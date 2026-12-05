extends SceneTree

const STEP := 1.0/120.0
var lab: OverhaulPlayground
var room: Node2D
var errors := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		printerr("FAIL ",message)
		errors+=1

func key(code: Key) -> void:
	var event:=InputEventKey.new()
	event.physical_keycode=code
	event.pressed=true
	root.push_input(event,true)
	event.pressed=false
	root.push_input(event,true)

func tick(move: float, jump:=false, relax:=false) -> Dictionary:
	lab.advance(STEP,move,jump,false,relax)
	room._process(STEP)
	return lab.armed_frame()

func traverse(direction: int, jumps: Array, destination: float) -> bool:
	var next:=0
	var frame:=lab.armed_frame()
	var previous_tick: int=frame.tick
	for i in 4300:
		var at_mark: bool=next<jumps.size() and direction*(frame.center.x-jumps[next])>=0
		var jump: bool=at_mark and frame.support
		if direction<0: jump=jump and frame.phase in ["Ground","Landing"]
		if jump: next+=1
		lab.set_cursor(frame.center+Vector2(direction*300,-15))
		frame=tick(0 if i<120 else direction,jump)
		if frame.tick<previous_tick: return false
		previous_tick=frame.tick
		if direction*(frame.center.x-destination)>=0 and frame.support: return true
	return false

func check_retries() -> void:
	room.select_pad(0,true)
	lab.set_armed_tuning("run_speed",110)
	key(KEY_R)
	var frame: Dictionary
	for i in 190:
		frame=tick(0 if i<110 else 1)
	check(frame.velocity.x>70 and frame.velocity.x<125,"F3 speed survives retry")
	lab.reset_armed_tuning()
	var previous_tick: int=frame.tick
	var fell:=false
	for i in 600:
		frame=tick(1)
		if frame.tick<previous_tick:
			fell=true
			break
		previous_tick=frame.tick
	check(fell and absf(frame.center.x-175)<3,"missing the gap returns to the pad")
	key(KEY_BRACKETRIGHT)
	check(room.checkpoint==1 and absf(lab.sample().center.x-1220)<3,"next pad hotkey")
	key(KEY_BRACKETLEFT)
	check(room.checkpoint==0,"previous pad hotkey")

func check_spillway_coyote_jump() -> void:
	room.select_pad(1,true)
	for i in 180: tick(0)
	var frame: Dictionary
	for i in 500:
		frame=lab.armed_frame()
		if frame.center.x>=1420 and frame.center.x<=1600 and not frame.support:
			for delay in 8: frame=tick(1)
			check(not frame.support,"spillway runner remains unsupported during the coyote window")
			var velocity_y: float=frame.velocity.y
			frame=tick(0,true)
			check(frame.phase=="Air" and frame.velocity.y<velocity_y-100,
					"coyote-time jump launches within 120 ms of losing foot support on the spillway")
			return
		frame=tick(1)
		if frame.center.x>1600: break
	check(false,"reached the unsupported rising spillway transition")

func check_brace_and_capture() -> void:
	room.select_pad(3,true)
	var pad: Vector2=room.Course.PADS[3]
	var reference_aim:=pad+Vector2(450,-105)
	var braced:=false
	var launched:=false
	for i in 370:
		lab.set_cursor(reference_aim)
		var before:=lab.armed_frame()
		var wall_jump: bool=before.phase=="Wall brace" and before.wall_hand and before.wall_foot
		braced=braced or wall_jump
		var frame:=tick(-1 if i>=232 else 0,i==240 or wall_jump)
		if frame.launches>0:
			launched=frame.velocity.x>250 and frame.velocity.y< -300
			break
	check(braced and launched,"free hand and foot brace the course wall and push off")
	lab.set_cursor(room.Course.TARGETS[2])
	check(room.fire(),"shoot the brace bay target after launch")
	key(KEY_P)
	var path: String=lab.sample().capture_path
	tick(0,false,true)
	key(KEY_R)
	tick(0)
	key(KEY_P)
	var file:=FileAccess.open(path,FileAccess.READ)
	check(file!=null and path.get_file().begins_with("parkour-"),"course recording is identifiable")
	if file:
		var columns:=file.get_csv_line()
		var row:=file.get_csv_line()
		var after_reset:=file.get_csv_line()
		var x:=columns.find("checkpoint_x")
		check(x>=0 and row.size()==columns.size() and absf(float(row[x])-pad.x)<.01,"capture includes the active checkpoint")
		check(after_reset[columns.find("reset")]=="1","capture includes the retry tick")
		file.close()
		DirAccess.remove_absolute(path)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	lab=load("res://armed_parkour.tscn").instantiate()
	root.add_child(lab)
	room=lab.get_node("Room")
	lab.set_process(false)
	room.set_process(false)
	var profile: Dictionary=room.get_tuning_profile()
	check(profile.has("air_roll_speed") and profile.has("mouse_sweep_gain") and profile.has("turn_acceleration") and
			profile.has("relax_air_acceleration") and profile.has("atom_self_collision"),
			"Floodworks exposes the calibrated movement profile")
	check(is_equal_approx(lab.armed_frame().mouse_sweep_gain,float(profile["mouse_sweep_gain"])),
			"Floodworks applies its calibrated profile to Armed control")
	check(is_equal_approx(lab.armed_frame().relax_air_acceleration,float(profile["relax_air_acceleration"])),
			"Floodworks applies its X air-acceleration profile")
	check(lab.armed_frame().atom_self_collision==true,"Floodworks prevents non-linked atom overlap")
	lab.set_armed_tuning("mouse_sweep_gain",.2)
	lab.set_armed_tuning("relax_air_acceleration",0)
	lab.set_armed_tuning("atom_self_collision",0)
	room.reset_tuning()
	check(is_equal_approx(lab.armed_frame().mouse_sweep_gain,float(profile["mouse_sweep_gain"])),
			"Floodworks tuning reset restores its calibrated profile")
	check(is_equal_approx(lab.armed_frame().relax_air_acceleration,float(profile["relax_air_acceleration"])),
			"Floodworks tuning reset restores its X air-acceleration profile")
	check(lab.armed_frame().atom_self_collision==true,"Floodworks tuning reset restores atom self-collision")
	room.reload_poses("res://armed/poses.json")
	check(lab.armed_frame().surfaces.size()==room.course.braceable.size(),"rendered edges installed in the XPBD world")
	check(traverse(1,[675,997,1560,2650,2780,4590,4795],5050) and room.finished,"continuous run to the finish")
	check(traverse(-1,[4795,4490,4342,4168,4000,3825,3138,1730,1165,815],200),"continuous return from the finish")
	check_spillway_coyote_jump()
	check_retries()
	check_brace_and_capture()
	lab.free()
	print("Floodworks checks: ",errors," failures")
	quit(1 if errors else 0)
