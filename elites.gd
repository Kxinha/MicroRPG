extends RefCounted
# What the elite affixes do. World.AFFIXES picks them; this file gives each one its trick.
#  Vampiric    heals when it hits (world.gd)          Swift       walks faster (world.gd)
#  Armored     takes 30% less damage (world.gd)       Relentless  never knocked back (world.gd)
#  Berserk     below half life hits 60% harder and attacks faster
#  Arcane      throws a slow orb every few seconds
#  Molten      leaves a pool of fire where it dies
#  Frozen      its blows slow you down
#  Teleporter  blinks next to its target
#  Splitter    splits into two smaller ones when it dies
#  Shielded    a shield of 30% of its life must break first
# From floor 60 some elites get a second affix (e["affix2"]).

const DOUBLE_FROM := 60
const ORB_EVERY := 3.2
const BLINK_EVERY := 6.0

static func has(e: Dictionary, a: String) -> bool:
	return str(e.get("affix", "")) == a or str(e.get("affix2", "")) == a or str(e.get("affix3", "")) == a or str(e.get("affix4", "")) == a

## Right after an elite is made
static func on_spawn(w, e: Dictionary, lr: RandomNumberGenerator) -> void:
	if str(e.get("affix", "")) == "": return
	if w.floor_num >= DOUBLE_FROM and lr.randf() < minf(0.45, 0.15 + (w.floor_num - DOUBLE_FROM) * 0.002):
		var a2: String = w.AFFIXES[lr.randi() % w.AFFIXES.size()]
		if a2 != str(e["affix"]):
			e["affix2"] = a2
			e["name"] = a2 + " " + str(e["name"])
	if has(e, "Shielded"): e["shd"] = maxi(1, int(int(e["max_hp"]) * 0.3))
	if has(e, "Swift") and str(e.get("affix2", "")) == "Swift": e["spd"] = float(e["spd"]) * 1.25

# Boss affixes (5.10.0): from floor 30 every boss rolls one, from floor 100 two, so no two fights
# play the same. No Splitter, Teleporter, Swift or Molten (its pool would outlive the fight).
const BOSS_FROM := 30
const BOSS_TWO := 100
const BOSS_POOL := ["Shielded", "Berserk", "Frozen", "Arcane", "Vampiric", "Armored"]

static func on_boss(w, e: Dictionary, lr: RandomNumberGenerator) -> void:
	if w.floor_num < BOSS_FROM: return
	var pool := BOSS_POOL.duplicate()
	var a: String = pool[lr.randi() % pool.size()]
	pool.erase(a)
	e["affix"] = a
	if w.floor_num >= BOSS_TWO: e["affix2"] = pool[lr.randi() % pool.size()]
	if has(e, "Shielded"): e["shd"] = maxi(1, int(int(e["max_hp"]) * 0.3))

## Affixes of a boss for its life bar, as "Shielded, Frozen" or ""
static func boss_tag(e: Dictionary) -> String:
	var t := []
	for k in ["affix", "affix2", "affix3"]:
		if str(e.get(k, "")) != "": t.append(str(e[k]))
	return ", ".join(t)

## The damage a hit on it really does (Shielded)
static func absorb(w, e: Dictionary, dmg: int) -> int:
	var s := int(e.get("shd", 0))
	if s <= 0: return dmg
	var take := mini(s, dmg)
	e["shd"] = s - take
	if int(e["shd"]) <= 0: w._spawn_float(e["x"], e["y"] - 0.6, "SHIELD BROKEN", "gold")
	return dmg - take

## Strength of its melee blow
static func melee_atk(e: Dictionary) -> int:
	var a := int(e["atk"])
	if has(e, "Berserk") and float(e["hp"]) < float(e["max_hp"]) * 0.5: a = int(a * 1.6)
	return a

## After its melee blow landed on a hero
static func on_melee(w, e: Dictionary, p: Dictionary) -> void:
	if has(e, "Frozen"):
		p["slow_t"] = maxf(float(p.get("slow_t", 0.0)), 2.0)
	if has(e, "Berserk") and float(e["hp"]) < float(e["max_hp"]) * 0.5:
		e["cd"] = float(e["cd"]) * 0.6

## Every tick while it chases a hero
static func tick(w, e: Dictionary, p: Dictionary, dir: Vector2, dist: float, dt: float) -> void:
	if has(e, "Arcane"):
		e["orb_t"] = float(e.get("orb_t", ORB_EVERY)) - dt
		if float(e["orb_t"]) <= 0.0 and dist < 7.0:
			e["orb_t"] = ORB_EVERY
			w.projectiles.append({"x": e["x"], "y": e["y"], "vx": dir.x * 3.2, "vy": dir.y * 3.2, "dmg": int(e["atk"]), "t": 2.6, "from_player": false, "col": "enemy"})
	if has(e, "Teleporter"):
		e["blink_t"] = float(e.get("blink_t", BLINK_EVERY * 0.5)) - dt
		if float(e["blink_t"]) <= 0.0 and dist > 2.5 and dist < 9.0:
			e["blink_t"] = BLINK_EVERY
			var c := Vector2i(int(p["x"] - dir.x * 1.2), int(p["y"] - dir.y * 1.2))
			if w._can_stand(c.x + 0.5, c.y + 0.5):
				w.slashes.append({"x": e["x"], "y": e["y"], "t": 0.25, "crit": false, "rad": 0.6})
				e["x"] = c.x + 0.5; e["y"] = c.y + 0.5
				e["cd"] = maxf(float(e["cd"]), 0.5) # a moment to react
				w._spawn_float(e["x"], e["y"] - 0.5, "BLINK", "err")

## When it dies
static func on_death(w, e: Dictionary) -> void:
	if str(e.get("affix", "")) == "" or e.get("split", false): return
	if has(e, "Molten"):
		w._add_zone(Vector2(e["x"], e["y"]), 1.3, 3.5, maxi(1, int(e["atk"]) / 2))
	if has(e, "Splitter") and not e.get("minion", false):
		for _i in 2:
			w._spawn_minion(str(e["k"]), float(e["x"]), float(e["y"]))
			var s: Dictionary = w.enemies[-1]
			s["max_hp"] = maxi(1, int(int(e["max_hp"]) * 0.3)); s["hp"] = s["max_hp"]
			s["atk"] = maxi(1, int(int(e["atk"]) * 0.6)); s["split"] = true; s["name"] = "Split " + str(s["name"])
		w._spawn_float(e["x"], e["y"] - 0.5, "SPLIT!", "err")
