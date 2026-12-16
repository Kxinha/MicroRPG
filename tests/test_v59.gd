extends SceneTree
# Curse Sigils, 5.16: five per sanctuary (3 Void, 2 Red) from floor 10, all three may be bound, each holds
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
	test_worst()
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
	return w.items.filter(func(it): return it["k"] == "K" and not str(it.get("ck", "")) in ["deathwish", "lifeless"]) # 5.21.0 wishes have their own test

func _stand(w: World, it: Dictionary) -> void:
	var p: Dictionary = w.players["1"]
	p["x"] = it["x"]; p["y"] = it["y"] + 1.0

func test_place() -> void:
	var w := _world(20)
	var s := _sigils(w)
	_assert(s.size() == 5, "a sanctuary shows five sigils")
	var ks := {}
	for it in s: ks[it["ck"]] = true
	_assert(ks.size() == 5, "five different curses")
	var nv := s.filter(func(it): return Curses.is_void(str(it["ck"]))).size()
	_assert(nv == 3, "three of them are Void sigils (%d)" % nv)
	_assert(s.size() - nv == 2, "and two are Red sigils")
	_assert(not Curses.is_void(str(s[0]["ck"])) and not Curses.is_void(str(s[4]["ck"])), "the Red ones stand at the two ends")
	for it in s: _assert(w._can_stand(it["x"], it["y"]), "sigil %s stands on the floor" % it["ck"])
	_assert(_sigils(_world(10)).size() == 5, "the first sigils stand in the sanctuary of floor 10")
	for fl in range(1, 10): _assert(_sigils(_world(fl)).is_empty(), "no sigil on floor %d" % fl)
	_assert(_sigils(_world(23)).is_empty(), "none on normal floors")
	_assert(_sigils(_world(20, 5959, "DAILY")).is_empty(), "none in the Daily")
	var a := _world(30, 77); var b := _world(30, 77)
	_assert(str(_sigils(a)) == str(_sigils(b)), "the sigils come from the seed")
	_assert(not Curses.LIST.has("reaper"), "the Reaper curse is gone")
	_assert(Curses.KEYS.size() == 15 and Curses.VOID_KEYS.size() == 10 and Curses.RED_KEYS.size() == 5, "15 curses, 10 Void and 5 Red")

func test_take() -> void:
	var w := _world(20)
	for i in 5:
		var it: Dictionary = _sigils(w)[0]
		_stand(w, it); w.use_door("1")
		_assert(Curses.heat(w) == i + 1, "curse %d of 5 bound" % (i + 1))
	_assert(_sigils(w).is_empty(), "all five sigils were taken")
	_assert(Curses.until(w) == 30, "they hold until the sanctuary of floor 30")
	w.floor_num = 23; w.gen_floor()
	_assert(Curses.heat(w) == 5, "the curses stay on the next floors")
	var w2 := World.new(); w2.curses = {"iron": 1}
	w2.init_game(1, "ENDLESS")
	_assert(Curses.heat(w2) == 0, "a new run starts with no curse")

func _avg(w: World, key: String, boss := false) -> float:
	var t := 0.0; var n := 0
	for e in w.enemies:
		if (e["k"] == "B") == boss and str(e.get("affix", "")) == "" and not e.get("minion", false) and int(e.get("nem", 0)) == 0: t += float(e[key]); n += 1
	return t / maxi(1, n)

func _bosses(w: World) -> int:
	return w.enemies.filter(func(e): return e["k"] == "B").size()

func _foe(w: World, hp := 100) -> Dictionary:
	var q: Dictionary = w.players["1"]
	w._spawn_minion("S", q["x"] + 3.0, q["y"])
	var e: Dictionary = w.enemies[-1]; e["minion"] = false; e["max_hp"] = hp; e["hp"] = 0
	return e

func test_effects() -> void:
	var plain := _world(25, 4040)
	var wi := _cursed(25, 4040, {"iron": 1})
	var r_hp := _avg(wi, "max_hp") / _avg(plain, "max_hp")
	_assert(r_hp > 23.0 and r_hp < 25.0, "Iron: monsters have 1400%% more life, x1.6 more for the one curse held (x%.2f)" % r_hp)
	var pi: Dictionary = wi.players["1"]
	var ei: Dictionary = wi.enemies[0]; ei["hp"] = 100000; ei["max_hp"] = 100000
	wi._hit_enemy(pi, 0, 175, true, Vector2.ZERO)
	_assert(100000 - int(wi.enemies[0]["hp"]) < 175, "Iron: a critical blow lands as a plain one (%d)" % (100000 - int(wi.enemies[0]["hp"])))
	var wf := _cursed(25, 4040, {"fury": 1})
	var r_atk := _avg(wf, "atk") / _avg(plain, "atk")
	_assert(r_atk > 12.0 and r_atk < 13.2, "Fury: monsters deal 800%% more damage, x1.4 more for the one curse held (x%.2f)" % r_atk)
	var pf: Dictionary = wf.players["1"]
	pf["max_hp"] = 100000; pf["hp"] = 100000; pf["invuln"] = 0.0
	wf._damage_player(pf, 1000, "Goblin")
	var after_hit := int(pf["hp"])
	_assert(float(pf.get("bld_t", 0.0)) > 0.0, "Fury: the blow makes the hero bleed")
	for i in 80: Curses.tick(wf, 0.05)
	_assert(int(pf["hp"]) < after_hit, "and the wound keeps taking life (%d)" % (after_hit - int(pf["hp"])))
	var wt := _cursed(25, 4040, {"tyrant": 1})
	var b_hp := _avg(wt, "max_hp", true) / _avg(plain, "max_hp", true)
	var b_atk := _avg(wt, "atk", true) / _avg(plain, "atk", true)
	_assert(b_hp > 23.0 and b_hp < 25.0 and b_atk > 33.0 and b_atk < 37.0, "Tyrant: bosses have +1400%% life and +2400%% damage, times the stacking (x%.2f, x%.2f)" % [b_hp, b_atk])
	_assert(_bosses(wt) == 3, "Tyrant: three bosses on a boss floor (%d)" % _bosses(wt))
	var wt2 := _cursed(23, 4040, {"tyrant": 1})
	_assert(_bosses(wt2) == 3 and _bosses(_world(23, 4040)) == 0, "Tyrant: three bosses on a plain floor too (%d)" % _bosses(wt2))
	wt2.floor_kills = wt2.need_kills
	_assert(wt2.boss_alive(), "the stairs wait for the bosses")
	_assert(absf(_avg(wt, "max_hp") / _avg(plain, "max_hp") - 1.6) < 0.08, "the other monsters only get the stacking (x%.2f)" % (_avg(wt, "max_hp") / _avg(plain, "max_hp")))
	var wh := _cursed(25, 4040, {"horde": 1})
	print("  horde: %d monsters against %d" % [wh.enemies.size(), plain.enemies.size()])
	_assert(wh.enemies.size() >= plain.enemies.size() * 6, "Horde: many times more monsters (%d vs %d)" % [wh.enemies.size(), plain.enemies.size()])
	_assert(wh.enemies.size() <= Curses.HORDE_CAP + 40, "the Horde stays under the cap of the floor (%d)" % wh.enemies.size())
	_assert(wh.need_kills < wh.enemies.size() * 0.5, "the Horde does not ask to kill them all (%d of %d)" % [wh.need_kills, wh.enemies.size()])
	var big := _cursed(95, 4040, {"horde": 1})
	_assert(big.enemies.size() <= Curses.HORDE_CAP + 40, "deep floors under the Horde stay under the cap (%d)" % big.enemies.size())
	# the Horde rises again
	var wr := _cursed(23, 4040, {"horde": 1})
	wr.enemies.clear(); wr.floor_kills = 0; wr.need_kills = 50
	var dead := _foe(wr); wr.enemies.erase(dead); wr._count_kill(dead)
	_assert(wr.curse_q.size() == 1, "Horde: a slain monster waits to rise")
	for i in 6: Curses.tick(wr, 1.0); wr.time_s += 1.0
	_assert(wr.enemies.is_empty(), "not before 8 s")
	for i in 4: Curses.tick(wr, 1.0); wr.time_s += 1.0
	_assert(wr.enemies.size() == 1 and wr.curse_q.is_empty(), "and then it rises again (%d)" % wr.enemies.size())
	var dead2 := _foe(wr); wr.enemies.erase(dead2); wr._count_kill(dead2)
	wr.floor_kills = wr.need_kills; wr.enemies.clear()
	Curses.tick(wr, 0.05)
	_assert(wr.curse_q.is_empty(), "once the stairs open, nothing rises any more")
	var ws := _cursed(25, 4040, {"haste": 1})
	_assert(_avg(ws, "spd") > _avg(plain, "spd") * 2.3, "Haste makes them about 2.5 times as fast (speed cap) (%.2f vs %.2f)" % [_avg(ws, "spd"), _avg(plain, "spd")])
	_assert(is_equal_approx(Curses.attack_rate(ws), 2.5), "and they attack 2.5 times as often")
	var wc := _cursed(25, 4040, {"chosen": 1})
	var normal := wc.enemies.filter(func(e): return e["k"] != "B" and e["k"] != "Q" and not e.get("minion", false) and int(e.get("nem", 0)) == 0)
	var elites := normal.filter(func(e): return str(e.get("affix", "")) != "")
	_assert(elites.size() == normal.size() and normal.size() > 0, "Chosen: every monster is an elite (%d of %d)" % [elites.size(), normal.size()])
	var three := elites.filter(func(e): return str(e.get("affix2", "")) != "" and str(e.get("affix3", "")) != "" and e["affix"] != e["affix2"] and e["affix2"] != e["affix3"] and e["affix"] != e["affix3"])
	_assert(three.size() == elites.size(), "Chosen: each one has three different affixes (%d of %d)" % [three.size(), elites.size()])
	# Famine
	var p: Dictionary = wc.players["1"]
	wc.curses = {"famine": 1}
	p["hp"] = 1; p["pot"] = 1; p["max_hp"] = 1000
	wc.set_input("1", 0.0, 0.0, false, true)
	_assert(int(p["hp"]) == 1 and int(p["pot"]) == 1, "Famine: potions do nothing (hp %d, pots %d)" % [int(p["hp"]), int(p["pot"])])
	p["ls"] = 0.5
	var ef: Dictionary = wc.enemies[0]; ef["hp"] = 100000; ef["max_hp"] = 100000
	wc._hit_enemy(p, 0, 50, false, Vector2.ZERO)
	_assert(int(p["hp"]) == 1, "Famine: no life steal")
	# Gloom
	var w0 := _world(25, 4040); var p0: Dictionary = w0.players["1"]
	w0.curses = {"gloom": 1}
	_assert(w0.sight(p0) <= 2, "Gloom: two tiles of sight (%d)" % w0.sight(p0))
	_assert(Curses.no_map(w0), "Gloom takes the map")
	_assert(_cursed(23, 4040, {"gloom": 1}).dark, "Gloom makes the floor dark")
	# Sloth
	var wsl := _world(25, 4040); var psl: Dictionary = wsl.players["1"]
	var x0 := float(psl["x"])
	wsl.set_input("1", 1.0, 0.0, false, false); for i in 4: wsl.tick(0.05)
	var free_run := float(psl["x"]) - x0
	var wsl2 := _world(25, 4040); var psl2: Dictionary = wsl2.players["1"]; wsl2.curses = {"sloth": 1}
	var x1 := float(psl2["x"])
	wsl2.set_input("1", 1.0, 0.0, false, false); for i in 4: wsl2.tick(0.05)
	var slow_run := float(psl2["x"]) - x1
	_assert(free_run > 0.0 and slow_run < free_run * 0.7, "Sloth: 40%% slower (%.2f vs %.2f tiles)" % [slow_run, free_run])
	wsl2.set_input("1", 1.0, 0.0, false, false, true); wsl2.tick(0.05)
	_assert(float(psl2["dash_t"]) <= 0.0, "Sloth: no dash")
	# Ruin
	var wru := _world(25, 4040); var pru: Dictionary = wru.players["1"]
	pru["gear"]["armor"] = {"slot": "armor", "name": "Test Plate", "r": "Rare", "v": 40, "mods": {"dmg": 20}}
	var d0 := wru.gear_stat(pru, "def"); var m0 := wru.gear_mod(pru, "dmg")
	wru.curses = {"ruin": 1}
	_assert(wru.gear_stat(pru, "def") <= d0 * 0.3 + 1 and d0 > 0, "Ruin: gear armor down to 30%% (%d to %d)" % [d0, wru.gear_stat(pru, "def")])
	_assert(is_equal_approx(wru.gear_mod(pru, "dmg"), m0 * 0.3), "Ruin: gear bonuses down to 30%% (%.1f to %.1f)" % [m0, wru.gear_mod(pru, "dmg")])
	# Betrayal
	var wb := _world(25, 4040); var pb: Dictionary = wb.players["1"]
	wb.totems.append({"kind": "skel", "x": pb["x"], "y": pb["y"], "t": 30.0, "cd": 9.0, "life": 30.0, "hit_t": 0.0, "pid": "1", "dmg": 5, "hp": 50, "mhp": 50})
	wb.totems.append({"kind": "skel", "merc": true, "mn": "w", "cd": 9.0, "hit_t": 0.0, "x": pb["x"], "y": pb["y"], "pid": "1", "dmg": 5, "hp": 50, "mhp": 50, "until": 29})
	wb.totems.append({"kind": "holy", "x": pb["x"], "y": pb["y"], "t": 8.0, "cd": 9.0, "m": 1.0, "pid": "1", "dmg": 5, "r": 3.0})
	wb.pets["1"] = {"x": 0.0, "y": 0.0, "c": {}, "t": -1.0}
	wb.curses = {"betrayal": 1}
	wb.tick(0.05)
	_assert(wb.totems.filter(func(t): return t.get("kind", "") == "skel").is_empty(), "Betrayal: summons and mercenaries leave")
	_assert(wb.totems.any(func(t): return t.get("kind", "") == "holy"), "Betrayal leaves the holy circles and totems alone")
	_assert(wb.pets.is_empty(), "Betrayal: the pet leaves")
	# Brittle Bones
	var wbr := _world(25, 4040); var pbr: Dictionary = wbr.players["1"]
	wbr.curses = {"brittle": 1}
	var crits := 0
	for i in 400: if Curses.blow(wbr, pbr, 10) == 80: crits += 1
	_assert(crits > 100 and crits < 180, "Brittle Bones: 35%% of the blows are crits for x8 (%d of 400)" % crits)
	# Embers
	var we := _world(25, 4040)
	we.curses = {"embers": 1}
	var zn := 0
	var pe: Dictionary = we.players["1"]
	for i in 20:
		var e := _foe(we)
		var before := we.zones.size()
		we._count_kill(e)
		if we.zones.size() > before: zn += 1
	_assert(zn == 20, "Embers: every slain monster bursts into flame (%d of 20)" % zn)
	pe["max_hp"] = 1000; pe["hp"] = 1000; pe["invuln"] = 0.0
	var eb := _foe(we); eb["x"] = pe["x"]; eb["y"] = pe["y"]
	we._count_kill(eb)
	_assert(int(pe["hp"]) == 650, "Embers: a corpse next to you blows up for 35%% of your life (%d)" % int(pe["hp"]))
	# Splitter
	var wsp := _world(23, 4040); wsp.curses = {"splitter": 1}; wsp.enemies.clear()
	var e0 := _foe(wsp, 200); wsp.enemies.erase(e0); wsp._count_kill(e0)
	_assert(wsp.enemies.size() == 2 and int(wsp.enemies[0]["max_hp"]) == 120, "Splitter: it splits in two, each with 60%% of the life (%d)" % wsp.enemies.size())
	for c in wsp.enemies.duplicate():
		c["hp"] = 0; wsp.enemies.erase(c); wsp._count_kill(c)
	_assert(wsp.enemies.size() == 4, "and each half splits once more (%d)" % wsp.enemies.size())
	for c in wsp.enemies.duplicate():
		c["hp"] = 0; wsp.enemies.erase(c); wsp._count_kill(c)
	_assert(wsp.enemies.size() == 8, "and a third time (%d)" % wsp.enemies.size())
	for c in wsp.enemies.duplicate():
		c["hp"] = 0; wsp.enemies.erase(c); wsp._count_kill(c)
	_assert(wsp.enemies.is_empty(), "then they stay dead")
	# Vengeance
	var wv := _world(23, 4040); wv.curses = {"vengeance": 1}; wv.enemies.clear()
	var pv: Dictionary = wv.players["1"]
	wv._spawn_minion("S", pv["x"] + 3.0, pv["y"]); var avenger: Dictionary = wv.enemies[-1]; avenger["minion"] = false
	var a0 := int(avenger["atk"])
	avenger["x"] = pv["x"] + 3.0; avenger["y"] = pv["y"]
	var d1 := _foe(wv); d1["x"] = avenger["x"]; d1["y"] = avenger["y"]; wv.enemies.erase(d1); wv._count_kill(d1)
	_assert(int(avenger["atk"]) == int(round(a0 * 2.0)), "Vengeance: one death, +100%% damage (%d to %d)" % [a0, int(avenger["atk"])])
	for i in 900:
		var dn := _foe(wv); dn["x"] = avenger["x"]; dn["y"] = avenger["y"]; wv.enemies.erase(dn); wv._count_kill(dn)
	_assert(int(avenger["atk"]) == a0 * 20, "Vengeance: 900 deaths, never more than twenty times (%d of %d)" % [int(avenger["atk"]), a0 * 20])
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
	_assert(Curses.embers_for(1) == 0 and Curses.embers_for(2) == 1 and Curses.embers_for(4) == 1 and Curses.embers_for(5) == 2, "Soul Embers: one from two curses, two for all five")

func test_tribute() -> void:
	var w := _world(20)
	for i in 5:
		_stand(w, _sigils(w)[0]); w.use_door("1")
	var p: Dictionary = w.players["1"]
	var g := int(p["gold"])
	w.floor_num = 30; w.gen_floor()
	_assert(Curses.heat(w) == 0, "the sanctuary lifts the curses")
	_assert(w.curse_won == 5, "five curses survived")
	_assert(int(p["gold"]) - g >= (300 + 30 * 90) * 5, "the Tribute pays gold (%d)" % (int(p["gold"]) - g))
	var em := w.ember_out.filter(func(x): return str(x[3]) == "curse")
	_assert(em.size() == 1 and int(em[0][1]) == 2, "all five pay two Soul Embers")
	_assert(_sigils(w).size() == 5, "and five new sigils wait there")

func test_save_net() -> void:
	var w := _world(25)
	w.curses = {"horde": 1, "gloom": 1}; w.curse_won = 4
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(Curses.heat(w2) == 2 and Curses.has(w2, "horde") and w2.curse_won == 4, "curses survive a save (through JSON)")
	var gone := w.to_dict(); gone["cur"] = {"reaper": 1, "iron": 1}
	var w5 := World.new(); w5.from_dict(JSON.parse_string(JSON.stringify(gone)))
	_assert(Curses.heat(w5) == 1 and not Curses.has(w5, "reaper"), "the Reaper curse of an old save is dropped")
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
	_assert(_sigils(w).size() == 5 and int(p["gold"]) == g, "standing on a sigil does not pick it up")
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
	_assert(w.curse_won >= 70, "five curses taken in every sanctuary (%d)" % w.curse_won)
	_assert(worst < 40.0, "even with all five the tick stays fast (%.2f ms)" % worst)

## The worst mix: Horde, Splitter, Vengeance, Embers and Chosen, killing everything again and again
func test_worst() -> void:
	var w := World.new(); w.init_game(4242, "ENDLESS"); w.add_player("1", "Solo", "Mage")
	w.dbg_god = {"1": true}
	w.curses = {"horde": 1, "splitter": 1, "vengeance": 1, "embers": 1, "chosen": 1}
	w.floor_num = 95; w.gen_floor()
	var most := w.enemies.size(); var worst := 0.0; var kills := 0
	for round_i in 30:
		var t0 := Time.get_ticks_usec()
		for e in w.enemies.duplicate().slice(0, 120):
			e["hp"] = 0; w.enemies.erase(e); w._count_kill(e); kills += 1
		w.tick(0.05)
		worst = maxf(worst, (Time.get_ticks_usec() - t0) / 1000.0)
		most = maxi(most, w.enemies.size())
		w.time_s += 1.0
	var vg := 0.0
	for e in w.enemies: vg = maxf(vg, float(e.get("vg", 1.0)))
	print("  worst mix: %d kills, at most %d monsters, slowest round %.1f ms, strongest x%.1f" % [kills, most, worst, vg])
	_assert(most <= Curses.HORDE_CAP + 40, "the floor never goes past the cap (%d)" % most)
	_assert(vg <= Curses.VENGE_MAX + 0.001, "Vengeance never past twenty times (x%.1f)" % vg)
	_assert(worst < 250.0, "120 kills at once stay under 250 ms (%.1f)" % worst)
