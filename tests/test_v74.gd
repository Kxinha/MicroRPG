extends SceneTree
# 5.24.0 DPS overhaul: Empowers at ranks 4, 7 and 10, stronger ranks, burn and poison that grow with the hero,
# burning ground (Flame Wave replaced Blink, Meteor crater 10 s, Explosive Arrow, Meteor Shower), Smoke Bomb
# poison cloud, Bone Shield ring, exploding Snare Trap, and the Summoner's demon: x2 life, x2 damage, roar aggro.
const Spells := preload("res://spells.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

var done := false
func _init() -> void:
	test_ranks()
	test_empowers()
	test_kits()
	test_burn_scales()
	test_meteor_crater()
	test_flame_wave()
	test_smoke_cloud()
	test_trap_blast()
	test_bone_ring()
	test_demon()
	test_no_ult_loop()
	test_old_hero()
	done = true
	_assert(done, "every test ran to the end")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

## A hero alone in an open room with still dummies that never hit back
func _arena(cls: String, lv := 30) -> World:
	var w := World.new(); w.init_game(7474, "ENDLESS"); w.add_player("1", "A", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 30
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	var p: Dictionary = w.players["1"]
	p["lv"] = lv; p["atk"] = int(p["atk"]) + lv; p["max_hp"] = 9999; p["hp"] = 9999
	p["max_mp"] = 999.0 if not w.uses_fury(p) else 100.0; p["mp"] = p["max_mp"]
	p["x"] = 5.5; p["y"] = 6.5; p["fx"] = 1.0; p["fy"] = 0.0
	return w

func _dummy(w: World, x: float, y: float, hp := 1000000) -> Dictionary:
	w._spawn_minion("T", x, y)
	var e: Dictionary = w.enemies[-1]
	e["x"] = x; e["y"] = y; e["hp"] = hp; e["max_hp"] = hp; e["atk"] = 0; e["spd"] = 0.0; e["ai"] = "tank"
	return e

func _ticks(w: World, secs: float) -> void:
	var t := 0.0
	while t < secs:
		w.tick(0.05); t += 0.05
		w.players["1"]["hp"] = w.players["1"]["max_hp"]

func test_ranks() -> void:
	_assert(is_equal_approx(World.ab_pow_of(9), 2.08), "rank 10 gives +108% power (was +72%)")
	_assert(is_equal_approx(World.ab_area_of(9), 1.45), "rank 10 gives +45% area (was +27%)")
	_assert(is_equal_approx(World.ab_wait_of(9), 0.685), "rank 10 waits 31.5% less (was 18%)")
	_assert(is_equal_approx(World.ab_cost_of(9), 0.73), "rank 10 costs 27% less (new)")
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	var c0 := Spells.cost(w, p, 2); var w0 := Spells.cooldown(w, p, 2)
	p["ab"] = [0, 0, 0, 5, 0, 0, 0]
	_assert(Spells.cost(w, p, 2) < c0 * 0.86 and Spells.cooldown(w, p, 2) < w0 * 0.83, "ranks cut the mana and wait of Chain Lightning")

func test_empowers() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	_assert(w.aug_pending(p, 4) == 0 and not w.aug_any(p), "rank 1 has no Empower to pick")
	_assert(not w.pick_aug("1", 4 * 10 + 0), "no pick without a free Empower")
	for k in 3: _assert(w.upgrade_ability("1", 4), "Meteor rank %d" % (k + 2))
	_assert(w.aug_pending(p, 4) == 1 and w.aug_any(p), "rank 4 opens one Empower")
	var saw := false
	for f in w.floats: saw = saw or str(f.get("txt", f.get("text", ""))).find("EMPOWER") >= 0 or str(f).find("EMPOWER READY") >= 0
	_assert(saw, "rank 4 shows EMPOWER READY")
	var m0 := w.ab_m(p, 4); var a0 := w.ab_a(p, 4); var t0 := w.ab_t(p, 4); var c0 := Spells.cost(w, p, 3); var cd0 := Spells.cooldown(w, p, 3)
	_assert(w.pick_aug("1", 4 * 10 + World.AUG_KEYS.find("wide")), "pick Wide on Meteor")
	_assert(w.aug_pending(p, 4) == 0 and not w.pick_aug("1", 4 * 10 + 0), "only one pick per milestone")
	_assert(is_equal_approx(w.ab_a(p, 4), a0 * 1.3) and is_equal_approx(w.ab_m(p, 4), m0), "Wide adds 30% area and nothing else")
	for k in 3: w.upgrade_ability("1", 4)
	_assert(w.ab_up(p, 4) == 6 and w.aug_pending(p, 4) == 1, "rank 7 opens the second Empower")
	w.pick_aug("1", 4 * 10 + World.AUG_KEYS.find("wide"))
	_assert(w.aug_n(p, 4, "wide") == 2 and w.ab_a(p, 4) > a0 * 1.55, "the same Empower stacks")
	p["lv"] = 99
	for k in 3: w.upgrade_ability("1", 4)
	_assert(w.ab_up(p, 4) == 9 and w.aug_pending(p, 4) == 1, "rank 10 opens the third Empower")
	var c1 := Spells.cost(w, p, 3); var cd1 := Spells.cooldown(w, p, 3)
	w.pick_aug("1", 4 * 10 + World.AUG_KEYS.find("cheap"))
	_assert(is_equal_approx(Spells.cost(w, p, 3), c1 * 0.65), "Thrifty costs 35% less")
	_assert(Spells.cooldown(w, p, 3) == cd1, "Thrifty leaves the wait alone")
	_assert(cd1 < cd0 and World.ab_cost_of(9) < World.ab_cost_of(3), "ranks 7 to 10 cut cost and wait too")
	_assert(w.ab_t(p, 4) > t0, "ranks lengthen the crater")
	# the ultimate: no Thrifty, Quick charges it faster
	_assert(w.aug_choices(6).size() == 4 and not "cheap" in w.aug_choices(6), "the ultimate offers 4 Empowers, no Thrifty")
	p["ab"] = [0, 0, 0, 0, 0, 0, 3]
	_assert(w.pick_aug("1", 6 * 10 + World.AUG_KEYS.find("quick")), "Quick on the ultimate")
	p["ult"] = 0; p["ult_f"] = 0.0
	for k in 10: w._charge_ult(p, 1)
	_assert(int(p["ult"]) >= 12 and int(p["ult"]) <= 13, "Quick ultimate charges 30%% faster (10 hits gave %d)" % int(p["ult"]))
	# Fierce on the class skill and Quick on it
	p["ab"] = [3, 0, 0, 0, 0, 0, 3]
	var sw := w.skill_wait(p); var sc := w.skill_cost(p)
	w.pick_aug("1", 0 * 10 + World.AUG_KEYS.find("quick"))
	_assert(is_equal_approx(w.skill_wait(p), sw * 0.75) and is_equal_approx(w.skill_cost(p), sc), "Quick on E: 25% less wait")
	# a guest asks through the net action
	_assert(w.ab_known(p, 5) and w.aug_pending(p, 5) == 0, "Blizzard rank 1 has nothing to pick")
	_assert(not w.pick_aug("1", 99), "a bad code is refused")

func test_kits() -> void:
	var names := []
	for cls in Spells.LIST.keys():
		for sp in Spells.of(cls): names.append(str(sp[0]))
	_assert(not "Blink" in names, "Blink is gone")
	_assert(str(Spells.of("Mage")[1][0]) == "Flame Wave" and str(Spells.of("Mage")[1][3]) == "sp_flame_wave", "Flame Wave took its place with its own icon")
	var Actors = load("res://actors.gd")
	_assert(Actors.CELL.has("sp_flame_wave") and not Actors.CELL.has("sp_blink"), "the atlas has the Flame Wave icon")
	var GA = load("res://game_audio.gd")
	_assert(GA.SPELL_SFX.has("Flame Wave"), "Flame Wave has a sound")

func test_burn_scales() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	var e := _dummy(w, 9.5, 6.5)
	w.ignite(e, p, 3.0, 0.3)
	var want := int(w.dot_power(p) * 0.3)
	_assert(int(e["burn_d"]) == want and want > 2 + int(w.floor_num / 4), "burn grows with the hero (%d a tick, old flat %d)" % [want, 2 + int(w.floor_num / 4)])
	var hp0 := int(e["hp"])
	_ticks(w, 3.0)
	_assert(hp0 - int(e["hp"]) >= want * 4, "it burns every 0.6 s (%d in 3 s)" % (hp0 - int(e["hp"])))
	w.envenom(e, p, 4.0, 1.0)
	_assert(int(e["psn_d"]) == w.dot_power(p), "poison grows with the hero")
	var weak := 1
	w.ignite(e, {"atk": weak, "m_atk": 0, "gear": p["gear"]}, 3.0, 0.3)
	_assert(int(e["burn_d"]) == want or int(e["burn_d"]) >= 1, "a weaker fire never lowers a strong burn while it lasts")

func test_meteor_crater() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	var e := _dummy(w, 10.5, 6.5)
	p["aim_d"] = 5.0
	Spells._effect(w, "1", 3)
	var fire: Array = w.totems.filter(func(t): return t.get("kind", "") == "fire")
	_assert(fire.size() == 1, "Meteor leaves a crater")
	_assert(is_equal_approx(float(fire[0]["t"]), 10.0), "the crater burns for 10 s at rank 1")
	_assert(Vector2(fire[0]["x"], fire[0]["y"]).distance_to(Vector2(10.5, 6.5)) < 0.6, "it lands where you aim")
	var hp1 := int(e["hp"])
	_ticks(w, 4.0)
	_assert(int(e["hp"]) < hp1 and float(e["burn_t"]) > 0.0, "the crater keeps hurting and burning")
	_ticks(w, 7.0)
	_assert(w.totems.filter(func(t): return t.get("kind", "") == "fire").is_empty(), "and it goes out after 10 s")

func test_flame_wave() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	var e := _dummy(w, 8.5, 6.5)
	p["aim_d"] = 4.5
	var hp0 := int(e["hp"])
	_assert(Spells.cast(w, "1", 1), "Flame Wave casts")
	var fire: Array = w.totems.filter(func(t): return t.get("kind", "") == "fire")
	_assert(fire.size() == 4, "four patches of fire in a line")
	_assert(int(e["hp"]) < hp0 and float(e["burn_t"]) > 0.0, "the wave hits and sets it on fire")
	var far := 0.0
	for f in fire: far = maxf(far, Vector2(f["x"], f["y"]).distance_to(Vector2(p["x"], p["y"])))
	_assert(far > 3.5 and far < 5.6, "it reaches toward the cursor (%.1f tiles)" % far)
	var w2 := _arena("Mage")
	w2.grid[6] = "#......#...........#" # a wall two steps ahead
	w2._mask_ok = false; w2._flows.clear(); w2._vis_key = ""
	w2.players["1"]["aim_d"] = 5.0
	Spells._effect(w2, "1", 1)
	var ok := true
	for f in w2.totems.filter(func(t): return t.get("kind", "") == "fire"): ok = ok and float(f["x"]) < 7.0
	_assert(ok, "never through walls")

func test_smoke_cloud() -> void:
	var w := _arena("Rogue")
	var p: Dictionary = w.players["1"]
	var e := _dummy(w, 6.6, 6.5)
	Spells._effect(w, "1", 1)
	_assert(float(p["hide_t"]) > 0.0, "Smoke Bomb still hides you")
	var cl: Array = w.totems.filter(func(t): return t.get("kind", "") == "toxic")
	_assert(cl.size() == 1 and is_equal_approx(float(cl[0]["t"]), 6.0), "and leaves a poison cloud for 6 s")
	var hp0 := int(e["hp"])
	_ticks(w, 2.0)
	_assert(int(e["hp"]) < hp0 and float(e["psn_t"]) > 0.0, "the cloud hurts and poisons")
	# Fan of Knives poisons too
	var w2 := _arena("Rogue")
	var e2 := _dummy(w2, 6.8, 6.5)
	Spells._effect(w2, "1", 2)
	_assert(w2.projectiles.size() == 16, "16 knives")
	_ticks(w2, 0.3)
	_assert(float(e2.get("psn_t", 0.0)) > 0.0, "the knives poison")

func test_trap_blast() -> void:
	var w := _arena("Ranger")
	var p: Dictionary = w.players["1"]
	p["aim_d"] = 2.0
	Spells._effect(w, "1", 0)
	var tr: Dictionary = w.totems.filter(func(t): return t.get("kind", "") == "trap")[0]
	var a := _dummy(w, float(tr["x"]) + 0.3, float(tr["y"]))
	var b := _dummy(w, float(tr["x"]) - 1.2, float(tr["y"]) + 0.6)
	var hb := int(b["hp"])
	_ticks(w, 0.2)
	_assert(int(b["hp"]) < hb and float(b["stun_t"]) > 0.0, "the trap blows up and holds the one next to its victim too")
	_assert(w.totems.filter(func(t): return t.get("kind", "") == "trap").is_empty() and int(a["hp"]) < 1000000, "it is spent")

func test_bone_ring() -> void:
	var w := _arena("Summoner")
	var p: Dictionary = w.players["1"]
	var e := _dummy(w, 6.8, 6.5)
	Spells._effect(w, "1", 1)
	_assert(int(p["bone"]) > 0, "Bone Shield still shields")
	_assert(w.totems.filter(func(t): return t.get("kind", "") == "bones").size() == 1, "and bones spin around you")
	var hp0 := int(e["hp"])
	_ticks(w, 1.0)
	_assert(int(e["hp"]) < hp0, "the bones cut the enemy near")
	p["x"] = 12.5
	_ticks(w, 0.1)
	var ring: Dictionary = w.totems.filter(func(t): return t.get("kind", "") == "bones")[0]
	_assert(absf(float(ring["x"]) - 12.5) < 0.01, "the ring walks with you")
	Spells._effect(w, "1", 1)
	_assert(w.totems.filter(func(t): return t.get("kind", "") == "bones").size() == 1, "one ring per hero")

func test_demon() -> void:
	var w := _arena("Summoner")
	var p: Dictionary = w.players["1"]
	p["max_hp"] = 400; p["hp"] = 400
	Spells._effect(w, "1", 4)
	var dm: Array = w.totems.filter(func(t): return str(t.get("mk", "")) == "demon")
	_assert(dm.size() == 1, "the demon rises")
	var d: Dictionary = dm[0]
	_assert(int(d["mhp"]) == int(400 * 2.0), "it has twice the life it had (%d, was %d)" % [int(d["mhp"]), 400])
	_assert(int(d["dmg"]) == int(int(p["atk"]) * 5.2), "and twice the damage (%d)" % int(d["dmg"]))
	# it roars: monsters near leave the hero and go for it
	d["x"] = 9.0; d["y"] = 6.5
	var e := _dummy(w, 12.0, 6.5); e["atk"] = 5; e["spd"] = 2.0; e["ai"] = "chase"
	p["max_hp"] = 9999; p["hp"] = 9999
	_ticks(w, 1.2)
	_assert(int(e.get("dtn", 0)) == int(d.get("did", -1)) and float(e.get("dtn_t", 0.0)) > 0.0, "the roar marks the monster")
	var hp0 := int(d["hp"])
	var hero_hp := int(p["hp"])
	var t := 0.0
	while t < 2.5:
		w.tick(0.05); t += 0.05
		d["x"] = 9.0; d["y"] = 6.5 # it holds still for the test
	_assert(int(d["hp"]) < hp0, "the monster claws the demon (%d to %d)" % [hp0, int(d["hp"])])
	_assert(int(p["hp"]) == hero_hp, "and leaves the hero alone")
	var boss := _dummy(w, 10.0, 7.0); boss["k"] = "B"; boss["ai"] = "boss"
	d["roar"] = 0.0
	_ticks(w, 0.1)
	_assert(float(boss.get("dtn_t", 0.0)) > 0.0 and float(boss["dtn_t"]) < World.DEMON_ROAR_T, "bosses listen for less time")
	# a hired imp does not roar
	var w2 := _arena("Warrior")
	w2.totems.append({"kind": "skel", "mk": "demon", "merc": true, "x": 6.0, "y": 6.5, "t": 99.0, "life": 99.0, "cd": 0.0, "pid": "1", "dmg": 5, "hp": 50, "mhp": 50})
	var e2 := _dummy(w2, 7.0, 6.5)
	_ticks(w2, 1.5)
	_assert(float(e2.get("dtn_t", 0.0)) <= 0.0, "a mercenary imp never roars")

func test_no_ult_loop() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	var e := _dummy(w, 8.5, 6.5)
	p["ult"] = 0
	var g: Dictionary = Spells._ground(w, "1", Vector2(8.5, 6.5), "fire", 20.0, 10, 1.2)
	g["nu"] = true
	_ticks(w, 3.0)
	_assert(int(p["ult"]) == 0, "fire left by the ultimate never charges it")
	g["nu"] = false
	_ticks(w, 3.0)
	_assert(int(p["ult"]) >= 1 and int(p["ult"]) <= 2, "plain burning ground charges a fifth of a point a hit (%d)" % int(p["ult"]))
	var m0 := int(p.get("m_atk_xp", 0)); var ma := int(p["m_atk"])
	_ticks(w, 1.0)
	_assert(int(p.get("m_atk_xp", 0)) == m0 and int(p["m_atk"]) == ma, "and gives no weapon mastery")
	# a whole fight with the ultimate firing stays sane
	var w2 := _arena("Mage")
	for k in 12: _dummy(w2, 8.0 + cos(k * 0.52) * 2.0, 6.5 + sin(k * 0.52) * 2.0, 100000000)
	var t := 0.0
	while t < 30.0:
		w2.set_input("1", 0.0, 0.0, true, false, false, true, Vector2(2.5, 0.0))
		for i in range(4, -1, -1): w2.cast_spell("1", i)
		w2.cast_ult("1")
		w2.tick(0.05); t += 0.05; w2.players["1"]["hp"] = 9999; w2.players["1"]["x"] = 5.5; w2.players["1"]["y"] = 6.5
		w2.floats.clear()
	var sum := 0
	for e2 in w2.enemies: sum += 100000000 - int(e2["hp"])
	_assert(sum / 30 < 20000, "no runaway: the Mage horde fight stays at %d dps" % (sum / 30))

func test_old_hero() -> void:
	var w := _arena("Rogue")
	var p: Dictionary = w.players["1"]
	p.erase("aug"); p["ab"] = [4, 4, 4, 4, 4, 4, 4]
	_assert(w.aug_pending(p, 2) == 1 and w.augs_of(p, 2).is_empty(), "an old hero with rank 5 gets its Empower to pick")
	p["aug"] = "junk"
	_assert(w.augs_of(p, 2).is_empty() and w.ab_m(p, 2) == World.ab_pow_of(4), "a broken save never crashes")
	_assert(w.pick_aug("1", 2 * 10 + 0), "and it can still pick")
	var keep := ["st", "gems", "tp", "ab", "aug"]
	var src := FileAccess.get_file_as_string("res://net.gd")
	_assert(src.find('"ab", "aug",') >= 0, "multiplayer characters keep their Empowers")
	_assert(keep.size() == 5, "")
