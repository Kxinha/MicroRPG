extends SceneTree
# 6.2.0 Stamina and gifts: the dash costs stamina, holding Dash runs and drains it, attacks never use it.
# Gear and any amount of gold can be dropped for a friend.
const Stamina := preload("res://stamina.gd")
const Loot := preload("res://loot.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_dash()
	test_regen()
	test_run()
	test_winded()
	test_armor()
	test_gift_gear()
	test_gift_gold()
	test_gift_back()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

## A quiet sanctuary (no enemies), heroes in the middle of the room
func _world(n := 1) -> World:
	var w := World.new(); w.init_game(4242, "ENDLESS")
	for i in n: w.add_player(str(i + 1), "H%d" % (i + 1), ["Warrior", "Ranger"][i % 2])
	w.floor_num = 10; w.gen_floor()
	w.enemies.clear(); w.items.clear()
	for i in n:
		var p: Dictionary = w.players[str(i + 1)]
		p["x"] = w.sanct_cx() + 0.5; p["y"] = int(w.h / 2) + 2.5 + i * 0.0
	return w

func test_dash() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	_assert(Stamina.of(p) == Stamina.MAX, "a hero starts with a full bar")
	_assert(is_equal_approx(w.dash_cd_full(p), Stamina.DASH_CD), "the base dash cooldown is %.1f s now" % Stamina.DASH_CD)
	var dashes := 0
	for i in 4:
		p["dash_cd"] = 0.0; p["sta_t"] = 0.0
		var before := Stamina.of(p)
		w.set_input("1", 1.0, 0.0, false, false, true)
		w.tick(0.001)
		if Stamina.of(p) < before - 1.0: dashes += 1
	_assert(dashes == 3, "three dashes in a row from a full bar, the fourth waits (%d)" % dashes)
	_assert(float(p["dash_t"]) <= 0.0 or dashes == 3, "the fourth dash did not start")

func test_regen() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	p["sta"] = 10.0; p["sta_t"] = Stamina.DELAY
	w.set_input("1", 0.0, 0.0, false, false)
	w.tick(0.2)
	_assert(Stamina.of(p) <= 10.5, "it waits a moment before refilling")
	for i in 100: w.tick(0.05)
	_assert(Stamina.of(p) >= Stamina.MAX - 0.5, "then refills (%.1f)" % Stamina.of(p))
	for i in 20:
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
		w.tick(0.05)
	_assert(Stamina.of(p) >= Stamina.MAX - 0.5, "attacks never use stamina")

func _walk(run: bool, atk := false) -> float:
	var w := _world()
	var p: Dictionary = w.players["1"]
	var x0 := float(p["x"])
	for i in 10:
		w.set_input("1", 1.0, 0.0, atk, false, false, false, Vector2.ZERO, run)
		w.tick(0.05)
	return float(p["x"]) - x0

func test_run() -> void:
	var walk := _walk(false); var run := _walk(true); var both := _walk(true, true)
	_assert(run > walk * 1.2 and run < walk * 1.4, "holding Dash runs about 30%% faster (%.2f vs %.2f)" % [run, walk])
	_assert(absf(both - walk) < 0.05, "attacking while holding Dash walks (%.2f)" % both)
	var w := _world()
	var p: Dictionary = w.players["1"]
	w.apply_ai_cmd("1", "E RUN")
	w.tick(0.05)
	_assert(Stamina.of(p) < Stamina.MAX, "the RUN command of the AI players runs too")

func test_winded() -> void:
	var w := _world()
	var p: Dictionary = w.players["1"]
	p["sta"] = 3.0
	for i in 6:
		w.set_input("1", 1.0, 0.0, false, false, false, false, Vector2.ZERO, true)
		w.tick(0.05)
	_assert(bool(p.get("winded", false)), "an empty bar winds the hero")
	_assert(not Stamina.running(w, p), "a winded hero cannot run")
	p["winded"] = false; p["sta"] = 50.0
	w.set_input("1", 0.0, 0.0, false, false, false, false, Vector2.ZERO, true)
	var s0 := Stamina.of(p)
	w.tick(0.05)
	_assert(Stamina.of(p) >= s0, "standing still with Dash held does not drain it")

func test_armor() -> void:
	var gains := []
	for kind in ["Robe", "armor"]:
		var w := _world()
		var p: Dictionary = w.players["1"]
		p["gear"]["armor"] = {"slot": "armor", "kd": kind, "name": "Test " + kind, "r": "Rare", "v": 1, "mods": {}}
		p["sta"] = 0.0; p["sta_t"] = 0.0
		w.set_input("1", 0.0, 0.0, false, false)
		w.tick(0.5)
		gains.append(Stamina.of(p))
	_assert(gains[0] > gains[1] * 1.2, "light armor refills stamina faster than heavy (%.1f vs %.1f)" % [gains[0], gains[1]])

func test_gift_gear() -> void:
	var w := _world(2)
	var a: Dictionary = w.players["1"]; var b: Dictionary = w.players["2"]
	var it := {"slot": "ring", "name": "Gift Ring", "r": "Epic", "v": 5, "mods": {}}
	a["inv"].append(it)
	var lk := {"slot": "ring", "name": "Kept Ring", "r": "Epic", "v": 5, "mods": {}, "lk": true}
	a["inv"].append(lk)
	_assert(not Loot.gift_gear(w, "1", 1) and a["inv"].size() == 2, "a locked piece stays in the bag")
	_assert(Loot.gift_gear(w, "1", 0) and a["inv"].size() == 1, "a piece of the bag drops")
	var g: Dictionary = w.items.back()
	_assert(g["k"] == "G" and str(g["gf"]) == "1" and not g.has("o"), "it lies on the floor for everyone, marked as a gift of hero 1")
	# the giver stands on it: it does not jump back
	a["x"] = g["x"]; a["y"] = g["y"]
	b["x"] = g["x"] + 6.0; b["y"] = g["y"]
	w.set_input("1", 0.0, 0.0, false, false); w.set_input("2", 0.0, 0.0, false, false)
	w.tick(0.05)
	_assert(w.items.has(g), "the one who dropped it does not take it back at once")
	a["x"] = g["x"] + 6.0
	b["x"] = g["x"]; b["y"] = g["y"]
	w.tick(0.05)
	var got := str(b["gear"]["ring"]["name"]) == "Gift Ring"
	for x in b["inv"]:
		if str(x["name"]) == "Gift Ring": got = true
	_assert(got and not w.items.has(g), "the friend walks over it and takes it")

func test_gift_gold() -> void:
	var w := _world(2)
	var a: Dictionary = w.players["1"]; var b: Dictionary = w.players["2"]
	a["gold"] = 500; b["gold"] = 0
	_assert(Loot.gift_gold(w, "1", 9999) == 500 and int(a["gold"]) == 0, "you drop at most what you have")
	a["gold"] = 1000
	Loot.gift_gold(w, "1", 0)
	_assert(int(a["gold"]) == 1000, "zero drops nothing")
	_assert(Loot.gift_gold(w, "1", 250) == 250 and int(a["gold"]) == 750, "any amount drops")
	var piles := w.items.filter(func(x): return x.has("gf"))
	a["x"] += 8.0
	for pile in piles:
		b["x"] = pile["x"]; b["y"] = pile["y"]
		w.set_input("2", 0.0, 0.0, false, false)
		w.tick(0.05)
	_assert(int(b["gold"]) == 750 and int(a["gold"]) + int(b["gold"]) == 1500, "the friend takes both piles, no gold made or lost (%d)" % int(b["gold"]))

func test_gift_back() -> void:
	var w := _world(2)
	var a: Dictionary = w.players["1"]
	a["gold"] = 300
	a["inv"].append({"slot": "ring", "name": "Left Ring", "r": "Rare", "v": 2, "mods": {}})
	Loot.gift_gear(w, "1", a["inv"].size() - 1)
	Loot.gift_gold(w, "1", 100)
	a["x"] += 8.0
	Loot.floor_ends(w)
	var back := str(a["gear"]["ring"]["name"]) == "Left Ring"
	for x in a["inv"]:
		if str(x["name"]) == "Left Ring": back = true
	_assert(back and int(a["gold"]) == 300, "gifts nobody took go back to whoever left them at the stairs")
	# and the giver can take one back after a moment
	var w2 := _world()
	var p: Dictionary = w2.players["1"]
	p["gold"] = 100
	Loot.gift_gold(w2, "1", 100)
	var pile: Dictionary = w2.items.back()
	p["x"] = pile["x"]; p["y"] = pile["y"]
	w2.time_s += Loot.GIFT_BACK + 0.5
	w2.set_input("1", 0.0, 0.0, false, false)
	w2.tick(0.05)
	_assert(int(p["gold"]) == 100, "the giver takes it back after %d s" % int(Loot.GIFT_BACK))
