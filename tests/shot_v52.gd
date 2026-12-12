extends SceneTree
## Screens of 5.2 (characters, Daily, ranking, gems, loot, pet, pings, events): /tmp/mrpg52_*.png
##   XDG_DATA_HOME=/tmp/mrpg-data xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v52.gd
var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4)); main.upd.state = Updater.State.CURRENT; main.chars.new_name = "Kxinha"; main.screen = "WELCOME"],
		[8, _chars],
		[12, func(): _save("chars"); main.chars._new(); main.chars.new_name = "Zé"; main.chars.new_cls = "Shaman"],
		[16, func(): _save("charnew"); main.et.ranks = {"root": 1, "1a": 3, "1b": 3, "1cL": 2}; main.pending_mode = "SOLO"; main.screen = "SLOTS"],
		[20, func(): _save("mode"); main.screen = "ACHIEVE"],
		[24, func(): _save("achieve"); main.rank_tab = 0; main.screen = "RANK"],
		[28, func(): _save("rank"); _run()],
		[36, func(): _save("play")],
		[38, func(): main.open_bag(); main.bag.gem_tab = true; main.bag.sel = 100 + 0],
		[42, func(): _save("gems"); main.inv_open = false; main.map_open = true],
		[46, func(): _save("map"); SaveMgr.delete_slot(3); quit()],
	]

func _chars() -> void:
	_save("welcome"); main.chars.user = "Kxinha"; main.chars.list = []
	main.chars.create("Gabi", "Paladin"); main.chars.create("Ana", "Cleric"); main.chars.create("Rui", "Ranger")
	main.chars.auto = str(main.chars.list[1]["cid"]); main.chars.open_pick("HOST"); main.chars.sel = 1

func _run() -> void:
	main.net.start_solo(4242, "Mage", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 24; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 20; p["gold"] = 5400
	p["gems"] = {"0_2": 2, "7_3": 1, "4_1": 3, "9_4": 1}
	w.floor_num = 40
	for k in 3: w._roll_gear_drop(p, "ancient")
	w.floor_num = 24
	w.pick_up_all("1")
	for k in 4:
		w._drop_at = Vector2(float(p["x"]) + 1.5 + k * 0.8, float(p["y"]) + 0.6 * (k % 2))
		w._roll_gear_drop(p, "boss")
		w._try_gem_drop(p, "ancient")
	w._drop_at = Vector2.INF
	w.pets["1"] = {"x": float(p["x"]) - 1.0, "y": float(p["y"]) - 0.7, "c": {}, "t": 0.0}
	w.add_ping("1", float(p["x"]) + 4.0, float(p["y"]) - 2.0, "foe")
	w.event = {"k": "rain", "t": 30.0}
	main.pet_on = true

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg52_%s.png" % n)
	print("saved ", n)

func _process(_d: float) -> bool:
	frame += 1; main.queue_redraw()
	for s in steps:
		if s[0] == frame: s[1].call()
	return false
