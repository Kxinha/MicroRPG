extends SceneTree
# 5.15: the Bat Familiar is bought in a sanctuary, mercenaries cost a fortune, the screen says less
var fails := 0
const Loot := preload("res://loot.gd")
const Mercs := preload("res://mercs.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_pet()
	test_prices()
	test_quiet()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 20, sd := 6767, n := 1) -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	for i in n: w.add_player(str(i + 1), "Hero%d" % i, "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

func _perch(w: World) -> Array:
	return w.items.filter(func(it): return it["k"] == "PT")

func test_pet() -> void:
	var w := _world(1)
	var p: Dictionary = w.players["1"]
	_assert(not Loot.has_pet(p), "nobody starts with a pet")
	for i in 40: w.tick(0.05)
	_assert(w.pets.is_empty(), "no bat follows a new hero")
	_assert(_perch(_world(10)).size() == 1, "the perch stands in the sanctuary of floor 10")
	_assert(_perch(_world(5)).is_empty() and _perch(_world(13)).is_empty(), "and nowhere else")
	w = _world(20); p = w.players["1"]
	var it: Dictionary = _perch(w)[0]
	_assert(w._can_stand(it["x"], it["y"]), "the perch stands on the floor")
	p["x"] = it["x"]; p["y"] = it["y"] + 1.0
	var cost := Loot.pet_cost(w)
	_assert(cost == 6000 + 30 * 400, "the bat costs a fortune on floor 20 (%dG)" % cost)
	p["gold"] = cost - 1
	w.use_door("1")
	_assert(not Loot.has_pet(p) and int(p["gold"]) == cost - 1, "short of gold, nothing is sold")
	p["gold"] = cost + 50
	w.use_door("1")
	_assert(Loot.has_pet(p) and int(p["gold"]) == 50, "bought, the gold is gone")
	_assert(_perch(w).is_empty(), "a lone hero with a bat sees the perch go")
	for i in 10: w.tick(0.05)
	_assert(w.pets.has("1"), "the bat follows its hero")
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(Loot.has_pet(w2.players["1"]), "the bat survives a save")
	var n := w.to_net(true)
	var w3 := World.new(); w3.init_game(1, "ENDLESS"); w3.add_player("1", "Solo", "Warrior")
	w3.map_rev = int(n["rev"]); w3.apply_net(n)
	_assert(Loot.has_pet(w3.players["1"]), "clients know who has a bat")
	w.floor_num = 30; w.gen_floor()
	_assert(_perch(w).is_empty(), "no perch once every hero has a bat")
	var wp := _world(20, 6767, 2)
	var q: Dictionary = wp.players["1"]; var itp: Dictionary = _perch(wp)[0]
	q["x"] = itp["x"]; q["y"] = itp["y"] + 1.0; q["gold"] = 999999
	wp.use_door("1")
	_assert(Loot.has_pet(q) and not Loot.has_pet(wp.players["2"]), "each hero buys their own bat")
	_assert(_perch(wp).size() == 1, "the perch waits for the other hero")

func test_prices() -> void:
	var w := _world(30)
	_assert(Mercs.cost(w) == 3000 + 22 * 900, "a mercenary costs %dG on floor 30" % Mercs.cost(w))
	var w40 := _world(40)
	print("  floor 40: mercenary %dG, bat %dG" % [Mercs.cost(w40), Loot.pet_cost(w40)])
	_assert(Mercs.cost(w40) > 35000 and Loot.pet_cost(w40) > 50000, "both are a real purchase deep down")
	for k in Mercs.KINDS.keys():
		_assert(not str(Mercs.KINDS[k][4]).contains("("), "no parentheses in the %s text" % k)

func test_quiet() -> void:
	var w := _world(20)
	var p: Dictionary = w.players["1"]
	w.floats.clear()
	for t in ["PET BROUGHT IT", "HIRED!", "OPEN", "BLINK!", "SLAIN"]: w._spawn_float(p["x"], p["y"], t, "ok")
	_assert(w.floats.is_empty(), "noise floats are gone")
	w._spawn_float(p["x"], p["y"], "-123!", "crit")
	_assert(w.floats.size() == 1 and str(w.floats[0]["txt"]) == "-123", "damage stays, without the shouting")
	for k in World.MUTATORS.keys(): _assert(not str(World.MUTATORS[k]).contains("("), "no parentheses in %s" % k)
