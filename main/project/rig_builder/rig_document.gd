extends RefCounted

const GROUPS := ["atoms", "segments", "forces"]
const FLOOR_Y := 185.0
const DEFAULT_CAPSULE_RADIUS := 6.0
const MAX_FILE_BYTES := 32 * 1024 * 1024
var data: Dictionary
var textures := {}

func _init() -> void:
	data = {"version": 1, "name": "Untitled rig", "gravity": 720.0,
		"atoms": [], "segments": [], "forces": [], "images": {}}

func item(id: String) -> Dictionary:
	for entry in data.get(group_of(id), []):
		if entry.id == id: return entry
	return {}

func group_of(id: String) -> String:
	match id.left(1):
		"a": return "atoms"
		"s": return "segments"
		"f": return "forces"
	return ""

func next_id(group: String) -> String:
	var n := 1
	while not item(group.left(1) + str(n)).is_empty(): n += 1
	return group.left(1) + str(n)

func position(id: String) -> Vector2:
	var a := item(id)
	return Vector2(a.x, a.y)

func appearance() -> Dictionary:
	return {"texture": "", "scale": 1.0, "rotation": 0.0, "ox": 0.0, "oy": 0.0}

func add_atom(point: Vector2, title := "") -> String:
	var id := next_id("atoms")
	var a := appearance()
	a.merge({"id": id, "name": title if title else "Atom " + id.substr(1),
		"x": point.x, "y": point.y, "mass": 1.0, "radius": 8.0, "pinned": false})
	data.atoms.append(a)
	return id

func add_segment(a: String, b: String, title := "", capsule_radius := 0.0) -> String:
	if a == b: return ""
	for link in data.segments:
		if (link.a == a and link.b == b) or (link.a == b and link.b == a): return ""
	var id := next_id("segments")
	var s := appearance()
	s.merge({"id": id, "name": title if title else "Segment " + id.substr(1), "a": a, "b": b,
		"rest": maxf(1, position(a).distance_to(position(b))), "stiffness": 0.9,
		"collision": "capsule" if capsule_radius > 0 else "none",
		"capsule_radius": capsule_radius if capsule_radius > 0 else DEFAULT_CAPSULE_RADIUS})
	data.segments.append(s)
	return id

func add_force(atom: String, vector: Vector2, title := "") -> String:
	var id := next_id("forces")
	data.forces.append({"id": id, "name": title if title else "Force " + id.substr(1),
		"atom": atom, "fx": vector.x, "fy": vector.y, "mode": "held", "hz": 1.0,
		"key": KEY_SPACE, "frame": ""})
	return id

func move_atom(id: String, point: Vector2) -> void:
	var a := item(id)
	a.x = point.x
	a.y = point.y
	for link in data.segments:
		if link.a == id or link.b == id:
			link.rest = maxf(1, position(link.a).distance_to(position(link.b)))

func remove(id: String) -> void:
	var group := group_of(id)
	if group == "atoms":
		data.segments = data.segments.filter(func(s): return s.a != id and s.b != id)
		data.forces = data.forces.filter(func(f): return f.atom != id)
	data[group] = data[group].filter(func(e): return e.id != id)
	for f in data.forces:
		if f.frame and item(f.frame).is_empty(): f.frame = ""

# A PNG is embedded once per rig so moving the JSON also moves its artwork.
func attach_image(id: String, image: Image, label: String) -> void:
	var bytes := image.save_png_to_buffer()
	var hash_context := HashingContext.new()
	hash_context.start(HashingContext.HASH_SHA256)
	hash_context.update(bytes)
	var key := hash_context.finish().hex_encode()
	data.images[key] = {"label": label, "png": Marshalls.raw_to_base64(bytes)}
	textures[key] = ImageTexture.create_from_image(image)
	item(id).texture = key

func portable_data() -> Dictionary:
	var result := data.duplicate(true)
	result.images = {}
	for entry in data.atoms + data.segments:
		if entry.texture != "": result.images[entry.texture] = data.images[entry.texture]
	return result

func example() -> void:
	data.name = "Counterweight arm"
	var shoulder := add_atom(Vector2(-98, -93), "Shoulder")
	var elbow := add_atom(Vector2(-42, 18), "Elbow")
	var hand := add_atom(Vector2(67, -20), "Hand")
	item(shoulder).pinned = true
	item(hand).mass = 1.5
	item(hand).radius = 12
	var upper := add_segment(shoulder, elbow, "Upper arm", 11.0)
	var lower := add_segment(elbow, hand, "Forearm", 8.0)
	var atlas: Texture2D = load("res://assets/pb2/atom_skin.png")
	var image := atlas.get_image()
	# Each part occupies a 288 px atlas cell. Crop the transparent margins.
	attach_image(upper,image.get_region(Rect2i(3*288+124,132,34,57)),"upper-arm.png")
	attach_image(lower,image.get_region(Rect2i(4*288+136,133,38,70)),"forearm-and-glove.png")
	attach_image(shoulder,image.get_region(Rect2i(2*288+128,124,37,33)),"joint-plate.png")
	item(lower).rotation = 20.0
	item(shoulder).scale = 1.8
	add_force(hand, Vector2(1450, -2350), "Lift hand")

func creature_example() -> void:
	data.name = "Four-legged crawler"
	var front := add_atom(Vector2(-48,-42),"Front hip")
	var rear := add_atom(Vector2(48,-42),"Rear hip")
	var back := add_atom(Vector2(0,-82),"Spine")
	for id in [front,rear,back]:
		item(id).mass = 2.5
		item(id).radius = 12
	add_segment(front,rear,"Belly")
	add_segment(front,back,"Front brace")
	add_segment(back,rear,"Rear brace")
	for i in 4:
		var side := -1 if i % 2 == 0 else 1
		var hip := front if i < 2 else rear
		var knee := add_atom(position(hip)+Vector2(side*32,47),"Knee %d" % (i+1))
		var foot := add_atom(position(hip)+Vector2(side*54,99),"Foot %d" % (i+1))
		add_segment(hip,knee,"Thigh %d" % (i+1), 7.0)
		add_segment(knee,foot,"Shin %d" % (i+1), 5.0)
	add_force(back,Vector2(0,-16000),"Lift spine")

func preview(indices: Dictionary) -> RigSimulation:
	var sim := RigSimulation.new()
	indices.clear()
	for a in data.atoms:
		indices[a.id] = sim.add_atom(Vector2(a.x, a.y), a.mass, a.radius, a.pinned)
	for s in data.segments:
		sim.add_segment(indices[s.a], indices[s.b], s.rest, s.stiffness,
			s.capsule_radius if s.collision == "capsule" else 0.0)
	return sim

func apply_forces(sim: RigSimulation, indices: Dictionary, positions: PackedVector2Array, seconds: float, is_down: Callable) -> void:
	for f in data.forces:
		var vector := Vector2(f.fx,f.fy)
		if f.frame:
			var segment := item(f.frame)
			var axis := positions[indices[segment.b]] - positions[indices[segment.a]]
			vector = vector.rotated(axis.angle())
		sim.apply_force(indices[f.atom], vector * force_strength(f, seconds, is_down))

func force_strength(f: Dictionary, seconds: float, is_down: Callable) -> float:
	match f.mode:
		"held": return 1.0 if is_down.call(int(f.key)) else 0.0
		"wave": return sin(TAU * f.hz * seconds)
	return 1.0

func in_range(value: Variant, minimum: float, maximum: float) -> bool:
	return typeof(value) in [TYPE_FLOAT, TYPE_INT] and is_finite(value) and value >= minimum and value <= maximum

func decode_png(bytes: PackedByteArray) -> Image:
	if bytes.size() < 24 or bytes.size() > MAX_FILE_BYTES or bytes.slice(0, 8).hex_encode() != "89504e470d0a1a0a": return null
	var header := StreamPeerBuffer.new()
	header.big_endian = true
	header.data_array = bytes.slice(16, 24)
	var w := header.get_u32()
	var h := header.get_u32()
	if w < 1 or h < 1 or w > 4096 or h > 4096: return null
	var image := Image.new()
	if image.load_png_from_buffer(bytes) != OK: return null
	return image

# Validate the complete graph before replacing the open document.
func read_data(candidate: Variant) -> String:
	if not candidate is Dictionary or candidate.get("version") != 1 or not candidate.get("name") is String:
		return "Expected a version 1 rig file."
	if not in_range(candidate.get("gravity"), -10000, 10000) or not candidate.get("images") is Dictionary:
		return "Invalid gravity or image library."
	var ids := {}
	var image_cache := {}
	for group in GROUPS:
		if not candidate.get(group) is Array: return "Missing " + group + "."
		for e in candidate[group]:
			if not e is Dictionary or not e.get("id") is String or not e.get("name") is String: return "Invalid part."
			if group_of(e.id) != group or ids.has(e.id): return "Duplicate or invalid part ID."
			ids[e.id] = group
			if group == "atoms":
				if not in_range(e.get("mass"), 0.05, 1000) or not in_range(e.get("radius"), 1, 150) or not e.get("pinned") is bool: return "Invalid atom."
				if not in_range(e.get("x"), -100000, 100000) or not in_range(e.get("y"), -100000, 100000): return "Invalid atom position."
			if group == "segments":
				if ids.get(e.get("a")) != "atoms" or ids.get(e.get("b")) != "atoms" or e.a == e.b: return "Segment has a missing endpoint."
				if not in_range(e.get("rest"), 1, 300000) or not in_range(e.get("stiffness"), 0, 1): return "Invalid segment."
				if e.get("collision", "none") not in ["none", "capsule"]: return "Unknown segment collision shape."
				if not in_range(e.get("capsule_radius", DEFAULT_CAPSULE_RADIUS), 0.5, 150): return "Invalid capsule radius."
			if group == "forces":
				if ids.get(e.get("atom")) != "atoms" or e.get("mode") not in ["always", "held", "wave"]: return "Invalid force target or trigger."
				if e.get("frame") != "" and ids.get(e.get("frame")) != "segments": return "Missing force reference segment."
				if not in_range(e.get("key"),1,KEY_UNKNOWN) or int(e.key) != e.key: return "Invalid force key."
				if not in_range(e.get("fx"), -100000, 100000) or not in_range(e.get("fy"), -100000, 100000) or not in_range(e.get("hz"), 0.05, 30): return "Invalid force."
			else:
				if not in_range(e.get("scale"), 0.05, 20) or not in_range(e.get("rotation"), -360, 360): return "Invalid texture transform."
				if not in_range(e.get("ox"), -500, 500) or not in_range(e.get("oy"), -500, 500): return "Invalid texture offset."
				var key: Variant = e.get("texture")
				if not key is String: return "Invalid texture reference."
				if key != "" and not image_cache.has(key):
					var asset: Variant = candidate.images.get(key)
					if not asset is Dictionary or not asset.get("png") is String or not asset.get("label") is String: return "Missing texture."
					var image := decode_png(Marshalls.base64_to_raw(asset.png))
					if not image: return "Invalid embedded PNG (maximum 4096 × 4096)."
					image_cache[key] = ImageTexture.create_from_image(image)
	# Version 1 rigs saved before segment colliders used only atom contacts.
	for s in candidate.segments:
		s.merge({"collision": "none", "capsule_radius": DEFAULT_CAPSULE_RADIUS})
	data = candidate
	textures = image_cache
	return ""
