extends SceneTree
# 5.21.0 dark wishes (Death Wish, Lifeless Void) at the bottom of Hard and Endless sanctuaries, and the
# party vote on every sigil in multiplayer.
const Curses := preload("res://curses.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_place()
	test_bind_solo()
	test_chances()
	test_bosses()
	test_pierce()
	test_tribute()
	test_vote()
	test_sync()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _sanct(mode: String, fl := 20, n := 1) -> World:
	var w := World.new(); w.init_game(4242, mode)
	for i in n: w.add_player(str(i + 1), "Hero%d" % (i + 1), "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

func _wish(w: World, k: String) -> Dictionary:
	for it in w.items:
		if it["k"] == "K" and str(it.get("ck", "")) == k: return it
	return {}

func _stand(w: World, pid: String, it: Dictionary) -> void:
	w.players[pid]["x"] = float(it["x"]); w.players[pid]["y"] = float(it["y"])

func test_place() -> void:
	for mode in ["ENDLESS", "HARD"]:
		var w := _sanct(mode)
		var dw := _wish(w, "deathwish"); var lv := _wish(w, "lifeless")
		_assert(not dw.is_empty() and not lv.is_empty(), "%s sanctuary offers both wishes" % mode)
		if dw.is_empty() or lv.is_empty(): continue
		_assert(float(dw["y"]) > w.h * 0.6 and float(lv["y"]) > w.h * 0.6 and float(dw["x"]) < w.mkt_w + (w.w - w.mkt_w) * 0.3 and float(lv["x"]) > w.mkt_w + (w.w - w.mkt_w) * 0.7, "%s wishes stand in the bottom corners (%.1f,%.1f) (%.1f,%.1f)" % [mode, dw["x"], dw["y"], lv["x"], lv["y"]])
		_assert(w._tile(int(dw["x"]), int(dw["y"])) == "." and w._tile(int(lv["x"]), int(lv["y"])) == ".", "%s wishes stand on open floor" % mode)
		var sig := w.items.filter(func(it): return it["k"] == "K" and not Curses.is_wish(str(it["ck"])))
		_assert(sig.size() == 5, "%s still five normal sigils" % mode)
	for mode in ["TRIAL", "DAILY"]:
		var w := _sanct(mode)
		_assert(_wish(w, "deathwish").is_empty() and _wish(w, "lifeless").is_empty(), "%s has no wishes" % mode)

func test_bind_solo() -> void:
	var w := _sanct("ENDLESS")
	var it := _wish(w, "deathwish"); _stand(w, "1", it)
	_assert(w.can_interact(w.players["1"]), "the door key works on the wish")
	w.use_door("1")
	_assert(Curses.has(w, "deathwish") and w.hell_wish == 1 and _wish(w, "deathwish").is_empty(), "solo: Death Wish binds at once, hell_wish 1")
	_assert(Curses.heat(w) == 0 and is_equal_approx(Curses.gold_mult(w), 1.0) and is_equal_approx(Curses.drop_mult(w), 1.0), "it pays no gold, XP or drops (heat %d)" % Curses.heat(w))
	var it2 := _wish(w, "lifeless"); _stand(w, "1", it2); w.use_door("1")
	_assert(w.void_wish == 1 and Curses.has(w, "lifeless"), "Lifeless Void binds, void_wish 1")
	var s0: Dictionary = w.items.filter(func(q): return q["k"] == "K")[0]
	_stand(w, "1", s0); w.use_door("1")
	_assert(Curses.heat(w) == 1, "a normal curse on top counts heat 1, the wishes do not")

func _rate(mode: String, hw: int, vw: int, void_k: bool) -> float:
	var hits := 0; var n := 0
	for sd in 400:
		var w := World.new(); w.init_game(1000 + sd, mode)
		w.hell_wish = hw; w.void_wish = vw
		for fl in ([81, 91] if void_k else [51, 61, 71]):
			n += 1
			if (w.is_void(fl) if void_k else w.is_hell(fl)): hits += 1
	return float(hits) / n

func test_chances() -> void:
	var h0 := _rate("ENDLESS", 0, 0, false); var h3 := _rate("ENDLESS", 3, 0, false); var h20 := _rate("ENDLESS", 20, 0, false)
	print("  Endless Hell: none %.1f%%, 3 wishes %.1f%%, 20 wishes %.1f%%" % [h0 * 100, h3 * 100, h20 * 100])
	_assert(h0 < 0.08 and h3 > 0.25 and h3 < 0.42, "three Death Wishes lift Hell from about 3% to about 33%")
	_assert(h20 > 0.85 and h20 < 0.995, "stacked past 100% it is almost certain, never sure (cap 95%)")
	var v0 := _rate("ENDLESS", 0, 0, true); var v5 := _rate("ENDLESS", 0, 5, true)
	print("  Endless Void: none %.1f%%, 5 wishes %.1f%%" % [v0 * 100, v5 * 100])
	_assert(v0 < 0.04 and v5 > 0.4 and v5 < 0.62, "five Lifeless Voids lift the Void from 1% to about 51%")
	var w := World.new(); w.init_game(5, "ENDLESS"); w.void_wish = 9
	_assert(not w.is_void(71) and not w.is_void(80), "the Void still never comes before floor 81")
	w.hell_wish = 9
	_assert(not w.is_hell(49) and not w.is_hell(50), "Hell still never comes before floor 51")

func test_bosses() -> void:
	var w := _sanct("ENDLESS", 20)
	w.curses = {"deathwish": 1}
	var n0 := 0
	for fl in [21, 22, 23]:
		w.floor_num = fl; w.gen_floor()
		var b := w.enemies.filter(func(e): return e["k"] == "B")
		var dw := b.filter(func(e): return e.get("dw", false) and str(e["name"]).begins_with(Curses.BOUND_PREFIX))
		print("  F%d bosses %d, Deathbound %d" % [fl, b.size(), dw.size()])
		if b.size() >= 3 and dw.size() == b.size(): n0 += 1
	_assert(n0 == 3, "every floor has three Deathbound bosses")
	var plain := w.enemies.filter(func(e): return e["k"] != "B" and e.get("dw", false))
	_assert(plain.is_empty(), "plain monsters are not Deathbound")

func test_pierce() -> void:
	var w := World.new(); w.init_game(9, "ENDLESS"); w.add_player("1", "Tank", "Warrior")
	var p: Dictionary = w.players["1"]
	p["def"] = 400; p["max_hp"] = 100000; p["hp"] = 100000
	p["invuln"] = 0.0; w._damage_player(p, 500, "Boss"); var plain := 100000 - int(p["hp"])
	p["hp"] = 100000; p["invuln"] = 0.0; w._pierce = true; w._damage_player(p, 500, "Boss"); var pierced := 100000 - int(p["hp"])
	print("  500 raw vs def 400: plain %d, Deathbound %d" % [plain, pierced])
	_assert(pierced == 500 and plain < 200, "a Deathbound blow ignores armor and the tank's guard")
	_assert(not w._pierce, "the mark is used once")
	p["hp"] = 100000; p["invuln"] = 0.0; p["ward_t"] = 5.0; p["prot_t"] = 5.0; w._pierce = true; w._damage_player(p, 500, "Boss")
	var buffed := 100000 - int(p["hp"])
	_assert(buffed < 500 and buffed >= 300, "spell buffs of the party still protect (%d)" % buffed)
	# the mark rides on shots and circles made by a Deathbound boss
	var w2 := _sanct("ENDLESS", 20); w2.curses = {"deathwish": 1}; w2.floor_num = 21; w2.gen_floor()
	w2.projectiles.clear(); w2.zones.clear()
	w2._dw_flush(); w2._dw_e = true
	w2.projectiles.append({"x": 1.0, "y": 1.0, "vx": 0.0, "vy": 0.0, "dmg": 5, "t": 1.0, "from_player": false, "col": "enemy"})
	var bp: Dictionary = w2.enemies.filter(func(e): return e["k"] == "B")[0]
	w2._add_zone(Vector2(bp["x"], bp["y"]), 1.0, 1.0, 5)
	w2._dw_flush()
	w2.projectiles.append({"x": 1.0, "y": 1.0, "vx": 0.0, "vy": 0.0, "dmg": 5, "t": 1.0, "from_player": false, "col": "enemy"})
	w2._dw_flush()
	_assert(w2.projectiles[0].get("dw", false) and w2.zones[0].get("dw", false) and not w2.projectiles[1].get("dw", false), "shots and circles of a Deathbound boss carry its mark, others do not")

func test_tribute() -> void:
	var w := _sanct("ENDLESS", 20)
	w.curses = {"deathwish": 1, "lifeless": 1}; w.hell_wish = 2; w.void_wish = 1
	var g0 := int(w.players["1"]["gold"]); var items0: int = w.players["1"]["inv"].size()
	w.floor_num = 30; w.gen_floor()
	_assert(w.curses.is_empty(), "the wishes lift in the next sanctuary")
	_assert(int(w.players["1"]["gold"]) == g0 and w.players["1"]["inv"].size() == items0, "they pay no Tribute")
	_assert(w.hell_wish == 2 and w.void_wish == 1, "their chance stays for the whole run")

func test_vote() -> void:
	var w := _sanct("ENDLESS", 20, 2)
	var it := _wish(w, "deathwish"); _stand(w, "1", it)
	w.use_door("1")
	_assert(not Curses.has(w, "deathwish") and str(w.curse_vote.get("k", "")) == "deathwish", "two heroes: the sigil asks for a vote")
	_stand(w, "2", it); w.use_door("2")
	_assert(w.curse_vote.get("yes", []).size() == 1, "a second use while voting starts nothing new")
	Curses.vote(w, "2", false)
	_assert(w.curse_vote.is_empty() and not Curses.has(w, "deathwish") and not _wish(w, "deathwish").is_empty() and not w.vote_out.get("ok", true), "1 yes 1 no: refused, the sigil stays")
	_stand(w, "1", it); w.use_door("1"); Curses.vote(w, "2", true)
	_assert(Curses.has(w, "deathwish") and w.hell_wish == 1 and w.vote_out.get("ok", false), "both yes: bound")
	# three heroes: two yes is enough at once
	var w3 := _sanct("ENDLESS", 20, 3)
	var s3: Dictionary = w3.items.filter(func(q): return q["k"] == "K" and not Curses.is_wish(str(q["ck"])))[0]
	_stand(w3, "1", s3); w3.use_door("1"); Curses.vote(w3, "2", true)
	_assert(Curses.heat(w3) == 1 and w3.curse_vote.is_empty(), "three heroes: 2 yes binds without waiting for the third")
	var s4: Dictionary = w3.items.filter(func(q): return q["k"] == "K" and not Curses.is_wish(str(q["ck"])))[0]
	_stand(w3, "1", s4); w3.use_door("1"); Curses.vote(w3, "2", false); Curses.vote(w3, "3", false)
	_assert(Curses.heat(w3) == 1, "three heroes: 1 yes 2 no refuses")
	Curses.vote(w3, "3", true)
	_assert(Curses.heat(w3) == 1, "a vote with no vote open does nothing")
	# time runs out: the votes cast decide
	var wt := _sanct("ENDLESS", 20, 2)
	var st: Dictionary = wt.items.filter(func(q): return q["k"] == "K" and not Curses.is_wish(str(q["ck"])))[0]
	_stand(wt, "1", st); wt.use_door("1")
	wt.time_s += Curses.VOTE_T - 1.0; Curses.vote_tick(wt)
	_assert(not wt.curse_vote.is_empty(), "the vote waits for the friend")
	wt.time_s += 2.0; Curses.vote_tick(wt)
	_assert(wt.curse_vote.is_empty() and Curses.heat(wt) == 1, "the friend never voted: 1 yes 0 no binds when the time is up")
	Curses.vote(wt, "2", true)
	# leaving the sanctuary drops an open vote
	var s5: Dictionary = wt.items.filter(func(q): return q["k"] == "K")[0]
	_stand(wt, "1", s5); wt.use_door("1"); wt.floor_num = 21; wt.gen_floor(); Curses.vote_tick(wt)
	_assert(wt.curse_vote.is_empty(), "an open vote ends when the party leaves the sanctuary")

func test_sync() -> void:
	var w := _sanct("ENDLESS", 20, 2)
	w.hell_wish = 3; w.void_wish = 2
	var it := _wish(w, "lifeless"); _stand(w, "1", it); w.use_door("1")
	var g := World.new(); g.from_dict(w.to_dict())
	_assert(g.hell_wish == 3 and g.void_wish == 2, "saves and the full map carry the wishes")
	g.apply_net(w.to_net(true))
	_assert(str(g.curse_vote.get("k", "")) == "lifeless" and g.hell_wish == 3, "guests see the open vote and the wishes")
	_assert(g.is_hell(61) == w.is_hell(61) and g.is_void(91) == w.is_void(91), "host and guest agree on Hell and the Void")
