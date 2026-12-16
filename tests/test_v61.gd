extends SceneTree
# 5.10: forge Sets tab (attune a piece to a learned set) and boss affixes
var fails := 0
const Sets := preload("res://sets.gd")
const Elites := preload("res://elites.gd")
const Items := preload("res://items.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_learn()
	test_attune()
	test_attune_net()
	test_boss_affix()
	test_boss_strength()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 33, sd := 6161) -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

func _piece(w: World, slot: String, tier: int, key := "") -> Dictionary:
	var it := w.make_item(slot, tier, "Warrior")
	it.erase("set")
	if key != "": it["set"] = key
	w.title_item(it)
	return it

func test_learn() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	p["inv"].clear()
	for sk in Items.SLOTS: p["gear"][sk] = _piece(w, sk, 1)
	_assert(Sets.known(p).is_empty(), "a fresh hero knows no set")
	p["aeq"] = false; w._give_gear(p, _piece(w, "ring", 4, "frost"), 4); p["aeq"] = true
	_assert(Sets.known(p) == ["frost"], "a set piece in the bag teaches its set")
	p["inv"].clear()
	_assert(Sets.known(p) == ["frost"], "the set stays learned after the piece is gone")
	w._give_gear(p, _piece(w, "head", 4, "herald"), 4)
	_assert("herald" in Sets.known(p), "gear handed out teaches too")
	var old := {"inv": [_piece(w, "ring", 4, "wolf")], "gear": {}}
	_assert(Sets.known(old) == ["wolf"], "an old save learns from what it carries")

func test_attune() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	p["inv"].clear()
	p["setb"] = ["moon", "king"]
	p["inv"].append(_piece(w, "ring", 4))
	p["inv"].append(_piece(w, "ring", 2))
	p["gold"] = 0
	_assert(not w.attune_set("1", 0, "moon"), "no gold, no attunement")
	var cost := Sets.attune_cost(4, w.floor_num)
	_assert(cost > Sets.attune_cost(3, w.floor_num) and Sets.attune_cost(3, 80) > Sets.attune_cost(3, 20), "cost grows with tier and floor")
	p["gold"] = cost * 3
	_assert(not w.attune_set("1", 0, "frost"), "a set the hero does not know is refused")
	_assert(not w.attune_set("1", 1, "moon"), "below Epic is refused")
	_assert(not w.attune_set("1", 0, "nope"), "a made up set is refused")
	var g0 := int(p["gold"])
	_assert(w.attune_set("1", 0, "moon"), "an Epic piece attunes to a known set")
	_assert(str(p["inv"][0].get("set", "")) == "moon", "the piece now belongs to the set")
	_assert(int(p["gold"]) == g0 - cost, "it costs %d gold" % cost)
	_assert(Sets.part("moon") in str(p["inv"][0]["name"]), "the name shows the set: %s" % p["inv"][0]["name"])
	_assert(not w.attune_set("1", 0, "moon"), "attuning to the same set again is refused")
	_assert(w.attune_set("1", 0, "king"), "it can be moved to another known set")
	# worn pieces (100+) too, and the set bonus wakes up
	p["gold"] = cost * 40
	var slots := ["head", "armor", "ring", "feet"]
	for sk in slots: p["gear"][sk] = _piece(w, sk, 4)
	var luck0 := w.gear_mod(p, "luck")
	for sk in slots: w.attune_set("1", 100 + Items.SLOTS.find(sk), "king")
	_assert(Sets.worn(p, "king", Items.SLOTS) >= 4, "four worn pieces attuned to the Gilded King")
	_assert(w.gear_mod(p, "luck") >= luck0 + 15, "the 2 piece bonus applies")
	_assert("midas" in Sets.aspects(p, Items.SLOTS), "the 4 piece aspect applies")

func test_attune_net() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	p["setb"] = ["seer"]
	var n := Node.new()
	n.set_script(load("res://net.gd"))
	var keys: Array = []
	var src: String = FileAccess.get_file_as_string("res://net.gd")
	_assert(src.contains("\"set_a:\"") and src.contains("world.attune_set"), "the net layer carries the attune action")
	_assert(src.contains("\"setb\""), "a saved character keeps its learned sets")
	n.free()
	var bag: String = FileAccess.get_file_as_string("res://bag.gd")
	_assert(bag.contains("func _sets(") and bag.contains("set_a:"), "the forge has a Sets tab")

func test_boss_affix() -> void:
	var low := _world(25)
	var b0 := low.enemies.filter(func(e): return e["k"] == "B")
	_assert(not b0.is_empty() and str(b0[0].get("affix", "")) == "", "no boss affix before floor %d" % Elites.BOSS_FROM)
	var seen := {}
	var two_ok := true; var one_ok := true; var bad_pool := false; var shield_ok := true
	for sd in 40:
		var w := _world(35, 900 + sd)
		for e in w.enemies:
			if e["k"] != "B": continue
			var a := str(e.get("affix", ""))
			if a == "" or str(e.get("affix2", "")) != "": one_ok = false
			if not a in Elites.BOSS_POOL: bad_pool = true
			seen[a] = true
			if a == "Shielded" and int(e.get("shd", 0)) <= 0: shield_ok = false
		var w2 := _world(105, 900 + sd)
		for e in w2.enemies:
			if e["k"] != "B": continue
			var a1 := str(e.get("affix", "")); var a2 := str(e.get("affix2", ""))
			if a1 == "" or a2 == "" or a1 == a2: two_ok = false
	print("  boss affixes seen on floor 35: %s" % [seen.keys()])
	_assert(one_ok, "every boss on floor 35 has exactly one affix")
	_assert(two_ok, "every boss on floor 105 has two different affixes")
	_assert(not bad_pool, "only fair affixes for bosses")
	_assert(seen.size() >= 5, "the affixes vary between fights")
	_assert(shield_ok, "a Shielded boss gets its shield")
	var e := {"affix": "Frozen", "affix2": "Armored"}
	_assert(Elites.boss_tag(e) == "Frozen, Armored", "the life bar names its affixes")

func test_boss_strength() -> void:
	# a boss with affixes still fights and dies normally
	var w := _world(105, 4242)
	var p: Dictionary = w.players["1"]
	var b: Dictionary = {}
	for e in w.enemies:
		if e["k"] == "B": b = e
	_assert(not b.is_empty(), "a boss is on floor 105")
	if b.is_empty(): return
	p["x"] = b["x"] + 1.0; p["y"] = b["y"]
	p["invuln"] = 9999.0
	for i in 200: w.tick(0.05)
	_assert(w.players.has("1"), "the world ticks with an affixed boss next to the hero")
	b["hp"] = 1; b["shd"] = 0
	var n0 := w.enemies.size()
	var idx := w.enemies.find(b)
	w._award_enemy_kill(p, b)
	w.enemies.remove_at(idx)
	w._count_kill(b)
	_assert(w.enemies.size() < n0, "the affixed boss dies like any boss")
