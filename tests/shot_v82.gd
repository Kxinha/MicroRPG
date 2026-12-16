extends SceneTree
# Pictures of 6.6.0 damage types (run through tests/iso.sh): a monster under the cursor with its type,
# the hero's marks (bleeding, burning, armor broken, dazed, withered), the TAB panel with the resists
# and a body armor's resistance in the bag.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v82_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(882, "Paladin", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	var p: Dictionary = w.players["1"]
	p["lv"] = 20; p["max_hp"] = 400; p["hp"] = 300; p["at"] = {"rmag": 4, "rphys": 2}
	var robe: Dictionary = w.make_item("armor", 5, "Paladin", "Robe"); robe["rs"] = "m"
	var helm: Dictionary = w.make_item("head", 4, "Paladin", "Helm"); helm["rs"] = "b"
	p["gear"]["armor"] = robe; p["gear"]["head"] = helm
	w.enemies.clear()
	w._spawn_enemy(Vector2i(int(p["x"]), int(p["y"])), false, "X")
	var e: Dictionary = w.enemies[-1]
	e["x"] = p["x"] + 1.2; e["y"] = p["y"]; e["spd"] = 0.0; e["atk"] = 0; e["state"] = "PATROL"
	var vs: Vector2 = main.get_viewport_rect().size
	Input.warp_mouse(vs * 0.5 + Vector2(1.2 * 32.0 * main.zoom, 0))
	for t in ["slash", "fire", "pierce", "blunt", "necro"]:
		p["invuln"] = 0.0; w._pierce = true; w._dmg_type = t; w._dmg_odds = 1.0
		w._damage_player(p, 30, "Test")
	p["invuln"] = 99.0
	await _wait(0.8); await _shot("1_marks")
	main.force_tab = true
	await _wait(0.4); await _shot("2_tab")
	main.force_tab = false
	main.inv_open = true; main.bag.sel = 100 + World.Items.SLOTS.find("armor")
	await _wait(0.4); await _shot("3_bag")
	quit()
