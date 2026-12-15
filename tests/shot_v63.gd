extends SceneTree
## Screens of the mercenaries: /tmp/mrpg63_*.png (run through tests/iso.sh)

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
		[18, func(): _save("posts")],
		[20, _fight],
		[34, func(): main.net.paused = true],
		[36, func(): _save("fight")],
		[38, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Mage", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 40; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 40; p["gold"] = 42000; p["max_hp"] = 900; p["hp"] = 900; p["atk"] = 60
	for it in w.items:
		if it["k"] == "H" and it["mk"] == "archer": p["x"] = it["x"] + 0.9; p["y"] = it["y"] - 0.4
	w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _fight() -> void:
	var w: World = main.world
	w.use_door("1")
	w.floor_num = 41; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["invuln"] = 999.0
	var e: Dictionary = w.enemies[0]
	for o in w.enemies:
		if o["k"] != "B": e = o; break
	p["x"] = e["x"] - 2.5; p["y"] = e["y"]
	for t in w.totems:
		if t.get("merc", false): t["x"] = e["x"] - 1.5; t["y"] = e["y"] + 0.6
	w.explored.fill(1); w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = false

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg63_%s.png" % n)
	print("saved ", n)
