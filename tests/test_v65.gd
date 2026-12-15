extends SceneTree
# 5.14: Run Goals, three goals per run that pay Soul Embers and get harder forever
var fails := 0
const Goals := preload("res://goals.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

class FakeEt:
	var got := 0
	var why := []
	func add(n: int, w: String, _k: String) -> void:
		got += n; why.append(w)

class FakeNet:
	var my_pid := "1"

class FakeMain:
	var world: World
	var et := FakeEt.new()
	var net := FakeNet.new()

func _init() -> void:
	test_roll()
	test_scaling()
	test_progress()
	test_pay()
	test_persist()
	test_new_run()
	test_daily_and_net()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _path() -> String:
	return "user://goals_test_%d.json" % randi()

func _main(sd := 6565, mode := "ENDLESS") -> FakeMain:
	var m := FakeMain.new()
	m.world = World.new()
	m.world.init_game(sd, mode)
	m.world.add_player("1", "Solo", "Warrior")
	m.world.floor_num = 3; m.world.gen_floor()
	return m

func test_roll() -> void:
	var a := Goals.roll(111, 0)
	var b := Goals.roll(111, 0)
	_assert(a["ids"] == b["ids"] and a["need"] == b["need"], "the same seed rolls the same goals (the whole party shares them)")
	_assert(a["ids"].size() == 3 and a["ids"][0] != a["ids"][1] and a["ids"][1] != a["ids"][2] and a["ids"][0] != a["ids"][2], "three different goals")
	var seen := {}
	for s in 200:
		for k in Goals.roll(s, 0)["ids"]: seen[k] = true
	_assert(seen.size() == Goals.KEYS.size(), "every goal shows up across seeds (%d of %d)" % [seen.size(), Goals.KEYS.size()])
	var diff := 0
	for s in 40: if Goals.roll(s, 0)["ids"] != Goals.roll(s + 1, 0)["ids"]: diff += 1
	_assert(diff > 30, "runs get different goals (%d of 40 differ)" % diff)
	for k in Goals.KEYS: _assert(Goals.text(k, 5).contains("5"), "goal %s has a text" % k)

func test_scaling() -> void:
	_assert(Goals.rank_of(0) == 0 and Goals.rank_of(3) == 1 and Goals.rank_of(30) == 10, "rank grows every three goals met")
	for k in Goals.KEYS:
		_assert(Goals.need_of(k, 10) > Goals.need_of(k, 0), "%s gets harder with rank" % k)
		_assert(Goals.need_of(k, 100000) == int(Goals.POOL[k][3]), "%s stops at its most" % k)
	_assert(Goals.need_of("heat", 999) == 27, "heat never asks past 27")

func test_progress() -> void:
	var m := _main()
	var w := m.world
	var p: Dictionary = w.players["1"]
	p["kills"] = 77; p["boss_kills"] = 4; p["lv"] = 31
	w.stat_add(p, "gems", 6); w.stat_add(p, "pylons", 2); w.stat_add(p, "bounties", 3); w.stat_add(p, "gamble", 1)
	w.floor_num = 44
	_assert(Goals.progress("kills", w, p) == 77 and Goals.progress("boss", w, p) == 4 and Goals.progress("level", w, p) == 31, "kills, bosses and level count")
	_assert(Goals.progress("gems", w, p) == 6 and Goals.progress("pylons", w, p) == 2 and Goals.progress("bounty", w, p) == 3 and Goals.progress("gamble", w, p) == 1, "run stats count")
	_assert(Goals.progress("floor", w, p) == 44, "floor counts")
	_assert(Goals.progress("heat", w, p) == World.Curses.heat(w), "heat counts")

func test_pay() -> void:
	var m := _main()
	var g := Goals.new(m, _path())
	_assert(g.check(0.5) == 0, "nothing before a second passes")
	g.check(1.0)
	_assert(int(g.cur["seed"]) == m.world.map_seed and g.cur["ids"].size() == 3, "goals are rolled for the run being played")
	var p: Dictionary = m.world.players["1"]
	# meet the first goal only
	g.cur["ids"] = ["kills", "boss", "gems"]; g.cur["need"] = [10, 5, 5]
	p["kills"] = 10
	var paid := g.check(1.0)
	_assert(paid == 1 and m.et.got == 1 and g.total == 1 and g.cur["done"] == [true, false, false], "one goal met pays one Soul Ember")
	_assert(g.check(1.0) == 0, "a goal pays only once")
	p["boss_kills"] = 5; m.world.stat_add(p, "gems", 5)
	paid = g.check(1.0)
	_assert(paid == 2 + Goals.BONUS and m.et.got == 3 + Goals.BONUS, "the last two goals pay plus the bonus for all three (%d)" % m.et.got)
	_assert(g.total == 3 and Goals.rank_of(g.total) == 1, "three goals met lift the rank")
	_assert(String(m.et.why[0]).begins_with("Run goal"), "the toast names the goal")

func test_persist() -> void:
	var m := _main()
	var path := _path()
	var g := Goals.new(m, path)
	g.check(1.0)
	g.total = 7; g.cur["done"][1] = true; g.save()
	var g2 := Goals.new(m, path)
	_assert(g2.total == 7 and g2.cur["done"][1] == true and g2.cur["ids"] == g.cur["ids"], "goals and their progress survive a restart")
	g2.check(1.0)
	_assert(g2.cur["done"][1] == true, "a reload of the same run keeps what was met")

func test_new_run() -> void:
	var m := _main(1001)
	var g := Goals.new(m, _path())
	g.total = 30
	g.check(1.0)
	var first: Array = g.cur["ids"].duplicate()
	var need0: int = g.cur["need"][0]
	_assert(need0 == Goals.need_of(str(first[0]), 10), "the rank sets how hard new goals are")
	m.world.init_game(2002, "ENDLESS"); m.world.add_player("1", "Solo", "Warrior")
	g.check(1.0)
	_assert(int(g.cur["seed"]) == 2002 and g.cur["done"] == [false, false, false], "a new run rolls fresh goals")

func test_daily_and_net() -> void:
	var m := _main(77, "DAILY")
	var g := Goals.new(m, _path())
	m.world.players["1"]["kills"] = 99999
	_assert(g.check(1.0) == 0 and m.et.got == 0, "the Daily does not pay run goals")
	var w := _main(4242).world
	var n: Dictionary = w.to_net(true)
	var w2 := World.new()
	w2.init_game(1, "ENDLESS")
	w2.map_rev = int(n["rev"])
	w2.apply_net(n)
	_assert(w2.map_seed == 4242, "a guest learns the run seed, so the party shares its goals")
