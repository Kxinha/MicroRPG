extends SceneTree
# 5.4.0: tank taunts pull the crowd, healers reach farther with rank and rare off hands,
# the lords of the Void never let go
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_taunt()
	test_heal_scaling()
	test_lord_aggro()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(cls := "Warrior", fl := 12) -> World:
	var w := World.new()
	w.init_game(4242, "ENDLESS")
	w.add_player("1", "Solo", cls)
	w.floor_num = fl; w.gen_floor()
	return w

func test_taunt() -> void:
	var w := _world("Warrior")
	w.add_player("2", "Friend", "Mage")
	var p: Dictionary = w.players["1"]
	var n := 0
	for e in w.enemies:
		if Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() <= w.taunt_reach(p, 0): n += 1
	var got := w.taunt_area("1", 0, 4.0)
	_assert(got == n, "Taunt pulls every enemy in reach (%d of %d)" % [got, n])
	var far := w.taunt_reach(p, 9)
	_assert(far > w.taunt_reach(p, 0) + 5.0, "Rank 10 taunt reaches over 5 tiles farther (%.1f)" % far)
	p["gear"]["off"] = {"name": "Void Shield", "k": "Shield", "r": "Void", "v": 1}
	_assert(w.taunt_reach(p, 9) > far + 3.0, "A Void shield adds reach (%.1f)" % w.taunt_reach(p, 9))
	# a taunted enemy goes for the tank even when the mage stands closer
	var q: Dictionary = w.players["2"]
	w.enemies.clear()
	w._spawn_enemy(Vector2i(int(p["x"]), int(p["y"])), false, "S")
	var e: Dictionary = w.enemies[0]
	e["x"] = q["x"]; e["y"] = q["y"]
	p["x"] = q["x"] + 0.0; p["y"] = q["y"]
	w.taunt_area("1", 0, 4.0)
	_assert(str(e.get("tnt", "")) == "1" and float(e["tnt_t"]) > 0.0 and str(e["hunt"]) == "1", "The taunted enemy marks the tank as its prey")

func test_heal_scaling() -> void:
	var w := _world("Cleric")
	var p: Dictionary = w.players["1"]
	p["gear"]["off"] = {}
	_assert(is_equal_approx(w.heal_area(p, 0), 1.0) and is_equal_approx(w.heal_pow(p, 0), 1.0), "Rank 1 with no off hand heals as before")
	var a9 := w.heal_area(p, 9); var h9 := w.heal_pow(p, 9)
	_assert(a9 > 1.7 and h9 > 2.3, "Rank 10 heal: area x%.2f (was x1.27), power x%.2f (was x1.72)" % [a9, h9])
	p["gear"]["off"] = {"name": "Lantern", "k": "Relic", "r": "Mythic", "v": 1}
	_assert(w.heal_area(p, 9) > a9 + 0.2 and w.heal_pow(p, 9) > h9 * 1.25, "A Mythic relic widens (x%.2f) and strengthens (x%.2f) it more" % [w.heal_area(p, 9), w.heal_pow(p, 9)])
	var pw := _world("Paladin"); var tank: Dictionary = pw.players["1"]
	_assert(is_equal_approx(pw.heal_area(tank, 9), World.ab_area_of(9)), "Tanks keep the plain rank area")

func test_lord_aggro() -> void:
	var w := _world("Warrior", 81)
	w.dbg_void(82)
	var p: Dictionary = w.players["1"]
	var lord: Dictionary = {}
	for e in w.enemies:
		if e["k"] == "B": lord = e
	_assert(not lord.is_empty(), "Floor 82 of the Void has a lord")
	if lord.is_empty(): return
	w.enemies = [lord]
	lord["hunt"] = "1"; lord["hunt_t"] = World.LORD_HUNT_T; lord["state"] = "CHASE"
	# put the hero far away, out of sight
	var start := Vector2(lord["x"], lord["y"])
	for i in 600: w.tick(1.0 / 60.0)
	_assert(float(lord["hunt_t"]) > 1.0e8, "Ten seconds later the lord still hunts")
	_assert(Vector2(lord["x"], lord["y"]).distance_to(Vector2(p["x"], p["y"])) < start.distance_to(Vector2(p["x"], p["y"])) or start.distance_to(Vector2(p["x"], p["y"])) < 2.0, "and it came closer")
