extends SceneTree
## Screens of the 5.0 interface, to look at by eye: /tmp/mrpg5_*.png
##   XDG_DATA_HOME=/tmp/mrpg-data xvfb-run -a -s "-screen 0 1280x900x24" \
##     godot --path . --rendering-driver opengl3 --resolution 1200x840 --script res://tests/shot_v5.gd

var main: Node2D
var frame := 0
var steps: Array = []

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	steps = [
		[4, func(): root.get_viewport().warp_mouse(Vector2(4, 4))],
		[6, func(): main.screen = "MENU"; main.upd.state = Updater.State.CURRENT],
		[10, func(): _save("menu"); main.ctl.bind("dash", KEY_SPACE); main.screen = "CONTROLS"; main.ctl.sel = 6],
		[11, func(): main.queue_redraw()],
		[12, func(): _save("controls")],
		[13, _setup_run],
		[20, func(): _save("play")],
		[22, func(): main.open_bag(); main.bag.sel = 1],
		[26, func(): _save("bag")],
		[28, func(): main.bag.sel = 100 + Items.SLOTS.find("weapon")],
		[30, func(): _save("bag_worn")],
		[32, func(): main.inv_open = false; main.open_skills(); main.skills.tab = 1],
		[36, func(): _save("abilities")],
		[38, func(): main.skills.tab = 0],
		[40, func(): _save("talents")],
		[42, func(): main.talent_open = false; _sanctuary()],
		[48, func(): _save("shop")],
		[50, func(): root.get_viewport().warp_mouse(Vector2(234, 510))],
		[54, func(): _save("tip")],
		[56, func(): main.open_bag(); main.bag.sel = 0; root.get_viewport().warp_mouse(Vector2(300, 400))],
		[60, func(): _save("bag_forge")],
		[62, func(): SaveMgr.delete_slot(3); quit()],
	]

const Items := preload("res://items.gd")

func _setup_run() -> void:
	main.net.start_solo(4242, "Cleric", 3)
	main.screen = "PLAY"
	var w: World = main.world
	w.floor_num = 34; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["name"] = "Kxinha"; p["lv"] = 26; p["gold"] = 9200; p["mp"] = 40
	p["ab"] = [3, 1, 4, 0, 0, 0, 1]
	w.floor_num = 60
	for k in 6: w._roll_gear_drop(p, "ancient")
	w.floor_num = 34
	var inv: Array = p["inv"]
	if inv.size() > 0: inv[0]["up"] = 6; inv[0]["lk"] = true
	w.add_player("2", "Ana", "Summoner"); w.add_player("3", "Rui", "Warrior")
	for pid in ["2", "3"]:
		var q: Dictionary = w.players[pid]
		q["x"] = float(p["x"]) + (1.2 if pid == "2" else -1.1); q["y"] = float(p["y"]) + 0.8; q["lv"] = 24
	w.players["3"]["hp"] = int(w.players["3"]["max_hp"] * 0.4)
	for k in 4: w.players["2"]["mp"] = 999; w._class_skill("2", w.players["2"])
	Spells_cast(w, p)
	p["haste_t"] = 4.0; p["rage_t"] = 6.0; p["ward_t"] = 2.0; p["grace_t"] = 1.0; p["sp_cd"] = [0.0, 3.2, 0.0, 0.0, 0.0]; p["skill_cd"] = 1.1
	p["ult"] = World.ULT_MAX
	var base := Vector2i(int(p["x"]), int(p["y"]))
	w._spawn_enemy(base + Vector2i(3, -2), false)
	w._spawn_enemy(base + Vector2i(-3, 2), false)
	w.explored.fill(1); w.floats.clear()
	w.log_line = "Kxinha upgraded Moon Staff to +6"
	main._banner_floor = w.floor_num; main._banner_start = -100.0
	main.net.paused = true

func Spells_cast(w: World, p: Dictionary) -> void:
	var S := preload("res://spells.gd")
	for i in 3: S._effect(w, "1", i)

func _sanctuary() -> void:
	var w: World = main.world
	w.floor_num = 40; w.gen_floor()
	w.explored.fill(1)

func _save(n: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png("/tmp/mrpg5_%s.png" % n)
	print("saved ", n, " ", img.get_size())

func _process(_d: float) -> bool:
	frame += 1
	for s in steps:
		if s[0] == frame: s[1].call()
	return false
