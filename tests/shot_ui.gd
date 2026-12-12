extends SceneTree
# Renders the menus, the Eternal Talents and the victory card to PNG (run under xvfb-run,
# with XDG_DATA_HOME pointing to a throwaway folder: it writes a save and a tree file).
var main: Node2D
var frame := 0
func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)

func _process(_dt: float) -> bool:
	frame += 1
	if main: main.queue_redraw()
	match frame:
		5: main.et.file = "user://eternal_shot.json"; main.screen = "MENU"; main.et.embers = 37
		10: _save("menu"); main.hero_name = "Zé da Silva"; main.net.my_name = main.hero_name; main.screen = "MULTI"
		15: _save("multi"); main.join_ip = "26.84.120.7"; main.screen = "JOIN"
		18: _save("join"); main.pending_mode = "SOLO"; main.screen = "MODE"
		20: _save("mode"); main.screen = "OPTIONS"
		25: _save("options"); main.screen = "SLOTS"
		30:
			_save("slots")
			main.et.ranks = {"root": 1, "0a": 3, "0b": 3, "0cL": 2, "1a": 3, "1b": 1, "5a": 3, "5b": 2, "4a": 1}
			main.et.embers = 37
			main.et.open()
		36: _save("eternal"); main.et.zoom = 0.4; main.et.cam = Vector2(0, -500)
		42: _save("eternal_far"); main.et.summary = true
		48: _save("eternal_sum"); main.et.summary = false; main.et.add(1, "Archdemon Malgoroth dropped it on floor 59", "boss")
		54:
			_save("toast")
			main.net.my_ranks = main.et.ranks.duplicate()
			main.net.start_solo(777, "Paladin", 3, "TRIAL")
			main.screen = "PLAY"
			var w: World = main.world
			while w.is_hell(51) or w.is_void(51): w.map_seed += 1
			w.floor_num = 49; w.gen_floor()
			var p: Dictionary = w.players["1"]
			w.enemies.clear(); w.trial = {}; w.runes.clear()
			p["x"] = w.stairs.x; p["y"] = w.stairs.y
			w.tick(0.05)
			main.net._hand_out_embers()
		62: _save("victory"); main.victory_hidden = true; main.pause_open = true
		68: _save("pause"); main.pause_open = false; main.world.players["1"]["et"]["crown"] = 1.0
		74: _save("crown"); SaveMgr.delete_slot(3); DirAccess.remove_absolute(ProjectSettings.globalize_path("user://eternal_shot.json")); quit()
	return false

func _save(n: String) -> void:
	root.get_viewport().get_texture().get_image().save_png("/tmp/mrpg_ui_%s.png" % n)
