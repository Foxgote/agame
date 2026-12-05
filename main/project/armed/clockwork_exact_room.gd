extends "parkour_plains_room.gd"

func _ready() -> void:
	super()
	# Reference XML root spawn is (640,646); TOE begins 34 px above it.
	lab.set_course_checkpoint(Vector2(640,612))
	lab.reset()

func get_tuning_profile() -> Dictionary:
	return {"clockwork_exact": 1.0}

func build_tuning_panel() -> void:
	super()
	var box := tuning_panel.get_child(0).get_child(0) as VBoxContainer
	for key: String in tuning_controls.keys():
		var control: Variant = tuning_controls[key]
		if control is Dictionary:
			control["slider"].hide()
			control["label"].hide()
		else:
			control.hide()
	tuning_controls.clear()
	live_tuning.clear()
	var info := Label.new()
	info.text = "Exact Clockwork profile\n120 Hz / reference geometry\nNo adjustable parity weights."
	box.add_child(info)

func update_camera(_delta: float) -> void:
	if paired_display:
		return
	var camera := get_viewport().get_camera_2d()
	if camera and state.has("clockwork_root_position"):
		camera.position.x = state.clockwork_root_position.x + 100

func controls_text(phase: String, capture: String) -> String:
	return "Clockwork exact profile / %s  %s\nA/D move    Space jump    X fall    Mouse aim    Click fire\nR reset    H skeleton    P capture    Fixed 120 Hz" % [phase, capture]
