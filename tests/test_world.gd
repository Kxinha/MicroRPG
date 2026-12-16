extends SceneTree

var fails := 0

func _assert(cond: bool, msg: String) -> void:
	if cond:
		print("[PASS] ", msg)
	else:
		print("[FAIL] ", msg)
		fails += 1

func _init() -> void:
	print("=== MicroRPG v4.0 Isolated Test Suite ===")
	test_classes_and_skills()
	test_fog_of_war_and_exit_search()
	test_enemy_ai_archetypes()
	test_safe_zone_and_shop()
	test_long_term_progression()
	test_doorways_doors_and_inventory()
	test_chests_traps_and_new_enemies()
	test_status_effects_and_shrines()
	test_bugfixes_connectivity_and_no_softlock()
	test_save_load_slots_isolated()
	test_v4_weapons_loot_bosses()
	test_biomes_and_light()
	test_v4_inventory_and_ranking()
	test_coop_revive_and_wipe()
	test_spawn_positions()
	test_shaman_totem()
	test_floor_mutators()
	test_enemy_unstuck()
	test_new_enemies()
	test_trial_altar()
	test_summoner_skeletons()
	test_boss_zones()
	test_layouts()
	test_ultimates()
	test_endless_floors()
	test_secrets()
	test_net_state()
	test_milestones()
	test_shrine()
	test_guardians()
	test_deep_mutators()
	test_catacombs()
	test_growth_and_rarity()
	test_portals_reaper()
	test_team_mechs()
	test_runes()
	test_roles_and_deep()
	test_spells()
	test_enemies_find_the_way()
	test_two_doors()
	test_speed_limit()
	test_hell()
	test_void()
	test_minions()
	test_deep()
	test_boss_floors()
	test_boss_strength()
	test_modes()
	test_eternal()
	test_names()
	test_net_bags()
	test_mouse_aim()
	test_fury()
	test_passives()
	test_summons_stay()
	test_support_areas()
	test_ability_ranks()
	test_forge()
	print("=== RESULT: %d failures ===" % fails)
	quit(0 if fails == 0 else 1)

func test_classes_and_skills() -> void:
	var w := World.new()
	w.init_game(101)
	for cls in ["Warrior", "Rogue", "Mage", "Paladin", "Ranger", "Shaman", "Summoner", "Cleric"]:
		var pid: String = "p_" + str(cls)
		w.add_player(pid, cls, cls)
		w.players[pid]["mp"] = w.players[pid]["max_mp"]
		var p: Dictionary = w.players[pid]
		_assert(p["cls"] == cls and p["max_mp"] > 0 and p["vis"] >= 5, "Class %s initialized with MP & Vision" % cls)
		var mp_before: float = p["mp"]
		w.set_input(pid, 0, 0, false, false, false, true)
		w.tick(0.05)
		_assert(float(p["mp"]) < mp_before, "Class %s skill consumed MP" % cls)

func test_fog_of_war_and_exit_search() -> void:
	var w := World.new()
	w.init_game(202)
	w.add_player("1", "Hero", "Warrior")
	var p: Dictionary = w.players["1"]
	_assert(w.is_tile_visible(int(p["x"]), int(p["y"])), "Player tile is visible")
	var unseen := 0
	for y in w.h:
		for x in w.w:
			if w.grid[y][x] != "#" and not w.is_tile_explored(x, y):
				unseen += 1
	_assert(unseen > 0, "Dark rooms exist (unseen floor tiles=%d)" % unseen)
	_assert(not w.stairs_unlocked(), "Stairs locked while enemies remain")

func test_enemy_ai_archetypes() -> void:
	var w := World.new()
	w.init_game(303)
	w.floor_num = 5
	w.gen_floor()
	var has_boss := false
	for e in w.enemies:
		if e["k"] == "B": has_boss = true
	_assert(has_boss, "Floor 5 spawns Dungeon Boss (B)")

	# Isolated room test for Kiter & Charger AI
	w.enemies.clear()
	w.projectiles.clear()
	w.grid.clear()
	for y in w.h:
		w.grid.append("#".repeat(w.w) if (y == 0 or y == w.h - 1) else ("#" + ".".repeat(w.w - 2) + "#"))
	w.add_player("1", "Hero", "Warrior")
	w.players["1"]["x"] = 6.5; w.players["1"]["y"] = 6.5
	w._spawn_enemy(Vector2i(8, 6), false)
	w.enemies[0]["k"] = "A"; w.enemies[0]["ai"] = "kiter"; w.enemies[0]["cd"] = 0.0
	var start_x: float = w.enemies[0]["x"]
	for _i in 10:
		w.tick(0.05)
	_assert(w.enemies[0]["x"] > start_x, "Kiter retreats when player is close")
	_assert(w.projectiles.size() > 0 or w.players["1"]["hp"] < w.players["1"]["max_hp"], "Kiter fires ranged projectile (and hits player)")

	w.enemies.clear()
	w._spawn_enemy(Vector2i(10, 6), false)
	w.enemies[0]["k"] = "O"; w.enemies[0]["ai"] = "charger"; w.enemies[0]["cd"] = 0.0
	w.tick(0.05)
	_assert(w.enemies[0]["tele_t"] > 0.0, "Orc Brute enters charge telegraph state")

func test_safe_zone_and_shop() -> void:
	var w := World.new()
	w.init_game(404)
	w.add_player("1", "Hero", "Warrior")
	w.floor_num = 10
	w.gen_floor()
	_assert(w.is_safe and w.enemies.is_empty() and w.stairs_unlocked(), "Floor 10 is Safe Zone with open stairs")
	w.players["1"]["gold"] = 100
	var atk_before: int = w.players["1"]["atk"]
	var ok := w.buy_upgrade("1", 1)
	_assert(ok and w.players["1"]["atk"] == atk_before + 2 and w.players["1"]["gold"] < 100, "Safe Zone shop upgrade works")

func test_long_term_progression() -> void:
	var w := World.new()
	w.init_game(606)
	w.add_player("1", "Hero", "Rogue")
	_assert(w.xp_for_next(100) > w.xp_for_next(10) * 50, "Exponential XP curve scales for long-term play (LV100=%d)" % w.xp_for_next(100))
	_assert(w.xp_for_next(500) > 1000000, "High-level XP reaches millions (LV500=%d)" % w.xp_for_next(500))
	w.floor_num = 100
	w.gen_floor()
	_assert(w.is_safe and w.realm_tier() == 1, "Floor 100 is Safe Zone")
	var asc_ok := w.ascend_player("1")
	_assert(asc_ok and int(w.players["1"]["asc"]) == 1 and w.floor_num == 1, "Ascension resets to Floor 1 with permanent Tier 1 bonus")
	w.floor_num = 120
	w._roll_gear_drop(w.players["1"], "boss")
	_assert(w.items.any(func(it): return it["k"] == "G" and it["o"] == "1"), "Gear drops fall on the floor for their hero")
	w.pick_up_all("1")
	var g: Dictionary = w.players["1"]["gear"]
	var total_g := 0
	for sk in g.keys(): total_g += int(g[sk].get("v", 0))
	_assert(total_g > 0, "Procedural gear drop equipped (total bonus=+%d)" % total_g)
	# Attributes (6.4.0): the old talent branches put a point in a sub skill
	w.players["1"]["tp"] = 2
	var hp_b: int = w.players["1"]["max_hp"]
	_assert(w.spend_talent("1", 1) and w.Attrs.rank(w.players["1"], "phys") == 1, "Talent 1 raises Physical Damage")
	_assert(w.spend_talent("1", 2) and int(w.players["1"]["max_hp"]) > hp_b and int(w.players["1"]["tp"]) == 0, "Talent 2 raises Vitality (more max life)")
	w.players["1"]["tp"] = 1
	w.apply_ai_cmd("1", "TALENT 3")
	_assert(w.Attrs.rank(w.players["1"], "mdmg") == 1 and int(w.players["1"]["tp"]) == 0, "AI command TALENT 3 invests the point")
	# Boss relic drop
	w._award_boss_relic(w.players["1"])
	_assert(int(w.players["1"]["relics"]) == 1, "Boss relic permanently granted to player")
	# Kill combo stacks and decays
	w._award_enemy_kill(w.players["1"], {"k": "S", "name": "Slime", "x": 2.0, "y": 2.0, "affix": ""})
	w._award_enemy_kill(w.players["1"], {"k": "S", "name": "Slime", "x": 2.0, "y": 2.0, "affix": ""})
	_assert(int(w.players["1"]["combo"]) == 2, "Consecutive kills build Kill Combo (x2)")

func test_doorways_doors_and_inventory() -> void:
	var w := World.new()
	w.init_game(707)
	w.w = 8; w.h = 6
	w.grid = PackedStringArray([
		"########",
		"#..#...#",
		"#..+...#",
		"#..#...#",
		"#..#...#",
		"########"
	])
	w.explored = PackedByteArray(); w.explored.resize(w.w * w.h)
	w.visible_map = PackedByteArray(); w.visible_map.resize(w.w * w.h)
	w.add_player("1", "Hero", "Warrior")
	# Closed door blocks LOS
	w.players["1"]["x"] = 1.5; w.players["1"]["y"] = 2.5
	w.update_visibility()
	_assert(not w.is_tile_visible(5, 2), "Closed door (+) blocks Line of Sight")
	_assert(w.is_tile_visible(3, 2), "The closed door itself is seen before passing it")
	# Walking into a closed door does not open it, it blocks
	w.players["1"]["x"] = 2.5; w.players["1"]["y"] = 2.74
	w.set_input("1", 1.0, 0.0, false, false)
	for _i in 12: w.tick(0.05)
	_assert(w._tile(3, 2) == "+" and w.players["1"]["x"] < 3.0, "A closed door blocks the hero")
	# A monster on the other side can not open it
	w._spawn_enemy(Vector2i(4, 2), false); w.enemies[-1]["state"] = "CHASE"
	for _i in 20: w.tick(0.05)
	_assert(w._tile(3, 2) == "+" and w.enemies[-1]["x"] > 3.9, "Monsters can not open or cross a closed door")
	w.enemies.clear()
	# The door key opens it
	w.use_door("1")
	_assert(w._tile(3, 2) == "/", "Door key opens the door")
	for _i in 12: w.tick(0.05)
	_assert(w.players["1"]["x"] > 3.0, "Corner-nudging prevents doorway snagging (x=%.2f)" % w.players["1"]["x"])
	_assert(w.is_tile_visible(5, 2), "Open door (/) restores Line of Sight")
	# Standing in the doorway the door can not close; one step away it can
	w.players["1"]["x"] = 3.5; w.players["1"]["y"] = 2.5; w.use_door("1")
	_assert(w._tile(3, 2) == "/", "Door never closes on someone")
	w.players["1"]["x"] = 4.6; w.use_door("1")
	_assert(w._tile(3, 2) == "+", "Door key closes the door")
	# Inventory equip & sell
	w.players["1"]["inv"] = [{"slot": "weapon", "name": "Epic Blade", "r": "Epic", "v": 15}]
	_assert(w.equip_inv_item("1", 0) and int(w.players["1"]["gear"]["weapon"]["v"]) == 15, "Inventory equip swaps weapon")
	var earned := w.sell_all_inv("1")
	_assert(earned > 0 and w.players["1"]["inv"].is_empty(), "Selling spare gear clears bag and awards gold (+%dG)" % earned)

func test_chests_traps_and_new_enemies() -> void:
	var w := World.new()
	w.init_game(808)
	w.w = 8; w.h = 6
	w.grid = PackedStringArray(["########", "#..#...#", "#..#...#", "#.^#...#", "#..#...#", "########"])
	w.explored = PackedByteArray(); w.explored.resize(w.w * w.h)
	w.visible_map = PackedByteArray(); w.visible_map.resize(w.w * w.h)
	w.enemies.clear(); w.items.clear()
	w.add_player("1", "Hero", "Warrior")
	# Spike trap damages player
	w.players["1"]["x"] = 2.5; w.players["1"]["y"] = 3.5; w.players["1"]["invuln"] = 0.0
	var hp0: int = w.players["1"]["hp"]
	w.tick(0.05)
	_assert(w.players["1"]["hp"] < hp0, "Spike trap (^) damages player on contact")
	# Chest awards gold + gear
	w.players["1"]["x"] = 1.5; w.players["1"]["y"] = 1.5
	w.items.append({"k": "C", "x": 1.6, "y": 1.5, "v": 25})
	w.tick(0.05)
	_assert(w.players["1"]["gold"] >= 25, "Treasure Chest (C) awards gold & gear")
	# Wraith phases through walls
	w._spawn_enemy(Vector2i(5, 2), false)
	w.enemies[0]["k"] = "R"; w.enemies[0]["ai"] = "phase"; w.enemies[0]["spd"] = 2.0; w.enemies[0]["state"] = "CHASE"
	w._move_enemy(w.enemies[0], Vector2(-1, 0), 1.0)
	_assert(w.enemies[0]["x"] < 4.0, "Wraith (R) phases through solid walls (x=%.2f)" % w.enemies[0]["x"])
	# Vampire lifesteals on hit
	w.enemies.clear()
	w._spawn_enemy(Vector2i(1, 1), false)
	w.enemies[0]["k"] = "V"; w.enemies[0]["ai"] = "vamp"; w.enemies[0]["hp"] = 5; w.enemies[0]["max_hp"] = 20; w.enemies[0]["cd"] = 0.0
	w.players["1"]["invuln"] = 0.0
	w.tick(0.05)
	_assert(w.enemies[0]["hp"] > 5, "Vampire (V) heals itself on melee hit")
	# Lich casts 4-way cross barrage
	w.enemies.clear(); w.projectiles.clear()
	w._spawn_enemy(Vector2i(5, 2), false)
	w.enemies[0]["k"] = "L"; w.enemies[0]["ai"] = "lich"; w.enemies[0]["cd"] = 0.0
	w.players["1"]["x"] = 2.5; w.players["1"]["y"] = 2.5
	w.grid[2] = "#......#"; w._mask_ok = false # a hand edit of the map: the wall mask is read again
	w.tick(0.05)
	_assert(w.projectiles.size() == 4, "Lich (L) casts 4-way cross projectile barrage")

func test_status_effects_and_shrines() -> void:
	var w := World.new()
	w.init_game(909)
	w.w = 8; w.h = 6
	w.grid = PackedStringArray(["########", "#.&....#", "#......#", "#......#", "#......#", "########"])
	w.explored = PackedByteArray(); w.explored.resize(w.w * w.h)
	w.visible_map = PackedByteArray(); w.visible_map.resize(w.w * w.h)
	w.enemies.clear(); w.items.clear()
	w.add_player("1", "Hero", "Mage")
	# Poison ticks damage and Potion cures it
	w.players["1"]["x"] = 4.5; w.players["1"]["y"] = 2.5
	w.players["1"]["poison_t"] = 3.0
	var hp0: int = w.players["1"]["hp"]
	w.tick(1.05)
	_assert(w.players["1"]["hp"] < hp0, "Poison deals periodic damage")
	w.set_input("1", 0, 0, false, true)
	_assert(float(w.players["1"]["poison_t"]) == 0.0, "Potion cures Poison status")
	# Burn damages enemies
	w._spawn_enemy(Vector2i(6, 2), false)
	w.enemies[0]["burn_t"] = 2.5; var ehp0: int = w.enemies[0]["hp"]
	w.tick(0.95)
	_assert(w.enemies[0]["hp"] < ehp0, "Burn deals periodic damage to enemies")
	# Shrine activates and disappears
	w.players["1"]["x"] = 2.5; w.players["1"]["y"] = 1.5
	w.tick(0.05)
	_assert(w._tile(2, 1) == ".", "Shrine (&) activates on contact and is consumed")
	# Mana Spring restores full MP
	w._set_tile(3, 1, "~")
	w.players["1"]["mp"] = 0.0
	w.players["1"]["x"] = 3.5; w.players["1"]["y"] = 1.5
	w.tick(0.05)
	_assert(float(w.players["1"]["mp"]) == float(w.players["1"]["max_mp"]) and w._tile(3, 1) == ".", "Mana Spring (~) restores full MP")

func test_bugfixes_connectivity_and_no_softlock() -> void:
	# 1. No softlock: clearing all enemies ALWAYS unlocks stairs even if LV 1 on floor 15
	var w := World.new()
	w.init_game(1001)
	w.add_player("1", "Hero", "Warrior")
	w.floor_num = 15
	w.gen_floor()
	w.enemies.clear()
	_assert(w.stairs_unlocked(), "No softlock: clearing all enemies ALWAYS unlocks stairs even at LV 1")

	# 2. Burn kill awards XP and Gold
	w.players["1"]["xp"] = 0; w.players["1"]["gold"] = 0
	w.clear_awarded = true # isolate kill loot from the separate floor clear bonus
	w.items.clear()
	w._spawn_enemy(Vector2i(int(w.players["1"]["x"]) + 1, int(w.players["1"]["y"])), false)
	w.enemies[0]["hp"] = 1; w.enemies[0]["burn_t"] = 2.0; w.enemies[0]["k"] = "S"
	w.tick(0.95)
	_assert(w.enemies.is_empty() and int(w.players["1"]["xp"]) > 0 and int(w.players["1"]["gold"]) == 0, "Burn kill awards XP and leaves gold on the floor")
	w.pick_up_all("1")
	_assert(int(w.players["1"]["gold"]) > 0, "The killer collects the gold from the burn kill")

	# 3. 20-seed BFS connectivity check: stairs always reachable from spawn
	var all_ok := true
	for s in range(1, 21):
		var wt := World.new()
		wt.init_game(s * 73)
		wt.floor_num = (s % 9) + 1
		wt.gen_floor()
		wt.add_player("1", "Hero", "Warrior")
		var start := Vector2i(int(wt.players["1"]["x"]), int(wt.players["1"]["y"]))
		var goal := Vector2i(int(wt.stairs.x), int(wt.stairs.y))
		var vis := {start: true}
		var q: Array[Vector2i] = [start]
		var found := false
		while not q.is_empty():
			var cur: Vector2i = q.pop_front()
			if cur == goal: found = true; break
			for d in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
				var nb: Vector2i = cur + d
				if not vis.has(nb) and wt._tile(nb.x, nb.y) != "#":
					vis[nb] = true; q.append(nb)
		if not found:
			all_ok = false; break
	_assert(all_ok, "20-seed BFS map connectivity: stairs 100% reachable from spawn")

	# 4. Legacy save migration (missing inv/gear/status keys + JSON floats)
	var wl := World.new()
	wl.from_dict({
		"seed": 42.0, "fl": 3.0, "w": 6.0, "h": 6.0, "g": ["######", "#....#", "#....#", "#....#", "#....#", "######"],
		"p": {"1": {"name": "OldHero", "x": 2.5, "y": 2.5, "hp": 10.0, "max_hp": 12.0, "lv": 2.0, "alive": true}},
		"e": [{"id": 1.0, "k": "S", "name": "Slime", "x": 4.5, "y": 2.5, "hp": 5.0, "max_hp": 5.0, "atk": 2.0, "spd": 1.4, "ai": "chase", "cd": 0.0, "flash": 0.0, "state": "PATROL", "mem_x": 4.5, "mem_y": 2.5, "mem_t": 0.0, "tele_t": 0.0, "chg_t": 0.0, "chg_dx": 0.0, "chg_dy": 0.0, "pat_t": 0.0, "pat_dx": 0.0, "pat_dy": 0.0}]
	})
	_assert(wl.players["1"].has("inv") and wl.players["1"].has("gear") and typeof(wl.players["1"]["lv"]) == TYPE_INT, "Legacy save migrated safely with typed ints & gear/inv")

	# 5. Full bag auto-sells loot into Gold
	var p1: Dictionary = wl.players["1"]
	for sk in World.Items.SLOTS: p1["gear"][sk]["v"] = 999
	p1["inv"] = []
	for _k in World.bag_cap(p1): p1["inv"].append({"slot": "ring", "r": "Common", "v": 1, "mods": {}, "name": "x"})
	var g0: int = p1["gold"]
	p1["sfl"] = true # 5.22.0: only with Sell when full on
	wl._roll_gear_drop(p1, "boss")
	wl.pick_up_all("1")
	_assert(p1["gold"] > g0, "Full bag auto-sells extra gear drops into Gold")

func test_save_load_slots_isolated() -> void:
	var tmp_dir := "/tmp/microrpg_test_saves/"
	DirAccess.make_dir_recursive_absolute(tmp_dir)
	var w1 := World.new()
	w1.init_game(505)
	w1.add_player("1", "Hero", "Mage")
	w1.players["1"]["gold"] = 77
	w1.players["1"]["lv"] = 4
	_assert(SaveMgr.save_slot(2, w1, "1", tmp_dir), "SaveMgr saves Slot 2 in isolated dir")
	var meta := SaveMgr.get_slot_meta(2, tmp_dir)
	_assert(meta.get("cls", "") == "Mage" and int(meta.get("gold", 0)) == 77, "Slot 2 metadata matches")
	var w2 := World.new()
	_assert(SaveMgr.load_slot(2, w2, tmp_dir), "SaveMgr loads Slot 2 into fresh World")
	_assert(w2.players["1"]["cls"] == "Mage" and int(w2.players["1"]["gold"]) == 77 and int(w2.players["1"]["lv"]) == 4, "Loaded World state matches saved state")
	SaveMgr.delete_slot(2, tmp_dir)

func test_v4_weapons_loot_bosses() -> void:
	var w := World.new()
	w.init_game(404)
	w.add_player("1", "Hero", "Rogue")
	var p: Dictionary = w.players["1"]
	_assert(w.weapon_type(p) == "Dagger", "Rogue starts with a Dagger")
	w.set_input("1", 0, 0, true, false)
	w.tick(0.02)
	_assert(absf(float(p["cd"]) - float(World.WEAPONS["Dagger"]["cd"])) < 0.05, "Attack cooldown comes from weapon type")
	w.floor_num = 40
	var it := w.make_item("weapon", 6, "Warrior")
	_assert(it["mods"].size() >= 1 and World.WEAPONS.has(it["wt"]), "Ancient weapon has weapon type and bonus mods")
	_assert(not str(it["name"]).begins_with("Ancient"), "Mythic/Ancient items get unique names")
	p["gear"]["ring"] = {"slot": "ring", "r": "Rare", "v": 1, "mods": {"crit": 10, "gold": 20}, "name": "r"}
	_assert(is_equal_approx(w.gear_mod(p, "gold"), 20.0), "gear_mod sums equipped mods")
	# Boss floors: unique boss per biome, enrage at half HP summons minions
	var bw := World.new()
	bw.init_game(505)
	bw.floor_num = 5
	bw.gen_floor()
	bw.add_player("1", "Hero", "Warrior")
	var boss: Dictionary = {}
	for e in bw.enemies:
		if e["k"] == "B": boss = e
	_assert(not boss.is_empty() and str(boss["name"]) == "Bone Tyrant", "Floor 5 boss is the Damp Crypt unique boss")
	var hero: Dictionary = bw.players["1"]
	hero["x"] = boss["x"] - 2.0; hero["y"] = boss["y"]; hero["invuln"] = 99.0
	boss["hp"] = int(boss["max_hp"] / 2) - 1
	var n0 := bw.enemies.size()
	bw.update_visibility()
	bw._boss_phase(boss, hero, Vector2(1, 0), 0.05)
	_assert(boss["enr"] and bw.enemies.size() >= n0 + 2, "Boss enrages under 50% HP and summons minions")
	# Boss loot is shared with the whole party
	bw.add_player("2", "Buddy", "Mage")
	var r0 := int(bw.players["2"].get("relics", 0))
	bw._award_enemy_kill(hero, boss)
	_assert(int(bw.players["2"]["relics"]) == r0 + 1, "Boss relic is shared with every living hero")
	# Lava exists on volcanic floors and hurts
	var lw := World.new()
	var lava := 0
	for sd in 8:
		lw.init_game(600 + sd)
		lw.floor_num = 71
		lw.gen_floor()
		for row in lw.grid: lava += row.count("=")
	_assert(lava > 0, "Volcanic floors generate lava pools (%d tiles)" % lava)

func test_biomes_and_light() -> void:
	var w := World.new()
	w.init_game(77)
	w.add_player("1", "A", "Ranger")
	var p: Dictionary = w.players["1"]
	var names := {}
	var bosses := {}
	for fl in range(1, 101):
		w.floor_num = fl
		while w.is_hell(fl) or w.is_void(fl): w.map_seed += 1 # Hell and the Void have their own tests
		names[w.biome_idx()] = true
		_assert_quiet(w.biome_idx() == int((fl - 1) / 10), "floor %d is in its biome" % fl)
		if fl % 10 == 5:
			w.gen_floor()
			_assert_quiet(not w.dark, "boss floors are lit")
			for e in w.enemies:
				if e["k"] == "B": bosses[str(e["name"]).replace("Ancient ", "")] = true
	_assert(names.size() == 10 and bosses.size() == 10, "Ten biomes, ten bosses (%d, %d)" % [names.size(), bosses.size()])
	w.floor_num = 101
	_assert(w.biome_name() == "T2 Damp Crypt", "The biomes come again, deeper")
	w.floor_num = 3; w.gen_floor()
	_assert(w.dark, "Floor 3 is dark")
	var unlit := 0
	for row in w.grid: unlit += row.count("b")
	_assert(unlit > 0, "Dark floors have braziers (%d)" % unlit)
	var d: Dictionary = JSON.parse_string(JSON.stringify(w.to_dict()))
	var w2 := World.new(); w2.from_dict(d)
	_assert(w2.dark, "The darkness survives saves and reaches clients")
	_assert(w.sight(p) < int(p["vis"]), "Sight is shorter in the dark")
	for y in w.h:
		var x: int = w.grid[y].find("b")
		if x < 0: continue
		for e in w.enemies: e["x"] = -50.0
		p["x"] = x + 0.5; p["y"] = y + 0.5; p["invuln"] = 9.0
		w.tick(0.02); w.tick(0.02)
		_assert(w.grid[y][x] == "B" and Vector2i(x, y) in w._lit, "Walking over a brazier lights it")
		p["x"] = w.spawn_pt.x + 0.5; p["y"] = w.spawn_pt.y + 0.5
		w.tick(0.02)
		if absi(w.spawn_pt.x - x) < 30 and absi(w.spawn_pt.y - y) < 24: _assert(w.is_tile_visible(x, y), "A lit brazier stays in sight")
		break
	var seen := [0, 0]
	for sd in 60:
		w.map_seed = sd; w.floor_num = 12; w.gen_floor()
		seen[1 if w.dark else 0] += 1
	_assert(seen[0] > 20 and seen[1] > 8, "Lit and dark floors both show up %s" % str(seen))
	# The new sight agrees with the straight line test nearly everywhere
	w.map_seed = 5; w.floor_num = 61; w.gen_floor()
	w.mutator = "Darkness"; w.update_visibility() # the short sight this check was made for (the roll of this seed changed in 5.17)
	var miss := 0; var total := 0
	for y in w.h:
		for x in w.w:
			if not w.is_tile_visible(x, y) or w._solid(w._tile(x, y)): continue
			total += 1
			if not w.has_los(p["x"], p["y"], x + 0.5, y + 0.5): miss += 1
	_assert(total > 20 and miss * 8 < total, "Nothing is seen through walls (%d of %d)" % [miss, total])

func _assert_quiet(c: bool, m: String) -> void:
	if not c: _assert(false, m)

func test_v4_inventory_and_ranking() -> void:
	var w := World.new()
	w.init_game(707)
	w.add_player("1", "Hero", "Warrior")
	var p: Dictionary = w.players["1"]
	p["gear"]["armor"]["v"] = 50
	p["inv"] = [
		{"slot": "armor", "r": "Common", "v": 1, "mods": {}, "name": "junk"},
		{"slot": "armor", "r": "Epic", "v": 99, "mods": {}, "name": "good"}
	]
	var g0: int = p["gold"]
	w.sell_junk("1")
	_assert(p["inv"].size() == 1 and p["inv"][0]["name"] == "good" and p["gold"] > g0, "Sell junk keeps upgrades and sells worse items")
	w.equip_inv_item("1", 0)
	_assert(p["gear"]["armor"]["name"] == "good" and p["inv"][0]["v"] == 50, "Equip swaps item with the equipped one")
	var dir := "user://test_rank_tmp/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(dir))
	Ranking.clear(dir)
	Ranking.submit({"run": "a", "name": "A", "cls": "Mage", "floor": 12, "lv": 9, "kills": 40, "asc": 0}, dir)
	Ranking.submit({"run": "b", "name": "B", "cls": "Rogue", "floor": 30, "lv": 20, "kills": 90, "asc": 0}, dir)
	Ranking.submit({"run": "a", "name": "A", "cls": "Mage", "floor": 8, "lv": 9, "kills": 41, "asc": 0}, dir)
	var top := Ranking.load_top(dir)
	_assert(top.size() == 2 and top[0]["run"] == "b" and int(top[1]["floor"]) == 12, "Ranking sorts by depth and keeps each run's best")
	Ranking.clear(dir)

func test_coop_revive_and_wipe() -> void:
	var w := World.new()
	w.init_game(808)
	w.enemies.clear()
	w.add_player("1", "A", "Warrior")
	w.add_player("2", "B", "Mage")
	var a: Dictionary = w.players["1"]; var b: Dictionary = w.players["2"]
	b["alive"] = false; b["hp"] = 0
	b["x"] = a["x"]; b["y"] = a["y"]
	for i in 60: w.tick(0.05)
	_assert(b["alive"] and b["hp"] > 0, "Ally standing next to a downed hero revives them")
	a["alive"] = false; b["alive"] = false
	var fl := w.floor_num
	for i in 100: w.tick(0.05)
	_assert(a["alive"] and b["alive"] and w.floor_num == fl, "Full party wipe restarts the floor instead of hanging")

func test_spawn_positions() -> void:
	var w := World.new()
	w.init_game(909)
	w.add_player("1", "A", "Warrior")
	w.add_player("2", "B", "Mage")
	var a: Dictionary = w.players["1"]; var b: Dictionary = w.players["2"]
	_assert(Vector2i(int(a["x"]), int(a["y"])) == w.spawn_pt, "First hero starts in the spawn room, not a random corner")
	_assert(Vector2(a["x"] - b["x"], a["y"] - b["y"]).length() > 0.5 and Vector2(a["x"] - b["x"], a["y"] - b["y"]).length() < 3.0, "Second hero spawns next to the first, not on top")

func test_shaman_totem() -> void:
	var w := World.new()
	w.init_game(1001)
	w.add_player("1", "S", "Shaman")
	var p: Dictionary = w.players["1"]
	for e in w.enemies: e["x"] = 1.5; e["y"] = 1.5
	w.enemies[0]["x"] = p["x"] + 2.0; w.enemies[0]["y"] = p["y"]
	w.set_input("1", 0, 0, false, false, false, true)
	w.tick(0.05)
	_assert(w.totems.size() == 1, "Shaman skill plants a Spirit Totem")
	var shots := false
	for i in 10:
		w.tick(0.05)
		for pr in w.projectiles: if pr.get("col", "") == "spirit": shots = true
	_assert(shots, "Totem shoots at a nearby enemy")
	for i in 3:
		p["skill_cd"] = 0.0; p["mp"] = 99.0
		w.set_input("1", 0, 0, false, false, false, true); w.tick(0.05)
	_assert(w.totems.size() == 2, "At most 2 totems per Shaman")

func test_floor_mutators() -> void:
	var w := World.new()
	var seen := {}
	for sd in 40:
		w.init_game(2000 + sd)
		w.floor_num = 7
		w.gen_floor()
		if w.mutator != "": seen[w.mutator] = true
	_assert(seen.size() >= 3, "Mutators show up on normal floors (%s)" % ", ".join(seen.keys()))
	w.floor_num = 15; w.gen_floor()
	_assert(w.mutator == "", "Boss floors never get a mutator")
	w.floor_num = 7; w.mutator = "Darkness"
	w.add_player("1", "A", "Ranger")
	w.update_visibility()
	var p: Dictionary = w.players["1"]
	var far := 0
	for y in w.h:
		for x in w.w:
			if w.is_tile_visible(x, y) and Vector2(x + 0.5 - p["x"], y + 0.5 - p["y"]).length() > float(p["vis"]) - 1.0: far += 1
	_assert(far == 0, "Darkness shrinks vision radius")
	var d := w.to_dict()
	var w2 := World.new(); w2.from_dict(d)
	_assert(w2.mutator == "Darkness", "Mutator syncs to clients")

func test_enemy_unstuck() -> void:
	var w := World.new()
	w.init_game(3003)
	w.add_player("1", "A", "Warrior")
	var e: Dictionary = w.enemies[0]
	e["ai"] = "chase"
	e["x"] = 0.5; e["y"] = 0.5
	w.tick(0.05)
	_assert(w._can_stand(e["x"], e["y"]), "Enemy stuck inside a wall is moved back to the floor")

func test_new_enemies() -> void:
	var w := World.new()
	w.init_game(4004)
	w.add_player("1", "A", "Warrior")
	var p: Dictionary = w.players["1"]
	w.enemies.clear()
	# Splitter Jelly splits into 2 slimes
	w._spawn_minion("J", p["x"] + 0.8, p["y"])
	w.enemies[0].erase("minion")
	w.enemies[0]["x"] = p["x"] + 0.8; w.enemies[0]["y"] = p["y"]
	w.enemies[0]["hp"] = 1
	w._hit_enemy(p, 0, 50, false, Vector2(1, 0))
	var slimes := 0
	for e in w.enemies:
		if e["k"] == "S": slimes += 1
	_assert(slimes == 2, "Splitter Jelly splits into 2 slimes")
	# Shield Knight blocks frontal hits
	w.enemies.clear()
	w._spawn_minion("N", p["x"] + 0.8, p["y"])
	var k: Dictionary = w.enemies[0]
	k["x"] = p["x"] + 0.8; k["y"] = p["y"]; k["hp"] = 1000; k["face_x"] = -1.0; k["face_y"] = 0.0
	w._hit_enemy(p, 0, 50, false, Vector2(1, 0))
	var front := 1000 - int(k["hp"])
	k["hp"] = 1000; k["face_x"] = 1.0
	w._hit_enemy(p, 0, 50, false, Vector2(1, 0))
	var back := 1000 - int(k["hp"])
	_assert(front * 3 < back, "Shield Knight blocks hits from the front (%d vs %d)" % [front, back])
	# Ember Imp explodes near you and gives no loot for suiciding
	w.enemies.clear()
	w._spawn_minion("E", p["x"] + 1.0, p["y"])
	var imp: Dictionary = w.enemies[0]
	imp["x"] = p["x"] + 1.0; imp["y"] = p["y"]
	var hp0: int = p["hp"]; var g0: int = p["gold"]
	p["invuln"] = 0.0; w.clear_awarded = true
	for i in 30: w.tick(0.05)
	_assert(w.enemies.is_empty() and p["hp"] < hp0 and p["gold"] == g0, "Ember Imp blows up, hurts, drops nothing")

func test_trial_altar() -> void:
	var found := 0
	var blocked := 0
	for sd in 40:
		var g := World.new()
		g.init_game(sd * 31 + 7)
		g.floor_num = [4, 13, 22, 33, 37, 43][sd % 6]; g.gen_floor() # the tiny first floors have few rooms
		if not g.trial.is_empty():
			found += 1
			if not g._can_stand(g.trial["x"], g.trial["y"]): blocked += 1
	_assert(found > 5 and blocked == 0, "Trial altars appear on free tiles (%d of 40 floors)" % found)
	var w := World.new()
	w.init_game(5005)
	w.add_player("1", "A", "Warrior")
	var p: Dictionary = w.players["1"]
	w.floor_num = 4; w.gen_floor()
	w.enemies.clear()
	w.trial = {"x": p["x"], "y": p["y"], "wave": 0, "chg": 0.0}
	_assert(w.stairs_unlocked(), "An untouched altar never locks the stairs")
	for i in 10: w.tick(0.05)
	_assert(not w.trial_active(), "Walking over the altar does not start it")
	for i in 20: w.tick(0.05)
	_assert(w.trial_active() and w.enemies.size() >= 2 and not w.stairs_unlocked(), "Standing on the altar starts wave 1 and locks the stairs")
	var w2 := World.new()
	w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(w2.trial_active() and w2.enemies[0].get("trial", false), "Trial survives save and load")
	var g0: int = p["gold"]; var waves := {}
	for i in 400:
		if w.trial.is_empty(): break
		waves[int(w.trial["wave"])] = true
		p["hp"] = p["max_hp"]
		for e in w.enemies: e["hp"] = 0
		w.tick(0.05)
	_assert(waves.size() == 3 and w.trial.is_empty() and w.stairs_unlocked(), "Three waves finish the trial and reopen the stairs")
	_assert(p["gold"] >= g0 + 44 and w.clear_awarded, "Trial pays gold and the floor bonus")
	for t in [[4, 3], [30, 5], [50, 5], [75, 12], [100, 20], [150, 25], [200, 30], [300, 34], [2000, 50]]:
		w.floor_num = t[0]; _assert_quiet(w.trial_waves() == t[1], "floor %d trial has %d waves (%d)" % [t[0], t[1], w.trial_waves()])
	for fl in [41, 102, 202]:
		w.floor_num = fl; w.gen_floor(); w.enemies.clear(); w.portals.clear()
		w.trial = {"x": p["x"], "y": p["y"], "wave": 0, "chg": World.TRIAL_CHARGE}
		w._trial_wave(1)
		var seen := {}; var peak := 0; var inv: int = p["inv"].size()
		for i in 4000:
			if w.trial.is_empty(): break
			seen[int(w.trial["wave"])] = true; peak = maxi(peak, w.enemies.size())
			p["hp"] = p["max_hp"]; p["alive"] = true; p["invuln"] = 1.0
			for e in w.enemies: e["hp"] = 0; e["cheat"] = true
			w.tick(0.05)
		print("  trial F%d, %d waves, at most %d enemies, %d prizes" % [fl, seen.size(), peak, p["inv"].size() - inv])
		_assert(w.trial.is_empty() and seen.size() == w.trial_waves(), "A trial on floor %d runs all its waves" % fl)
	# Floor clear XP must level up right away
	var v := World.new()
	v.init_game(6006)
	v.add_player("1", "A", "Warrior")
	var q: Dictionary = v.players["1"]
	q["xp"] = 24; v.enemies.clear(); v._check_floor_clear_bonus()
	_assert(int(q["lv"]) >= 2, "Floor clear bonus XP levels up immediately")

func test_summoner_skeletons() -> void:
	var w := World.new()
	w.init_game(7007)
	w.add_player("1", "A", "Summoner")
	var p: Dictionary = w.players["1"]
	w.enemies.clear(); w.clear_awarded = true
	for i in 8:
		p["mp"] = 20.0; p["skill_cd"] = 0.0
		w.set_input("1", 0, 0, false, false, false, true)
		w.tick(0.05)
	_assert(w.totems.size() == 6, "Summoner keeps at most 6 skeletons")
	w._spawn_minion("O", p["x"], p["y"])
	var e: Dictionary = w.enemies[0]
	e["hp"] = 500; e["atk"] = 0; e["x"] = p["x"] + 0.5; e["y"] = p["y"]
	w.set_input("1", 0, 0, false, false)
	for i in 60:
		p["invuln"] = 1.0
		w.tick(0.05)
	_assert(int(e["hp"]) < 500, "Skeletons attack enemies on their own")
	var standing := true
	for t in w.totems:
		if not w._can_stand(t["x"], t["y"]): standing = false
	_assert(standing and w.totems.size() == 6, "Skeletons stay on walkable floor")
	var v := World.new()
	v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	v.tick(0.05)
	_assert(v.totems.size() == 6, "Skeletons survive save and load")
	w.enemies.clear()
	for i in 620: w.tick(0.05)
	_assert(w.totems.size() == 6, "Summoner skeletons never crumble with time")
	_assert(w.totems.all(func(t): return int(t["mhp"]) > 0 and int(t["hp"]) <= int(t["mhp"])), "Summoner skeletons have life")
	w._spawn_minion("O", w.totems[0]["x"] + 0.3, w.totems[0]["y"])
	var brute: Dictionary = w.enemies[-1]
	brute["hp"] = 99999; brute["atk"] = 9999
	for i in 200:
		p["invuln"] = 9.0
		w.tick(0.05)
	_assert(w.totems.size() < 6, "Monsters kill Summoner minions that stand next to them")
	w.enemies.clear()
	var hurt: Dictionary = w.totems[0] if not w.totems.is_empty() else {}
	if not hurt.is_empty():
		hurt["hp"] = 1
		w.floor_num = 9; w.gen_floor(); w.floor_num = 10; w.gen_floor()
		_assert(w.totems.has(hurt) and int(hurt["hp"]) == int(hurt["mhp"]), "Summoner minions mend in the sanctuary")

func test_boss_zones() -> void:
	var w := World.new()
	w.init_game(8008)
	w.add_player("1", "A", "Warrior")
	var p: Dictionary = w.players["1"]
	w.enemies.clear(); w.clear_awarded = true
	w._spawn_enemy(Vector2i(int(p["x"]), int(p["y"])), true)
	var boss: Dictionary = w.enemies[0]
	for kind in World.BOSS_KINDS:
		w.zones.clear()
		w._boss_zones(boss, str(kind["zone"]), Vector2(1, 0))
		_assert(w.zones.size() > 0, "%s marks the ground (%s)" % [kind["name"], kind["zone"]])
	w.zones.clear(); w.enemies.clear()
	p["hp"] = p["max_hp"]; p["invuln"] = 0.0
	w._add_zone(Vector2(p["x"], p["y"]), 1.0, 0.5, 9)
	for i in 8: w._tick_zones(0.05)
	_assert(p["hp"] == p["max_hp"], "Ground attack warns before it hits")
	for i in 4: w._tick_zones(0.05)
	_assert(p["hp"] < p["max_hp"] and w.zones.is_empty(), "Ground attack hits who stays inside")
	p["hp"] = p["max_hp"]; p["invuln"] = 0.0
	w._add_zone(Vector2(p["x"], p["y"]), 1.0, 0.1, 9)
	p["x"] += 1.5
	for i in 4: w._tick_zones(0.05)
	_assert(p["hp"] == p["max_hp"], "Leaving the circle avoids the hit")
	w._add_zone(Vector2(p["x"], p["y"]), 1.0, 0.1, 9)
	w._award_enemy_kill(p, boss)
	_assert(w.zones.is_empty(), "Boss death cancels its ground attacks")

func test_layouts() -> void:
	var seen := {}
	var unreachable := 0
	var floors := 0
	for sd in 25:
		var w := World.new()
		w.init_game(sd * 53 + 11)
		w.add_player("1", "A", "Warrior")
		for fl in [3, 4, 6, 9, 14, 22, 37]:
			w.floor_num = fl; w.gen_floor()
			seen[w.layout] = int(seen.get(w.layout, 0)) + 1
			floors += 1
			var p: Dictionary = w.players["1"]
			var start := Vector2i(int(p["x"]), int(p["y"]))
			var reach := {start: true}
			var open: Array = [start]
			while not open.is_empty():
				var q: Vector2i = open.pop_back()
				for d in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
					var n: Vector2i = q + d
					if reach.has(n) or (w._solid(w._tile(n.x, n.y)) and w._tile(n.x, n.y) != "+"): continue
					reach[n] = true; open.append(n)
			var goals: Array = [Vector2i(int(w.stairs.x), int(w.stairs.y))]
			for e in w.enemies: goals.append(Vector2i(int(e["x"]), int(e["y"])))
			for it in w.items:
				if not it.get("sec", false): goals.append(Vector2i(int(it["x"]), int(it["y"])))
			if not w.trial.is_empty(): goals.append(Vector2i(int(w.trial["x"]), int(w.trial["y"])))
			for g in goals:
				if not reach.has(g): unreachable += 1
	_assert(seen.size() == 3, "Rooms, Cavern and Pillar Hall floors all appear %s" % str(seen))
	_assert(unreachable == 0, "Stairs, enemies and loot are reachable on %d floors (%d bad)" % [floors, unreachable])

func test_ultimates() -> void:
	for cls in World.CLASSES.keys():
		var w := World.new()
		w.init_game(9009)
		w.add_player("1", "A", cls)
		var p: Dictionary = w.players["1"]
		w.enemies.clear(); w.clear_awarded = true
		w._spawn_minion("O", p["x"], p["y"])
		var e: Dictionary = w.enemies[0]
		e["hp"] = 5000; e["max_hp"] = 5000; e["atk"] = 0; e["x"] = p["x"] + 0.7; e["y"] = p["y"]
		if not w._can_stand(e["x"], e["y"]): e["x"] = p["x"]
		p["ult"] = 99
		_assert(not w.cast_ult("1"), "%s ultimate needs a full bar" % cls)
		p["ult"] = 100
		_assert(w.cast_ult("1") and int(p["ult"]) == 0, "%s casts %s and spends the bar" % [cls, World.ULTS[cls]])
		for i in 60:
			p["invuln"] = 1.0
			w.tick(0.05)
		_assert(int(e["hp"]) < 5000, "%s ultimate hurts enemies" % cls)
	var v := World.new()
	v.init_game(9010)
	v.add_player("1", "A", "Paladin"); v.add_player("2", "B", "Mage")
	v.players["2"]["alive"] = false; v.players["2"]["hp"] = 0
	v.players["1"]["ult"] = 100
	v.cast_ult("1")
	_assert(v.players["2"]["alive"] and int(v.players["2"]["hp"]) > 0, "Divine Light revives a downed ally")
	v.enemies.clear(); v._spawn_minion("S", 3.0, 3.0)
	v.players["1"]["ult"] = 0
	v._hit_enemy(v.players["1"], 0, 500, false, Vector2(1, 0))
	_assert(int(v.players["1"]["ult"]) > 0, "Hits and kills charge the ultimate")

func test_endless_floors() -> void:
	var w := World.new()
	w.init_game(1234)
	w.add_player("1", "A", "Warrior")
	var last := 0
	var grows := true; var linked := true; var sane := true
	for fl in [21, 51, 101, 201, 501, 999, 1505]:
		w.floor_num = fl; w.gen_floor()
		if w.w * w.h <= last: grows = false
		last = w.w * w.h
		for e in w.enemies:
			if int(e["hp"]) <= 0 or (int(e["atk"]) <= 0 and e["k"] != "Q"): sane = false
		var p: Dictionary = w.players["1"]
		var reach := {Vector2i(int(p["x"]), int(p["y"])): true}
		var open: Array = reach.keys()
		while not open.is_empty():
			var q: Vector2i = open.pop_back()
			for d in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
				var n: Vector2i = q + d
				if reach.has(n) or (w._solid(w._tile(n.x, n.y)) and w._tile(n.x, n.y) != "+"): continue
				reach[n] = true; open.append(n)
		if not reach.has(Vector2i(int(w.stairs.x), int(w.stairs.y))): linked = false
		for e in w.enemies:
			if not e.get("grd", false) and not reach.has(Vector2i(int(e["x"]), int(e["y"]))): linked = false
	_assert(grows, "Maps keep growing up to floor 1505 (%dx%d)" % [w.w, w.h])
	_assert(linked, "Every deep floor is fully reachable")
	_assert(sane, "Enemy numbers never overflow on deep floors")
	w.floor_num = 101; w.gen_floor()
	_assert(w.need_kills < w.enemies.size() and not w.stairs_unlocked(), "Deep floors ask for %d of %d kills" % [w.need_kills, w.enemies.size()])
	w.floor_kills = w.need_kills; w.runes.clear()
	_assert(w.stairs_unlocked(), "Kill quota opens the stairs")
	w.enemies[0]["k"] = "B"
	_assert(not w.stairs_unlocked(), "A living boss keeps the stairs locked")

func test_secrets() -> void:
	var w := World.new()
	var found := 0
	var sealed := true
	for sd in 20:
		w.init_game(sd * 17 + 3); w.floor_num = 30 + sd + (1 if (30 + sd) % 10 == 0 else 0); w.gen_floor()
		for y in w.h:
			for x in w.w:
				if w.grid[y][x] == "%":
					found += 1
					if w._can_stand(x + 0.5, y + 0.5): sealed = false
	_assert(found >= 15 and sealed, "Secret vaults exist and are sealed (%d on 20 floors)" % found)
	w.init_game(5); w.add_player("1", "A", "Warrior"); w.enemies.clear()
	var p: Dictionary = w.players["1"]
	var tx := int(p["x"]) + 1; var ty := int(p["y"])
	w._set_tile(tx, ty, "%")
	p["y"] = ty + 0.5; p["x"] = tx - 0.4; p["fx"] = 1.0; p["fy"] = 0.0
	w.set_input("1", 0, 0, true, false)
	w.tick(0.05)
	_assert(w._tile(tx, ty) == ".", "Attacking a cracked wall opens it")

func test_net_state() -> void:
	var a := World.new()
	a.init_game(77)
	for i in 6: a.add_player(str(i + 1), "P%d" % i, "Mage")
	a.floor_num = 151; a.gen_floor(); a.tick(0.05)
	var b := World.new()
	b.from_dict(bytes_to_var(var_to_bytes(a.to_dict())))
	for i in 10: a.tick(0.05)
	var raw := var_to_bytes(a.to_net(true))
	b.apply_net(bytes_to_var(raw))
	_assert(b.players.size() == 6 and is_equal_approx(b.players["1"]["x"], a.players["1"]["x"]), "Client follows the light network state")
	_assert(b.enemies_left() == a.enemies_left() and b.stairs_unlocked() == a.stairs_unlocked(), "Client knows the kill quota")
	print("  net bytes floor 151: full ", var_to_bytes(a.to_dict()).compress(FileAccess.COMPRESSION_DEFLATE).size(), " light ", raw.compress(FileAccess.COMPRESSION_DEFLATE).size())

func test_roles_and_deep() -> void:
	var w := World.new()
	w.init_game(31)
	w.add_player("1", "T", "Warrior"); w.add_player("2", "H", "Cleric")
	var t: Dictionary = w.players["1"]; var c: Dictionary = w.players["2"]
	w.enemies.clear(); w.clear_awarded = true
	# Tank takes less and draws enemies
	t["max_hp"] = 1000; t["hp"] = 1000; c["max_hp"] = 1000; c["hp"] = 1000
	t["def"] = 0; c["def"] = 0
	w._damage_player(t, 100, "x"); w._damage_player(c, 100, "x")
	_assert(1000 - int(t["hp"]) < 1000 - int(c["hp"]), "Tanks take less damage")
	t["x"] = c["x"] + 1.0; t["y"] = c["y"]
	if not w.has_los(c["x"], c["y"], t["x"], t["y"]): t["x"] = c["x"]
	var ex: float = c["x"] + 0.2
	_assert(w._nearest_visible_player(ex, c["y"], 7.5) == "2", "Without taunt the closest hero is hunted")
	t["taunt_t"] = 4.0
	_assert(w._nearest_visible_player(ex, c["y"], 7.5) == "1", "Taunt pulls enemies to the tank")
	# Cleric heals
	t["hp"] = 100
	w.set_input("2", 0, 0, false, false, false, true); w.tick(0.05)
	_assert(int(t["hp"]) >= 300, "Mass Heal restores allies")
	t["hp"] = 100
	w.projectiles.append({"x": t["x"], "y": t["y"], "vx": 0.0, "vy": 0.0, "dmg": 5, "t": 1.0, "from_player": true, "pid": "2", "col": "heal"})
	w.tick(0.05)
	_assert(int(t["hp"]) >= 150, "Cleric bolts heal allies")
	# XP is shared
	var xp0: int = c["xp"] + c["lv"] * 1000
	w._spawn_minion("S", t["x"], t["y"])
	w._award_enemy_kill(t, w.enemies[0])
	_assert(c["xp"] + c["lv"] * 1000 > xp0, "Healer earns XP from the team's kills")
	# Armor cannot make anyone immortal deep down
	w.floor_num = 151
	c["def"] = 99999; c["hp"] = 1000; c["invuln"] = 0.0
	w._damage_player(c, 1000, "x")
	_assert(int(c["hp"]) <= 650, "Armor never blocks everything on deep floors")
	_assert(w.deep_heal() < 0.5, "Potions and life steal are weaker deep down")
	var solo := World.new(); solo.init_game(5); solo.add_player("1", "A", "Mage")
	var six := World.new(); six.init_game(5)
	for i in 6: six.add_player(str(i), "A", "Mage")
	_assert(is_equal_approx(solo.party_hp(), 1.0) and six.party_hp() > 3.0, "Enemies scale with the team size")

func test_runes() -> void:
	var w := World.new()
	w.init_game(77); w.add_player("1", "A", "Warrior")
	w.floor_num = 12; w.gen_floor()
	_assert(w.runes.is_empty(), "No runes on shallow floors")
	var ok := true
	for fl in [26, 51, 101, 105, 151, 205, 333, 999]:
		for sd in 3:
			w.map_seed = 100 + sd; w.floor_num = fl; w.gen_floor()
			if w.runes.size() != w.rune_count(fl): ok = false; print("rune count ", fl, " ", w.runes.size())
			# Flood fill: every rune and the stairs must be reachable
			var seen := {w.spawn_pt: true}; var q: Array = [w.spawn_pt]
			while not q.is_empty():
				var c: Vector2i = q.pop_back()
				for d in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
					var n: Vector2i = c + d
					if not seen.has(n) and not (w._solid(w._tile(n.x, n.y)) and w._tile(n.x, n.y) != "+"): seen[n] = true; q.append(n)
			for ru in w.runes:
				if not seen.has(Vector2i(int(ru["x"]), int(ru["y"]))): ok = false; print("unreachable rune F", fl)
			if not seen.has(Vector2i(int(w.stairs.x), int(w.stairs.y))): ok = false; print("unreachable stairs F", fl)
	_assert(ok, "Runes: right count, all reachable")
	w.floor_num = 205; w.gen_floor()
	var lords := 0
	for e in w.enemies: if e["k"] == "B": lords += 1
	_assert(lords == 3, "Three bosses past floor 200")
	w.floor_num = 26; w.gen_floor(); w.enemies.clear()
	_assert(not w.stairs_unlocked(), "Dark runes keep the stairs shut")
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(w2.runes_left() == 1, "Runes survive a save")
	var p: Dictionary = w.players["1"]
	p["x"] = w.runes[0]["x"]; p["y"] = w.runes[0]["y"]
	for i in 35: p["hp"] = p["max_hp"]; p["invuln"] = 1.0; w.tick(0.05)
	_assert(int(w.runes[0]["st"]) == 1 and w.enemies.size() > 0, "Standing on a rune wakes the wardens")
	w.enemies.clear(); w.tick(0.05)
	_assert(w.runes_left() == 0 and w.stairs_unlocked(), "Dead wardens light the rune and open the stairs")

func _foe(w: World, k: String, x: float, y: float) -> void:
	w._spawn_minion(k, x, y)
	w.enemies[-1]["x"] = x; w.enemies[-1]["y"] = y

func _arena(fl: int, classes: Array) -> World:
	var w := World.new(); w.init_game(88)
	for i in classes.size(): w.add_player(str(i + 1), "P%d" % i, classes[i])
	w.floor_num = fl; w.gen_floor(); w.enemies.clear(); w.runes.clear()
	var c := w.spawn_pt
	w._carve_room(Rect2i(c.x - 1, c.y - 1, 6, 3))
	w._spawn_enemy(c, true)
	var i := 0
	for p in w.players.values():
		p["x"] = c.x + 0.5 + i * 0.5; p["y"] = c.y + 0.5; p["max_hp"] = 1000; p["hp"] = 1000; i += 1
	var b: Dictionary = w.enemies[0]; b["x"] = c.x + 0.5; b["y"] = c.y + 0.5
	return w

func test_team_mechs() -> void:
	var w := _arena(25, ["Mage"])
	_assert(w.boss_mechs().is_empty(), "No team mechanics before floor 30")
	# Crush on a lone mage
	w = _arena(105, ["Mage"])
	var b: Dictionary = w.enemies[0]; var m: Dictionary = w.players["1"]
	m["x"] = b["x"] + 2.0; b["cr_t"] = 0.1; b["cr_id"] = "1"
	w._tick_crush(b, 0.2)
	_assert(int(m["hp"]) < 200 and m["alive"], "Crush almost kills a full life mage (%d)" % m["hp"])
	# Escaping
	m["hp"] = 1000; b["cr_t"] = 0.1; b["cr_id"] = "1"; m["x"] = b["x"] + 30.0
	w._tick_crush(b, 0.2)
	_assert(int(m["hp"]) == 1000, "Distance breaks the crush")
	# A tank in the path takes it
	w = _arena(105, ["Mage", "Warrior"])
	b = w.enemies[0]; m = w.players["1"]; var t: Dictionary = w.players["2"]
	t["x"] = b["x"] + 1.0; m["x"] = b["x"] + 2.0; b["cr_t"] = 0.1; b["cr_id"] = "1"
	w._tick_crush(b, 0.2)
	_assert(int(m["hp"]) == 1000 and int(t["hp"]) < 1000 and int(t["hp"]) > 600, "A tank intercepts the crush")
	# Doom: drains, healing cleanses
	m["doom_t"] = 10.0; m["doom"] = 200.0
	for i in 25: w._tick_doom(m, 0.1)
	_assert(int(m["hp"]) < 900, "Doom drains life")
	w._heal_hero(m, 250)
	_assert(float(m["doom_t"]) <= 0.0, "Healing cleanses doom")
	# Burden
	w = _arena(105, ["Mage", "Rogue", "Ranger", "Cleric"])
	var z := {"x": w.players["1"]["x"], "y": w.players["1"]["y"], "rad": 3.0}
	w._burst_soak(z)
	var all_ok := true
	for p in w.players.values():
		if int(p["hp"]) != 650: all_ok = false
		p["hp"] = 1000
	_assert(all_ok, "A shared burden is light")
	for i in [2, 3, 4]: w.players[str(i)]["x"] += 20.0
	w._burst_soak(z)
	_assert(int(w.players["1"]["hp"]) <= 100, "A burden alone is crushing")
	# Boss really uses all three through normal ticks
	w = _arena(105, ["Mage", "Warrior"])
	b = w.enemies[0]; b["max_hp"] = 9000000; b["hp"] = 9000000
	var seen := {}
	for i in 1200:
		for p in w.players.values(): p["hp"] = p["max_hp"]; p["alive"] = true
		w.players["1"]["x"] = b["x"] + 1.2 if w._can_stand(b["x"] + 1.2, b["y"]) else b["x"]; w.players["1"]["y"] = b["y"]
		w.tick(0.05)
		if float(b.get("cr_t", 0.0)) > 0.0: seen["crush"] = 1
		for p in w.players.values(): if float(p.get("doom_t", 0.0)) > 0.0: seen["doom"] = 1
		for q in w.zones: if q.get("soak", false): seen["soak"] = 1
	_assert(seen.size() == 3, "Deep boss uses crush, doom and burden %s" % str(seen.keys()))

func test_portals_reaper() -> void:
	var w := World.new(); w.init_game(12); w.add_player("1", "A", "Mage")
	w.floor_num = 12; w.gen_floor()
	_assert(w.portals.is_empty() and w.reaper.is_empty(), "No portals nor Reaper on shallow floors")
	w.floor_num = 151; w.gen_floor()
	_assert(w.portals.size() == 6, "Three portal pairs on floor 151 (%d)" % w.portals.size())
	var p: Dictionary = w.players["1"]; w.enemies.clear(); w.clear_awarded = true
	p["x"] = w.portals[0][0]; p["y"] = w.portals[0][1]
	w.tick(0.01); w.tick(0.01); w.tick(0.01)
	_assert(Vector2(p["x"] - w.portals[1][0], p["y"] - w.portals[1][1]).length() < 0.1, "A portal takes you to its pair, once")
	p["x"] += 1.0; w._tick_portal(p); p["x"] -= 1.0; w._tick_portal(p)
	_assert(Vector2(p["x"] - w.portals[0][0], p["y"] - w.portals[0][1]).length() < 0.1, "Stepping out and in brings you back")
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	w2.players["1"]["ported"] = false; w2._tick_portal(w2.players["1"]); w2.tick(0.05)
	_assert(w2.portals.size() == 6 and not w2.reaper.is_empty(), "Portals and Reaper survive a save")
	_assert(float(w.reaper["left"]) > 400.0, "A big floor gives time (%d s)" % int(w.reaper["left"]))
	w.reaper["left"] = 0.01; p["max_hp"] = 1000; p["hp"] = 1000; p["x"] = w.spawn_pt.x + 3.5; p["y"] = w.spawn_pt.y + 0.5
	for i in 200: p["invuln"] = 0.0; w._tick_reaper(0.05)
	_assert(int(p["hp"]) < 1000, "The Reaper reaches who stands still")
	var mims := 0
	for fl in range(15, 80):
		w.floor_num = fl; w.gen_floor()
		for it in w.items: if it.get("mim", false): mims += 1
	_assert(mims > 5, "Mimics exist (%d)" % mims)
	w.floor_num = 151; w.gen_floor(); w.enemies.clear()
	w._wake_mimic({"x": p["x"], "y": p["y"]})
	var bag := str(p["inv"], p["gear"])
	w._award_enemy_kill(p, w.enemies[0])
	w.pick_up_all(w._pid_of(p))
	_assert(w.enemies[0]["name"] == "Mimic" and str(p["inv"], p["gear"]) != bag, "A mimic fights and pays")

func test_milestones() -> void:
	var w := World.new(); w.init_game(5); w.add_player("1", "A", "Cleric")
	var p: Dictionary = w.players["1"]; var hp0: int = p["max_hp"]
	w.floor_num = 100; w.gen_floor(); w.floor_num = 101; w.gen_floor(); w.floor_num = 100; w.gen_floor()
	_assert(p["ms"] == [100] and int(p["max_hp"]) > hp0, "Depth trophy once per floor milestone")
	var w2 := World.new(); w2.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(w2.players["1"]["ms"].size() == 1, "Trophies survive a save")
	w.add_player("2", "Late", "Warrior")
	_assert(w.players["2"].get("ms", []) == [100], "A late joiner on a trophy floor gets it")

func test_shrine() -> void:
	var w := World.new(); w.init_game(9); w.add_player("1", "A", "Cleric"); w.add_player("2", "B", "Warrior")
	var found := 0
	for f in [60, 61, 62, 63, 64, 65]:
		w.floor_num = f; w.gen_floor()
		for it in w.items: if it["k"] == "B": found += 1
	_assert(found >= 3, "Deep floors hide secret shrines (%d)" % found)
	w.floor_num = 10; w.gen_floor(); var low := 0
	for it in w.items: if it["k"] == "B": low += 1
	_assert(low == 0, "No shrine before floor 50")
	var p: Dictionary = w.players["1"]; var q: Dictionary = w.players["2"]
	p["hp"] = 1; q["hp"] = 2; var pot: int = q["pot"]
	w.items.append({"k": "B", "x": p["x"], "y": p["y"], "v": 0, "sec": true})
	w.tick(0.05)
	_assert(q["hp"] == q["max_hp"] and q["pot"] == pot + 1, "Shrine blesses the whole party")

func test_guardians() -> void:
	var w := World.new(); w.init_game(9); w.add_player("1", "A", "Cleric")
	var g := 0; var q := 0
	for f in [151, 152, 153]:
		w.floor_num = f; w.gen_floor()
		for e in w.enemies: if e.get("grd", false): g += 1
		q += int(w._vaults.size() > 0)
	_assert(g >= 2 * q and q > 0, "Deep vaults are guarded (%d)" % g)
	w.floor_num = 60; w.gen_floor(); var lo := 0
	for e in w.enemies: if e.get("grd", false): lo += 1
	_assert(lo == 0, "No vault guards before floor 75")

func test_deep_mutators() -> void:
	var w := World.new(); w.init_game(9); w.add_player("1", "A", "Cleric")
	var shallow_deep := false; var seen := {}
	for f in range(4, 99):
		w.floor_num = f; w.gen_floor()
		if w.mutator in World.DEEP_MUTATORS: shallow_deep = true
	for f in range(101, 200):
		w.floor_num = f; w.gen_floor(); seen[w.mutator] = true
	_assert(not shallow_deep and seen.has("Brittle") and seen.has("Ironhide"), "Deep mutators only past floor 100")
	var p: Dictionary = w.players["1"]
	p["max_hp"] = 10000; w.mutator = "Brittle"; p["hp"] = 1; p["pot"] = 1; w.set_input("1", 0.0, 0.0, false, true)
	var half: int = p["hp"] - 1
	w.mutator = ""; p["hp"] = 1; p["pot"] = 1; w.set_input("1", 0.0, 0.0, false, true)
	_assert(half * 2 <= int(p["hp"]) and half > 0, "Brittle halves potions (%d vs %d)" % [half, int(p["hp"]) - 1])

func test_growth_and_rarity() -> void:
	var Items := preload("res://items.gd")
	var w := World.new(); w.init_game(77); w.add_player("1", "A", "Warrior")
	# Floors and fights grow little by little
	var smooth := true; var area := 0
	for fl in range(1, 300):
		if w.is_safe_floor(fl): continue
		var sz := w.floor_size(fl); var a := sz.x * sz.y
		if area > 0 and (a < area or a > area * 1.25): smooth = false
		area = a
	_assert(smooth and w.floor_size(1).x < 36, "Floors start small and grow with no jumps")
	var first := 0; var deep := 0; var paths := true
	for s in 12:
		w.map_seed = 500 + s
		w.floor_num = 1; w.gen_floor(); first += w.need_kills
		if w.need_kills < 2: paths = false
		w.floor_num = 18; w.gen_floor(); deep += w.need_kills
	_assert(first / 12 <= 8 and deep > first * 2 and paths, "Floor 1 asks for %d kills, floor 18 for %d" % [first / 12, deep / 12])
	# The odds are real odds
	var good := true
	for src in Items.SOURCES:
		for fl in [1, 10, 25, 50, 100, 500]:
			var o := Items.odds(src, fl); var sum := 0.0
			for i in 7:
				sum += o[i]
				if o[i] > 0.0 and fl < Items.FIRST_FLOOR[i]: good = false
				if i > 0 and src == "enemy" and o[i] > o[i - 1]: good = false
			if absf(sum - 1.0) > 0.001: good = false
	_assert(good, "Every source has honest odds and each rarity is rarer than the last")
	w.mutator = ""; w.floor_num = 30; w.rng.seed = 4
	var drops := 0; var fancy := 0
	for _i in 4000:
		w.players["1"]["inv"] = []
		if w._try_gear_drop(w.players["1"], "enemy"): drops += 1
	for _i in 4000:
		if Items.pick(Items.odds("enemy", 30), w.rng.randf()) >= 4: fancy += 1
	_assert(drops > 60 and drops < 145 and fancy < 60, "Enemies rarely drop gear (%d of 4000)" % drops)
	for k in Items.KINDS:
		if Items.NAMES[k].size() != Items.RARITIES.size() or not Items.POWERS.has(k) or not Items.ROW.has(k): good = false
		if Items.slot_of(k) == "weapon" and not World.WEAPONS.has(k): good = false
	for wk in World.WEAPONS:
		if not wk in Items.KINDS: good = false
	for c in World.CLASSES:
		for wk in World.WEAPONS:
			if (wk in World.CLASS_WEAPONS[c]) != Items.favors(wk, c): good = false
		for s in Items.SLOTS:
			if s != "weapon" and Items.kinds_for(s, c).is_empty(): good = false
	_assert(good and Items.KINDS.size() >= 34, "The catalog covers every kind of gear (%d items)" % (Items.KINDS.size() * 7))
	# Gear of another class never drops
	var own := true
	for c in World.CLASSES:
		var hero := {"name": "t", "cls": c, "x": 1.0, "y": 1.0, "inv": [], "gold": 0, "gear": w._default_gear(c)}
		for _i in 300:
			hero["inv"] = []
			w._roll_gear_drop(hero, "boss")
			for it in hero["inv"] + hero["gear"].values():
				if int(it.get("v", 0)) > 0 and not Items.can_use(Items.kind_of(it), c): own = false
	_assert(own, "Nobody finds gear of another class")
	var pw: Dictionary = w.players["1"]
	pw["gear"]["neck"] = w.make_item("neck", 2, "Mage", "Amulet")
	_assert(w.gpow(pw, "Amulet") == 2 and Items.power("Amulet", 1) == 0 and Items.power("Amulet", 6) == 12, "A Rare Hunter's Eye points to the last 2 enemies")
	pw["gear"]["neck"] = w._empty("neck")
	_assert(w.gpow(pw, "Amulet") == 0, "No amulet, no arrows")
	# Powers
	var p: Dictionary = w.players["1"]
	p["gear"]["armor"] = {"slot": "armor", "r": "Legendary", "v": 1, "mods": {}, "name": "x"}
	p["hp"] = 5; p["invuln"] = 0.0; w._damage_player(p, 99999, "t")
	_assert(p["alive"] and int(p["hp"]) == maxi(1, int(p["max_hp"]) * 20 / 100), "Phoenix armor saves once")
	p["invuln"] = 0.0; w._damage_player(p, 99999, "t")
	_assert(not p["alive"], "and only once per floor")
	p["alive"] = true; p["hp"] = 5
	p["gear"]["weapon"] = {"slot": "weapon", "wt": "Axe", "r": "Ancient", "v": 1, "mods": {}, "name": "x"}
	var foe := {"k": "O", "hp": 10, "max_hp": 100}
	_assert(w._weapon_power(p, foe, "Axe", 70, 100, false) == 170 and w._weapon_power(p, {"k": "O", "hp": 90, "max_hp": 100}, "Axe", 70, 100, false) == 100, "Executioner only hurts the weak more")
	w.enemies.clear(); w._spawn_minion("O", p["x"], p["y"]); w._spawn_minion("O", p["x"], p["y"])
	for e in w.enemies: e["x"] = p["x"]; e["y"] = p["y"]; e["max_hp"] = 5000; e["hp"] = 5000
	p["gear"]["weapon"]["wt"] = "Bow"
	w._hit_enemy(p, 0, 50, false, Vector2.RIGHT)
	_assert(int(w.enemies[1]["hp"]) < 5000, "Ricochet reaches a second enemy")
	p["gear"]["ring"] = {"slot": "ring", "r": "Mythic", "v": 1, "mods": {}, "name": "x"}; p["ult"] = 0
	for _i in 20: w._charge_ult(p, 1)
	_assert(int(p["ult"]) in [26, 27], "Resonance charges the ultimate faster (%d)" % int(p["ult"]))

func test_catacombs() -> void:
	var w := World.new(); w.init_game(9); w.add_player("1", "A", "Cleric")
	var n := 0; var ok := true; var low := false
	for f in range(3, 60):
		if w._pick_layout() == "Catacombs": low = true
		w.floor_num = f
	for f in range(61, 160):
		w.floor_num = f; w.gen_floor()
		if w.layout != "Catacombs": continue
		n += 1
		var p: Dictionary = w.players["1"]
		var reach := {Vector2i(int(p["x"]), int(p["y"])): true}; var open: Array = reach.keys()
		while not open.is_empty():
			var q: Vector2i = open.pop_back()
			for d in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
				var m: Vector2i = q + d
				if reach.has(m) or (w._solid(w._tile(m.x, m.y)) and w._tile(m.x, m.y) != "+"): continue
				reach[m] = true; open.append(m)
		if not reach.has(Vector2i(int(w.stairs.x), int(w.stairs.y))): ok = false
	_assert(n > 0 and ok and not low, "Catacombs only deep and always connected (%d)" % n)

func _walled(w: World) -> void:
	# A closed room split by a wall: the only way around is over the top
	var rows := ["####################", "#..................#", "#..................#", "#........#.........#", "#........#.........#",
		"#........#.........#", "#........#.........#", "#........#.........#", "#........#.........#", "####################"]
	w.w = 20; w.h = rows.size(); w.grid = PackedStringArray(rows); w.is_safe = false
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h)
	w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w.totems.clear(); w.projectiles.clear(); w.need_kills = 999999
	w.stairs = Vector2(18.5, 8.5); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}

func test_spells() -> void:
	var Sp := load("res://spells.gd")
	var Act := load("res://actors.gd")
	var icons := true
	for cls in World.CLASSES.keys():
		var w := World.new(); w.init_game(5); w.add_player("1", "A", cls)
		_walled(w)
		var p: Dictionary = w.players["1"]
		p["x"] = 3.5; p["y"] = 2.5; p["fx"] = 1.0; p["fy"] = 0.0; p["lv"] = 1
		p["mp"] = 999.0; p["max_mp"] = 999.0
		_assert_quiet(not w.cast_spell("1", 0), "%s spell 1 is locked at level 1" % cls)
		p["lv"] = 30
		for i in Sp.N:
			var sp: Array = Sp.of(cls)[i]
			if not Act.CELL.has(str(sp[3])): icons = false; print("  missing icon ", sp[3])
			w.enemies.clear(); _foe(w, "O", 5.0, 2.5)
			var e: Dictionary = w.enemies[0]; e["max_hp"] = 9000; e["hp"] = 9000; e["zz"] = false
			p["mp"] = 999.0
			var mp := float(p["mp"])
			var ok := w.cast_spell("1", i)
			_assert(ok and float(p["mp"]) < mp and float(Sp.cds(p)[i]) > 0.0, "%s casts %s" % [cls, sp[0]])
			_assert_quiet(not w.cast_spell("1", i), "%s %s waits for its cooldown" % [cls, sp[0]])
			for _k in 60:
				w.tick(0.05); p["hp"] = p["max_hp"]
			_assert_quiet(int(p.get("spell_last", -1)) == i and float(p.get("chan_t", 0.0)) == 0.0, "%s %s goes off" % [cls, sp[0]])
			p["hp"] = p["max_hp"]; p["x"] = 3.5; p["y"] = 2.5; p["alive"] = true
	_assert(icons, "Every spell has an icon")
	# A few spells, checked one by one
	var w := World.new(); w.init_game(6); w.add_player("1", "M", "Mage"); _walled(w)
	var m: Dictionary = w.players["1"]; m["x"] = 3.5; m["y"] = 2.5; m["lv"] = 10; m["mp"] = 99.0
	_foe(w, "O", 5.0, 2.5); w.enemies[0]["hp"] = 900; w.enemies[0]["max_hp"] = 900
	w.cast_spell("1", 0)
	_assert(float(w.enemies[0].get("stun_t", 0.0)) > 1.0, "Frost Nova freezes")
	var ex: float = w.enemies[0]["x"]
	for _k in 10: w.tick(0.05)
	_assert(absf(float(w.enemies[0]["x"]) - ex) < 0.01, "A frozen enemy does not move")
	m["fx"] = 1.0; m["fy"] = 0.0; var mx: float = m["x"]
	w.cast_spell("1", 1) # Flame Wave took the place of Blink in 5.24.0
	var fl: Array = w.totems.filter(func(t): return t.get("kind", "") == "fire")
	_assert(fl.size() == 4 and float(m["x"]) == mx, "Flame Wave lays four fires ahead and the Mage stays put")
	var wall_ok := true
	for f in fl: wall_ok = wall_ok and w._can_stand(f["x"], f["y"])
	_assert(wall_ok, "Flame Wave never burns inside a wall")
	w = World.new(); w.init_game(6); w.add_player("1", "S", "Summoner"); w.add_player("2", "C", "Cleric"); _walled(w)
	var s: Dictionary = w.players["1"]; var c: Dictionary = w.players["2"]
	for q in [s, c]: q["lv"] = 10; q["mp"] = 99.0; q["x"] = 3.5; q["y"] = 2.5; q["max_hp"] = 100; q["hp"] = 100; q["def"] = 0
	w.cast_spell("1", 1)
	var before := int(s["hp"])
	w._damage_player(s, 10, "x")
	_assert(int(s["hp"]) == before and int(s["bone"]) > 0, "Bone Shield absorbs the blow")
	w.cast_spell("2", 2)
	c["invuln"] = 0.0
	w._damage_player(c, 500, "x")
	_assert(c["alive"] and int(c["hp"]) == 1, "Guardian Angel saves from a deadly blow")
	w = World.new(); w.init_game(6); w.add_player("1", "R", "Rogue"); _walled(w)
	var r: Dictionary = w.players["1"]; r["lv"] = 10; r["mp"] = 99.0; r["x"] = 3.5; r["y"] = 2.5
	_foe(w, "O", 5.0, 2.5)
	_assert(w._nearest_visible_player(5.0, 2.5, 7.5) == "1", "Enemies see the rogue")
	w.cast_spell("1", 1)
	_assert(w._nearest_visible_player(5.0, 2.5, 7.5) == "", "Smoke Bomb hides the rogue")
	w = World.new(); w.init_game(6); w.add_player("1", "R", "Ranger"); _walled(w)
	var g: Dictionary = w.players["1"]; g["lv"] = 10; g["mp"] = 99.0; g["x"] = 2.5; g["y"] = 2.5; g["fx"] = 1.0; g["fy"] = 0.0
	for x in [5.0, 6.5, 8.0]: _foe(w, "S", x, 2.5)
	for e in w.enemies: e["hp"] = 900; e["max_hp"] = 900; e["spd"] = 0.0
	w.cast_spell("1", 1)
	for _k in 20: w.tick(0.05)
	var hurt := 0
	for e in w.enemies: if int(e["hp"]) < 900: hurt += 1
	_assert(hurt == 3, "Piercing Shot goes through every enemy (%d)" % hurt)

func test_enemies_find_the_way() -> void:
	var w := World.new(); w.init_game(8); w.add_player("1", "A", "Warrior"); _walled(w)
	var p: Dictionary = w.players["1"]
	p["x"] = 12.5; p["y"] = 6.5; p["max_hp"] = 99999; p["hp"] = 99999
	_foe(w, "O", 6.5, 6.5)
	var e: Dictionary = w.enemies[0]; e["ai"] = "chase"; e["spd"] = 2.0; e["zz"] = false
	_assert(not w.has_los(e["x"], e["y"], p["x"], p["y"]), "The wall hides the hero")
	e["hunt"] = "1"; e["hunt_t"] = 12.0
	var t := 0.0
	while t < 12.0 and Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() > 1.2:
		w.tick(0.05); t += 0.05
	_assert(t < 12.0, "An enemy that saw you walks around the wall to reach you (%.1f s)" % t)
	# The straight way is blocked by a corner: it still gets there
	w = World.new(); w.init_game(8); w.add_player("1", "A", "Warrior"); _walled(w)
	p = w.players["1"]; p["x"] = 11.5; p["y"] = 1.5; p["max_hp"] = 99999; p["hp"] = 99999
	_foe(w, "O", 7.5, 3.5)
	e = w.enemies[0]; e["ai"] = "chase"; e["spd"] = 2.0; e["zz"] = false
	t = 0.0
	while t < 10.0 and Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() > 1.2:
		w.tick(0.05); t += 0.05
	_assert(t < 10.0 and t > 0.5, "A chasing enemy does not stick to a corner (%.1f s)" % t)
	# The first one to see you calls the others
	w = World.new(); w.init_game(8); w.add_player("1", "A", "Warrior"); _walled(w)
	p = w.players["1"]; p["x"] = 3.5; p["y"] = 2.5; p["max_hp"] = 99999; p["hp"] = 99999
	_foe(w, "G", 6.5, 2.5); _foe(w, "G", 7.5, 7.5)
	for o in w.enemies: o["zz"] = false
	w.tick(0.05)
	_assert(float(w.enemies[1].get("hunt_t", 0.0)) > 0.0, "A goblin that sees you warns its friend")

func test_two_doors() -> void:
	var w := World.new(); w.init_game(8); w.add_player("1", "A", "Warrior"); _walled(w)
	var p: Dictionary = w.players["1"]
	for y in w.h: # a corridor with two doors in a row
		if y != 5: for x in [3, 4, 5, 6]: w._set_tile(x, y, "#")
	w._set_tile(4, 5, "+"); w._set_tile(5, 5, "+")
	p["x"] = 3.5; p["y"] = 5.5; p["fx"] = 1.0; p["fy"] = 0.0
	w.use_door("1")
	_assert(w._tile(4, 5) == "/", "The first door opens")
	p["x"] = 4.5
	_assert(w.door_near(p) == Vector2i(5, 5), "Inside it, the second one is offered")
	w.use_door("1")
	_assert(w._tile(5, 5) == "/", "The second door opens too")
	var rows := 0
	for sd in 25:
		w.map_seed = sd; w.floor_num = 1 + sd * 3; w.gen_floor()
		for y in w.h: for x in w.w:
			if w._tile(x, y) == "+" and (w._tile(x + 1, y) == "+" or w._tile(x, y + 1) == "+"): rows += 1
	_assert(rows == 0, "New floors never get two doors together (%d)" % rows)

func test_speed_limit() -> void:
	for cls in World.CLASSES.keys():
		var w := World.new(); w.init_game(8); w.add_player("1", "A", cls)
		var p: Dictionary = w.players["1"]
		w.is_safe = true; p["gold"] = 999999
		for _i in 60: w.buy_upgrade("1", 4)
		_assert(float(p["spd"]) <= w.spd_cap(p) + 0.001, "%s cannot buy more speed than %.2f" % [cls, w.spd_cap(p)])
	var w := World.new(); w.init_game(8); w.add_player("1", "A", "Warrior")
	w.players["1"]["spd"] = 12.0
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(float(v.players["1"]["spd"]) <= v.spd_cap(v.players["1"]) + 0.001, "Old saves come under the speed limit")

func test_hell() -> void:
	var w := World.new(); w.init_game(1); w.add_player("1", "A", "Warrior")
	var n := 0
	for sd in 400:
		w.map_seed = sd
		_assert_quiet(not w.is_hell(50) and not w.is_hell(41) and not w.is_hell(60), "no Hell before 51 or in sanctuaries")
		if w.is_hell(71): n += 1
		for fl in range(71, 80): _assert_quiet(w.is_hell(fl) == w.is_hell(71), "Hell takes the nine floors")
	_assert(n > 3 and n < 26, "Hell is rare, about 3 in 100 stretches (%d of 400)" % n)
	while not w.is_hell(71): w.map_seed += 1
	w.floor_num = 72; w.gen_floor()
	_assert(w.biome_idx() == World.HELL and not w.dark, "Floor 72 is the " + w.biome_name())
	var odd := w.enemies.filter(func(e): return not str(e["k"]) in World.HELL_POOL and not str(e["k"]) in ["Q", "B"])
	_assert(odd.size() < w.enemies.size() / 4.0, "Only demons live there (%d others of %d)" % [odd.size(), w.enemies.size()])
	w.floor_num = 79; w.gen_floor()
	var b: Array = w.enemies.filter(func(e): return e["k"] == "B")
	_assert(b.size() == 1 and str(b[0]["name"]).contains("Malgoroth") and not w.stairs_unlocked(), "The Archdemon guards the end of Hell")
	for _k in 40: w.players["1"]["hp"] = w.players["1"]["max_hp"]; w.tick(0.05)
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.biome_idx() == World.HELL, "Hell survives saves and reaches clients")

func test_void() -> void:
	var w := World.new(); w.init_game(1); w.add_player("1", "A", "Warrior")
	var counts := {}
	for m in ["TRIAL", "HARD", "ENDLESS", "DAILY"]:
		w.mode = m; var n := 0; var both := 0
		for sd in 2000:
			w.map_seed = sd
			_assert_quiet(not w.is_void(51) and not w.is_void(71) and not w.is_void(79) and not w.is_void(80) and not w.is_void(90), "no Void before 81 or in sanctuaries")
			for fl in range(82, 90): _assert_quiet(w.is_void(fl) == w.is_void(81), "the Void takes the nine floors")
			if w.is_void(81): n += 1
			if w.is_void(81) and w.is_hell(81): both += 1
		counts[m] = n
		_assert_quiet(both == 0, "Hell and the Void never share a stretch")
	_assert(counts["DAILY"] == 0 and counts["TRIAL"] == 0, "The Daily and the Trial never open the Void")
	for m in ["HARD", "ENDLESS"]:
		_assert(counts[m] > 8 and counts[m] < 40, "%s: the Void is 1%% of the stretches (%d of 2000)" % [m, counts[m]])
	# Hard keeps its half of Hell, the Void stays 3% and takes its stretch first
	w.mode = "ENDLESS"; w.map_seed = 1
	while not w.is_void(81): w.map_seed += 1
	w.floor_num = 82; w.gen_floor()
	_assert(w.biome_idx() == World.VOID and w.dark and w.biome_name().contains("Void"), "Floor 82 is %s, pitch black" % w.biome_name())
	var odd := w.enemies.filter(func(e): return not str(e["k"]) in World.VOID_POOL and not str(e["k"]) in ["Q", "B"])
	_assert(odd.size() < w.enemies.size() / 4.0, "Only things of the dark live there (%d others of %d)" % [odd.size(), w.enemies.size()])
	var braz := 0
	for row in w.grid: braz += row.count("b") + row.count("B")
	_assert(braz >= 3, "The Void has braziers in its rooms (%d)" % braz)
	# Same floor of a normal and a Hell stretch, to compare
	var e_void: Array = w.enemies.filter(func(e): return e["k"] == "Z" and str(e["affix"]) == "" and int(e.get("rk", 0)) == 0)
	var h := World.new(); h.init_game(1); h.add_player("1", "A", "Warrior")
	while not h.is_hell(81): h.map_seed += 1
	h.floor_num = 82; h.gen_floor()
	var e_hell: Array = h.enemies.filter(func(e): return e["k"] == "Z" and str(e["affix"]) == "" and int(e.get("rk", 0)) == 0)
	if not e_void.is_empty() and not e_hell.is_empty():
		_assert(int(e_void[0]["atk"]) > int(e_hell[0]["atk"]), "A Void Stalker of the Void hits harder than one of Hell (%d vs %d)" % [e_void[0]["atk"], e_hell[0]["atk"]])
	# The dark pulse: away from light it hurts, in the light it does not
	var p: Dictionary = w.players["1"]
	w.enemies.clear(); w._lit.clear()
	p["hp"] = p["max_hp"]; w.void_t = 0.01
	w.tick(0.05)
	_assert(int(p["hp"]) < int(p["max_hp"]), "The Void pulse hurts in the dark (%d of %d)" % [p["hp"], p["max_hp"]])
	p["hp"] = p["max_hp"]; w._lit.append(Vector2i(int(p["x"]), int(p["y"]))); w.void_t = 0.01
	w.tick(0.05)
	_assert(int(p["hp"]) == int(p["max_hp"]), "A lit brazier keeps the pulse away")
	# No rest healing, potions half
	w._lit.clear(); w.void_t = 99.0
	p["hp"] = int(p["max_hp"]) / 2; var hp0 := int(p["hp"])
	for _k in 40: w.tick(0.05)
	_assert(int(p["hp"]) == hp0, "Nothing heals you at rest in the Void")
	# Every floor of the Void has two lords (up to four with six heroes), in a big starlit arena
	var VR := load("res://voidrealm.gd")
	_assert(VR.boss_count(1) == 2 and VR.boss_count(3) == 3 and VR.boss_count(6) == 4, "x5/x9: 2 lords, 3 from 3 heroes, 4 from 5")
	_assert(VR.boss_count(1, false) == 1 and VR.boss_count(4, false) == 2, "Other Void floors: 1 lord, 2 from 4 heroes")
	w.floor_num = 85; w.gen_floor()
	_assert(w.is_boss_floor(82) and w.is_boss_floor(85) and w.is_boss_floor(89), "Every Void floor has its lords")
	w.floor_num = 82; w.gen_floor()
	var b82: Array = w.enemies.filter(func(e): return e["k"] == "B")
	var ar82: Vector2i = w.void_arena(82); var ar85: Vector2i = w.void_arena(85)
	_assert(b82.size() == 1 and ar85.x * ar85.y > ar82.x * ar82.y and ar82.x >= 30, "Floor 82 has one lord in its own arena, x5 a bigger one (%dx%d vs %dx%d)" % [ar82.x, ar82.y, ar85.x, ar85.y])
	var arena_floor := 0
	for y in w.grid.size(): arena_floor += w.grid[y].substr(w.w - ar82.x - 2, ar82.x).count(".") + w.grid[y].substr(w.w - ar82.x - 2, ar82.x).count("*")
	_assert(arena_floor > ar82.x * ar82.y * 0.6, "The arena is carved east of the rooms (%d tiles)" % arena_floor)
	var solo_hp := int(b82[0]["max_hp"])
	var w4 := World.new(); w4.init_game(1); w4.mode = "ENDLESS"; w4.map_seed = w.map_seed
	for i in 6: w4.add_player(str(i + 1), "H%d" % i, "Warrior")
	w4.floor_num = 82; w4.gen_floor()
	var b6: Array = w4.enemies.filter(func(e): return e["k"] == "B")
	_assert(b6.size() == 2 and int(b6[0]["max_hp"]) > solo_hp * 10, "Six heroes: 2 lords, each with over 10x the solo life (%d vs %d)" % [b6[0]["max_hp"], solo_hp])
	w.floor_num = 85; w.gen_floor()
	var b: Array = w.enemies.filter(func(e): return e["k"] == "B")
	_assert(b.size() == 2 and b.all(func(e): return int(e["bk"]) >= World.VOID_WARDEN) and int(b[0]["bk"]) != int(b[1]["bk"]), "Two different Void lords on floor 85 (%s)" % [b.map(func(e): return e["name"])])
	var stars := 0
	for row in w.grid: stars += row.count("*")
	_assert(stars >= 6, "Stars light the boss arena (%d)" % stars)
	_assert(w.enemies.size() >= 40, "The Void is crowded (%d things)" % w.enemies.size())
	var warden_hp := int(b[0]["max_hp"])
	# a lord calls its own servants
	var lord: Dictionary = b[0]; var Lr: Dictionary = VR.LORDS[VR.lord_of_bk(int(lord["bk"]))]
	w.enemies = w.enemies.filter(func(e): return e["k"] == "B")
	var pp: Dictionary = w.players["1"]; pp["x"] = lord["x"] + 2.0; pp["y"] = lord["y"]
	for _k in 200: pp["hp"] = pp["max_hp"]; pp["invuln"] = 9.0; w.tick(0.05)
	_assert(w.enemies.any(func(e): return str(e["k"]) == str(Lr["minion"])), "%s calls its %s" % [lord["name"], VR.DEFS[Lr["minion"]]["name"]])
	# servants drop their lord's Essence, lords drop Essences for everyone
	p["ve"] = {}
	var serv: Array = w.enemies.filter(func(e): return str(e["k"]) == str(Lr["minion"]))
	for _k in 30:
		var sv: Dictionary = serv[0].duplicate(); sv["id"] = 90000 + _k
		w._award_enemy_kill(p, sv)
	for l in w.items.filter(func(x): return x.get("k", "") == "VE"): w.items.erase(l); load("res://loot.gd").give(w, p, l)
	var li: int = VR.lord_of_bk(int(lord["bk"]))
	_assert(int(p["ve"].get(str(li), 0)) >= 5, "Servants drop the Essence of their lord (%d of 30)" % int(p["ve"].get(str(li), 0)))
	# the Void forge: Ancient piece + 5 Essences
	var anc: Dictionary = w.make_item("weapon", 6, "Warrior", "Sword")
	p["inv"] = [anc]; p["gold"] = 999999999
	_assert(w.can_void(p, anc, li), "An Ancient piece and 5 Essences can go to the Void forge")
	var v0 := int(anc.get("v0", anc["v"]))
	w.void_infuse("1", 0, li)
	var vi: Dictionary = p["inv"][0]
	_assert(str(vi["r"]) == "Void" and int(vi.get("v0", vi["v"])) > v0 and int(vi.get("ess", -1)) == li, "The piece comes out Void and stronger (%s)" % vi["name"])
	w.floor_num = 89; w.gen_floor()
	b = w.enemies.filter(func(e): return e["k"] == "B")
	b.sort_custom(func(x, y): return int(x["bk"]) == World.VOID_LORD)
	_assert(b.size() == 2 and str(b[0]["name"]).contains("Nhal'Zeth") and not w.stairs_unlocked(), "Nhal'Zeth and another lord guard the end of the Void")
	var w6 := World.new(); w6.init_game(6); w6.mode = "ENDLESS"; w6.map_seed = w.map_seed
	for i in 6: w6.add_player(str(i + 1), "H%d" % i, "Warrior")
	w6.floor_num = 85; w6.gen_floor()
	_assert(w6.enemies.filter(func(e): return e["k"] == "B").size() == 4, "Six heroes face four lords")
	while not h.is_hell_end(89): h.map_seed += 1
	h.floor_num = 89; h.gen_floor()
	var arch: Array = h.enemies.filter(func(e): return e["k"] == "B")
	_assert(int(b[0]["max_hp"]) > int(arch[0]["max_hp"]) and int(b[0]["atk"]) > int(arch[0]["atk"]), "Nhal'Zeth is stronger than the Archdemon (%d/%d vs %d/%d)" % [b[0]["max_hp"], b[0]["atk"], arch[0]["max_hp"], arch[0]["atk"]])
	_assert(int(b[0]["max_hp"]) > warden_hp, "The lord of the Void is stronger than the others")
	p["hp"] = p["max_hp"]
	for _k in 40: p["hp"] = p["max_hp"]; w.tick(0.05)
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.biome_idx() == World.VOID, "The Void survives saves and reaches clients")
	# Killing the lord pays a Soul Ember for sure
	w.ember_out.clear(); w.items.clear()
	w._award_enemy_kill(p, b[0])
	_assert(w.items.filter(func(x): return x.get("k", "") == "VE").size() >= 2, "A lord drops Essences")
	_assert(w.ember_out.any(func(x): return str(x[2]).contains("Unmaker")), "Nhal'Zeth always pays a Soul Ember")
	_assert(w.stat(p, "unmaker") == 1 and w.stat(p, "unmaker_solo") == 1, "The Void lord counts for its achievements")

func test_minions() -> void:
	var Sp := load("res://spells.gd")
	var w := World.new(); w.init_game(6); w.add_player("1", "S", "Summoner"); _walled(w)
	var p: Dictionary = w.players["1"]; p["lv"] = 30; p["x"] = 3.5; p["y"] = 2.5; p["fx"] = 1.0; p["fy"] = 0.0
	for mk in [[0, "archer"], [3, "golem"], [4, "demon"]]:
		w.totems.clear(); w.enemies.clear(); p["mp"] = 999.0; p["sp_cd"] = []
		_foe(w, "O", 6.0, 2.5); var e: Dictionary = w.enemies[0]; e["hp"] = 99999; e["max_hp"] = 99999
		w.cast_spell("1", mk[0])
		_assert_quiet(Sp.cast_time(p, mk[0]) == 0.0 or w.totems.is_empty(), "%s takes time to come" % mk[1])
		for _k in 140: p["hp"] = p["max_hp"]; w.tick(0.05)
		_assert(w.totems.size() >= 1 and str(w.totems[0]["mk"]) == mk[1] and int(e["hp"]) < 99999, "The %s fights for the summoner" % mk[1])

func test_mouse_aim() -> void:
	var w := World.new(); w.init_game(8); w.add_player("1", "A", "Warrior"); _walled(w)
	var p: Dictionary = w.players["1"]; p["x"] = 4.5; p["y"] = 2.5; p["hp"] = 900; p["max_hp"] = 900
	_foe(w, "T", 5.4, 2.5); var e: Dictionary = w.enemies[0]; e["hp"] = 900; e["max_hp"] = 900; e["atk"] = 0; e["spd"] = 0.0
	w.set_input("1", -1.0, 0.0, true, false, false, false, Vector2(0.9, 0.0))
	w.tick(0.02)
	_assert(int(e["hp"]) < 900 and float(p["x"]) < 4.5, "Walking away from an enemy still hits where the mouse points")
	_assert(float(p["fx"]) > 0.9, "The hero keeps looking at the mouse")
	var x0: float = p["x"]
	w.set_input("1", -1.0, 0.0, false, false, true, false, Vector2(0.9, 0.0))
	for _k in 5: w.tick(0.03)
	_assert(float(p["x"]) < x0 - 0.5, "The dash follows the feet, not the mouse")
	# Keyboard only: the blow finds the enemy right behind
	p["x"] = 4.5; p["cd"] = 0.0; p["dash_t"] = 0.0; e["hp"] = 900; e["x"] = 5.4; e["y"] = 2.5
	w.set_input("1", -1.0, 0.0, true, false); w.tick(0.02)
	_assert(int(e["hp"]) < 900, "With only the keyboard the blow turns to the enemy next to you")
	# A shot goes to the mouse
	w = World.new(); w.init_game(8); w.add_player("1", "A", "Ranger"); _walled(w)
	p = w.players["1"]; p["x"] = 4.5; p["y"] = 4.5
	w.set_input("1", 1.0, 0.0, true, false, false, false, Vector2(0.0, -3.0)); w.tick(0.02)
	_assert(w.projectiles.size() == 1 and float(w.projectiles[0]["vy"]) < -5.0 and absf(float(w.projectiles[0]["vx"])) < 0.1, "Arrows fly to the mouse while running sideways")
	# Spells land on the cursor
	p["lv"] = 30; p["mp"] = 100.0; w.projectiles.clear()
	w.set_input("1", 0.0, 0.0, false, false, false, false, Vector2(2.0, 0.0)); w.cast_spell("1", 2)
	var rain: Array = w.totems.filter(func(t): return t.get("kind", "") == "rain")
	_assert(rain.size() == 1 and absf(float(rain[0]["x"]) - 6.5) < 0.3, "Rain of Arrows falls on the cursor")

func test_fury() -> void:
	var w := World.new(); w.init_game(8); w.add_player("1", "A", "Warrior"); _walled(w)
	var p: Dictionary = w.players["1"]; p["x"] = 4.5; p["y"] = 2.5; p["hp"] = 900; p["max_hp"] = 900; p["lv"] = 30
	_assert(float(p["mp"]) == 0.0 and float(p["max_mp"]) == 100.0, "Fury starts empty")
	for _k in 60: w.tick(0.05)
	_assert(float(p["mp"]) == 0.0, "Fury never comes alone")
	_assert(not w.cast_spell("1", 0), "No fury, no spell")
	_foe(w, "T", 5.4, 2.5); var e: Dictionary = w.enemies[0]; e["hp"] = 90000; e["max_hp"] = 90000; e["atk"] = 0; e["spd"] = 0.0
	var secs := 0.0
	while not w.fury_full(p) and secs < 30.0:
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(0.9, 0.0)); w.tick(0.02); secs += 0.02
	_assert(secs > 3.0 and secs < 12.0, "Hitting fills the fury (%.1f s)" % secs)
	w._grant_xp(p, 99999)
	_assert(float(p["max_mp"]) == 100.0, "Levels do not change the fury bar")
	_assert(w.cast_spell("1", 0) and float(p["mp"]) == 80.0, "A spell spends fury")
	w.set_input("1", 0.0, 0.0, false, false)
	w.enemies.clear()
	for _k in 300: w.tick(0.1)
	_assert(float(p["mp"]) == 80.0, "Fury stays until it is spent")
	p["mp"] = 25.0; p["max_mp"] = 70.0
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(float(v.players["1"]["max_mp"]) == 100.0, "Old saves learn fury")
	w.add_player("2", "M", "Mage")
	_assert(not w.uses_fury(w.players["2"]) and float(w.players["2"]["mp"]) > 0.0, "A mage still has mana")

func test_passives() -> void:
	for cls in World.CLASSES.keys():
		_assert_quiet(World.PASSIVES.has(cls), "%s has a passive" % cls)
		var w := World.new(); w.init_game(8); w.add_player("1", "A", cls); _walled(w)
		var p: Dictionary = w.players["1"]; p["x"] = 3.5; p["y"] = 2.5; p["max_hp"] = 100; p["hp"] = 50; p["hits"] = 59
		_foe(w, "O", 7.5, 2.5); _foe(w, "O", 7.5, 3.5)
		var e: Dictionary = w.enemies[0]; var o: Dictionary = w.enemies[1]
		for q in [e, o]: q["hp"] = 900; q["max_hp"] = 900
		e["burn_t"] = 1.0; e["state"] = "PATROL"
		var dmg: int = w._class_passive(p, e, 100)
		if cls in ["Warrior", "Rogue", "Mage", "Paladin", "Ranger"]: _assert(dmg > 115, "%s passive hits harder (%d)" % [cls, dmg])
		if cls == "Shaman": _assert(int(o["hp"]) < 900, "Static jumps to another enemy")
		if cls == "Cleric": _assert(int(p["hp"]) > 50, "Grace heals")
		if cls == "Summoner":
			p["mp"] = 0.0; w._award_enemy_kill(p, e); _assert(float(p["mp"]) > 0.0, "Soul Eater gives mana back")

func test_deep() -> void:
	var De := load("res://deep.gd")
	var w := World.new(); w.init_game(6); w.add_player("1", "S", "Warrior")
	var kinds := {}; var ranks := {}; var n60 := 0
	for fl in [55, 61, 151, 301, 601, 1001, 1501, 1999]:
		while w.is_hell(fl) or w.is_void(fl): w.map_seed += 1
		w.floor_num = fl; w.gen_floor()
		for e in w.enemies:
			if De.DEFS.has(e["k"]):
				if fl < 61: n60 += 1
				_assert_quiet(int(De.DEFS[e["k"]]["from"]) <= fl, "%s waits for its floor" % e["name"])
				kinds[e["k"]] = true
			ranks[int(e.get("rk", 0))] = true
	_assert(n60 == 0 and kinds.size() == De.DEFS.size() and ranks.size() == 4, "Every deep kind and rank shows up (%d of %d)" % [kinds.size(), De.DEFS.size()])
	var acts := load("res://actors.gd")
	for k in De.DEFS: _assert_quiet(acts.CELL.has(k + "0"), "%s has a sprite" % k)
	var p: Dictionary = w.players["1"]
	for k in De.DEFS: # each one fights next to a hero and something happens
		w.floor_num = 1505; _walled(w); w.enemies.clear(); w.zones.clear(); w.projectiles.clear(); w.floats.clear()
		p["x"] = 3.5; p["y"] = 2.5; p["slow_t"] = 0.0; p["max_hp"] = 9000000; p["hp"] = 9000000
		_foe(w, k, 6.0, 2.5); var e: Dictionary = w.enemies[0]
		e["max_hp"] = 100000; e["hp"] = 50000; e["ai"] = De.DEFS[k]["ai"]; e["spd"] = 0.5
		_foe(w, "O", 7.0, 2.5); w.enemies[1]["max_hp"] = 99999; w.enemies[1]["hp"] = 5; w.enemies[1]["spd"] = 0.0
		var seen := false
		for _k in 200:
			p["hp"] = p["max_hp"]; p["invuln"] = 0.0; w.tick(0.05)
			if not w.zones.is_empty() or not w.projectiles.is_empty(): seen = true
			for fx in w.floats:
				if str(fx["txt"]) == "BLOOD HEAL": seen = true
		if k == "m":
			e["hp"] = 1; e["burn_t"] = 2.0; e["burn_tick"] = 0.89
			for _k in 3: w.tick(0.05)
			seen = e.get("risen", false) and int(e["hp"]) > 1
		_assert_quiet(seen, "%s does its trick" % De.DEFS[k]["name"])
		_assert_quiet(w.zones.size() <= De.ZONES_MAX + 8, "the floor stays readable")
	while w.is_hell(195) or w.is_hell(295) or w.is_void(195) or w.is_void(295): w.map_seed += 1
	var els := {}
	for fl in [195, 295, 395, 495]:
		while w.is_hell(fl) or w.is_void(fl): w.map_seed += 1
		w.floor_num = fl; w.gen_floor()
		for e in w.enemies:
			if e["k"] == "B": els[e["name"]] = true
		for _k in 100: p["hp"] = p["max_hp"]; w.tick(0.05)
	_assert(els.size() == 4, "Four elder bosses (%s)" % [els.keys()])
	for bk in range(De.FIRST_ELDER, World.VOID_WARDEN): # the Void bosses come after the elders
		w.zones.clear(); w.projectiles.clear()
		De.boss_special(w, {"x": p["x"], "y": p["y"], "atk": 50}, World.BOSS_KINDS[bk], Vector2(1, 0))
		_assert_quiet(w.zones.size() + w.projectiles.size() > 0, "elder %d has a special" % bk)
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.enemies.size() == w.enemies.size(), "Deep floors survive saves")

func test_boss_floors() -> void:
	var w := World.new(); w.init_game(77); w.add_player("1", "A", "Warrior")
	var bad := []
	for sd in 3:
		w.map_seed = 77 + sd
		for fl in range(1, 240):
			w.floor_num = fl; w.gen_floor()
			if w.is_void(fl): continue # every Void floor has its lords (test_void)
			if w.boss_alive() != (fl % 10 in [5, 9]): bad.append(fl)
			elif w.boss_alive() and w.stairs_unlocked(): bad.append(fl)
	_assert(bad.is_empty(), "Every floor x5 and x9 has a boss that locks the stairs, the others none %s" % [bad])

func test_boss_strength() -> void:
	var w := World.new(); w.init_game(77); w.add_player("1", "A", "Warrior")
	var bad := []
	for hell in [false, true]:
		for fl in [5, 9, 25, 55, 59, 95, 109, 195, 305, 1505, 2009]:
			if hell and fl < 51: continue
			while w.is_hell(fl) != hell or w.is_void(fl): w.map_seed += 1
			w.floor_num = fl; w.gen_floor()
			var boss: Dictionary = w.enemies.filter(func(e): return e["k"] == "B")[0]
			var foes: Array = w.enemies.filter(func(e): return e["k"] != "B" and e["k"] != "Q")
			var plain: Array = foes.filter(func(e): return e["affix"] == "" and int(e.get("rk", 0)) == 0)
			var hps: Array = plain.map(func(e): return int(e["max_hp"])); hps.sort()
			var atks: Array = plain.map(func(e): return int(e["atk"])); atks.sort()
			var top: int = foes.map(func(e): return int(e["max_hp"])).max()
			print("  F%d %s | plain %d, top %d, boss %d (x%.1f) | attack plain %d, boss %d (x%.1f) %s" % [fl, "HELL" if hell else "", hps[hps.size() / 2], top, boss["max_hp"], float(boss["max_hp"]) / hps[hps.size() / 2], atks[atks.size() / 2], boss["atk"], float(boss["atk"]) / atks[atks.size() / 2], boss["name"]])
			if top * 2 > int(boss["max_hp"]) + 2 or int(boss["atk"]) <= atks[atks.size() / 2]: bad.append(fl)
	_assert(bad.is_empty(), "A boss has at least twice the life of anything else on its floor %s" % [bad])

func test_modes() -> void:
	var w := World.new(); w.init_game(1, "TRIAL")
	var hard_hell := 0; var trial_hell := 0
	for sd in 400:
		w.map_seed = sd; w.mode = "TRIAL"
		if w.is_hell(51): trial_hell += 1
		_assert_quiet(not w.is_hell(61) and not w.is_hell(75), "a Trial has no Hell past 59")
		_assert_quiet(w.goal_floor() == (60 if w.is_hell(51) or w.is_void(51) else 50), "Trial ends at 50, at 60 after its Hell or Void")
		w.mode = "HARD"
		for fl in [51, 61, 71, 81, 91]: if w.is_hell(fl): hard_hell += 1
		_assert_quiet(w.goal_floor() == 100, "Hard ends at 100")
	_assert(trial_hell > 3 and trial_hell < 26, "Trial Hell is rare (%d of 400)" % trial_hell)
	_assert(hard_hell > 800 and hard_hell < 1200, "Hard turns half of its deep stretches into Hell (%d of 2000)" % hard_hell)
	w.mode = "ENDLESS"
	_assert(w.goal_floor() == 0 and w.shown_goal() == 0, "Endless never ends")
	# Reaching the goal floor wins the run and pays every hero
	w = World.new(); w.init_game(3, "TRIAL"); w.add_player("1", "A", "Warrior"); w.add_player("2", "B", "Cleric")
	while w.is_hell(51) or w.is_void(51): w.map_seed += 1
	_assert(w.shown_goal() == 50, "The HUD shows floor 50 as the goal")
	w.floor_num = 49; w.gen_floor(); w.ember_out.clear()
	var p: Dictionary = w.players["1"]
	w.enemies.clear(); w.trial = {}; w.runes.clear()
	p["x"] = w.stairs.x; p["y"] = w.stairs.y
	w.tick(0.05)
	_assert(w.floor_num == 50 and w.won, "Floor 50 completes the Trial (floor %d)" % w.floor_num)
	_assert(w.ember_out.size() == 2 and int(w.ember_out[0][1]) == 1 and str(w.ember_out[0][3]) == "trial", "Every hero earns 1 Soul Ember %s" % str(w.ember_out))
	_assert(not w.stairs_unlocked(), "No stairs past the goal")
	_assert(not w.ascend_player("1"), "Only Endless runs ascend")
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.mode == "TRIAL" and v.won, "Mode and victory survive saves")
	var old := w.to_dict(); old.erase("mode"); old.erase("won")
	v = World.new(); v.from_dict(JSON.parse_string(JSON.stringify(old)))
	_assert(v.mode == "ENDLESS" and not v.won, "Old saves are Endless runs")
	# Hard pays 3
	w = World.new(); w.init_game(5, "HARD"); w.add_player("1", "A", "Warrior")
	w.floor_num = 99; w.gen_floor(); w.ember_out.clear(); w.enemies.clear(); w.trial = {}; w.runes.clear()
	w.players["1"]["x"] = w.stairs.x; w.players["1"]["y"] = w.stairs.y
	w.tick(0.05)
	_assert(w.won and w.ember_out.size() == 1 and int(w.ember_out[0][1]) == 3, "Hard on floor 100 pays 3 Soul Embers")
	# The boss of an x9 floor may drop a Soul Ember
	w = World.new(); w.init_game(7, "ENDLESS"); w.add_player("1", "A", "Warrior")
	w.floor_num = 19; w.gen_floor(); w.ember_out.clear()
	var bi := -1
	for i in w.enemies.size(): if w.enemies[i]["k"] == "B": bi = i
	w.players["1"]["et"] = {"ember": 1000000.0} # so the 1% always hits
	w._award_enemy_kill(w.players["1"], w.enemies[bi])
	_assert(w.ember_out.size() == 1 and str(w.ember_out[0][3]) == "boss", "A boss of floor 19 can give a Soul Ember")
	w.floor_num = 15; w.gen_floor(); w.ember_out.clear()
	for i in w.enemies.size(): if w.enemies[i]["k"] == "B": bi = i
	w._award_enemy_kill(w.players["1"], w.enemies[bi])
	_assert(w.ember_out.is_empty(), "Bosses of x5 floors never do")
	var hits := 0
	for _k in 20000: if randf() < World.EMBER_CHANCE: hits += 1
	_assert(hits > 120 and hits < 290, "1 in 100 is really rare (%d of 20000)" % hits)

func test_names() -> void:
	_assert(Net.clean_name("  Zé da Silva the Great  ", "Hero") == "Zé da Silva th", "Names keep accents and stop at 14")
	_assert(Net.clean_name("\t\n  ", "Host") == "Host" and Net.clean_name("😀😀", "Hero") == "Hero", "Empty or emoji names fall back")
	var w := World.new(); w.init_game(1); w.add_player("1", Net.clean_name("Aria", "Hero"), "Mage")
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.players["1"]["name"] == "Aria", "The name reaches the clients")

func test_net_bags() -> void:
	var w := World.new(); w.init_game(1); w.add_player("1", "Host", "Mage"); w.add_player("2", "Ana", "Warrior")
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	var first: Dictionary = w.to_net(false)
	_assert(first["p"]["2"].has("gear"), "The first state packet carries the gear")
	var second: Dictionary = w.to_net(false)
	_assert(not second["p"]["2"].has("gear") and not second["p"]["2"].has("inv"), "Unchanged gear and bag stay out of the next packets")
	_assert(w.to_net(true)["p"]["2"].has("gear"), "Every 10th packet still carries them")
	w.players["2"]["gear"]["weapon"]["name"] = "Ana's Axe"
	var third: Dictionary = w.to_net(false)
	_assert(third["p"]["2"].has("gear") and not third["p"]["1"].has("gear"), "Changed gear goes at once, only for that hero")
	v.apply_net(JSON.parse_string(JSON.stringify(third)))
	v.apply_net(JSON.parse_string(JSON.stringify(w.to_net(false))))
	_assert(v.players["2"]["gear"]["weapon"]["name"] == "Ana's Axe" and v.players["1"].has("gear"), "Guests keep the gear between packets")
	var u := World.new(); u.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	u.players.erase("2")
	u.apply_net(JSON.parse_string(JSON.stringify(w.to_net(false))))
	_assert(u.players["2"].has("gear"), "A hero first seen without gear gets the default one, no crash")

func test_eternal() -> void:
	var E := load("res://eternal.gd")
	var ns: Array = E.nodes()
	_assert(ns.size() >= 85, "The Eternal tree is huge (%d nodes)" % ns.size())
	var total: int = E.full_cost()
	_assert(total > 1200 and total < 2000, "Mastering it costs %d Soul Embers: years of play" % total)
	var ids := {}
	for d in ns:
		_assert_quiet(not ids.has(d["id"]), "node ids are unique")
		ids[d["id"]] = true
		for r in d["req"] + d["need"]: _assert_quiet(not E.node(r).is_empty(), "every link points to a node (%s)" % r)
		for k in d["fx"].keys(): _assert_quiet(E.FX.has(k), "every bonus has a text (%s)" % k)
	# Ranks from a file are cleaned: no unknown nodes, no extra ranks, one keystone per pair
	var c: Dictionary = E.clean({"root": 5, "nope": 3, "0kA": 1, "0kB": 1, "0a": -2})
	_assert(c.get("root", 0) == 1 and not c.has("nope") and not c.has("0a") and (c.has("0kA") != c.has("0kB")), "Bad ranks are cleaned %s" % str(c))
	var all := {}
	for d in ns: all[d["id"]] = int(d["max"])
	var fx: Dictionary = E.bonuses_of(all)
	for k in E.CAPS.keys(): _assert_quiet(float(fx.get(k, 0.0)) <= float(E.CAPS[k]), "%s stays under its cap" % k)
	_assert(fx.get("crown", 0.0) == 1.0 and fx.get("dmg", 0.0) > 50.0, "The whole tree is strong (%d%% damage) and wears the crown" % int(fx.get("dmg", 0.0)))
	# A profile spends embers through the gates
	var prof = E.new(Node2D.new(), "user://eternal_test.json") # never the real tree of this PC
	prof.embers = 0; prof.ranks = {}
	_assert(prof.why_not("root").contains("Soul Ember"), "No embers, no talent")
	prof.embers = 3
	_assert(prof.learn("root") and prof.embers == 2, "The root costs 1")
	_assert(prof.why_not("0b").begins_with("Tier") or prof.why_not("0b").begins_with("Learn"), "Tiers open in order")
	_assert(prof.learn("0a") and prof.learn("0a"), "Rank by rank")
	_assert(not prof.learn("0a"), "Out of embers")
	prof.embers = 1000
	_assert(prof.why_not("0kA") != "", "Keystones wait for their tier")
	prof.reset()
	_assert(prof.embers == 1003 and prof.ranks.is_empty(), "Reset gives every ember back")
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://eternal_test.json"))
	for k in E.FX.keys(): _assert_quiet(E.SHORT.has(k), "every bonus has a short text (%s)" % k)
	# The host turns the tree into stats
	var w := World.new(); w.init_game(1); w.add_player("1", "A", "Warrior")
	var p: Dictionary = w.players["1"]
	var hp0 := int(p["max_hp"]); var pot0 := int(p["pot"]); var def0 := int(p["def"])
	w.set_eternal(p, {"hp": 10, "def": 2, "pot": 1, "crit": 5}, true)
	_assert(int(p["max_hp"]) == hp0 + 10 and int(p["def"]) == def0 + 2 and int(p["pot"]) == pot0 + 1, "Life, defense and potions come with the tree")
	w.set_eternal(p, {"hp": 25, "def": 2, "pot": 1, "crit": 5}, false)
	_assert(int(p["max_hp"]) == hp0 + 25 and int(p["pot"]) == pot0 + 1, "A loaded save takes the new tree only once")
	w.set_eternal(p, {}, false)
	_assert(int(p["max_hp"]) == hp0 and int(p["def"]) == def0 and is_equal_approx(float(p["crit"]), float(World.CLASSES["Warrior"]["crit"])), "A reset tree leaves the hero as before")
	p["et"] = {"dodge": 100.0}; p["invuln"] = 0.0
	var hp1 := int(p["hp"])
	w._damage_player(p, 50, "test")
	_assert(int(p["hp"]) == hp1, "Dodge can avoid a blow")
	p["et"] = {"dr": 40.0}; p["invuln"] = 0.0; p["max_hp"] = 500
	p["hp"] = p["max_hp"]; hp1 = int(p["hp"])
	w._damage_player(p, 80, "test")
	var lost := hp1 - int(p["hp"])
	p["et"] = {}; p["hp"] = p["max_hp"]; p["invuln"] = 0.0
	w._damage_player(p, 80, "test")
	_assert(lost < hp1 - int(p["hp"]), "Less damage taken (%d against %d)" % [lost, hp1 - int(p["hp"])])

func test_summons_stay() -> void:
	var w := World.new(); w.init_game(6); w.add_player("1", "S", "Summoner"); _walled(w)
	var p: Dictionary = w.players["1"]; p["lv"] = 30; p["x"] = 3.5; p["y"] = 2.5; p["max_mp"] = 9999.0
	var count := func() -> Array:
		var plain := 0; var army := 0; var other := 0
		for t in w.totems:
			if str(t.get("mk", "skel")) != "skel": other += 1
			elif t.get("army", false): army += 1
			else: plain += 1
		return [plain, army, other]
	for i in [0, 3, 4]:
		p["mp"] = 999.0; p["sp_cd"] = []; w.cast_spell("1", i)
		for _k in 45: w.tick(0.05)
	for _k in 8: p["mp"] = 999.0; w._class_skill("1", p)
	_assert(count.call() == [6, 0, 3], "Raising more than 6 skeletons leaves the other minions alone")
	p["ult"] = 100; w.cast_ult("1")
	_assert(count.call() == [6, 6, 3], "Bone Army adds to what was summoned before")
	p["ult"] = 100; w.cast_ult("1")
	_assert(count.call() == [6, 6, 3], "A second army only replaces the first one")
	w.totems.append({"kind": "rain", "x": 3.0, "y": 3.0, "t": 9.0, "cd": 0.0, "pid": "1", "dmg": 1})
	w.floor_num = 2; w.gen_floor()
	_assert(count.call() == [6, 6, 3] and w.totems.size() == 15, "The summons follow to the next floor, the ground spells do not")
	var near := true
	for t in w.totems:
		if Vector2(t["x"] - p["x"], t["y"] - p["y"]).length() > 1.5 or not w._can_stand(t["x"], t["y"]): near = false
	_assert(near, "They arrive next to their hero")
	w.floor_num = 10; w.gen_floor()
	for _k in 800: w.tick(0.05)
	_assert(w.totems.size() == 15, "Summons rest in the sanctuary")
	# A shaman's totems count apart too
	w = World.new(); w.init_game(6); w.add_player("1", "S", "Shaman"); _walled(w)
	p = w.players["1"]; p["lv"] = 30; p["x"] = 3.5; p["y"] = 2.5; p["mp"] = 999.0
	w.cast_spell("1", 4)
	for _k in 30: w.tick(0.05)
	for _k in 3: w._class_skill("1", p)
	_assert(w.totems.size() == 3 and w.totems[0]["kind"] == "stormt", "Spirit Totems leave the Storm Totem standing")

func test_support_areas() -> void:
	for cls in ["Cleric", "Paladin"]:
		var w := World.new(); w.init_game(6); w.add_player("1", "H", cls); w.add_player("2", "F", "Warrior"); _walled(w)
		var p: Dictionary = w.players["1"]; var q: Dictionary = w.players["2"]
		p["lv"] = 10; p["x"] = 3.5; p["y"] = 2.5; p["mp"] = 99.0; q["x"] = 6.5; q["y"] = 2.5; q["max_hp"] = 1000; q["hp"] = 100
		w.cast_spell("1", 1)
		p["x"] = 7.5; p["y"] = 1.5
		w.tick(0.05)
		_assert(is_equal_approx(float(w.totems[0]["x"]), 7.5) and is_equal_approx(float(w.totems[0]["y"]), 1.5), "The circle of the %s walks with the hero" % cls)
		for _k in 20: w.tick(0.05)
		_assert(int(q["hp"]) > 100 and float(q["ward_t"]) > 0.0, "It heals and protects a friend 3 steps away")
		q["invuln"] = 0.0; q["hp"] = 1000; w._damage_player(q, 200, "t"); var soft := 1000 - int(q["hp"])
		for k in ["ward_t", "prot_t"]: q[k] = 0.0
		q["invuln"] = 0.0; q["hp"] = 1000; w._damage_player(q, 200, "t")
		_assert(soft < 1000 - int(q["hp"]), "Protected friends take less damage")
	var w2 := World.new(); w2.init_game(6); w2.add_player("1", "H", "Cleric"); w2.add_player("2", "F", "Mage"); _walled(w2)
	var a: Dictionary = w2.players["1"]; var b: Dictionary = w2.players["2"]
	a["x"] = 3.5; a["y"] = 2.5; b["x"] = 6.5; b["y"] = 2.5; b["max_hp"] = 1000; b["hp"] = 500
	_foe(w2, "T", 15.5, 7.5)
	for _k in 60: w2.tick(0.05)
	_assert(int(b["hp"]) >= 520 and int(b["hp"]) <= 540, "The Cleric's aura heals friends nearby (%d)" % int(b["hp"]))

func test_ability_ranks() -> void:
	var w := World.new(); w.init_game(6); w.add_player("1", "S", "Cleric"); _walled(w)
	var p: Dictionary = w.players["1"]
	_assert(w.ab_points(p) == 0 and not w.upgrade_ability("1", 0), "No points at level 1")
	p["lv"] = 8
	_assert(w.ab_points(p) == 7, "An old hero gets a point for each level it already has")
	_assert(not w.upgrade_ability("1", 5), "A spell still locked cannot be raised")
	_assert(w.upgrade_ability("1", 2) and w.ab_up(p, 2) == 1 and w.ab_points(p) == 6, "A rank costs a point")
	var Sp := load("res://spells.gd")
	p["mp"] = 99.0; w.cast_spell("1", 1)
	_assert(float(w.totems[0]["r"]) > 3.5 and float(w.totems[0]["t"]) > 8.0, "A ranked circle is wider and lasts longer")
	_assert(Sp.cooldown(w, p, 1) < 14.0, "And comes back sooner")
	p["lv"] = 200
	for _k in 30: w.upgrade_ability("1", 2)
	_assert(w.ab_up(p, 2) == World.AB_MAX, "Rank 10 is the last")
	var v := World.new(); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	_assert(v.ab_up(v.players["1"], 2) == World.AB_MAX and v.ab_points(v.players["1"]) == w.ab_points(p), "Ranks survive saves")
	for cls in World.CLASSES.keys(): # every ability of every class at rank 10
		var z := World.new(); z.init_game(8); z.add_player("1", "A", cls); z.add_player("2", "B", "Cleric"); _walled(z)
		var q: Dictionary = z.players["1"]; q["lv"] = 200; q["x"] = 3.5; q["y"] = 2.5; q["max_mp"] = 999.0
		q["ab"] = [9.0, 9.0, 9.0, 9.0, 9.0, 9.0, 9.0]
		_foe(z, "T", 5.0, 2.5); z.enemies[0]["hp"] = 999999; z.enemies[0]["max_hp"] = 999999
		for i in 5:
			q["mp"] = 999.0; q["sp_cd"] = []
			_assert_quiet(z.cast_spell("1", i), "%s casts %d at rank 10" % [cls, i])
			for _k in 60: q["hp"] = q["max_hp"]; z.tick(0.05)
		z._class_skill("1", q); q["ult"] = 100
		_assert(z.cast_ult("1"), "%s uses everything at rank 10" % cls)
		for _k in 20: q["hp"] = q["max_hp"]; z.tick(0.05)

func test_forge() -> void:
	var w := World.new(); w.init_game(6); w.add_player("1", "S", "Warrior")
	var p: Dictionary = w.players["1"]; p["gold"] = 1000000; w.floor_num = 30
	_assert(not w.upgrade_item("1", 100), "The rusty starter cannot be upgraded")
	var it := w.make_item("weapon", 3, "Warrior"); var v0 := int(it["v"])
	p["inv"].append(it)
	_assert(w.upgrade_item("1", 0) and int(it["v"]) > v0 and int(it["up"]) == 1 and int(p["gold"]) < 1000000, "Upgrading costs gold and adds strength")
	w.equip_inv_item("1", 0)
	for _k in 20: w.upgrade_item("1", 100)
	_assert(int(it["up"]) == 10 and int(it["v"]) >= int(v0 * 1.6), "+10 is the last upgrade, worn pieces upgrade too")
	var mods := 0
	for k in it["mods"]: mods += 1
	_assert(mods >= 1 and w.reforge_item("1", 100) and it["mods"].size() >= 1, "Reforging rolls new bonus stats")
	_assert(w.lock_item("1", 100) and it["lk"], "Pieces can be locked")
	p["gold"] = 0
	_assert(not w.reforge_item("1", 100), "No gold, no reforge")
	for _k in 60: w._roll_gear_drop(p, "ancient")
	_assert(p["gear"]["weapon"] == it, "A locked weapon is never replaced by a drop")
	p["inv"].clear()
	var a := w.make_item("armor", 1, "Warrior"); var b := w.make_item("head", 1, "Warrior")
	p["inv"].append(a); p["inv"].append(b); w.lock_item("1", 0)
	w.sell_inv_item("1", 0); w.sell_junk("1"); w.sell_all_inv("1")
	_assert(p["inv"].size() == 1 and p["inv"][0] == a, "Locked pieces are never sold")
	w.equip_inv_item("1", 0); var n: int = p["inv"].size()
	_assert(w.unequip_item("1", 101) and p["inv"].size() == n + 1 and not w.unequip_item("1", 100), "Worn pieces go back to the bag, weapons stay in hand")
	var v := World.new(); p["inv"].append(it); v.from_dict(JSON.parse_string(JSON.stringify(w.to_dict())))
	var li: Dictionary = v.players["1"]["inv"][-1]
	_assert(int(li["up"]) == 10 and v.upgraded_value(li, 10) == int(it["v"]), "Upgrades survive saves")
	for bad in [-1, 99, 108, 500]: _assert_quiet(not v.upgrade_item("1", bad) and not v.lock_item("1", bad) and not v.unequip_item("1", bad) and not v.reforge_item("1", bad), "bad piece %d" % bad)
