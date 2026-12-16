extends SceneTree
# 6.3.0 Dual wield: a melee weapon in the off hand swings with every attack, two trails that cross.
# Two handed weapons in one hand are slower and weaker until Strength (Might) takes it away.
const Dual := preload("res://dual.gd")
const Items := preload("res://items.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_equip()
	test_swing()
	test_damage()
	test_heavy()
	test_ranged()
	test_back()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _arena(cls := "Warrior") -> World:
	var w := World.new(); w.init_game(7979, "ENDLESS")
	w.add_player("1", "H", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	w.players["1"]["x"] = 4.5; w.players["1"]["y"] = 6.5
	return w

func _weapon(w: World, kind: String, v := 0) -> Dictionary:
	var it := w.make_item("weapon", 1, "Warrior", kind)
	it["v"] = v; it["mods"] = {}; it.erase("asp"); it.erase("set"); it.erase("so")
	return it

func test_equip() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["inv"] = [_weapon(w, "Shortsword"), _weapon(w, "Bow")]
	_assert(not w.equip_off("1", 1) and p["inv"].size() == 2, "a bow does not go in the off hand")
	_assert(w.equip_off("1", 0) and p["inv"].size() == 1, "a short sword goes in the off hand, the empty hand leaves nothing in the bag")
	_assert(str(p["gear"]["off"]["wt"]) == "Shortsword" and str(p["gear"]["off"]["slot"]) == "weapon", "the off hand holds it, still a weapon")
	_assert(Dual.active(w, p), "with a sword in the main hand both hands swing")

func test_swing() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["gear"]["weapon"] = _weapon(w, "Sword")
	p["inv"] = [_weapon(w, "Axe")]
	w.equip_off("1", 0)
	w.slashes.clear()
	w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
	w.tick(0.02)
	var swings := w.slashes.filter(func(s): return s.has("wt"))
	_assert(swings.size() == 2, "one attack, two swings (%d)" % swings.size())
	_assert(swings.size() == 2 and int(swings[0].get("n", 0)) != int(swings[1].get("n", 0)), "the two trails go opposite ways")
	_assert(swings.size() == 2 and str(swings[1]["wt"]) == "Axe", "the second swing is the off hand axe")
	_assert(is_equal_approx(float(p["cd"]), maxf(float(World.WEAPONS["Sword"]["cd"]), float(World.WEAPONS["Axe"]["cd"]))), "the attack waits for the slower weapon (%.2f)" % float(p["cd"]))

func _hurt(w: World, swings: int) -> int:
	var p: Dictionary = w.players["1"]
	p["crit"] = -5.0
	w._spawn_enemy(Vector2i(6, 6), false, "S")
	var e: Dictionary = w.enemies[0]
	e["x"] = 5.6; e["y"] = 6.5; e["max_hp"] = 1000000; e["hp"] = 1000000; e["spd"] = 0.0; e["def"] = 0
	p["fx"] = 1.0; p["fy"] = 0.0
	for i in swings:
		p["cd"] = 0.0; e["x"] = 5.6; e["y"] = 6.5 # knockback pushes it away: back in reach
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
		w.tick(0.001)
		e["bld_t"] = 0.0; e["slow_t"] = 0.0; e["stun_t"] = 0.0; e["shred_t"] = 0.0
	return 1000000 - int(e["hp"])

func test_damage() -> void:
	var w1 := _arena(); var p1: Dictionary = w1.players["1"]
	p1["gear"]["weapon"] = _weapon(w1, "Mace", 10); p1["atk"] = 40
	var one := _hurt(w1, 20)
	var w2 := _arena(); var p2: Dictionary = w2.players["1"]
	p2["gear"]["weapon"] = _weapon(w2, "Mace", 10); p2["atk"] = 40
	p2["inv"] = [_weapon(w2, "Mace", 10)]; w2.equip_off("1", 0)
	var two := _hurt(w2, 20)
	var ratio := float(two) / maxf(1.0, float(one))
	_assert(ratio > 1.3 and ratio < 1.6, "two maces hit about 45%% harder per attack than one (%d vs %d, x%.2f)" % [two, one, ratio])

func test_heavy() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["gear"]["weapon"] = _weapon(w, "Greatsword")
	p["inv"] = [_weapon(w, "Maul")]; w.equip_off("1", 0)
	var cd0 := maxf(float(World.WEAPONS["Greatsword"]["cd"]), float(World.WEAPONS["Maul"]["cd"])) / float(World.WEAPONS["Greatsword"]["cd"])
	_assert(is_equal_approx(Dual.cd_mult(w, p), cd0 * 1.3), "two heavy weapons with no Strength: 30%% slower (x%.2f)" % Dual.cd_mult(w, p))
	_assert(is_equal_approx(Dual.main_mult(w, p), 0.75) and Dual.off_mult(w, p) < float(World.WEAPONS["Maul"]["mult"]) * Dual.OFF_POWER, "and weaker blows")
	p["at"] = {"heavy": 5} # 6.4.0 Heavy Handling: 2 Strength per rank
	_assert(is_equal_approx(Dual.main_mult(w, p), 0.875), "half the Strength takes half of it away")
	p["at"] = {"heavy": 10}
	_assert(is_equal_approx(Dual.cd_mult(w, p), cd0) and is_equal_approx(Dual.main_mult(w, p), 1.0) and is_equal_approx(Dual.off_mult(w, p), float(World.WEAPONS["Maul"]["mult"]) * Dual.OFF_POWER), "full Strength removes every penalty")
	var w2 := _arena()
	var q: Dictionary = w2.players["1"]
	q["gear"]["weapon"] = _weapon(w2, "Greatsword")
	_assert(is_equal_approx(Dual.cd_mult(w2, q), 1.0) and is_equal_approx(Dual.main_mult(w2, q), 1.0), "a two handed weapon with nothing in the off hand has no penalty")

func test_ranged() -> void:
	var w := _arena("Ranger")
	var p: Dictionary = w.players["1"]
	p["gear"]["weapon"] = _weapon(w, "Bow")
	p["inv"] = [_weapon(w, "Dagger")]; w.equip_off("1", 0)
	_assert(not Dual.active(w, p) and Dual.text(w, p).contains("melee"), "a bow in the main hand: the off hand dagger waits")
	w.projectiles.clear(); w.slashes.clear()
	w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
	w.tick(0.02)
	_assert(w.slashes.filter(func(s): return s.has("wt")).is_empty() and not w.projectiles.is_empty(), "it shoots, no swing")

func test_back() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["inv"] = [_weapon(w, "Shortsword"), w.make_item("off", 1, "Warrior", "Shield")]
	w.equip_off("1", 0)
	w.equip_inv_item("1", 0)
	_assert(Items.kind_of(p["gear"]["off"]) == "Shield", "a shield goes back in the off hand")
	var back: Dictionary = p["inv"][0]
	_assert(str(back.get("wt", "")) == "Shortsword" and str(back["slot"]) == "weapon", "the short sword goes to the bag as a weapon")
	w.equip_off("1", 0)
	_assert(w.unequip_item("1", 100 + Items.SLOTS.find("off")) and str(p["inv"].back().get("wt", "")) == "Shortsword", "Take off puts the off hand weapon in the bag")
	_assert(str(p["gear"]["off"]["name"]) == "Empty", "and leaves the hand empty")
