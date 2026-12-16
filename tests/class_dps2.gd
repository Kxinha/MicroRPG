extends SceneTree
# Damage per second of every class (5.24.0): one tough target, a pack of 3 and a spread horde of 12,
# weapon, class skill (E), spells and the ultimate together, 60 s each. LV=30 by default.
# RANKS=n puts n ranks in every ability first (Empowers stay empty).
func _run(cls: String, lv: int, layout: Array, ranks: int) -> float:
	var w := World.new(); w.init_game(5); w.add_player("1", "A", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	var p: Dictionary = w.players["1"]
	p["lv"] = lv; p["atk"] = int(p["atk"]) + lv; p["max_hp"] = 9999; p["hp"] = 9999
	if ranks > 0: p["ab"] = [ranks, ranks, ranks, ranks, ranks, ranks, ranks]
	if not w.uses_fury(p): p["max_mp"] = float(p["max_mp"]) + lv * 2; p["mp"] = p["max_mp"]
	p["x"] = 5.5; p["y"] = 6.5
	for q in layout:
		w._spawn_minion("T", 5.5 + q[0], 6.5 + q[1])
		var e: Dictionary = w.enemies[-1]; e["x"] = 5.5 + q[0]; e["y"] = 6.5 + q[1]; e["hp"] = 10000000; e["max_hp"] = 10000000; e["atk"] = 0; e["spd"] = 0.0; e["ai"] = "tank"
	var t := 0.0
	while t < 60.0:
		w.set_input("1", 0.0, 0.0, true, false, false, true, Vector2(2.5, 0.0))
		for i in range(4, -1, -1): w.cast_spell("1", i)
		w.cast_ult("1")
		w.tick(0.02); t += 0.02; p["hp"] = p["max_hp"]; p["x"] = 5.5; p["y"] = 6.5
		for e in w.enemies: e["x"] = float(e.get("x0", e["x"])); e["y"] = float(e.get("y0", e["y"])); e["x0"] = e["x"]; e["y0"] = e["y"]
		w.floats.clear()
	var sum := 0
	for e in w.enemies: sum += 10000000 - int(e["hp"])
	return sum / 60.0

func _init() -> void:
	var lv := int(OS.get_environment("LV")) if OS.get_environment("LV") != "" else 30
	var ranks := int(OS.get_environment("RANKS")) if OS.get_environment("RANKS") != "" else 0
	var one := [[1.0, 0.0]]
	var pack := [[0.9, 0.0], [1.4, 0.8], [1.4, -0.8]]
	var horde: Array = []
	for k in 12: horde.append([2.5 + cos(k * TAU / 12.0) * (1.0 + (k % 3) * 0.9), sin(k * TAU / 12.0) * (1.0 + (k % 3) * 0.9)])
	print("LV %d, ranks %d          1 target     pack of 3    horde of 12" % [lv, ranks])
	for cls in World.CLASSES.keys():
		print("%-9s %-6s %10.0f %12.0f %14.0f" % [cls, World.ROLES.get(cls, "DAMAGE"), _run(cls, lv, one, ranks), _run(cls, lv, pack, ranks), _run(cls, lv, horde, ranks)])
	quit()
