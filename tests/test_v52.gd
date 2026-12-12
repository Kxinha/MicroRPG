extends SceneTree
# 5.2.0: loot on the floor, the pet, gems and sockets, floor events, pings
const Gems := preload("res://gems.gd")
const Events := preload("res://events.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_ground_loot_and_pet()
	test_gems()
	test_events()
	test_pings_and_net()
	test_daily_map()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 12) -> World:
	var w := World.new()
	w.init_game(4242, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

func test_ground_loot_and_pet() -> void:
	var w := _world()
	w.add_player("2", "Friend", "Mage")
	var p: Dictionary = w.players["1"]; var q: Dictionary = w.players["2"]
	w.enemies.clear(); w.items.clear()
	var at := Vector2(p["x"] + 3.0, p["y"])
	var initial_gold := int(p["gold"])
	w._award_enemy_kill(p, {"k": "S", "name": "Skeleton", "x": at.x, "y": at.y})
	var coins := w.items.filter(func(drop): return drop["k"] == "$")
	_assert(int(p["gold"]) == initial_gold and coins.size() == 2, "A kill leaves a separate gold pile for each hero")
	var net := Net.new()
	var guest_state: Dictionary = net._unpack(net._for_guest(w.to_dict(), 2))
	net.free()
	_assert(guest_state["i"].all(func(drop): return not drop.has("o") or drop["o"] == "2"), "Full snapshots only carry drops owned by that guest")
	var coin: Dictionary = coins.filter(func(drop): return drop["o"] == "1")[0]
	q["x"] = coin["x"]; q["y"] = coin["y"]
	w.tick(0.05)
	_assert(w.items.has(coin), "A guest cannot take another hero's gold pile")
	for _i in 200:
		w.tick(0.05)
		if not w.items.has(coin) and w.pets["1"]["c"].is_empty(): break
	_assert(int(p["gold"]) == initial_gold + int(coin["v"]), "The pet brings the gold back to its owner")
	w.items.clear()
	w._drop_at = at
	w._roll_gear_drop(p, "boss")
	w._drop_at = Vector2.INF
	var it: Dictionary = w.items[-1]
	_assert(it["k"] == "G" and it["o"] == "1" and Vector2(it["x"], it["y"]).distance_to(at) < 1.0, "Gear falls where the enemy died, for one hero")
	var bag: int = p["inv"].size(); var gear := str(p["gear"])
	q["x"] = it["x"]; q["y"] = it["y"]
	w.tick(0.05)
	_assert(w.items.has(it), "Another hero walking over it does not take it")
	# the pet waits a moment, then flies there and back
	for _i in 200:
		p["ix"] = 0.0; p["iy"] = 0.0
		w.tick(0.05)
		if not w.items.has(it) and w.pets["1"]["c"].is_empty(): break
	_assert(not w.items.has(it) and (p["inv"].size() > bag or str(p["gear"]) != gear), "The pet fetched the piece for its hero")
	_assert(w.stat(p, "pet") >= 1, "The pet counts what it brought")
	# The hero takes its own loot by walking on it
	w._drop_at = Vector2(p["x"], p["y"]); w._roll_gear_drop(p, "boss"); w._drop_at = Vector2.INF
	var it2: Dictionary = w.items[-1]
	p["x"] = it2["x"]; p["y"] = it2["y"]
	w.tick(0.05)
	_assert(not w.items.has(it2), "Walking on own loot picks it up")
	# guests get a light copy
	w._roll_gear_drop(p, "boss")
	var nd: Dictionary = w.to_net(true)
	var found := false
	for o in nd["i"]:
		if o["k"] == "G": found = true; _assert(not o.has("it") and o.has("nm") and o.has("ik"), "Guests get the name and icon, not the whole piece")
	_assert(found and nd.has("pet"), "Loot and pets travel to guests")
	# Legendary pieces left behind come along with the pet
	w.items.clear()
	var leg := w.make_item("ring", 4, "Warrior")
	w.Loot.gear(w, "1", Vector2(1.5, 1.5), leg, 4)
	var com := w.make_item("ring", 0, "Warrior")
	w.Loot.gear(w, "1", Vector2(1.5, 1.5), com, 0)
	var before := str(p["inv"], p["gear"])
	w.floor_num += 1; w.gen_floor()
	var after := str(p["inv"], p["gear"])
	_assert(after != before and leg["name"] in after, "Legendary loot left behind is saved by the pet on the stairs")
	# saves keep the loot
	w._roll_gear_drop(p, "boss")
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.items.any(func(x): return x["k"] == "G" and x.has("it")), "Loot on the floor survives saves")

func test_gems() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	_assert(Gems.KINDS.size() == World.ROTATION, "One gem kind for each biome")
	_assert(Gems.valid("3_2") and not Gems.valid("x") and not Gems.valid("10_1") and not Gems.valid("1_6"), "Gem codes are checked")
	_assert(Gems.name_of("0_1") == "Chipped Ruby" and Gems.name_of("7_5") == "Perfect Starstone", "Gem names by tier")
	var n := 0
	for i in 400:
		w._drop_at = Vector2(p["x"], p["y"]); w._try_gem_drop(p, "boss")
	for it in w.items: if it["k"] == "M": n += 1
	_assert(n > 120 and n < 250, "Bosses leave gems about 45%% of the time (%d of 400)" % n)
	var kind_ok := true
	for it in w.items:
		if it["k"] == "M" and int(Gems.parse(it["g"])[0]) != w.biome_idx(): kind_ok = false
	_assert(kind_ok, "Gems come from the biome of the floor")
	w.pick_up_all("1")
	_assert(p["gems"] is Dictionary and not p["gems"].is_empty(), "Gems go to the pouch")
	# sockets
	var it := w.make_item("weapon", 4, "Warrior")
	it["so"] = [""]
	p["gear"]["weapon"] = it
	p["gems"] = {"7_1": 4}
	var base := w.gear_mod(p, "dmg")
	_assert(w.socket_gem("1", 100, "7_1") and it["so"][0] == "7_1" and w.gem_count(p, "7_1") == 3, "A gem goes into a free socket")
	_assert(w.gear_mod(p, "dmg") == base + 2.0, "A socketed Starstone adds damage")
	_assert(not w.socket_gem("1", 100, "7_1"), "No free socket, no gem")
	p["gold"] = 10 ** 9
	_assert(w.drill_socket("1", 100) and Gems.sockets(it) == 2, "Drilling adds a socket for gold")
	w.drill_socket("1", 100)
	_assert(Gems.sockets(it) == 3 and not w.drill_socket("1", 100), "Legendary pieces stop at three sockets")
	_assert(w.fuse_gems("1", "7_1") and w.gem_count(p, "7_2") == 1 and w.gem_count(p, "7_1") == 0, "Three gems fuse into the next tier")
	_assert(not w.fuse_gems("1", "7_2"), "Fusing needs three")
	_assert(w.unsocket_gem("1", 100, 0) and it["so"][0] == "" and w.gem_count(p, "7_1") == 1, "A gem comes out whole for gold")
	# hit with a Starstone does more
	var e := {"id": 9999, "k": "S", "name": "Dummy", "x": p["x"] + 1, "y": p["y"], "hp": 10 ** 8, "max_hp": 10 ** 8, "atk": 0, "affix": "", "ai": "melee", "spd": 0.0}
	w.enemies = [e]
	p["gems"]["7_5"] = 1
	var h0: int = e["hp"]; w._hit_enemy(p, 0, 100, false, Vector2.ZERO); var d0: int = h0 - int(e["hp"])
	w.socket_gem("1", 100, "7_5")
	var h1: int = e["hp"]; w._hit_enemy(p, 0, 100, false, Vector2.ZERO); var d1: int = h1 - int(e["hp"])
	_assert(d1 > d0, "A Perfect Starstone hits harder (%d vs %d)" % [d1, d0])
	# new pieces sometimes come with sockets, never more than the rarity allows
	var with_so := 0; var too_many := false
	for i in 300:
		var x := w.make_item("armor", i % 7, "Warrior")
		if Gems.sockets(x) > 0: with_so += 1
		if Gems.sockets(x) > Gems.socket_max(x): too_many = true
	_assert(with_so > 50 and not too_many, "New pieces may have sockets (%d of 300)" % with_so)
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.players["1"]["gear"]["weapon"]["so"].has("7_5") and v.gem_count(v.players["1"], "7_2") == 1, "Gems and sockets survive saves")

func test_events() -> void:
	var seen := {}
	for sd in 40:
		var w := World.new(); w.init_game(sd, "ENDLESS"); w.add_player("1", "S", "Warrior")
		for fl in range(6, 60):
			w.floor_num = fl; w.gen_floor()
			if not w.event.is_empty(): seen[w.event["k"]] = int(seen.get(w.event["k"], 0)) + 1
	var total := 0
	for k in seen: total += int(seen[k])
	_assert(seen.size() == 4 and total > 80 and total < 200, "Floor events are rare and of four kinds %s" % str(seen))
	# the same seed gives the same event
	var a := World.new(); a.init_game(7, "ENDLESS"); a.add_player("1", "S", "Warrior")
	var b := World.new(); b.init_game(7, "ENDLESS"); b.add_player("1", "S", "Rogue")
	var same := true
	for fl in range(6, 80):
		a.floor_num = fl; a.gen_floor(); b.floor_num = fl; b.gen_floor()
		if str(a.event.get("k", "")) != str(b.event.get("k", "")): same = false
	_assert(same, "Events come from the seed: the whole party and the Daily meet the same")
	# rain
	var w := _world(12)
	w.event = {"k": "rain", "t": 0.0}; w.enemies.clear(); w.items.clear()
	for _i in 100: w.tick(0.05)
	_assert(w.items.filter(func(x): return x.get("rain", false)).size() >= 5, "Gold Rain drops coins")
	# horde
	w = _world(12)
	w.enemies.clear(); w.event = {"k": "horde", "t": 0.0, "wave": 0, "next": 0.1, "left": 0}
	var p: Dictionary = w.players["1"]
	w.tick(0.2)
	_assert(int(w.event["wave"]) == 1 and int(w.event["left"]) > 0 and w.enemies.any(func(e): return e.get("hd", false)), "The Horde sends a wave")
	for wave in 3:
		for e in w.enemies.duplicate(): w._award_enemy_kill(p, e)
		w.enemies.clear()
		w.event["next"] = 0.0
		p["invuln"] = 99.0
		w.tick(0.05)
	w.tick(0.05)
	_assert(w.event.get("done", false) and w.items.any(func(x): return x["k"] == "C" and x.get("sec", false)), "Breaking the Horde gives a chest (wave %d, left %d)" % [int(w.event["wave"]), int(w.event["left"])])
	# merchant
	w = _world(12)
	w.items.clear(); w.enemies.clear()
	p = w.players["1"]
	w.event = {"k": "merchant", "t": 0.0, "x": p["x"] + 1.0, "y": p["y"], "offers": {}}
	w.tick(0.05)
	var o: Dictionary = w.event["offers"].get("1", {})
	_assert(not o.is_empty() and int(o["ti"]) >= 3, "The Ghost Merchant keeps a rare piece for the hero")
	p["gold"] = 0
	w.use_door("1")
	_assert(not o["sold"], "No gold, no sale")
	p["gold"] = int(o["price"]) + 5
	var before := str(p["inv"], p["gear"])
	w.use_door("1")
	_assert(o["sold"] and int(p["gold"]) == 5 and str(p["inv"], p["gear"]) != before, "Buying from the Ghost Merchant")
	var nd: Dictionary = w.to_net(true)
	_assert(not nd["evt"]["offers"]["1"].has("it") and w.event["offers"]["1"].has("it"), "Guests see the offer, the host keeps the piece")

func test_pings_and_net() -> void:
	var w := _world(12)
	w.add_ping("1", 5.0, 5.0, "foe")
	_assert(w.pings.size() == 1 and w.pings[0]["k"] == "foe", "A ping marks the map")
	w.add_ping("1", 5.0, 5.0, "nonsense"); w.add_ping("9", 5.0, 5.0, "go"); w.add_ping("1", NAN, 1.0, "go")
	_assert(w.pings.size() == 1, "Bad pings are ignored")
	for i in 5: w.add_ping("1", i, 1.0, "go")
	_assert(w.pings.size() == 3, "At most three pings each")
	for _i in 140: w.tick(0.05)
	_assert(w.pings.is_empty(), "Pings fade after 6 s")
	w.add_ping("1", 2.0, 2.0, "help")
	var c := World.new(); c.from_dict(w.to_dict())
	c.apply_net(w.to_net(true))
	_assert(c.pings.size() == 1 and c.pets.has("1"), "Pings and pets reach guests")

func test_daily_map() -> void:
	var day := "2026-12-11"
	var map_seed := World.daily_seed(day)
	_assert(World.daily_seed("2026-12-12") != map_seed, "The UTC day changes the seed")
	var first := World.new()
	var second := World.new()
	first.init_game(map_seed, "DAILY")
	second.init_game(map_seed, "DAILY")
	first.add_player("1", "First", "Mage")
	second.add_player("1", "Second", "Warrior")
	var same := true
	for floor_num in [1, 9, 10, 29, 30]:
		first.floor_num = floor_num; first.gen_floor()
		second.floor_num = floor_num; second.gen_floor()
		same = same and first.grid == second.grid and first.mutator == second.mutator and first.stairs == second.stairs
		same = same and (first.is_safe or first.mutator in World.DAILY_MUTATORS)
	_assert(same, "Daily layout, stairs and hostile mutators match across classes for the same UTC day")
