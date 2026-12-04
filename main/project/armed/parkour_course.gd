extends Node2D

# World pixels. Each deck's upper outline is shared by the artwork and XPBD.
const DECKS := [
	[Vector2(0,610), Vector2(700,610)],
	[Vector2(790,610), Vector2(1030,610)],
	[Vector2(1150,582), Vector2(1410,582), Vector2(1520,545), Vector2(1590,545)],
	[Vector2(1715,585), Vector2(1810,585), Vector2(1900,645), Vector2(1990,660), Vector2(2660,660),
		Vector2(2890,492), Vector2(2965,492), Vector2(2965,610), Vector2(3078,610),
		Vector2(3135,551), Vector2(3215,551), Vector2(3390,610), Vector2(3400,610),
		Vector2(3530,550), Vector2(3760,550), Vector2(3760,855), Vector2(5140,855)]
]
# x, y, width, thickness. Lower passages stay open beneath the gantries.
const GANTRIES := [
	Rect2(1890,520,145,18), Rect2(2070,465,145,64), Rect2(2265,420,165,102),
	Rect2(2490,455,168,55), Rect2(2680,478,90,18),
	Rect2(3250,340,130,116),
	Rect2(3865,504,240,18), Rect2(3787,609,129,15), Rect2(3955,670,130,15),
	Rect2(4120,732,135,15), Rect2(4300,795,135,15),
	Rect2(4650,807,90,48), Rect2(4840,744,100,12)
]
const PADS := [
	Vector2(175,610), Vector2(1220,582), Vector2(1780,585),
	Vector2(3016,610), Vector2(3640,550), Vector2(4565,855)
]
const STATIONS := ["Intake runway", "Spillway gaps", "Pump gantries", "Brace bay", "Drop well", "Outfall"]
const TARGETS := [Vector2(1340,547), Vector2(2405,625), Vector2(3180,516),
	Vector2(4220,697), Vector2(4990,820)]
const FINISH_X := 5050.0
const PIT_LINE := 790.0
const BOTTOM := 1200.0
const WIDTH := 5140.0
const UPSTREAM_WALL := Vector2(0,122)
const DOWNSTREAM_WALL := Vector2(WIDTH,365)
const SKY := Color("#152830")
const DISTANT := Color("#1c353c")
const FRAME := Color("#28464b")
const STEEL := Color("#324b50")
const RIM := Color("#a0c3c3")
const MINT := Color("#83e2bd")
const AMBER := Color("#ffb56e")

var polygons: Array[PackedVector2Array] = []
var endpoints := PackedVector2Array()
var braceable := PackedByteArray()
var active_pad := 0

func _init() -> void:
	for ridge: Array in DECKS:
		var polygon := PackedVector2Array(ridge)
		polygon.append(Vector2(polygon[-1].x, BOTTOM))
		polygon.append(Vector2(polygon[0].x, BOTTOM))
		add_platform(polygon)
	for block: Rect2 in GANTRIES:
		add_platform(PackedVector2Array([block.position, Vector2(block.end.x,block.position.y),
			block.end, Vector2(block.position.x,block.end.y)]))
	add_edge(UPSTREAM_WALL,Vector2(0,610))
	add_edge(DOWNSTREAM_WALL,Vector2(WIDTH,855))

func add_platform(polygon: PackedVector2Array) -> void:
	polygons.append(polygon)
	for i in polygon.size(): add_edge(polygon[i],polygon[(i+1)%polygon.size()])

func add_edge(a: Vector2, b: Vector2) -> void:
	endpoints.append(a)
	endpoints.append(b)
	braceable.append(1 if is_equal_approx(a.x,b.x) and absf(a.y-b.y)>=54 else 0)

func mark_pad(index: int) -> void:
	if active_pad != index:
		active_pad=index
		queue_redraw()

func _draw() -> void:
	draw_rect(Rect2(-1400,-1400,8000,3500),SKY)
	# Pipework and overhead trusses sit behind the brighter, solid running surfaces.
	for x in range(-480,5700,160):
		draw_line(Vector2(x,140),Vector2(x,1060),DISTANT,6)
		draw_line(Vector2(x,170),Vector2(x+158,328),DISTANT,3)
	for y in [155,170,333,707,722]:
		draw_line(Vector2(-600,y),Vector2(5740,y),DISTANT,5)
	for x in [480,1490,2350,3205,4010,4860]:
		draw_arc(Vector2(x,595),126,PI,TAU,32,FRAME,8,true)
		draw_arc(Vector2(x,595),106,PI,TAU,32,DISTANT,3,true)
		draw_line(Vector2(x-126,595),Vector2(x-126,830),FRAME,8)
		draw_line(Vector2(x+126,595),Vector2(x+126,830),FRAME,8)
	draw_rect(Rect2(0,PIT_LINE,1715,BOTTOM-PIT_LINE),Color("#25474d"))
	draw_dashed_line(Vector2(0,PIT_LINE),Vector2(1715,PIT_LINE),Color("#508387"),2,14,true)
	for p in polygons: draw_colored_polygon(p,STEEL)
	for i in braceable.size():
		var a:=endpoints[2*i]
		var b:=endpoints[2*i+1]
		if braceable[i]:
			draw_line(a,b,AMBER,3,true)
		else:
			draw_line(a,b,RIM if b.x>a.x else FRAME,2,true)
	for i in range(3):
		var takeoff: Vector2=DECKS[i][-1]
		var landing: Vector2=DECKS[i+1][0]
		var gauge_y:=maxf(takeoff.y,landing.y)+28
		for lip: Vector2 in [takeoff+Vector2.LEFT*30,landing+Vector2.RIGHT*30]:
			draw_line(lip+Vector2.DOWN*3,lip+Vector2.DOWN*11,MINT,2)
		draw_line(Vector2(takeoff.x+8,gauge_y),Vector2(landing.x-8,gauge_y),RIM,1)
		draw_string(ThemeDB.fallback_font,Vector2(takeoff.x,gauge_y+17),"%d px"%int(landing.x-takeoff.x),
			HORIZONTAL_ALIGNMENT_CENTER,landing.x-takeoff.x,13,RIM)
	for i in PADS.size():
		var pad: Vector2=PADS[i]
		var ink:=MINT if i==active_pad else RIM
		draw_line(pad+Vector2(-30,-2),pad+Vector2(30,-2),ink,4)
		draw_line(pad+Vector2(-30,7),pad+Vector2(-30,18),ink,2)
		draw_string(ThemeDB.fallback_font,pad+Vector2(-30,-123),STATIONS[i],
			HORIZONTAL_ALIGNMENT_LEFT,-1,21,ink)
		draw_line(pad+Vector2(-30,-113),pad+Vector2(6,-113),ink,2)
	for target: Vector2 in TARGETS:
		draw_line(target+Vector2.DOWN*16,target+Vector2.DOWN*35,RIM,3)
		draw_circle(target,17,FRAME,true,-1,true)
		draw_circle(target,17,MINT,false,2,true)
		draw_circle(target,4,MINT,true,-1,true)
	draw_line(Vector2(FINISH_X,827),Vector2(FINISH_X,854),MINT,3)
	draw_string(ThemeDB.fallback_font,Vector2(FINISH_X-55,803),"Course end",
		HORIZONTAL_ALIGNMENT_LEFT,-1,16,MINT)
