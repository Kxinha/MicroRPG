extends SceneTree
# Pictures of 6.4.0 attributes (run through tests/iso.sh): the T screen on Strength with ranks bought,
# on Intelligence, and the Abilities page still as it was.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v80_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(880, "Warrior", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	var p: Dictionary = w.players["1"]
	p["lv"] = 20; p["tp"] = 40
	for s in ["phys", "phys", "phys", "phys", "phys", "heavy", "heavy", "bleedx", "vit", "vit", "vit", "mdmg", "size"]: w.spend_attr("1", s)
	main.open_skills(); main.skills.tab = 0
	await _wait(0.5); await _shot("1_strength")
	main.skills._pick(6); main.skills.sub = 2
	await _wait(0.4); await _shot("2_int")
	main.skills.tab = 1
	await _wait(0.4); await _shot("3_abilities")
	quit()
