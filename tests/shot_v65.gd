extends SceneTree
## Screen of the Run Goals in a sanctuary: /tmp/mrpg65_goals.png (run through tests/iso.sh)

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
		[14, _goals],
		[20, func(): _save("goals")],
		[22, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(6565, "Ranger", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 40; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 38; p["kills"] = 1234; p["boss_kills"] = 6
	w.stat_add(p, "gems", 3)
	w.floats.clear()
	w.refresh_visibility()
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func _goals() -> void:
	var g = main.goals
	g.total = 4
	g.cur = main.Goals.roll(main.world.map_seed, 1)
	g.cur["ids"] = ["kills", "boss", "gems"]
	g.cur["need"] = [520, 3, 4]
	g.cur["done"] = [true, true, false]

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg65_%s.png" % n)
	print("saved ", n)
