extends SceneTree

var lab
var errors := 0
var fired := 0
var hits := 0
var breaks := 0

func check(ok: bool, label: String) -> void:
	if not ok:
		printerr("FAIL ", label)
		errors += 1

func _initialize() -> void:
	call_deferred("run")

func step(aim: Vector2, fire := false) -> void:
	lab.sandbox.advance_tick(0, false, false, false, fire, aim)

func note_shot() -> void:
	fired += 1

func note_hit(_tick: int) -> void:
	hits += 1

func note_wound(_point: Vector2, _direction: Vector2, _loss: float, _bone: String, broke: bool) -> void:
	if broke:
		breaks += 1

func reset_range(upgrade: bool, blood: bool) -> void:
	fired = 0
	hits = 0
	breaks = 0
	lab.powered = upgrade
	lab.blood_enabled = blood
	lab.sandbox.reset_sandbox()

func shoot_dummy() -> void:
	for i in 80:
		step(Vector2(430, 590))
	var point: Vector2 = lab.sandbox.body_state(1).atoms[4]
	for i in 16: step(point)
	var player: PackedVector2Array = lab.sandbox.body_state(0).atoms
	var aim := player[5] + player[4].direction_to(point) * 900
	step(aim, true)
	check(lab.discharge.playing and fired == 1, "one discharge on trigger")
	check(not lab.impact.playing and hits == 0, "shot takes time to reach the dummy")
	for i in 53:
		step(aim, i == 1)
	check(fired == 1, "cooldown rejects immediate repeat press")

func test_range_capture() -> void:
	reset_range(true, false)
	var path: String = lab.sandbox.record()
	shoot_dummy()
	lab.sandbox.record()
	var file := FileAccess.open(path, FileAccess.READ)
	var header := Array(file.get_csv_line())
	var blood_column := header.find("atom_blood")
	var arms_column := header.find("broken_arms")
	var power_column := header.find("pellet_power")
	var saw_blood := false
	var saw_break := false
	var saw_ray := false
	check(blood_column >= 0 and arms_column >= 0 and power_column >= 0, "CSV includes atom blood, broken regions and pellet settings")
	while file.get_position() < file.get_length():
		var row := file.get_csv_line()
		if row.size() != header.size(): continue
		if row[1] == "1":
			saw_blood = saw_blood or row[blood_column].to_float() > 0
			saw_break = saw_break or row[arms_column] == "1"
		elif row[1] == "0":
			saw_ray = saw_ray or is_equal_approx(row[power_column].to_float(), 2.1)
	check(saw_blood and saw_break and saw_ray, "CSV preserves live damage and blood with visual effects disabled")
	file.close()
	DirAccess.remove_absolute(path)

func test_blood_on_floor() -> void:
	reset_range(true, true)
	for i in 8: lab.effects.emit_flow(Vector2(500, 640), Vector2.ZERO, 1)
	var clouds := 0
	var splats := 0
	for d in lab.effects.drops:
		if d.splat: splats += 1
		else: clouds += 1
	check(clouds == 24 and splats == 8, "each flow unit creates three droplets and a short splat")
	for i in 120: step(Vector2.ZERO)
	var on_floor := 0
	var escaped := false
	for d in lab.effects.drops:
		if d.settled and is_equal_approx(d.at.y, 646.0): on_floor += 1
		if d.at.y > 646.01: escaped = true
	check(on_floor > 0 and not escaped, "drops settle on the real floor without crossing it")
	for i in 420: step(Vector2.ZERO)
	check(lab.effects.drops.is_empty(), "settled blood fades with the effect animation")
	lab.effects.emit_flow(Vector2(500, 640), Vector2.RIGHT * 200, 16)
	check(lab.effects.drops.any(func(d): return d.spark) and lab.effects.drops.any(func(d): return d.splat), "large hits mix armor sparks and blood")

func test_weapon_slots() -> void:
	for slot in range(1, 10):
		reset_range(true, false)
		lab.sandbox.equip(slot)
		for i in 80: step(Vector2(446, 590))
		for i in 850:
			var dummy = lab.sandbox.body_state(1)
			if dummy.broken_regions != 0: break
			var target: Vector2 = dummy.atoms[5]
			step(target, i % 32 == 0)
		check(lab.sandbox.body_state(1).broken_regions != 0, "weapon slot %d breaks a dummy region" % slot)
		check(lab.impact.playing, "a direct hit plays a body sound in slot %d" % slot)

func monitor(player: AudioStreamPlayer) -> AudioEffectCapture:
	AudioServer.add_bus()
	var index := AudioServer.bus_count - 1
	AudioServer.set_bus_name(index, player.name)
	var capture := AudioEffectCapture.new()
	capture.buffer_length = .8
	AudioServer.add_bus_effect(index, capture)
	player.bus = player.name
	return capture

func peak(capture: AudioEffectCapture) -> float:
	var amplitude := 0.0
	for sample in capture.get_buffer(capture.get_frames_available()):
		amplitude = maxf(amplitude, maxf(absf(sample.x), absf(sample.y)))
	return amplitude

func rendered_image() -> Image:
	await process_frame
	await RenderingServer.frame_post_draw
	return root.get_texture().get_image()

func test_archive_rendering() -> void:
	var effects = lab.effects
	check(effects.instances != null, "archive blood clips loaded into the batch")
	if DisplayServer.get_name() == "headless" or effects.instances == null: return
	reset_range(true, true)
	var before := await rendered_image()
	effects.emit_flow(Vector2(580, 410), Vector2.ZERO, 1)
	var after := await rendered_image()
	var red := 0
	for y in range(391, 429):
		for x in range(562, 598):
			var color := after.get_pixel(x, y)
			if color.r > color.g * 2 and color != before.get_pixel(x, y): red += 1
	check(red >= 4, "instanced archive blood renders red at the hit point")
	reset_range(true, false)
	var aim := Vector2(900, 580)
	for i in 65: step(aim)
	step(aim, true)
	for i in 8: step(aim)
	var sprites := await rendered_image()
	lab.sandbox.set_ray_bolt(null)
	lab.sandbox.queue_redraw()
	var fallback := await rendered_image()
	var changed := 0
	for y in range(470, 642):
		for x in range(150, 375):
			if sprites.get_pixel(x, y) != fallback.get_pixel(x, y): changed += 1
	check(changed > 150, "archive projectile renders in flight at the shot position")
	reset_range(true, true)

func run() -> void:
	lab = load("res://ray_range.tscn").instantiate()
	root.add_child(lab)
	lab.sandbox.set_physics_process(false)
	if "--check-archive" in OS.get_cmdline_user_args():
		await test_archive_rendering()
		var aim := Vector2(34, 584)
		check(lab.sandbox.body_state(0).ray_frame == 2, "archive gun displays its ready frame")
		check(lab.discharge.stream is AudioStreamMP3 and lab.impact.stream is AudioStreamMP3, "both archive sounds are loaded")
		step(aim, true)
		for n in 4: step(aim)
		check(lab.sandbox.body_state(0).ray_frame == 3, "archive clip advances one frame in four physics ticks")
		for n in 208: step(aim)
		check(lab.sandbox.body_state(0).ray_frame == 2, "archive gun returns to its ready frame")
	lab.sandbox.ray_fired.connect(note_shot)
	lab.sandbox.ray_struck.connect(note_hit)
	lab.sandbox.wound.connect(note_wound)
	var muzzle_audio := monitor(lab.discharge)
	var hit_audio := monitor(lab.impact)
	reset_range(true, true)
	check(lab.sandbox.body_state(0).slot == 9 and lab.sandbox.body_state(1).skin == "PB2", "starts with ray gun and the existing dummy")
	shoot_dummy()
	check(hits > 0 and hits <= 4 and lab.sandbox.body_state(1).hit_count == hits, "scatter hits go through the native dummy")
	check(lab.impact.playing and lab.effects.drops.size() > 0, "target strike plays audio and spawns blood")
	check(lab.sandbox.body_state(0).body_passes > 0, "upgraded pellets continue after hitting a dummy")
	check(breaks > 0 and lab.break_count == breaks, "volley breaks a real attachment")
	var timeout := Time.get_ticks_msec() + 1200
	while hit_audio.get_frames_available() < 8192 and Time.get_ticks_msec() < timeout:
		await process_frame
	check(peak(muzzle_audio) > .01 and peak(hit_audio) > .01, "both events produce samples on their own audio bus")
	var mask: int = lab.sandbox.body_state(1).detached_mask
	var pieces: PackedVector2Array = lab.sandbox.body_state(1).atoms
	var loose := false
	for i in [1, 2, 3, 4, 7]:
		var anchor := 0 if i < 3 else 5
		if mask & (1 << i) and pieces[i].distance_to(pieces[anchor]) > 38: loose = true
	check(loose, "hit part travels independently of its old anchor")
	reset_range(true, false)
	shoot_dummy()
	check(lab.effects.drops.size() == 0 and lab.impact.playing, "blood toggle preserves hit sound")
	check(lab.sandbox.body_state(1).atoms == pieces and lab.sandbox.body_state(1).detached_mask == mask, "blood toggle preserves all physical outcomes")
	reset_range(true, true)
	lab.sandbox.equip(7)
	var bng_aim := Vector2(451, 590)
	for i in 80: step(bng_aim)
	step(bng_aim, true)
	for i in 85: step(bng_aim)
	check(breaks > 0 and lab.sandbox.body_state(1).broken_regions != 0 and hits == 0, "slot 7 breaks the existing dummy without the ray-hit signal")
	reset_range(false, true)
	shoot_dummy()
	check(hits > 0 and hits <= 3, "standard fires at most three bolts")
	reset_range(true, true)
	check(lab.sandbox.body_state(1).detached_mask == 0 and not lab.discharge.playing and not lab.impact.playing, "reset reattaches and clears both sounds")
	for i in 60: step(Vector2(34, 584))
	step(Vector2(34, 584), true)
	for i in 65: step(Vector2(34, 584))
	check(fired == 1 and hits == 0 and not lab.impact.playing and lab.surface_impact.playing, "wall and dummy sound distinct")
	check(lab.sandbox.body_state(0).wall_passes > 0, "ray crosses the thin left wall")
	test_blood_on_floor()
	test_range_capture()
	test_weapon_slots()
	lab.sandbox.reset_sandbox()
	# Allow the mix thread to release the stopped WAV playbacks before tearing down its buses.
	timeout = Time.get_ticks_msec() + 150
	while Time.get_ticks_msec() < timeout:
		await process_frame
	lab.free()
	AudioServer.remove_bus(AudioServer.get_bus_index("Impact"))
	AudioServer.remove_bus(AudioServer.get_bus_index("Discharge"))
	print("Ray range checks: ", errors, " failures")
	quit(1 if errors else 0)
