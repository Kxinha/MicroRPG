extends SceneTree
# Pictures of 6.3.0 dual wield (run through tests/iso.sh): a hero with a weapon in each hand, the two
# crossing trails, the bag with the off hand weapon and the Off hand button.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v79_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(779, "Rogue", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.floor_num = 3; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["gear"]["weapon"] = w.make_item("weapon", 3, "Rogue", "Shortsword")
	p["inv"] = [w.make_item("weapon", 4, "Rogue", "Axe"), w.make_item("weapon", 2, "Warrior", "Greatsword")]
	w.equip_off("1", 0)
	for e in w.enemies:
		e["x"] = p["x"] + 1.2; e["y"] = p["y"]; e["spd"] = 0.0; e["hp"] = 99999; e["max_hp"] = 99999; break
	main.zoom = 2.2
	await _wait(0.6)
	for i in 3:
		p["cd"] = 0.0
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
		await _wait(0.05)
	await _shot("1_swing")
	main.inv_open = true; main.bag.sel = 0
	await _wait(0.4); await _shot("2_bag")
	main.bag.sel = 100 + w.Items.SLOTS.find("off")
	await _wait(0.4); await _shot("3_off_worn")
	quit()
