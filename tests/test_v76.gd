extends SceneTree
# 6.0.0 Arsenal: eight new weapon kinds, slash / pierce / blunt with their effects, weapons, body armor,
# helmets and shields open to every class, and the weight of the armor (light, medium, heavy).
const Items := preload("res://items.gd")
const Arms := preload("res://arms.gd")
const Actors := preload("res://actors.gd")
const NEW := ["Battleaxe", "Maul", "Poleaxe", "Halberd", "Mace", "Knuckles", "Shortsword", "Throwing"]
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_kinds()
	test_open_gear()
	test_damage_types()
	test_bleed_ticks()
	test_blunt_boss()
	test_armor_weight()
	test_swing_lands()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _arena(cls := "Warrior") -> World:
	var w := World.new(); w.init_game(7676, "ENDLESS")
	w.add_player("1", "H", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	w.players["1"]["x"] = 4.5; w.players["1"]["y"] = 6.5
	return w

func test_kinds() -> void:
	var ok := true
	for k in NEW:
		if not (k in Items.KINDS and Items.NAMES.has(k) and Items.NAMES[k].size() == 8 and Items.POWERS.has(k) and Items.ROW.has(k) and World.WEAPONS.has(k) and Arms.DT.has(k)):
			ok = false; print("  missing data for ", k)
		for t in 7:
			if not Actors.CELL.has("%s_%d" % [k, t]): ok = false; print("  no hand sprite ", k, t)
		if Items.slot_of(k) != "weapon": ok = false
	_assert(ok, "the eight new weapons have names, powers, icons, hand sprites and a damage type")
	var sum_ok := true
	for k in Arms.DT:
		var s := 0.0
		for d in Arms.DT[k]: s += float(Arms.DT[k][d])
		if absf(s - 1.0) > 0.001: sum_ok = false
	_assert(sum_ok, "every weapon's damage types add up to 100%")
	_assert(float(World.WEAPONS["Halberd"]["reach"]) > float(World.WEAPONS["Sword"]["reach"]) and float(World.WEAPONS["Halberd"]["cd"]) > float(World.WEAPONS["Sword"]["cd"]), "the halberd reaches farther and swings slower than a longsword")
	_assert(float(World.WEAPONS["Knuckles"]["cd"]) < float(World.WEAPONS["Dagger"]["cd"]) and float(World.WEAPONS["Knuckles"]["reach"]) < float(World.WEAPONS["Dagger"]["reach"]), "knuckles are the fastest and the shortest")
	var dps := []
	for k in NEW:
		if not World.WEAPONS[k]["ranged"]: dps.append(float(World.WEAPONS[k]["mult"]) / float(World.WEAPONS[k]["cd"]))
	_assert(dps.max() / dps.min() < 1.35, "melee damage per second of the new weapons stays close (%.2f to %.2f)" % [dps.min(), dps.max()])

func test_open_gear() -> void:
	_assert(Items.can_use("Halberd", "Mage") and Items.can_use("armor", "Mage") and Items.can_use("Robe", "Warrior") and Items.can_use("Helm", "Cleric") and Items.can_use("Shield", "Mage"), "a mage may wear plate and swing a halberd, a warrior may wear a robe")
	_assert(not Items.can_use("Tome", "Warrior") and not Items.can_use("Phylactery", "Rogue"), "off hand pieces made for one class mechanic stay with it")
	var w := _arena("Warrior")
	var other := 0
	for i in 400:
		var it := w.make_item("weapon", 1, "Warrior")
		if not str(it["wt"]) in World.CLASS_WEAPONS["Warrior"]: other += 1
	_assert(other > 30 and other < 160, "about a fourth of a warrior's weapon finds look past the warrior's own (%d of 400)" % other)
	var p: Dictionary = w.players["1"]
	var robe := w.make_item("armor", 2, "Mage", "Robe")
	p["inv"].append(robe)
	_assert(w.equip_inv_item("1", p["inv"].size() - 1) and Items.kind_of(p["gear"]["armor"]) == "Robe", "a warrior can put a robe on")

func test_damage_types() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var e := {"id": 1, "k": "G", "x": 5.0, "y": 6.5, "hp": 100000, "max_hp": 100000}
	var bled := 0; var shred := 0; var slow := 0
	for i in 400:
		e.erase("bld_t"); e.erase("shred_t"); e.erase("slow_t"); e.erase("stun_t")
		Arms.on_hit(w, p, e, "Sword", 100, false)
		if float(e.get("bld_t", 0.0)) > 0.0: bled += 1
		if float(e.get("shred_t", 0.0)) > 0.0: shred += 1
		if float(e.get("slow_t", 0.0)) > 0.0: slow += 1
	_assert(bled > 20 and shred > 10 and slow == 0, "a longsword (slash and pierce) makes enemies bleed and opens armor, never slows (%d, %d, %d)" % [bled, shred, slow])
	e["shred_t"] = 3.0; e["shred_m"] = Arms.SHRED
	var d := Arms.on_hit(w, p, e, "Wand", 100, false)
	_assert(d == 115, "an open armor takes 15%% more damage, even from a magic weapon (%d)" % [d])
	e["shred_t"] = 0.0
	var stun := 0
	for i in 400:
		e.erase("slow_t"); e.erase("stun_t")
		Arms.on_hit(w, p, e, "Maul", 100, false)
		if float(e.get("stun_t", 0.0)) > 0.0: stun += 1
	_assert(stun > 5 and stun < 80, "a maul sometimes stuns (%d of 400)" % stun)

func test_bleed_ticks() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	w._spawn_enemy(Vector2i(8, 6), false, "S")
	var e: Dictionary = w.enemies[0]
	e["max_hp"] = 100000; e["hp"] = 100000
	Arms.bleed(w, e, p, 2.0, 1.0)
	for i in 60: w._tick_enemies(0.05)
	_assert(int(e["hp"]) < 100000 and float(e["bld_t"]) <= 0.0, "bleeding hurts over time and stops (%d)" % int(e["hp"]))

func test_blunt_boss() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var b := {"id": 2, "k": "B", "x": 5.0, "y": 6.5, "hp": 100000, "max_hp": 100000}
	var stun := 0; var slow := 0
	for i in 300:
		b.erase("stun_t"); b.erase("slow_t")
		Arms.on_hit(w, p, b, "Maul", 100, true)
		if float(b.get("stun_t", 0.0)) > 0.0: stun += 1
		if float(b.get("slow_t", 0.0)) > 0.0: slow += 1
	_assert(stun == 0 and slow > 10, "blunt blows slow a boss but never stun it")

func test_armor_weight() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	var base := int(p["max_hp"])
	p["gear"]["armor"] = w.make_item("armor", 2, "Warrior", "armor")
	p["gear"]["head"] = w.make_item("head", 2, "Warrior", "Helm")
	w._armor_life(p)
	var heavy := int(p["max_hp"])
	_assert(heavy > base and is_equal_approx(Arms.fx(p, "dr"), 8.0) and Arms.fx(p, "spd") < 0.0, "full heavy armor: more life (%d to %d), 8%% less damage, slower" % [base, heavy])
	p["gear"]["armor"] = w.make_item("armor", 2, "Mage", "Robe")
	p["gear"]["head"] = w.make_item("head", 2, "Mage", "Hat")
	w._armor_life(p)
	_assert(int(p["max_hp"]) == base and int(p["arm_hp"]) == 0, "back in light cloth the extra life is gone (%d)" % int(p["max_hp"]))
	_assert(is_equal_approx(Arms.fx(p, "dodge"), 7.0) and Arms.fx(p, "spd") > 0.0, "light armor dodges more and runs faster")
	p["gear"]["head"] = w.make_item("head", 2, "Warrior", "Helm")
	_assert(absf(Arms.fx(p, "dodge") - 7.0 * 2.0 / 3.0) < 0.01, "the head counts a third, the body two thirds")

func test_swing_lands() -> void:
	var w := _arena("Warrior")
	var p: Dictionary = w.players["1"]
	p["gear"]["weapon"] = w.make_item("weapon", 1, "Warrior", "Halberd")
	w._spawn_enemy(Vector2i(6, 6), false, "S")
	var e: Dictionary = w.enemies[0]
	e["x"] = 4.5 + 2.2; e["y"] = 6.5; e["max_hp"] = 100000; e["hp"] = 100000; e["spd"] = 0.0
	p["fx"] = 1.0; p["fy"] = 0.0
	for i in 10:
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
		w.tick(0.05)
	_assert(int(e["hp"]) < 100000, "a halberd hits an enemy 2.2 steps away (%d)" % int(e["hp"]))
	p["gear"]["weapon"] = w.make_item("weapon", 1, "Warrior", "Knuckles")
	e["hp"] = 100000; p["cd"] = 0.0
	for i in 10:
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
		w.tick(0.05)
	_assert(int(e["hp"]) == 100000, "knuckles do not reach that far")
