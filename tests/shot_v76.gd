extends SceneTree
# Pictures of 6.0.0 Arsenal (run through tests/iso.sh): a halberd and plate in the bag of a Mage,
# and the hero holding the new weapons.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v76_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(776, "Mage", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.floor_num = 30; w.gen_floor()
	w.enemies.clear(); w.dbg_god["1"] = true
	var p: Dictionary = w.players["1"]
	p["inv"] = [w.make_item("weapon", 4, "Warrior", "Halberd"), w.make_item("armor", 3, "Warrior", "armor"), w.make_item("weapon", 5, "Rogue", "Knuckles")]
	p["gear"]["weapon"] = w.make_item("weapon", 4, "Warrior", "Maul")
	p["gear"]["armor"] = w.make_item("armor", 3, "Warrior", "armor")
	await _wait(1.0); await _shot("1_hero")
	main.open_bag(); main.bag.sel = 0
	await _wait(0.5); await _shot("2_bag_halberd")
	main.bag.sel = 1
	await _wait(0.3); await _shot("3_bag_plate")
	main.bag.sel = 2
	await _wait(0.3); await _shot("4_bag_knuckles")
	quit()
