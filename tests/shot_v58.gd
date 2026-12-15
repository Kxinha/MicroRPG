extends SceneTree
## Screens of set items: /tmp/mrpg58_*.png
##   XDG_DATA_HOME=/tmp/mrpg-data MICRORPG_NO_WELCOME=1 xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v56.gd

var main: Node2D
var frame := 0
var steps: Array = []
const Items := preload("res://items.gd")

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[10, _setup_run],
		[16, func(): _save("ground")],
		[18, func(): main.open_bag(); main.bag.sel = 0],
		[22, func(): _save("detail")],
		[24, func(): main.bag.sel = 104],
		[28, func(): _save("worn")],
		[30, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Ranger", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 44; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 30; p["gold"] = 92000; p["bag"] = 20
	var a := w.make_item("armor", 5, "Ranger"); a["set"] = "herald"; a["asp"] = "chain"; w.title_item(a)
	var b := w.make_item("weapon", 4, "Ranger"); b["set"] = "king"; b.erase("asp"); w.title_item(b)
	p["inv"] = [a, b]
	for sk in ["ring", "head", "feet"]:
		var g := w.make_item(sk, 4, "Ranger"); g["set"] = "herald"; g.erase("asp"); w.title_item(g); p["gear"][sk] = g
	var drop := w.make_item("neck", 3, "Ranger"); drop["set"] = "moon"; w.title_item(drop)
	World.Loot.gear(w, "1", Vector2(p["x"] + 2.0, p["y"]), drop, 3)
	w.explored.fill(1); w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg58_%s.png" % n)
	print("saved ", n)
