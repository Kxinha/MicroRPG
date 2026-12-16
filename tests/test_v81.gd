extends SceneTree
# 6.5.0 Magic: seven schools of four spells, learned by school ranks or scrolls, put on the spell
# keys 1 to 5 from the Spellbook; staffs carry three spells of one school on the keys 6, 7, 8.
const Attrs := preload("res://attrs.gd")
const Magic := preload("res://magic.gd")
const Market := preload("res://market.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_table()
	test_learning()
	test_keys()
	test_cast_bolt()
	test_kinds()
	test_summon_fades()
	test_staff()
	test_scroll_floor()
	test_market()
	test_touch()
	test_migrate()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _arena(cls := "Mage") -> World:
	var w := World.new(); w.init_game(8181, "ENDLESS")
	w.add_player("1", "H", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	var p: Dictionary = w.players["1"]
	p["x"] = 4.5; p["y"] = 6.5; p["fx"] = 1.0; p["fy"] = 0.0
	p["max_mp"] = 500.0; p["mp"] = 500.0
	return w

func _foe(w: World, x := 6.0) -> Dictionary:
	w._spawn_enemy(Vector2i(int(x), 6), false, "S")
	var e: Dictionary = w.enemies[-1]
	e["x"] = x; e["y"] = 6.5; e["max_hp"] = 1000000; e["hp"] = 1000000; e["spd"] = 0.0; e["def"] = 0
	return e

func test_table() -> void:
	_assert(Magic.ORDER.size() == 28 and Magic.SPELLS.size() == 28, "seven schools of four spells")
	var ok := true
	for sch in Magic.SCHOOLS:
		var four: Array = Magic.ORDER.filter(func(id): return Magic.school_of(id) == sch)
		var kinds := four.map(func(id): return str(Magic.SPELLS[id][3]))
		if four.size() != 4 or not "summon" in kinds or not "bolt" in kinds: ok = false
		if not Magic.SUMMON_MK.values().has(str(World.MINIONS.keys().filter(func(k): return World.MINIONS[k].get("sch", "") == sch)[0])): ok = false
	_assert(ok, "every school has a bolt and a summon, and its summon is a minion of that school")
	_assert(Attrs.LIST.size() == 8 and str(Attrs.LIST[7][0]) == "sch" and Attrs.LIST[7][4].size() == 7, "Intelligence's schools are an attribute group of seven")

func test_learning() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	_assert(Magic.known(p).is_empty(), "a new hero knows no school spell")
	p["tp"] = 10
	_assert(Attrs.spend(w, p, "s_fire"), "a point buys Fire rank 1")
	_assert(Magic.knows(p, "fire_bolt") and not Magic.knows(p, "fire_nova"), "Fire rank 1 teaches Fire Bolt, not yet Fire Nova")
	p["at"]["s_fire"] = 4
	_assert(Magic.knows(p, "fire_nova") and not Magic.knows(p, "firestorm"), "rank 4 teaches the second spell")
	p["at"]["s_fire"] = 10
	_assert(Magic.knows(p, "fire_golem"), "rank 10 teaches the summon")
	_assert(Magic.learn(w, p, "ice_shard") and "ice_shard" in p["book"], "a scroll teaches a spell of another school")
	_assert(not Magic.learn(w, p, "ice_shard"), "a known spell is not learned twice")
	p["sl"] = ["", "-", "", "", ""]
	Magic.learn(w, p, "spark")
	_assert(Magic.slot(p, 1) == "spark", "a new spell goes on the first empty key")
	var base := Magic.power(p, "fire_bolt", false)
	p["at"]["s_fire"] = 0
	_assert(Magic.power(p, "fire_bolt", false) < base, "school ranks make its spells stronger")
	_assert(is_equal_approx(Magic.power(p, "fire_bolt", true) / Magic.power(p, "fire_bolt", false), Magic.STAFF_BONUS), "a staff spell is 20% stronger")

func test_keys() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["book"] = ["fire_bolt", "spark"]
	var fb := Magic.ORDER.find("fire_bolt")
	_assert(w.set_spell_slot("1", 0 * 64 + fb) and Magic.slot(p, 0) == "fire_bolt", "a known spell goes on key 1")
	_assert(not w.set_spell_slot("1", 1 * 64 + Magic.ORDER.find("hail")), "an unknown spell cannot be put on a key")
	_assert(w.set_spell_slot("1", 3 * 64 + fb) and Magic.slot(p, 3) == "fire_bolt" and Magic.slot(p, 0) == "", "one spell sits on one key: moving it frees the old key")
	_assert(w.set_spell_slot("1", 2 * 64 + Magic.EMPTY) and Magic.slot(p, 2) == "-", "a key can be emptied")
	_assert(not w.cast_spell("1", 2), "an empty key casts nothing")
	_assert(w.set_spell_slot("1", 2 * 64 + Magic.CLASS_SPELL) and Magic.slot(p, 2) == "", "and given back its class spell")
	_assert(not w.set_spell_slot("1", 5 * 64 + fb) and not w.set_spell_slot("1", -3), "codes out of range do nothing")

func test_cast_bolt() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["book"] = ["fire_bolt"]; p["sl"] = ["fire_bolt", "", "", "", ""]
	_foe(w, 8.0)
	var mp := float(p["mp"]); var n := w.projectiles.size()
	_assert(w.cast_spell("1", 0), "key 1 casts the school spell on it")
	_assert(float(p["mp"]) < mp, "it costs mana")
	_assert(w.projectiles.size() > n and str(w.projectiles[-1].get("el", "")) == "fire", "Fire Bolt flies as a fire projectile")
	_assert(Magic.left(p, "fire_bolt") > 0.0 and not w.cast_spell("1", 0), "then waits its cooldown")
	Magic.tick(p, 10.0)
	_assert(Magic.left(p, "fire_bolt") <= 0.0 and w.cast_spell("1", 0), "and is ready again after it")
	w.is_safe = true
	Magic.tick(p, 10.0)
	_assert(not w.cast_spell("1", 0), "no spells in the sanctuary")
	w.is_safe = false
	p["book"] = []; p["at"] = {}
	Magic.tick(p, 10.0)
	_assert(not w.cast_spell("1", 0), "a spell the hero does not know is not cast")
	var f := _arena("Warrior")
	var q: Dictionary = f.players["1"]
	q["book"] = ["fire_bolt"]; q["sl"] = ["fire_bolt", "", "", "", ""]; q["mp"] = 100.0
	_assert(f.uses_fury(q) and f.cast_spell("1", 0) and float(q["mp"]) < 100.0, "fury heroes pay school spells with fury")

func test_kinds() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["book"] = Magic.ORDER.duplicate()
	var e := _foe(w, 5.6)
	var hp := int(e["hp"])
	_assert(Magic.cast(w, "1", "fire_nova", false) and int(e["hp"]) < hp and float(e.get("burn_t", 0.0)) > 0.0, "Fire Nova hurts and burns what is near")
	hp = int(e["hp"])
	_assert(Magic.cast(w, "1", "frost_ring", false) and int(e["hp"]) < hp and float(e.get("stun_t", 0.0)) > 0.0, "Frost Ring freezes")
	var e2 := _foe(w, 7.0)
	var h2 := int(e2["hp"]); hp = int(e["hp"])
	_assert(Magic.cast(w, "1", "chain_spark", false) and int(e["hp"]) < hp and int(e2["hp"]) < h2, "Chain Spark jumps to a second foe")
	var tn := w.totems.size()
	_assert(Magic.cast(w, "1", "toxic_cloud", false) and w.totems.size() == tn + 1 and str(w.totems[-1]["kind"]) == "toxic", "Toxic Cloud leaves poison ground")
	_assert(Magic.cast(w, "1", "blessed_ground", false) and str(w.totems[-1]["kind"]) == "holy", "Blessed Ground is a walking holy circle")
	p["hp"] = 10
	var e3hp := int(e["hp"])
	_assert(Magic.cast(w, "1", "drain_life", false) and int(p["hp"]) > 10 and int(e["hp"]) < e3hp, "Drain Life heals from what it hurts")

func test_summon_fades() -> void:
	for cls in ["Mage", "Summoner"]:
		var w := _arena(cls)
		var p: Dictionary = w.players["1"]
		p["book"] = ["fire_golem", "seraph"]
		_assert(Magic.cast(w, "1", "fire_golem", false), "%s summons a Fire Golem" % cls)
		var g: Dictionary = w.totems[-1]
		_assert(str(g.get("mk", "")) == "fgolem" and str(World.MINIONS["fgolem"]["sch"]) == "fire", "it is a fire minion")
		Magic.tick(p, 99.0)
		_assert(Magic.cast(w, "1", "fire_golem", false) and w.totems.filter(func(t): return str(t.get("mk", "")) == "fgolem").size() == 1, "casting it again replaces the old one")
		for _k in 27: w._tick_totems(1.0)
		_assert(w.totems.filter(func(t): return str(t.get("mk", "")) == "fgolem").is_empty(), "%s's school summon fades after 25 s" % cls)

func test_staff() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var st: Dictionary = w.make_item("weapon", 3, "Mage", "Staff")
	var sp: Array = st.get("sps", [])
	_assert(sp.size() == 3 and sp.all(func(id): return Magic.school_of(id) == Magic.school_of(sp[0])), "a new staff carries 3 spells of one school")
	var old := st.duplicate(); old.erase("sps")
	_assert(Magic.staff_spells(old) == Magic.staff_spells(old) and Magic.staff_spells(old).size() == 3, "a staff from before gets its spells from its name, always the same")
	p["gear"]["weapon"] = w.make_item("weapon", 1, "Warrior", "Sword")
	_assert(not w.cast_spell("1", 5), "without a staff the staff keys do nothing")
	p["gear"]["weapon"] = st
	_foe(w, 8.0)
	_assert(Magic.known(p).is_empty() and w.cast_spell("1", 5), "with it, key 6 casts its first spell, nothing learned needed")
	_assert(w.cast_spell("1", 6) and w.cast_spell("1", 7), "keys 7 and 8 its other two")
	_assert(not w.cast_spell("1", 8), "there is no ninth key")
	var wand: Dictionary = w.make_item("weapon", 2, "Mage", "Wand")
	_assert(Magic.staff_spells(wand).size() == 3, "wands and scepters carry spells too")

func test_scroll_floor() -> void:
	var w := _arena()
	var a: Dictionary = w.players["1"]
	w.add_player("2", "B", "Cleric")
	var b: Dictionary = w.players["2"]
	b["x"] = 12.5; b["y"] = 3.5
	Magic.drop_scroll(w, Vector2(a["x"], a["y"]), "hail")
	w.tick(0.05)
	_assert(Magic.knows(a, "hail") and w.items.filter(func(it): return it["k"] == "SC").is_empty(), "walking over a scroll reads it for good")
	Magic.drop_scroll(w, Vector2(a["x"], a["y"]), "hail")
	w.tick(0.05)
	_assert(w.items.filter(func(it): return it["k"] == "SC").size() == 1, "a known scroll stays on the floor for friends")
	b["x"] = a["x"]; b["y"] = a["y"]
	w.tick(0.05)
	_assert(Magic.knows(b, "hail") and w.items.filter(func(it): return it["k"] == "SC").is_empty(), "and the friend who lacks it reads it")
	w.floor_num = 1
	var n := 0
	for _k in 200: Magic.maybe_scroll(w, Vector2(5, 5), 1.0)
	_assert(w.items.filter(func(it): return it["k"] == "SC").is_empty(), "no scrolls on floor 1")
	w.floor_num = 20
	for _k in 2000: Magic.maybe_scroll(w, Vector2(5, 5), 0.1)
	n = w.items.filter(func(it): return it["k"] == "SC").size()
	_assert(n > 140 and n < 260, "the chance is kept (%d of 2000 at 10%%)" % n)

func test_market() -> void:
	var w := World.new(); w.init_game(7777, "ENDLESS")
	w.add_player("1", "H", "Mage")
	w.floor_num = 10; w.gen_floor()
	var scrolls: Array = w.items.filter(func(it): return it["k"] == "MK" and it.has("sp"))
	_assert(scrolls.size() == 2 and str(scrolls[0]["sp"]) != str(scrolls[1]["sp"]), "the Market sells two different scrolls")
	var ped: Dictionary = scrolls[0]
	var p: Dictionary = w.players["1"]
	p["x"] = ped["x"]; p["y"] = ped["y"]; p["gold"] = 100000
	w.use_door("1")
	_assert(Magic.knows(p, str(ped["sp"])) and int(p["gold"]) == 100000 - int(ped["pr"]), "buying one teaches its spell for its price")
	var g := int(p["gold"])
	Market.owns(ped, "1")
	(ped["by"] as Array).clear()
	w.use_door("1")
	_assert(int(p["gold"]) == g, "a known spell is never sold twice")

func test_touch() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var e := _foe(w)
	Magic.touch(w, p, e, "fire", 10)
	_assert(float(e.get("burn_t", 0.0)) > 0.0, "fire summons and bolts burn")
	Magic.touch(w, p, e, "ice", 10)
	_assert(float(e.get("slow_t", 0.0)) > 0.0, "ice slows")
	Magic.touch(w, p, e, "poison", 10)
	_assert(float(e.get("psn_t", 0.0)) > 0.0, "poison poisons")
	p["hp"] = 10
	Magic.touch(w, p, e, "holy", 10)
	_assert(int(p["hp"]) > 10, "holy heals the most hurt friend")

func test_migrate() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["book"] = ["bogus", "fire_bolt"]
	p["sl"] = ["zzz", "-", "fire_bolt", "", ""]
	w._migrate_loaded_state()
	_assert(p["book"] == ["fire_bolt"], "a saved book keeps only real spells")
	_assert(Magic.slots(p) == ["", "-", "fire_bolt", "", ""], "and its keys only real spells")
	p.erase("book"); p.erase("sl")
	w._migrate_loaded_state()
	_assert(Magic.book(p).is_empty() and Magic.slots(p) == ["", "", "", "", ""], "a save from before 6.5.0 gets an empty book and class keys")
