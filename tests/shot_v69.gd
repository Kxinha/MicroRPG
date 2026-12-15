extends SceneTree
## Screens of 5.17 (deadly mutators: Collapse ring, the Hunter, Pandemonium icon): /tmp/mrpg69_*.png, run through tests/iso.sh

var main: Node2D
var frame := 0
var steps: Array = []
var hover := Vector2(226, 70)

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[10, func(): _setup_run(24)],
		[14, func(): _pandemonium()],
		[24, func(): _save("collapse")],
		[26, func(): root.get_viewport().warp_mouse(hover)],
		[32, func(): _save("tip")],
		[34, func(): SaveMgr.delete_slot(3); quit()],
	]
	var hx = OS.get_environment("HOVER")
	if hx != "": var a = hx.split(","); hover = Vector2(float(a[0]), float(a[1]))

func _setup_run(fl: int) -> void:
	main.net.start_solo(6969, "Paladin", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = fl; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 31
	w.log_line = ""; w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0

func _pandemonium() -> void:
	var w: World = main.world
	w.mutator = "Pandemonium"; w.mut_x = {"sub": ["Collapse", "Hunted"]}
	w.Muts.after_spawn(w)
	var p: Dictionary = w.players["1"]
	# the ring 10 tiles from the stairs, the hero just inside it, the hunter close by
	w.time_s = float(w.mut_x["t0"]) + w.Muts.COLLAPSE_GRACE + float(w.mut_x["dur"]) * (1.0 - (10.0 - w.Muts.COLLAPSE_MIN) / (float(w.mut_x["r0"]) - w.Muts.COLLAPSE_MIN))
	var best := Vector2(p["x"], p["y"]); var bd := INF
	for y in w.h:
		for x in w.w:
			if w._solid(w._tile(x, y)): continue
			var d := absf(Vector2(x + 0.5, y + 0.5).distance_to(w.stairs) - 8.5)
			if d < bd: bd = d; best = Vector2(x + 0.5, y + 0.5)
	p["x"] = best.x; p["y"] = best.y
	for e in w.enemies:
		if e.get("stk", false): e["x"] = best.x + 2.0; e["y"] = best.y; e["zz"] = true
	w.floats.clear(); w.log_line = ""
	w.refresh_visibility()
	main.net.paused = true

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg69_%s.png" % n)
