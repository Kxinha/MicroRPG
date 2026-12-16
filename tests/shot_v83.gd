extends SceneTree
# Pictures of 6.7.0 multihit (run through tests/iso.sh): the Strength page with Cleave and the weapon
# card in the bag saying how many foes a blow hits.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v83_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(883, "Warrior", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	var p: Dictionary = w.players["1"]
	p["lv"] = 20; p["tp"] = 40
	for s in ["phys", "phys", "cleave", "cleave", "cleave", "cleave"]: w.spend_attr("1", s)
	main.open_skills(); main.skills.tab = 0; main.skills.sub = 8
	await _wait(0.5); await _shot("1_cleave")
	main.talent_open = false
	main.inv_open = true; main.bag.sel = 100 + World.Items.SLOTS.find("weapon")
	await _wait(0.4); await _shot("2_bag")
	quit()
