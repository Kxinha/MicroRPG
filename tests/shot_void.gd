extends SceneTree
## Screens of the Void (5.3): a dark floor with braziers and the lord's arena: /tmp/mrpgvoid_*.png
##   XDG_DATA_HOME=/tmp/mrpg-data xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_void.gd
var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4)); main.upd.state = Updater.State.CURRENT; main.chars.user = "Kxinha"; main.screen = "MENU"],
		[8, func(): _floor(82)],
		[30, func(): _save("floor"); _floor(89)],
		[60, func(): _save("lord"); _cat(2)],
		[70, func(): _save("cat_void"); _cat(0)],
		[80, func(): _save("cat_items"); _cat(1)],
		[90, func(): _save("cat_guide"); SaveMgr.delete_slot(3); quit()],
	]

func _floor(fl: int) -> void:
	if not main.net.active: main.net.start_solo(4242, "Paladin", 3)
	main.screen = "PLAY"
	var w: World = main.world
	while not w.is_void(81): w.map_seed += 1
	w.floor_num = fl; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 60; p["max_hp"] = 999999; p["hp"] = 999999
	if fl == 89:
		for e in w.enemies:
			if e["k"] == "B": p["x"] = float(e["x"]) - 3.0; p["y"] = float(e["y"])
	else:
		# light the nearest brazier so both the light and the dark show
		var best := Vector2i(-1, -1)
		for y in w.grid.size():
			var x := w.grid[y].find("b")
			if x >= 0 and (best.x < 0 or Vector2(x, y).distance_to(Vector2(p["x"], p["y"])) < Vector2(best).distance_to(Vector2(p["x"], p["y"]))): best = Vector2i(x, y)
		if best.x >= 0: p["x"] = best.x + 2.5; p["y"] = best.y + 0.5
	w.void_t = 2.5
	main.queue_redraw()

func _cat(pg: int) -> void:
	var VR := load("res://voidrealm.gd")
	for i in VR.LORDS.size():
		if i < 4: main.cat.found["v:B%d" % VR.LORDS[i]["bk"]] = 72; main.cat.found["ve:%d" % i] = 72
		if i < 3: main.cat.found["v:" + VR.LORDS[i]["minion"]] = 72
	for k in ["b", "k", "s", "t", "u"]: main.cat.found["v:" + k] = 72
	main.cat.found["Sword:7"] = 75; main.cat.found["Sword:6"] = 70
	main.cat.open("PLAY"); main.screen = "CATALOG"; main.cat.page = pg; main.cat.sel = Vector2i(7, World.Items.KINDS.find("Sword"))

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpgvoid_%s.png" % n)
	print("saved ", n)

func _process(_d: float) -> bool:
	frame += 1; main.queue_redraw()
	for s in steps:
		if s[0] == frame: s[1].call()
	return false
