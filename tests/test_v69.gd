extends SceneTree
# Deadly mutators, 5.17: from floor 10 the random mutator of a floor may be one of 16 deadly ones
# (mutators.gd). Same chance as before, never on boss floors, sanctuaries or in the Daily.
var fails := 0
const Muts := preload("res://mutators.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_pool()
	test_each()
	test_pandemonium()
	test_save_net()
	test_soak()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

## A real floor that rolled this mutator (searches the seeds)
func _with(m: String, fl := 22) -> World:
	for sd in 4000:
		var w := World.new(); w.init_game(sd, "ENDLESS"); w.add_player("1", "Solo", "Warrior")
		var p: Dictionary = w.players["1"]
		p["max_hp"] = 2000; p["hp"] = 2000; p["lv"] = 20
		w.floor_num = fl; w.gen_floor()
		if w.mutator == m: return w
	return null

func test_pool() -> void:
	var early := 0; var deadly := 0; var any := 0; var boss := 0; var daily := 0
	for sd in 400:
		var w := World.new(); w.init_game(sd, "ENDLESS"); w.add_player("1", "Solo", "Warrior")
		w.floor_num = 7; w.gen_floor()
		if Muts.is_deadly(w.mutator): early += 1
		w.floor_num = 23; w.gen_floor()
		if w.mutator != "": any += 1
		if Muts.is_deadly(w.mutator): deadly += 1
		w.floor_num = 25; w.gen_floor()
		if w.mutator != "": boss += 1
		var d := World.new(); d.init_game(sd, "DAILY"); d.add_player("1", "Solo", "Warrior")
		d.floor_num = 13; d.gen_floor()
		if Muts.is_deadly(d.mutator): daily += 1
	_assert(early == 0, "No deadly mutator before floor 10 (%d)" % early)
	_assert(any > 90 and any < 150, "The chance of a mutator stays near 30%% (%d of 400)" % any)
	_assert(deadly > any / 2, "From floor 10 most mutators are deadly ones (%d of %d)" % [deadly, any])
	_assert(boss == 0, "Boss floors never roll a mutator")
	_assert(daily == 0, "The Daily keeps its own mutators")
	var seen := {}
	for sd in 3000:
		var w := World.new(); w.init_game(sd, "ENDLESS"); w.add_player("1", "Solo", "Warrior")
		w.floor_num = 10 + sd % 80; w.gen_floor()
		if w.is_safe or w.is_boss_floor(w.floor_num): continue
		seen[w.mutator] = true
	_assert(Muts.KEYS.all(func(k): return seen.has(k)), "Every deadly mutator shows up (%d of %d)" % [Muts.KEYS.filter(func(k): return seen.has(k)).size(), Muts.KEYS.size()])
	for k in Muts.KEYS: _assert(World.MUTATORS.has(k) and str(World.MUTATORS[k]) != "", "%s has its rules text" % k)

func _foe(w: World) -> Dictionary:
	for e in w.enemies:
		if e["k"] != "B" and not e.get("minion", false) and not e.get("stk", false): return e
	return {}

func test_each() -> void:
	# Bloodmoon
	var w := _with("Bloodmoon")
	var e := _foe(w)
	e["hp"] = int(e["max_hp"]) / 4
	var h0 := int(e["hp"])
	w.Muts.on_enemy_melee(w, e)
	_assert(int(e["hp"]) > h0, "Bloodmoon heals a monster whose blow lands")
	# Vengeful and Splitter
	for m in ["Vengeful", "Splitter"]:
		w = _with(m)
		e = {}
		for o in w.enemies: # not the Splitter Jelly, it splits by itself
			if o["k"] != "B" and o["k"] != "J" and not o.get("minion", false) and not o.get("stk", false): e = o; break
		var n0 := w.enemies.size()
		var nm := w.enemies.filter(func(o): return o.get("minion", false)).size()
		w._award_enemy_kill(w.players["1"], e)
		var nm2 := w.enemies.filter(func(o): return o.get("minion", false)).size()
		_assert(nm2 - nm == (1 if m == "Vengeful" else 2), "%s: a slain monster leaves %d (%d -> %d)" % [m, nm2 - nm, n0, w.enemies.size()])
		if m == "Vengeful": _assert(str(w.enemies[-1]["name"]) == "Vengeful Spirit" and w.enemies[-1]["ai"] == "bomber", "The spirit is a fast bomber")
		var twin: Dictionary = w.enemies[-1]
		w._award_enemy_kill(w.players["1"], twin)
		_assert(w.enemies.filter(func(o): return o.get("minion", false)).size() == nm2, "%s: what it leaves never splits again" % m)
	# Thorns
	w = _with("Thorns")
	var p: Dictionary = w.players["1"]
	var hp0 := int(p["hp"])
	for i in w.enemies.size():
		if w.enemies[i]["k"] != "B": w._hit_enemy(p, i, 5000, false, Vector2.ZERO); break
	var lost := int(p.get("thb", 0.0)) # what Thorns took this second (life steal may heal some back)
	_assert(lost > 0 and lost <= int(hp0 * Muts.THORN_HIT) + 1, "Thorns bites back, at most 3%% of life a blow (%d)" % lost)
	for k in 20:
		for i in w.enemies.size():
			w.enemies[i]["hp"] = 999999; w._hit_enemy(p, i, 5000, false, Vector2.ZERO); break
	_assert(int(p.get("thb", 0.0)) <= int(hp0 * Muts.THORN_SEC) + 1 and int(p.get("thb", 0.0)) > lost, "Thorns never takes more than 15%% in a second (%d)" % int(p.get("thb", 0.0)))
	# Silence
	w = _with("Silence")
	p = w.players["1"]
	p["ult"] = World.ULT_MAX; p["mp"] = 100.0; p["lv"] = 30
	_assert(not w.cast_ult("1"), "Silence: no ultimate")
	_assert(not w.cast_spell("1", 0), "Silence: no spells")
	var mp0 := float(p["mp"])
	w._cast_class_skill("1", p)
	_assert(float(p["mp"]) == mp0, "Silence: no class skill")
	_assert(Muts.drop_mult(w) == 2.0, "Silence pays double gear drops")
	# Drought
	w = _with("Drought")
	var wz := World.new(); wz.init_game(3, "ENDLESS"); wz.add_player("1", "Mage", "Mage")
	w.add_player("2", "Mage", "Mage")
	var mg: Dictionary = w.players["2"]
	mg["mp"] = 1.0
	for k in 60: w.tick(0.05)
	_assert(float(mg["mp"]) <= 1.0001, "Drought: mana never comes back (%.2f)" % float(mg["mp"]))
	var fu: Dictionary = w.players["1"]
	fu["mp"] = 0.0
	w._gain_fury(fu, 1.0, 3, true)
	_assert(float(fu["mp"]) == 0.0, "Drought: fury never builds")
	# Bleeding
	w = _with("Bleeding")
	p = w.players["1"]
	for e2 in w.enemies: e2["x"] = -80.0; e2["y"] = -80.0
	hp0 = int(p["hp"])
	for k in 100: w.tick(0.05)
	lost = hp0 - int(p["hp"])
	_assert(lost >= int(hp0 * 0.03) and lost <= int(hp0 * 0.07), "Bleeding takes about 1%% a second (%d in 5 s)" % lost)
	p["hp"] = 1
	for k in 60: w.tick(0.05)
	_assert(int(p["hp"]) == 1 and p["alive"], "Bleeding alone never kills")
	w._award_enemy_kill(p, _foe(w))
	_assert(int(p["hp"]) > 1, "Bleeding: a kill gives life back")
	# Glass Cannon
	w = _with("Glass Cannon")
	var w0 := World.new(); w0.init_game(int(w.map_seed), "ENDLESS"); w0.add_player("1", "Solo", "Warrior"); w0.floor_num = 22
	_assert(Muts.dmg_mult(w) == 2.0, "Glass Cannon doubles the heroes' blows")
	var e1 := _foe(w); var a1 := int(e1["atk"])
	w.mutator = ""
	w._spawn_enemy(Vector2i(int(e1["x"]), int(e1["y"])), false, str(e1["k"]))
	_assert(a1 > int(w.enemies[-1]["atk"]) * 1.5, "Glass Cannon doubles the monsters' blows (%d vs %d)" % [a1, int(w.enemies[-1]["atk"])])
	# Hunted
	w = _with("Hunted")
	var hs := w.enemies.filter(func(o): return o.get("stk", false))
	_assert(hs.size() == 1, "Hunted: one hunter on the floor")
	if hs.size() == 1:
		var hn: Dictionary = hs[0]
		_assert(Muts.hidden(hn, float(hn["x"]) + 10.0, float(hn["y"])) and not Muts.hidden(hn, float(hn["x"]) + 2.0, float(hn["y"])), "The hunter shows only up close")
		_assert("stk" in World.NET_ENEMY_KEYS, "Guests know which one is the hunter")
		for k in 3: w.tick(0.05)
		_assert(str(hn.get("hunt", "")) == "1", "The hunter always knows where you are")
		p = w.players["1"]
		var b0: int = w.stat(p, "best_r")
		w._award_enemy_kill(p, hn)
		_assert(w.stat(p, "best_r") >= 4, "Slaying the hunter gives a Legendary or better piece (%d -> %d)" % [b0, w.stat(p, "best_r")])
	# Collapse
	w = _with("Collapse")
	p = w.players["1"]
	var r0 := Muts.radius(w)
	_assert(r0 > 20.0, "Collapse starts with the whole floor (%.0f)" % r0)
	w.time_s += Muts.COLLAPSE_GRACE + float(w.mut_x["dur"]) + 1.0
	_assert(is_equal_approx(Muts.radius(w), Muts.COLLAPSE_MIN), "Collapse ends at a small ring around the stairs")
	p["x"] = w.spawn_pt.x + 0.5; p["y"] = w.spawn_pt.y + 0.5; p["invuln"] = 0.0
	hp0 = int(p["hp"])
	var outside := w.enemies.filter(func(o): return o["k"] != "B" and Vector2(float(o["x"]) - w.stairs.x, float(o["y"]) - w.stairs.y).length() > Muts.COLLAPSE_MIN).size()
	for k in 25: p["invuln"] = 0.0; w.tick(0.05)
	_assert(int(p["hp"]) < hp0, "Out of the ring the hero burns (%d -> %d)" % [hp0, int(p["hp"])])
	var still := w.enemies.filter(func(o): return o["k"] != "B" and not o.get("minion", false) and Vector2(float(o["x"]) - w.stairs.x, float(o["y"]) - w.stairs.y).length() > Muts.COLLAPSE_MIN + 1.0).size()
	_assert(outside > 0 and still == 0, "Monsters out of the ring fall with the floor (%d left of %d)" % [still, outside])
	# Doom Clock
	w = _with("Doom Clock", 13)
	_assert(not w.reaper.is_empty() and float(w.reaper["left"]) <= Muts.DOOM_T, "Doom Clock: the Reaper comes in 40 s even on floor 13")
	_assert(Muts.luck(w) > 0.0, "Doom Clock pays much better gear")
	# Leech Floor
	w = _with("Leech Floor")
	p = w.players["1"]
	for e2 in w.enemies: e2["x"] = -80.0; e2["y"] = -80.0
	hp0 = int(p["hp"])
	w.set_input("1", 0.0, 0.0, false, false)
	for k in 40: p["invuln"] = 0.0; w.tick(0.05)
	var still_lost := hp0 - int(p["hp"])
	hp0 = int(p["hp"])
	for k in 40:
		p["invuln"] = 0.0
		w.set_input("1", 1.0 if (k / 10) % 2 == 0 else -1.0, 0.0, false, false); w.tick(0.05)
	_assert(still_lost > 0 and hp0 - int(p["hp"]) == 0, "Leech Floor drains only who stands still (%d still, %d moving)" % [still_lost, hp0 - int(p["hp"])])
	# Mirror
	w = _with("Mirror")
	var tw := w.enemies.filter(func(o): return o.get("mir", false)).size()
	var real := w.enemies.filter(func(o): return o["k"] != "B" and o["k"] != "Q" and not o.get("minion", false)).size()
	_assert(tw == real and tw > 0, "Mirror: every monster has a twin (%d of %d)" % [tw, real])
	_assert(w.need_kills <= real, "Twins never raise the kill quota")
	# No Retreat
	w = _with("No Retreat")
	p = w.players["1"]
	_assert(w.need_kills == w.enemies.filter(func(o): return not o.get("minion", false)).size(), "No Retreat: every monster must die")
	var left := w.need_kills
	var kept := 0
	while w.enemies.size() > 1 and w.floor_kills < w.need_kills - 1:
		var x: Dictionary = w.enemies[0]
		w.enemies.remove_at(0); x["hp"] = 0; w._count_kill(x)
	_assert(not w.stairs_unlocked() or w.enemies.size() <= 1, "No Retreat: the stairs stay shut with one left")
	var inv0: int = p["inv"].size() + w.items.size()
	for x in w.enemies.duplicate():
		w.enemies.erase(x); x["hp"] = 0; w._count_kill(x)
	w.tick(0.05)
	_assert(w.stairs_unlocked(), "No Retreat: the stairs open when all are dead (%d)" % left)
	_assert(w.mut_x.get("paid", false) and p["inv"].size() + w.items.size() > inv0, "No Retreat pays a chest to every hero")
	# Elite Pack
	w = _with("Elite Pack")
	var el := w.enemies.filter(func(o): return str(o.get("affix", "")) != "").size()
	_assert(el >= 9, "Elite Pack: packs of elites in every room (%d elites)" % el)

func test_pandemonium() -> void:
	var w := _with("Pandemonium")
	var sub: Array = w.mut_x.get("sub", [])
	_assert(sub.size() == 2 and sub[0] != sub[1] and not "Pandemonium" in sub, "Pandemonium holds two other deadly mutators %s" % str(sub))
	if sub.size() == 2:
		_assert(Muts.has(w, str(sub[0])) and Muts.has(w, str(sub[1])), "Both of them are on the floor")
		_assert(w.mutator_text().contains(str(sub[0])) and w.mutator_text().contains(str(sub[1])), "Its text names both")
	var w2 := _with("Pandemonium")
	_assert(w2.mut_x == w.mut_x, "The same seed gives the same pair")

func test_save_net() -> void:
	var w := _with("Pandemonium")
	var d: Dictionary = JSON.parse_string(JSON.stringify(w.to_dict()))
	var w2 := World.new(); w2.from_dict(d)
	_assert(w2.mutator == "Pandemonium" and w2.mut_x.get("sub", []) == w.mut_x.get("sub", []), "Saves and guests keep the deadly mutator")
	w = _with("Collapse")
	d = JSON.parse_string(JSON.stringify(w.to_dict()))
	w2 = World.new(); w2.from_dict(d)
	w2.time_s = w.time_s + 100.0; w.time_s += 100.0
	_assert(is_equal_approx(Muts.radius(w2), Muts.radius(w)), "Guests see the same Collapse ring")
	var old := {"mut": "Darkness"}
	w2 = World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(w2.mut_x is Dictionary, "Old saves load")

## Every deadly mutator played for a while: no crash, no runaway crowd
func test_soak() -> void:
	var t0 := Time.get_ticks_msec()
	for m in Muts.KEYS:
		var w := _with(m, 41)
		if w == null: _assert(false, "%s found on floor 41" % m); continue
		w.add_player("2", "Healer", "Cleric")
		w.dbg_god["1"] = true; w.dbg_god["2"] = true
		for k in 400:
			w.set_input("1", sin(k * 0.05), cos(k * 0.07), k % 3 == 0, k % 50 == 0, k % 40 == 0, k % 25 == 0)
			w.set_input("2", 0.0, 0.0, k % 2 == 0, false)
			w.tick(0.05)
		_assert(w.enemies.size() < 1200, "%s: 20 s of play, %d monsters" % [m, w.enemies.size()])
	print("soak %d ms" % (Time.get_ticks_msec() - t0))
