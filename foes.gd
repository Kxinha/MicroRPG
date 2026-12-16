extends RefCounted
# 6.6.0 Damage types of the monsters and the resistances of the armor.
#
# Every monster strikes with one type, the same ones the heroes use:
#   physical  slash (bleeding), pierce (armor broken), blunt (dazed: slower attacks)
#   magic     fire (burning), ice (chilled: slower walk), storm (shocked: loses mana or fury),
#             poison (poisoned), necro (withered: half healing), holy (seared: burning)
# A hit has a chance to bring its effect. Physical blows are cut by Physical Resist, magic ones by
# Magic Resist: the Resilience sub skills and now the body armor and helmet, which roll physical,
# magic or balanced resistance. Monsters are weak or hard against some types too: undead fear holy
# and blunt, fire things fear ice, and so on, 25% either way.
# No state here: the timers live on the hero (hbl_t, hbu_t, sun_t, daz_t, wit_t), world.gd calls in.
const Items := preload("res://items.gd")
const Arms := preload("res://arms.gd")

const PHYS := ["slash", "pierce", "blunt"]
const MAGIC := ["fire", "ice", "storm", "poison", "necro", "holy"]
const NAME := {"slash": "Slash", "pierce": "Pierce", "blunt": "Blunt", "fire": "Fire", "ice": "Ice", "storm": "Storm",
	"poison": "Poison", "necro": "Necrotic", "holy": "Holy"}
const COL := {"slash": Color(0.95, 0.45, 0.45), "pierce": Color(0.85, 0.85, 0.7), "blunt": Color(0.75, 0.65, 0.5),
	"fire": Color(1.0, 0.5, 0.2), "ice": Color(0.55, 0.85, 1.0), "storm": Color(0.75, 0.6, 1.0), "poison": Color(0.5, 0.95, 0.35),
	"necro": Color(0.55, 0.9, 0.75), "holy": Color(1.0, 0.92, 0.55)}
const FX := {"slash": "you bleed", "pierce": "breaks your armor", "blunt": "dazes you, slower attacks", "fire": "sets you burning",
	"ice": "chills you, slower walk", "storm": "shocks you, drains mana", "poison": "poisons you", "necro": "withers you, half healing",
	"holy": "sears you"}

## The type of each monster. Kinds not here go by the words of their name (see WORDS)
const BY_KIND := {
	"S": "poison", "G": "slash", "O": "blunt", "A": "pierce", "W": "fire", "K": "pierce", "H": "necro", "V": "necro",
	"R": "ice", "T": "blunt", "L": "ice", "D": "fire", "X": "ice", "Z": "necro", "E": "fire", "J": "poison", "N": "slash",
	"F": "fire", "U": "necro", "Y": "slash", "Q": "slash",
	"a": "necro", "c": "poison", "d": "necro", "e": "storm", "f": "necro", "g": "pierce", "h": "slash", "i": "poison",
	"j": "blunt", "l": "fire", "m": "slash", "n": "holy", "o": "necro", "p": "storm", "q": "storm", "r": "blunt",
}
const WORDS := [
	[["Fire", "Ember", "Magma", "Hell", "Demon", "Infern", "Flame", "Dragon", "Malgoroth"], "fire"],
	[["Frost", "Ice", "Wyrm", "Winter", "Lich"], "ice"],
	[["Storm", "Thunder", "Star", "Time", "Prism", "Singing"], "storm"],
	[["Rot", "Plague", "Slime", "Jelly", "Venom", "Zyme", "Mass", "Widow"], "poison"],
	[["Bone", "Buried", "Skeleton", "Necro", "Wraith", "Void", "Abyss", "Shadow", "Unborn", "Unmade", "Hollow", "Horror", "Vampire", "Flesh", "Reaper", "Grave"], "necro"],
	[["Seraph", "Holy", "Angel"], "holy"],
	[["Archer", "Centaur", "Spear", "Crab"], "pierce"],
	[["Golem", "Brute", "Colossus", "Titan", "Juggernaut", "Giant", "Ogre"], "blunt"],
]
## Monsters weak (x1.25) or hard (x0.75) against the hero's types, by their own type
const WEAK := {"fire": ["ice"], "ice": ["fire", "blunt"], "storm": ["poison"], "poison": ["fire", "slash"], "necro": ["holy", "blunt"],
	"holy": ["necro"], "slash": ["pierce"], "pierce": ["slash"], "blunt": ["pierce", "storm"]}
const HARD := {"fire": ["fire"], "ice": ["ice"], "storm": ["storm"], "poison": ["poison", "pierce"], "necro": ["necro", "poison"],
	"holy": ["holy"], "slash": [], "pierce": [], "blunt": ["slash"]}
const WEAK_M := 1.25
const HARD_M := 0.75
## The class spells and abilities have a type of their own too
const CLASS_TYPE := {"Mage": "fire", "Shaman": "storm", "Summoner": "necro", "Cleric": "holy", "Paladin": "holy"}

static var _cache := {} ## name -> type

static func of(e: Dictionary) -> String:
	var k := str(e.get("k", ""))
	if BY_KIND.has(k): return BY_KIND[k]
	var nm := str(e.get("name", ""))
	if _cache.has(nm): return _cache[nm]
	var t := "slash"
	for row in WORDS:
		for wd in row[0]:
			if nm.contains(wd): t = row[1]; break
		if t != "slash": break
	_cache[nm] = t
	return t

static func is_magic(t: String) -> bool:
	return t in MAGIC

## A shot without its shooter's mark: its look says what it is
static func shot_type(pr: Dictionary) -> String:
	if pr.has("dt"): return str(pr["dt"])
	match str(pr.get("col", "")):
		"ice", "frost": return "ice"
		"fire": return "fire"
		"arc": return "storm"
		"holy": return "holy"
	return "necro"

## A blow that is not a monster's own: traps pierce, the rest is magic as before
static func src_type(src: String) -> String:
	if src == "Spike Trap": return "pierce"
	if src == "Ember Imp blast": return "fire"
	return "necro"

## How much a monster takes from a hit of type t
static func vs(e: Dictionary, t: String) -> float:
	if t == "": return 1.0
	var me := of(e)
	if t in WEAK.get(me, []): return WEAK_M
	if t in HARD.get(me, []): return HARD_M
	return 1.0

## A hero's hit on a monster: a weapon blow goes by the weapon's slash / pierce / blunt shares,
## a spell by its school or the class
static func hit_mult(e: Dictionary, wt: String, el: String) -> float:
	if el != "": return vs(e, el)
	if wt == "" or not Arms.DT.has(wt): return 1.0
	var m := 0.0
	var shares: Dictionary = Arms.DT[wt]
	for k in shares: m += float(shares[k]) * vs(e, {"s": "slash", "p": "pierce", "b": "blunt"}[k])
	return m

# ---------------------------------------------------------------- the effects on heroes
const CHANCE := 0.22 ## of a hit bringing its effect; elites and bosses more
const DOT_T := 3.0
const DOT_SHARE := 0.3 ## of the hit, over DOT_T
const SUNDER_T := 4.0  ## armor halved
const DAZE_T := 3.0    ## attacks 25% slower
const DAZE_M := 1.25
const WITHER_T := 4.0  ## healing halved
const CHILL_T := 2.0
const SHOCK := 0.08    ## of the max mana, or fury points

## The timer each type leaves on the hero
const MARK := {"slash": "hbl_t", "fire": "hbu_t", "holy": "hbu_t", "poison": "poison_t", "pierce": "sun_t", "blunt": "daz_t", "ice": "slow_t", "necro": "wit_t"}

static func chance(e: Dictionary) -> float:
	if str(e.get("k", "")) == "B" or str(e.get("ai", "")) == "boss": return CHANCE * 1.5
	if str(e.get("affix", "")) != "": return CHANCE * 1.3
	return CHANCE

## A hit of type t that took dmg from hero p: maybe its effect
static func afflict(w, p: Dictionary, t: String, dmg: int, odds: float) -> void:
	if dmg <= 0 or not p["alive"] or w.rng.randf() >= odds: return
	var per := maxi(1, int(round(dmg * DOT_SHARE / DOT_T)))
	var had := float(p.get(MARK.get(t, ""), 0.0)) > 0.0 # a mark already on says nothing new
	match t:
		"slash":
			p["hbl_t"] = DOT_T; p["hbl_d"] = maxi(int(p.get("hbl_d", 0)) if float(p.get("hbl_t", 0.0)) > 0.0 else 0, per)
		"fire", "holy":
			p["hbu_t"] = DOT_T; p["hbu_d"] = maxi(int(p.get("hbu_d", 0)) if float(p.get("hbu_t", 0.0)) > 0.0 else 0, per)
		"poison":
			p["poison_t"] = maxf(float(p.get("poison_t", 0.0)), 3.5); p["psn_d"] = maxi(int(p.get("psn_d", 1)), maxi(1, int(round(dmg * 0.25 / 3.5))))
		"pierce": p["sun_t"] = SUNDER_T
		"blunt": p["daz_t"] = DAZE_T
		"ice": p["slow_t"] = maxf(float(p.get("slow_t", 0.0)), CHILL_T)
		"necro": p["wit_t"] = WITHER_T
		"storm":
			var loss := 8.0 if w.uses_fury(p) else float(p["max_mp"]) * SHOCK
			p["mp"] = maxf(0.0, float(p["mp"]) - loss)
			w._spawn_float(p["x"], p["y"] - 0.5, "SHOCKED", "err")
			return
	if had: return
	w._spawn_float(p["x"], p["y"] - 0.5, {"slash": "BLEEDING", "fire": "BURNING", "holy": "SEARED", "poison": "POISONED", "pierce": "ARMOR BROKEN",
		"blunt": "DAZED", "ice": "CHILLED", "necro": "WITHERED"}[t], "err")

## Every frame of a hero: bleeding and burning hurt each second, the other marks run out
static func tick(w, p: Dictionary, dt: float) -> void:
	for k in ["sun_t", "daz_t", "wit_t"]:
		if float(p.get(k, 0.0)) > 0.0: p[k] = maxf(0.0, float(p[k]) - dt)
	for d in [["hbl_t", "hbl_d", "hbl_k", "BLD"], ["hbu_t", "hbu_d", "hbu_k", "BRN"]]:
		if float(p.get(d[0], 0.0)) <= 0.0: continue
		p[d[0]] = maxf(0.0, float(p[d[0]]) - dt)
		p[d[2]] = float(p.get(d[2], 0.0)) + dt
		if float(p[d[2]]) >= 1.0 or p[d[0]] <= 0.0:
			p[d[2]] = 0.0
			var hurt := int(p.get(d[1], 1))
			if hurt > 0 and int(p["hp"]) > 1:
				p["hp"] = maxi(1, int(p["hp"]) - hurt) # what lingers never kills, like poison
				w._spawn_float(p["x"], p["y"], "-%d %s" % [hurt, d[3]], "err")
		if float(p[d[0]]) <= 0.0: p[d[1]] = 0

## A potion washes it all away
static func cure(p: Dictionary) -> void:
	for k in ["hbl_t", "hbu_t", "sun_t", "daz_t", "wit_t"]: p[k] = 0.0
	p["psn_d"] = 1

static func heal_mult(p: Dictionary) -> float:
	return 0.5 if float(p.get("wit_t", 0.0)) > 0.0 else 1.0

static func atk_wait(p: Dictionary) -> float:
	return DAZE_M if float(p.get("daz_t", 0.0)) > 0.0 else 1.0

static func def_mult(p: Dictionary) -> float:
	return 0.5 if float(p.get("sun_t", 0.0)) > 0.0 else 1.0

# ---------------------------------------------------------------- resistance on armor
## Body armor and helmets roll one: "p" physical, "m" magic, "b" balanced. % by rarity for a body piece,
## a helmet gives half; balanced gives 60% of it to both.
const RES_T := [4, 6, 9, 12, 15, 19, 23, 28]
const RES_CAP := 45.0
const RES_NAME := {"p": "Physical", "m": "Magic", "b": "Balanced"}
## The odds of p / m / b by weight: robes lean magic, plate leans physical
const RES_ODDS := [[0.2, 0.5, 0.3], [0.3, 0.3, 0.4], [0.5, 0.2, 0.3]]

static func has_res(it: Dictionary) -> bool:
	return Arms.weight_of(kind_of(it)) >= 0 and str(it.get("slot", "")) in ["armor", "head"]

static func kind_of(it: Dictionary) -> String:
	return str(it.get("kd", it.get("slot", "")))

static func roll_res(rng: RandomNumberGenerator, it: Dictionary) -> void:
	if not has_res(it): return
	it["rs"] = _pick(rng.randf(), Arms.weight_of(kind_of(it)))

static func _pick(f: float, wgt: int) -> String:
	var o: Array = RES_ODDS[clampi(wgt, 0, 2)]
	if f < float(o[0]): return "p"
	if f < float(o[0]) + float(o[1]): return "m"
	return "b"

## The resistance of a piece: one from before 6.6.0 gets it from its name, always the same
static func res_kind(it: Dictionary) -> String:
	if not has_res(it): return ""
	if it.has("rs"): return str(it["rs"])
	return _pick(float(absi(hash(str(it.get("name", "")) + kind_of(it))) % 1000) / 1000.0, Arms.weight_of(kind_of(it)))

## [physical %, magic %] of one piece
static func res_of(it: Dictionary) -> Array:
	var rk := res_kind(it)
	if rk == "" or int(it.get("v", 0)) <= 0: return [0.0, 0.0]
	var base := float(RES_T[clampi(Items.RARITIES.find(str(it.get("r", "Common"))), 0, RES_T.size() - 1)])
	if str(it.get("slot", "")) == "head": base *= 0.5
	match rk:
		"p": return [base, 0.0]
		"m": return [0.0, base]
	return [base * 0.6, base * 0.6]

## [physical %, magic %] of everything worn, capped
static func gear_res(p: Dictionary) -> Array:
	var out := [0.0, 0.0]
	var g: Dictionary = p.get("gear", {})
	for sl in ["armor", "head"]:
		var r := res_of(g.get(sl, {}))
		out[0] += r[0]; out[1] += r[1]
	return [minf(RES_CAP, out[0]), minf(RES_CAP, out[1])]

## The damage left after the armor's resistance against type t
static func gear_cut(p: Dictionary, t: String, dmg: int) -> int:
	var r := gear_res(p)
	var pc: float = r[1] if is_magic(t) else r[0]
	return dmg if pc <= 0.0 else maxi(1, int(round(dmg * (1.0 - pc / 100.0))))

static func res_text(it: Dictionary) -> String:
	var r := res_of(it)
	match res_kind(it):
		"p": return "+%d%% Physical Resist" % int(r[0])
		"m": return "+%d%% Magic Resist" % int(r[1])
		"b": return "+%d%% Physical and Magic Resist" % int(r[0])
	return ""
