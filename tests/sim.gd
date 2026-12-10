extends SceneTree
# Soak test: bots play floors 1..60 fast, catching runtime errors in AI, bosses, loot and maps.
func _init() -> void:
	var w := World.new()
	w.init_game(9001)
	var classes := ["Warrior", "Shaman", "Summoner", "Mage", "Paladin", "Ranger"]
	for i in 3: w.add_player(str(i + 1), "Bot%d" % i, classes[i])
	var bosses := {}
	var max_fl := 0
	for step in 80000:
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]
			p["hp"] = p["max_hp"]; p["alive"] = true
			if w.enemies.size() > 0:
				var e: Dictionary = w.enemies[0]
				if e["k"] == "B": bosses[e["name"]] = true
				var d := Vector2(e["x"] - p["x"], e["y"] - p["y"])
				if d.length() > 3.0 and step % 40 == 0:
					p["x"] = e["x"] - 1.0; p["y"] = e["y"]
					if not w._can_stand(p["x"], p["y"]): p["x"] = e["x"]; p["y"] = e["y"]
				w.set_input(pid, d.normalized().x, d.normalized().y, true, false, step % 50 == 0, step % 30 == 0)
			else:
				p["x"] = w.stairs.x; p["y"] = w.stairs.y
				for ru in w.runes:
					if int(ru["st"]) < 2: p["x"] = ru["x"]; p["y"] = ru["y"]
			if step % 20 == 0: w.cast_ult(pid); w.use_door(pid)
		w.tick(0.05)
		if w.floor_num > max_fl:
			max_fl = w.floor_num
			if w.floor_num % 5 == 1:
				var hp_sum := 0
				for e in w.enemies: hp_sum += int(e["max_hp"])
				var p1: Dictionary = w.players["1"]
				print("F", w.floor_num, " lv ", p1["lv"], " atk ", p1["atk"], " wpn+", p1["gear"]["weapon"]["v"], " avgEnemyHP ", hp_sum / maxi(1, w.enemies.size()), " enemyATK ", w.enemies[0]["atk"] if w.enemies.size() else 0, " def ", p1["def"] + p1["gear"]["armor"]["v"])
			var d2 := w.to_dict()
			var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(d2)))
		if w.floor_num >= 60: break
	print("reached floor ", w.floor_num, " bosses seen: ", bosses.keys())
	quit(0)
