extends Node2D

const MAX_DROPS := 768
const REFERENCE_HZ := 30.0
const GRAVITY := 450.0
const ATLAS_COLUMNS := 16
const CELL := Vector2i(28, 32)
const BLOOD_FRAMES := 90
const SPLAT_FRAMES := 36
const SPARK_FRAMES := 13
const ATLAS_SHADER := preload("res://assets/range/blood_frames.gdshader")

class Drop:
	var at: Vector2
	var velocity: Vector2
	var radius: float
	var frame: float
	var angle: float
	var spin: float
	var splat: bool
	var spark := false
	var settled := false

var sandbox
var drops: Array[Drop] = []
var rng := RandomNumberGenerator.new()
var instances: MultiMesh
var instance_data := PackedFloat32Array()

func load_archive(archive: String) -> void:
	var base := archive.path_join("sprites")
	var clips := {
		"DefineSprite_2009_eff_blood": BLOOD_FRAMES,
		"DefineSprite_2013_eff_blood_sprite": SPLAT_FRAMES,
		"DefineSprite_1999_eff_metal": SPARK_FRAMES,
	}
	var rows := ceili(float(BLOOD_FRAMES + SPLAT_FRAMES + SPARK_FRAMES) / ATLAS_COLUMNS)
	var atlas := Image.create_empty(CELL.x * ATLAS_COLUMNS, CELL.y * rows, false, Image.FORMAT_RGBA8)
	atlas.fill(Color.TRANSPARENT)
	var index := 0
	for clip in clips:
		var directory := base.path_join(clip)
		if not DirAccess.dir_exists_absolute(directory): return
		for i in range(1, int(clips[clip]) + 1):
			var frame := Image.new()
			if frame.load(directory.path_join("%d.png" % i)) != OK: return
			frame.convert(Image.FORMAT_RGBA8)
			var cell := Vector2i(index % ATLAS_COLUMNS, floori(float(index) / ATLAS_COLUMNS)) * CELL
			atlas.blit_rect(frame, Rect2i(Vector2i.ZERO, frame.get_size()), cell + (CELL - frame.get_size()) / 2)
			index += 1

	var quad := QuadMesh.new()
	quad.size = Vector2(CELL)
	instances = MultiMesh.new()
	instances.transform_format = MultiMesh.TRANSFORM_2D
	instances.use_custom_data = true
	instances.mesh = quad
	instances.instance_count = MAX_DROPS
	instances.visible_instance_count = 0
	instance_data.resize(MAX_DROPS * 12)
	var material_for_frames := ShaderMaterial.new()
	material_for_frames.shader = ATLAS_SHADER
	material_for_frames.set_shader_parameter("atlas_grid", Vector2(ATLAS_COLUMNS, rows))
	var batch := MultiMeshInstance2D.new()
	batch.texture = ImageTexture.create_from_image(atlas)
	batch.material = material_for_frames
	batch.multimesh = instances
	add_child(batch)

func clear() -> void:
	drops.clear()
	if instances != null: instances.visible_instance_count = 0
	rng.seed = 7331
	queue_redraw()

func jitter(speed: float) -> Vector2:
	return Vector2.from_angle(rng.randf() * TAU) * rng.randf_range(0, speed)

func emit_flow(at: Vector2, velocity: Vector2, amount: float) -> void:
	var count := 4 * clampi(ceili(amount), 1, 100)
	for i in range(0, count, 4):
		# Both Switchyard dummies have PB2's light armor. The last flow unit always bleeds.
		if amount - i / 4.0 > 1 and rng.randf() > .5:
			var spark := Drop.new()
			spark.at = at
			spark.spark = true
			spark.velocity = velocity * -.05 + jitter(120) + Vector2(0, -60)
			spark.radius = 1.2
			drops.append(spark)
			continue
		for part in 4:
			add_drop(at, velocity, part == 3)
	if drops.size() > MAX_DROPS:
		drops = drops.slice(drops.size() - MAX_DROPS)
	queue_redraw()

func add_drop(at: Vector2, velocity: Vector2, is_splat: bool) -> void:
	var d := Drop.new()
	d.splat = is_splat
	d.at = at
	d.frame = 1.0 if d.splat else rng.randi_range(0, 9)
	d.angle = rng.randf() * TAU
	d.spin = deg_to_rad(rng.randf_range(-15, 15)) * REFERENCE_HZ
	d.radius = rng.randf_range(2.4, 4.6) if d.splat else rng.randf_range(1.2, 2.8)
	var gain := rng.randf() * .45 - (.2 if d.splat else .125)
	d.velocity = velocity * gain + jitter(45) + Vector2(0, -15)
	if rng.randf() > .9:
		d.velocity += jitter(120) + Vector2(0, -15)
	drops.append(d)

func advance(seconds: float) -> void:
	if drops.is_empty():
		return
	var live := 0
	for d in drops:
		d.frame += (1.0 if d.spark else .7) * REFERENCE_HZ * seconds
		if d.frame >= (SPARK_FRAMES if d.spark else (35.0 if d.splat else BLOOD_FRAMES)):
			continue
		if not d.settled:
			var end := d.at + d.velocity * seconds
			var contact: float = sandbox.surface_fraction(d.at, end)
			if contact <= 1.0:
				if d.splat or d.spark:
					continue
				d.at = d.at.lerp(end, contact)
				d.settled = true
			else:
				d.at = end
				d.angle += d.spin * seconds
				d.velocity.y += GRAVITY * seconds
		drops[live] = d
		live += 1
	drops.resize(live)
	queue_redraw()

func _draw() -> void:
	if instances != null:
		draw_archive_frames()
		return
	for d in drops:
		if d.spark:
			draw_line(d.at - d.velocity.normalized() * 3, d.at, Color(1, .78, .45, 1.0 - d.frame / SPARK_FRAMES), 1.2, true)
			continue
		var lifetime := 35.0 if d.splat else 90.0
		var opacity := clampf((lifetime - d.frame) / (12.0 if d.splat else 5.0), 0, 1)
		var color := Color(.53, .065, .105, opacity)
		var axis := Vector2.from_angle(d.angle)
		if d.splat:
			var reach := d.radius * (1.0 + minf(d.frame / 8.0, 1.0))
			draw_line(d.at - axis * reach, d.at + axis * reach, color, d.radius * .9, true)
		else:
			draw_circle(d.at, d.radius, color)
			if d.frame < 20:
				draw_circle(d.at + axis * d.radius * (1.0 + d.frame * .09), d.radius * .65, Color(.72, .1, .12, (1.0 - d.frame / 20.0) * opacity))

func draw_archive_frames() -> void:
	for i in drops.size():
		var d := drops[i]
		var n := floori(d.frame)
		if d.splat: n = BLOOD_FRAMES + maxi(0, n - 1)
		if d.spark: n += BLOOD_FRAMES + SPLAT_FRAMES
		var offset := i * 12
		var c := cos(d.angle)
		var s := sin(d.angle)
		# Two transform rows followed by the atlas coordinates and tint flag.
		instance_data[offset] = c
		instance_data[offset + 1] = -s
		instance_data[offset + 3] = d.at.x
		instance_data[offset + 4] = s
		instance_data[offset + 5] = c
		instance_data[offset + 7] = d.at.y
		instance_data[offset + 8] = float(n % ATLAS_COLUMNS) / 255.0
		instance_data[offset + 9] = floorf(float(n) / ATLAS_COLUMNS) / 255.0
		instance_data[offset + 10] = 1.0 if d.spark else 0.0
	if not drops.is_empty(): instances.buffer = instance_data
	instances.visible_instance_count = drops.size()
