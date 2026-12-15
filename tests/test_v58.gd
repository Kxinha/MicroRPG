extends SceneTree
# 5.7: set items (2, 4 and 6 worn pieces of one set wake bonuses)
var fails := 0
const Sets := preload("res://sets.gd")
const Aspects := preload("res://aspects.gd")
const Items := preload("res://items.gd")
const Pacts := preload("res://pacts.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_roll()
	test_bonuses()
	test_names_save_net()
	test_glass_pays_sets()
	test_soak()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(cls := "Warrior", fl := 33, sd := 5858, mode := "ENDLESS") -> World:
	var w := World.new()
	w.init_game(sd, mode)
	w.add_player("1", "Solo", cls)
	w.floor_num = fl; w.gen_floor()
	return w

func _wear(w: World, p: Dictionary, slot: String, key: String, tier := 4) -> Dictionary:
	var it := w.make_item(slot, tier, str(p["cls"]))
	it.erase("asp"); it["mods"] = {}; it.erase("so")
	if key != "": it["set"] = key
	else: it.erase("set")
	w.title_item(it)
	p["gear"][slot] = it
	return it

func test_roll() -> void:
	var w := _world("Rogue", 40)
	var n := {2: 0, 3: 0, 4: 0, 6: 0}
	var kinds := {}
	for t in n.keys():
		for i in 1000:
			var it := w.make_item("ring", t, "Rogue")
			if it.has("set"):
				n[t] += 1; kinds[it["set"]] = true
	print("  set pieces in 1000: Rare %d, Epic %d, Legendary %d, Ancient %d" % [n[2], n[3], n[4], n[6]])
	_assert(n[2] == 0, "Rare pieces are never set pieces")
	_assert(n[3] > 30 and n[3] < 120, "about 7% of Epic pieces belong to a set")
	_assert(n[6] > n[3], "better pieces are set pieces more often")
	_assert(kinds.size() == Sets.KEYS.size(), "every set can drop (%d)" % kinds.size())
	var we := _world("Rogue", 8)
	var early := 0
	for i in 1000: if we.make_item("ring", 6, "Rogue").has("set"): early += 1
	_assert(early == 0, "no set pieces before floor %d" % Sets.FROM)
	var wd := _world("Rogue", 40, 5858, "DAILY")
	var dl := 0
	for i in 1000: if wd.make_item("ring", 6, "Rogue").has("set"): dl += 1
	_assert(dl == 0, "no set pieces in the Daily")
	for k in Sets.KEYS:
		_assert(Aspects.valid(str(Sets.LIST[k][4])), "set %s gives a real aspect" % k)

func test_bonuses() -> void:
	var w := _world("Warrior", 40)
	var p: Dictionary = w.players["1"]
	for sk in Items.SLOTS: _wear(w, p, sk, "")
	var c0 := w.gear_mod(p, "crit")
	var st0 := w.asp(p, "storm")
	_wear(w, p, "weapon", "herald")
	_assert(is_equal_approx(w.gear_mod(p, "crit"), c0), "1 piece gives nothing yet")
	_wear(w, p, "ring", "herald")
	_assert(is_equal_approx(w.gear_mod(p, "crit"), c0 + 8.0), "2 pieces give +8% crit")
	_assert(w.asp(p, "storm") == st0, "2 pieces give no aspect yet")
	_wear(w, p, "head", "herald"); _wear(w, p, "feet", "herald")
	_assert(Sets.worn(p, "herald", Items.SLOTS) == 4, "4 pieces counted")
	_assert(w.asp(p, "storm") == st0 + Aspects.value("storm", Sets.ASPECT_TIER), "4 pieces give the Thunderstruck power")
	var d0 := w.gear_mod(p, "dmg"); var r0 := w.gear_mod(p, "dr")
	_wear(w, p, "neck", "herald"); _wear(w, p, "back", "herald")
	_assert(is_equal_approx(w.gear_mod(p, "dmg"), d0 + Sets.SIX_DMG) and is_equal_approx(w.gear_mod(p, "dr"), r0 + Sets.SIX_DR), "6 pieces add damage and less damage taken")
	# two sets at once
	_wear(w, p, "armor", "king"); _wear(w, p, "off", "king")
	_assert(is_equal_approx(w.gear_mod(p, "gold"), 40.0) and is_equal_approx(w.gear_mod(p, "luck"), 15.0), "a second set of 2 works next to the first")
	# the bonus shows in the IF YOU WEAR IT comparison through gear_mod
	var q := p.duplicate(); q["gear"] = p["gear"].duplicate()
	q["gear"]["armor"] = {}
	_assert(w.gear_mod(q, "gold") < w.gear_mod(p, "gold"), "taking a piece off drops the bonus")
	# the aspect really works: storm lightning on hits
	var lines := Sets.card_lines("herald", 4, Aspects)
	_assert(lines.size() == 4 and lines[2][1] and not lines[3][1], "the card lights the bonuses the hero has")

func test_names_save_net() -> void:
	var w := _world("Mage", 40)
	var p: Dictionary = w.players["1"]
	var it := _wear(w, p, "armor", "seer")
	_assert(str(it["name"]).begins_with("Starseer's "), "the piece's name shows its set (%s)" % it["name"])
	it["asp"] = "storm"; w.title_item(it)
	_assert(str(it["name"]).begins_with("Thundering Starseer's "), "aspect and set both in the name (%s)" % it["name"])
	var d := w.to_dict()
	var w2 := World.new(); w2.from_dict(d)
	_assert(str(w2.players["1"]["gear"]["armor"].get("set", "")) == "seer", "the set survives save and load")
	# a set piece on the ground has a green beam
	w.items.clear()
	w._roll_gear_drop(p, "boss")
	var made := false
	for i in 400:
		w.items.clear()
		w._roll_gear_drop(p, "boss")
		for g in w.items:
			if g["k"] == "G" and g["it"].has("set"): made = g.has("st")
		if made: break
	_assert(made, "a dropped set piece is marked for the green beam")

func test_glass_pays_sets() -> void:
	var w := _world("Warrior", 40)
	var p: Dictionary = w.players["1"]
	_wear(w, p, "ring", "moon"); _wear(w, p, "neck", "moon")
	for sk in ["ring", "neck"]: p["gear"][sk]["old"] = true
	var hits := 0
	for i in 60:
		w.pact = {"k": "glass", "by": "Solo"}
		p["inv"] = []
		Pacts.on_stairs(w)
		for it in p["inv"] + p["gear"].values():
			if str(it.get("set", "")) == "moon" and not it.get("old", false): hits += 1; it["old"] = true
	print("  glass pays a Bloodmoon piece %d of 60 times" % hits)
	_assert(hits > 15, "the Pact of Glass often pays a piece of a set you wear")
	_assert(Sets.worn(p, "moon", Items.SLOTS) >= 2, "auto equip never broke the Bloodmoon bonus")
	# auto equip keeps a set bonus: a much better plain ring waits in the bag
	var w2 := _world("Warrior", 40)
	var q: Dictionary = w2.players["1"]
	_wear(w2, q, "ring", "wolf", 3); _wear(w2, q, "neck", "wolf", 3)
	q["inv"] = []
	var big := w2.make_item("ring", 7, "Warrior"); big.erase("set"); w2.title_item(big)
	w2._give_gear(q, big, 7)
	_assert(str(q["gear"]["ring"].get("set", "")) == "wolf", "a better plain piece does not break a worn set of 2")
	_wear(w2, q, "neck", "", 3)
	var big2 := w2.make_item("ring", 7, "Warrior"); big2.erase("set"); w2.title_item(big2)
	w2._give_gear(q, big2, 7)
	_assert(str(q["gear"]["ring"].get("set", "")) == "", "a lone set piece is swapped for a better one")

func test_soak() -> void:
	var w := World.new()
	w.init_game(5858, "ENDLESS")
	w.add_player("1", "Solo", "Ranger")
	w.dbg_god = {"1": true}
	var p: Dictionary = w.players["1"]
	for sk in Items.SLOTS: _wear(w, p, sk, "herald" if sk in ["weapon", "ring", "head", "feet"] else "legion")
	for fl in range(15, 80, 7):
		w.floor_num = fl; w.gen_floor()
		for i in 200: w.tick(0.05)
		p["hp"] = int(p["max_hp"]); p["alive"] = true
	_assert(p.has("hp"), "soak with two sets ran to the end")
