extends SceneTree

const SCENE := preload("res://paired_clockwork_exact.tscn")
const STEP := 1.0 / 120.0
var failed := false

func _initialize() -> void:
	call_deferred("run")

func compare(pair: Control, tick: int) -> bool:
	var a: Dictionary = pair.clockwork.body_state(0)
	var b: Dictionary = pair.parkour.armed_frame()
	if not b.get("clockwork_exact", false) or a.atoms != b.get("exact_atoms") or a.atom_velocity != b.get("exact_native_velocities") or a.segments != b.get("exact_segments") or a.position != b.clockwork_root_position or a.velocity != b.clockwork_root_velocity or a.stability != b.get("exact_stability") or a.grounded != b.support:
		printerr("FAIL exact paired parity tick ", tick, " clock root ", a.position, " candidate ", b.clockwork_root_position)
		return false
	return true

func run() -> void:
	var pair := SCENE.instantiate()
	pair.set_physics_process(false)
	pair.set_process(false)
	var id := str(Time.get_ticks_usec())
	pair.tuning_command_path = ProjectSettings.globalize_path("res://.godot/exact-command-"+id+".json")
	pair.tuning_status_path = ProjectSettings.globalize_path("res://.godot/exact-status-"+id+".json")
	pair.live_stream_path = ProjectSettings.globalize_path("res://.godot/exact-stream-"+id+".csv")
	root.add_child(pair)
	await process_frame
	pair.reset_pair()
	failed = not compare(pair,0)
	for t in range(1,1801):
		if failed: break
		var cycle := t % 300
		var angle := float(cycle)*.055
		var aim := Vector2(640+120*cos(angle),550+120*sin(angle))
		pair.advance_pair(STEP,1.0 if t<900 else -1.0,cycle>=30 and cycle<42,cycle>=170 and cycle<210,cycle>=42 and cycle<130,false,aim)
		failed = not compare(pair,t)
	var paths := [pair.tuning_command_path,pair.tuning_status_path,pair.live_stream_path]
	pair.free()
	for path in paths:
		if FileAccess.file_exists(path): DirAccess.remove_absolute(path)
	print("Clockwork exact scene parity: ", "FAIL" if failed else "PASS")
	quit(1 if failed else 0)
