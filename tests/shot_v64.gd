extends SceneTree
## Screens of the Nemesis: /tmp/mrpg64_*.png (run through tests/iso.sh)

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
		[18, func(): _save("hunt")],
		[20, _meet],
		[24, func(): main.net.paused = true],
		[28, func(): _save("meet")],
		[30, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Paladin", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 44; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 40; p["max_hp"] = 900; p["hp"] = 900
	w.nemesis = {"k": "W", "nm": World.Nemesis.make_name(w, "Dark Mage"), "af": "Frozen", "lv": 2, "due": 46, "vic": "Kxinha"}
	w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _meet() -> void:
	var w: World = main.world
	w.floor_num = 46; w.gen_floor()
	var p: Dictionary = w.players["1"]
	for e in w.enemies:
		if int(e.get("nem", 0)) > 0: p["x"] = e["x"] + 1.6; p["y"] = e["y"]
	w.explored.fill(1); w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	p["invuln"] = 999.0
	main.net.paused = false

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg64_%s.png" % n)
	print("saved ", n)
