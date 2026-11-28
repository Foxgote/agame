extends Control

signal picked(id: String)
signal before_edit
signal edited
signal hint(text: String)

const Document = preload("rig_document.gd")
const INK := Color("#102025")
const GRID := Color("#203339")
const MINT := Color("#77d7ba")
const AMBER := Color("#ffc47b")
const BLUE := Color("#89bbd6")
const STEP := 1.0 / 120.0
const RAIL_CENTER := Vector2(0, 44)
const RAIL_RADIUS := 8.0
var doc: Document
var selected := ""
var tool := "Select"
var zoom := 1.45
var pan := Vector2.ZERO
var sim: RigSimulation
var indices := {}
var positions := PackedVector2Array()
var elapsed := 0.0
var remainder := 0.0
var first_atom := ""
var grabbed := ""
var grab_offset := Vector2.ZERO
var moved := false
var panning := false
var mouse_world := Vector2.ZERO
var show_rig := true
var first_layout := true
var rail_enabled := false

func _ready() -> void:
	clip_contents = true
	mouse_filter = Control.MOUSE_FILTER_STOP
	resized.connect(func():
		if first_layout and size.x > 160 and size.y > 160 and doc:
			first_layout = false
			fit()
		queue_redraw())
	set_physics_process(false)

func origin() -> Vector2:
	return size * Vector2(.5, .47) + pan

func world(p: Vector2) -> Vector2:
	return (p - origin()) / zoom

func point(id: String) -> Vector2:
	if sim and indices.has(id): return positions[indices[id]]
	return doc.position(id)

func change_tool(next: String) -> void:
	tool = next
	first_atom = ""
	grabbed = ""
	moved = false
	queue_redraw()

func fit() -> void:
	pan = Vector2.ZERO
	zoom = 1.45
	if not doc.data.atoms.is_empty():
		var bounds := Rect2(point(doc.data.atoms[0].id), Vector2.ZERO)
		for a in doc.data.atoms: bounds = bounds.expand(point(a.id))
		if Document.FLOOR_Y >= bounds.end.y and Document.FLOOR_Y - bounds.end.y < 220:
			bounds = bounds.expand(Vector2(bounds.get_center().x, Document.FLOOR_Y + 5))
		var area := size - Vector2(80, 64)
		zoom = clampf(minf(area.x / maxf(200, bounds.size.x + 80), area.y / maxf(160, bounds.size.y + 80)), .2, 2.5)
		pan = -bounds.get_center() * zoom
	queue_redraw()

func run() -> void:
	change_tool("Select")
	sim = doc.preview(indices)
	set_test_rail(rail_enabled)
	positions = sim.get_positions()
	elapsed = 0
	remainder = 0
	set_physics_process(true)
	queue_redraw()

func set_test_rail(enabled: bool) -> void:
	rail_enabled = enabled
	if sim: sim.set_rail(RAIL_CENTER, RAIL_RADIUS if enabled else 0.0)
	queue_redraw()

func stop() -> void:
	sim = null
	set_physics_process(false)
	grabbed = ""
	first_atom = ""
	queue_redraw()

func _physics_process(delta: float) -> void:
	if not sim: return
	remainder += delta
	while remainder >= STEP:
		doc.apply_forces(sim, indices, positions, elapsed, Input.is_physical_key_pressed)
		sim.step(STEP, Vector2(0, doc.data.gravity), Document.FLOOR_Y)
		positions = sim.get_positions()
		elapsed += STEP
		remainder -= STEP
	queue_redraw()

func atom_at(p: Vector2) -> String:
	var nearest := ""
	var best := INF
	for a in doc.data.atoms:
		var d := point(a.id).distance_to(p)
		if d <= maxf(a.radius, 10.0 / zoom) and d < best:
			nearest = a.id
			best = d
	return nearest

func force_tip(f: Dictionary) -> Vector2:
	var vector := Vector2(f.fx, f.fy)
	if f.frame:
		var link := doc.item(f.frame)
		vector = vector.rotated((point(link.b)-point(link.a)).angle())
	return point(f.atom) + vector.normalized() * clampf(vector.length() * .035, 16, 112)

func pick(p: Vector2) -> String:
	var atom := atom_at(p)
	if atom: return atom
	for f in doc.data.forces:
		if p.distance_to(force_tip(f)) < 11 / zoom: return f.id
	var closest := INF
	var id := ""
	for link in doc.data.segments:
		var start := point(link.a)
		var end := point(link.b)
		var contact := start if start.is_equal_approx(end) else Geometry2D.get_closest_point_to_segment(p, start, end)
		var d := contact.distance_to(p)
		var pick_radius := maxf(8.0 / zoom, link.capsule_radius if link.collision == "capsule" and show_rig else 0.0)
		if d <= pick_radius and d < closest:
			closest = d
			id = link.id
	return id

func _gui_input(event: InputEvent) -> void:
	if not doc: return
	if event is InputEventMouseMotion:
		mouse_world = world(event.position)
		if panning: pan += event.relative
		elif grabbed and tool == "Select":
			if sim: sim.set_drag(indices[grabbed], mouse_world + grab_offset)
			else:
				var target := (mouse_world + grab_offset).clamp(Vector2(-100000,-100000), Vector2(100000,100000))
				if not moved and target.distance_to(point(grabbed)) < 0.5: return
				if not moved: before_edit.emit()
				moved = true
				doc.move_atom(grabbed, target)
		queue_redraw()
		return
	if not event is InputEventMouseButton: return
	mouse_world = world(event.position)
	if event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN] and event.pressed:
		zoom = clampf(zoom * (1.15 if event.button_index == MOUSE_BUTTON_WHEEL_UP else 1.0/1.15), .2, 6)
		pan += event.position - (origin() + mouse_world * zoom)
	elif event.button_index == MOUSE_BUTTON_MIDDLE:
		panning = event.pressed
	elif event.button_index == MOUSE_BUTTON_LEFT:
		if event.pressed: press(mouse_world)
		else: release(mouse_world)
	queue_redraw()
	accept_event()

func press(p: Vector2) -> void:
	var a := atom_at(p)
	if sim:
		grabbed = a
		if a:
			grab_offset = point(a) - p
			sim.set_drag(indices[a], point(a))
		return
	match tool:
		"Select":
			selected = pick(p)
			picked.emit(selected)
			grabbed = a
			moved = false
			if a: grab_offset = point(a) - p
		"Atom":
			before_edit.emit()
			selected = doc.add_atom(p.clamp(Vector2(-100000,-100000), Vector2(100000,100000)))
			edited.emit()
		"Segment":
			if not a: hint.emit("Choose an atom to connect.")
			elif not first_atom: first_atom = a
			elif first_atom != a:
				for s in doc.data.segments:
					if [first_atom, a].has(s.a) and [first_atom, a].has(s.b):
						first_atom = ""
						hint.emit("These atoms already share a segment.")
						return
				before_edit.emit()
				selected = doc.add_segment(first_atom, a)
				first_atom = ""
				edited.emit()
		"Force":
			grabbed = a
			if not a: hint.emit("Start the force arrow on an atom.")

func release(p: Vector2) -> void:
	if sim: sim.set_drag(-1, Vector2.ZERO)
	elif grabbed and tool == "Force":
		var v := (p - point(grabbed)) / .035
		if v.length() < 10: v = Vector2(0, -1200)
		before_edit.emit()
		selected = doc.add_force(grabbed, v.clamp(Vector2(-100000,-100000), Vector2(100000,100000)))
		edited.emit()
	elif moved: edited.emit()
	grabbed = ""
	moved = false

func skin(part: Dictionary, center: Vector2, angle: float, height: float) -> void:
	var tex: Texture2D = doc.textures.get(part.texture)
	if not tex or part.texture == "": return
	var extent := Vector2(height * tex.get_width() / tex.get_height(), height) * float(part.scale)
	var offset := Vector2(part.ox, part.oy).rotated(angle)
	draw_set_transform(origin() + (center + offset) * zoom, angle + deg_to_rad(part.rotation), Vector2.ONE * zoom)
	draw_texture_rect(tex, Rect2(-extent * .5, extent), false)
	draw_set_transform(origin(), 0, Vector2.ONE * zoom)

func arrow(start: Vector2, end: Vector2, color: Color) -> void:
	if start.distance_squared_to(end) < .001: return
	var dir := (start - end).normalized() * (8 / zoom)
	draw_line(start, end, color, 2 / zoom, true)
	draw_colored_polygon(PackedVector2Array([end, end + dir.rotated(.48), end + dir.rotated(-.48)]), color)

func capsule_outline(a: Vector2, b: Vector2, radius: float, color: Color) -> void:
	var axis := b - a
	if axis.length_squared() < .0001:
		draw_circle(a,radius,color,false,1.5/zoom,true)
		return
	var side := Vector2(-axis.y,axis.x).normalized() * radius
	draw_line(a+side,b+side,color,1.5/zoom,true)
	draw_line(a-side,b-side,color,1.5/zoom,true)
	var angle := side.angle()
	draw_arc(a,radius,angle,angle+PI,32,color,1.5/zoom,true)
	draw_arc(b,radius,angle-PI,angle,32,color,1.5/zoom,true)

func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), INK)
	if not doc: return
	draw_set_transform(origin(), 0, Vector2.ONE * zoom)
	var lo := world(Vector2.ZERO)
	var hi := world(size)
	var spacing := 32 if zoom >= .6 else 128
	for x in range(floori(lo.x / spacing)*spacing, ceili(hi.x), spacing):
		draw_line(Vector2(x,lo.y),Vector2(x,hi.y), GRID, 1/zoom)
	for y in range(floori(lo.y / spacing)*spacing, ceili(hi.y), spacing):
		draw_line(Vector2(lo.x,y),Vector2(hi.x,y), GRID, 1/zoom)
	var floor_y := Document.FLOOR_Y
	if hi.y > floor_y:
		draw_rect(Rect2(lo.x,floor_y,hi.x-lo.x,hi.y-floor_y), Color("#1a2d30"))
		draw_line(Vector2(lo.x,floor_y),Vector2(hi.x,floor_y),Color("#587267"),2/zoom)
	if rail_enabled:
		draw_circle(RAIL_CENTER,RAIL_RADIUS,AMBER.darkened(.6),true,-1,true)
		draw_circle(RAIL_CENTER,RAIL_RADIUS,AMBER,false,1.5/zoom,true)
		draw_circle(RAIL_CENTER,2.0,AMBER)
	for s in doc.data.segments:
		var a := point(s.a)
		var b := point(s.b)
		if s.texture == "":
			var radius := minf(doc.item(s.a).radius, doc.item(s.b).radius) * .66
			draw_line(a,b, BLUE.darkened(.35), 2*radius, true)
			draw_circle(a,radius,BLUE.darkened(.35),true,-1,true)
			draw_circle(b,radius,BLUE.darkened(.35),true,-1,true)
		elif show_rig: draw_line(a,b, BLUE.darkened(.4), 4/zoom, true)
		skin(s,(a+b)*.5,(b-a).angle()-PI*.5,a.distance_to(b))
		if show_rig and s.collision == "capsule":
			capsule_outline(a,b,s.capsule_radius,AMBER if s.id == selected else Color(MINT,.8))
		if show_rig and s.id == selected: draw_line(a,b,AMBER, 2/zoom,true)
	for a in doc.data.atoms:
		var p := point(a.id)
		skin(a,p,0,a.radius*2)
		if show_rig:
			draw_circle(p,a.radius,Color(MINT,.18),true,-1,true)
			draw_circle(p,a.radius,MINT,false,1.5/zoom,true)
			draw_circle(p,2.3/zoom,MINT)
			if a.pinned: draw_rect(Rect2(p-Vector2.ONE*4/zoom,Vector2.ONE*8/zoom),MINT,false,2/zoom)
			if a.id == selected or a.id == first_atom: draw_circle(p,a.radius+4/zoom,AMBER,false,2/zoom,true)
		elif a.texture == "": draw_circle(p,a.radius,BLUE.darkened(.25),true,-1,true)
	if show_rig:
		for f in doc.data.forces:
			var start := point(f.atom)
			var offset := force_tip(f) - start
			var strength := doc.force_strength(f, elapsed, Input.is_physical_key_pressed) if sim else 1.0
			if is_zero_approx(strength):
				draw_dashed_line(start,start+offset,Color(AMBER,.32),1.5/zoom,4/zoom)
			else:
				arrow(start,start+offset*strength, AMBER if f.id == selected else Color("#dca46a"))
	if first_atom: draw_dashed_line(point(first_atom),mouse_world,MINT,1.5/zoom,6/zoom)
	if grabbed and tool == "Force": arrow(point(grabbed),mouse_world,AMBER)
	draw_set_transform(Vector2.ZERO,0,Vector2.ONE)
	var part := doc.item(selected)
	if not sim and show_rig and not part.is_empty():
		var anchor: Vector2
		if part.has("atom"): anchor = force_tip(part)
		elif part.has("rest"): anchor = (point(part.a) + point(part.b)) * .5
		else: anchor = point(part.id)
		draw_string(get_theme_default_font(),origin()+anchor*zoom+Vector2(10,-8),part.name,HORIZONTAL_ALIGNMENT_LEFT,-1,14,AMBER)
