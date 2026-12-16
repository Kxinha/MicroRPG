extends SceneTree
# 6.6.0 Damage types of the monsters: every monster strikes with slash, pierce, blunt, fire, ice, storm,
# poison, necro or holy, each with an effect on the hero; armor rolls physical, magic or balanced
# resistance; monsters are weak or hard against the heroes' types.
const Foes := preload("res://foes.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_types()
	test_effects()
	test_dots()
	test_resist()
	test_armor_res()
	test_shots()
	test_weakness()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _arena(cls := "Warrior") -> World:
	var w := World.new(); w.init_game(8282, "ENDLESS")
	w.add_player("1", "H", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	var p: Dictionary = w.players["1"]
	p["x"] = 4.5; p["y"] = 6.5; p["max_hp"] = 100000; p["hp"] = 100000; p["def"] = 0
	return w

func _hit(w: World, t: String, dmg: int, odds := 1.0) -> int:
	var p: Dictionary = w.players["1"]
	p["invuln"] = 0.0
	var hp := int(p["hp"])
	w._pierce = true # no dodge, no armor: the number is the hit
	w._dmg_type = t; w._dmg_odds = odds
	w._damage_player(p, dmg, "Test")
	return hp - int(p["hp"])

func test_types() -> void:
	_assert(Foes.of({"k": "S", "name": "Slime"}) == "poison" and Foes.of({"k": "G", "name": "Goblin"}) == "slash", "Slimes poison, Goblins slash")
	_assert(Foes.of({"k": "A", "name": "Skeleton Archer"}) == "pierce" and Foes.of({"k": "O", "name": "Orc Brute"}) == "blunt", "archers pierce, brutes crush")
	_assert(Foes.of({"k": "W", "name": "Dark Mage"}) == "fire" and Foes.of({"k": "X", "name": "Frost Wyrm"}) == "ice" and Foes.of({"k": "e", "name": "Storm Elemental"}) == "storm", "mages burn, wyrms freeze, elementals shock")
	_assert(Foes.of({"k": "B", "name": "Magma Lord"}) == "fire" and Foes.of({"k": "B", "name": "Bone Tyrant"}) == "necro", "bosses go by their name")
	_assert(Foes.of({"k": "?", "name": "Anything Else"}) == "slash", "an unknown monster slashes")
	var ok := true
	for k in World.ENEMY_DEFS: if not Foes.of({"k": k, "name": World.ENEMY_DEFS[k]["name"]}) in Foes.PHYS + Foes.MAGIC: ok = false
	_assert(ok, "every monster has a type")

func test_effects() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	_hit(w, "slash", 300)
	_assert(float(p.get("hbl_t", 0.0)) > 0.0 and int(p.get("hbl_d", 0)) == 30, "a slash makes you bleed 30% of the hit over 3 s")
	_hit(w, "fire", 300)
	_assert(float(p.get("hbu_t", 0.0)) > 0.0, "fire sets you burning")
	_hit(w, "ice", 50)
	_assert(float(p.get("slow_t", 0.0)) > 0.0, "ice chills: slower walk")
	_hit(w, "poison", 350)
	_assert(float(p.get("poison_t", 0.0)) > 0.0 and int(p.get("psn_d", 1)) > 1, "poison poisons by the size of the hit")
	_hit(w, "blunt", 50)
	_assert(Foes.atk_wait(p) > 1.0, "a blunt blow dazes: slower attacks")
	_hit(w, "pierce", 50)
	_assert(Foes.def_mult(p) == 0.5, "a pierce breaks the armor: it holds half")
	_hit(w, "necro", 50)
	p["hp"] = 1000
	w._heal_hero(p, 100)
	_assert(int(p["hp"]) == 1050, "necrotic withers: heals are halved")
	p["mp"] = 100.0; p["max_mp"] = 100.0
	var f := _arena("Mage")
	var q: Dictionary = f.players["1"]
	q["max_mp"] = 100.0; q["mp"] = 100.0
	_hit(f, "storm", 50)
	_assert(float(q["mp"]) < 100.0, "storm shocks: mana drains")
	var g := _arena()
	var r: Dictionary = g.players["1"]
	_hit(g, "slash", 300, 0.0)
	_assert(float(r.get("hbl_t", 0.0)) <= 0.0, "the effect is a chance, not every hit")
	var b := Foes.chance({"k": "B", "ai": "boss"}); var el := Foes.chance({"k": "G", "affix": "Swift"})
	_assert(b > Foes.CHANCE and el > Foes.CHANCE, "bosses and elites bring their effects more often")
	# a potion washes it all
	w._dmg_type = ""
	p["pot"] = 3; p["hp"] = 500
	Foes.cure(p)
	_assert(float(p.get("hbl_t", 0.0)) == 0.0 and float(p.get("wit_t", 0.0)) == 0.0 and Foes.def_mult(p) == 1.0, "a potion cures bleeding, burning and the rest")

func test_dots() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	_hit(w, "slash", 300)
	var hp := int(p["hp"])
	for _k in 40: Foes.tick(w, p, 0.1)
	_assert(hp - int(p["hp"]) >= 80 and hp - int(p["hp"]) <= 95, "bleeding takes about 30%% of the hit (%d of 300)" % (hp - int(p["hp"])))
	_assert(float(p["hbl_t"]) == 0.0 and int(p.get("hbl_d", 0)) == 0, "and stops")
	p["hp"] = 5
	_hit(w, "fire", 3000)
	p["hp"] = 5
	for _k in 40: Foes.tick(w, p, 0.1)
	_assert(int(p["hp"]) == 1, "burning never kills, it leaves 1 life")

func test_resist() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["at"] = {"rmag": 10}
	w._pierce = false
	p["invuln"] = 0.0; p["hp"] = 100000
	var before := int(p["hp"])
	w._dmg_type = "fire"; w._dmg_odds = 0.0
	w._damage_player(p, 1000, "Test")
	var mag := before - int(p["hp"])
	p["invuln"] = 0.0; before = int(p["hp"])
	w._dmg_type = "slash"; w._dmg_odds = 0.0
	w._damage_player(p, 1000, "Test")
	var phys := before - int(p["hp"])
	_assert(mag > 0 and phys > mag, "Magic Resist cuts fire but not slashes (%d vs %d)" % [mag, phys])

func test_armor_res() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var robe: Dictionary = w.make_item("armor", 7, "Mage", "Robe")
	_assert(robe.get("rs", "") in ["p", "m", "b"], "a new body armor rolls its resistance")
	var helm: Dictionary = w.make_item("head", 7, "Warrior", "Helm")
	_assert(Foes.has_res(helm) and not Foes.has_res(w.make_item("ring", 3, "Warrior", "ring")), "helmets too, rings never")
	var old := robe.duplicate(); old.erase("rs")
	_assert(Foes.res_kind(old) == Foes.res_kind(old) and Foes.res_kind(old) != "", "a piece from before gets one from its name, always the same")
	robe["rs"] = "m"
	_assert(Foes.res_of(robe) == [0.0, 28.0], "a Void magic robe gives 28% Magic Resist")
	helm["rs"] = "m"
	_assert(Foes.res_of(helm)[1] == 14.0, "a helmet gives half")
	robe["rs"] = "b"
	_assert(is_equal_approx(Foes.res_of(robe)[0], 16.8) and is_equal_approx(Foes.res_of(robe)[1], 16.8), "balanced gives 60% of it to both")
	robe["rs"] = "m"
	p["gear"]["armor"] = robe; p["gear"]["head"] = helm
	_assert(Foes.gear_res(p) == [0.0, 42.0], "worn pieces add up")
	helm["rs"] = "m"; robe["r"] = "Void"
	p["gear"]["head"] = helm.duplicate(); p["gear"]["head"]["r"] = "Void"
	_assert(Foes.gear_cut(p, "ice", 100) == 58 and Foes.gear_cut(p, "slash", 100) == 100, "magic armor cuts magic blows only")
	var mm := 0; var pp := 0
	for i in 300:
		var k := Foes._pick(float(i) / 300.0, 0)
		if k == "m": mm += 1
		elif k == "p": pp += 1
	_assert(mm > pp * 2, "robes lean magic")
	var pp2 := 0; var mm2 := 0
	for i in 300:
		var k := Foes._pick(float(i) / 300.0, 2)
		if k == "m": mm2 += 1
		elif k == "p": pp2 += 1
	_assert(pp2 > mm2 * 2, "plate leans physical")
	_assert(Foes.res_text(robe).contains("Magic Resist"), "the bag says it")

func test_shots() -> void:
	var w := _arena()
	w._dw_flush()
	w._dt_e = "fire"
	w.projectiles.append({"x": 1.0, "y": 1.0, "vx": 0.0, "vy": 0.0, "dmg": 1, "t": 1.0, "from_player": false, "col": "enemy"})
	w.projectiles.append({"x": 1.0, "y": 1.0, "vx": 0.0, "vy": 0.0, "dmg": 1, "t": 1.0, "from_player": true})
	w._add_zone(Vector2(5, 5), 1.0, 1.0, 5)
	w._dw_flush()
	_assert(str(w.projectiles[0].get("dt", "")) == "fire" and not w.projectiles[1].has("dt"), "a monster's shot carries its type, a hero's does not")
	_assert(str(w.zones[-1].get("dt", "")) == "fire", "and its zones too")
	_assert(Foes.shot_type({"col": "ice"}) == "ice" and Foes.shot_type({"dt": "pierce", "col": "ice"}) == "pierce", "a shot without a mark goes by its look")
	# the full way: a Skeleton Archer's arrow is physical now
	var p: Dictionary = w.players["1"]
	p["at"] = {"rphys": 10}
	w._spawn_enemy(Vector2i(10, 6), false, "A")
	var e: Dictionary = w.enemies[-1]
	e["x"] = 9.5; e["y"] = 6.5; e["state"] = "CHASE"; e["cd"] = 0.0
	var tagged := false
	for _k in 60:
		w._tick_enemies(0.05)
		for pr in w.projectiles:
			if not pr.get("from_player", false) and str(pr.get("dt", "")) == "pierce": tagged = true
		if tagged: break
	_assert(tagged, "a Skeleton Archer shoots pierce arrows")

func test_weakness() -> void:
	var slime := {"k": "S", "name": "Slime"}
	_assert(is_equal_approx(Foes.hit_mult(slime, "Axe", ""), 1.25) and is_equal_approx(Foes.hit_mult(slime, "Spear", ""), 0.75), "slimes are weak to slashes, hard against pierce")
	_assert(is_equal_approx(Foes.hit_mult(slime, "", "fire"), 1.25), "and weak to fire")
	_assert(is_equal_approx(Foes.hit_mult({"k": "H", "name": "Necromancer"}, "Hammer", ""), 1.25), "undead are weak to blunt")
	_assert(is_equal_approx(Foes.hit_mult(slime, "Staff", ""), 1.0), "a staff's blow has no type")
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	p["book"] = ["fire_nova"]; p["max_mp"] = 500.0; p["mp"] = 500.0; p["atk"] = 400
	w._spawn_enemy(Vector2i(5, 6), false, "X")
	var ice: Dictionary = w.enemies[-1]
	w._spawn_enemy(Vector2i(5, 7), false, "W")
	var fire: Dictionary = w.enemies[-1]
	for e in [ice, fire]:
		e["max_hp"] = 1000000; e["hp"] = 1000000; e["def"] = 0; e["spd"] = 0.0; e["affix"] = ""
	ice["x"] = 5.2; ice["y"] = 6.5; fire["x"] = 4.5; fire["y"] = 7.4
	World.Magic.cast(w, "1", "fire_nova", false)
	var li := 1000000 - int(ice["hp"]); var lf := 1000000 - int(fire["hp"])
	_assert(lf > 0 and float(li) / float(lf) > 1.5, "Fire Nova hurts a Frost Wyrm more than a Dark Mage (%d vs %d)" % [li, lf])
	_assert(w._hit_el == "", "the school is forgotten after the cast")
