extends SceneTree
## Screens of aspects (detail card, aspects tab of the forge) and pylons: /tmp/mrpg56_*.png
##   XDG_DATA_HOME=/tmp/mrpg-data MICRORPG_NO_WELCOME=1 xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v56.gd

var main: Node2D
var frame := 0
var steps: Array = []
const Items := preload("res://items.gd")

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[10, _setup_run],
		[16, func(): _save("play")],
		[18, func(): main.open_bag(); main.bag.sel = 0],
		[22, func(): _save("detail")],
		[24, func(): main.bag.gem_tab = false; main.bag.asp_tab = true; main.bag.sel = 1],
		[28, func(): _save("aspects")],
		[30, func(): main.world.players["1"]["aspb"] = []; main.bag.sel = 2],
		[34, func(): _save("aspects_empty")],
		[36, func(): main.inv_open = false; main.help_return = "PLAY"; main.screen = "HELP"],
		[40, func(): _save("help")],
		[42, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Ranger", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 44; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 30; p["gold"] = 92000; p["bag"] = 20
	var a := w.make_item("weapon", 6, "Ranger"); a["asp"] = "storm"; w.title_item(a)
	var b := w.make_item("armor", 4, "Ranger"); b.erase("asp"); w.title_item(b)
	var c := w.make_item("ring", 2, "Ranger")
	p["inv"] = [a, b, c]
	p["aspb"] = ["chain", "momentum", "storm", "guardian"]
	p["pyl"] = "conduit"; p["pyl_t"] = 22.0; p["mom"] = 4; p["mom_t"] = 3.0
	p["gear"]["ring"] = w.make_item("ring", 6, "Ranger"); p["gear"]["ring"]["asp"] = "momentum"
	w.items.append({"k": "Y", "pk": "power", "x": p["x"] + 2.0, "y": p["y"]})
	w.items.append({"k": "Y", "pk": "arcane", "x": p["x"] - 2.0, "y": p["y"] + 1.0})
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
	img.save_png("/tmp/mrpg56_%s.png" % n)
	print("saved ", n)
