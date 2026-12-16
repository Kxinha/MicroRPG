extends RefCounted
# 6.5.0 Magic schools: Fire, Ice, Storm, Poison, Necro, Demonic and Divine, four spells each, the last
# one a summon. Any class can use them.
#   Learned for good: by a scroll (found on the floor, in chests, from bosses, sold in the Market) or by
#   ranks of the school in the Schools page of the attributes (ranks 1, 4, 7 and 10 teach spells 1 to 4).
#   Equipped: each of the five spell keys holds the class spell of that key, a learned school spell, or
#   nothing (p["sl"], "" class spell, "-" empty, else a spell id).
#   Staffs: every Staff, Wand and Scepter carries three spells of one school (it["sps"]), cast with the
#   staff keys (6, 7, 8) while it is in the hand. They need no learning and are 20% stronger.
# Cooldowns live in p["mcd"] by spell id, so the same spell on a key and on the staff shares one.
const Attrs := preload("res://attrs.gd")

const SCHOOLS := ["fire", "ice", "storm", "poison", "necro", "demon", "holy"]
const SCHOOL_NAME := {"fire": "Fire", "ice": "Ice", "storm": "Storm", "poison": "Poison", "necro": "Necro", "demon": "Demonic", "holy": "Divine"}
const SCHOOL_COL := {"fire": Color(1.0, 0.5, 0.2), "ice": Color(0.55, 0.85, 1.0), "storm": Color(0.75, 0.6, 1.0), "poison": Color(0.5, 0.95, 0.35),
	"necro": Color(0.6, 0.95, 0.75), "demon": Color(0.95, 0.3, 0.3), "holy": Color(1.0, 0.9, 0.5)}
## Projectile look of each school (main.gd draws these)
const BOLT_COL := {"fire": "fire", "ice": "ice", "storm": "arc", "poison": "spirit", "necro": "void", "demon": "fire", "holy": "holy"}
const LEARN_AT := [1, 4, 7, 10]
const STAFFS := ["Staff", "Wand", "Scepter"]
const STAFF_BONUS := 1.2
const SUMMON_LIFE := 25.0
const SCROLL_COL := Color(0.95, 0.85, 0.55)

## id: [name, school, n, kind, mana, wait s, power (x attack), icon, words]
const SPELLS := {
	"fire_bolt": ["Fire Bolt", "fire", 0, "bolt", 5, 2.5, 1.7, "sp_flame_wave", "A bolt of fire that sets the target burning"],
	"fire_nova": ["Fire Nova", "fire", 1, "nova", 9, 8.0, 1.6, "sp_e_Mage", "Fire bursts from you and sets everything near burning"],
	"firestorm": ["Firestorm", "fire", 2, "zone", 12, 12.0, 0.55, "sp_meteor", "The ground where you aim burns for 6 s"],
	"fire_golem": ["Fire Golem", "fire", 3, "summon", 20, 30.0, 1.3, "sp_bone_golem", "A golem of fire fights for 25 s and sets foes burning"],
	"ice_shard": ["Ice Shard", "ice", 0, "bolt", 5, 2.5, 1.5, "sp_frost_nova", "A shard of ice that slows"],
	"frost_ring": ["Frost Ring", "ice", 1, "nova", 9, 9.0, 1.3, "sp_blizzard", "A ring of frost freezes everything near you for a moment"],
	"hail": ["Hailstorm", "ice", 2, "zone", 13, 13.0, 0.5, "sp_f_Mage", "Hail falls where you aim for 5 s, slowing and freezing"],
	"ice_golem": ["Ice Golem", "ice", 3, "summon", 20, 30.0, 1.1, "sp_b_ward", "A golem of ice fights for 25 s, its blows freeze"],
	"spark": ["Spark", "storm", 0, "bolt", 4, 1.8, 1.3, "sp_lightning_bolt", "A fast spark that stuns for a blink"],
	"chain_spark": ["Chain Spark", "storm", 1, "chain", 9, 7.0, 1.6, "sp_chain_lightning", "Lightning jumps between up to 5 enemies"],
	"thunderclap": ["Thunderclap", "storm", 2, "nova", 12, 11.0, 1.5, "sp_earthquake", "Thunder around you hurts and stuns"],
	"storm_spirit": ["Storm Spirit", "storm", 3, "summon", 20, 30.0, 0.9, "sp_storm_totem", "A spirit of lightning shoots stunning sparks for 25 s"],
	"venom_dart": ["Venom Dart", "poison", 0, "bolt", 4, 2.2, 1.1, "sp_poison_blade", "A dart that poisons hard"],
	"toxic_cloud": ["Toxic Cloud", "poison", 1, "zone", 9, 10.0, 0.45, "sp_smoke_bomb", "A cloud of poison where you aim, for 6 s"],
	"plague_burst": ["Plague Burst", "poison", 2, "nova", 11, 10.0, 1.2, "sp_fan_of_knives", "Poison bursts from you and eats everything near"],
	"plague_beast": ["Plague Beast", "poison", 3, "summon", 20, 30.0, 1.0, "sp_e_Rogue", "A beast of rot fights for 25 s, its bites poison"],
	"bone_spear": ["Bone Spear", "necro", 0, "bolt", 6, 3.0, 1.9, "sp_bone_spear", "A spear of bone that goes through every enemy"],
	"drain_life": ["Drain Life", "necro", 1, "nova", 9, 9.0, 1.1, "sp_soul_harvest", "Drains life from everything near you"],
	"bone_storm": ["Bone Storm", "necro", 2, "zone", 12, 14.0, 0.5, "sp_bone_shield", "Bones spin around you for 8 s, cutting foes"],
	"raise_dead": ["Raise Dead", "necro", 3, "summon", 18, 28.0, 1.1, "sp_raise_archer", "A dead knight rises and fights for 25 s"],
	"hellfire": ["Hellfire", "demon", 0, "bolt", 6, 2.8, 1.9, "sp_f_Summoner", "A bolt of hellfire that burns and makes bleed"],
	"demon_claws": ["Demon Claws", "demon", 1, "nova", 10, 9.0, 1.7, "sp_death_mark", "Claws of shadow rip everything near you, they bleed"],
	"brimstone": ["Brimstone", "demon", 2, "zone", 14, 13.0, 0.75, "sp_explosive_arrow", "Brimstone rains where you aim for 5 s"],
	"summon_imp": ["Summon Imp", "demon", 3, "summon", 20, 30.0, 1.2, "sp_summon_demon", "An imp throws fireballs for 25 s"],
	"holy_bolt": ["Holy Bolt", "holy", 0, "bolt", 5, 2.5, 1.4, "sp_smite", "A bolt of light, the most hurt friend heals"],
	"radiance": ["Radiance", "holy", 1, "nova", 10, 10.0, 1.2, "sp_holy_nova", "Light bursts from you, hurting foes and healing friends"],
	"blessed_ground": ["Blessed Ground", "holy", 2, "zone", 14, 16.0, 0.4, "sp_sanctuary", "A holy circle walks with you for 8 s, heals and shields"],
	"seraph": ["Seraph", "holy", 3, "summon", 22, 32.0, 0.9, "sp_guardian_angel", "A seraph shoots light for 25 s and heals you as it hits"],
}
## Ids in a fixed order (school by school), for the net codes and the spellbook grid
const ORDER := ["fire_bolt", "fire_nova", "firestorm", "fire_golem", "ice_shard", "frost_ring", "hail", "ice_golem",
	"spark", "chain_spark", "thunderclap", "storm_spirit", "venom_dart", "toxic_cloud", "plague_burst", "plague_beast",
	"bone_spear", "drain_life", "bone_storm", "raise_dead", "hellfire", "demon_claws", "brimstone", "summon_imp",
	"holy_bolt", "radiance", "blessed_ground", "seraph"]
## The summon of each school: minion kind (world.gd MINIONS)
const SUMMON_MK := {"fire_golem": "fgolem", "ice_golem": "igolem", "storm_spirit": "sprite", "plague_beast": "plague",
	"raise_dead": "dead", "summon_imp": "imp", "seraph": "seraph"}
## Ground kind (world._tick_ground) and its radius and seconds
const ZONE := {"firestorm": ["fire", 1.9, 6.0], "hail": ["frost", 2.4, 5.0], "toxic_cloud": ["toxic", 2.4, 6.0],
	"bone_storm": ["bones", 2.0, 8.0], "brimstone": ["fire", 2.2, 5.0], "blessed_ground": ["holy", 3.0, 8.0]}

static func school_of(id: String) -> String:
	return str(SPELLS[id][1]) if SPELLS.has(id) else ""

static func name_of(id: String) -> String:
	return str(SPELLS[id][0]) if SPELLS.has(id) else ""

static func icon_of(id: String) -> String:
	return str(SPELLS[id][7]) if SPELLS.has(id) else ""

static func words_of(id: String) -> String:
	return str(SPELLS[id][8]) if SPELLS.has(id) else ""

# ---------------------------------------------------------------- learning
static func book(p: Dictionary) -> Array:
	var b = p.get("book", null)
	return b if b is Array else []

## Learned for good: a scroll read, or enough ranks of its school
static func knows(p: Dictionary, id: String) -> bool:
	if not SPELLS.has(id): return false
	if id in book(p): return true
	return Attrs.rank(p, "s_" + str(SPELLS[id][1])) >= LEARN_AT[int(SPELLS[id][2])]

static func known(p: Dictionary) -> Array:
	return ORDER.filter(func(id): return knows(p, id))

## Reads a scroll: true when it taught the spell (it is used up), false when the hero knew it already
static func learn(w, p: Dictionary, id: String) -> bool:
	if not SPELLS.has(id) or knows(p, id): return false
	var b := book(p).duplicate()
	b.append(id)
	p["book"] = b
	if w != null:
		w._spawn_float(p["x"], p["y"] - 0.8, "LEARNED %s!" % name_of(id).to_upper(), "crit")
		w.log_line = "%s learned %s. Put it on a spell key in the %s screen" % [p["name"], name_of(id), "Spellbook"]
		w.stat_add(p, "scrolls", 1)
		# a free key gets it at once
		var sl := slots(p)
		for i in 5:
			if sl[i] == "-":
				sl[i] = id; p["sl"] = sl; break
	return true

# ---------------------------------------------------------------- staffs
static func is_staff(it: Dictionary) -> bool:
	return str(it.get("wt", "")) in STAFFS

## Gives a new staff its school and three of its four spells
static func imbue(rng: RandomNumberGenerator, it: Dictionary) -> void:
	if not is_staff(it) or it.has("sps"): return
	var sch: String = SCHOOLS[rng.randi() % SCHOOLS.size()]
	var four: Array = ORDER.filter(func(id): return school_of(id) == sch)
	four.remove_at(rng.randi() % 4)
	it["sch"] = sch; it["sps"] = four

## The three spells of a staff. One from before 6.5.0 gets them from its name, always the same
static func staff_spells(it: Dictionary) -> Array:
	if not is_staff(it): return []
	var s = it.get("sps", null)
	if s is Array and s.size() == 3: return s
	var h := absi(hash(str(it.get("name", "")) + str(it.get("wt", ""))))
	var sch: String = SCHOOLS[h % SCHOOLS.size()]
	var four: Array = ORDER.filter(func(id): return school_of(id) == sch)
	four.remove_at((h / 7) % 4)
	return four

static func staff_school(it: Dictionary) -> String:
	var s := staff_spells(it)
	return school_of(str(s[0])) if not s.is_empty() else ""

static func held_staff(p: Dictionary) -> Dictionary:
	var it: Dictionary = p.get("gear", {}).get("weapon", {})
	return it if is_staff(it) else {}

# ---------------------------------------------------------------- the five keys
static func slots(p: Dictionary) -> Array:
	var s = p.get("sl", null)
	if s is Array and s.size() == 5: return s
	return ["", "", "", "", ""]

static func slot(p: Dictionary, i: int) -> String:
	return str(slots(p)[i]) if i >= 0 and i < 5 else ""

## Net code of a key change: key * 64 + what (ORDER index, CLASS_SPELL or EMPTY)
const CLASS_SPELL := 63
const EMPTY := 62
static func set_slot(p: Dictionary, code: int) -> bool:
	var i := code / 64; var v := code % 64
	if code < 0 or i >= 5: return false
	var sl := slots(p).duplicate()
	if v == CLASS_SPELL: sl[i] = ""
	elif v == EMPTY: sl[i] = "-"
	elif v < ORDER.size() and knows(p, ORDER[v]):
		var id: String = ORDER[v]
		for k in 5: # one spell sits on one key
			if sl[k] == id: sl[k] = ""
		sl[i] = id
	else: return false
	p["sl"] = sl
	return true

# ---------------------------------------------------------------- casting
static func cds(p: Dictionary) -> Dictionary:
	var c = p.get("mcd", null)
	if not c is Dictionary:
		c = {}; p["mcd"] = c
	return c

static func left(p: Dictionary, id: String) -> float:
	var c = p.get("mcd", null)
	return float(c.get(id, 0.0)) if c is Dictionary else 0.0

static func tick(p: Dictionary, dt: float) -> void:
	var c = p.get("mcd", null)
	if not c is Dictionary or c.is_empty(): return
	for id in c.keys():
		c[id] = float(c[id]) - dt
		if float(c[id]) <= 0.0: c.erase(id)

static func cost(w, p: Dictionary, id: String) -> float:
	var base := float(SPELLS[id][4])
	var cut: float = (1.0 - w.ev(p, "mpcost") / 100.0) * (1.0 - w.gpow(p, "Hat") / 100.0)
	if w.uses_fury(p): return minf(100.0, base * 2.5) * cut
	return base * (1.0 + float(p.get("lv", 1)) * 0.02) * cut

static func wait(w, p: Dictionary, id: String) -> float:
	return float(SPELLS[id][5]) * (1.0 - w.gpow(p, "Tome") / 100.0) * (1.0 - w.ev(p, "cdr") / 100.0) * Attrs.cut(p, "cast")

## Damage of a cast: attack x power x school ranks (+6% each), +20% from a staff of its school
static func power(p: Dictionary, id: String, staff: bool) -> float:
	var sch := school_of(id)
	return float(p["atk"]) * float(SPELLS[id][6]) * (1.0 + Attrs.val(p, "s_" + sch) / 100.0) * (STAFF_BONUS if staff else 1.0)

## A spell key or a staff key. True when it went off
static func cast(w, pid: String, id: String, staff: bool) -> bool:
	if not w.players.has(pid) or not SPELLS.has(id): return false
	var p: Dictionary = w.players[pid]
	if not p["alive"] or w.is_safe: return false
	if not staff and not knows(p, id): return false
	if staff and not id in staff_spells(held_staff(p)): return false
	if left(p, id) > 0.0 or float(p.get("chan_t", 0.0)) > 0.0: return false
	var mp := cost(w, p, id)
	if float(p["mp"]) < mp:
		w._spawn_float(p["x"], p["y"] - 0.6, "NO FURY" if w.uses_fury(p) else "NO MANA", "err"); return false
	p["mp"] = float(p["mp"]) - mp
	w.echo_refund(p, mp)
	cds(p)[id] = wait(w, p, id)
	w._spawn_float(p["x"], p["y"] - 0.8, name_of(id).to_upper(), "gold")
	w._healer = p
	w._hit_el = school_of(id) # 6.6.0 monsters weak or hard against its school
	_effect(w, pid, id, staff)
	w._hit_el = ""
	w._healer = {}
	w.Spells._multicast(w)
	w.stat_add(p, "school_casts", 1)
	return true

static func _effect(w, pid: String, id: String, staff: bool) -> void:
	var Sp = w.Spells
	var p: Dictionary = w.players[pid]
	var sch := school_of(id)
	var at := Vector2(p["x"], p["y"])
	var face := Vector2(p["fx"], p["fy"]).normalized()
	if face.length_squared() < 0.01: face = Vector2.RIGHT
	var dmg := power(p, id, staff)
	var size := Attrs.mult(p, "size")
	match str(SPELLS[id][3]):
		"bolt":
			var pr: Dictionary = Sp._shot(w, pid, at, face, 9.5 if sch != "storm" else 13.0, int(dmg), 1.3, "", id == "bone_spear")
			pr["el"] = sch; pr["col"] = BOLT_COL[sch]
		"nova":
			var r := 2.6 * size
			var fx := {"x": at.x, "y": at.y, "t": 0.4, "crit": true, "rad": r}
			if sch in ["fire", "demon"]: fx["fire"] = true
			elif sch == "ice": fx["ice"] = true
			elif sch == "holy": fx["heal"] = true
			w.slashes.append(fx)
			var drained := 0
			for e in Sp._around(w, at, r):
				touch(w, p, e, sch, int(dmg))
				if sch == "ice": Sp._stun(e, 1.0, true)
				elif sch == "storm": Sp._stun(e, 0.8)
				if sch == "necro": drained += int(dmg)
				Sp._hit(w, p, e, int(dmg), (Vector2(e["x"], e["y"]) - at).normalized())
			if drained > 0 and p["alive"]: w._heal_hero(p, mini(int(drained * 0.15 * w.deep_heal()), int(p["max_hp"] * 0.2)))
			if sch == "holy":
				for q in Sp._friends(w, at, r + 1.5): w._heal_hero(q, maxi(1, int(q["max_hp"] * 0.08 * w.deep_heal())))
		"zone":
			var z: Array = ZONE[id]
			var spot: Vector2 = at if str(z[0]) in ["bones", "holy"] else Sp._reach(w, at, face, Sp._aimed(p, 4.0, 6.0))
			var g: Dictionary = Sp._ground(w, pid, spot, str(z[0]), float(z[2]), maxi(1, int(dmg)), float(z[1]) * size)
			g["r"] = float(z[1]) * size
			if str(z[0]) == "holy": g["m"] = 1.0 + Attrs.val(p, "s_" + sch) / 100.0
		"chain":
			var from := at; var hit_ids := []
			for k in 5:
				var best: Dictionary = {}; var bd := 7.0 if k == 0 else 3.5
				for e in w.enemies:
					if e["id"] in hit_ids: continue
					var d := from.distance_to(Vector2(e["x"], e["y"]))
					if d < bd and w.has_los(from.x, from.y, e["x"], e["y"]): bd = d; best = e
				if best.is_empty(): break
				hit_ids.append(best["id"])
				w.slashes.append({"x": best["x"], "y": best["y"], "t": 0.25, "crit": true, "rad": 0.6, "bx": from.x, "by": from.y})
				from = Vector2(best["x"], best["y"])
				Sp._stun(best, 0.3)
				Sp._hit(w, p, best, int(dmg * pow(0.85, k)), Vector2.ZERO)
		"summon":
			var most := 2 if Attrs.rank(p, "s_" + sch) >= Attrs.MAX else 1
			Sp._minion(w, pid, at + face * 1.0, str(SUMMON_MK[id]), SUMMON_LIFE, maxi(1, int(dmg)), most, float(SPELLS[id][6]))
			var t: Dictionary = w.totems[-1]
			t["fade"] = true; t["t"] = SUMMON_LIFE; t["life"] = SUMMON_LIFE # a school summon lasts 25 s, a Summoner's too

## What a school does to a foe it touches (bolts, novas, the summons' blows)
static func touch(w, p: Dictionary, e: Dictionary, sch: String, dmg: int) -> void:
	match sch:
		"fire": w.ignite(e, p, 3.0, 0.35)
		"ice": w.Spells._slow(e, 2.0)
		"storm": w.Spells._stun(e, 0.3)
		"poison": w.envenom(e, p, 4.0, 0.55)
		"necro":
			if p["alive"] and int(p["hp"]) < int(p["max_hp"]): w._heal_hero(p, maxi(1, mini(int(dmg * 0.12 * w.deep_heal()), int(p["max_hp"] * 0.04))))
		"demon":
			w.ignite(e, p, 3.0, 0.3)
			w.Arms.bleed(w, e, p, 3.0, 0.25)
		"holy":
			var low: Dictionary = {}; var lr := 1.0
			for q in w.players.values():
				var r := float(q["hp"]) / maxf(1.0, float(q["max_hp"]))
				if q["alive"] and r < lr and Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() < 7.0: lr = r; low = q
			if not low.is_empty(): w._heal_hero(low, maxi(1, int(low["max_hp"] * 0.03 * w.deep_heal())))

# ---------------------------------------------------------------- scrolls
## A scroll on the floor (item "SC"). Walking on it teaches the spell; one the hero knows stays for friends
static func drop_scroll(w, at: Vector2, id := "") -> void:
	if id == "": id = ORDER[w.rng.randi() % ORDER.size()]
	w.items.append({"k": "SC", "x": at.x, "y": at.y, "sp": id})

## Chance of a scroll from a kill or a chest: bosses often, elites and chests sometimes
static func maybe_scroll(w, at: Vector2, chance: float) -> void:
	if int(w.floor_num) < 2 or w.rng.randf() >= chance: return
	drop_scroll(w, at + Vector2(w.rng.randf_range(-0.3, 0.3), w.rng.randf_range(-0.3, 0.3)))

## Walking over a scroll. True = used up
static func take_scroll(w, p: Dictionary, it: Dictionary) -> bool:
	if learn(w, p, str(it.get("sp", ""))): return true
	if w.time_s - float(p.get("scr_msg", -9.0)) > 2.0:
		p["scr_msg"] = w.time_s
		w._spawn_float(p["x"], p["y"] - 0.6, "KNOWN, LEFT FOR FRIENDS", "ok")
	return false

## Market price of a scroll: later spells of a school cost more
static func scroll_price(w, id: String) -> int:
	var base: float = (50.0 + w.floor_num * 12.0) * (1.0 + int(SPELLS[id][2]) * 0.6)
	base *= 1.0 + w.rng.randf_range(-0.3, 0.3)
	return maxi(5, int(round(base / 5.0)) * 5)

## A line for tips: mana, wait and school
static func info(w, p: Dictionary, id: String) -> String:
	return "%s school, %d %s, every %.1f s" % [SCHOOL_NAME[school_of(id)], ceili(cost(w, p, id)), "fury" if w.uses_fury(p) else "mana", wait(w, p, id)]
