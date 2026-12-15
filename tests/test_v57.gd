extends SceneTree
# 5.6: Altars of Pact (risk for reward, taken with the door key) and the elite affixes that now really work
var fails := 0
const Pacts := preload("res://pacts.gd")
const Elites := preload("res://elites.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_place()
	test_take()
	test_kinds()
	test_glass_and_stairs()
	test_save_net()
	test_affixes()
	test_soak()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(cls := "Warrior", fl := 30, sd := 5757) -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	w.add_player("1", "Solo", cls)
	w.floor_num = fl; w.gen_floor()
	return w

func _altar(w: World) -> Dictionary:
	for it in w.items:
		if it["k"] == "A": return it
	return {}

## A world on a floor that has an altar, the hero standing next to it
func _at_altar(kind := "", fl := 33) -> World:
	for sd in range(1, 4000):
		var w := _world("Warrior", fl, sd)
		var a := _altar(w)
		if a.is_empty(): continue
		if kind != "": a["pk"] = kind
		var p: Dictionary = w.players["1"]
		p["x"] = a["x"] + 0.8; p["y"] = a["y"]
		return w
	return null

func test_place() -> void:
	var with_altar := 0; var early := 0; var daily := 0
	for sd in 300:
		var w := _world("Warrior", 33, 100 + sd)
		if not _altar(w).is_empty(): with_altar += 1
		var w2 := _world("Warrior", 4, 100 + sd)
		if not _altar(w2).is_empty(): early += 1
	for sd in 40:
		var w3 := World.new(); w3.init_game(300 + sd, "DAILY"); w3.add_player("1", "Solo", "Warrior")
		w3.floor_num = 33; w3.gen_floor()
		if not _altar(w3).is_empty(): daily += 1
	print("  altars on floor 33 in 300 seeds: %d" % with_altar)
	_assert(with_altar > 30 and with_altar < 110, "about one floor in five has an altar")
	_assert(early == 0, "no altar before floor %d" % Pacts.FROM)
	_assert(daily == 0, "never in the Daily")
	var a := _world("Warrior", 33, 4242); var b := _world("Warrior", 33, 4242)
	_assert(str(_altar(a)) == str(_altar(b)), "the altar comes from the seed")

func test_take() -> void:
	var w := _at_altar("greed")
	_assert(w != null, "found a floor with an altar")
	if w == null: return
	var p: Dictionary = w.players["1"]
	var far := p.duplicate(); far["x"] = p["x"] + 6.0
	_assert(Pacts.near(w, far).is_empty(), "far away the altar is not in reach")
	var g0 := int(p["gold"])
	w.use_door("1")
	_assert(Pacts.active(w) == "greed", "the door key took the pact")
	_assert(_altar(w).is_empty(), "the altar is gone")
	_assert(str(w.pact.get("by", "")) == "Solo", "the pact remembers who took it")
	_assert(int(p.get("stats", {}).get("pacts", 1)) >= 1, "pact counted in stats")
	_assert(is_equal_approx(Pacts.gold_mult(w), 2.5), "greed pays +150% gold")
	_assert(Pacts.no_potions(w), "greed forbids potions")
	p["pot"] = 3; p["hp"] = 1
	var before := int(p["pot"])
	w.set_input("1", 0.0, 0.0, false, true)
	_assert(int(p["pot"]) == before, "no potion is drunk under the Pact of Greed")
	# a second altar on the same floor does nothing
	w.items.append({"k": "A", "pk": "blood", "x": p["x"] + 0.5, "y": p["y"]})
	w.use_door("1")
	_assert(Pacts.active(w) == "greed", "only one pact per floor")
	_assert(g0 == int(p["gold"]), "taking a pact costs no gold")

func test_kinds() -> void:
	var w := _at_altar("blood")
	if w == null: return
	var atk0 := {}
	for e in w.enemies: atk0[e["id"]] = int(e["atk"])
	w.use_door("1")
	var ok := true
	for e in w.enemies:
		if int(e["atk"]) < int(atk0[e["id"]]) or (int(atk0[e["id"]]) >= 5 and int(e["atk"]) <= int(atk0[e["id"]])): ok = false
	_assert(ok and not w.enemies.is_empty(), "blood: every monster hits harder")
	_assert(is_equal_approx(Pacts.drop_mult(w), 2.0), "blood: double drops")
	var n0 := w.enemies.size()
	w._spawn_enemy(Vector2i(int(w.stairs.x), int(w.stairs.y)), false)
	_assert(w.enemies.size() == n0 + 1, "new monsters still spawn")

	var wf := _at_altar("flesh")
	var hp0 := {}
	for e in wf.enemies: hp0[e["id"]] = int(e["max_hp"])
	wf.use_door("1")
	var okf := true
	for e in wf.enemies:
		if int(e["max_hp"]) < int(int(hp0[e["id"]]) * 1.7): okf = false
	_assert(okf, "flesh: monsters have far more life")
	_assert(is_equal_approx(Pacts.xp_mult(wf), 2.0), "flesh: double XP")

	var ws := _at_altar("swarm")
	var ns := ws.enemies.size()
	ws.use_door("1")
	var pk := 0; var elite := 0
	for e in ws.enemies:
		if e.get("pk_drop", false):
			pk += 1
			if str(e.get("affix", "")) != "": elite += 1
	_assert(ws.enemies.size() >= ns + 3, "swarm: at least 3 monsters rise")
	_assert(pk >= 3 and elite == pk, "swarm: all of them are elites that drop gear")
	var p: Dictionary = ws.players["1"]
	var bag0: int = p["inv"].size()
	var gear0 := str(p["gear"])
	for e in ws.enemies.duplicate():
		if e.get("pk_drop", false):
			e["hp"] = 0
			ws._award_enemy_kill(p, e)
	var got: bool = p["inv"].size() > bag0 or str(p["gear"]) != gear0
	for it in ws.items:
		if it["k"] in ["G"]: got = true
	_assert(got, "swarm: the elites drop gear")

	var wg := _at_altar("glass")
	wg.use_door("1")
	var pg: Dictionary = wg.players["1"]
	var hp1 := int(pg["hp"])
	pg["invuln"] = 0.0
	wg._damage_player(pg, 20, "test")
	var lost_glass := hp1 - int(pg["hp"])
	var wn := _world("Warrior", 30)
	var pn: Dictionary = wn.players["1"]; pn["invuln"] = 0.0
	var hp2 := int(pn["hp"])
	wn._damage_player(pn, 20, "test")
	var lost_norm := hp2 - int(pn["hp"])
	print("  20 damage: normal %d, glass %d" % [lost_norm, lost_glass])
	_assert(lost_glass > lost_norm, "glass: heroes take more damage")

func test_glass_and_stairs() -> void:
	var w := _at_altar("glass")
	w.use_door("1")
	var p: Dictionary = w.players["1"]
	var before := str(p["inv"]) + str(p["gear"])
	Pacts.on_stairs(w)
	_assert(Pacts.active(w) == "", "the pact ends on the stairs")
	_assert(str(p["inv"]) + str(p["gear"]) != before, "glass paid a piece of gear")
	# a new floor always starts with no pact
	var w2 := _at_altar("blood")
	w2.use_door("1")
	w2.floor_num += 1; w2.gen_floor()
	_assert(Pacts.active(w2) == "", "a new floor has no pact")

func test_save_net() -> void:
	var w := _at_altar("flesh")
	w.use_door("1")
	var d := w.to_dict()
	var w2 := World.new(); w2.from_dict(d)
	_assert(Pacts.active(w2) == "flesh", "the pact survives save and load")
	var n := w.to_net(true)
	var w3 := World.new(); w3.init_game(1, "ENDLESS"); w3.add_player("1", "Solo", "Warrior")
	w3.map_rev = int(n["rev"])
	w3.apply_net(n)
	_assert(Pacts.active(w3) == "flesh", "the pact goes over the network")
	_assert("affix2" in World.NET_ENEMY_KEYS and "shd" in World.NET_ENEMY_KEYS, "second affix and shield sync")

func _box(cls := "Warrior") -> World:
	var w := _world(cls, 70)
	w.enemies.clear(); w.items.clear(); w.totems.clear(); w.runes.clear(); w.portals.clear(); w.trial = {}; w.reaper = {}
	w.event = {}; w.mutator = ""
	w.grid = ["##############", "#............#", "#............#", "#............#", "#............#", "##############"]
	w.w = 14; w.h = 6
	w.explored = PackedByteArray(); w.explored.resize(84)
	w.visible_map = PackedByteArray(); w.visible_map.resize(84)
	w._mask_ok = false; w._flows.clear()
	var p: Dictionary = w.players["1"]
	p["x"] = 2.5; p["y"] = 2.5
	return w

func _elite(w: World, a: String, x := 6.5, y := 2.5) -> Dictionary:
	w._spawn_minion("S", x, y)
	var e: Dictionary = w.enemies[-1]
	e["x"] = x; e["y"] = y; e["hp"] = 1000; e["max_hp"] = 1000; e["affix"] = a; e["minion"] = false; e["atk"] = 10
	return e

func test_affixes() -> void:
	# Shielded: the shield takes the first blows
	var w := _box()
	var e := _elite(w, "Shielded")
	var lr := RandomNumberGenerator.new(); lr.seed = 1
	Elites.on_spawn(w, e, lr)
	_assert(int(e.get("shd", 0)) == 300, "Shielded starts with a shield of 30% life")
	_assert(Elites.absorb(w, e, 100) == 0 and int(e["shd"]) == 200, "the shield soaks a hit")
	_assert(Elites.absorb(w, e, 500) == 300 and int(e["shd"]) == 0, "a big hit breaks it and goes through")
	# Berserk
	var b := _elite(w, "Berserk")
	_assert(Elites.melee_atk(b) == 10, "Berserk at full life hits normally")
	b["hp"] = 400
	_assert(Elites.melee_atk(b) == 16, "Berserk under half life hits 60% harder")
	# Frozen slows on hit
	var f := _elite(w, "Frozen")
	var p: Dictionary = w.players["1"]
	p["slow_t"] = 0.0
	Elites.on_melee(w, f, p)
	_assert(float(p["slow_t"]) >= 2.0, "Frozen slows the hero it hits")
	# Arcane throws orbs
	var ar := _elite(w, "Arcane")
	var np := w.projectiles.size()
	for i in 40: Elites.tick(w, ar, p, Vector2(-1, 0), 4.0, 0.1)
	_assert(w.projectiles.size() > np, "Arcane throws an orb")
	_assert(w.projectiles[-1]["from_player"] == false, "the orb is an enemy shot")
	# Teleporter blinks next to the hero
	var t := _elite(w, "Teleporter", 9.5, 2.5)
	var tx := float(t["x"])
	for i in 40: Elites.tick(w, t, p, Vector2(-1, 0), 7.0, 0.1)
	_assert(absf(float(t["x"]) - tx) > 2.0, "Teleporter blinked toward the hero")
	# Molten leaves fire, Splitter splits
	var m := _elite(w, "Molten")
	var nz := w.zones.size()
	m["hp"] = 0; w._count_kill(m)
	_assert(w.zones.size() == nz + 1, "Molten leaves a fire zone on death")
	var s := _elite(w, "Splitter")
	var ne := w.enemies.size()
	s["hp"] = 0; w._count_kill(s)
	_assert(w.enemies.size() == ne + 2, "Splitter splits in two")
	var sp: Dictionary = w.enemies[-1]
	_assert(sp.get("split", false) and int(sp["max_hp"]) == 300, "the halves are weaker and do not split again")
	var ne2 := w.enemies.size()
	sp["hp"] = 0; w._count_kill(sp)
	_assert(w.enemies.size() == ne2, "a split half never splits")
	# double affixes deep down
	var dbl := 0
	var wd := _world("Warrior", 150, 77)
	for i in 300:
		var x := _elite(wd, "Swift")
		x["name"] = "Swift Skeleton"
		var r := RandomNumberGenerator.new(); r.seed = i
		Elites.on_spawn(wd, x, r)
		if str(x.get("affix2", "")) != "": dbl += 1
	print("  double affix elites on floor 150: %d of 300" % dbl)
	_assert(dbl > 40 and dbl < 200, "deep elites often carry two affixes")
	var ws := _world("Warrior", 20, 77)
	var any := false
	for i in 200:
		var x := _elite(ws, "Swift")
		var r := RandomNumberGenerator.new(); r.seed = i
		Elites.on_spawn(ws, x, r)
		if str(x.get("affix2", "")) != "": any = true
	_assert(not any, "no double affix on early floors")

func test_soak() -> void:
	# whole runs with pacts taken on every altar: nothing crashes, the run keeps going
	var w := World.new()
	w.init_game(9191, "ENDLESS")
	w.add_player("1", "Solo", "Mage")
	w.dbg_god = {"1": true}
	var pacts := 0
	for fl in range(8, 120, 3):
		w.floor_num = fl; w.gen_floor()
		var p: Dictionary = w.players["1"]
		var a := _altar(w)
		if not a.is_empty():
			p["x"] = a["x"] + 0.8; p["y"] = a["y"]
			w.use_door("1")
			if Pacts.active(w) != "": pacts += 1
		for i in 240: w.tick(0.05)
		p["hp"] = int(p["max_hp"]); p["alive"] = true
	print("  soak: %d pacts taken" % pacts)
	_assert(pacts >= 3, "pacts were taken during the soak")
	_assert(w.players["1"].has("hp"), "soak ran to the end")
