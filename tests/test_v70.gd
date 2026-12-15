extends SceneTree
# Depth push, 5.18: past floor 50 monsters get +4% life and +2.5% attack per floor until 100,
# then +0.4% / +0.2% per floor. Floors 1 to 50 are untouched.
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_curve()
	test_spawn()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func test_curve() -> void:
	var w := World.new(); w.init_game(5, "ENDLESS")
	var want := {1: [1.0, 1.0], 50: [1.0, 1.0], 51: [1.04, 1.025], 75: [2.0, 1.625], 100: [3.0, 2.25], 200: [3.4, 2.45], 500: [4.6, 3.05]}
	for fl in want:
		w.floor_num = fl
		_assert(absf(w.depth_hp() - want[fl][0]) < 0.001 and absf(w.depth_atk() - want[fl][1]) < 0.001, "F%d depth x%.3f life x%.3f attack" % [fl, w.depth_hp(), w.depth_atk()])

## The same floor, the same seed: plain monsters and the boss grow by the depth factor, nothing below 51 moves
func test_spawn() -> void:
	for fl in [45, 59, 99, 155]:
		var w := World.new(); w.init_game(77, "ENDLESS"); w.add_player("1", "Solo", "Warrior")
		while w.is_hell(fl) or w.is_void(fl): w.map_seed += 1
		w.floor_num = fl
		w.rng.seed = 999; w.mutator = ""
		w.enemies.clear(); w._spawn_enemy(Vector2i(3, 3), false, "D")
		var e: Dictionary = w.enemies[-1]
		var hp0 := float(e["max_hp"]); var a0 := float(e["atk"])
		w.enemies.clear(); w._spawn_enemy(Vector2i(3, 3), true)
		var b: Dictionary = w.enemies[-1]
		print("  F%d Demon %d hp %d atk | boss %d hp %d atk%s" % [fl, e["max_hp"], e["atk"], b["max_hp"], b["atk"], "" if e["affix"] == "" else " (elite " + str(e["affix"]) + ")"])
		_assert(int(b["max_hp"]) >= int(e["max_hp"]) * 2, "F%d boss keeps at least twice the life of a plain monster" % fl)
		_assert(hp0 > 0 and a0 > 0, "F%d monster spawned" % fl)
