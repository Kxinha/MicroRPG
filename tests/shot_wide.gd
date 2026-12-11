extends SceneTree
# Renders the menus, the multiplayer saves, the hero list and a floor at a given window size
# (SHOT_W x SHOT_H, default 1920x1080) to check that wide screens are filled. Run under
# xvfb-run -s "-screen 0 1920x1080x24" with XDG_DATA_HOME on a throwaway folder.
var main: Node2D
var frame := 0
var W := int(OS.get_environment("SHOT_W")) if OS.get_environment("SHOT_W") != "" else 1920
var H := int(OS.get_environment("SHOT_H")) if OS.get_environment("SHOT_H") != "" else 1080
func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)

func _process(_dt: float) -> bool:
	frame += 1
	if main: main.queue_redraw()
	match frame:
		3: root.size = Vector2i(W, H); main.et.file = "user://eternal_shot.json"; main.screen = "MENU"
		10: _save("menu"); _fake_mp_save(); main.pending_mode = "HOST"; main._read_mp_metas(); main.screen = "MPSLOTS"
		16: _save("mpslots"); main.join_ip = "10.147.17.5"; main.net.offers_in = false; main.screen = "HEROES"
		20:
			_save("connecting")
			main.net.offers = [{"hid": "a", "name": "Ana", "cls": "Mage", "lv": 23, "fl": 31, "gold": 18450}, {"hid": "b", "name": "Ana", "cls": "Rogue", "lv": 4, "fl": 6, "gold": 210}]
			main.net.offers_in = true
		24: _save("heroes"); main.screen = "CLASS"; main.pending_mode = "JOIN"
		28:
			_save("class")
			main.net.start_solo(4242, "Ranger", 3, "ENDLESS")
			main.screen = "PLAY"
			var w: World = main.world
			w.floor_num = 12; w.gen_floor()
			var p: Dictionary = w.players["1"]
			p["x"] = w.spawn_pt.x + 0.5; p["y"] = w.spawn_pt.y + 0.5
			w.tick(0.05)
		40: _save("play"); main.pause_open = true
		44:
			_save("pause"); main.pause_open = false
			print("viewport %s window %s" % [str(main.get_viewport_rect().size), str(root.size)])
			SaveMgr.delete_slot(3); SaveMgr.delete_mp(1)
			DirAccess.remove_absolute(ProjectSettings.globalize_path("user://eternal_shot.json"))
			quit()
	return false

func _fake_mp_save() -> void:
	var w := World.new()
	w.init_game(99, "HARD")
	w.floor_num = 27; w.gen_floor()
	w.add_player("1", "Gabi", "Paladin")
	w.players["1"]["lv"] = 31; w.players["1"]["gold"] = 52000
	var roster := {}
	var i := 0
	for f in [["Ana", "Mage", 23], ["Bia", "Cleric", 19], ["Caio", "Warrior", 30], ["Duda", "Ranger", 12]]:
		i += 1
		var tw := World.new(); tw.init_game(1, "HARD"); tw.add_player("x", f[0], f[1])
		var p: Dictionary = tw.players["x"]; p["lv"] = f[2]
		roster["h%d" % i] = {"owner": "pc%d" % i, "name": f[0], "fl": 27, "p": p}
	SaveMgr.save_mp(1, w, "1", roster)

func _save(n: String) -> void:
	root.get_viewport().get_texture().get_image().save_png("/tmp/mrpg_wide_%s_%dx%d.png" % [n, W, H])
