extends SceneTree

const Document = preload("res://rig_builder/rig_document.gd")
var errors := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		printerr("FAIL ", message)
		errors += 1

func _initialize() -> void:
	call_deferred("run")

func check_capsule_collisions() -> void:
	var doc := Document.new()
	doc.add_atom(Vector2(-48,0))
	doc.add_atom(Vector2(48,0))
	for atom in doc.data.atoms: atom.radius = 2
	var segment := doc.item(doc.add_segment("a1","a2","Forearm",7.0))
	var indices := {}
	var rail := Vector2(0,44)
	for shape in ["capsule","none"]:
		segment.collision = shape
		var sim := doc.preview(indices)
		sim.set_rail(rail,8)
		for i in 240: sim.step(1.0/120.0,Vector2(0,720),185)
		var p := sim.get_positions()
		var expected_y := 29.0 if shape == "capsule" else 183.0
		check(absf(p[0].y-expected_y)<.05 and absf(p[1].y-expected_y)<.05, "only the capsule bridges the narrow rail")
		check(absf(p[0].distance_to(p[1])-96)<.05,"distance constraint works with either collision setting")
		if shape == "capsule":
			sim.set_rail(rail,0)
			for i in 240: sim.step(1.0/120.0,Vector2(0,720),185)
			check(absf(sim.get_positions()[0].y-178)<.05,"capsule radius sets clearance from the floor")

	# A point on a pinned span can still push the free end. The contact must
	# clear the rail without moving the pin or changing the segment length.
	doc.item("a1").pinned = true
	segment.collision = "capsule"
	var pinned := doc.preview(indices)
	pinned.set_rail(Vector2(22,30),8)
	for i in 240: pinned.step(1.0/120.0,Vector2(0,720),185)
	var pose := pinned.get_positions()
	var nearest := Geometry2D.get_closest_point_to_segment(Vector2(22,30),pose[0],pose[1])
	check(pose[0] == Vector2(-48,0) and absf(nearest.distance_to(Vector2(22,30))-15)<.1,"off-center capsule contact pivots around pin")

	var legacy := doc.portable_data()
	legacy.segments[0].erase("capsule_radius")
	legacy.segments[0].erase("collision")
	check(doc.read_data(legacy) == "" and doc.item("s1").collision == "none","old files open with atom-only contact")
	var invalid := doc.portable_data()
	invalid.segments[0].capsule_radius = -1
	check(doc.read_data(invalid) != "" and doc.item("s1").capsule_radius > 0,"invalid radius cannot replace rig")

func run() -> void:
	check_capsule_collisions()
	var builder = load("res://rig_builder/rig_builder.tscn").instantiate()
	root.add_child(builder)
	for i in 3: await process_frame
	var canvas = builder.canvas
	check(canvas.zoom > .8, "starter rig fitted after container layout")
	check(builder.doc.textures.size() == 3, "sample has three texture attachments")
	var original: Dictionary = builder.doc.portable_data()
	builder.toggle_preview()
	var shoulder: Vector2 = canvas.point("a1")
	for i in 120: canvas._physics_process(1.0/120)
	check(canvas.point("a1").is_equal_approx(shoulder), "pinned shoulder stays fixed")
	check(canvas.point("a3").distance_to(Vector2(67,-20)) > 15, "articulated hand swings under gravity")
	for s in builder.doc.data.segments:
		check(absf(canvas.point(s.a).distance_to(canvas.point(s.b))-s.rest) < 1, "segment keeps its rest length")
	builder.toggle_preview()
	check(builder.doc.portable_data() == original, "stopping restores authored rig")

	builder.new_rig(false)
	canvas.press(Vector2(-20,-40))
	canvas.release(Vector2(-20,-40))
	canvas.press(Vector2(30,-65))
	canvas.release(Vector2(30,-65))
	builder.set_tool("Segment")
	canvas.press(Vector2(-20,-40))
	canvas.press(Vector2(30,-65))
	builder.set_tool("Force")
	canvas.press(Vector2(30,-65))
	canvas.release(Vector2(30,-100))
	check(builder.doc.data.segments.size() == 1 and builder.doc.data.forces.size() == 1, "created graph with canvas tools")
	builder.select("a2")
	builder.delete_selected()
	check(builder.doc.data.atoms.size() == 1 and builder.doc.data.forces.is_empty() and builder.doc.data.segments.is_empty(), "deletion removes dependents")
	builder.undo(false)
	check(builder.doc.data.atoms.size() == 2 and builder.doc.item("f1").atom == "a2", "undo restores graph and references")
	builder.undo(true)
	check(builder.doc.item("a2").is_empty(), "redo deletion")
	builder.undo(false)

	var temp := OS.get_temp_dir().path_join("switchyard-rig-%d" % Time.get_ticks_usec())
	var path := temp + ".rig.json"
	var png := temp + ".png"
	var image := Image.create_empty(12,8,false,Image.FORMAT_RGBA8)
	image.fill(Color.CORAL)
	image.save_png(png)
	builder.select("s1")
	builder.change_field(builder.doc.item("s1"),"collision","capsule")
	builder.change_field(builder.doc.item("s1"),"capsule_radius",13.5)
	builder.undo(false)
	check(is_equal_approx(builder.doc.item("s1").capsule_radius,Document.DEFAULT_CAPSULE_RADIUS),"undo capsule edit")
	builder.undo(true)
	builder.picker_task = "texture"
	builder.file_selected(png)
	DirAccess.remove_absolute(png)
	var image_key: String = builder.doc.item("s1").texture
	check(builder.doc.textures.has(image_key), "attached external PNG")
	builder.save_rig(path)
	builder.change_field(builder.doc.data,"name","Saved twice")
	builder.save_rig(path)
	builder.new_rig(false)
	builder.picker_task = "open"
	builder.file_selected(path)
	check(builder.doc.data.name == "Saved twice" and builder.doc.textures.has(image_key), "overwrote and reopened portable rig without original PNG")
	check(builder.doc.item("s1").collision == "capsule" and builder.doc.item("s1").capsule_radius == 13.5,"collider and radius survive save and open")
	var broken: Dictionary = builder.doc.portable_data()
	broken.segments[0].b = "a9999"
	var bad := FileAccess.open(path,FileAccess.WRITE)
	bad.store_string(JSON.stringify(broken))
	bad.close()
	builder.file_selected(path)
	check(builder.doc.data.name == "Saved twice" and builder.doc.item("s1").b == "a2", "malformed rig leaves existing graph intact")
	DirAccess.remove_absolute(path)

	var doc := Document.new()
	doc.add_atom(Vector2.ZERO)
	doc.add_atom(Vector2.ZERO)
	doc.item("a2").mass = 2.0
	doc.add_force("a1", Vector2(1200,0))
	doc.add_force("a2", Vector2(1200,0))
	var indices := {}
	var sim := doc.preview(indices)
	doc.apply_forces(sim,indices,sim.get_positions(),0,func(_key): return false)
	sim.step(1.0/60, Vector2.ZERO,185)
	check(sim.get_positions()[0] == Vector2.ZERO, "held force waits for input")
	doc.item("f1").key = KEY_Q
	doc.apply_forces(sim,indices,sim.get_positions(),0,func(key): return key in [KEY_Q,KEY_SPACE])
	sim.step(1.0/60,Vector2.ZERO,185)
	var positions := sim.get_positions()
	check(positions[0].x > 0 and is_equal_approx(positions[0].x,2*positions[1].x), "doubling mass halves acceleration")
	doc.item("f1").mode = "wave"
	check(is_equal_approx(doc.force_strength(doc.item("f1"),.75,func(_key): return false),-1.0),"oscillator reverses direction")
	for i in 600: sim.step(1.0/120,Vector2(0,720),185)
	check(absf(sim.get_positions()[0].y - 177) < .05,"floor supports the atom at its radius")
	var local := Document.new()
	local.add_atom(Vector2.ZERO)
	local.add_atom(Vector2(0,40))
	local.add_atom(Vector2(50,0))
	local.add_segment("a1","a2")
	local.add_force("a3",Vector2(900,0))
	local.item("f1").frame = "s1"
	local.item("f1").mode = "always"
	sim = local.preview(indices)
	local.apply_forces(sim,indices,sim.get_positions(),0,func(_key): return false)
	sim.step(1.0/60,Vector2.ZERO,185)
	check(is_equal_approx(sim.get_positions()[2].x,50) and sim.get_positions()[2].y > 0,"local X follows vertical reference segment")
	builder.open_creature()
	check(builder.doc.data.atoms.size() == 11 and builder.doc.data.segments.size() == 11,"four-legged creature includes a braced torso")
	builder.doc.item("f1").frame = "s1"
	builder.doc.remove("a1")
	check(builder.doc.item("f1").frame == "", "lost force frame falls back to world")
	if errors == 0: print("Rig builder authoring, simulation and portable file checks passed.")
	quit(1 if errors else 0)
