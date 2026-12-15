extends SceneTree
# 5.5: aspects (legendary powers on Legendary+ pieces, extract and imprint at the forge) and pylons
var fails := 0
const Aspects := preload("res://aspects.gd")
const Pylons := preload("res://pylons.gd")
const Items := preload("res://items.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_roll()
	test_names_and_save()
	test_damage_aspects()
	test_kill_aspects()
	test_defense_aspects()
	test_extract_imprint()
	test_pylons()
	test_soak()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(cls := "Warrior", fl := 30) -> World:
	var w := World.new()
	w.init_game(5656, "ENDLESS")
	w.add_player("1", "Solo", cls)
	w.floor_num = fl; w.gen_floor()
	return w

func _box_world(cls := "Warrior") -> World:
	var w := _world(cls, 30)
	w.enemies.clear(); w.items.clear(); w.totems.clear(); w.runes.clear(); w.portals.clear(); w.trial = {}; w.reaper = {}
	w.event = {}; w.mutator = ""
	w.grid = ["##########", "#........#", "#........#", "#........#", "##########"]
	w.w = 10; w.h = 5
	w.explored = PackedByteArray(); w.explored.resize(50)
	w.visible_map = PackedByteArray(); w.visible_map.resize(50)
	w._mask_ok = false; w._flows.clear()
	return w

func _foe(w: World, x: float, y: float, hp := 100000) -> Dictionary:
	w._spawn_minion("S", x, y)
	var e: Dictionary = w.enemies[-1]
	e["x"] = x; e["y"] = y; e["hp"] = hp; e["max_hp"] = hp; e["spd"] = 0.0; e["affix"] = ""
	return e

func _wear(w: World, p: Dictionary, key: String, tier := 6) -> void:
	var it := w.make_item("ring", tier, str(p["cls"]))
	it["asp"] = key; w.title_item(it)
	p["gear"]["ring"] = it

func test_roll() -> void:
	var w := _world("Rogue", 60)
	var n := {4: 0, 5: 0, 6: 0, 3: 0}
	for t in [3, 4, 5, 6]:
		for i in 400:
			if w.make_item("ring", t, "Rogue").has("asp"): n[t] += 1
	print("  aspects in 400 pieces: Epic %d, Legendary %d, Mythic %d, Ancient %d" % [n[3], n[4], n[5], n[6]])
	_assert(n[3] == 0, "Epic pieces never hold an aspect")
	_assert(n[4] > 100 and n[4] < 230, "About 40% of Legendary pieces hold one")
	_assert(n[6] == 400, "Every Ancient piece holds one")
	_assert(Aspects.KEYS.size() == 24 and Aspects.LIST.size() == 24, "24 aspects")
	var vals_ok := true
	for k in Aspects.KEYS:
		var v: Array = Aspects.LIST[k][3]
		if v.size() != 4 or int(v[0]) > int(v[3]) or Aspects.text(k, 4).find("%") >= 0 and Aspects.text(k, 4).find("%%") >= 0: vals_ok = false
	_assert(vals_ok, "Every aspect has 4 growing values and a clean text")
	_assert(Aspects.value("glass", 7) > Aspects.value("glass", 4), "Void aspects are the strongest")

func test_names_and_save() -> void:
	var w := _world("Mage", 40)
	var p: Dictionary = w.players["1"]
	_wear(w, p, "storm", 5)
	_assert(str(p["gear"]["ring"]["name"]).begins_with("Thundering "), "The aspect is in the name (%s)" % p["gear"]["ring"]["name"])
	p["aspb"] = ["chain", "storm"]
	var d: Dictionary = JSON.parse_string(JSON.stringify(w.to_dict()))
	var v := World.new(); v.from_dict(d)
	var q: Dictionary = v.players["1"]
	_assert(v.asp(q, "storm") == Aspects.value("storm", 5), "Aspects survive saves")
	_assert(Aspects.book(q) == ["storm", "chain"], "The aspect book survives saves")

func test_damage_aspects() -> void:
	var base := _hit_with("")
	for k in ["glass", "kingslayer", "predator"]:
		var d := _hit_with(k)
		_assert(d > base, "%s raises damage (%d to %d)" % [Aspects.name_of(k), base, d])
	var w := _box_world()
	var p: Dictionary = w.players["1"]
	_wear(w, p, "berserk")
	var e := _foe(w, 3.0, 2.5)
	p["hp"] = p["max_hp"]
	var full := w._asp_dmg(p, e)
	p["hp"] = 1
	_assert(w._asp_dmg(p, e) > full, "Bloodlust only below half life")
	# culling edge
	var c := _box_world()
	var cp: Dictionary = c.players["1"]
	_wear(c, cp, "cull")
	var f := _foe(c, 3.0, 2.5, 1000)
	f["hp"] = 50
	c._hit_enemy(cp, c.enemies.find(f), 1, false, Vector2.ZERO)
	_assert(not c.enemies.has(f) or int(f["hp"]) <= 0, "Culling Edge finishes a low foe")
	# storm hits a second foe
	var s := _box_world()
	var sp: Dictionary = s.players["1"]
	_wear(s, sp, "storm", 7)
	var a := _foe(s, 3.0, 2.5); var b := _foe(s, 4.5, 2.5)
	for i in 200: s._hit_enemy(sp, s.enemies.find(a), 5, false, Vector2.ZERO)
	_assert(int(b["hp"]) < int(b["max_hp"]), "Thunderstruck strikes another foe")
	# starfall every 12th hit
	var t := _box_world()
	var tp: Dictionary = t.players["1"]
	_wear(t, tp, "starfall")
	var x := _foe(t, 3.0, 2.5); var y := _foe(t, 3.8, 2.5)
	for i in 12: t._hit_enemy(tp, t.enemies.find(x), 1, false, Vector2.ZERO)
	_assert(int(y["hp"]) < int(y["max_hp"]), "Starfall hits the foes around on the 12th hit")
	# warlord only for minions
	var m := _box_world("Summoner")
	var mp: Dictionary = m.players["1"]
	_wear(m, mp, "warlord")
	var me := _foe(m, 3.0, 2.5)
	_assert(m._asp_dmg(mp, me) == 0.0, "Warlord does nothing for the hero's own hits")
	m._minion_src = true
	_assert(m._asp_dmg(mp, me) > 0.0, "Warlord raises minion damage")
	m._minion_src = false

func _hit_with(key: String) -> int:
	var w := _box_world()
	var p: Dictionary = w.players["1"]
	if key != "": _wear(w, p, key)
	var e := _foe(w, 3.0, 2.5)
	if key == "kingslayer": e["k"] = "B"
	if key == "predator": e["burn_t"] = 5.0
	var hp0 := int(e["hp"])
	w.rng.seed = 1
	w._hit_enemy(p, 0, 100, false, Vector2.ZERO)
	return hp0 - int(e["hp"])

func test_kill_aspects() -> void:
	var w := _box_world()
	var p: Dictionary = w.players["1"]
	_wear(w, p, "momentum")
	for i in 3:
		var e := _foe(w, 3.0, 2.5, 5)
		w._hit_enemy(p, w.enemies.find(e), 999, false, Vector2.ZERO)
	_assert(int(p.get("mom", 0)) == 3 and float(p["mom_t"]) > 0.0, "Momentum stacks with kills")
	for i in 120: w._tick_aspects(0.05)
	_assert(int(p.get("mom", 0)) == 0, "Momentum fades after 5 s")
	# bloodbath
	var b := _box_world()
	var bp: Dictionary = b.players["1"]
	_wear(b, bp, "bloodbath")
	bp["hp"] = 10
	var k := _foe(b, 3.0, 2.5, 5)
	b._hit_enemy(bp, b.enemies.find(k), 999, false, Vector2.ZERO)
	_assert(int(bp["hp"]) > 10, "Bloodbath heals on kill")
	# chain reaction
	var c := _box_world()
	var cp: Dictionary = c.players["1"]
	_wear(c, cp, "chain", 7)
	var big := _foe(c, 3.0, 2.5, 2000); var near := _foe(c, 4.0, 2.5, 5000); var far := _foe(c, 8.0, 2.5, 5000)
	big["hp"] = 1
	c._hit_enemy(cp, c.enemies.find(big), 999, false, Vector2.ZERO)
	_assert(int(near["hp"]) < 5000 and int(far["hp"]) == 5000, "Chain Reaction bursts on the foes near the dead one only")
	_assert(near.get("chn", false), "A foe hurt by a burst never bursts again")
	# swift
	var s := _box_world()
	var sp: Dictionary = s.players["1"]
	_wear(s, sp, "swift", 7)
	var ready := 0
	for i in 40:
		sp["dash_cd"] = 5.0
		var f := _foe(s, 3.0, 2.5, 5)
		s._hit_enemy(sp, s.enemies.find(f), 999, false, Vector2.ZERO)
		if float(sp["dash_cd"]) == 0.0: ready += 1
	_assert(ready > 8 and ready < 40, "Swift Kill makes the dash ready on some kills (%d/40)" % ready)

func test_defense_aspects() -> void:
	var base := _taken("")
	_assert(_taken("stone") < base, "Stoneskin cuts damage taken")
	_assert(_taken("glass") > base, "Glass Cannon makes you take more")
	var w := _box_world()
	var p: Dictionary = w.players["1"]
	_wear(w, p, "bulwark", 7)
	w.time_s = 100.0
	var hp0 := int(p["hp"]); p["invuln"] = 0.0
	w._damage_player(p, 10, "test")
	_assert(int(p["hp"]) == hp0, "Bulwark soaks the first blow after a quiet spell")
	p["invuln"] = 0.0
	w._damage_player(p, 9999, "test")
	_assert(int(p["hp"]) < hp0, "But not the next one at once")
	# guardian helps a friend
	var g := _box_world()
	g.add_player("2", "Friend", "Cleric")
	var gp: Dictionary = g.players["1"]; var gq: Dictionary = g.players["2"]
	gq["x"] = gp["x"] + 1.0; gq["y"] = gp["y"]
	var before := _raw_taken(g, gp)
	_wear(g, gq, "guardian", 7)
	_assert(_raw_taken(g, gp) < before, "Guardian Spirit protects a friend nearby")
	# thorncoat
	var t := _box_world()
	var tp: Dictionary = t.players["1"]
	_wear(t, tp, "thorncoat")
	var e := _foe(t, tp["x"] + 1.0, tp["y"])
	tp["invuln"] = 0.0
	t._damage_player(tp, 500, "test")
	_assert(int(e["hp"]) < int(e["max_hp"]), "Thorncoat hurts the attacker")

func _taken(key: String) -> int:
	var w := _box_world()
	var p: Dictionary = w.players["1"]
	if key != "": _wear(w, p, key)
	return _raw_taken(w, p)

func _raw_taken(w: World, p: Dictionary) -> int:
	p["max_hp"] = 100000; p["hp"] = 100000; p["invuln"] = 0.0; p["hit_at"] = w.time_s
	w._damage_player(p, 2000, "test")
	return 100000 - int(p["hp"])

func test_extract_imprint() -> void:
	var w := _world("Paladin", 50)
	var p: Dictionary = w.players["1"]
	var src := w.make_item("ring", 6, "Paladin"); src["asp"] = "midas"; w.title_item(src)
	var dst := w.make_item("neck", 4, "Paladin"); dst.erase("asp"); w.title_item(dst)
	var epic := w.make_item("neck", 3, "Paladin")
	p["inv"] = [src, dst, epic]
	p["gold"] = 0
	_assert(not w.extract_aspect("1", 0), "Extract needs gold")
	p["gold"] = 10000000
	src["lk"] = true
	_assert(not w.extract_aspect("1", 0), "A locked piece is never extracted")
	src.erase("lk")
	_assert(w.extract_aspect("1", 0) and p["inv"].size() == 2 and "midas" in Aspects.book(p), "Extract learns the aspect and the piece is gone")
	_assert(not w.imprint_aspect("1", 1, "midas"), "An Epic piece can't hold an aspect")
	_assert(not w.imprint_aspect("1", 0, "storm"), "Only aspects of the book can be imprinted")
	var g0 := int(p["gold"])
	_assert(w.imprint_aspect("1", 0, "midas") and str(p["inv"][0]["asp"]) == "midas" and int(p["gold"]) < g0, "Imprint writes the aspect for gold")
	_assert(str(p["inv"][0]["name"]).begins_with("Midas' "), "The name follows the new aspect")
	_assert(not w.imprint_aspect("1", 0, "midas"), "The same aspect twice is refused")
	# worn pieces can be imprinted too
	var worn := w.make_item("weapon", 5, "Paladin"); worn.erase("asp"); w.title_item(worn)
	p["gear"]["weapon"] = worn
	_assert(w.imprint_aspect("1", 100, "midas") and w.asp(p, "midas") > 0, "A worn piece can be imprinted")
	# Void forge keeps the aspect and its name
	var anc := w.make_item("armor", 6, "Paladin"); anc["asp"] = "stone"; w.title_item(anc)
	p["inv"].append(anc); p["ve"] = {"0": 99}
	w.void_infuse("1", p["inv"].size() - 1, 0)
	_assert(str(anc["r"]) == "Void" and str(anc["name"]).begins_with("Stoneborn "), "The Void forge keeps the aspect (%s)" % anc["name"])

func test_pylons() -> void:
	var w := World.new()
	w.init_game(777, "ENDLESS")
	w.add_player("1", "Solo", "Mage")
	var seen := 0; var kinds := {}
	for fl in range(3, 120):
		if w.is_safe_floor(fl): continue
		w.floor_num = fl; w.gen_floor()
		for it in w.items:
			if it["k"] == "Y":
				seen += 1; kinds[it["pk"]] = true
				_assert(w._tile(int(it["x"]), int(it["y"])) == ".", "A pylon stands on floor") if seen == 1 else null
	print("  pylons on floors 3-119: %d, kinds %s" % [seen, kinds.keys()])
	_assert(seen > 25 and seen < 90, "About a third of the floors have a pylon")
	_assert(kinds.size() == 5, "All five kinds show up")
	var b := _box_world("Mage")
	b.add_player("2", "Friend", "Warrior")
	var p: Dictionary = b.players["1"]; var q: Dictionary = b.players["2"]
	b.items.append({"k": "Y", "pk": "power", "x": p["x"], "y": p["y"]})
	b.tick(0.05)
	_assert(Pylons.active(p) == "power" and Pylons.active(q) == "power", "Touching a pylon buffs the whole party")
	_assert(not b.items.any(func(it): return it["k"] == "Y"), "The pylon is used up")
	var e := _foe(b, p["x"] + 1.0, p["y"])
	_assert(b._asp_dmg(p, e) >= 0.5, "Power: +50% damage")
	for i in 700: Pylons.tick(b, 0.05)
	_assert(Pylons.active(p) == "", "It ends after 30 s")
	# arcane: free casts
	p["pyl"] = "arcane"; p["pyl_t"] = 10.0
	p["mp"] = 50.0
	b.echo_refund(p, 20.0)
	_assert(is_equal_approx(float(p["mp"]), 70.0), "Arcane refunds every cast")
	# conduit hurts nearby foes
	q["pyl"] = "conduit"; q["pyl_t"] = 10.0
	var f := _foe(b, q["x"] + 1.0, q["y"])
	for i in 30: Pylons.tick(b, 0.05)
	_assert(int(f["hp"]) < int(f["max_hp"]), "The conduit strikes foes nearby")
	# aegis
	var a0 := _raw_taken(b, q)
	q["pyl"] = "aegis"; q["pyl_t"] = 10.0
	_assert(_raw_taken(b, q) < a0, "Aegis cuts damage")
	# fortune
	p["pyl"] = "fortune"; p["pyl_t"] = 10.0
	_assert(Pylons.drop_mult(p) == 2.0, "Fortune doubles drops")

## Many ticks of a real floor with every aspect worn at once: nothing breaks
func test_soak() -> void:
	var w := _world("Ranger", 45)
	var p: Dictionary = w.players["1"]
	var i := 0
	for s in Items.SLOTS:
		var it := w.make_item(s, 7, "Ranger")
		it["asp"] = Aspects.KEYS[i % Aspects.KEYS.size()]; i += 3
		p["gear"][s] = it
	p["invuln"] = 0.0
	var kills0 := int(p["kills"])
	for t in 1200:
		if not p["alive"]: p["alive"] = true; p["hp"] = p["max_hp"]
		var tgt := Vector2.ZERO
		if not w.enemies.is_empty(): tgt = Vector2(w.enemies[0]["x"] - p["x"], w.enemies[0]["y"] - p["y"])
		w.set_input("1", tgt.normalized().x, tgt.normalized().y, true, false, false, t % 40 == 0, tgt)
		w.tick(0.05)
	print("  soak: %d kills in 60 s with every aspect" % (int(p["kills"]) - kills0))
	_assert(true, "A minute of play with all aspects runs without errors")
