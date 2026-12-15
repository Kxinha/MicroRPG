extends SceneTree
## Screens of the Altar of Pact (prompt near it, badge once taken) and elites with a shield: /tmp/mrpg57_*.png
##   tests/iso.sh MICRORPG_NO_WELCOME=1 -- --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v57.gd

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
		[16, func(): _save("altar")],
		[18, func(): main.world.use_door("1"); main.world.floats.clear()],
		[22, func(): _save("pact")],
		[23, func(): print("elite at ", main.world.enemies[-1]["x"], " ", main.world.enemies[-1]["y"], " hero ", main.world.players["1"]["x"])],
	[24, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Warrior", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 77; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 40
	w.items = w.items.filter(func(it): return it["k"] != "A")
	w.items.append({"k": "A", "pk": "glass", "x": p["x"] + 1.0, "y": p["y"]})
	w._spawn_minion("S", p["x"] + 2.5, p["y"] - 1.5)
	var e: Dictionary = w.enemies[-1]
	e["affix"] = "Shielded"; e["affix2"] = "Molten"; e["name"] = "Molten Shielded Skeleton"; e["shd"] = 50; e["minion"] = false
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
	img.save_png("/tmp/mrpg57_%s.png" % n)
	print("saved ", n)
