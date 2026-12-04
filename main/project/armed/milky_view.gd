extends Node2D

const BASE := "res://assets/milky/"
const FILES := ["milkytail","milkydowntorso","milkytorso","milkyheadback","milkyeyeopen",
	"milkythigh","milkycrus","milkyfoot","milkyuparm","mildownarm","milkyhandb","milkyhandf"]
var textures := {}
var weapon: Texture2D
var archive_frame := false
var points := PackedVector2Array()
var aim := Vector2.RIGHT
var facing := 1
var braced := false

func _ready() -> void:
	for key in FILES: textures[key] = load(BASE+key+".png")
	if ResourceLoader.exists("res://assets/range/c01y.png"):
		weapon = load("res://assets/range/c01y.png")
	else:
		var frame := OS.get_system_dir(OS.SYSTEM_DIR_DESKTOP).path_join("Plazma_Burst_2_Archive-1.37.2/sprites/DefineSprite_1300_gun_plasmacannon/1.png")
		if FileAccess.file_exists(frame):
			var img := Image.load_from_file(frame)
			if img and img.get_size()==Vector2i(109,40):
				weapon = ImageTexture.create_from_image(img)
				archive_frame = true

func show_pose(p: PackedVector2Array, direction: Vector2, side: int, wall: bool) -> void:
	points=p
	aim=direction
	facing=side
	braced=wall
	queue_redraw()

func sprite(key: String, center: Vector2, angle: float, extent: Vector2, side: int, tint: Color) -> void:
	draw_set_transform(center,angle,Vector2(side,1))
	draw_texture_rect(textures[key],Rect2(-extent*.5,extent),false,tint)

func limb(base: int, mid: int, tip: int, leg: bool, front: bool) -> void:
	var tint := Color.WHITE if front else Color(.72,.78,.78)
	var part_side := -facing if braced and not front else facing
	for i in 2:
		var start := points[base if i==0 else mid]
		var end := points[mid if i==0 else tip]
		var part: String = (["milkythigh","milkycrus"] if leg else ["milkyuparm","mildownarm"])[i]
		sprite(part,(start+end)*.5,(end-start).angle()-PI/2,Vector2(10 if leg and i==0 else 7,start.distance_to(end)+4),part_side,tint)
	var axis := (points[tip]-points[mid]).angle()-PI/2
	var key := "milkyfoot" if leg else ("milkyhandf" if front else "milkyhandb")
	sprite(key,points[tip],axis,Vector2(9,13) if leg else Vector2(9,6),part_side,tint)

func _draw() -> void:
	if points.size()!=12 or textures.is_empty(): return
	var axis:=points[0]-points[1]
	var angle:=axis.angle()-PI/2
	limb(1,8,9,false,false)
	limb(0,4,5,true,false)
	sprite("milkytail",points[0]+axis.normalized()*3,angle+facing*.41,Vector2(52,21),facing,Color.WHITE)
	sprite("milkydowntorso",points[0]-axis*.22,angle,Vector2(17,16),facing,Color.WHITE)
	sprite("milkytorso",points[1]+axis*.27,angle,Vector2(26,20),facing,Color.WHITE)
	var head := points[3].lerp(points[2],.28)
	var head_angle := (points[2]-points[3]).angle()-PI/2
	for key in ["milkyheadback","milkyeyeopen"]: sprite(key,head,head_angle,Vector2(23,23),facing,Color.WHITE)
	limb(0,6,7,true,true)
	limb(1,10,11,false,true)
	draw_set_transform(points[11],aim.angle(),Vector2(1,facing))
	if archive_frame: draw_texture(weapon,Vector2(-20,-23))
	elif weapon: draw_texture_rect(weapon,Rect2(-12,-8,40,16),false)
	else:
		draw_rect(Rect2(-5,-3,28,6),Color("#8da2a8"))
		draw_line(Vector2(2,0),Vector2(23,0),Color("#91ece3"),2)
	draw_set_transform(Vector2.ZERO,0,Vector2.ONE)
