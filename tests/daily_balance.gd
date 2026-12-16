extends SceneTree
# Daily fight math: a hero who levels, spends talents and shops, with an Eternal budget of EMB embers.
const Eternal := preload("res://eternal.gd")
func _ranks(budget: int) -> Dictionary:
	var r := {"root": 1}; var left := budget - 1
	var order := ["a", "b", "cL", "cR", "d", "eL", "eR", "kA", "gL", "gR", "h"]
	for sl in order:
		for b in [1, 0, 3]:
			var d := Eternal.node("%d%s" % [b, sl])
			for k in int(d["max"]):
				if left < int(d["c"]): return r
				left -= int(d["c"]); r[d["id"]] = int(r.get(d["id"], 0)) + 1
	return r
func _init() -> void:
	for emb in [0, 25, 60, 120, 250]:
		var w := World.new(); w.init_game(World.daily_seed("2026-12-11"), "DAILY"); w.daily_day = "2026-12-11"
		w.add_player("1", "B", "Warrior"); var p: Dictionary = w.players["1"]
		var fx := Eternal.bonuses_of(_ranks(emb)); w.set_eternal(p, fx, true)
		var t := 0; var line := "EMB %3d dr%2d |" % [emb, int(fx.get("dr", 0))]
		for fl in range(1, 31):
			w.floor_num = fl; w.gen_floor(); p["alive"] = true
			if w.is_safe:
				var n := 0
				while n < 3000 and w.buy_upgrade("1", [1, 2, 3][n % 3]): n += 1
			var es: Array = w.enemies.duplicate()
			if fl in [5, 9, 15, 19, 25, 29] and es.size() > 0:
				var boss: Array = es.filter(func(e): return e["k"] == "B")
				var e: Dictionary = boss[0] if not boss.is_empty() else es[0]
				var arm: int = int(p["def"]) + int(p["gear"]["armor"]["v"]) + int(p["m_def"])
				var hit: int = maxi(1, maxi(int(e["atk"]) - arm, int(e["atk"] * w.chip_damage())))
				hit = int(hit * (1.0 - fx.get("dr", 0.0) / 100.0))
				if fx.get("maxhit", 0.0) > 0.0: hit = mini(hit, int(p["max_hp"] * fx["maxhit"] / 100.0))
				var dmg: float = (int(p["atk"]) + int(p["gear"]["weapon"]["v"]) + int(p["m_atk"])) * (1.0 + fx.get("dmg", 0.0) / 100.0)
				line += " F%d die %.1f kill %d |" % [fl, float(p["max_hp"]) / maxi(1, hit), int(e["max_hp"] / dmg)]
			for e in es:
				var d2: int = p["atk"] + p["gear"]["weapon"]["v"] + p["m_atk"]
				p["m_atk_xp"] += mini(40, int(e["max_hp"] / d2) + 1)
				while p["m_atk_xp"] >= int(p["m_atk"]) * 15: p["m_atk_xp"] -= int(p["m_atk"]) * 15; p["m_atk"] += 1
				p["m_def_xp"] += 1
				while p["m_def_xp"] >= int(p["m_def"]) * 12: p["m_def_xp"] -= int(p["m_def"]) * 12; p["m_def"] += 1
				w._award_enemy_kill(p, e); w.pick_up_all("1")
				for _k in 8: t += 1; w.spend_talent("1", [1, 2, 1, 2, 3][t % 5]) # 6.4.0 a rank may cost more than the points left
				if p["inv"].size() > 15: p["inv"].clear()
		print(line)
	quit()
