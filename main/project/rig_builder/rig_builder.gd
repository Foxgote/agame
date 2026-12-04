extends Control

const Document = preload("rig_document.gd")
const Canvas = preload("rig_canvas.gd")
const PANEL := Color("#1c2b30")
const BAR := Color("#23363a")
const MINT := Color("#87dfbc")
const TEXT := Color("#e6eeee")
const MUTED := Color("#afc3c2")
const TOOLS := ["Select", "Atom", "Segment", "Force"]
const INSTRUCTIONS := {
	"Select": "Click a part to inspect it. Drag an atom to change the rest pose.",
	"Atom": "Click the canvas to place an atom.",
	"Segment": "Click two atoms to connect them.",
	"Force": "Drag from an atom to set the direction and strength of a force."}
var doc := Document.new()
var canvas := Canvas.new()
var tree := Tree.new()
var inspector := VBoxContainer.new()
var title := Label.new()
var context := Label.new()
var footer := Label.new()
var file_menu := MenuButton.new()
var play := Button.new()
var undo_button := Button.new()
var redo_button := Button.new()
var modes: Array[Button] = []
var picker := FileDialog.new()
var confirm := ConfirmationDialog.new()
var help := AcceptDialog.new()
var picker_task := ""
var pending: Callable
var file_path := ""
var undo_stack: Array = []
var redo_stack: Array = []
var revision := 0
var saved_revision := 0
var serial := 0
var rebuilding := false
var previous_auto_quit := true
var pose_editor: Control
var binding_force := ""

func _ready() -> void:
	theme = builder_theme()
	doc.example()
	canvas.doc = doc
	build_layout()
	configure_dialogs()
	canvas.before_edit.connect(remember)
	canvas.edited.connect(refresh)
	canvas.picked.connect(select)
	canvas.hint.connect(message)
	tree.item_selected.connect(tree_selected)
	previous_auto_quit = get_tree().auto_accept_quit
	get_tree().auto_accept_quit = false
	select("f1")

func _exit_tree() -> void:
	get_tree().auto_accept_quit = previous_auto_quit

func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and is_node_ready():
		discard_or(func(): get_tree().quit())

func label(parent: Container, wording: String, font_size := 15, color := TEXT) -> Label:
	var l := Label.new()
	l.text = wording
	l.add_theme_font_size_override("font_size", font_size)
	l.add_theme_color_override("font_color", color)
	parent.add_child(l)
	return l

func surface(color: Color, x: int, y: int) -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = color
	style.set_corner_radius_all(4)
	style.content_margin_left = x
	style.content_margin_right = x
	style.content_margin_top = y
	style.content_margin_bottom = y
	return style

func builder_theme() -> Theme:
	var t := Theme.new()
	var font := SystemFont.new()
	font.font_names = PackedStringArray(["Inter", "Segoe UI"])
	t.default_font = font
	t.default_font_size = 15
	for key in ["normal","hover","pressed","hover_pressed","disabled"]:
		var colors := {"normal":"304448", "hover":"415a5d", "pressed":"35645b", "hover_pressed":"467969", "disabled":"2b393c"}
		t.set_stylebox(key,"Button",surface(Color(colors[key]),10,5))
	t.set_stylebox("panel","Tree",surface(PANEL,1,3))
	t.set_stylebox("selected","Tree",surface(Color("#37534e"),5,2))
	t.set_stylebox("selected_focus","Tree",surface(Color("#37534e"),5,2))
	t.set_constant("v_separation","Tree",6)
	return t

func button(parent: Container, wording: String, action: Callable, existing: Button = null) -> Button:
	var b := existing if existing else Button.new()
	b.text = wording
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(action)
	parent.add_child(b)
	return b

func panel(parent: Container, color: Color, pad: int) -> PanelContainer:
	var p := PanelContainer.new()
	var style := StyleBoxFlat.new()
	style.bg_color = color
	for side in [SIDE_LEFT, SIDE_TOP, SIDE_RIGHT, SIDE_BOTTOM]: style.set_content_margin(side, pad)
	p.add_theme_stylebox_override("panel", style)
	parent.add_child(p)
	return p

func column(parent: Control, spacing := 8) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", spacing)
	parent.add_child(box)
	return box

func spring(parent: Container) -> void:
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	parent.add_child(spacer)

func build_layout() -> void:
	var base := column(self, 0)
	base.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var top := HBoxContainer.new()
	top.add_theme_constant_override("separation", 12)
	panel(base, BAR, 12).add_child(top)
	label(top, "Rig builder", 26)
	label(top, "/", 22, MUTED)
	top.add_child(title)
	title.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	file_menu.text = "File"
	file_menu.focus_mode = Control.FOCUS_NONE
	top.add_child(file_menu)
	var menu := file_menu.get_popup()
	for entry in ["New rig", "Open…", "Save", "Save as…", "Open example arm", "Open example crawler"]:
		menu.add_item(entry)
	menu.id_pressed.connect(file_action)
	button(top, "Undo", undo.bind(false), undo_button)
	button(top, "Redo", undo.bind(true), redo_button)
	button(top, "Guide", func(): help.popup_centered())
	button(top, "Armed poses", open_armed_poses)
	button(top, "▶   Simulate", toggle_preview, play)
	play.custom_minimum_size.x = 138
	play.add_theme_stylebox_override("normal", surface(MINT,12,6))
	play.add_theme_stylebox_override("hover", surface(MINT.lightened(.12),12,6))
	play.add_theme_color_override("font_color", Color("#143a31"))
	play.add_theme_color_override("font_hover_color", Color("#143a31"))
	var work := HBoxContainer.new()
	work.size_flags_vertical = Control.SIZE_EXPAND_FILL
	work.add_theme_constant_override("separation", 1)
	base.add_child(work)
	var left := panel(work, PANEL, 12)
	left.custom_minimum_size.x = 195
	var outline := column(left)
	label(outline, "Rig parts", 19)
	tree.hide_root = true
	tree.size_flags_vertical = Control.SIZE_EXPAND_FILL
	tree.custom_minimum_size.x = 165
	outline.add_child(tree)
	button(outline, "Rig settings", select.bind(""))
	var center := column(work, 0)
	center.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var tools := HBoxContainer.new()
	panel(center, BAR, 7).add_child(tools)
	for t in TOOLS:
		var b := button(tools, t, set_tool.bind(t))
		b.toggle_mode = true
		modes.append(b)
	spring(tools)
	var overlay := button(tools, "Rig overlay", func(): canvas.show_rig = not canvas.show_rig; canvas.queue_redraw())
	overlay.toggle_mode = true
	overlay.button_pressed = true
	var rail := CheckButton.new()
	rail.text = "Test rail"
	rail.focus_mode = Control.FOCUS_NONE
	rail.tooltip_text = "Place a fixed round rail under the example arm."
	rail.toggled.connect(canvas.set_test_rail)
	tools.add_child(rail)
	button(tools, "Fit", canvas.fit)
	center.add_child(canvas)
	canvas.size_flags_vertical = Control.SIZE_EXPAND_FILL
	context.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	context.add_theme_font_size_override("font_size",14)
	panel(center, PANEL, 9).add_child(context)
	var right := panel(work, PANEL, 13)
	right.custom_minimum_size.x = 262
	var props := column(right, 10)
	label(props, "Inspector", 19)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	props.add_child(scroll)
	inspector.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	inspector.add_theme_constant_override("separation", 7)
	scroll.add_child(inspector)
	panel(base, BAR, 8).add_child(footer)
	footer.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	footer.add_theme_font_size_override("font_size",13)
	footer.add_theme_color_override("font_color",MUTED)
	message("Middle drag to pan   ·   Scroll to zoom   ·   Enter to simulate")

func configure_dialogs() -> void:
	add_child(picker)
	picker.access = FileDialog.ACCESS_FILESYSTEM
	picker.file_selected.connect(file_selected)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://rigs"))
	add_child(confirm)
	confirm.title = "Unsaved rig"
	confirm.dialog_text = "Discard the edits to this rig?"
	confirm.ok_button_text = "Discard"
	confirm.confirmed.connect(func():
		if pending.is_valid(): pending.call()
		pending = Callable())
	add_child(help)
	help.title = "Build a rig"
	help.dialog_text = "Start with the example arm. Its square shoulder is pinned.\n\n1. Simulate, then hold Space. The orange force lifts the hand.\n2. Stop and select Hand. Double its mass and try again.\n3. Choose Atom and click to place a fingertip. Use Segment to\n    connect the hand to it. A segment keeps its two ends apart.\n4. Select an atom or segment and attach a PNG in the Inspector.\n    Toggle Rig overlay to inspect the artwork.\n\nA creature uses the same parts. Add a second limb or connect\nthree atoms in a triangle to make a braced torso.\n\nMiddle drag pans. The wheel zooms. Enter starts or stops the\npreview. Stop restores your authored pose. File saves a rig with\nits textures embedded."

func message(words: String) -> void:
	footer.text = words

func set_tool(t: String) -> void:
	canvas.change_tool(t)
	for i in modes.size(): modes[i].set_pressed_no_signal(TOOLS[i] == t)
	context.text = INSTRUCTIONS[t]

func refresh() -> void:
	rebuilding = true
	title.text = doc.data.name + ("  •" if revision != saved_revision else "")
	tree.clear()
	var root_item := tree.create_item()
	for group in Document.GROUPS:
		var section := tree.create_item(root_item)
		section.set_text(0, "%s  ·  %d" % [group.capitalize(), doc.data[group].size()])
		section.set_selectable(0,false)
		section.set_custom_color(0,MINT)
		for part in doc.data[group]:
			var leaf := tree.create_item(section)
			leaf.set_text(0, part.name)
			leaf.set_metadata(0,part.id)
			if part.id == canvas.selected: leaf.select(0)
	rebuilding = false
	undo_button.disabled = undo_stack.is_empty() or canvas.sim != null
	redo_button.disabled = redo_stack.is_empty() or canvas.sim != null
	for i in modes.size():
		modes[i].disabled = canvas.sim != null
		modes[i].set_pressed_no_signal(TOOLS[i] == canvas.tool)
	file_menu.disabled = canvas.sim != null
	context.text = "Drag a free atom   ·   Hold a bound key to apply its force   ·   Stop to edit" if canvas.sim else INSTRUCTIONS[canvas.tool]
	build_inspector()
	canvas.queue_redraw()

func tree_selected() -> void:
	if rebuilding or not tree.get_selected(): return
	var id: Variant = tree.get_selected().get_metadata(0)
	if id is String:
		canvas.selected = id
		build_inspector()
		canvas.queue_redraw()

func select(id: String) -> void:
	canvas.selected = id
	refresh()

func snap() -> Dictionary:
	return {"data": doc.data.duplicate(true), "selection": canvas.selected, "revision": revision}

func remember() -> void:
	undo_stack.append(snap())
	if undo_stack.size() > 80: undo_stack.pop_front()
	redo_stack.clear()
	serial += 1
	revision = serial

func undo(forward: bool) -> void:
	var source := redo_stack if forward else undo_stack
	if source.is_empty() or canvas.sim: return
	var other := undo_stack if forward else redo_stack
	other.append(snap())
	var state: Dictionary = source.pop_back()
	doc.data = state.data
	revision = state.revision
	canvas.change_tool("Select")
	select(state.selection)

func change_field(part: Dictionary, key: String, value: Variant) -> void:
	if canvas.sim or part.get(key) == value: return
	remember()
	part[key] = value
	# Keep keyboard focus in the field being edited.
	title.text = doc.data.name + "  •"
	if key == "name" and tree.get_selected() and part.has("id"): tree.get_selected().set_text(0,value)
	undo_button.disabled = false
	redo_button.disabled = true
	canvas.queue_redraw()

func line_field(part: Dictionary) -> void:
	var field := LineEdit.new()
	field.text = part.name
	field.placeholder_text = "Name"
	inspector.add_child(field)
	field.text_submitted.connect(func(_v): field.release_focus())
	field.focus_exited.connect(func():
		if not field.is_queued_for_deletion() and not field.text.strip_edges().is_empty():
			change_field(part, "name", field.text.strip_edges()))

func number(part: Dictionary, key: String, caption: String, lo: float, hi: float, step_size: float) -> void:
	var row := HBoxContainer.new()
	inspector.add_child(row)
	var l := label(row, caption, 14, MUTED)
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var spin := SpinBox.new()
	spin.min_value = lo
	spin.max_value = hi
	spin.step = step_size
	spin.value = part[key]
	spin.custom_minimum_size.x = 105
	spin.get_line_edit().alignment = HORIZONTAL_ALIGNMENT_RIGHT
	row.add_child(spin)
	spin.value_changed.connect(func(v): change_field(part,key,v))

func note(words: String) -> void:
	var l := label(inspector,words,14,MUTED)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART

func build_inspector() -> void:
	binding_force = ""
	for child in inspector.get_children():
		child.queue_free()
		inspector.remove_child(child)
	var e := doc.item(canvas.selected)
	if canvas.sim:
		label(inspector, "Live preview", 18, MINT)
		note("Gravity and the authored forces are active. Drag a free atom to pull on the rig.")
		if e.has("id"): note("Selected · " + e.name)
		return
	if e.is_empty():
		line_field(doc.data)
		number(doc.data,"gravity","Gravity Y",-10000,10000,10)
		note("Gravity is acceleration in pixels per second squared. Positive Y points down.")
		return
	label(inspector, "%s  /  %s" % [doc.group_of(e.id).trim_suffix("s").capitalize(),e.id], 14, MINT)
	line_field(e)
	if e.has("mass"):
		number(e,"mass","Mass",.05,1000,.05)
		number(e,"radius","Radius",1,150,.5)
		var pin := CheckBox.new()
		pin.text = "Pin in place"
		pin.button_pressed = e.pinned
		pin.toggled.connect(func(v): change_field(e,"pinned",v))
		inspector.add_child(pin)
	elif e.has("rest"):
		note(doc.item(e.a).name + "  →  " + doc.item(e.b).name)
		number(e,"rest","Rest length",1,300000,.5)
		number(e,"stiffness","Stiffness",0,1,.01)
		label(inspector,"Collision",14,MUTED)
		var collision := OptionButton.new()
		collision.add_item("None")
		collision.add_item("Capsule")
		collision.select(1 if e.collision == "capsule" else 0)
		collision.item_selected.connect(func(i):
			change_field(e,"collision","capsule" if i == 1 else "none")
			build_inspector.call_deferred())
		inspector.add_child(collision)
		if e.collision == "capsule":
			number(e,"capsule_radius","Radius (px)",0.5,150,.5)
	else:
		note("Acts on " + doc.item(e.atom).name)
		number(e,"fx","Force X",-100000,100000,1)
		number(e,"fy","Force Y",-100000,100000,1)
		var trigger := OptionButton.new()
		for text in ["Always active","While key is held","Sine wave"]: trigger.add_item(text)
		var keys := ["always","held","wave"]
		trigger.select(keys.find(e.mode))
		trigger.item_selected.connect(func(i): change_field(e,"mode",keys[i]); build_inspector.call_deferred())
		inspector.add_child(trigger)
		if e.mode == "held":
			var key_button := button(inspector, "Key   ·   " + OS.get_keycode_string(int(e.key)), func(): begin_binding(e.id))
			key_button.tooltip_text = "Click to record a different key."
		if e.mode == "wave": number(e,"hz","Cycles / sec",.05,30,.05)
		label(inspector,"Direction relative to",14,MUTED)
		var frame := OptionButton.new()
		frame.add_item("World axes")
		frame.set_item_metadata(0,"")
		for link in doc.data.segments:
			frame.add_item(link.name)
			var idx := frame.item_count - 1
			frame.set_item_metadata(idx,link.id)
			if link.id == e.frame: frame.select(idx)
		frame.item_selected.connect(func(i): change_field(e,"frame",frame.get_item_metadata(i)))
		inspector.add_child(frame)
	if e.has("texture"):
		inspector.add_child(HSeparator.new())
		label(inspector,"Texture",16)
		button(inspector, "Attach PNG…" if not e.texture else "Replace PNG…", open_picker.bind("texture"))
		if e.texture:
			note(doc.data.images[e.texture].label)
			number(e,"scale","Scale",.05,20,.05)
			number(e,"rotation","Angle (°)",-360,360,1)
			number(e,"ox","Offset X",-500,500,1)
			number(e,"oy","Offset Y",-500,500,1)
			button(inspector,"Clear texture",func(): change_field(e,"texture",""); refresh())
	inspector.add_child(HSeparator.new())
	button(inspector, "Delete " + doc.group_of(e.id).trim_suffix("s"), delete_selected)

func delete_selected() -> void:
	if not canvas.selected or canvas.sim: return
	remember()
	doc.remove(canvas.selected)
	canvas.change_tool("Select")
	select("")

func open_armed_poses() -> void:
	if pose_editor: return
	var model := OverhaulPlayground.new()
	pose_editor = preload("pose_editor.gd").new()
	pose_editor.setup(model.rig_description(), false)
	model.free()
	add_child(pose_editor)
	pose_editor.closed.connect(func(): pose_editor.queue_free(); pose_editor=null)

func toggle_preview() -> void:
	if canvas.sim:
		canvas.stop()
		play.text = "▶   Simulate"
	elif doc.data.atoms.is_empty():
		message("Place an atom before starting the simulation.")
		return
	else:
		canvas.run()
		play.text = "■   Stop"
	refresh()

func discard_or(action: Callable) -> void:
	if revision == saved_revision: action.call()
	else:
		pending = action
		confirm.popup_centered()

func file_action(id: int) -> void:
	match id:
		0: discard_or(new_rig.bind(false))
		1: discard_or(open_picker.bind("open"))
		2:
			if file_path: save_rig(file_path)
			else: open_picker("save")
		3: open_picker("save")
		4: discard_or(new_rig.bind(true))
		5: discard_or(open_creature)

func open_creature() -> void:
	var next := Document.new()
	next.creature_example()
	replace_document(next,"")
	select("f1")
	message("Crawler loaded. The three torso segments form a rigid triangle.")

func replace_document(next: Document, path: String) -> void:
	doc = next
	canvas.stop()
	canvas.doc = next
	canvas.change_tool("Select")
	file_path = path
	undo_stack.clear()
	redo_stack.clear()
	revision = 0
	saved_revision = 0
	select("")
	canvas.fit()

func new_rig(example: bool) -> void:
	var next := Document.new()
	if example: next.example()
	replace_document(next,"")
	if not example: set_tool("Atom")
	message("New rig" if not example else "Example arm loaded.")

func open_picker(task: String) -> void:
	picker_task = task
	picker.file_mode = FileDialog.FILE_MODE_SAVE_FILE if task == "save" else FileDialog.FILE_MODE_OPEN_FILE
	picker.filters = PackedStringArray(["*.png ; PNG image"]) if task == "texture" else PackedStringArray(["*.json ; Rig document"])
	picker.title = {"save":"Save rig", "open":"Open rig", "texture":"Attach texture"}[task]
	picker.current_dir = file_path.get_base_dir() if file_path else ProjectSettings.globalize_path("user://rigs")
	picker.current_file = doc.data.name.validate_filename() + ".rig.json" if task == "save" else ""
	picker.popup_centered_ratio(.78)

func file_selected(path: String) -> void:
	if picker_task == "save": save_rig(path); return
	var file := FileAccess.open(path,FileAccess.READ)
	if not file or file.get_length() > Document.MAX_FILE_BYTES:
		message("Unable to open file (maximum 32 MiB).")
		return
	if picker_task == "open":
		var next := Document.new()
		var error := next.read_data(JSON.parse_string(file.get_as_text()))
		if error: message(error); return
		replace_document(next,path)
		message("Opened " + path)
	else:
		var image := doc.decode_png(file.get_buffer(file.get_length()))
		if not image: message("Choose a valid PNG up to 4096 × 4096."); return
		remember()
		doc.attach_image(canvas.selected,image,path.get_file())
		refresh()
		message("Attached " + path.get_file())

func save_rig(path: String) -> void:
	if path.get_extension().to_lower() != "json": path += ".rig.json"
	var text := JSON.stringify(doc.portable_data(),"\t",false,true)
	if text.to_utf8_buffer().size() > Document.MAX_FILE_BYTES:
		message("Rig exceeds 32 MiB. Use smaller textures before saving.")
		return
	var temporary := path + ".%d.tmp" % Time.get_ticks_usec()
	var file := FileAccess.open(temporary,FileAccess.WRITE)
	if not file: message("Could not open a file for writing."); return
	var ok := file.store_string(text)
	file.flush()
	ok = ok and file.get_error() == OK
	file.close()
	if not ok or DirAccess.rename_absolute(temporary,path) != OK:
		DirAccess.remove_absolute(temporary)
		message("Could not save to " + path)
		return
	file_path = path
	saved_revision = revision
	refresh()
	message("Saved " + path)

func begin_binding(id: String) -> void:
	binding_force = id
	context.text = "Press a key for this force. Escape cancels."

func _input(event: InputEvent) -> void:
	if not binding_force or not event is InputEventKey or not event.pressed or event.echo: return
	get_viewport().set_input_as_handled()
	if event.keycode != KEY_ESCAPE:
		if event.physical_keycode in [KEY_ENTER, KEY_KP_ENTER, KEY_CTRL, KEY_SHIFT, KEY_ALT, KEY_META, KEY_NONE]:
			context.text = "Choose a letter, arrow, Space, or another action key. Escape cancels."
			return
		change_field(doc.item(binding_force),"key",event.physical_keycode)
	refresh()

func _unhandled_key_input(event: InputEvent) -> void:
	if pose_editor: return
	if not event is InputEventKey or not event.pressed or event.echo: return
	if picker.visible or help.visible or confirm.visible or get_viewport().gui_get_focus_owner() is LineEdit: return
	var handled := true
	if event.keycode == KEY_ENTER: toggle_preview()
	elif canvas.sim: return
	elif event.is_command_or_control_pressed():
		match event.keycode:
			KEY_S: file_action(3 if event.shift_pressed else 2)
			KEY_O: file_action(1)
			KEY_Z: undo(event.shift_pressed)
			KEY_Y: undo(true)
			_: handled = false
	else:
		match event.keycode:
			KEY_DELETE: delete_selected()
			KEY_ESCAPE: set_tool("Select")
			_: handled = false
	if handled: get_viewport().set_input_as_handled()
