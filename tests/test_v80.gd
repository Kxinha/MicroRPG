extends SceneTree
# 6.4.0 Attributes: seven groups of sub skills in place of the four talents. Old saves get their
# points back and lose what the talents had baked in. Every sub skill does what its words say.
const Attrs := preload("res://attrs.gd")
const Stamina := preload("res://stamina.gd")
const Spells := preload("res://spells.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_points()
	test_convert()
	test_strength()
	test_speed_crit()
	test_resilience()
	test_feet()
	test_intelligence()
	test_net()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func _arena(cls := "Warrior") -> World:
	var w := World.new(); w.init_game(8080, "ENDLESS")
	w.add_player("1", "H", cls)
	var rows := PackedStringArray(["####################"])
	for _y in 12: rows.append("#..................#")
	rows.append("####################")
	w.w = 20; w.h = rows.size(); w.grid = rows; w.is_safe = false; w.floor_num = 12
	w.explored.resize(w.w * w.h); w.visible_map.resize(w.w * w.h); w._mask_ok = false; w._flows.clear(); w._vis_key = ""
	w.enemies.clear(); w.items.clear(); w._gold_at.clear(); w.portals.clear(); w.runes.clear(); w.trial = {}; w.reaper = {}; w.need_kills = 999999; w.stairs = Vector2(18.5, 11.5)
	w.players["1"]["x"] = 4.5; w.players["1"]["y"] = 6.5
	return w

func _foe(w: World) -> Dictionary:
	w._spawn_enemy(Vector2i(6, 6), false, "S")
	var e: Dictionary = w.enemies[-1]
	e["x"] = 5.6; e["y"] = 6.5; e["max_hp"] = 1000000; e["hp"] = 1000000; e["spd"] = 0.0; e["def"] = 0
	return e

func test_points() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	_assert(Attrs.LIST.size() == 8, "seven attributes and the schools")
	var n := 0
	for a in Attrs.LIST: n += a[4].size()
	_assert(n >= 30, "%d sub skills" % n)
	_assert(Attrs.cost(0) == 1 and Attrs.cost(4) == 2 and Attrs.cost(9) == 3 and Attrs.spent_to(10) == 18, "ranks cost 1, 2, then 3: 18 points for 10 ranks")
	p["tp"] = 5
	for i in 4: w.spend_attr("1", "phys")
	_assert(Attrs.rank(p, "phys") == 4 and int(p["tp"]) == 1, "four ranks for four points")
	_assert(not w.spend_attr("1", "phys") and int(p["tp"]) == 1, "rank 5 costs two: one point is not enough")
	_assert(w.spend_attr("1", "crit") and int(p["tp"]) == 0, "the last point goes elsewhere")
	_assert(not w.spend_attr("1", "nothing"), "an unknown sub skill is refused")
	p["tp"] = 99; p["at"] = {"phys": 10}
	_assert(not w.spend_attr("1", "phys"), "rank 10 is the cap")
	_assert(Attrs.points_in(p, 0) == 18, "Strength shows the points put in it")
	_assert(Attrs.from_code(Attrs.code("mpierce")) == "mpierce" and Attrs.from_code(999) == "", "net codes go both ways")

func test_convert() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var base := p.duplicate(true)
	p["tp"] = 2
	p["t_might"] = 5; p["atk"] = int(p["atk"]) + 5; p["crit"] = float(p["crit"]) + 0.1
	p["t_fort"] = 3; p["max_hp"] = int(p["max_hp"]) + 15; p["hp"] = p["max_hp"]; p["def"] = int(p["def"]) + 3
	p["t_scout"] = 5; p["vis"] = int(p["vis"]) + 1
	p.erase(Attrs.CONVERTED)
	w._migrate_loaded_state()
	_assert(int(p["tp"]) == 15, "the 13 talent points come back (%d)" % int(p["tp"]))
	_assert(int(p["atk"]) == int(base["atk"]) and int(p["max_hp"]) == int(base["max_hp"]) and int(p["def"]) == int(base["def"]), "attack, life and defense lose what the talents gave")
	_assert(is_equal_approx(float(p["crit"]), float(base["crit"])) and int(p["vis"]) == int(base["vis"]), "crit and sight too")
	_assert(int(p["t_might"]) == 0 and int(p["t_scout"]) == 0, "the old talents are empty")
	w._migrate_loaded_state()
	_assert(int(p["tp"]) == 15, "a second load changes nothing")

func _hit(w: World, swings: int) -> int:
	var p: Dictionary = w.players["1"]
	p["crit"] = -5.0
	var e := _foe(w)
	p["fx"] = 1.0; p["fy"] = 0.0
	for i in swings:
		p["cd"] = 0.0; e["x"] = 5.6; e["y"] = 6.5
		w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0))
		w.tick(0.001)
		e["bld_t"] = 0.0; e["slow_t"] = 0.0; e["stun_t"] = 0.0; e["shred_t"] = 0.0; e["burn_t"] = 0.0; e["psn_t"] = 0.0
	return 1000000 - int(e["hp"])

func test_strength() -> void:
	var a := _arena(); a.players["1"]["atk"] = 40
	var plain := _hit(a, 20)
	var b := _arena(); b.players["1"]["atk"] = 40; b.players["1"]["at"] = {"phys": 10}
	var strong := _hit(b, 20)
	var r := float(strong) / maxf(1.0, float(plain))
	_assert(r > 1.25 and r < 1.55, "Physical Damage 10: melee about 40%% harder (x%.2f)" % r)
	var p: Dictionary = b.players["1"]
	_assert(is_equal_approx(Attrs.attack_mult(b, p, true), 1.0), "and nothing for bows")
	p["at"] = {"single": 10}
	_assert(is_equal_approx(Attrs.attack_mult(b, p, false), 1.3), "Single Weapon: +30% with nothing in the off hand")
	# Dexterity: a slashing hit with 10 ranks of Bleed Chance bleeds far more often
	var c := _arena(); var q: Dictionary = c.players["1"]
	var e := _foe(c)
	var n0 := 0; var n1 := 0
	for i in 400:
		e["bld_t"] = 0.0
		World.Arms.on_hit(c, q, e, "Sword", 10, false)
		if float(e["bld_t"]) > 0.0: n0 += 1
	q["at"] = {"bleedc": 10}
	for i in 400:
		e["bld_t"] = 0.0
		World.Arms.on_hit(c, q, e, "Sword", 10, false)
		if float(e["bld_t"]) > 0.0: n1 += 1
	_assert(n1 > n0 * 1.4, "Bleed Chance 10 bleeds more (%d vs %d of 400)" % [n1, n0])
	q["at"] = {"elemx": 10}
	e["burn_t"] = 0.0; c.ignite(e, q, 3.0, 1.0)
	var hot := int(e["burn_d"])
	q["at"] = {}
	e["burn_t"] = 0.0; e["burn_d"] = 0; c.ignite(e, q, 3.0, 1.0)
	_assert(hot > int(e["burn_d"]), "Effect Power burns harder (%d vs %d)" % [hot, int(e["burn_d"])])

func test_speed_crit() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var wt := w.weapon_type(p)
	w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0)); w.tick(0.001)
	var cd0 := float(p["cd"])
	p["at"] = {"mspd": 10}; p["cd"] = 0.0
	w.set_input("1", 0.0, 0.0, true, false, false, false, Vector2(1, 0)); w.tick(0.001)
	_assert(absf(float(p["cd"]) * 1.25 - cd0) < 0.01, "Melee Speed 10: the %s swings 25%% faster" % wt)
	p["at"] = {"critd": 10}
	_assert(is_equal_approx(w.crit_mult(p), 1.75 + 0.8), "Critical Damage 10: crits x2.55")

func test_resilience() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var hp0 := int(p["max_hp"])
	p["tp"] = 4
	for i in 4: w.spend_attr("1", "vit")
	_assert(int(p["max_hp"]) == hp0 + int(round(hp0 * 0.16)), "Vitality 4: +16%% max life (%d to %d)" % [hp0, int(p["max_hp"])])
	p["at"] = {"rphys": 10, "rmag": 0}
	_assert(Attrs.taken(p, 100, "Goblin") == 80 and Attrs.taken(p, 100, "Projectile") == 100, "Physical Resist cuts blows, not bolts")
	p["at"] = {"rmag": 10}
	_assert(Attrs.taken(p, 100, "Boss attack") == 75, "Magic Resist cuts boss spells by 25%")
	p["at"] = {"dodge": 10}
	_assert(Attrs.dodge(p, [1.0, 0.0, 0.0]) > Attrs.dodge(p, [0.0, 0.0, 1.0]) * 2.0, "Evasion is worth more in light armor than in heavy")
	p["at"] = {"aggro": 10}
	_assert(is_equal_approx(Attrs.threat(p), 0.6), "Threat 10: enemies see you 40% closer")

func test_feet() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	var cd0: float = w.dash_cd_full(p)
	p["at"] = {"dashcd": 10, "dashst": 10}
	_assert(is_equal_approx(w.dash_cd_full(p), cd0 * 0.6), "Quick Dash 10: recharge 40% faster")
	_assert(is_equal_approx(Stamina.dash_cost(p), Stamina.DASH_COST * 0.5), "Light Step 10: half the stamina per dash")
	p["sta"] = Stamina.DASH_COST * 0.6
	_assert(Stamina.can_dash(p), "so a bar too low before still dashes")
	# Run Speed: the multiplier of a running tick
	p["at"] = {"run": 10}; p["sta"] = 100.0; p["run"] = true; p["ix"] = 1.0; p["iy"] = 0.0
	var m := Stamina.tick(w, p, 0.05, 0.0)
	_assert(is_equal_approx(m, Stamina.RUN_MULT * 1.25), "Run Speed 10: runs 25%% faster (x%.2f)" % m)

func test_intelligence() -> void:
	var w := _arena("Mage")
	var p: Dictionary = w.players["1"]
	p["lv"] = 30
	var cd0 := Spells.cooldown(w, p, 0)
	var a0 := w.ab_a(p, 1)
	p["at"] = {"cast": 10, "size": 10}
	_assert(is_equal_approx(Spells.cooldown(w, p, 0), cd0 * 0.75), "Cast Speed 10: spell waits 25% shorter")
	_assert(is_equal_approx(w.ab_a(p, 1), a0 * 1.3), "Spell Size 10: areas 30% wider")
	p["at"] = {"count": 10, "mpierce": 10, "pspd": 10}
	w.projectiles.clear()
	for i in 40: Spells._shot(w, "1", Vector2(4.5, 6.5), Vector2(1, 0), 10.0, 5, 1.0, "")
	Spells._multicast(w)
	var twins := w.projectiles.size() - 40
	var pierced := w.projectiles.filter(func(pr): return pr.get("pierce", false)).size()
	_assert(twins > 5 and twins < 40, "Multicast 10: about half the bolts fire twice (%d of 40)" % twins)
	_assert(pierced > 10, "Magic Pierce 10: many bolts pass through (%d)" % pierced)
	_assert(is_equal_approx(absf(float(w.projectiles[0]["vx"])), 15.0), "Bolt Speed 10: 50% faster bolts")
	# spells hit harder with Magic Damage
	var e := _foe(w)
	p["at"] = {}
	Spells._hit(w, p, e, 100, Vector2.ZERO)
	var d0 := 1000000 - int(e["hp"])
	e["hp"] = 1000000; e["burn_t"] = 0.0 # the Mage's hits set fire, and burning foes take 50% more
	p["at"] = {"mdmg": 10}
	Spells._hit(w, p, e, 100, Vector2.ZERO)
	var d1 := 1000000 - int(e["hp"])
	_assert(d1 > d0 * 1.3 and d1 < d0 * 1.5, "Magic Damage 10: spells about 40%% harder (%d vs %d)" % [d1, d0])

func test_net() -> void:
	var w := _arena()
	var p: Dictionary = w.players["1"]
	p["tp"] = 3
	var n := Node.new()
	n.set_script(load("res://net.gd"))
	n.world = w
	n._apply_inv("1", "attr", Attrs.code("walk"))
	_assert(Attrs.rank(p, "walk") == 1 and int(p["tp"]) == 2, "a guest's click reaches the host as attr")
	n.free()
