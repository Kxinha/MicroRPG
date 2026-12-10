extends SceneTree
# Renders a few game screens to PNG for visual checks (run under xvfb-run).
var main: Node2D
var frame := 0
func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)

func _process(_dt: float) -> bool:
	frame += 1
	if main: main.queue_redraw()
	if frame == 5:
		main.net.start_solo(4242, "Shaman", 3)
		main.screen = "PLAY"
		var w: World = main.world
		w.floor_num = 6; w.gen_floor()
		var p: Dictionary = w.players["1"]
		for k in 3: w._roll_gear_drop(p, true, 0.3)
		var b: Dictionary = {}
		w.floor_num = 6
		w._spawn_enemy(Vector2i(int(p["x"]), int(p["y"]) + 2), true)
		w._spawn_enemy(Vector2i(int(p["x"]) + 1, int(p["y"]) + 1), false)
		w._spawn_treasure_goblin(Vector2i(int(p["x"]) - 1, int(p["y"]) + 1))
		for e in w.enemies: e["state"] = "CHASE"
		w.enemies[-3]["hp"] = int(w.enemies[-2]["max_hp"] * 0.4)
		w.explored.fill(1); w.mutator = "Frenzy"
		main.net.paused = true
	if frame == 12: _save("/tmp/mrpg_play.png"); main.inv_open = true
	if frame == 18: _save("/tmp/mrpg_inv.png"); main.inv_open = false; main.screen = "RANK"; main.rank_cache = [{"name": "Hero", "cls": "Mage", "floor": 42, "lv": 30, "kills": 900, "bosses": 4, "asc": 0, "date": "2026-12-10"}]
	if frame == 24: _save("/tmp/mrpg_rank.png"); main.screen = "MENU"
	if frame == 30: _save("/tmp/mrpg_menu.png"); SaveMgr.delete_slot(3); quit()
	return false

func _save(path: String) -> void:
	root.get_viewport().get_texture().get_image().save_png(path)
