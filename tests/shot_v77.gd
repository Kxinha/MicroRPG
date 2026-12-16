extends SceneTree
# Pictures of the 6.1.0 Market (run through tests/iso.sh): the hall of pedestals and the card of one.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v77_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(777, "Mage", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.floor_num = 20; w.gen_floor()
	var p: Dictionary = w.players["1"]
	p["gold"] = 2500
	var peds: Array = w.items.filter(func(it): return it["k"] == "MK")
	peds[2]["by"].append("1")
	p["x"] = 8.5; p["y"] = 7.0
	await _wait(1.2); await _shot("1_hall")
	p["x"] = peds[6]["x"]; p["y"] = peds[6]["y"]
	await _wait(0.6); await _shot("2_card")
	quit()
