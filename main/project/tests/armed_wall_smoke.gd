extends SceneTree
const Library=preload("res://armed/pose_library.gd")
const STEP:=1.0/120
var errors:=0
var lab: OverhaulPlayground
var room: Node2D

func check(ok: bool,message: String) -> void:
	if not ok:
		printerr("FAIL ",message)
		errors+=1

func key(code: Key) -> void:
	var e:=InputEventKey.new()
	e.physical_keycode=code
	e.keycode=code
	e.pressed=true
	root.push_input(e,true)
	e.pressed=false
	root.push_input(e,true)

func tick(move: float,jump: bool,relax: bool,aim: Vector2) -> Dictionary:
	lab.set_cursor(aim)
	lab.advance(STEP,move,jump,false,relax)
	return lab.armed_frame()

func sequence(hold_ticks: int, record: bool) -> void:
	lab.reset()
	var first_brace:=-1
	var launch:=-1
	var contact:=-1
	var landing:=-1
	var previous:=-PI/2
	var rotation:=0.0
	var contact_turn:=0.0
	var fired:=false
	var max_drive_flat:=0.0
	var as_path:=""
	var was_braced:=false
	var ready_at_landing:=false
	for i in 515:
		var before:=lab.armed_frame()
		if first_brace<0 and before.phase=="Wall brace":
			first_brace=i
			was_braced=before.wall_hand and before.wall_foot and before.wall==0
		var second_jump:=first_brace>=0 and i==first_brace+20
		var relax:=launch>=0 and i>launch+1 and i<=launch+hold_ticks
		var aim: Vector2=room.TARGET if launch>=0 and i<launch+150 else Vector2(750,505)
		if record and i==230:
			key(KEY_P)
			as_path=lab.sample().capture_path
			check(lab.sample().recording,"capture started")
		var move:=-1 if i>=232 and launch<0 else (1 if launch>=0 and i>=launch+65 else 0)
		var s:=tick(move,i==240 or second_jump,relax,aim)
		if launch<0 and s.launches>0:
			launch=i
			check(second_jump and was_braced,"launch requires a fresh jump and real hand/foot contacts")
			check(s.velocity.x>=300 and s.velocity.y < -340 and s.facing==1,"outward/upward wall push while aimed right")
		if i==243: check(s.velocity.x < -190 and s.facing==1,"armed back-jump")
		if launch>=0:
			rotation+=wrapf(s.orientation-previous,-PI,PI)
			if i==launch+8:
				var boosts_before: int=s.self_boosts
				fired=room.fire()
				check(s.phase=="Relax" and fired,"hit the dummy from the weapon hand during the flip")
				var after_shot:=lab.armed_frame()
				check(after_shot.self_boosts==boosts_before+1 and after_shot.self_boost_charge<s.self_boost_charge,
						"jump + X + click consumes charge and boosts along the gun aim")
			if contact<0 and i>launch+10 and s.contacts>0 and s.center.y>545:
				contact=i
				contact_turn=rad_to_deg(rotation)
			if contact<0 and i>launch+hold_ticks+1:
				check(s.phase=="Prepare" and s.pose_authority<.5 and s.move_authority<.1,"release in flight retains partial authority")
			if s.contacts and absf(cos(s.orientation+PI/2))<.42:
				max_drive_flat=maxf(max_drive_flat,s.move_authority)
			if contact>=0 and landing<0 and s.phase=="Landing":
				landing=i
				ready_at_landing=s.feet_ready
		previous=s.orientation
	check(fired and launch>=0 and contact>launch and landing>=contact and ready_at_landing,"contact-gated landing and return to control")
	check(lab.armed_frame().launches==1 and max_drive_flat<.1,"one launch and no prone walking")
	if hold_ticks==51:
		check(contact_turn>350 and contact_turn<385 and landing-contact<=5,"full forward flip into rapid feet-first recovery")
	else:
		check(contact_turn>120 and contact_turn<240 and landing-contact>10,"poor landing waits for support")
	print("X hold ",hold_ticks," ticks, first contact ",snappedf(contact_turn,.1)," deg, walk returned ",landing-contact," ticks later")
	if record:
		key(KEY_P)
		print("Recorded ",as_path)

func floor_and_air() -> void:
	var end_states: Array=[]
	for direction in [-1,0,1]:
		lab.reset()
		for i in 240: tick(0,false,false,Vector2(750,540))
		var start:=lab.armed_frame()
		for i in 120: tick(0,false,false,Vector2(750,540))
		var still:=lab.armed_frame()
		check(start.center.distance_to(still.center)<.15,"planted idle has subpixel drift")
		var turn:=0.0
		var previous: float=still.orientation
		for i in 600:
			var s:=tick(direction,false,true,Vector2(750,540))
			turn+=wrapf(s.orientation-previous,-PI,PI)
			previous=s.orientation
			if s.contacts: check(s.spin_authority==0,"grounded X cannot power a spot flip")
		check(absf(turn)<PI,"no repeated grounded flips with X held")
		end_states.append(lab.armed_frame().center)
	check(end_states[0].distance_to(end_states[2])<2,"grounded A/D gives the relaxed body no walking thrust")
	lab.reset()
	for i in 240: tick(0,false,false,Vector2(750,540))
	var run:=tick(1,false,false,Vector2(750,540))
	for i in 17: run=tick(1,false,false,Vector2(750,540))
	check(run.velocity.x>175,"strong planted acceleration")
	for i in 35: run=tick(-1,false,false,Vector2(750,540))
	check(run.velocity.x< -135,"responsive planted reversal")
	print("Grounded X+A / X+D end separation ",end_states[0].distance_to(end_states[2])," px")
	var spin_rates: Array[float]=[]
	var velocities: Array[Vector2]=[]
	for move in [-1,1]:
		lab.reset()
		for i in 210: tick(0,false,false,Vector2(750,540))
		tick(0,true,false,Vector2(750,540))
		for i in 60:
			var chest: Vector2=lab.armed_frame().physical[1]
			tick(move,false,true,chest+Vector2(100,0))
			if i==31: velocities.append(lab.armed_frame().velocity)
		var s:=lab.armed_frame()
		spin_rates.append(s.angular_velocity)
	check(spin_rates[1]-spin_rates[0]>1 and absf(spin_rates[1]-spin_rates[0])<12,"A/D adds bounded opposite roll to an aimed airborne tumble")
	check(velocities[1].x-velocities[0].x>10 and velocities[1].x-velocities[0].x<40 and absf(velocities[1].y-velocities[0].y)<.1,
			"air correction changes only horizontal momentum")
	lab.reset()
	for i in 210: tick(0,false,false,Vector2(750,540))
	tick(0,true,false,Vector2(750,540))
	for direction in [-1,1]:
		lab.reset()
		for i in 210: tick(0,false,false,Vector2(750,540))
		var chest: Vector2=lab.armed_frame().physical[1]
		for i in 40:
			chest=lab.armed_frame().physical[1]
			tick(direction,false,false,chest+Vector2(-direction*100,10))
		chest=lab.armed_frame().physical[1]
		tick(direction,true,false,chest+Vector2(-direction*100,10))
		var steered: Dictionary={}
		for i in 32:
			chest=lab.armed_frame().physical[1]
			steered=tick(direction,false,true,chest+Vector2(-direction*100,10))
		check(steered.facing==-direction and steered.angular_velocity*direction>0,
				"mouse aim biases forward rotation along movement for either facing (facing="+
				str(steered.facing)+", spin="+str(steered.angular_velocity)+")")

func wall_hand_target() -> Vector2:
	lab.reset()
	for i in 300:
		var s:=tick(-1 if i>=232 else 0,i==240,false,Vector2(750,505))
		if i>289 and s.wall>=0: return s.targets[9]-s.center
	check(false,"reached the wall for the authored pose comparison")
	return Vector2.ZERO

func check_wall_timeout_and_gravity() -> void:
	lab.reset()
	var caught:=false
	var expired:=false
	for i in 465:
		var s:=tick(-1 if i>=232 else 0,i>=240,false,Vector2(750,505))
		caught=caught or s.phase=="Wall brace"
		if caught and s.wall<0: expired=true
	check(caught and expired and lab.armed_frame().launches==0,"a held ground jump cannot retrigger and a wall brace expires")
	for i in 4: key(KEY_G)
	lab.reset()
	for i in 80:
		var s:=tick(-1,i==1,false,Vector2(750,505))
		check(s.wall<0 and not s.feet_ready and s.move_authority<.1,"zero gravity grants no floor drive or wall opportunity")
	key(KEY_G)

func editing() -> void:
	# Exercise the actual builder canvas, then install the saved slot in the playable scene.
	var builder=load("res://rig_builder/rig_builder.tscn").instantiate()
	root.add_child(builder)
	builder.open_armed_poses()
	var edit=builder.pose_editor
	var tmp:=OS.get_temp_dir().path_join("armed-poses-%d-%d.json"%[OS.get_process_id(),Time.get_ticks_usec()])
	edit.library_path=tmp
	edit.library.read(lab.rig_description().ids,Library.DEFAULT)
	var default_hand:=wall_hand_target()
	edit.select_pose(edit.library.data.slots.wall_brace)
	var original: PackedVector2Array=edit.doc.current()
	edit.name_input.text="Smoke brace"
	edit.new_pose(true)
	var end: Vector2=edit.canvas.point("a10")
	edit.canvas.press(end)
	var motion:=InputEventMouseMotion.new()
	motion.position=edit.canvas.origin()+(end+Vector2(3,-3))*edit.canvas.zoom
	edit.canvas._gui_input(motion)
	edit.canvas.release(end+Vector2(3,-3))
	var changed: PackedVector2Array=edit.doc.current()
	check(original[9].distance_to(changed[9])>1 and absf(changed[9].distance_to(changed[8])-original[9].distance_to(original[8]))<.06,"dragged palm changes pose while preserving forearm length")
	edit.undo()
	check(edit.doc.current()[9].distance_to(original[9])<.02,"pose drag undo")
	edit.canvas.press(edit.canvas.point("a10"))
	edit.canvas._gui_input(motion)
	edit.canvas.release(end+Vector2(3,-3))
	edit.slots.select(2)
	edit.assign_slot()
	check(edit.save_library() and room.reload_poses(tmp),"saved custom pose loads directly into the XPBD room")
	check(room.library.data.slots.wall_brace=="Smoke brace","custom name actually assigned to wall brace")
	check(wall_hand_target().distance_to(default_hand)>.25,"dragged hand changes the wall motor target in the actual solver")
	var saved:=Library.new()
	check(saved.read(lab.rig_description().ids,tmp) and saved.data.poses["Smoke brace"]!=saved.data.poses[edit.library.data.slots.idle],"named pose round-trip")
	saved.data.poses["Smoke brace"].erase("chest")
	check(not saved.install(lab),"incomplete rig rejected")
	DirAccess.remove_absolute(tmp)
	builder.free()
	room.reload_poses(Library.DEFAULT)

func freefall_scene() -> void:
	var freefall: OverhaulPlayground=load("res://armed_freefall.tscn").instantiate()
	root.add_child(freefall)
	freefall.set_process(false)
	var freefall_room=freefall.get_node("Room")
	freefall_room.set_process(false)
	var start:=freefall.armed_frame()
	check(start.surfaces.is_empty(),"freefall scene has no walls or floor")
	for i in 120: freefall.advance(STEP,0,false,false,false)
	var fallen:=freefall.armed_frame()
	check(fallen.center.y>start.center.y+250 and fallen.contacts==0 and fallen.wall<0,"freefall remains unobstructed under gravity")
	freefall.reset()
	freefall.set_armed_tuning("mouse_sweep_assist",1.0)
	freefall.set_armed_tuning("mouse_sweep_gain",.2)
	var sweep_frame:=freefall.armed_frame()
	var sweep_start:=deg_to_rad(-18.0)
	freefall.set_cursor(sweep_frame.physical[1]+Vector2(cos(sweep_start),sin(sweep_start))*220)
	freefall.advance(STEP,0,false,false,false)
	var previous: float=freefall.armed_frame().orientation
	var sweep_turn:=0.0
	for i in 112:
		sweep_frame=freefall.armed_frame()
		var angle:=deg_to_rad(-18.0-341.0*float(i+1)/112)
		freefall.set_cursor(sweep_frame.physical[1]+Vector2(cos(angle),sin(angle))*220)
		freefall.advance(STEP,-1,false,false,true)
		sweep_frame=freefall.armed_frame()
		sweep_turn+=wrapf(sweep_frame.orientation-previous,-PI,PI)
		previous=sweep_frame.orientation
	check(sweep_turn<deg_to_rad(-240) and sweep_turn>deg_to_rad(-430),
			"mouse sweep plus A produces one sustained backflip instead of reversing at the lower arc")
	print("Mouse sweep / A backflip turn: ",snappedf(rad_to_deg(sweep_turn),.1)," deg")
	var profile_errors: Array[float]=[]
	var profile_centers: Array[Vector2]=[]
	for enabled in [false,true]:
		freefall.reset()
		freefall.set_armed_tuning("relaxed_region_profile",1.0 if enabled else 0.0)
		var error_sum:=0.0
		var center:=Vector2.ZERO
		for i in 120:
			var frame:=freefall.armed_frame()
			var angle:=float(i)*TAU/60
			freefall.set_cursor(frame.physical[1]+Vector2(cos(angle),sin(angle))*160)
			freefall.advance(STEP,0,false,false,true)
			if i>=40:
				frame=freefall.armed_frame()
				error_sum+=frame.pose_error
				center=frame.center
		profile_errors.append(error_sum/80)
		profile_centers.append(center)
	check(absf(profile_errors[1]-profile_errors[0])>.1,"regional Relax profile changes pose tracking versus uniform fallback")
	check(profile_centers[1].distance_to(profile_centers[0])<.05,"regional pose retention leaves freefall center-of-mass motion unchanged")
	print("Relax pose error, uniform/regional: ",snappedf(profile_errors[0],.0001)," / ",snappedf(profile_errors[1],.0001))
	freefall.reset()
	for i in 60:
		var chest: Vector2=freefall.armed_frame().physical[1]
		freefall.set_cursor(chest+Vector2(100,0))
		freefall.advance(STEP,1,false,false,true)
	var steered:=freefall.armed_frame()
	check(steered.phase=="Relax" and steered.spin_authority>0 and steered.velocity.x>0 and steered.contacts==0,
			"freefall scene exposes ragdoll roll and A/D air steering")
	freefall.free()

func _initialize() -> void: call_deferred("run")

func run() -> void:
	lab=load("res://armed_wall_jump.tscn").instantiate()
	root.add_child(lab)
	lab.set_process(false)
	room=lab.get_node("Room")
	room.set_process(false)
	room.reload_poses(Library.DEFAULT)
	var record:=OS.get_cmdline_user_args().has("--capture")
	sequence(51,record)
	sequence(12,record)
	floor_and_air()
	check_wall_timeout_and_gravity()
	editing()
	freefall_scene()
	lab.free()
	print("Armed wall-jump checks: ",errors," failures")
	quit(1 if errors else 0)
