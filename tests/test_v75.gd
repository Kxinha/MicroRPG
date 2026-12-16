extends SceneTree
# 5.25.0 crowded floors in multiplayer (Horde x10 with the Splitter froze the host): damage numbers join and
# find a free line in one pass, gold of one hero on one tile joins one pile, spells find their monster in
# native code, sight lines and footing read the wall mask, guests get only the drawable part of nearby
# shots, and a host whose ticks get too heavy stops the catch up at 2 ticks a frame. No rule changed.
const Spells := preload("res://spells.gd")
const Loot := preload("res://loot.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

var done := false
func _init() -> void:
	_run.call_deferred() # after the tree starts: the step cap test needs a Net node inside it

func _run() -> void:
	test_float_join()
	test_float_stack()
	test_float_cap_and_speed()
	test_float_guest_grows()
	test_gold_piles()
	test_spell_hit_finds_its_monster()
	test_sight_and_footing_match()
	test_net_shots()
	test_step_cap()
	test_horde_splitter()
	done = true
	_assert(done, "every test ran to the end")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

## Heroes alone in an open room
func _arena(n_heroes := 1) -> World:
	var w := World.new(); w.init_game(7575, "ENDLESS")
	for i in n_heroes: w.add_player(str(i + 1), "H%d" % (i + 1), ["Mage", "Rogue", "Ranger", "Summoner"][i % 4])
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	for pid in w.players:
		w.players[pid]["x"] = 4.5; w.players[pid]["y"] = 6.5
	w.floats.clear()
	return w

func _dmg_floats(w: World) -> Array:
	return w.floats.filter(func(f): return str(f["txt"]).begins_with("-"))

func test_float_join() -> void:
	var w := _arena()
	for i in 5: w._spawn_float(8.0, 6.0, "-120", "dmg", 41)
	var f := _dmg_floats(w)
	_assert(f.size() == 1 and str(f[0]["txt"]) == "-600", "five blows on one monster in a moment make one number that grows (%s)" % str(f.map(func(x): return x["txt"])))
	w._spawn_float(8.0, 6.0, "-50", "crit", 41)
	_assert(_dmg_floats(w).size() == 2, "a critical blow keeps its own colour, so its own number")
	w._spawn_float(8.2, 6.0, "-70", "dmg", 42)
	_assert(_dmg_floats(w).size() == 3, "another monster gets its own number")
	w._spawn_float(8.0, 6.0, "-5 BRN", "crit", 41); w._spawn_float(8.0, 6.0, "-7 BRN", "crit", 41); w._spawn_float(8.0, 6.0, "-3 PSN", "ok", 41)
	var brn := w.floats.filter(func(x): return str(x["txt"]).ends_with("BRN"))
	_assert(brn.size() == 1 and str(brn[0]["txt"]) == "-12 BRN" and w.floats.any(func(x): return str(x["txt"]) == "-3 PSN"), "burn ticks join as burn, poison stays apart")
	w.tick_floats(World.FLOAT_JOIN + 0.05)
	w._spawn_float(8.0, 6.0, "-120", "dmg", 41)
	_assert(w.floats.filter(func(x): return str(x["txt"]) == "-120").size() == 1, "after the moment a new blow starts a new number")
	var p: Dictionary = w.players["1"]
	var n0 := w.floats.size()
	w._spawn_float(p["x"], p["y"], "-9", "err", w._float_src(p)); w._spawn_float(p["x"], p["y"], "-9", "err", w._float_src(p))
	_assert(w.floats.size() == n0 + 1 and str(w.floats[-1]["txt"]) == "-18", "a hero's own wounds join the same way")
	var n1 := w.floats.size()
	w._spawn_float(8.0, 6.0, "-77", "dmg"); w._spawn_float(8.0, 6.0, "-77", "dmg")
	_assert(w.floats.size() == n1 + 2, "a number without a source never joins")
	w._spawn_float(8.0, 6.0, "LEVEL UP!", "crit"); w._spawn_float(8.0, 6.0, "LEVEL UP!", "crit")
	_assert(w.floats.filter(func(x): return str(x["txt"]) == "LEVEL UP").size() == 2, "words never join")

func test_float_stack() -> void:
	var w := _arena()
	for i in 12: w._spawn_float(8.0, 6.0, "-%d" % (10 + i), "dmg", 100 + i)
	var ys: Array = w.floats.map(func(f): return float(f["y"]))
	ys.sort()
	var apart := true
	for i in range(1, ys.size()): if ys[i] - ys[i - 1] < 0.48: apart = false
	_assert(ys.size() == 12 and apart, "twelve numbers on one spot climb into twelve lines, none on top of another")
	_assert(absf(float(ys[-1]) - 5.7) < 0.001, "the first one sits where it always did, just above the monster")
	w.tick_floats(0.45)
	w._spawn_float(8.0, 6.0, "-1", "dmg", 999)
	_assert(absf(float(w.floats[-1]["y"]) - 5.7) < 0.001, "numbers older than 0.4 s no longer push a new one up")

func test_float_cap_and_speed() -> void:
	var w := _arena()
	w._spawn_float(4.0, 4.0, "LEVEL UP!", "crit")
	var t0 := Time.get_ticks_msec()
	for i in 3000: w._spawn_float(8.0 + (i % 7) * 0.1, 6.0, "-%d" % (i + 1), "dmg", 1000 + i)
	var took := Time.get_ticks_msec() - t0
	print("  3000 numbers on one spot in %d ms" % took)
	_assert(_dmg_floats(w).size() <= World.FLOAT_CAP, "at most %d numbers stay on screen (%d)" % [World.FLOAT_CAP, _dmg_floats(w).size()])
	_assert(w.floats.any(func(f): return str(f["txt"]) == "LEVEL UP"), "a word is never pushed out by numbers")
	_assert(str(w.floats[-1]["txt"]) == "-3000", "the newest number is the one shown")
	_assert(took < 1500, "3000 numbers on one spot take well under a second and a half (%d ms, it froze the host before)" % took)

func test_float_guest_grows() -> void:
	var h := _arena()
	h.players["1"]["x"] = 10.0; h.players["1"]["y"] = 10.0
	h._spawn_float(11.0, 10.0, "-40", "dmg", 7)
	h.tag_fx()
	var g := World.new()
	g._net_floats_in(h._net_floats())
	h._spawn_float(11.0, 10.0, "-40", "dmg", 7)
	g._net_floats_in(h._net_floats())
	_assert(g.floats.size() == 1 and str(g.floats[0]["txt"]) == "-80", "the guest sees the number grow, still once")

func test_gold_piles() -> void:
	var w := _arena(2)
	var at := Vector2(8.3, 6.6)
	for v in [10, 20, 30]: Loot.drop(w, "1", at, {"k": "$", "v": v})
	var mine := w.items.filter(func(it): return it["k"] == "$" and it["o"] == "1")
	_assert(mine.size() == 1 and int(mine[0]["v"]) == 60, "three drops of one hero on one tile are one pile of all the gold")
	Loot.drop(w, "2", at, {"k": "$", "v": 5})
	Loot.drop(w, "1", at + Vector2(2, 0), {"k": "$", "v": 7})
	_assert(w.items.filter(func(it): return it["k"] == "$").size() == 3, "another hero, or another tile, gets its own pile")
	var p: Dictionary = w.players["1"]; var g0 := int(p["gold"])
	var pile: Dictionary = mine[0]
	_assert(Loot.take(w, p, "1", pile), "the owner takes the pile")
	w.items.erase(pile)
	_assert(int(p["gold"]) == g0 + 60, "with all its gold")
	Loot.drop(w, "1", at, {"k": "$", "v": 11})
	_assert(int(pile["v"]) == 60 and w.items.any(func(it): return it["k"] == "$" and it["o"] == "1" and int(it["v"]) == 11), "gold after the pickup makes a new pile, the taken one is not refilled")
	w.items.clear()
	Loot.drop(w, "1", at, {"k": "$", "v": 13})
	_assert(w.items.size() == 1 and int(w.items[0]["v"]) == 13, "a floor swept by anything else never loses new gold into an old pile")
	w.items.clear(); w._gold_at.clear()
	var q: Dictionary = w.players["2"]
	q["x"] = 16.5; q["y"] = 10.5; p["x"] = 16.5; p["y"] = 2.5 # far from the kills, nobody picks up
	for _k in 6: w._award_enemy_kill(p, {"k": "S", "name": "Skeleton", "x": at.x, "y": at.y})
	var c1 := w.items.filter(func(it): return it["k"] == "$" and it["o"] == "1")
	var c2 := w.items.filter(func(it): return it["k"] == "$" and it["o"] == "2")
	_assert(c1.size() == 1 and c2.size() == 1, "six kills on one tile leave one pile per hero, not twelve (%d + %d)" % [c1.size(), c2.size()])
	w.items.clear()
	for _k in 2: Loot.drop(w, "1", at, {"k": "M", "g": "R"})
	_assert(w.items.size() == 2, "gems and gear never join")

func test_spell_hit_finds_its_monster() -> void:
	var w := _arena()
	w.floor_num = 3 # no elites yet: plain skeletons, the same in all but the id and the spot
	var p: Dictionary = w.players["1"]
	for i in 3: w._spawn_enemy(Vector2i(8 + i, 6), false, "S")
	for e in w.enemies: e["hp"] = 5000; e["max_hp"] = 5000; e["affix"] = ""
	var hp0: Array = w.enemies.map(func(e): return int(e["hp"]))
	var mid: Dictionary = w.enemies[1]
	Spells._hit(w, p, mid, 40, Vector2.ZERO)
	_assert(w.enemies.size() == 3 and int(w.enemies[0]["hp"]) == hp0[0] and int(w.enemies[2]["hp"]) == hp0[2] and int(mid["hp"]) < hp0[1], "a spell hurts exactly the monster it found")
	w.enemies.erase(mid)
	var hp1: Array = w.enemies.map(func(e): return int(e["hp"]))
	Spells._hit(w, p, mid, 40, Vector2.ZERO)
	_assert(w.enemies.map(func(e): return int(e["hp"])) == hp1, "a monster that is gone is skipped, nobody else takes its blow")

## The 5.24.0 way: one letter of the map per step
func _old_los(w: World, x0: float, y0: float, x1: float, y1: float) -> bool:
	var diff := Vector2(x1 - x0, y1 - y0)
	var steps := int(ceil(diff.length() * 3.0))
	if steps <= 1: return true
	for i in range(1, steps):
		var t := float(i) / float(steps)
		var cx := int(floor(x0 + diff.x * t))
		var cy := int(floor(y0 + diff.y * t))
		if cx == int(floor(x1)) and cy == int(floor(y1)): break
		var ch := w._tile(cx, cy)
		if ch == "#" or ch == "+" or ch == "%": return false
	return true

func _old_stand(w: World, x: float, y: float) -> bool:
	for ox in [-World.P_RAD, World.P_RAD]:
		for oy in [-World.P_RAD, World.P_RAD]:
			if w._solid(w._tile(int(floor(x + ox)), int(floor(y + oy)))): return false
	return true

func _compare(w: World, rng: RandomNumberGenerator, n: int) -> Array:
	var bad_los := 0; var bad_st := 0; var seen := 0
	for _i in n:
		var x0 := rng.randf_range(-1.0, w.w + 1.0); var y0 := rng.randf_range(-1.0, w.h + 1.0)
		var x1 := x0 + rng.randf_range(-9.0, 9.0); var y1 := y0 + rng.randf_range(-9.0, 9.0)
		if rng.randf() < 0.3: x0 = floor(x0) + 0.5; y0 = floor(y0) + 0.5; x1 = floor(x1) + 0.5 # tile centres, the monsters' favourite spot
		if x0 >= 0 and y0 >= 0 and x0 < w.w and y0 < w.h:
			seen += 1
			if w.has_los(x0, y0, x1, y1) != _old_los(w, x0, y0, x1, y1): bad_los += 1
		if w._can_stand(x0, y0) != _old_stand(w, x0, y0): bad_st += 1
	return [bad_los, bad_st, seen]

func test_sight_and_footing_match() -> void:
	var rng := RandomNumberGenerator.new(); rng.seed = 75
	var total := [0, 0, 0]
	for fl in [3, 11, 24, 45, 83]:
		var w := World.new(); w.init_game(1000 + fl, "ENDLESS"); w.add_player("1", "A", "Mage")
		w.floor_num = fl; w.gen_floor()
		var r := _compare(w, rng, 6000)
		for k in 3: total[k] += r[k]
		# a wall breaks and a door opens: the mask follows the map
		for _k in 40:
			var x := rng.randi_range(1, w.w - 2); var y := rng.randi_range(1, w.h - 2)
			w._set_tile(x, y, "." if w._solid(w._tile(x, y)) else "#")
		r = _compare(w, rng, 3000)
		for k in 3: total[k] += r[k]
	_assert(total[0] == 0 and total[2] > 10000, "sight lines see exactly what they saw before (%d different of %d)" % [total[0], total[2]])
	_assert(total[1] == 0, "a body fits exactly where it fitted before (%d different)" % total[1])

func test_net_shots() -> void:
	var w := _arena()
	w.players["1"]["x"] = 10.0; w.players["1"]["y"] = 10.0
	w.projectiles.append({"x": 11.123456789, "y": 10.5, "vx": 6.0, "vy": -0.333333, "dmg": 999, "t": 1.1, "from_player": true, "pid": "1", "col": "arc", "crit": true, "wt": "Bow", "fury": 0.6, "pierce": true, "hit": [1, 2, 3, 4], "n": 12})
	w.projectiles.append({"x": 12.0, "y": 9.0, "vx": 0.0, "vy": 4.0, "dmg": 5, "t": 1.0, "from_player": false, "col": "enemy", "crit": false, "wt": ""})
	w.projectiles.append({"x": 90.0, "y": 90.0, "vx": 1.0, "vy": 0.0, "dmg": 5, "t": 1.0, "from_player": false, "col": "enemy"})
	var out := w._net_shots()
	_assert(out.size() == 2, "only shots near a hero travel (%d of 3)" % out.size())
	var a: Dictionary = out[0]; var b: Dictionary = out[1]
	var allowed := ["x", "y", "vx", "vy", "col", "wt", "n", "crit", "from_player"]
	_assert(a.keys().all(func(k): return k in allowed) and a.has("wt") and a.has("crit") and a.has("n") and a.has("from_player") and a["col"] == "arc", "a shot keeps its look, sound and tag, nothing else (%s)" % str(a.keys()))
	_assert(not b.has("crit") and not b.has("wt") and not b.has("from_player") and b["col"] == "enemy" and b.has("vx") and b.has("vy"), "empty and false parts stay home, the guest reads the same default")
	_assert(float(a["x"]) * 128.0 == roundf(float(a["x"]) * 128.0) and absf(float(a["x"]) - 11.1235) < 0.005, "spots are rounded to 1/128 so the packet compresses")
	_assert(w.projectiles[0].has("hit") and int(w.projectiles[0]["dmg"]) == 999, "the host's own shots are untouched")

func test_step_cap() -> void:
	var net := Net.new(); root.add_child(net)
	Engine.physics_ticks_per_second = 60
	for _i in 200: net._step_cap(14000) # 14 ms ticks at 60 a second
	_assert(Engine.max_physics_steps_per_frame == Net.STEP_CAP, "heavy ticks hold the catch up at %d ticks a frame (%d)" % [Net.STEP_CAP, Engine.max_physics_steps_per_frame])
	for _i in 30: net._step_cap(8000)
	_assert(Engine.max_physics_steps_per_frame == Net.STEP_CAP, "it does not flip back and forth around the line")
	for _i in 400: net._step_cap(1500)
	_assert(Engine.max_physics_steps_per_frame == 8, "light ticks give the normal 8 back")
	for _i in 200: net._step_cap(14000)
	net.stop_session()
	_assert(Engine.max_physics_steps_per_frame == 8 and net.tick_ms == 0.0, "leaving the game gives the normal 8 back")
	root.remove_child(net); net.free()

## The case from the report: a Horde with the Splitter on floor 11, four strong heroes killing nonstop
func test_horde_splitter() -> void:
	var w := World.new(); w.init_game(7, "ENDLESS")
	var cls := ["Mage", "Rogue", "Ranger", "Summoner"]
	for i in 4: w.add_player(str(i + 1), "H%d" % (i + 1), cls[i])
	w.curses = {"horde": 1, "splitter": 1}
	w.floor_num = 11; w.gen_floor()
	for pid in w.players:
		var p: Dictionary = w.players[pid]
		p["lv"] = 20; p["atk"] = int(p["atk"]) + 40; p["max_hp"] = int(p["max_hp"]) + 200; p["hp"] = p["max_hp"]
		p["ab"] = [2, 2, 2, 2, 2, 2, 2]; w.dbg_god[pid] = true
	var max_items := 0; var max_nums := 0; var worst := 0; var kills0 := int(w.floor_kills)
	for f in 600:
		for pid in w.players:
			var p: Dictionary = w.players[pid]
			p["mp"] = p["max_mp"] if not w.uses_fury(p) else 100.0
			var best: Dictionary = {}; var bd := 1e9
			for e in w.enemies:
				var d := absf(e["x"] - p["x"]) + absf(e["y"] - p["y"])
				if d < bd: bd = d; best = e
			var aim := Vector2(1, 0) if best.is_empty() else Vector2(best["x"] - p["x"], best["y"] - p["y"])
			var mv := aim.normalized() * (1.0 if aim.length() > 3.0 else -0.4)
			w.set_input(pid, mv.x, mv.y, true, false, false, f % 120 == int(pid) * 11, aim)
			for i in range(4, -1, -1): if Spells.known(p, i): w.cast_spell(pid, i)
		var t0 := Time.get_ticks_usec()
		w.tick(1.0 / 60.0)
		worst = maxi(worst, Time.get_ticks_usec() - t0)
		max_items = maxi(max_items, w.items.size()); max_nums = maxi(max_nums, w.floats.filter(func(x): return x.has("v")).size())
	print("  10 s of Horde + Splitter: %d kills, at most %d drops on the floor and %d numbers, worst tick %.1f ms" % [int(w.floor_kills) - kills0, max_items, max_nums, worst / 1000.0])
	_assert(int(w.floor_kills) - kills0 > 300, "the heroes really cut through the crowd (%d kills)" % (int(w.floor_kills) - kills0))
	_assert(max_items < 1500, "the floor never holds thousands of gold piles (%d at most)" % max_items)
	_assert(max_nums <= World.FLOAT_CAP, "never more than %d damage numbers (%d)" % [World.FLOAT_CAP, max_nums])
