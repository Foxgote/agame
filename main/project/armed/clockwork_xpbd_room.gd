extends "parkour_plains_room.gd"

func get_tuning_profile() -> Dictionary:
	return {"clockwork_controller": 1.0, "clockwork_low_carry": 1.0,
		"jump_speed": 240.0, "run_acceleration": 1600.0, "air_acceleration": 145.0}

func build_tuning_panel() -> void:
	super()
	var box := tuning_panel.get_child(0).get_child(0) as VBoxContainer
	# Only parameters actually used by the new policy are displayed.
	for key: String in tuning_controls.keys():
		if key in ["jump_speed", "run_acceleration", "air_acceleration"]:
			continue
		var control: Variant = tuning_controls[key]
		if control is Dictionary:
			control["slider"].hide()
			control["label"].hide()
		else:
			control.hide()
		tuning_controls.erase(key)
		live_tuning.erase(key)
	add_check(box, "Clockwork Low X carry (trial)", "clockwork_low_carry", true)

func controls_text(phase: String, capture: String) -> String:
	return "Clockwork XPBD v1  /  %s  %s\nA/D move    Space jump    X relax    Mouse aim    Click fire\nR reset    F3 active controls    P capture    Low carry: %s" % [phase, capture, str(state.get("clockwork_carry_active", false))]
