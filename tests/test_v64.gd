extends SceneTree
# 5.13: the Nemesis, an elite that felled a hero and hunts the party
var fails := 0
const Nemesis := preload("res://nemesis.gd")
const Ach := preload("res://achievements.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_birth()
	test_no_birth()
	test_return()
	test_grow()
	test_slay()
	test_solo()
	test_net_save()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 23, sd := 6464) -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	w.add_player("2", "Friend", "Cleric")
	w.floor_num = fl; w.gen_floor()
	return w

func _elite(w: World) -> Dictionary:
	for e in w.enemies:
		if e["k"] != "B" and not e.get("minion", false) and e["k"] != "Q":
			if str(e.get("affix", "")) == "": e["affix"] = "Vampiric"
			return e
	return {}

## The elite e lands the killing blow on hero 1
func _fell(w: World, e: Dictionary, pid := "1") -> void:
	var p: Dictionary = w.players[pid]
	p["x"] = e["x"] + 0.8; p["y"] = e["y"]
	p["hp"] = 1; p["invuln"] = 0.0; p["angel_t"] = 0.0
	w._damage_player(p, 999999, str(e["name"]))

func _nem_on_floor(w: World) -> Dictionary:
	for e in w.enemies:
		if int(e.get("nem", 0)) > 0: return e
	return {}

func test_birth() -> void:
	var w := _world()
	var e := _elite(w)
	var eid := int(e["id"])
	_fell(w, e)
	_assert(not w.players["1"]["alive"], "the hero is down")
	_assert(Nemesis.active(w), "the elite that did it becomes the nemesis")
	_assert(str(w.nemesis["vic"]) == "Solo" and int(w.nemesis["lv"]) == 1, "it remembers its victim, level 1")
	_assert(" the " in str(w.nemesis["nm"]), "it gets a name: %s" % w.nemesis["nm"])
	_assert(int(w.nemesis["due"]) == 23 + Nemesis.DELAY, "it comes back %d floors later" % Nemesis.DELAY)
	w.players["2"]["invuln"] = 9999.0
	w.tick(0.05)
	_assert(not w.enemies.any(func(o): return int(o["id"]) == eid), "it slips away from this floor")
	_assert(w.items.filter(func(i): return i["k"] == "G").is_empty(), "slipping away drops no loot")
	_assert(Nemesis.make_name(w, "Skeleton") == Nemesis.make_name(w, "Skeleton"), "names come from the seed")

func test_no_birth() -> void:
	var w := _world()
	var plain: Dictionary = {}
	for e in w.enemies:
		if e["k"] != "B" and str(e.get("affix", "")) == "" and int(e.get("rk", 0)) == 0 and not e.get("minion", false): plain = e; break
	if not plain.is_empty():
		_fell(w, plain)
		_assert(not Nemesis.active(w), "a plain monster does not become a nemesis")
	var w2 := _world()
	_fell(w2, _elite(w2))
	var first := str(w2.nemesis["nm"])
	w2.players["1"]["alive"] = true; w2.players["1"]["hp"] = 100
	var other: Dictionary = {}
	for e in w2.enemies:
		if e["k"] != "B" and not e.get("fled", false) and not e.get("minion", false): other = e; break
	if str(other.get("affix", "")) == "": other["affix"] = "Armored"
	_fell(w2, other)
	_assert(str(w2.nemesis["nm"]) == first, "only one nemesis at a time")
	var w3 := _world(25)
	var b: Dictionary = {}
	for e in w3.enemies:
		if e["k"] == "B": b = e
	if not b.is_empty():
		_fell(w3, b)
		_assert(not Nemesis.active(w3), "a boss never becomes a nemesis")

func test_return() -> void:
	var w := _world()
	_fell(w, _elite(w))
	var k := str(w.nemesis["k"])
	w.players["1"]["alive"] = true
	w.floor_num = 24; w.gen_floor()
	_assert(_nem_on_floor(w).is_empty(), "not back on the next floor yet")
	w.floor_num = 26; w.gen_floor()
	var n := _nem_on_floor(w)
	_assert(not n.is_empty(), "back on floor 26")
	if n.is_empty(): return
	_assert(str(n["k"]) == k and str(n["name"]) == str(w.nemesis["nm"]), "the same monster, by name")
	_assert(str(n.get("affix", "")) != "", "it keeps an affix")
	var top := 0
	for e in w.enemies:
		if int(e.get("nem", 0)) == 0 and e["k"] == k: top = maxi(top, int(e["max_hp"]))
	_assert(top == 0 or int(n["max_hp"]) > top, "stronger than others of its kind")
	w.floor_num = 27; w.gen_floor()
	_assert(not _nem_on_floor(w).is_empty(), "it keeps hunting floor after floor until slain")
	w.floor_num = 30; w.gen_floor()
	_assert(_nem_on_floor(w).is_empty(), "never in a sanctuary")
	w.floor_num = 35; w.gen_floor()
	_assert(_nem_on_floor(w).is_empty(), "never on a boss floor")

func test_grow() -> void:
	var w := _world()
	_fell(w, _elite(w))
	w.players["1"]["alive"] = true
	w.floor_num = 26; w.gen_floor()
	var n := _nem_on_floor(w)
	if n.is_empty(): _assert(false, "nemesis present to grow"); return
	var atk0 := int(n["atk"])
	n["hp"] = 5
	_fell(w, n, "2")
	_assert(int(w.nemesis["lv"]) == 2 and int(n["nem"]) == 2, "felling another hero makes it grow a level")
	_assert(int(n["hp"]) == int(n["max_hp"]) and int(n["atk"]) > atk0, "it heals and hits harder")
	_assert(str(w.nemesis["vic"]) == "Friend", "it remembers its last victim")
	for q in w.players.values(): q["alive"] = true
	w.floor_num = 27; w.gen_floor()
	var n2 := _nem_on_floor(w)
	_assert(not n2.is_empty() and int(n2["nem"]) == 2, "it comes back at level 2")

func test_slay() -> void:
	var w := _world()
	_fell(w, _elite(w))
	w.players["1"]["alive"] = true
	w.floor_num = 26; w.gen_floor()
	var n := _nem_on_floor(w)
	if n.is_empty(): _assert(false, "nemesis present to slay"); return
	n["nem"] = 3
	var p: Dictionary = w.players["1"]
	n["hp"] = 0
	var g0 := w.items.filter(func(i): return i["k"] == "G").size()
	var idx := w.enemies.find(n)
	w._award_enemy_kill(p, n)
	w.enemies.remove_at(idx)
	w._count_kill(n)
	var g1 := w.items.filter(func(i): return i["k"] == "G").size()
	_assert(not Nemesis.active(w), "slain, the nemesis is gone for good")
	_assert(g1 - g0 >= 8, "every hero gets boss loot per level (%d pieces)" % (g1 - g0))
	_assert(w.items.any(func(i): return i["k"] == "$" and int(i["v"]) >= (100 + 26 * 30) * 3), "and a pile of gold")
	_assert(Ach.done("nemesis", w, p) and Ach.done("nemesis3", w, p), "both nemesis achievements unlock")
	w.floor_num = 27; w.gen_floor()
	_assert(_nem_on_floor(w).is_empty(), "it does not come back")

func test_solo() -> void:
	var w := World.new()
	w.init_game(6565, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	w.floor_num = 23; w.gen_floor()
	var e := _elite(w)
	var p: Dictionary = w.players["1"]
	p["x"] = e["x"] + 0.8; p["y"] = e["y"]
	p["max_hp"] = 1000; p["hp"] = 1000; p["invuln"] = 0.0; p["def"] = 0
	w._damage_player(p, 50, str(e["name"]))
	_assert(not Nemesis.active(w), "a light hit on a lone hero does nothing")
	p["invuln"] = 0.0; p["hp"] = 200
	w._damage_player(p, 100, str(e["name"]))
	_assert(p["alive"] and Nemesis.active(w), "bringing a lone hero under 15% makes a nemesis")
	w.floor_num = 26; w.gen_floor()
	var n := _nem_on_floor(w)
	if n.is_empty(): _assert(false, "solo nemesis is back"); return
	p["x"] = n["x"] + 0.8; p["y"] = n["y"]
	for i in 3:
		p["invuln"] = 0.0; p["hp"] = 120
		w._damage_player(p, 30, str(n["name"]))
	_assert(int(w.nemesis["lv"]) == 2, "near deaths make it grow only once a floor")

func test_net_save() -> void:
	var w := _world()
	_fell(w, _elite(w))
	w.players["1"]["alive"] = true
	w.floor_num = 26; w.gen_floor()
	var n: Dictionary = w.to_net(true)
	var w2 := World.new()
	w2.init_game(1, "ENDLESS")
	w2.map_rev = int(n["rev"])
	w2.apply_net(n)
	_assert(Nemesis.active(w2) and not _nem_on_floor(w2).is_empty(), "a guest sees the nemesis and its ring")
	var w3 := World.new()
	w3.from_dict(w.to_dict())
	_assert(Nemesis.active(w3) and str(w3.nemesis["nm"]) == str(w.nemesis["nm"]), "the save keeps the nemesis")
	var w4 := World.new()
	w4.init_game(9, "ENDLESS")
	_assert(not Nemesis.active(w4), "a new run starts with no nemesis")
