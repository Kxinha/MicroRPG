extends RefCounted
# Deadly mutators (5.16.0): from floor 10 on, the random twist of a floor (World.MUTATORS, same chance as
# before, never on boss floors or sanctuaries) may also be one of these. They change how a floor is played,
# not only its numbers, and they pay for it. Pandemonium holds two of them at once.
# World.mutator holds the name; World.mut_x holds the state of the floor:
#   {"sub": [two names] (Pandemonium), "t0", "r0", "dur" (Collapse), "paid" (No Retreat)}

const FROM := 10
## name: [rules shown in the game, glyph of hud_fx.gd]
const LIST := {
	"Bloodmoon":    ["Monsters heal 20% of their life with every blow that lands. +60% XP", "moon"],
	"Vengeful":     ["Every slain monster sends a fast spirit that explodes on you. +50% XP", "skull"],
	"Splitter":     ["Monsters split in two smaller ones when they die. +40% XP and gold", "swarm"],
	"Thorns":       ["Monsters hurt you back for a quarter of the damage you deal. +50% gold", "sword"],
	"Silence":      ["No spells, no class skill, no ultimate. Only plain attacks. Double gear drops", "cross"],
	"Drought":      ["Mana never comes back and fury never builds. +60% XP", "flask"],
	"Bleeding":     ["You lose 1% of your life every second, each kill gives 3% back. +50% XP", "drop"],
	"Glass Cannon": ["Everyone deals double damage, you and the monsters. +70% XP", "diamond"],
	"Hunted":       ["An unseen hunter stalks you, seen only up close. Slay it for a Legendary piece", "eye"],
	"Collapse":     ["The floor crumbles toward the stairs, out there you burn. +80% gold", "hourglass"],
	"Doom Clock":   ["The Reaper comes after 40 seconds. Much better gear", "hourglass"],
	"Leech Floor":  ["Stand still and the floor drains your life. +40% XP", "target"],
	"Mirror":       ["Every monster has a shadow twin with half its life. +60% XP", "star"],
	"No Retreat":   ["The stairs open only when every monster is dead. A chest for every hero then", "crown"],
	"Elite Pack":   ["Every room has a pack of three elites. Elites often drop strong gear", "crown"],
	"Pandemonium":  ["Two deadly mutators at once, and the pay of both", "flame"],
}
const KEYS := ["Bloodmoon", "Vengeful", "Splitter", "Thorns", "Silence", "Drought", "Bleeding", "Glass Cannon",
	"Hunted", "Collapse", "Doom Clock", "Leech Floor", "Mirror", "No Retreat", "Elite Pack", "Pandemonium"]
const COL := Color(1.0, 0.3, 0.2)

const BLOOD_HEAL := 0.20
const THORN_SHARE := 0.25
const THORN_HIT := 0.03   ## of the hero's life, at most, from one blow
const THORN_SEC := 0.15   ## of the hero's life, at most, in one second
const BLEED := 0.01       ## of the hero's life every second
const BLEED_BACK := 0.03  ## of the hero's life for a kill
const LEECH_WAIT := 0.8   ## seconds standing still before the floor drinks
const LEECH := 0.06       ## of the hero's life every second while standing
const COLLAPSE_GRACE := 25.0
const COLLAPSE_MIN := 6.0
const COLLAPSE_BURN := 0.08 ## of the hero's life every second out of the ring
const DOOM_T := 40.0
const HUNTER_SEEN := 4.0  ## tiles: closer than this the hunter shows
const HUNTER_HP := 6.0
const HUNTER_ATK := 1.5
const MIRROR_CAP := 500   ## monsters on a floor before Mirror stops adding twins
const PACK := 3
const PACK_DROP := 0.25   ## chance an elite drops a boss grade piece under Elite Pack
const DOOM_LUCK := 60.0

static func is_deadly(m: String) -> bool:
	return LIST.has(m)

## Is this deadly mutator on the floor, alone or inside Pandemonium
static func has(w, k: String) -> bool:
	if w.mutator == k: return true
	return w.mutator == "Pandemonium" and w.mut_x is Dictionary and k in w.mut_x.get("sub", [])

## Every deadly mutator on the floor (Pandemonium gives its two)
static func active(w) -> Array:
	if w.mutator == "Pandemonium" and w.mut_x is Dictionary: return Array(w.mut_x.get("sub", []))
	return [w.mutator] if LIST.has(w.mutator) else []

## Pandemonium draws its two from the floor's own seed, apart from the map rng
static func roll(w) -> void:
	w.mut_x = {}
	if w.mutator != "Pandemonium": return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 6151 + w.floor_num * 7907
	var pool: Array = KEYS.filter(func(k): return k != "Pandemonium")
	var a: String = pool[lr.randi() % pool.size()]
	pool.erase(a)
	w.mut_x = {"sub": [a, str(pool[lr.randi() % pool.size()])]}

## The rules of the floor's mutator in one line
static func text(w) -> String:
	if w.mutator == "Pandemonium":
		var sub := active(w)
		if sub.size() == 2: return "%s and %s at once. %s %s" % [sub[0], sub[1], LIST[sub[0]][0], LIST[sub[1]][0]]
	return str(w.MUTATORS.get(w.mutator, ""))

static func glyph(m: String) -> String:
	return str(LIST[m][1]) if LIST.has(m) else "star"

# ---------- the floor is made ----------
## A new monster: Glass Cannon doubles its blows
static func on_spawn(w, e: Dictionary) -> void:
	if has(w, "Glass Cannon"): e["atk"] = int(e["atk"]) * 2

## How many elites a room of this floor must hold
static func pack(w) -> int:
	return PACK if has(w, "Elite Pack") else 0

## After the kill quota is set: what comes on top of it (twins, the hunter) and the floor rules
static func after_spawn(w) -> void:
	if active(w).is_empty(): return
	if has(w, "No Retreat"): w.need_kills = w.enemies.size()
	if has(w, "Mirror"):
		for e in w.enemies.duplicate():
			if w.enemies.size() >= MIRROR_CAP: break
			if e["k"] == "B" or e["k"] == "Q" or e.get("minion", false): continue
			_twin(w, e, "Shadow " + str(e["name"]), 0.5, 0.7)
			w.enemies[-1]["mir"] = true
	if has(w, "Hunted"): _hunter(w)
	if has(w, "Collapse"):
		var r0 := Vector2(w.w, w.h).length()
		w.mut_x["t0"] = w.time_s; w.mut_x["r0"] = r0; w.mut_x["dur"] = 60.0 + r0 * 1.2
	if has(w, "Doom Clock"):
		w.reaper = {"left": DOOM_T, "on": false, "x": 0.0, "y": 0.0, "cd": 0.0}

## A copy of a monster as a minion (it pays a little and never counts for the stairs)
static func _twin(w, e: Dictionary, nm: String, life: float, might: float) -> void:
	var k := str(e["k"])
	w._spawn_minion(k if w.ENEMY_DEFS.has(k) or w.Deep.DEFS.has(k) or w.VoidR.DEFS.has(k) else "S", float(e["x"]), float(e["y"]))
	var t: Dictionary = w.enemies[-1]
	t["name"] = nm
	t["max_hp"] = maxi(1, int(float(e["max_hp"]) * life)); t["hp"] = t["max_hp"]
	t["atk"] = maxi(1, int(round(float(e["atk"]) * might)))
	t["spd"] = float(e["spd"])
	t["state"] = "PATROL"; t["mem_t"] = 0.0

static func _hunter(w) -> void:
	var fp := Vector2i(int(w.stairs.x), int(w.stairs.y))
	var best := -1.0
	for _i in 24: # somewhere between the start and the stairs, out of sight
		var c := Vector2i(w.rng.randi_range(1, w.w - 2), w.rng.randi_range(1, w.h - 2))
		if w._solid(w._tile(c.x, c.y)): continue
		var d := Vector2(c).distance_to(Vector2(w.spawn_pt))
		if d > 14.0 and (best < 0.0 or absf(d - 22.0) < best): best = absf(d - 22.0); fp = c
	w._spawn_enemy(fp, false, "K")
	var e: Dictionary = w.enemies[-1]
	e["max_hp"] = int(float(e["max_hp"]) * HUNTER_HP); e["hp"] = e["max_hp"]
	e["atk"] = int(round(float(e["atk"]) * HUNTER_ATK))
	e["spd"] = float(e["spd"]) * 1.1
	e["name"] = "The Hunter"; e["stk"] = true

## Hidden from this point of view: the hunter shows only up close
static func hidden(e: Dictionary, x: float, y: float) -> bool:
	return e.get("stk", false) and Vector2(float(e["x"]) - x, float(e["y"]) - y).length() > HUNTER_SEEN

# ---------- every frame (host) ----------
static func tick(w, dt: float) -> void:
	if w.is_safe or w.mutator == "": return
	var act := active(w)
	if act.is_empty(): return
	var sec := int(w.time_s) != int(w.time_s - dt)
	var half := int(w.time_s * 2.0) != int((w.time_s - dt) * 2.0)
	for p in w.players.values():
		if not p["alive"]: continue
		if sec and has(w, "Bleeding"): _drain(w, p, BLEED, false, "bleeding")
		if has(w, "Leech Floor"):
			var still: bool = absf(float(p["ix"])) < 0.05 and absf(float(p["iy"])) < 0.05 and float(p.get("dash_t", 0.0)) <= 0.0 and float(p.get("chan_t", 0.0)) <= 0.0
			p["lch"] = float(p.get("lch", 0.0)) + dt if still else 0.0
			if half and float(p["lch"]) > LEECH_WAIT: _drain(w, p, LEECH * 0.5, true, "the hungry floor")
		if half and has(w, "Collapse") and _outside(w, float(p["x"]), float(p["y"])): _drain(w, p, COLLAPSE_BURN * 0.5, true, "the collapse", true)
	if half and has(w, "Collapse") and radius(w) < float(w.mut_x.get("r0", 0.0)):
		for e in w.enemies: # what stands out there falls with the floor, and pays nothing
			if e["k"] != "B" and int(e["hp"]) > 0 and _outside(w, float(e["x"]), float(e["y"])): e["hp"] = 0; e["boom"] = true
	if has(w, "Hunted"):
		for e in w.enemies:
			if not e.get("stk", false): continue
			var pid: String = w._nearest_player_any(e["x"], e["y"])
			if pid != "": e["hunt"] = pid; e["hunt_t"] = 99.0
	if has(w, "No Retreat") and not w.mut_x.get("paid", false) and w.floor_kills >= w.need_kills:
		w.mut_x["paid"] = true
		for p in w.players.values():
			if not p["alive"]: continue
			w._drop_at = Vector2(p["x"], p["y"])
			w._roll_gear_drop(p, "chest"); w._roll_gear_drop(p, "chest")
			p["gold"] = int(p["gold"]) + 60 + w.floor_num * 20
		w._drop_at = Vector2.INF
		w.log_line = "No Retreat survived. A chest for every hero"
	if sec:
		for p in w.players.values(): p["thb"] = 0.0 # the Thorns budget of this second

## Life lost to a rule of the floor. Bleeding never kills, the rest does
static func _drain(w, p: Dictionary, frac: float, kills: bool, src: String, show := false, dodge := true) -> void:
	if dodge and kills and float(p["invuln"]) > 0.0: return
	var dmg := maxi(1, int(float(p["max_hp"]) * frac))
	if not kills:
		if int(p["hp"]) > 1: p["hp"] = maxi(1, int(p["hp"]) - dmg)
		return
	if show: w._true_damage(p, frac, src); return
	p["hp"] = int(p["hp"]) - dmg; p["flash"] = 0.16
	if p["hp"] <= 0 and (w._dbg_save(p) or w._eternal_save(p)): return
	if p["hp"] <= 0:
		p["hp"] = 0; p["alive"] = false
		w.log_line = "%s was slain by %s" % [p["name"], src]

## Collapse: how far from the stairs the floor still holds
static func radius(w) -> float:
	var r0 := float(w.mut_x.get("r0", 0.0))
	if r0 <= 0.0: return INF
	var k := clampf((w.time_s - float(w.mut_x.get("t0", 0.0)) - COLLAPSE_GRACE) / maxf(1.0, float(w.mut_x.get("dur", 1.0))), 0.0, 1.0)
	return lerpf(r0, COLLAPSE_MIN, k)

static func _outside(w, x: float, y: float) -> bool:
	return Vector2(x - w.stairs.x, y - w.stairs.y).length() > radius(w)

# ---------- fights ----------
## A monster's melee blow landed
static func on_enemy_melee(w, e: Dictionary) -> void:
	if has(w, "Bloodmoon") and int(e["hp"]) < int(e["max_hp"]):
		e["hp"] = mini(int(e["max_hp"]), int(e["hp"]) + maxi(1, int(float(e["max_hp"]) * BLOOD_HEAL)))

## Damage of a hero's blow
static func dmg_mult(w) -> float:
	return 2.0 if has(w, "Glass Cannon") else 1.0

## A hero's blow landed for dmg: Thorns bites back
static func on_player_hit(w, p: Dictionary, dmg: int) -> void:
	if not has(w, "Thorns") or dmg <= 0 or not p["alive"]: return
	var mx := float(p["max_hp"])
	var back := minf(float(dmg) * THORN_SHARE, mx * THORN_HIT)
	back = minf(back, mx * THORN_SEC - float(p.get("thb", 0.0)))
	if back < 1.0: return
	p["thb"] = float(p.get("thb", 0.0)) + back
	_drain(w, p, back / mx, true, "thorns", false, false) # your own blow: no dodging it

## A monster died to a hero
static func on_kill(w, p: Dictionary, e: Dictionary) -> void:
	if active(w).is_empty(): return
	var plain: bool = e["k"] != "B" and e["k"] != "Q" and not e.get("minion", false) and not e.get("stk", false)
	if has(w, "Bleeding") and p["alive"]: p["hp"] = mini(int(p["max_hp"]), int(p["hp"]) + maxi(1, int(float(p["max_hp"]) * BLEED_BACK)))
	if plain and has(w, "Splitter"):
		for _s in 2: _twin(w, e, "Lesser " + str(e["name"]), 0.4, 0.6); w.enemies[-1]["state"] = "CHASE"
	if plain and has(w, "Vengeful"):
		w._spawn_minion("E", float(e["x"]), float(e["y"]))
		w.enemies[-1]["name"] = "Vengeful Spirit"; w.enemies[-1]["spd"] = 3.4
	if has(w, "Elite Pack") and str(e.get("affix", "")) != "" and w.rng.randf() < PACK_DROP: w._roll_gear_drop(p, "boss")
	if e.get("stk", false):
		var r := 4 + int(w.rng.randf() < 0.2)
		w._give_gear(p, w.make_item(w._pick_slot(), r, str(p["cls"])), r)
		w.log_line = "%s slew The Hunter" % p["name"]

## Silence: the hero cannot cast. Shows why, now and then
static func silenced(w, p: Dictionary) -> bool:
	if not has(w, "Silence"): return false
	if int(w.time_s * 2.0) != int(float(p.get("sil_t", -1.0)) * 2.0):
		p["sil_t"] = w.time_s; w._spawn_float(p["x"], p["y"] - 0.6, "SILENCED", "err")
	return true

static func no_mana(w) -> bool:
	return has(w, "Drought")

# ---------- pay ----------
static func xp_mult(w) -> float:
	var m := 1.0
	for k in active(w):
		match k:
			"Bloodmoon", "Drought", "Mirror": m += 0.6
			"Vengeful", "Bleeding": m += 0.5
			"Splitter", "Leech Floor": m += 0.4
			"Glass Cannon": m += 0.7
	return m

static func gold_mult(w) -> float:
	var m := 1.0
	for k in active(w):
		match k:
			"Splitter": m += 0.4
			"Thorns": m += 0.5
			"Collapse": m += 0.8
	return m

static func drop_mult(w) -> float:
	return 2.0 if has(w, "Silence") else 1.0

static func luck(w) -> float:
	return DOOM_LUCK if has(w, "Doom Clock") else 0.0
