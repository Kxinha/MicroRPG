extends SceneTree
## Screens of the forge Sets tab and an affixed boss: /tmp/mrpg61_*.png (run through tests/iso.sh)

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
		[16, func(): main.open_bag(); main.bag.sel = 0; main.bag.set_tab = true; main.bag.set_sel = 1],
		[22, func(): _save("sets")],
		[24, func(): main.bag.set_tab = false; main.inv_open = false],
		[26, _boss],
		[32, func(): _save("boss")],
		[34, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(4242, "Ranger", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 44; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 30; p["gold"] = 92000; p["bag"] = 20
	var a := w.make_item("armor", 5, "Ranger"); a.erase("set"); a.erase("asp"); w.title_item(a)
	p["inv"] = [a]
	p["setb"] = ["herald", "king", "frost"]
	for sk in ["ring", "head"]:
		var g := w.make_item(sk, 4, "Ranger"); g["set"] = "king"; g.erase("asp"); w.title_item(g); p["gear"][sk] = g
	w.explored.fill(1); w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _boss() -> void:
	var w: World = main.world
	w.floor_num = 105; w.gen_floor()
	var p: Dictionary = w.players["1"]
	for e in w.enemies:
		if e["k"] == "B":
			p["x"] = e["x"] - 2.0; p["y"] = e["y"]
			e["hp"] = int(e["max_hp"] * 0.7)
	w.explored.fill(1); w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg61_%s.png" % n)
	print("saved ", n)
