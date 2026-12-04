extends "rig_document.gd"

var rig: Dictionary
var bend_sign := {}
var constrained := true

func configure(description: Dictionary, coords: PackedVector2Array) -> void:
	rig=description
	data.atoms.clear()
	data.segments.clear()
	bend_sign.clear()
	for i in coords.size():
		var key:=add_atom(coords[i],rig.ids[i])
		item(key).radius=2.4
	for edge: Vector2i in rig.links:
		var sid:=add_segment(atom_id(edge.x),atom_id(edge.y))
		item(sid).rest=rig.rest[edge.x].distance_to(rig.rest[edge.y])

func atom_id(i: int) -> String: return "a%d"%(i+1)

func current() -> PackedVector2Array:
	var result:=PackedVector2Array()
	for a in data.atoms: result.append(position(a.id))
	return result

func write_point(i: int,p: Vector2) -> void:
	var a:=item(atom_id(i))
	a.x=p.x
	a.y=p.y

func chain(i: int) -> PackedInt32Array:
	for c: PackedInt32Array in [PackedInt32Array([0,4,5]),PackedInt32Array([0,6,7]),PackedInt32Array([1,8,9]),PackedInt32Array([1,10,11])]:
		if i==c[1] or i==c[2]: return c
	return PackedInt32Array()

func move_atom(id: String, dest: Vector2) -> void:
	var i:=id.substr(1).to_int()-1
	var c:=chain(i)
	if not constrained or c.is_empty():
		write_point(i,dest)
		return
	var p:=current()
	var origin:=p[c[0]]
	var axis:=dest-origin
	if axis.length()<.0001: return
	var u: float=rig.rest[c[0]].distance_to(rig.rest[c[1]])
	var l: float=rig.rest[c[1]].distance_to(rig.rest[c[2]])
	if i==c[1]:
		var turn: float=(p[i]-origin).angle_to(axis)
		write_point(i,origin+axis.normalized()*u)
		write_point(c[2],position(id)+(p[c[2]]-p[i]).rotated(turn))
		return
	var d:=clampf(axis.length(),absf(u-l)+.001,u+l-.001)
	var projected:=(d*d+u*u-l*l)/(2*d)
	var bend: float=bend_sign.get(i,signf((p[i]-origin).cross(p[c[1]]-origin)))
	if bend==0: bend=1
	axis=axis.normalized()
	write_point(c[1],origin+axis*projected+Vector2(-axis.y,axis.x)*bend*sqrt(maxf(0,u*u-projected*projected)))
	write_point(i,origin+axis*d)

func flip_bend(id: String) -> void:
	if not id.begins_with("a"): return
	var c:=chain(id.substr(1).to_int()-1)
	if c.is_empty(): return
	var p:=current()
	var sign_before:=signf((p[c[2]]-p[c[0]]).cross(p[c[1]]-p[c[0]]))
	bend_sign[c[2]]=-sign_before if sign_before!=0 else -1
	move_atom(atom_id(c[2]),p[c[2]])

func warning_text() -> String:
	var p:=current()
	for e: Vector2i in rig.links:
		if absf(p[e.x].distance_to(p[e.y])-rig.rest[e.x].distance_to(rig.rest[e.y]))>1:
			return "Stretch at %s. Physics keeps the original length."%rig.ids[e.y]
	for j: Array in rig.joints:
		var offset:=wrapf((p[j[1]]-p[j[0]]).angle_to(p[j[2]]-p[j[1]])-j[3],-PI,PI)
		if offset<j[4]-.02 or offset>j[5]+.02: return "%s is beyond its bend limit. Physics will limit the pose."%rig.ids[j[1]]
	return ""
