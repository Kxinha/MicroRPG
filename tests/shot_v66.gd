extends SceneTree
## Screens of the new sanctuary: /tmp/mrpg66_*.png (run through tests/iso.sh)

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
		[16, func(): _save("room")],
		[18, func(): _go("K")],
		[22, func(): _save("sigil")],
		[24, func(): _go("H")],
		[28, func(): _save("merc")],
		[30, func(): _go("J")],
		[34, func(): _save("gambler")],
		[36, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(6565, "Ranger", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 40; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 38; p["kills"] = 1234; p["gold"] = 9000
	w.log_line = ""
	w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _go(k: String) -> void:
	var w: World = main.world
	for it in w.items:
		if it["k"] == k:
			w.players["1"]["x"] = it["x"]; w.players["1"]["y"] = it["y"] + 0.9
			break

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg66_%s.png" % n)
	print("saved ", n)
