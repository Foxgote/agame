extends RefCounted

const DEFAULT := "res://armed/poses.json"
const CUSTOM := "user://armed-humanoid-poses.json"
const SLOTS := ["idle", "back_jump", "wall_brace", "push_off", "prepare", "landing"]
var data := {}
var error := ""

func read(ids: PackedStringArray, path: String = "") -> bool:
	if path.is_empty(): path = CUSTOM if FileAccess.file_exists(CUSTOM) else DEFAULT
	var parsed = JSON.parse_string(FileAccess.get_file_as_string(path))
	error = validate(parsed, ids)
	if error: return false
	data = parsed
	return true

func validate(value: Variant, ids: PackedStringArray) -> String:
	if not value is Dictionary or value.get("version") != 1 or value.get("rig") != "armed-humanoid-12":
		return "Expected version 1 of the armed 12-particle rig."
	if not value.get("poses") is Dictionary or not value.get("slots") is Dictionary:
		return "The file needs poses and movement slots."
	for slot in SLOTS:
		if not value.slots.get(slot) is String or not value.poses.has(value.slots[slot]):
			return "Missing assigned pose for " + slot
	for name in value.poses:
		var pose = value.poses[name]
		if not pose is Dictionary or pose.size() != ids.size(): return "Wrong particle count in " + name
		for id in ids:
			var xy = pose.get(id)
			if not xy is Array or xy.size() != 2: return "Missing coordinates for " + name + " / " + id
			for n in xy:
				if typeof(n) not in [TYPE_INT, TYPE_FLOAT] or not is_finite(n) or absf(n)>500:
					return "Invalid coordinate at " + name + " / " + id
	return ""

func points(name: String, ids: PackedStringArray) -> PackedVector2Array:
	var result := PackedVector2Array()
	for id in ids:
		var v: Array = data.poses[name][id]
		result.append(Vector2(v[0],v[1]))
	return result

func install(lab: OverhaulPlayground) -> bool:
	var ids: PackedStringArray = lab.rig_description().ids
	error = validate(data,ids)
	if error: return false
	var poses := []
	for slot in SLOTS: poses.append(points(data.slots[slot],ids))
	return lab.install_poses(poses)

func save(ids: PackedStringArray, path: String = CUSTOM) -> bool:
	error = validate(data,ids)
	if error: return false
	var tmp := path + ".%d-%d.tmp" % [OS.get_process_id(),Time.get_ticks_usec()]
	var f := FileAccess.open(tmp,FileAccess.WRITE)
	if not f:
		error = "Could not open a file to save your poses."
		return false
	var ok := f.store_string(JSON.stringify(data,"\t",false,true)+"\n")
	f.flush()
	ok = ok and f.get_error()==OK
	f.close()
	if not ok or DirAccess.rename_absolute(tmp,path)!=OK:
		DirAccess.remove_absolute(tmp)
		error = "Could not finish saving the pose library."
		return false
	return true
