extends SceneTree
# 5.8: Curse Sigils (Heat for the rest of the run) and the altar walk-over fix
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
	_assert(_sigils(_world(23)).is_empty(), "none on normal floors")
	_assert(_sigils(_world(20, 5959, "DAILY")).is_empty(), "none in the Daily")
	var a := _world(30, 77); var b := _world(30, 77)
	_assert(str(_sigils(a)) == str(_sigils(b)), "the sigils come from the seed")

func test_take() -> void:
	var w := _world(20)
	var it: Dictionary = _sigils(w)[0]
	var k := str(it["ck"])
	_stand(w, it)
	w.use_door("1")
	_assert(Curses.stacks(w, k) == 1 and Curses.heat(w) == 1, "the door key took the curse (Heat 1)")
	_assert(_sigils(w).size() == 2, "only the taken sigil fades, the other two stay (5.14.1)")
	w.use_door("1")
	_assert(Curses.heat(w) == 1, "nothing more to take on this sanctuary")
	w.floor_num = 23; w.gen_floor()
	_assert(Curses.heat(w) == 1, "the curse stays on the next floors")
	# stacks stop at the most, and a maxed curse is not offered again
	w.curses = {k: Curses.MAX_STACK}
	var shown := false
	for fl in range(30, 400, 10):
		w.floor_num = fl; w.gen_floor()
		for s in _sigils(w): if s["ck"] == k: shown = true
	_assert(not shown, "a curse at its most is never offered")
	var w2 := World.new(); w2.curses = {"iron": 2}
	w2.init_game(1, "ENDLESS")
	_assert(Curses.heat(w2) == 0, "a new run starts with no Heat")

func _avg(w: World, key: String, boss := false) -> float:
	var t := 0.0; var n := 0
	for e in w.enemies:
		if (e["k"] == "B") == boss and str(e.get("affix", "")) == "" and not e.get("minion", false): t += float(e[key]); n += 1
	return t / maxi(1, n)

func test_effects() -> void:
	var plain := _world(25, 4040)
	var w := World.new(); w.init_game(4040, "ENDLESS"); w.add_player("1", "Solo", "Warrior")
	w.curses = {"iron": 1, "fury": 2, "haste": 1, "horde": 2, "tyrant": 1}
	w.floor_num = 25; w.gen_floor()
	print("  life %.0f -> %.0f, attack %.1f -> %.1f, monsters %d -> %d" % [_avg(plain, "max_hp"), _avg(w, "max_hp"), _avg(plain, "atk"), _avg(w, "atk"), plain.enemies.size(), w.enemies.size()])
	_assert(_avg(w, "max_hp") > _avg(plain, "max_hp") * 1.15, "Iron gives monsters more life")
	_assert(_avg(w, "atk") > _avg(plain, "atk") * 1.2, "Fury makes them hit harder")
	var wh := World.new(); wh.init_game(4040, "ENDLESS"); wh.add_player("1", "Solo", "Warrior")
	wh.curses = {"haste": 2}; wh.floor_num = 25; wh.gen_floor()
	_assert(_avg(wh, "spd") > _avg(plain, "spd") * 1.1, "Haste makes them faster (%.2f vs %.2f)" % [_avg(wh, "spd"), _avg(plain, "spd")])
	_assert(w.enemies.size() > plain.enemies.size(), "the Horde brings more monsters")
	_assert(_avg(w, "max_hp", true) > _avg(plain, "max_hp", true) * 1.5, "the Tyrant and Iron make the boss tougher")
	# Chosen: more elites
	var el := func(ww: World) -> int: return ww.enemies.filter(func(e): return str(e.get("affix", "")) != "").size()
	var wc := World.new(); wc.init_game(4040, "ENDLESS"); wc.add_player("1", "Solo", "Warrior")
	wc.curses = {"chosen": 3}; wc.floor_num = 25; wc.gen_floor()
	_assert(el.call(wc) > el.call(plain), "the Chosen bring more elites (%d vs %d)" % [el.call(wc), el.call(plain)])
	# Famine
	var p: Dictionary = wc.players["1"]
	wc.curses = {"famine": 2}
	p["hp"] = 1; p["pot"] = 1; p["max_hp"] = 1000
	wc.set_input("1", 0.0, 0.0, false, true)
	var healed := int(p["hp"]) - 1
	var wf := _world(25, 4040); var pf: Dictionary = wf.players["1"]
	pf["hp"] = 1; pf["pot"] = 1; pf["max_hp"] = 1000
	wf.set_input("1", 0.0, 0.0, false, true)
	_assert(healed < int(pf["hp"]) - 1, "Famine makes potions heal less (%d vs %d)" % [healed, int(pf["hp"]) - 1])
	# Gloom
	var sg := wf.sight(pf)
	wf.curses = {"gloom": 1}
	_assert(wf.sight(pf) < sg or sg <= 3, "Gloom takes one step of sight")
	# Embers
	wf.curses = {"embers": 3}
	var zn := 0
	for i in 40:
		wf._spawn_minion("S", 5.5, 5.5)
		var e: Dictionary = wf.enemies[-1]; e["minion"] = false; e["hp"] = 0
		var before := wf.zones.size()
		wf._count_kill(e)
		if wf.zones.size() > before: zn += 1
	_assert(zn > 10 and zn < 40, "Embers sometimes leave fire (%d of 40)" % zn)

func test_rewards() -> void:
	var w := _world(25)
	_assert(is_equal_approx(Curses.drop_mult(w), 1.0) and is_equal_approx(Curses.gold_mult(w), 1.0), "no Heat, no bonus")
	w.curses = {"iron": 3, "fury": 2}
	_assert(Curses.heat(w) == 5, "Heat is the sum of the stacks")
	_assert(is_equal_approx(Curses.drop_mult(w), 1.5) and is_equal_approx(Curses.gold_mult(w), 1.6), "Heat 5 pays +50% loot and +60% gold")
	var p: Dictionary = w.players["1"]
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
	_assert(g_hot > g_cold, "a kill pays more gold with Heat (%d vs %d)" % [g_hot, g_cold])

func test_save_net() -> void:
	var w := _world(25)
	w.curses = {"horde": 2, "gloom": 1}
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(Curses.heat(w2) == 3 and Curses.stacks(w2, "horde") == 2, "curses survive a save (through JSON)")
	var n := w.to_net(true)
	var w3 := World.new(); w3.init_game(1, "ENDLESS"); w3.add_player("1", "Solo", "Warrior")
	w3.map_rev = int(n["rev"]); w3.apply_net(n)
	_assert(Curses.heat(w3) == 3, "curses go over the network")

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
	for fl in range(10, 160, 5):
		w.floor_num = fl; w.gen_floor()
		var s := _sigils(w)
		if not s.is_empty():
			_stand(w, s[fl % s.size()]); w.use_door("1")
		for i in 160: w.tick(0.05)
		p["hp"] = int(p["max_hp"]); p["alive"] = true
	print("  soak: Heat %d after floor 155, %s" % [Curses.heat(w), Curses.badge(w)])
	_assert(Curses.heat(w) >= 12, "a sigil taken in every sanctuary")
