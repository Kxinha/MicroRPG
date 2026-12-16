extends SceneTree
# 6.1.0 the Market: a hall of 20 pedestals west of every sanctuary from floor 10, four themed rows,
# floor quality, prices that move up to 30%, and every hero buys their own copy once.
const Items := preload("res://items.gd")
const Market := preload("res://market.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_hall()
	test_rows()
	test_prices()
	test_buy()
	test_way_through()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl: int, n := 1) -> World:
	var w := World.new(); w.init_game(7777, "ENDLESS")
	for i in n: w.add_player(str(i + 1), "H%d" % (i + 1), ["Warrior", "Mage"][i % 2])
	w.floor_num = fl; w.gen_floor()
	return w

func _peds(w: World) -> Array:
	return w.items.filter(func(it): return it["k"] == "MK")

func test_hall() -> void:
	var w := _world(10)
	_assert(w.is_safe and _peds(w).size() == 20 and w.mkt_w == Market.WIDTH, "the sanctuary of floor 10 has a market of 20 pedestals")
	_assert(_peds(_world(20)).size() == 20 and _peds(_world(9)).is_empty() and _peds(_world(11)).is_empty(), "every sanctuary has one, other floors none")
	var inside := true
	for it in w.items:
		if it["k"] in ["J", "H", "K", "PT"] and float(it["x"]) < w.mkt_w: inside = false
	_assert(inside, "the Gambler, mercenaries, sigils and the perch stay in the sanctuary room")
	_assert(w._tile(w.sanct_cx(), int(w.h / 2)) == "M", "the shop is in the middle of the sanctuary room")
	var on_floor := true
	for it in _peds(w):
		if w._tile(int(it["x"]), int(it["y"])) != ".": on_floor = false
	_assert(on_floor, "every pedestal stands on the floor of the hall")

func test_rows() -> void:
	var ok := true; var common := 0; var dup := false
	for s in 12:
		var w := World.new(); w.init_game(100 + s, "ENDLESS"); w.add_player("1", "H", "Warrior")
		w.floor_num = 10 * (s + 1); w.gen_floor()
		var rows := [[], [], [], []]
		for it in _peds(w):
			rows[int(it["ro"])].append(str(it["ik"]))
			if int(it["ti"]) == 0: common += 1
		for k in rows[0].slice(0, 2): if not k in Market.MELEE: ok = false
		for k in rows[1].slice(0, 2): if not k in Market.RANGED: ok = false
		for k in rows[2].slice(0, 2): if not k in Market.MAGIC: ok = false
		if not (("Robe" in rows[2] or "Hat" in rows[2]) and rows[2].count("Scroll") == 2 and "Leather" in rows[1] and "armor" in rows[0] and rows[3].size() == 5): ok = false
		for r in rows:
			var seen := {}
			for k in r:
				if seen.has(k) and k != "Scroll": dup = true
				seen[k] = true
	_assert(ok, "rows hold melee, ranged, magic and jewels, each with its armor")
	_assert(not dup, "no row offers the same kind twice")
	_assert(common == 0, "nothing in the market is Common")

func test_prices() -> void:
	var w := _world(10)
	var deep := _world(60)
	var lo := 999999; var hi := 0
	for it in _peds(w):
		if int(it["ti"]) == 1: lo = mini(lo, int(it["pr"])); hi = maxi(hi, int(it["pr"]))
	var base := (60.0 + 10 * 15.0) * 1.6
	_assert(lo >= int(base * 0.69) and hi <= int(base * 1.31) + 5, "Uncommon prices on floor 10 stay within 30%% of %d (%d to %d)" % [int(base), lo, hi])
	var avg10 := 0.0; var avg60 := 0.0
	for it in _peds(w): avg10 += float(it["pr"])
	for it in _peds(deep): avg60 += float(it["pr"])
	_assert(avg60 > avg10 * 2.0, "deeper markets cost more")
	var v10 := 0; var v60 := 0
	for it in _peds(w): v10 += int(it["it"]["v"]) if it.has("it") else 0
	for it in _peds(deep): v60 += int(it["it"]["v"]) if it.has("it") else 0
	_assert(v60 > v10 * 2, "and sell stronger pieces (%d vs %d)" % [v10, v60])

func test_buy() -> void:
	var w := _world(10, 2)
	var a: Dictionary = w.players["1"]; var b: Dictionary = w.players["2"]
	var ped: Dictionary = _peds(w)[7]
	a["x"] = ped["x"]; a["y"] = ped["y"]; b["x"] = ped["x"]; b["y"] = ped["y"]
	a["gold"] = 0
	var bag0: int = a["inv"].size()
	w.use_door("1")
	_assert(int(a["gold"]) == 0 and not Market.owns(ped, "1"), "without the gold nothing is bought")
	a["gold"] = 100000; b["gold"] = 100000
	w.use_door("1")
	_assert(Market.owns(ped, "1") and int(a["gold"]) == 100000 - int(ped["pr"]), "the door key buys the piece for its price")
	var got: bool = a["inv"].size() > bag0 or str(a["gear"][Items.slot_of(str(ped["ik"]))].get("name", "")) == str(ped["nm"])
	_assert(got, "the hero gets the piece")
	w.use_door("1")
	_assert(int(a["gold"]) == 100000 - int(ped["pr"]), "a hero buys a pedestal only once")
	w.use_door("2")
	_assert(Market.owns(ped, "2") and int(b["gold"]) == 100000 - int(ped["pr"]), "a friend buys their own copy of the same piece")
	_assert(_peds(w).size() == 20, "the pedestal stays for everyone")
	var mine: Dictionary = {}
	for it in a["inv"]: if str(it.get("name", "")) == str(ped["nm"]): mine = it
	if mine.is_empty(): mine = a["gear"][Items.slot_of(str(ped["ik"]))]
	mine["v"] = 1
	_assert(int(ped["it"]["v"]) > 1, "a bought copy is its own piece, the pedestal keeps the original")
	a["x"] = 30.5; a["y"] = 7.5
	_assert(Market.near(w, a).is_empty(), "far from the pedestals the key does nothing there")

func test_way_through() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	_assert(float(p["x"]) < w.mkt_w, "heroes arrive in the market hall")
	# flood fill from the hero to the stairs
	var start := Vector2i(int(p["x"]), int(p["y"])); var goal := Vector2i(int(w.stairs.x), int(w.stairs.y))
	var seen := {start: true}; var q := [start]; var found := false
	while not q.is_empty():
		var c: Vector2i = q.pop_back()
		if c == goal: found = true; break
		for d in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			var n: Vector2i = c + d
			if seen.has(n) or n.x < 0 or n.y < 0 or n.x >= w.w or n.y >= w.h or w._solid(w._tile(n.x, n.y)): continue
			seen[n] = true; q.append(n)
	_assert(found, "the way from the market to the stairs is open")
