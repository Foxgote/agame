extends Node2D

@export var ray_gun_sprite: Texture2D
@export_global_dir var pb2_archive_dir: String

@onready var sandbox = $Switchyard
@onready var effects = $Blood
@onready var hud: Label = $HUD
@onready var discharge: AudioStreamPlayer = $Discharge
@onready var surface_impact: AudioStreamPlayer = $SurfaceImpact
@onready var impact: AudioStreamPlayer = $Impact

var blood_enabled := true
var powered := true
var break_count := 0
var last_result := ""
var last_sound_tick := {}
var last_surface_tick := -100

func _ready() -> void:
	sandbox.ray_fired.connect(discharge.play.bind(0.0))
	sandbox.target_hit.connect(on_target_hit)
	sandbox.surface_struck.connect(on_surface_hit)
	load_ray_assets()
	effects.sandbox = sandbox
	sandbox.range_step.connect(effects.advance)
	sandbox.wound.connect(on_wound)
	sandbox.blood_flow.connect(on_blood_flow)
	sandbox.sandbox_reset.connect(reset_range)
	reset_range()

func load_ray_assets() -> void:
	var archive := pb2_archive_dir
	if archive.is_empty():
		archive = OS.get_system_dir(OS.SYSTEM_DIR_DESKTOP).path_join("Plazma_Burst_2_Archive-1.37.2")
	if ray_gun_sprite == null and ResourceLoader.exists("res://assets/range/c01y.png"):
		ray_gun_sprite = load("res://assets/range/c01y.png")
	if ray_gun_sprite != null:
		sandbox.set_ray_texture(ray_gun_sprite)
	else:
		var directory := archive.path_join("sprites/DefineSprite_1300_gun_plasmacannon")
		if DirAccess.dir_exists_absolute(directory):
			var clip := SpriteFrames.new()
			for number in range(1, 56):
				var path := directory.path_join("%d.png" % number)
				var frame := Image.new()
				if frame.load(path) != OK or frame.get_size() != Vector2i(109, 40):
					push_warning("Could not load the C-01y frame at " + path)
					break
				clip.add_frame(&"default", ImageTexture.create_from_image(frame))
			if clip.get_frame_count(&"default") == 55:
				sandbox.set_ray_clip(clip)
	var bolt_path := archive.path_join("sprites/DefineSprite_1682_lazer/6.png")
	if FileAccess.file_exists(bolt_path):
		var bolt := Image.load_from_file(bolt_path)
		if bolt != null and not bolt.is_empty():
			sandbox.set_ray_bolt(ImageTexture.create_from_image(bolt))
	effects.load_archive(archive)
	var cues := {"91_wea_energy.mp3": discharge, "395_blood_hit.mp3": impact}
	for cue in cues:
		var path := archive.path_join("sounds").path_join(cue)
		if FileAccess.file_exists(path):
			var sound := AudioStreamMP3.load_from_file(path)
			if sound != null:
				var player: AudioStreamPlayer = cues[cue]
				player.stream = sound

func clear_blood() -> void:
	effects.clear()

func reset_range() -> void:
	clear_blood()
	discharge.stop()
	impact.stop()
	surface_impact.stop()
	last_surface_tick = -100
	last_sound_tick.clear()
	break_count = 0
	last_result = "Aim at the two Switchyard dummies."
	sandbox.configure_ray_range(powered)
	sandbox.equip(9)
	refresh_hud()

func on_surface_hit(tick: int) -> void:
	if tick - last_surface_tick >= 4:
		surface_impact.play()
		last_surface_tick = tick

func on_target_hit(tick: int, actor: int, slot: int) -> void:
	# A volley can strike two dummies, but its pellets share a thud on each one.
	var spacing := 16 if slot == 7 else 4
	if tick - int(last_sound_tick.get(actor, -100)) >= spacing:
		impact.pitch_scale = 0.83 if slot == 0 else (0.94 if slot == 7 else 1.0)
		impact.play()
		last_sound_tick[actor] = tick

func on_wound(_point: Vector2, _direction: Vector2, _loss: float, bone: String, broke: bool) -> void:
	if broke:
		break_count += 1
		last_result = "%s region broke" % bone
	elif break_count == 0:
		last_result = "%s hit" % bone
	refresh_hud()

func on_blood_flow(at: Vector2, velocity: Vector2, amount: float) -> void:
	if blood_enabled:
		effects.emit_flow(at, velocity, amount)

func _unhandled_key_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:
			KEY_G:
				blood_enabled = not blood_enabled
				if not blood_enabled:
					clear_blood()
			KEY_U:
				powered = not powered
				sandbox.configure_ray_range(powered)
			_:
				return
		refresh_hud()

func refresh_hud() -> void:
	hud.text = "RAY GUN   ·   %s   ·   Blood %s   ·   %d regions broken\n7  BNG     9  Ray Gun     U  Ray upgrade     G  Blood     R  Reset\n%s" % [
		"Upgraded" if powered else "Standard", "on" if blood_enabled else "off", break_count, last_result]
