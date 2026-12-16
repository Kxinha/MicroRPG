extends SceneTree
# Pictures of 6.2.0 (run through tests/iso.sh): the stamina bar over dash and potion, a gift on the
# floor, the bag with Drop and the Drop gold box.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v78_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(778, "Warrior", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.floor_num = 10; w.gen_floor(); w.enemies.clear()
	var p: Dictionary = w.players["1"]
	p["gold"] = 12500
	p["x"] = w.sanct_cx() + 0.5; p["y"] = int(w.h / 2) + 2.5
	p["inv"].append({"slot": "ring", "name": "Band of Friends", "r": "Epic", "v": 6, "mods": {}})
	p["inv"].append({"slot": "neck", "name": "Shared Charm", "r": "Rare", "v": 4, "mods": {}})
	w.Loot.gift_gear(w, "1", 0)
	w.Loot.gift_gold(w, "1", 1200)
	p["sta"] = 45.0; p["sta_t"] = 5.0
	p["x"] -= 2.0; p["y"] -= 1.0; main.zoom = 2.0
	await _wait(0.8); await _shot("1_gift_bar")
	main.inv_open = true; main.bag.sel = 0
	await _wait(0.4); await _shot("2_bag_drop")
	main.bag.gold_open = true; main.bag.gold_amt = "2500"
	await _wait(0.4); await _shot("3_gold_box")
	quit()
