extends SceneTree
# Pictures of 6.5.0 magic (run through tests/iso.sh): the Schools attribute, the Spellbook page, the
# action bar with school spells and staff keys while summons fight, a scroll on the floor, a Market
# scroll pedestal and the Controls page with the staff keys.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_v81_%s.png" % n)
	print("SHOT ", n)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(881, "Mage", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	var M = World.Magic
	var p: Dictionary = w.players["1"]
	p["lv"] = 20; p["tp"] = 40
	for s in ["s_fire", "s_fire", "s_fire", "s_fire", "s_holy", "mdmg"]: w.spend_attr("1", s)
	M.learn(w, p, "chain_spark"); M.learn(w, p, "raise_dead")
	w.set_spell_slot("1", 0 * 64 + M.ORDER.find("fire_bolt"))
	w.set_spell_slot("1", 1 * 64 + M.ORDER.find("chain_spark"))
	w.set_spell_slot("1", 3 * 64 + M.EMPTY)
	var st: Dictionary = w.make_item("weapon", 4, "Mage", "Staff")
	st["sps"] = ["ice_shard", "frost_ring", "ice_golem"]
	p["gear"]["weapon"] = st
	main.open_skills(); main.skills.tab = 0; main.skills._pick(7)
	await _wait(0.5); await _shot("1_schools")
	main.skills.tab = 2; main.skills.book_sel = "chain_spark"
	await _wait(0.4); await _shot("2_book")
	main.talent_open = false
	w.is_safe = false
	p["mp"] = p["max_mp"]
	M.cast(w, "1", "raise_dead", false)
	M.cast(w, "1", "ice_golem", true)
	M.cast(w, "1", "fire_bolt", false)
	M.drop_scroll(w, Vector2(p["x"] + 1.5, p["y"]), "seraph")
	await _wait(1.0); await _shot("3_bar")
	w.floor_num = 20; w.gen_floor()
	var scr: Array = w.items.filter(func(it): return it["k"] == "MK" and it.has("sp"))
	p["x"] = scr[0]["x"]; p["y"] = scr[0]["y"]; p["gold"] = 99999
	await _wait(1.0); await _shot("4_market")
	main.screen = "CONTROLS"
	await _wait(0.4); await _shot("5_controls")
	quit()
