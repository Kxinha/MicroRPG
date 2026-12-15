extends SceneTree
## Screens of 5.15 (curse icons, sigils, the bat perch, binding animation): /tmp/mrpg67_*.png, run through tests/iso.sh

var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[9, func(): _save("menu")],
		[10, func(): _setup_run(20)],
		[16, func(): _go("K")],
		[20, func(): _save("sigil")],
		[22, func(): main.world.use_door("1")],
		[40, func(): _save("bind_a")],
		[62, func(): _save("bind_b")],
		[70, func(): _go("K"); main.world.use_door("1"); _go("K"); main.world.use_door("1")],
		[150, func(): _go("PT")],
		[154, func(): _save("perch")],
		[156, func(): _fight(23)],
		[160, func(): main._banner_floor = -1],
		[164, func(): _save("banner")],
		[166, func(): _save("fight")],
		[168, func(): _hover_icon(0)],
		[172, func(): _save("tip_curse")],
		[174, func(): _hover_hero()],
		[178, func(): _save("hover_name")],
		[180, func(): _setup_run(30)],
		[200, func(): _save("tribute")],
		[202, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run(fl: int) -> void:
	if fl == 20:
		main.net.start_solo(6767, "Paladin", 3)
		main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = fl; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 31; p["gold"] = 25000
	w.log_line = ""
	w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0 if fl == 20 else main._banner_start

func _fight(fl: int) -> void:
	var w: World = main.world
	w.floor_num = fl; w.gen_floor()
	w.mutator = "Frenzy"
	w.bounty = {"k": "elites", "have": 1, "need": 4}
	var p: Dictionary = w.players["1"]
	p["rage_t"] = 6.0; p["haste_t"] = 3.0; p["poison_t"] = 4.0; p["slow_t"] = 2.0
	w.floats.clear(); w.log_line = ""
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _hover_icon(i: int) -> void:
	var c: Vector2 = main.fx._slots.values()[i] if not main.fx._slots.is_empty() else Vector2(226, 70)
	root.get_viewport().warp_mouse(c)

func _hover_hero() -> void:
	root.get_viewport().warp_mouse(main.get_viewport_rect().size * 0.5)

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
	img.save_png("/tmp/mrpg67_%s.png" % n)
	print("saved ", n)
