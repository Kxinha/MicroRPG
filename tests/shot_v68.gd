extends SceneTree
## Screens of 5.16 (five sigils: three dark Void ones with a skull, two Red ones): /tmp/mrpg68_*.png, run through tests/iso.sh

var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[10, func(): _setup_run(20)],
		[14, func(): _go(-1)],
		[20, func(): _save("row")],
		[22, func(): _go(2)],
		[26, func(): _save("void_card")],
		[28, func(): _go(0)],
		[32, func(): _save("red_card")],
		[34, func(): _go(2); main.world.use_door("1")],
		[46, func(): _save("bind_void")],
		[80, func(): _go(0); main.world.use_door("1")],
		[92, func(): _save("bind_red")],
		[130, func(): _fight(23)],
		[134, func(): main._banner_floor = -1],
		[140, func(): _save("fight")],
		[142, func(): _hover_icon(0)],
		[146, func(): _save("tip")],
		[148, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run(fl: int) -> void:
	main.net.start_solo(6868, "Paladin", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = fl; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 31; p["gold"] = 25000
	w.log_line = ""; w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0

func _fight(fl: int) -> void:
	var w: World = main.world
	w.curses = {"tyrant": 1, "splitter": 1, "vengeance": 1, "sloth": 1, "ruin": 1}
	w.floor_num = fl; w.gen_floor()
	w.floats.clear(); w.log_line = ""
	var p: Dictionary = w.players["1"]
	for e in w.enemies:
		if e["k"] == "B":
			p["x"] = e["x"] - 3.0; p["y"] = e["y"]
			if not w._can_stand(p["x"], p["y"]): p["x"] = e["x"]; p["y"] = e["y"] + 2.0
			break
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _hover_icon(i: int) -> void:
	var c: Vector2 = main.fx._slots.values()[i] if not main.fx._slots.is_empty() else Vector2(226, 70)
	root.get_viewport().warp_mouse(c)

## i = which sigil from the left, -1 = in front of the whole row
func _go(i: int) -> void:
	var w: World = main.world
	var s: Array = w.items.filter(func(it): return it["k"] == "K")
	s.sort_custom(func(a, b): return a["x"] < b["x"])
	if s.is_empty(): return
	var it: Dictionary = s[clampi(i, 0, s.size() - 1)] if i >= 0 else s[s.size() / 2]
	w.players["1"]["x"] = it["x"] + (0.0 if i >= 0 else 0.0); w.players["1"]["y"] = it["y"] + (0.9 if i >= 0 else 3.5)

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg68_%s.png" % n)
	print("saved ", n)
