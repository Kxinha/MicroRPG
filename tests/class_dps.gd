extends SceneTree
# Damage per second of every class against a pack of dummies, weapon and spells together. LV=30 by default.
func _init() -> void:
	var lv := int(OS.get_environment("LV")) if OS.get_environment("LV") != "" else 30
	for cls in World.CLASSES.keys():
		var w := World.new(); w.init_game(5); w.add_player("1", "A", cls)
		var rows := PackedStringArray(["####################"])
		for _y in 10: rows.append("#..................#")
		rows.append("####################")
		w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false
		w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
		w.enemies.clear(); w.items.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 10.5)
		var p: Dictionary = w.players["1"]
		p["lv"] = lv; p["atk"] = int(p["atk"]) + lv; p["max_hp"] = 9999; p["hp"] = 9999
		if not w.uses_fury(p): p["max_mp"] = float(p["max_mp"]) + lv * 2; p["mp"] = p["max_mp"]
		p["x"] = 5.5; p["y"] = 5.5
		for q in [[0.9, 0.0], [1.4, 0.8], [1.4, -0.8]]:
			w._spawn_minion("T", 5.5 + q[0], 5.5 + q[1])
			var e: Dictionary = w.enemies[-1]; e["x"] = 5.5 + q[0]; e["y"] = 5.5 + q[1]; e["hp"] = 10000000; e["max_hp"] = 10000000; e["atk"] = 0; e["spd"] = 0.0; e["ai"] = "tank"
		var t := 0.0
		while t < 60.0:
			w.set_input("1", 0.0, 0.0, true, false, false, true, Vector2(0.9, 0.0))
			for i in range(4, -1, -1): w.cast_spell("1", i)
			w.tick(0.02); t += 0.02; p["hp"] = p["max_hp"]; p["x"] = 5.5; p["y"] = 5.5
			w.floats.clear()
		var sum := 0; var one := 10000000 - int(w.enemies[0]["hp"])
		for e in w.enemies: sum += 10000000 - int(e["hp"])
		print("%-9s %s  3 enemies %6.1f dps   the first one %6.1f dps" % [cls, "FURY" if w.uses_fury(p) else "mana", sum / 60.0, one / 60.0])
	quit()
