extends SceneTree
# 6.7.0 Multihit: a basic melee blow lands on the nearest 3 enemies only, one more per 2 ranks of the
# Strength sub skill Cleave. Class abilities, ultimates, spells and burning ground keep no limit.
const Attrs := preload("res://attrs.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_limit()
	test_cleave()
	test_kills()
	test_off_hand()
	test_ultimate()
	test_words()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _arena(cls := "Warrior") -> World:
	var w := World.new(); w.init_game(8383, "ENDLESS")
	w.add_player("1", "H", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	var p: Dictionary = w.players["1"]
	p["x"] = 4.5; p["y"] = 6.5; p["fx"] = 1.0; p["fy"] = 0.0; p["max_hp"] = 100000; p["hp"] = 100000
	return w

## n enemies packed in front of the hero, the first one nearest
func _pack(w: World, n: int, hp := 1000000) -> Array:
	var out: Array = []
	for i in n:
		w._spawn_enemy(Vector2i(5, 6), false, "S")
		var e: Dictionary = w.enemies[-1]
		e["x"] = 5.0 + i * 0.12; e["y"] = 6.5 + (0.15 if i % 2 == 0 else -0.15)
		e["max_hp"] = hp; e["hp"] = hp; e["spd"] = 0.0; e["def"] = 0; e["atk"] = 0
		out.append(e)
	return out

func _hurt(foes: Array) -> Array:
	var out: Array = []
	for i in foes.size():
		if int(foes[i]["hp"]) < int(foes[i]["max_hp"]): out.append(i)
	return out

func _blow(w: World, n := 0) -> int:
	return w._melee_blow(w.players["1"], "1", "Sword", World.WEAPONS["Sword"], 50.0, false, n)

func test_limit() -> void:
	var w := _arena()
	var foes := _pack(w, 8)
	_assert(Attrs.blow_targets(w.players["1"]) == 3, "a hero with no Cleave hits 3")
	var landed := _blow(w)
	var hurt := _hurt(foes)
	_assert(landed == 3 and hurt.size() == 3, "8 in the swing, 3 take the blow (%d landed, %d hurt)" % [landed, hurt.size()])
	_assert(hurt == [0, 1, 2], "the nearest 3 are the ones hit (%s)" % str(hurt))
	var w2 := _arena()
	var two := _pack(w2, 2)
	_assert(_blow(w2) == 2 and _hurt(two).size() == 2, "fewer than the limit: all of them are hit")

func test_cleave() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["at"] = {"cleave": 1}
	_assert(Attrs.blow_targets(p) == 3, "Cleave rank 1 is half a target: still 3")
	p["at"] = {"cleave": 2}
	_assert(Attrs.blow_targets(p) == 4, "Cleave rank 2: 4 targets")
	var foes := _pack(w, 12)
	_assert(_blow(w) == 4 and _hurt(foes).size() == 4, "rank 2 lands on 4 of 12")
	p["at"] = {"cleave": 10}
	_assert(Attrs.blow_targets(p) == 8, "Cleave rank 10: 8 targets")
	for e in foes: e["hp"] = e["max_hp"]
	_assert(_blow(w) == 8 and _hurt(foes).size() == 8, "rank 10 lands on 8 of 12")
	p["tp"] = 3
	_assert(not w.spend_attr("1", "cleave") and Attrs.rank(p, "cleave") == 10, "rank 10 is the cap of Cleave too")
	var q := _arena()
	q.players["1"]["tp"] = 2
	_assert(q.spend_attr("1", "cleave") and q.spend_attr("1", "cleave") and Attrs.blow_targets(q.players["1"]) == 4, "two points buy a fourth target")
	_assert(Attrs.from_code(Attrs.code("cleave")) == "cleave", "Cleave goes over the net")

func test_kills() -> void:
	var w := _arena()
	var foes := _pack(w, 6, 1)
	var before := w.enemies.size()
	var landed := _blow(w)
	_assert(landed == 3, "3 blows land even when each one kills (%d)" % landed)
	_assert(w.enemies.size() == before - 3, "3 die, %d were left of %d" % [w.enemies.size(), before])
	var alive := 0
	for e in foes: if w.enemies.any(func(x): return is_same(x, e)): alive += 1
	_assert(alive == 3, "the 3 farther ones are untouched")

func test_off_hand() -> void:
	var w := _arena()
	var foes := _pack(w, 8)
	var landed := _blow(w, 1)
	_assert(landed == 3 and _hurt(foes).size() == 3, "the off hand blow has the same limit")

func test_ultimate() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var foes := _pack(w, 8, 5000)
	w.clear_awarded = true
	p["ult"] = 100
	_assert(w.cast_ult("1"), "Warrior ultimate fires")
	for i in 60:
		p["invuln"] = 1.0
		w.tick(0.05)
	_assert(_hurt(foes).size() > 3, "the ultimate has no limit: %d of 8 hurt" % _hurt(foes).size())
	var m := _arena("Mage")
	var mf := _pack(m, 8, 5000)
	m.players["1"]["mp"] = 9999.0; m.players["1"]["max_mp"] = 9999; m.players["1"]["lv"] = 30
	_assert(m.cast_spell("1", 0), "Frost Nova is cast")
	for i in 40:
		m.players["1"]["invuln"] = 1.0
		m.tick(0.05)
	_assert(_hurt(mf).size() > 3, "class spells have no limit: %d of 8 hurt" % _hurt(mf).size())

func test_words() -> void:
	_assert(Attrs.find("cleave")[0] == 0, "Cleave is a Strength sub skill")
	_assert(Attrs.words("cleave", 2) == "+1 enemies per melee blow, whole ones count (base 3)", Attrs.words("cleave", 2))
