extends Node

var _frames := 0
var _status: Label
var _chamber: Node


func _ready() -> void:
	var chamber_scene := load("res://physics_test_chamber.tscn") as PackedScene
	if chamber_scene == null:
		push_error("Physics chamber scene failed to load")
		get_tree().quit(1)
		return

	_chamber = chamber_scene.instantiate()
	add_child(_chamber)
	_status = _chamber.get_node("HUD/Instructions") as Label
	if _status == null:
		push_error("Physics chamber HUD was not created")
		get_tree().quit(1)
		return

	_chamber.call("fire_at", Vector2(1020.0, 490.0))


func _process(_delta: float) -> void:
	if _status == null:
		return
	_frames += 1
	if _frames < 60:
		return

	var passed := _status.text.contains("Character: Milky sprites on ragdoll rig") \
			and _status.text.contains("Training target: 66/100") \
			and _status.text.contains("Projectiles: 0")
	if passed:
		print("Physics chamber shooting smoke checks passed")
	else:
		push_error("Projectile did not damage and resolve against the target: " + _status.text)
	_chamber.queue_free()
	get_tree().quit(0 if passed else 1)
