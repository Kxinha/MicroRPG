extends RefCounted
# Arsenal (6.0.0): what each weapon cuts, pierces or crushes, and what the weight of the armor does.
# No state here, world.gd calls in.
#
#  Slash  (s): bleeding, damage over time
#  Pierce (p): opens the armor, the enemy takes more damage from everyone for a while
#  Blunt  (b): slows, and sometimes stuns for a moment (bosses only slow)
#
# The numbers of a weapon add up to 1. Magic weapons (Staff, Wand, Scepter) have none.
const DT := {
	"Sword": {"s": 0.6, "p": 0.4}, "Axe": {"s": 1.0}, "Battleaxe": {"s": 0.8, "b": 0.2}, "Spear": {"p": 1.0},
	"Halberd": {"s": 0.6, "p": 0.4}, "Poleaxe": {"s": 0.5, "b": 0.5}, "Dagger": {"p": 0.6, "s": 0.4},
	"Shortsword": {"s": 0.5, "p": 0.5}, "Hammer": {"b": 1.0}, "Maul": {"b": 1.0}, "Mace": {"b": 0.8, "p": 0.2},
	"Flail": {"b": 1.0}, "Club": {"b": 1.0}, "Knuckles": {"b": 1.0}, "Greatsword": {"s": 1.0}, "Katana": {"s": 1.0},
	"Scythe": {"s": 1.0}, "Bow": {"p": 1.0}, "Longbow": {"p": 1.0}, "Crossbow": {"p": 1.0}, "Throwing": {"p": 0.6, "s": 0.4},
}
const DT_NAME := {"s": "Slash", "p": "Pierce", "b": "Blunt"}
const DT_FX := {"s": "bleeding", "p": "opens armor", "b": "slows, may stun"}
## Made for two hands. Today only the text says it; dual wield will use it.
const TWO_HANDED := ["Greatsword", "Maul", "Poleaxe", "Halberd", "Battleaxe", "Scythe", "Longbow", "Crossbow", "Staff", "Spear"]

const PROC := 0.16      ## chance of the effect of a hit that is all of one type
const BLEED_T := 4.0    ## seconds
const BLEED_M := 0.22   ## of the hero's attack, every 0.5 s
const SHRED_T := 4.0
const SHRED := 0.15     ## more damage taken while the armor is open (Crushing makes it 25%)
const SLOW_T := 1.6
const STUN_T := 0.55
const STUN_SHARE := 0.35 ## of the blunt procs also stun

static func text(wt: String) -> String:
	var d: Dictionary = DT.get(wt, {})
	if d.is_empty(): return ""
	var parts := []
	for k in ["s", "p", "b"]:
		if d.has(k): parts.append("%s %d%%" % [DT_NAME[k], int(round(float(d[k]) * 100.0))])
	return ", ".join(parts)

static func fx_text(wt: String) -> String:
	var d: Dictionary = DT.get(wt, {})
	var parts := []
	for k in ["s", "p", "b"]:
		if d.has(k): parts.append(DT_FX[k])
	return ", ".join(parts)

## The damage of a blow after an open armor, then the rolls of its effects. w is the World.
const Attrs := preload("res://attrs.gd") # Strength makes the effects stronger, Dexterity more likely (6.4.0)

static func on_hit(w, p: Dictionary, e: Dictionary, wt: String, dmg: int, is_crit: bool) -> int:
	if float(e.get("shred_t", 0.0)) > 0.0: dmg = int(round(dmg * (1.0 + float(e.get("shred_m", SHRED)))))
	var d: Dictionary = DT.get(wt, {})
	if d.is_empty(): return dmg
	var boss: bool = str(e.get("k", "")) == "B"
	var luck := 1.0 + (0.5 if is_crit else 0.0)
	for k in d:
		if w.rng.randf() >= (PROC + Attrs.proc_bonus(p, k)) * float(d[k]) * luck: continue
		match k:
			"s": bleed(w, e, p, BLEED_T, BLEED_M * Attrs.mult(p, "bleedx") * (3.0 if wt == "Battleaxe" and w.gpow(p, "Battleaxe") > 0 and w.rng.randi() % 100 < w.gpow(p, "Battleaxe") else 1.0))
			"p": shred(e, SHRED * Attrs.mult(p, "apen"), SHRED_T)
			"b":
				var im := Attrs.mult(p, "impact")
				e["slow_t"] = maxf(float(e.get("slow_t", 0.0)), SLOW_T * im)
				if not boss and w.rng.randf() < STUN_SHARE:
					e["stun_t"] = maxf(float(e.get("stun_t", 0.0)), STUN_T * im)
					w._spawn_float(e["x"], e["y"] - 0.4, "STUN", "dmg")
	return dmg

static func bleed(w, e: Dictionary, p: Dictionary, secs: float, mult: float) -> void:
	var dd := maxi(1, int(w.dot_power(p) * mult))
	if float(e.get("bld_t", 0.0)) <= 0.0 or dd > int(e.get("bld_d", 0)): e["bld_d"] = dd
	e["bld_t"] = maxf(float(e.get("bld_t", 0.0)), secs)

static func shred(e: Dictionary, m: float, secs: float) -> void:
	e["shred_m"] = maxf(float(e.get("shred_m", 0.0)) if float(e.get("shred_t", 0.0)) > 0.0 else 0.0, m)
	e["shred_t"] = maxf(float(e.get("shred_t", 0.0)), secs)

## Bleeding of an enemy, called by its tick. True when it bled this time.
static func tick_bleed(w, e: Dictionary, dt: float) -> void:
	if float(e.get("shred_t", 0.0)) > 0.0: e["shred_t"] = maxf(0.0, float(e["shred_t"]) - dt)
	if float(e.get("bld_t", 0.0)) <= 0.0: return
	e["bld_t"] = maxf(0.0, float(e["bld_t"]) - dt)
	e["bld_tick"] = float(e.get("bld_tick", 0.0)) + dt
	if float(e["bld_tick"]) >= 0.5:
		e["bld_tick"] = 0.0
		var dd := int(e.get("bld_d", 1))
		e["hp"] -= dd
		w._spawn_float(e["x"], e["y"], "-%d BLD" % dd, "err", int(e["id"]))

# ---------------------------------------------------------------- armor weight
## Body and head kinds by weight. The body counts twice the head.
const WEIGHT := {"Robe": 0, "Hat": 0, "Leather": 1, "Hood": 1, "armor": 2, "Helm": 2}
const WEIGHT_NAME := ["Light", "Medium", "Heavy"]
## What a full set of one weight gives: dodge %, life %, damage taken less %, speed %, dash wait %
const WEIGHT_FX := [
	{"dodge": 7.0, "hp": 0.0, "dr": 0.0, "spd": 5.0, "dash": -10.0, "st": 20.0},
	{"dodge": 3.0, "hp": 6.0, "dr": 3.0, "spd": 0.0, "dash": 0.0, "st": 0.0},
	{"dodge": 0.0, "hp": 14.0, "dr": 8.0, "spd": -6.0, "dash": 15.0, "st": -20.0},
]
const WEIGHT_TEXT := ["Light: dodge, speed, dash, stamina", "Medium: some life, dodge, armor", "Heavy: more life and armor, slower"]

static func weight_of(kind: String) -> int:
	return int(WEIGHT.get(kind, -1))

## The share of each weight the hero wears: body 2/3, head 1/3. Nothing worn counts as nothing.
static func weights(p: Dictionary) -> Array:
	var out := [0.0, 0.0, 0.0]
	var g: Dictionary = p.get("gear", {})
	for sl in [["armor", 2.0 / 3.0], ["head", 1.0 / 3.0]]:
		var it: Dictionary = g.get(sl[0], {})
		if int(it.get("v", 0)) <= 0: continue
		var wgt := weight_of(str(it.get("kd", sl[0])))
		if wgt >= 0: out[wgt] += float(sl[1])
	return out

static func fx(p: Dictionary, key: String) -> float:
	var ws := weights(p)
	var t := 0.0
	for i in 3: t += float(ws[i]) * float(WEIGHT_FX[i][key])
	return t
