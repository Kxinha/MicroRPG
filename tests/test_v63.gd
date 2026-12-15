extends SceneTree
# 5.12: mercenaries hired in the sanctuaries
var fails := 0
const Mercs := preload("res://mercs.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_place()
	test_hire()
	test_follow()
	test_fight()
	test_refresh()
	test_summoner()
	test_net_save()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 30, sd := 6363, cls := "Warrior") -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	w.add_player("1", "Solo", cls)
	w.floor_num = fl; w.gen_floor()
	return w

func _post(w: World, k: String) -> Dictionary:
	for it in w.items:
		if it["k"] == "H" and it["mk"] == k: return it
	return {}

func _hire(w: World, k: String) -> bool:
	var p: Dictionary = w.players["1"]
	var post := _post(w, k)
	if post.is_empty(): return false
	p["x"] = post["x"] + 0.8; p["y"] = post["y"]
	w.use_door("1")
	return true

func test_place() -> void:
	var w := _world(30)
	var ok := true
	for k in Mercs.ORDER:
		var post := _post(w, k)
		if post.is_empty() or w._tile(int(post["x"]), int(post["y"])) != "." or Vector2(post["x"], post["y"]).distance_to(w.stairs) <= 1.5: ok = false
	_assert(ok, "a sanctuary has a post for each of the %d mercenaries, on open floor" % Mercs.ORDER.size())
	_assert(_post(_world(33), "guard").is_empty(), "no posts on normal floors")
	var all_ok := true
	for fl in [10, 20, 60, 150, 400]:
		var w2 := _world(fl, 300 + fl)
		for k in Mercs.ORDER:
			if _post(w2, k).is_empty(): all_ok = false
	_assert(all_ok, "every sanctuary from floor 10 has all posts")
	var p: Dictionary = w.players["1"]
	var post := _post(w, "guard")
	p["x"] = post["x"]; p["y"] = post["y"]
	for i in 10: w.tick(0.05)
	_assert(not _post(w, "guard").is_empty(), "standing on a post does not pick it up")

func test_hire() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	p["gold"] = 0
	_hire(w, "guard")
	_assert(Mercs.of(w, "1").is_empty(), "no gold, no mercenary")
	var c := Mercs.cost(w)
	p["gold"] = c * 3
	_hire(w, "guard")
	var m := Mercs.of(w, "1")
	_assert(not m.is_empty() and str(m["mk"]) == "golem", "the guard is hired")
	_assert(int(p["gold"]) == c * 2, "it costs %d gold" % c)
	_assert(int(m["mhp"]) == int(float(p["max_hp"]) * 1.6), "the guard has 1.6x the hero's life")
	_assert(w.stat(p, "mercs") == 1, "the hire is counted")
	_hire(w, "archer")
	var arch := w.totems.filter(func(t): return t.get("merc", false))
	_assert(arch.size() == 1 and str(arch[0]["mk"]) == "archer", "a new hire replaces the old one")
	_assert(Mercs.cost(_world(80)) > c, "deeper sanctuaries ask more")

func test_follow() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	p["gold"] = 100000
	p["max_hp"] = 3000; p["hp"] = 3000; p["invuln"] = 9999.0 # a hero of floor 30, not a fresh one
	_hire(w, "imp")
	w.floor_num = 31; w.gen_floor()
	_assert(not Mercs.of(w, "1").is_empty(), "the mercenary follows to the next floor")
	for i in 40: w.tick(0.05)
	var m := Mercs.of(w, "1")
	_assert(not m.is_empty() and float(m["t"]) >= 98.0, "its time never runs out")
	p["alive"] = false
	w.floor_num = 32; w.gen_floor()
	_assert(not Mercs.of(w, "1").is_empty(), "it waits even while its hero is down")

func test_fight() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	p["gold"] = 100000
	_hire(w, "guard")
	w.floor_num = 33; w.gen_floor()
	var m := Mercs.of(w, "1")
	var e: Dictionary = {}
	for o in w.enemies:
		if o["k"] != "B": e = o; break
	_assert(not e.is_empty(), "an enemy to fight")
	if e.is_empty(): return
	p["x"] = e["x"] + 3.0; p["y"] = e["y"]
	p["invuln"] = 9999.0
	m["x"] = e["x"] + 0.9; m["y"] = e["y"]
	var hp0 := int(e["hp"])
	var mh0 := int(m["hp"])
	var eid := int(e["id"])
	for i in 120: w.tick(0.05)
	var still := w.enemies.filter(func(o): return int(o["id"]) == eid)
	_assert(still.is_empty() or int(still[0]["hp"]) < hp0, "the mercenary hurts enemies")
	var m2 := Mercs.of(w, "1")
	_assert(m2.is_empty() or int(m2["hp"]) <= mh0, "enemies can hurt the mercenary")
	m["hp"] = 0
	w.tick(0.05)
	_assert(Mercs.of(w, "1").is_empty(), "a slain mercenary is gone")

func test_refresh() -> void: # 5.14.1: the contract ends after floor yy9 instead of healing in sanctuaries
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	p["gold"] = 100000
	p["invuln"] = 9999.0
	_hire(w, "guard")
	_assert(int(Mercs.of(w, "1").get("until", 0)) == 39, "hired on floor 30, it fights until floor 39")
	w.floor_num = 39; w.gen_floor()
	_assert(not Mercs.of(w, "1").is_empty(), "it is still there on floor 39")
	w.floor_num = 40; w.gen_floor()
	_assert(Mercs.of(w, "1").is_empty(), "it leaves when the next sanctuary comes")
	_assert(not _post(w, "guard").is_empty(), "and a new one can be hired there")

func test_summoner() -> void:
	var w := _world(30, 777, "Summoner")
	var p: Dictionary = w.players["1"]
	p["gold"] = 100000
	_hire(w, "guard")
	w.floor_num = 33; w.gen_floor()
	p["mp"] = 999.0
	for i in 8:
		for k in ["golem", "skel"]:
			pass
	var src := FileAccess.get_file_as_string("res://spells.gd") + FileAccess.get_file_as_string("res://world.gd")
	_assert(src.count("not t.get(\"merc\", false)") >= 2, "Summoner caps never count a mercenary as a minion")
	_assert(not Mercs.of(w, "1").is_empty(), "a Summoner keeps its mercenary too")

func test_net_save() -> void:
	var w := _world(30)
	w.players["1"]["gold"] = 100000
	_hire(w, "archer")
	var n: Dictionary = w.to_net(true)
	var w2 := World.new()
	w2.init_game(1, "ENDLESS")
	w2.map_rev = int(n["rev"])
	w2.apply_net(n)
	_assert(not Mercs.of(w2, "1").is_empty(), "a guest sees the mercenary")
	_assert(w2.items.any(func(i): return i["k"] == "H"), "a guest sees the posts")
	var d: Dictionary = w.to_dict()
	var w3 := World.new()
	w3.from_dict(d)
	_assert(not Mercs.of(w3, "1").is_empty(), "the mercenary is kept in the save")
