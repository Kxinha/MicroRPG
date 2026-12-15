extends SceneTree
## Screens of the Bounties: /tmp/mrpg60_*.png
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
		[16, func(): _save("wanted")],
		[18, func(): main.world.bounty = {"k": "swift", "need": 1, "have": 0, "t0": main.world.time_s, "lim": 95.0, "done": false, "fail": false}],
		[22, func(): _save("swift")],
		[24, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Mage", 3)
	main.screen = "PLAY"
	var w: World = main.world
	for sd in range(4242, 9000):
		w.map_seed = sd; w.floor_num = 33; w.gen_floor()
		if w.Bounties.kind(w) == "wanted": break
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 40
	for e in w.enemies:
		if e.get("wanted", false):
			p["x"] = e["x"] - 3.0; p["y"] = e["y"]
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
	img.save_png("/tmp/mrpg60_%s.png" % n)
	print("saved ", n)
