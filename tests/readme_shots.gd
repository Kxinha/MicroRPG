extends SceneTree
## Screenshots for README.md and docs/ (docs/screenshots/*.png). Never opens a
## window on the desktop and never touches real saves:
##   XDG_DATA_HOME=/tmp/mrpg-data xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/readme_shots.gd

const OUT := "res://docs/screenshots/"
var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 836))], # no hover highlight
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[12, func(): _save("menu")],
		[14, func(): main.screen = "CLASS"],
		[20, func(): _save("class")],
		[22, _setup_run],
		[32, func(): _save("play")],
		[34, func(): main.inv_open = true],
		[40, func(): _save("inventory")],
		[42, func(): main.inv_open = false; main.cat.sel = Vector2i(4, 0); main.cat.open("PLAY")],
		[44, func(): _save("catalog")],
		[45, func(): main.cat.page = 1],
		[46, func(): _save("rarity"); main.screen = "PLAY"; main.net.paused = true; main.map_open = true],
		[48, func(): _save("map")],
		[50, func(): main.map_open = false; main.talent_open = true],
		[56, func(): _save("talents")],
		[58, _setup_update],
		[64, func(): _save("update")],
		[66, func(): main.upd.state = Updater.State.DOWNLOADING; main.upd.done_bytes = 41000; main.upd.total_bytes = 64000; main.upd.from_name = "raw.githubusercontent.com"],
		[72, func(): _save("update-downloading")],
		[74, func(): SaveMgr.delete_slot(3); quit()],
	]

func _setup_run() -> void:
	main.net.start_solo(90210, "Paladin", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 14; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 23; p["gold"] = 4820
	w.floor_num = 60
	for k in 9: w._roll_gear_drop(p, "ancient")
	w.floor_num = 14
	# two friends, like a co-op run
	w.add_player("2", "Ana", "Cleric"); w.add_player("3", "Rui", "Ranger")
	for pid in ["2", "3"]:
		var q: Dictionary = w.players[pid]
		q["x"] = float(p["x"]) + (1.2 if pid == "2" else -1.1); q["y"] = float(p["y"]) + 0.8
		q["lv"] = 21
	var base := Vector2i(int(p["x"]), int(p["y"]))
	w._spawn_enemy(base + Vector2i(2, -2), true)
	w._spawn_enemy(base + Vector2i(3, 1), false)
	w._spawn_enemy(base + Vector2i(-3, 2), false)
	w._spawn_treasure_goblin(base + Vector2i(-2, -2))
	for e in w.enemies: e["state"] = "CHASE"
	w.explored.fill(1)
	w.floats.clear()
	w.log_line = "Ana: Need Heal!"
	main._banner_floor = w.floor_num
	main._banner_start = -100.0
	for id in ["Sword:0", "Sword:1", "Sword:2", "Axe:0", "Axe:1", "Spear:0", "Dagger:1", "Hammer:0", "Hammer:2", "Bow:0", "Bow:1", "Staff:0", "Staff:3", "armor:0", "armor:1", "armor:2", "ring:0", "ring:1", "Sword:4"]: main.cat.found[id] = 3 + randi() % 9
	main.cat._run = "%d/1" % w.map_seed
	main.net.paused = true

func _setup_update() -> void:
	main.talent_open = false
	main.net.stop_session()
	main.screen = "MENU"
	var u: Updater = main.upd
	u.state = Updater.State.NEEDED
	u.kind = "pack"
	u.manifest = {"version": "4.1.1", "min_build": 1, "notes": [
		"Shorter boss intro on deep floors.",
		"Door key works on AZERTY keyboards.",
		"Treasure Goblin drops show their rarity color."],
		"pack": {"file": "MicroRPG-4.1.1.zip", "sha256": "0".repeat(64), "size": 64121},
		"release": {"version": "4.1.0", "assets": {}}}

func _process(_dt: float) -> bool:
	frame += 1
	if main: main.queue_redraw()
	for s in steps:
		if s[0] == frame: s[1].call()
	return false

func _save(name: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png(ProjectSettings.globalize_path(OUT + name + ".png"))
	print("saved ", name, " ", img.get_size())
