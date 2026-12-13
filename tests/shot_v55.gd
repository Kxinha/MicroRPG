extends SceneTree
## Screens of the small bag, its pages, the Auto switch, the shop with the Bag card and minion life bars: /tmp/mrpg55_*.png
##   XDG_DATA_HOME=/tmp/mrpg-data MICRORPG_NO_WELCOME=1 xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v55.gd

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
		[18, func(): main.open_bag(); main.bag.sel = 2],
		[22, func(): _save("bag")],
		[24, func(): main.bag._page(1)],
		[28, func(): _save("bag_page2")],
		[30, func(): main.bag.act("aeq")],
		[34, func(): _save("bag_manual")],
		[36, func(): main.inv_open = false; _sanctuary()],
		[42, func(): _save("shop")],
		[44, func(): _small()],
		[50, func(): _save("small_bag")],
		[52, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Summoner", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 34; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 26; p["gold"] = 9200; p["bag"] = 30
	for k in 23: p["inv"].append(w.make_item(Items.SLOTS[k % Items.SLOTS.size()], k % 7, "Summoner"))
	p["inv"].append(w.make_item("weapon", 5, "Warrior", "Greatsword"))
	p["inv"][0]["lk"] = true
	for k in 4: p["mp"] = 999; w._class_skill("1", p)
	w.totems[0]["hp"] = int(w.totems[0]["mhp"] * 0.25)
	w.totems[1]["hp"] = int(w.totems[1]["mhp"] * 0.6)
	w.explored.fill(1); w.floats.clear()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _sanctuary() -> void:
	var w: World = main.world
	w.mode = "ENDLESS"
	w.floor_num = 100; w.gen_floor()
	w.explored.fill(1)

func _small() -> void:
	var w: World = main.world
	var p: Dictionary = w.players["1"]
	p["bag"] = 10; p["inv"] = p["inv"].slice(0, 7)
	main.open_bag(); main.bag.sel = 0

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg55_%s.png" % n)
	print("saved ", n)
