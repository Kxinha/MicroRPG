extends SceneTree
# 5.9: Bounties (optional floor contracts that pay a Bounty Cache)
var fails := 0
const Bounties := preload("res://bounties.gd")

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_place()
	test_wanted()
	test_elites()
	test_swift()
	test_sober()
	test_chests()
	test_save_net()
	test_soak()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _world(fl := 23, sd := 6060) -> World:
	var w := World.new()
	w.init_game(sd, "ENDLESS")
	w.add_player("1", "Solo", "Warrior")
	w.floor_num = fl; w.gen_floor()
	return w

## A world whose floor posts a contract of this kind
func _with(k: String, fl := 23) -> World:
	for sd in range(1, 3000):
		var w := _world(fl, sd)
		if Bounties.kind(w) == k: return w
	return null

func _loot_count(w: World) -> int:
	return w.items.filter(func(it): return it["k"] in ["G", "$"]).size()

func test_place() -> void:
	var n := 0; var kinds := {}
	for sd in 300:
		var w := _world(23, 500 + sd)
		if Bounties.active(w):
			n += 1; kinds[Bounties.kind(w)] = true
	print("  contracts on floor 23 in 300 seeds: %d, kinds %s" % [n, kinds.keys()])
	_assert(n > 60 and n < 150, "about one floor in three posts a contract")
	_assert(kinds.size() == Bounties.KINDS.size(), "every kind of contract shows up")
	_assert(not Bounties.active(_world(3)), "none before floor %d" % Bounties.FROM)
	_assert(not Bounties.active(_world(20)), "none in sanctuaries")
	var none_boss := true
	for sd in 60: if Bounties.active(_world(25, sd)): none_boss = false
	_assert(none_boss, "none on boss floors")
	var a := _world(23, 77); var b := _world(23, 77)
	_assert(str(a.bounty) == str(b.bounty), "the contract comes from the seed")

func test_wanted() -> void:
	var w := _with("wanted")
	_assert(w != null, "found a WANTED floor")
	if w == null: return
	var t: Array = w.enemies.filter(func(e): return e.get("wanted", false))
	_assert(t.size() == 1, "exactly one marked elite")
	var e: Dictionary = t[0]
	_assert(str(e["name"]).begins_with("Wanted ") and str(e.get("affix", "")) != "", "it is a named elite")
	var p: Dictionary = w.players["1"]
	var other: Dictionary = w.enemies.filter(func(x): return not x.get("wanted", false) and x["k"] != "B")[0]
	other["hp"] = 0; w._count_kill(other)
	_assert(Bounties.active(w), "another kill does not finish it")
	w.items.clear()
	e["hp"] = 0; w._count_kill(e)
	_assert(w.bounty.get("done", false), "slaying the target finishes the contract")
	_assert(_loot_count(w) >= 2, "a Bounty Cache was paid (gear and gold)")
	_assert(int(p.get("stats", {}).get("bounties", 1)) >= 1, "counted in stats")

func test_elites() -> void:
	var w := _with("elites")
	if w == null: _assert(false, "found an ELITE HUNT floor"); return
	var need := int(w.bounty["need"])
	var els: Array = w.enemies.filter(func(e): return str(e.get("affix", "")) != "" and not e.get("minion", false))
	_assert(els.size() >= need and need >= 2, "enough elites to finish it (%d of %d)" % [els.size(), need])
	for i in need:
		els[i]["hp"] = 0; w._count_kill(els[i])
	_assert(w.bounty.get("done", false), "slaying %d elites finishes it" % need)

func test_swift() -> void:
	var w := _with("swift")
	if w == null: _assert(false, "found a SWIFT floor"); return
	var lim := float(w.bounty["lim"])
	_assert(lim >= 60.0, "there is time to do it (%d s)" % int(lim))
	Bounties.on_stairs(w)
	_assert(w.bounty.get("done", false), "the stairs in time pay the cache")
	var w2 := _with("swift")
	w2.time_s += float(w2.bounty["lim"]) + 1.0
	Bounties.tick(w2)
	_assert(w2.bounty.get("fail", false), "too slow fails it")
	Bounties.on_stairs(w2)
	_assert(not w2.bounty.get("done", false), "a failed contract never pays")

func test_sober() -> void:
	var w := _with("sober")
	if w == null: _assert(false, "found a SOBER floor"); return
	var p: Dictionary = w.players["1"]
	p["hp"] = 1; p["pot"] = 2
	w.set_input("1", 0.0, 0.0, false, true)
	_assert(w.bounty.get("fail", false), "a potion fails it")
	var w2 := _with("sober")
	Bounties.on_stairs(w2)
	_assert(w2.bounty.get("done", false), "no potion and the stairs pay")

func test_chests() -> void:
	var w := _with("chests")
	if w == null: _assert(false, "found a TREASURE floor"); return
	var p: Dictionary = w.players["1"]
	var cs: Array = w.items.filter(func(it): return it["k"] == "C" and not it.get("mim", false) and not it.get("sec", false))
	_assert(cs.size() == int(w.bounty["need"]), "it counts the chests of the floor (%d)" % cs.size())
	for it in cs:
		p["x"] = it["x"]; p["y"] = it["y"]
		w.tick(0.02)
	_assert(w.bounty.get("done", false), "opening them all finishes it (%d of %d)" % [int(w.bounty["have"]), int(w.bounty["need"])])

func test_save_net() -> void:
	var w := _with("elites")
	w.bounty["have"] = 1
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(Bounties.kind(w2) == "elites" and int(w2.bounty["have"]) == 1, "the contract survives a save")
	var n := w.to_net(true)
	var w3 := World.new(); w3.init_game(1, "ENDLESS"); w3.add_player("1", "Solo", "Warrior")
	w3.map_rev = int(n["rev"]); w3.apply_net(n)
	_assert(Bounties.text(w3).begins_with("ELITE HUNT"), "the contract goes over the network")
	_assert("wanted" in World.NET_ENEMY_KEYS, "the WANTED mark syncs")
	w.floor_num += 1; w.gen_floor()
	_assert(w.bounty.is_empty() or str(w.bounty) != str(w2.bounty), "a new floor brings its own contract")

func test_soak() -> void:
	var w := World.new()
	w.init_game(6060, "ENDLESS")
	w.add_player("1", "Solo", "Rogue")
	w.dbg_god = {"1": true}
	var p: Dictionary = w.players["1"]
	var seen := 0
	for fl in range(5, 120, 2):
		w.floor_num = fl; w.gen_floor()
		if not w.bounty.is_empty(): seen += 1
		for i in 200: w.tick(0.05)
		p["hp"] = int(p["max_hp"]); p["alive"] = true
		var _t := Bounties.text(w)
	print("  soak: %d contracts on 58 floors" % seen)
	_assert(seen > 8, "contracts show up along a run")
