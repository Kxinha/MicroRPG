extends SceneTree
# 5.11: the Gambler idol in sanctuaries and achievements for the newer systems
var fails := 0
const Gamble := preload("res://gamble.gd")
const Ach := preload("res://achievements.gd")
const Sets := preload("res://sets.gd")
const Items := preload("res://items.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_place()
	test_wager()
	test_sets()
	test_net()
	test_achievements()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 30, sd := 6262) -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

func _idol(w: World) -> Dictionary:
	for it in w.items:
		if it["k"] == "J": return it
	return {}

func _stand(w: World, it: Dictionary) -> void:
	var p: Dictionary = w.players["1"]
	p["x"] = it["x"] + 0.8; p["y"] = it["y"]

func _gear_drops(w: World) -> Array:
	return w.items.filter(func(i): return i["k"] == "G")

func test_place() -> void:
	var w := _world(30)
	var id := _idol(w)
	_assert(not id.is_empty(), "a sanctuary from floor %d has the Gambler" % Gamble.FROM)
	if not id.is_empty():
		_assert(w._tile(int(id["x"]), int(id["y"])) == ".", "the idol stands on open floor")
		_assert(Vector2(id["x"], id["y"]).distance_to(w.stairs) > 1.5, "not on the stairs")
	_assert(_idol(_world(33)).is_empty(), "no Gambler on normal floors")
	var all_ok := true
	for fl in [10, 20, 50, 100, 250]:
		if _idol(_world(fl, 100 + fl)).is_empty(): all_ok = false
	_assert(all_ok, "every sanctuary has one (floors 10 to 250)")
	# the walk-over pickup never eats it
	var p: Dictionary = w.players["1"]
	p["x"] = id["x"]; p["y"] = id["y"]
	for i in 10: w.tick(0.05)
	_assert(not _idol(w).is_empty(), "standing on the idol does not pick it up")

func test_wager() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	var id := _idol(w)
	_stand(w, id)
	p["gold"] = 0
	var c0 := Gamble.cost(w, "1")
	_assert(c0 == 150 + 30 * 30, "the first wager on floor 30 costs %d" % c0)
	w.use_door("1")
	_assert(_gear_drops(w).is_empty() and int(p["gold"]) == 0, "no gold, no piece")
	p["gold"] = 100000
	w.use_door("1")
	_assert(int(p["gold"]) == 100000 - c0, "the wager takes its price")
	var g := _gear_drops(w)
	_assert(g.size() == 1 and str(g[0].get("o", "")) == "1", "it drops one piece for this hero")
	_assert(Gamble.cost(w, "1") == int(c0 * Gamble.GROW), "the next wager costs %d%% more" % int((Gamble.GROW - 1.0) * 100))
	_assert(w.stat(p, "gamble") == 1, "the wager is counted")
	var common := 0
	for i in 40:
		p["gold"] = 1000000000
		w.gambles = {}
		w.use_door("1")
	for d in _gear_drops(w):
		if int(d["ti"]) == 0: common += 1
	_assert(common == 0, "never a Common piece")
	_assert(_gear_drops(w).size() >= 30, "every wager pays a piece (%d on the floor)" % _gear_drops(w).size())
	w.floor_num = 40; w.gen_floor()
	_assert(Gamble.count(w, "1") == 0, "a new sanctuary starts the price again")
	_assert(Gamble.cost(w, "1") > c0, "deeper sanctuaries cost more")
	# the door key away from the idol does nothing to the gold
	var g0 := int(p["gold"])
	p["x"] = 3.5; p["y"] = 3.5
	w.use_door("1")
	_assert(int(p["gold"]) == g0, "away from the idol the key does not wager")

func test_sets() -> void:
	var w := _world(50)
	var p: Dictionary = w.players["1"]
	p["setb"] = ["wolf"]
	_stand(w, _idol(w))
	var epic := 0; var wolf := 0
	for i in 400: # 6.0.0: 150 was too few, one more roll per item moved the seed into a thin streak
		p["gold"] = 1000000000; w.gambles = {}
		w.use_door("1")
	for d in _gear_drops(w):
		if int(d["ti"]) >= Sets.ATTUNE_TIER:
			epic += 1
			if str(d["it"].get("set", "")) == "wolf": wolf += 1
	print("  epic+ wagers: %d, of the known set: %d" % [epic, wolf])
	_assert(epic > 10, "wagers often pay Epic or better")
	_assert(wolf > epic * 0.2, "a known set comes back often on Epic+ wagers")

func test_net() -> void:
	var w := _world(30)
	var id := _idol(w)
	_stand(w, id)
	w.players["1"]["gold"] = 100000
	w.use_door("1")
	var w2 := World.new()
	w2.init_game(1, "ENDLESS")
	var n: Dictionary = w.to_net(true)
	w2.map_rev = int(n["rev"])
	w2.apply_net(n)
	_assert(Gamble.count(w2, "1") == 1, "a guest sees the price of the next wager")
	_assert(w2.items.any(func(i): return i["k"] == "J"), "a guest sees the idol")

func test_achievements() -> void:
	var ids := {}
	var dup := false
	for a in Ach.LIST:
		if ids.has(a[0]): dup = true
		ids[a[0]] = true
	_assert(not dup, "achievement ids are unique (%d)" % Ach.LIST.size())
	for id in ["boss2", "pact1", "heat5", "heat15", "heat27", "bounty1", "bounty25", "gamble10", "set4", "set6", "scholar"]:
		_assert(ids.has(id), "achievement %s exists" % id)
	var w := _world(33)
	var p: Dictionary = w.players["1"]
	_assert(not Ach.done("heat5", w, p) and not Ach.done("set4", w, p) and not Ach.done("gamble10", w, p), "a fresh hero has none of them")
	w.curses = {"iron": 1, "fury": 1, "horde": 1}
	_assert(not Ach.done("heat5", w, p), "three curses are not enough any more")
	w.curses = {"iron": 1, "fury": 1, "horde": 1, "sloth": 1, "ruin": 1}
	_assert(Ach.done("heat5", w, p) and not Ach.done("heat15", w, p), "five curses at once count")
	w.curse_won = 10
	_assert(Ach.done("heat15", w, p) and not Ach.done("heat27", w, p), "ten curses survived count")
	w.curse_won = 30
	_assert(Ach.done("heat27", w, p), "thirty curses survived count")
	for sk in ["head", "armor", "ring", "feet"]:
		var it := w.make_item(sk, 4, "Warrior"); it["set"] = "moon"; p["gear"][sk] = it
	_assert(Ach.done("set4", w, p) and not Ach.done("set6", w, p), "four worn pieces of a set")
	for sk in ["neck", "back"]:
		var it := w.make_item(sk, 4, "Warrior"); it["set"] = "moon"; p["gear"][sk] = it
	_assert(Ach.done("set6", w, p), "six worn pieces of a set")
	w.stat_add(p, "gamble", 10); w.stat_add(p, "bounties", 1); w.stat_add(p, "pacts", 1)
	_assert(Ach.done("gamble10", w, p) and Ach.done("bounty1", w, p) and Ach.done("pact1", w, p), "the counted ones unlock")
	p["aspb"] = World.Aspects.KEYS.slice(0, 10)
	_assert(Ach.done("scholar", w, p), "ten aspects in the book")
	# a boss with two affixes counts when it falls
	var w3 := _world(105, 4242)
	var q: Dictionary = w3.players["1"]
	var b: Dictionary = {}
	for e in w3.enemies:
		if e["k"] == "B": b = e
	if not b.is_empty():
		var idx := w3.enemies.find(b)
		w3._award_enemy_kill(q, b)
		w3.enemies.remove_at(idx)
		w3._count_kill(b)
	_assert(Ach.done("boss2", w3, q), "slaying a boss with two affixes unlocks Twice Blessed Giant")
