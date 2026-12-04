extends "rig_canvas.gd"

const MilkyView=preload("res://armed/milky_view.gd")
var skin_view:=MilkyView.new()
var handles:=Node2D.new()

func _ready() -> void:
	super()
	add_child(skin_view)
	add_child(handles)
	handles.draw.connect(draw_handles)
	zoom=5.2

func fit() -> void:
	zoom=clampf(minf(size.x/110,size.y/100),2,6)
	pan=Vector2(0,8)*zoom
	queue_redraw()

func atom_at(p: Vector2) -> String:
	if selected.begins_with("a") and point(selected).distance_to(p)<2.4:
		return selected
	return super(p)

func press(p: Vector2) -> void:
	super(p)
	if not grabbed and selected.begins_with("s"):
		grabbed=doc.item(selected).b
		grab_offset=point(grabbed)-p

func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO,size),INK)
	if not doc or doc.data.atoms.is_empty(): return
	var coords: PackedVector2Array=doc.current()
	skin_view.position=origin()
	skin_view.scale=Vector2.ONE*zoom
	skin_view.show_pose(coords,(coords[11]-coords[1]).normalized(),1,false)
	handles.position=origin()
	handles.scale=Vector2.ONE*zoom
	handles.queue_redraw()

func draw_handles() -> void:
	if not doc or not show_rig: return
	for edge in doc.data.segments:
		handles.draw_line(point(edge.a),point(edge.b),Color(MINT,.65),1.3/zoom,true)
	for a in doc.data.atoms:
		var color:=AMBER if selected==a.id or grabbed==a.id else MINT
		handles.draw_circle(point(a.id),2.4,color,false,1.8/zoom,true)
