extends Node2D

var skin := preload("res://armed/milky_view.gd").new()

func _ready() -> void:
	add_child(skin)

func display(points: PackedVector2Array, aim: Vector2, facing: int) -> void:
	skin.show_pose(points,aim,facing,false)
	queue_redraw()

func _draw() -> void:
	draw_rect(Rect2(-5000,-2000,10000,2646),Color("#172734"))
	for x in range(-5000,5001,64):
		draw_line(Vector2(x,-2000),Vector2(x,646),Color("#20323a"),1)
	for y in range(-2000,646,64):
		draw_line(Vector2(-5000,y),Vector2(5000,y),Color("#20323a"),1)
	draw_rect(Rect2(-5000,646,10000,10000),Color("#344d59"))
	draw_line(Vector2(-5000,646),Vector2(5000,646),Color("#80d9c4"),2)
	draw_rect(Rect2(-5050,-2000,50,2646),Color("#344d59"))
	draw_rect(Rect2(5000,-2000,50,2646),Color("#344d59"))
