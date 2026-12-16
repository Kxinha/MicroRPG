extends SceneTree
# 5.14.1: every sigil can be taken, mercenaries only for a lone hero, dearer, until floor yy9,
# and the door key works next to sigils, the Gambler, posts and altars
var fails := 0
const Curses := preload("res://curses.gd")
const Mercs := preload("res://mercs.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_all_sigils()
	test_mercs_solo()
	test_cost()
	test_old_merc()
	test_interact()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 30, n := 1) -> World:
	var w := World.new()
	w.init_game(6666, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	if n > 1: w.add_player("2", "Friend", "Cleric")
	w.floor_num = fl; w.gen_floor()
	return w

func _of(w: World, k: String) -> Array:
	return w.items.filter(func(i): return i["k"] == k and not Curses.is_wish(str(i.get("ck", "")))) # 5.21.0 wishes: tests/test_v71.gd

func _stand(w: World, it: Dictionary) -> void:
	var p: Dictionary = w.players["1"]
	p["x"] = it["x"] + 0.8; p["y"] = it["y"]

func test_all_sigils() -> void:
	var w := _world(20)
	var keys := []
	for it in _of(w, "K"): keys.append(str(it["ck"]))
	_assert(keys.size() == 5, "five sigils")
	for i in 5:
		var left := _of(w, "K")
		if left.is_empty(): break
		_stand(w, left[0])
		w.use_door("1")
	_assert(_of(w, "K").is_empty() and Curses.heat(w) == 5, "all five sigils taken, Heat 5 (%d)" % Curses.heat(w))
	var all_one := true
	for k in keys: if not Curses.has(w, k): all_one = false
	_assert(all_one, "each taken once")

func test_mercs_solo() -> void:
	_assert(_of(_world(30), "H").size() == 3, "a lone hero sees the posts")
	_assert(_of(_world(30, 2), "H").is_empty(), "a party sees no posts")

func test_cost() -> void:
	var w := _world(30)
	_assert(Mercs.cost(w) == 3000 + 22 * 30 * 30, "a mercenary costs %dG on floor 30" % Mercs.cost(w))
	_assert(Mercs.cost(w) > 4 * (150 + 30 * 30), "far dearer than a wager")
	_assert(Mercs.until_of(10) == 19 and Mercs.until_of(150) == 159, "contracts run until floor yy9")

func test_old_merc() -> void:
	var w := _world(23)
	w.totems.append({"kind": "skel", "mk": "golem", "merc": true, "mn": "guard", "x": 3.0, "y": 3.0, "t": 99.0, "pid": "1", "hp": 50, "mhp": 50, "dmg": 5})
	w.floor_num = 24; w.gen_floor()
	_assert(not Mercs.of(w, "1").is_empty() and int(Mercs.of(w, "1")["until"]) == 29, "a mercenary from an older save gets a contract until floor 29")
	w.floor_num = 30; w.gen_floor()
	_assert(Mercs.of(w, "1").is_empty(), "and leaves on floor 30")

func test_interact() -> void:
	var w := _world(30)
	var p: Dictionary = w.players["1"]
	p["x"] = 3.5; p["y"] = float(int(w.h / 2)) + 0.5
	_assert(not w.can_interact(p) or w.door_near(p).x >= 0, "nothing to use at the entrance")
	for k in ["K", "J", "H"]:
		var it: Dictionary = _of(w, k)[0]
		_stand(w, it)
		_assert(w.can_interact(p), "the door key is sent next to item %s" % k)
	var src := FileAccess.get_file_as_string("res://main.gd")
	_assert(src.contains("act == \"door\" and world.players.has(net.my_pid) and world.can_interact("), "the client sends the door key for everything usable")
	p["alive"] = false
	_assert(not w.can_interact(p), "a fallen hero uses nothing")
