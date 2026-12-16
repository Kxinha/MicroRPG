extends SceneTree
# Economy model: a solo hero who fights, spends talents and shops. Prints hits to kill and hits to die by floor.
func _init() -> void:
	var cls := OS.get_environment("CLS") if OS.get_environment("CLS") != "" else "Warrior"
	var w := World.new(); w.init_game(321); w.add_player("1", "B", cls)
	var p: Dictionary = w.players["1"]
	var marks := [1, 3, 5, 8, 11, 15, 18, 21, 25, 31, 35, 41, 51, 61, 76, 101, 126, 151, 201, 251, 301, 401, 501, 751, 1001]
	var t := 0; var drops := 0
	for fl in range(1, 1002):
		w.floor_num = fl; w.gen_floor(); p["alive"] = true
		if w.is_safe:
			var n := 0
			while n < 3000:
				var order := [1, 2, 3]
				if not w.buy_upgrade("1", order[n % 3]): break
				n += 1
		var es := w.enemies.duplicate()
		if fl in marks and es.size() > 0:
			var hps: Array = es.filter(func(e): return e["affix"] == "" and e["k"] != "B" and e["k"] != "Q").map(func(e): return e["max_hp"]); hps.sort()
			var atks: Array = es.filter(func(e): return e["affix"] == "" and e["k"] != "B" and e["k"] != "Q").map(func(e): return e["atk"]); atks.sort()
			var ehp: int = hps[hps.size() / 2]; var ea: int = atks[atks.size() / 2]
			var dmg: int = p["atk"] + p["gear"]["weapon"]["v"] + p["m_atk"]
			print("   gear found so far %d, gold %d" % [drops, p["gold"]])
			var d: int = maxi(1, maxi(ea - int(p["def"]) - int(p["gear"]["armor"]["v"]) - int(p["m_def"]), int(ea * w.chip_damage())))
			print("F%d lv%d dmg%d(atk%d wpn%d m%d) | eHP%d HITS_KILL %.1f x%d | hp%d def%d eATK%d hit%d HITS_DIE %.1f | %dx%d" % [fl, p["lv"], dmg, p["atk"], p["gear"]["weapon"]["v"], p["m_atk"], ehp, float(ehp) / dmg, w.need_kills, p["max_hp"], p["def"] + p["gear"]["armor"]["v"] + p["m_def"], ea, d, float(p["max_hp"]) / d, w.w, w.h])
		var left := w.need_kills
		for e in es:
			if left <= 0 and e["k"] != "B": continue
			left -= 1
			var dmg2: int = p["atk"] + p["gear"]["weapon"]["v"] + p["m_atk"]
			p["m_atk_xp"] += mini(40, int(e["max_hp"] / dmg2) + 1)
			while p["m_atk_xp"] >= int(p["m_atk"]) * 15: p["m_atk_xp"] -= int(p["m_atk"]) * 15; p["m_atk"] += 1
			p["m_def_xp"] += 1
			while p["m_def_xp"] >= int(p["m_def"]) * 12: p["m_def_xp"] -= int(p["m_def"]) * 12; p["m_def"] += 1
			var had: int = p["inv"].size(); var gr := str(p["gear"])
			w._award_enemy_kill(p, e)
			if p["inv"].size() != had or str(p["gear"]) != gr: drops += 1
			for _k in 8: # 6.4.0 a rank may cost more than the points left
				t += 1; w.spend_talent("1", [1, 2, 1, 2, 3][t % 5])
			if p["inv"].size() > 8: w.sell_all_inv("1") if w.has_method("sell_all_inv") else p["inv"].clear()
		if OS.get_environment("MAXF") != "" and fl >= int(OS.get_environment("MAXF")): break
	quit()
