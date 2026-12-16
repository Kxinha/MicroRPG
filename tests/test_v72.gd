extends SceneTree
# 5.22.0 full bag rules: nothing is sold by surprise. Both switches off, loot stays on the floor with
# BAG FULL. Sell when full sells the new piece. Swap the worst takes a piece that beats the weakest
# of the bag and sells that one. The pet follows the same rules, the stairs never lose a rescued piece,
# and a green arrow over loot under the mouse shows a piece that beats the weakest of the bag.
const Items := preload("res://items.gd")
const Loot := preload("res://loot.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

var done := false
func _init() -> void:
	test_defaults()
	test_floor_pickup()
	test_swap()
	test_auto_equip()
	test_pet()
	test_stairs()
	test_rewards()
	test_arrow()
	test_sync_ui()
	_assert(done, "every test ran to the end")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world() -> World:
	var w := World.new(); w.init_game(7272, "ENDLESS")
	w.add_player("1", "Hero", "Warrior")
	w.floor_num = 3; w.gen_floor()
	for e in w.enemies: e["zz"] = true
	return w

func _ring(w: World, v: int, nm := "") -> Dictionary:
	var it := w.make_item("ring", 1, "Warrior")
	it["v"] = v; it["mods"] = {}; it.erase("set"); it.erase("so"); it.erase("lk")
	it["name"] = nm if nm != "" else "Ring %d" % v
	return it

## A full bag of rings worth 10, 20, 30 ... and the hero wears a ring worth 1000, so Auto never wears them
func _full(w: World) -> Dictionary:
	var p: Dictionary = w.players["1"]
	p["inv"] = []
	for k in World.bag_cap(p): p["inv"].append(_ring(w, 10 * (k + 1)))
	p["gear"]["ring"] = _ring(w, 1000, "Worn ring")
	p["gold"] = 0
	return p

## The drop lies on the hero's tile; one tick of the world tries to pick it up
func _drop(w: World, it: Dictionary) -> Dictionary:
	var p: Dictionary = w.players["1"]
	Loot.gear(w, "1", Vector2(p["x"], p["y"]), it, 1)
	var d: Dictionary = w.items[-1]
	d["x"] = float(p["x"]); d["y"] = float(p["y"])
	return d

func _tick(w: World, n := 3) -> void:
	for i in n: w.tick(0.05)

func _names(p: Dictionary) -> Array:
	return p["inv"].map(func(q): return str(q["name"]))

func test_defaults() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	_assert(not World.sell_full(p) and not World.swap_worst(p), "a new hero sells nothing by itself: both switches off")
	var old := w.to_dict()
	for pid in old["p"].keys(): old["p"][pid].erase("sfl"); old["p"][pid].erase("swp")
	var w2 := World.new(); w2.from_dict(old)
	_assert(w2.players["1"].get("sfl", null) == false and w2.players["1"].get("swp", null) == false, "an old save gets both switches off")
	_assert(w.toggle_bag_rule("1", "sfl") and World.sell_full(p), "Sell when full turns on")
	_assert(w.toggle_bag_rule("1", "swp") and World.swap_worst(p), "Swap the worst turns on")
	w.toggle_bag_rule("1", "sfl"); w.toggle_bag_rule("1", "swp")
	_assert(not World.sell_full(p) and not World.swap_worst(p), "and both off again")
	_assert(not w.toggle_bag_rule("1", "gold"), "no other switch can be set from the network")

func test_floor_pickup() -> void:
	var w := _world()
	var p := _full(w)
	var before := _names(p)
	var mythic := _ring(w, 5, "Mythic Ring"); mythic["r"] = "Mythic"
	var d := _drop(w, mythic)
	_tick(w)
	_assert(w.items.has(d), "both off: the piece stays on the floor")
	_assert(_names(p) == before and int(p["gold"]) == 0, "nothing sold, the bag is the same")
	var full_seen := false
	for f in w.floats: if str(f.get("txt", "")) == "BAG FULL": full_seen = true
	_assert(full_seen, "BAG FULL shows over the hero")
	var n_full := 0
	_tick(w, 10)
	for f in w.floats: if str(f.get("txt", "")) == "BAG FULL": n_full += 1
	_assert(n_full == 1, "standing on it does not flood the screen (%d)" % n_full)
	p["sfl"] = true
	_tick(w)
	_assert(not w.items.has(d) and int(p["gold"]) == w.sell_value(mythic) and _names(p) == before, "Sell when full: sold for %dG, the bag unchanged" % w.sell_value(mythic))

func test_swap() -> void:
	var w := _world()
	var p := _full(w)
	p["swp"] = true
	var good := _ring(w, 55, "Good Ring")
	var d := _drop(w, good)
	var weakest: Dictionary = p["inv"][0]
	_tick(w)
	_assert(not w.items.has(d) and p["inv"].has(good) and not p["inv"].has(weakest), "Swap: the better piece takes the place of the weakest")
	_assert(int(p["gold"]) == w.sell_value(weakest) and p["inv"].size() == World.bag_cap(p), "the weakest is sold (%dG), the bag stays full" % int(p["gold"]))
	var bad := _ring(w, 3, "Bad Ring")
	var d2 := _drop(w, bad)
	_tick(w)
	_assert(w.items.has(d2) and not p["inv"].has(bad), "a piece weaker than all stays on the floor")
	p["sfl"] = true; _tick(w)
	_assert(not w.items.has(d2) and not p["inv"].has(bad), "and with Sell when full too it is sold instead")
	# Locked and socketed pieces are never sold
	p = _full(w); p["swp"] = true; p["sfl"] = false
	p["inv"][0]["lk"] = true
	p["inv"][1]["so"] = ["r1", ""]
	var keep0: Dictionary = p["inv"][0]; var keep1: Dictionary = p["inv"][1]; var third: Dictionary = p["inv"][2]
	_drop(w, _ring(w, 500)); _tick(w)
	_assert(p["inv"].has(keep0) and p["inv"].has(keep1) and not p["inv"].has(third), "a locked piece and one with gems are skipped, the next weakest goes")
	# A piece the class cannot use is the weakest of all
	var other := ""
	for k in Items.USERS.keys():
		if not Items.can_use(k, "Warrior") and Items.slot_of(k) != "weapon": other = k; break
	if other != "":
		p = _full(w); p["swp"] = true
		var alien := w.make_item(Items.slot_of(other), 1, "Mage", other); alien["v"] = 999
		p["inv"][5] = alien
		_assert(w.worst_idx(p) == 5, "a %s the Warrior cannot use is the weakest piece" % other)
		_assert(not w.beats_worst(p, other, 99999.0), "and loot the class cannot use never gets the arrow")

func test_auto_equip() -> void:
	var w := _world()
	var p := _full(w)
	p["gear"]["ring"] = _ring(w, 40, "Old Worn")
	p["aeq"] = true
	var best := _ring(w, 300, "Best Ring")
	var d := _drop(w, best)
	_tick(w)
	_assert(w.items.has(d) and p["gear"]["ring"]["name"] == "Old Worn", "Auto with both off: the better ring waits, the worn one has no room to go")
	p["swp"] = true
	_tick(w)
	var worn_now: Dictionary = p["gear"]["ring"]
	_assert(not w.items.has(d) and str(worn_now["name"]) == "Best Ring", "Auto + Swap: the better ring is worn at once")
	_assert(_names(p).has("Old Worn") and not _names(p).has("Ring 10"), "the old one goes in place of the weakest (Ring 10, sold)")
	# the old worn piece is itself the weakest: Swap sells it
	p = _full(w); p["swp"] = true
	p["gear"]["ring"] = _ring(w, 2, "Tiny Worn")
	var g0 := int(p["gold"])
	_drop(w, _ring(w, 400, "Great Ring")); _tick(w)
	_assert(str(p["gear"]["ring"]["name"]) == "Great Ring" and not _names(p).has("Tiny Worn") and int(p["gold"]) > g0 and p["inv"].size() == World.bag_cap(p), "Swap sells the old worn piece when it is the weakest of all")

func test_pet() -> void:
	var w := _world()
	var p := _full(w)
	p["pet"] = true
	var it := _ring(w, 4, "Far Ring")
	Loot.gear(w, "1", Vector2(p["x"], p["y"]) + Vector2(3, 0), it, 1)
	var d: Dictionary = w.items[-1]
	d["t0"] = -10.0
	for i in 60: w.tick(0.05)
	_assert(w.items.has(d) and (w.pets["1"]["c"] as Dictionary).is_empty(), "the pet leaves loot the bag has no room for")
	p["inv"].pop_back()
	for i in 80: w.tick(0.05)
	_assert(not w.items.has(d) and _names(p).has("Far Ring"), "with room it fetches it")
	# the bag fills while the pet flies back
	p = _full(w); p["inv"].pop_back()
	var it2 := _ring(w, 4, "Late Ring")
	w.pets["1"]["c"] = {"k": "G", "it": it2, "ti": 1, "ik": "ring", "nm": "Late Ring", "o": "1", "x": p["x"], "y": p["y"]}
	p["inv"].append(_ring(w, 7))
	w.pets["1"]["x"] = p["x"]; w.pets["1"]["y"] = p["y"]
	w.tick(0.05)
	var back := false
	for q in w.items: if q.get("it", {}) == it2: back = true
	_assert(back and (w.pets["1"]["c"] as Dictionary).is_empty(), "the bag filled on the way: the pet drops it at the hero's feet")

func test_stairs() -> void:
	var w := _world()
	var p := _full(w)
	p["pet"] = true
	var leg := _ring(w, 6, "Legend Ring"); leg["r"] = "Legendary"
	Loot.gear(w, "1", Vector2(p["x"], p["y"]) + Vector2(6, 6), leg, Loot.PET_RESCUE)
	w.floor_num += 1; w.gen_floor()
	var found := {}
	for q in w.items: if q.get("it", {}).get("name", "") == "Legend Ring": found = q
	_assert(not found.is_empty() and Vector2(found["x"], found["y"]).distance_to(Vector2(p["x"], p["y"])) < 0.1, "a full bag at the stairs: the Legendary the pet saves lands at the hero's feet on the next floor")
	_assert(not _names(p).has("Legend Ring") and int(p["gold"]) == 0, "not sold, not lost")

func test_rewards() -> void:
	var w := _world()
	var p := _full(w)
	var n0 := w.items.size()
	_assert(not w._give_gear(p, _ring(w, 8, "Reward Ring"), 2), "a reward with a full bag is not taken")
	_assert(w.items.size() == n0 + 1 and str(w.items[-1].get("nm", "")) == "Reward Ring" and str(w.items[-1].get("o", "")) == "1", "it falls at the hero's feet, still the hero's")

func test_arrow() -> void:
	var w := _world()
	var p := _full(w)
	_assert(w.beats_worst(p, "ring", 11.0) and not w.beats_worst(p, "ring", 10.0), "the arrow: better than the weakest (10), not equal")
	p["inv"] = []
	_assert(w.beats_worst(p, "ring", 0.5), "an empty bag: any piece the class can use")
	p = _full(w)
	for q in p["inv"]: q["lk"] = true
	_assert(not w.beats_worst(p, "ring", 9999.0), "every piece locked: nothing can be swapped, no arrow")
	var d := _drop(w, _ring(w, 77))
	_assert(is_equal_approx(float(d["sc"]), w.item_score(d["it"])), "a drop carries its score")
	var nc := Loot.net_copy(d)
	_assert(not nc.has("it") and nc.has("sc"), "the guest gets the score without the piece")

func test_sync_ui() -> void:
	var w := _world()
	w.players["1"]["swp"] = true
	var g := World.new(); g.from_dict(w.to_dict().duplicate(true)); g.players["1"]["swp"] = false; g.map_rev = w.map_rev
	g.apply_net(w.to_net(true))
	_assert(World.swap_worst(g.players["1"]) and not World.sell_full(g.players["1"]), "the guest sees its switches")
	var src := FileAccess.get_file_as_string("res://net.gd")
	_assert(src.contains("\"sfl\", \"swp\": world.toggle_bag_rule(pid, action)"), "the guest sends its switches to the host")
	var bag := FileAccess.get_file_as_string("res://bag.gd")
	_assert(bag.contains("Sell when full") and bag.contains("Swap the worst"), "both switches in the inventory")
	var mn := FileAccess.get_file_as_string("res://main.gd")
	_assert(mn.contains("beats_worst(me,") and mn.contains("func _better_arrow"), "the arrow over loot under the mouse")
	done = true
