extends SceneTree
# Small packed first floors, soft first monsters, less early loot, a small bag bought bigger,
# auto equip switch, Summoner minions with life, no melee hits through walls, Relentless monsters
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_small_floors()
	test_soft_start()
	test_wall_blocks_melee()
	test_relentless()
	test_bag()
	test_auto_equip()
	test_minion_mana()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(cls := "Warrior", fl := 12) -> World:
	var w := World.new()
	w.init_game(5151, "ENDLESS")
	w.add_player("1", "Solo", cls)
	w.floor_num = fl; w.gen_floor()
	return w

func test_small_floors() -> void:
	var w := World.new()
	var a := w.floor_size(1); var b := w.floor_size(49); var c := w.floor_size(51); var d := w.floor_size(99); var e := w.floor_size(101)
	print("  sizes F1 %s F49 %s F51 %s F75 %s F99 %s F101 %s" % [a, b, c, w.floor_size(75), d, e])
	_assert(a.x <= 24 and a.y <= 18, "Floor 1 is small")
	_assert(b.x <= 45 and b.y <= 32, "Floors up to 50 stay small")
	var grows := true
	for fl in range(1, 160):
		if w.is_safe_floor(fl) or w.is_safe_floor(fl + 1) or fl + 1 == 100: continue
		var s0 := w.floor_size(fl); var s1 := w.floor_size(fl + 1)
		if s1.x < s0.x or s1.y < s0.y: grows = false; print("  shrinks at F%d %s -> %s" % [fl, s0, s1])
	_assert(grows, "Floors never shrink from one to the next")
	_assert(e.x > 100 and e.y > 70, "Past floor 100 the maps are big again")
	_assert(w.room_enemies(1) >= 3.0 and w.room_enemies(49) > w.room_enemies(1), "The first rooms are packed with monsters")
	_assert(absf(w.room_enemies(100) - (1.0 + 1.3 * (1.0 - exp(-99.0 / 30.0)))) < 0.01, "The packed bonus is gone by floor 100")

func test_soft_start() -> void:
	var w := _world("Warrior", 1)
	var g := _world("Warrior", 21)
	var hp1: Array = w.enemies.filter(func(e): return e["k"] == "S").map(func(e): return e["atk"])
	_assert(w.enemies.size() >= 6, "Floor 1 has many monsters (%d)" % w.enemies.size())
	_assert(w.enemies.all(func(e): return str(e["affix"]) == ""), "No elites on the first floors")
	var e0: float = w.early_loot(1); var e40: float = w.early_loot(40)
	_assert(e0 < 0.5 and e40 == 1.0, "Early gear and gold are scarce, normal from floor 40")
	var drops := 0
	for k in 4000:
		if w._try_gear_drop(w.players["1"], "enemy"): drops += 1
	w.items.clear()
	print("  F1 enemy drops %d of 4000 (%.2f%%), was 2.5%%" % [drops, drops / 40.0])
	_assert(drops < 4000 * 0.025 * 0.6, "Floor 1 monsters drop much less gear")
	_assert(g.enemies.size() > 0 and hp1.size() >= 0, "Floor 21 still spawns")

func _box_world() -> World:
	var w := _world("Warrior", 12)
	w.enemies.clear(); w.items.clear(); w.totems.clear(); w.runes.clear(); w.portals.clear(); w.trial = {}; w.reaper = {}
	w.grid = ["#########", "#...#...#", "#...#...#", "#...#...#", "#########"]
	w.w = 9; w.h = 5
	w.explored = PackedByteArray(); w.explored.resize(45)
	w.visible_map = PackedByteArray(); w.visible_map.resize(45)
	w._mask_ok = false; w._flows.clear()
	return w

func test_wall_blocks_melee() -> void:
	for wt in ["Sword", "Hammer", "Spear", "Greatsword"]:
		var w := _box_world()
		var p: Dictionary = w.players["1"]
		p["gear"]["weapon"]["wt"] = wt
		p["x"] = 3.6; p["y"] = 2.5; p["invuln"] = 99.0
		w._spawn_minion("S", 5.4, 2.5)
		var e: Dictionary = w.enemies[-1]
		e["x"] = 5.4; e["y"] = 2.5; e["hp"] = 999; e["max_hp"] = 999; e["spd"] = 0.0
		var hp0 := int(e["hp"])
		for i in 20:
			p["cd"] = 0.0
			w.set_input("1", 0, 0, true, false, false, false, Vector2(1.8, 0))
			w.tick(0.05)
			e["x"] = 5.4; e["y"] = 2.5
		_assert(int(e["hp"]) == hp0, "A %s does not hit through a wall" % wt)
		# the Warrior skill (Whirlwind) neither
		p["mp"] = 999.0; p["skill_cd"] = 0.0
		w.set_input("1", 0, 0, false, false, false, true, Vector2(1.8, 0)); w.tick(0.05)
		_assert(int(e["hp"]) == hp0, "Whirlwind does not hit through a wall (%s)" % wt)
	# and with no wall the same blow lands
	var o := _box_world()
	var q: Dictionary = o.players["1"]
	q["x"] = 5.6; q["y"] = 2.5; q["invuln"] = 99.0
	o._spawn_minion("S", 6.6, 2.5)
	var f: Dictionary = o.enemies[-1]
	f["x"] = 6.6; f["y"] = 2.5; f["hp"] = 999; f["max_hp"] = 999; f["spd"] = 0.0
	q["cd"] = 0.0
	o.set_input("1", 0, 0, true, false, false, false, Vector2(1.0, 0)); o.tick(0.05)
	_assert(int(f["hp"]) < 999, "The same blow lands in the open")

func test_relentless() -> void:
	var w := _box_world()
	var p: Dictionary = w.players["1"]
	p["x"] = 5.4; p["y"] = 2.5; p["invuln"] = 99.0
	for k in ["S", "O"]:
		w.enemies.clear()
		w._spawn_minion(k, 6.4, 2.5)
		var e: Dictionary = w.enemies[-1]
		e["x"] = 6.4; e["y"] = 2.5; e["hp"] = 999; e["max_hp"] = 999; e["spd"] = 0.0
		var x0 := float(e["x"])
		w._hit_enemy(p, 0, 5, false, Vector2(1, 0))
		var moved := absf(float(e["x"]) - x0) > 0.05
		_assert(moved == (k == "S"), "%s %s knocked back" % [e["name"], "is" if k == "S" else "is never"])
	_assert("Relentless" in World.AFFIXES, "Relentless is an elite affix")
	var r := {"k": "S", "ai": "chase", "affix": "Relentless"}
	_assert(w.no_knockback(r), "Relentless elites ignore knockback")

func test_bag() -> void:
	var w := _world("Rogue", 10)
	var p: Dictionary = w.players["1"]
	_assert(World.bag_cap(p) == World.BAG_START and World.BAG_START == 10, "A new hero has a bag of 10")
	for k in 12: p["inv"].append(w.make_item("ring", 0, "Rogue"))
	_assert(p["inv"].size() == 12, "test setup")
	p["inv"].resize(10)
	var g0 := int(p["gold"])
	p["aeq"] = false
	_assert(not w._give_gear(p, w.make_item("ring", 0, "Rogue"), 0, true) and int(p["gold"]) == g0, "5.22.0: a full bag of 10 leaves the new piece, nothing sold")
	p["sfl"] = true
	w._give_gear(p, w.make_item("ring", 0, "Rogue"), 0, true)
	_assert(p["inv"].size() == 10 and int(p["gold"]) > g0, "A full bag of 10 sells the new piece with Sell when full")
	var cost := w.shop_cost("1", 6)
	_assert(cost >= 500, "A bigger bag is expensive (%d G)" % cost)
	p["gold"] = cost - 1
	_assert(not w.buy_upgrade("1", 6) and World.bag_cap(p) == 10, "No gold, no bag")
	var total := 0
	var costs: Array = []
	for k in 20:
		var c := w.shop_cost("1", 6)
		if c >= 999999: break
		costs.append(c); total += c
		p["gold"] = c
		_assert(w.buy_upgrade("1", 6), "Bag bought") if k == 0 else w.buy_upgrade("1", 6)
	print("  bag prices %s, all %d G" % [str(costs), total])
	_assert(World.bag_cap(p) == World.BAG_MAX and World.BAG_MAX == 50, "The bag grows 5 at a time up to 50")
	p["gold"] = 99999999
	_assert(not w.buy_upgrade("1", 6) and World.bag_cap(p) == 50, "Never more than 50")
	# old heroes keep room for what they carry
	var d: Dictionary = JSON.parse_string(JSON.stringify(w.to_dict()))
	for pid in d["p"]: d["p"][pid].erase("bag"); d["p"][pid]["inv"] = []
	for k in 17: d["p"]["1"]["inv"].append(w.make_item("ring", 0, "Rogue"))
	var v := World.new(); v.from_dict(d)
	_assert(World.bag_cap(v.players["1"]) == 20, "A saved hero carrying 17 pieces gets a bag of 20")
	# shop key 7 still ascends
	_assert(w.shop_cost("1", 7) > 0, "Ascend moved to 7")

func test_auto_equip() -> void:
	var w := _world("Mage", 10)
	var p: Dictionary = w.players["1"]
	var good := w.make_item("ring", 5, "Mage")
	var r0 := str(p["gear"]["ring"])
	w.toggle_auto_equip("1")
	_assert(not World.auto_equip(p), "Auto equip can be turned off")
	w._give_gear(p, good, 5)
	_assert(str(p["gear"]["ring"]) == r0 and p["inv"].has(good), "Manual: a better drop goes to the bag, the worn piece stays")
	w.toggle_auto_equip("1")
	var better := w.make_item("ring", 6, "Mage")
	w._give_gear(p, better, 6)
	_assert(p["gear"]["ring"] == better, "Auto: a better drop is worn at once")
	p["gear"]["ring"]["lk"] = true
	var best := w.make_item("ring", 7, "Mage"); best["v"] = 99999
	w._give_gear(p, best, 7)
	_assert(p["gear"]["ring"] == better and p["inv"].has(best), "Auto never replaces a locked piece")
	# gear of another class: never worn, only sold
	var sword := w.make_item("weapon", 6, "Warrior", "Greatsword"); sword["v"] = 99999
	w._give_gear(p, sword, 6)
	_assert(p["gear"]["weapon"] != sword and p["inv"].has(sword), "Another class's weapon is never worn on pick up")
	_assert(not w.equip_inv_item("1", p["inv"].find(sword)), "Another class's weapon can't be equipped")
	_assert(w.sell_inv_item("1", p["inv"].find(sword)) > 0, "But it can be sold")

func test_minion_mana() -> void:
	var w := _world("Summoner", 12)
	var p: Dictionary = w.players["1"]
	_assert(w.skill_cost(p) >= 12.0, "Raising a skeleton costs a lot of mana (%.1f)" % w.skill_cost(p))
	w.enemies.clear()
	p["lv"] = 10; p["mp"] = 999.0; p["max_mp"] = 999.0
	w.cast_spell("1", 0)
	var arch: Array = w.totems.filter(func(t): return str(t.get("mk", "")) == "archer")
	_assert(arch.size() == 1 and arch[0].has("mhp"), "Raised archer has life")
	for i in 1200: w.tick(0.05)
	_assert(w.totems.filter(func(t): return str(t.get("mk", "")) == "archer").size() == 1, "The archer is still there after a minute")
	# shots hurt minions too
	var a: Dictionary = arch[0]
	var h0 := int(a["hp"])
	w.projectiles.append({"x": float(a["x"]) - 0.2, "y": float(a["y"]), "vx": 1.0, "vy": 0.0, "dmg": 3, "t": 1.0, "from_player": false, "col": "enemy"})
	p["x"] = float(a["x"]) + 3.0
	w.tick(0.05)
	_assert(int(a["hp"]) < h0, "Enemy shots hurt minions")
	# Ranger wolves keep their timer
	var r := _world("Ranger", 12)
	var q: Dictionary = r.players["1"]
	q["lv"] = 30; q["mp"] = 999.0; q["max_mp"] = 999.0
	r.enemies.clear()
	r.cast_spell("1", 4)
	for i in 20: r.tick(0.05)
	_assert(r.totems.any(func(t): return str(t.get("mk", "")) == "wolf" and not t.has("mhp")), "Ranger wolves still fade with time")
