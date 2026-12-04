extends Node2D

const MODES := {0: "Reference", 1: "Immediate X", 3: "Faster supported recovery"}
const ACTIVE_TRIALS := [0, 1, 3] # Keep the trial IDs used by earlier captures.

@onready var sandbox = $Range/Switchyard
@onready var display: Label = $Trial
var trial := 0
var was_held := false
var release_tick := -1
var result := ""
var previous_title := ""

func _ready() -> void:
	if get_parent() == get_tree().root:
		previous_title = get_window().title
		get_window().title = "Physics Switchyard"
	sandbox.set_recovery_trial(trial)
	sandbox.recovery_sample.connect(sample_recovery)
	sandbox.sandbox_reset.connect(clear_trial)
	clear_trial()

func _exit_tree() -> void:
	if not previous_title.is_empty():
		get_window().title = previous_title

func clear_trial() -> void:
	was_held = false
	release_tick = -1
	result = ""
	refresh()

func refresh() -> void:
	display.text = "Physics Switchyard    ·    %s\nV  Next trial and reset%s" % [MODES[trial], result]

func _unhandled_key_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_V:
		trial = ACTIVE_TRIALS[(ACTIVE_TRIALS.find(trial) + 1) % ACTIVE_TRIALS.size()]
		sandbox.set_recovery_trial(trial)
		sandbox.reset_sandbox()
		get_viewport().set_input_as_handled()

func sample_recovery(tick: int, held: bool, stability: float) -> void:
	if held and not was_held:
		release_tick = -1
		result = "    ·    X held"
		refresh()
	elif was_held and not held:
		release_tick = tick
		result = "    ·    Recovering"
		refresh()
	was_held = held
	if release_tick >= 0 and stability >= 0:
		result = "    ·    X release to stability ≥ 0: %d ms" % roundi((tick - release_tick) * 1000.0 / 120.0)
		release_tick = -1
		refresh()
