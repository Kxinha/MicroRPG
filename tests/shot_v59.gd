extends SceneTree
## Screens of the Curse Sigils in a sanctuary: /tmp/mrpg59_*.png
##   tests/iso.sh MICRORPG_NO_WELCOME=1 -- --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v59.gd

var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[10, _setup_run],
		[16, func(): _save("sanctuary")],
		[18, func(): main.world.use_door("1"); main.world.floats.clear()],
		[22, func(): _save("taken")],
		[24, func(): main.world.floor_num = 41; main.world.gen_floor(); main.world.explored.fill(1); main.world.refresh_visibility()],
		[28, func(): _save("floor")],
		[30, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Mage", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.curses = {"iron": 2, "horde": 1}
	w.floor_num = 40; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 40
	var s: Array = w.items.filter(func(it): return it["k"] == "K")
	p["x"] = s[1]["x"]; p["y"] = s[1]["y"] + 1.0
	w.floats.clear()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg59_%s.png" % n)
	print("saved ", n)
