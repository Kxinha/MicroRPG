extends SceneTree
# Curse Sigils, brutal since 5.15: three per sanctuary from floor 10, all three may be bound, each holds
# until the next sanctuary, the Tribute pays for surviving them. Also the altar walk-over fix of 5.8.
var fails := 0
const Curses := preload("res://curses.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_place()
	test_take()
	test_effects()
	test_rewards()
	test_tribute()
	test_save_net()
	test_walk_over()
	test_soak()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 20, sd := 5959, mode := "ENDLESS") -> World:
	var w := World.new()
	w.init_game(sd, mode)
	w.add_player("1", "Solo", "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

func _cursed(fl: int, sd: int, cur: Dictionary) -> World:
	var w := World.new(); w.init_game(sd, "ENDLESS"); w.add_player("1", "Solo", "Warrior")
	w.curses = cur; w.floor_num = fl; w.gen_floor()
	return w

func _sigils(w: World) -> Array:
	return w.items.filter(func(it): return it["k"] == "K")

func _stand(w: World, it: Dictionary) -> void:
	var p: Dictionary = w.players["1"]
	p["x"] = it["x"]; p["y"] = it["y"] + 1.0

func test_place() -> void:
	var w := _world(20)
	var s := _sigils(w)
	_assert(s.size() == 3, "a sanctuary shows three sigils")
	var ks := {}
	for it in s: ks[it["ck"]] = true
	_assert(ks.size() == 3, "three different curses")
	for it in s: _assert(w._can_stand(it["x"], it["y"]), "sigil %s stands on the floor" % it["ck"])
	_assert(_sigils(_world(10)).size() == 3, "the first sigils stand in the sanctuary of floor 10")
	for fl in range(1, 10): _assert(_sigils(_world(fl)).is_empty(), "no sigil on floor %d" % fl)
	_assert(_sigils(_world(23)).is_empty(), "none on normal floors")
	_assert(_sigils(_world(20, 5959, "DAILY")).is_empty(), "none in the Daily")
	var a := _world(30, 77); var b := _world(30, 77)
	_assert(str(_sigils(a)) == str(_sigils(b)), "the sigils come from the seed")

func test_take() -> void:
	var w := _world(20)
	for i in 3:
		var it: Dictionary = _sigils(w)[0]
		_stand(w, it); w.use_door("1")
		_assert(Curses.heat(w) == i + 1, "curse %d of 3 bound" % (i + 1))
	_assert(_sigils(w).is_empty(), "all three sigils were taken")
	_assert(Curses.until(w) == 30, "they hold until the sanctuary of floor 30")
	w.floor_num = 23; w.gen_floor()
	_assert(Curses.heat(w) == 3, "the curses stay on the next floors")
	var w2 := World.new(); w2.curses = {"iron": 1}
	w2.init_game(1, "ENDLESS")
	_assert(Curses.heat(w2) == 0, "a new run starts with no curse")

func _avg(w: World, key: String, boss := false) -> float:
	var t := 0.0; var n := 0
	for e in w.enemies:
		if (e["k"] == "B") == boss and str(e.get("affix", "")) == "" and not e.get("minion", false) and int(e.get("nem", 0)) == 0: t += float(e[key]); n += 1
	return t / maxi(1, n)

func test_effects() -> void:
	var plain := _world(25, 4040)
	var wi := _cursed(25, 4040, {"iron": 1})
	var r_hp := _avg(wi, "max_hp") / _avg(plain, "max_hp")
	_assert(r_hp > 2.8 and r_hp < 3.2, "Iron: monsters have 200%% more life (x%.2f)" % r_hp)
	var wf := _cursed(25, 4040, {"fury": 1})
	var r_atk := _avg(wf, "atk") / _avg(plain, "atk")
	_assert(r_atk > 2.3 and r_atk < 2.7, "Fury: monsters deal 150%% more damage (x%.2f)" % r_atk)
	var wt := _cursed(25, 4040, {"tyrant": 1})
	var b_hp := _avg(wt, "max_hp", true) / _avg(plain, "max_hp", true)
	var b_atk := _avg(wt, "atk", true) / _avg(plain, "atk", true)
	_assert(b_hp > 3.8 and b_hp < 4.2 and b_atk > 3.6 and b_atk < 4.4, "Tyrant: the boss has +300%% life and damage (x%.2f, x%.2f)" % [b_hp, b_atk])
	_assert(absf(_avg(wt, "max_hp") / _avg(plain, "max_hp") - 1.0) < 0.05, "Tyrant leaves the other monsters alone")
	var wh := _cursed(25, 4040, {"horde": 1})
	print("  horde: %d monsters against %d" % [wh.enemies.size(), plain.enemies.size()])
	_assert(wh.enemies.size() >= plain.enemies.size() * 6, "Horde: many times more monsters (%d vs %d)" % [wh.enemies.size(), plain.enemies.size()])
	_assert(wh.enemies.size() <= Curses.HORDE_CAP + 40, "the Horde stays under the cap of the floor (%d)" % wh.enemies.size())
	_assert(wh.need_kills < wh.enemies.size() * 0.5, "the Horde does not ask to kill them all (%d of %d)" % [wh.need_kills, wh.enemies.size()])
	var big := _cursed(95, 4040, {"horde": 1})
	_assert(big.enemies.size() <= Curses.HORDE_CAP + 40, "deep floors under the Horde stay under the cap (%d)" % big.enemies.size())
	var ws := _cursed(25, 4040, {"haste": 1})
	_assert(_avg(ws, "spd") > _avg(plain, "spd") * 1.4, "Haste makes them 50%% faster (%.2f vs %.2f)" % [_avg(ws, "spd"), _avg(plain, "spd")])
	var wc := _cursed(25, 4040, {"chosen": 1})
	var normal := wc.enemies.filter(func(e): return e["k"] != "B" and not e.get("minion", false) and int(e.get("nem", 0)) == 0)
	var elites := normal.filter(func(e): return str(e.get("affix", "")) != "")
	_assert(elites.size() == normal.size() and normal.size() > 0, "Chosen: every monster is an elite (%d of %d)" % [elites.size(), normal.size()])
	# Famine
	var p: Dictionary = wc.players["1"]
	wc.curses = {"famine": 1}
	p["hp"] = 1; p["pot"] = 1; p["max_hp"] = 1000
	wc.set_input("1", 0.0, 0.0, false, true)
	var healed := int(p["hp"]) - 1
	var w0 := _world(25, 4040); var p0: Dictionary = w0.players["1"]
	p0["hp"] = 1; p0["pot"] = 1; p0["max_hp"] = 1000
	w0.set_input("1", 0.0, 0.0, false, true)
	_assert(healed * 3 < int(p0["hp"]) - 1, "Famine: potions heal 75%% less (%d vs %d)" % [healed, int(p0["hp"]) - 1])
	# Gloom
	var sg := w0.sight(p0)
	w0.curses = {"gloom": 1}
	_assert(w0.sight(p0) <= maxi(2, int(sg / 2)), "Gloom halves the sight (%d to %d)" % [sg, w0.sight(p0)])
	_assert(_cursed(23, 4040, {"gloom": 1}).dark, "Gloom makes the floor dark")
	# Reaper
	var wr := _cursed(23, 4040, {"reaper": 1})
	var wn := _world(23, 4040)
	_assert(not wr.reaper.is_empty(), "the Reaper hunts a cursed early floor")
	if not wn.reaper.is_empty(): _assert(float(wr.reaper["left"]) < float(wn.reaper["left"]) * 0.6, "and comes twice as soon")
	# Embers
	var we := _world(25, 4040)
	we.curses = {"embers": 1}
	var zn := 0
	var pe: Dictionary = we.players["1"]
	for i in 20:
		we._spawn_minion("S", pe["x"], pe["y"])
		var e: Dictionary = we.enemies[-1]; e["minion"] = false; e["hp"] = 0
		var before := we.zones.size()
		we._count_kill(e)
		if we.zones.size() > before: zn += 1
	_assert(zn == 20, "Embers: every slain monster bursts into flame (%d of 20)" % zn)
	# a sanctuary is never cursed
	var safe := _cursed(30, 4040, {"iron": 1, "horde": 1})
	_assert(safe.is_safe and safe.enemies.is_empty(), "the sanctuary stays empty and safe")

func test_rewards() -> void:
	var w := _world(25)
	_assert(is_equal_approx(Curses.drop_mult(w), 1.0) and is_equal_approx(Curses.gold_mult(w), 1.0), "no curse, no bonus")
	w.curses = {"iron": 1, "fury": 1}
	_assert(Curses.heat(w) == 2, "two curses held")
	_assert(is_equal_approx(Curses.gold_mult(w), 2.5) and is_equal_approx(Curses.drop_mult(w), 2.2), "two curses pay +150% gold and XP, +120% drops")
	w.curses = {"horde": 1}
	_assert(Curses.gold_mult(w) < 1.0, "each monster of the Horde pays less, ten times as many of them")
	w.curses = {"iron": 1, "fury": 1}
	var gold := func(ww: World) -> int:
		var q: Dictionary = ww.players["1"]
		ww._spawn_minion("S", q["x"] + 1.0, q["y"])
		var e: Dictionary = ww.enemies[-1]; e["minion"] = false; e["affix"] = ""; e["hp"] = 0
		ww.items.clear()
		ww._award_enemy_kill(q, e)
		var t := 0
		for it in ww.items: if it["k"] == "$": t += int(it["v"])
		return t
	var w0 := _world(25)
	var g_hot: int = gold.call(w); var g_cold: int = gold.call(w0)
	_assert(g_hot > g_cold, "a kill pays more gold while cursed (%d vs %d)" % [g_hot, g_cold])

func test_tribute() -> void:
	var w := _world(20)
	for i in 3:
		_stand(w, _sigils(w)[0]); w.use_door("1")
	var p: Dictionary = w.players["1"]
	var g := int(p["gold"])
	w.floor_num = 30; w.gen_floor()
	_assert(Curses.heat(w) == 0, "the sanctuary lifts the curses")
	_assert(w.curse_won == 3, "three curses survived")
	_assert(int(p["gold"]) - g >= (300 + 30 * 90) * 3, "the Tribute pays gold (%d)" % (int(p["gold"]) - g))
	_assert(w.ember_out.any(func(x): return str(x[3]) == "curse"), "all three pay a Soul Ember")
	_assert(_sigils(w).size() == 3, "and three new sigils wait there")

func test_save_net() -> void:
	var w := _world(25)
	w.curses = {"horde": 1, "gloom": 1}; w.curse_won = 4
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(Curses.heat(w2) == 2 and Curses.has(w2, "horde") and w2.curse_won == 4, "curses survive a save (through JSON)")
	var old := w.to_dict(); old.erase("cv"); old["cur"] = {"iron": 3, "fury": 2}
	var w4 := World.new(); w4.from_dict(JSON.parse_string(JSON.stringify(old)))
	_assert(Curses.heat(w4) == 0, "the mild curses of an old save are dropped")
	var n := w.to_net(true)
	var w3 := World.new(); w3.init_game(1, "ENDLESS"); w3.add_player("1", "Solo", "Warrior")
	w3.map_rev = int(n["rev"]); w3.apply_net(n)
	_assert(Curses.heat(w3) == 2 and w3.curse_won == 4, "curses go over the network")

func test_walk_over() -> void:
	# walking onto an altar, a sigil or the merchant never takes it as gold
	var w := _world(20)
	var s: Dictionary = _sigils(w)[0]
	var p: Dictionary = w.players["1"]
	p["x"] = s["x"]; p["y"] = s["y"]
	var g := int(p["gold"])
	for i in 5: w.tick(0.05)
	_assert(_sigils(w).size() == 3 and int(p["gold"]) == g, "standing on a sigil does not pick it up")
	var wa := _world(33)
	wa.items.append({"k": "A", "pk": "blood", "x": wa.players["1"]["x"], "y": wa.players["1"]["y"]})
	for i in 5: wa.tick(0.05)
	_assert(wa.items.any(func(it): return it["k"] == "A"), "standing on an altar of pact does not break it")

func test_soak() -> void:
	var w := World.new()
	w.init_game(5959, "ENDLESS")
	w.add_player("1", "Solo", "Mage")
	w.dbg_god = {"1": true}
	var p: Dictionary = w.players["1"]
	var worst := 0.0
	for fl in range(10, 160, 5):
		w.floor_num = fl; w.gen_floor()
		for s in _sigils(w):
			_stand(w, s); w.use_door("1")
		var t0 := Time.get_ticks_usec()
		for i in 60: w.tick(0.05)
		worst = maxf(worst, (Time.get_ticks_usec() - t0) / 60000.0)
		p["hp"] = int(p["max_hp"]); p["alive"] = true
	print("  soak: %d curses survived by floor 155, slowest tick %.2f ms" % [w.curse_won, worst])
	_assert(w.curse_won >= 36, "three curses taken in every sanctuary (%d)" % w.curse_won)
