extends PanelContainer
signal closed
const Library=preload("res://armed/pose_library.gd")
const Document=preload("pose_document.gd")
const Canvas=preload("pose_canvas.gd")
var library:=Library.new()
var doc:=Document.new()
var canvas:=Canvas.new()
var rig: Dictionary
var inside_game:=false
var pose_name:=""
var names:=OptionButton.new()
var slots:=OptionButton.new()
var parts:=OptionButton.new()
var name_input:=LineEdit.new()
var status:=Label.new()
var info:=Label.new()
var history: Array=[]
var dirty:=false
var library_path:=Library.CUSTOM
var discard:=ConfirmationDialog.new()

func setup(description: Dictionary, in_game: bool) -> void:
	rig=description
	inside_game=in_game

func action(parent: Container, title: String, callback: Callable) -> Button:
	var b:=Button.new()
	b.text=title
	b.focus_mode=Control.FOCUS_NONE
	b.pressed.connect(callback)
	parent.add_child(b)
	return b

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter=Control.MOUSE_FILTER_STOP
	var surface:=StyleBoxFlat.new()
	surface.bg_color=Color("#1c2b30")
	for side in [SIDE_TOP,SIDE_BOTTOM,SIDE_LEFT,SIDE_RIGHT]: surface.set_content_margin(side,14)
	add_theme_stylebox_override("panel",surface)
	var box:=HBoxContainer.new()
	add_child(box)
	var tools:=VBoxContainer.new()
	tools.custom_minimum_size.x=278
	box.add_child(tools)
	var heading:=Label.new()
	heading.text="Armed poses"
	heading.add_theme_font_size_override("font_size",23)
	tools.add_child(heading)
	tools.add_child(names)
	names.item_selected.connect(func(i): select_pose(names.get_item_text(i)))
	tools.add_child(name_input)
	name_input.placeholder_text="Pose name"
	var names_bar:=HBoxContainer.new()
	tools.add_child(names_bar)
	action(names_bar,"New",new_pose.bind(false))
	action(names_bar,"Duplicate",new_pose.bind(true))
	action(names_bar,"Rename",rename_pose)
	var slot_label:=Label.new()
	slot_label.text="Movement slot"
	tools.add_child(slot_label)
	for slot in Library.SLOTS: slots.add_item(slot.replace("_"," ").capitalize())
	tools.add_child(slots)
	action(tools,"Assign to movement slot",assign_slot)
	parts.add_item("Select joint…")
	for id in rig.ids: parts.add_item(id.replace("_"," ").capitalize())
	tools.add_child(parts)
	parts.item_selected.connect(func(i):
		canvas.selected=doc.atom_id(i-1) if i>0 else ""
		canvas.queue_redraw()
		update_info())
	action(tools,"Reverse selected bend",reverse_bend)
	action(tools,"Undo edit",undo)
	action(tools,"Reset pose",reset_pose)
	var overlay:=CheckButton.new()
	overlay.text="Show rig handles"
	overlay.button_pressed=true
	overlay.toggled.connect(func(v): canvas.show_rig=v; canvas.queue_redraw())
	tools.add_child(overlay)
	tools.add_child(info)
	info.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	info.custom_minimum_size=Vector2(245,100)
	action(tools,"Save poses",save_library)
	action(tools,"Save & play wall jump",play)
	action(tools,"Close",request_close)
	tools.add_child(status)
	status.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	canvas.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	canvas.size_flags_vertical=Control.SIZE_EXPAND_FILL
	box.add_child(canvas)
	canvas.doc=doc
	canvas.before_edit.connect(remember)
	canvas.edited.connect(store_points)
	canvas.picked.connect(func(_id): update_info())
	add_child(discard)
	discard.dialog_text="Discard unsaved pose edits?"
	discard.confirmed.connect(func(): closed.emit())
	if not library.read(rig.ids,library_path if FileAccess.file_exists(library_path) else Library.DEFAULT):
		var reason:=library.error
		if not library.read(rig.ids,Library.DEFAULT):
			status.text=library.error
			return
		status.text=reason+" Showing built-in poses."
	select_pose(library.data.slots.idle)

func select_pose(which: String) -> void:
	pose_name=which
	doc.configure(rig,library.points(which,rig.ids))
	names.clear()
	for n in library.data.poses: names.add_item(n)
	names.select(library.data.poses.keys().find(which))
	for i in Library.SLOTS.size():
		if library.data.slots[Library.SLOTS[i]]==which:
			slots.select(i)
			break
	name_input.text=which
	canvas.selected=""
	canvas.queue_redraw()
	update_info()

func update_info() -> void:
	if pose_name.is_empty(): return
	var assigned: Array=[]
	for slot in Library.SLOTS:
		if library.data.slots[slot]==pose_name: assigned.append(slot)
	var selected: String=doc.item(canvas.selected).get("name","")
	parts.select(canvas.selected.substr(1).to_int() if canvas.selected.begins_with("a") else 0)
	info.text="%s\n%s\n%s"%[", ".join(assigned) if assigned else "Unassigned pose",
		selected if selected else "Drag a joint or limb. Wheel to zoom.",doc.warning_text()]
	if selected in ["Weapon Hand","Weapon Elbow","weapon_hand","weapon_elbow"]: info.text+="\nThe cursor steers this arm in play."
	if selected in ["free_hand","free_foot"]: info.text+="\nWall contact sets the final reach."

func remember() -> void:
	if pose_name.is_empty(): return
	history.append([library.data.duplicate(true),pose_name])
	if history.size()>40: history.pop_front()

func store_points() -> void:
	if pose_name.is_empty(): return
	var p:=doc.current()
	for i in p.size(): library.data.poses[pose_name][rig.ids[i]]=[snappedf(p[i].x,.01),snappedf(p[i].y,.01)]
	dirty=true
	status.text="Unsaved edits"
	update_info()

func undo() -> void:
	if history.is_empty(): return
	var entry: Array=history.pop_back()
	library.data=entry[0]
	select_pose(entry[1])
	dirty=true
	status.text="Undone"

func unique_name() -> String:
	var n:=name_input.text.strip_edges()
	if n.is_empty() or library.data.poses.has(n):
		status.text="Enter a new, unique pose name."
		return ""
	return n

func new_pose(duplicate_selected: bool) -> void:
	if pose_name.is_empty(): return
	if name_input.text.strip_edges()==pose_name:
		var base:=pose_name+" copy" if duplicate_selected else "New pose"
		var candidate:=base
		var index:=2
		while library.data.poses.has(candidate):
			candidate=base+" %d"%index
			index+=1
		name_input.text=candidate
	var n:=unique_name()
	if not n: return
	remember()
	var p: Dictionary=library.data.poses[pose_name].duplicate(true)
	if not duplicate_selected:
		for i in rig.ids.size(): p[rig.ids[i]]=[rig.rest[i].x,rig.rest[i].y]
	library.data.poses[n]=p
	select_pose(n)
	dirty=true

func rename_pose() -> void:
	if pose_name.is_empty(): return
	var n:=unique_name()
	if not n: return
	remember()
	library.data.poses[n]=library.data.poses[pose_name]
	library.data.poses.erase(pose_name)
	for slot in Library.SLOTS:
		if library.data.slots[slot]==pose_name: library.data.slots[slot]=n
	select_pose(n)
	dirty=true

func assign_slot() -> void:
	if pose_name.is_empty(): return
	remember()
	library.data.slots[Library.SLOTS[slots.selected]]=pose_name
	dirty=true
	update_info()

func reverse_bend() -> void:
	if pose_name.is_empty() or not canvas.selected: return
	remember()
	doc.flip_bend(doc.item(canvas.selected).b if canvas.selected.begins_with("s") else canvas.selected)
	store_points()
	canvas.queue_redraw()

func reset_pose() -> void:
	if pose_name.is_empty(): return
	var source:=Library.new()
	if not source.read(rig.ids,Library.DEFAULT): return
	remember()
	var p:PackedVector2Array=source.points(pose_name,rig.ids) if source.data.poses.has(pose_name) else rig.rest
	doc.configure(rig,p)
	store_points()
	canvas.queue_redraw()

func save_library() -> bool:
	if pose_name.is_empty(): return false
	if not library.save(rig.ids,library_path):
		status.text=library.error
		return false
	dirty=false
	status.text="Saved poses"
	return true

func play() -> void:
	if not save_library(): return
	if inside_game:
		closed.emit()
	else:
		var pid:=OS.create_instance(PackedStringArray(["--path",ProjectSettings.globalize_path("res://"),"res://armed_wall_jump.tscn"]))
		status.text="Opened wall jump" if pid>0 else "Open armed_wall_jump.tscn and press F6."

func request_close() -> void:
	if dirty: discard.popup_centered()
	else: closed.emit()
