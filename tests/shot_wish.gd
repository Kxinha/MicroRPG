extends SceneTree
# Pictures of the 5.21.0 dark wishes (run through tests/iso.sh): the sanctuary with the card, the red
# flood when one binds, the row of icons, the party vote panel, a Deathbound boss.
var main: Node2D
const Curses := preload("res://curses.gd")
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wish(k: String) -> Dictionary:
	for it in main.world.items:
		if it["k"] == "K" and str(it.get("ck", "")) == k: return it
	return {}

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_wish_%s.png" % n)
	print("SHOT ", n, " ", Time.get_ticks_msec())

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(777, "Paladin", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.hell_wish = 2
	w.floor_num = 40; w.gen_floor()
	var it := _wish("deathwish")
	w.players["1"]["x"] = float(it["x"]) + 0.6; w.players["1"]["y"] = float(it["y"]) - 0.3
	await _wait(3.5); await _shot("1_card")
	main.net.send_inv("door")
	await _wait(0.25); await _shot("2_red")
	await _wait(1.0); await _shot("3_banner")
	await _wait(3.0); await _shot("4_icons")
	w.add_player("2", "Ana", "Mage")
	var it2 := _wish("lifeless")
	w.players["1"]["x"] = float(it2["x"]) - 0.6; w.players["1"]["y"] = float(it2["y"])
	w.players["2"]["x"] = float(it2["x"]) - 1.0; w.players["2"]["y"] = float(it2["y"]) - 0.4
	w.use_door("2")
	print("SHOT vote open: ", not w.curse_vote.is_empty())
	await _wait(0.6); await _shot("5_vote")
	main.net.send_inv("vote", 1)
	await _wait(0.4); await _shot("6_bound2")
	await _wait(3.0)
	w.floor_num = 41; w.gen_floor()
	var b: Array = w.enemies.filter(func(e): return e["k"] == "B")
	if not b.is_empty():
		w.players["1"]["x"] = float(b[0]["x"]) - 2.5; w.players["1"]["y"] = float(b[0]["y"])
	for e in w.enemies: e["zz"] = true
	w.dbg_god["1"] = true
	await _wait(4.0); await _shot("7_boss")
	quit()
