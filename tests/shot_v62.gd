extends SceneTree
## Screens of the Gambler and the new achievements: /tmp/mrpg62_*.png (run through tests/iso.sh)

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
		[18, func(): _save("gambler")],
		[20, func(): main.net.paused = false; main.world.use_door("1"); main.world.use_door("1")],
		[23, func(): main.net.paused = true],
		[28, func(): _save("wager")],
		[30, func(): main.ach.got["heat5"] = "2026-12-15"; main.ach.got["gamble10"] = "2026-12-15"; main.ach.scroll = 99999.0; main.screen = "ACHIEVE"],
		[36, func(): _save("ach")],
		[38, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Ranger", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 40; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 30; p["gold"] = 42000
	p["setb"] = ["herald"]
	for it in w.items:
		if it["k"] == "J": p["x"] = it["x"] + 0.9; p["y"] = it["y"] + 0.6
	w.floats.clear()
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
	img.save_png("/tmp/mrpg62_%s.png" % n)
	print("saved ", n)
