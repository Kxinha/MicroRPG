extends RefCounted
# 6.4.0 Attributes: seven of them, each a group of sub skills that take points one rank at a time.
# They replace the four old talents (Might, Fortitude, Arcana, Scouting): a save that had them gets
# every point back and the stats they had baked in are taken off (convert_old).
# Points: one per level and three per ascension, the same "tp" the talents used.
# Every sub skill has MAX ranks. A rank costs more the higher it goes (cost), so spreading points is
# cheaper than stacking one thing: that is the diminishing return. The values per rank are small and
# every one has its cap at MAX ranks.
# Ranks live in p["at"], a Dictionary of sub key to rank. Nothing else is stored.

const MAX := 10

## [key, name, color, words, subs]. A sub is [key, name, per rank, words with %s for the total]
const LIST := [
	["str", "Strength", Color(0.95, 0.4, 0.35), "Force of every blow", [
		["phys", "Physical Damage", 4.0, "+%s%% melee attack damage"],
		["ranged", "Ranged Damage", 4.0, "+%s%% bow, crossbow, thrown and staff shot damage"],
		["single", "Single Weapon", 3.0, "+%s%% attack damage with no weapon in the off hand"],
		["heavy", "Heavy Handling", 10.0, "%s%% less penalty for a two handed weapon in one hand"],
		["dual", "Dual Wield", 4.0, "+%s%% off hand blow, lighter dual penalties too"],
		["bleedx", "Bleed Power", 8.0, "+%s%% bleeding damage"],
		["impact", "Impact", 7.0, "+%s%% longer slow and stun from blunt blows"],
		["apen", "Armor Break", 6.0, "+%s%% stronger opened armor (pierce)"],
		["cleave", "Cleave", 0.5, "+%s enemies per melee blow, whole ones count (base 3)"],
	]],
	["cag", "Combat Agility", Color(1.0, 0.62, 0.25), "Speed of the hands", [
		["mspd", "Melee Speed", 2.5, "+%s%% melee attack speed"],
		["rspd", "Ranged Speed", 2.5, "+%s%% ranged attack speed"],
		["dodge", "Evasion", 1.2, "+%s%% chance to dodge a blow (more in light armor, less in heavy)"],
	]],
	["dex", "Dexterity", Color(0.45, 0.9, 0.45), "Chance of hit effects", [
		["bleedc", "Bleed Chance", 1.5, "+%s points of bleed chance on slashing blows"],
		["impactc", "Impact Chance", 1.5, "+%s points of slow and stun chance on blunt blows"],
		["apenc", "Pierce Chance", 1.5, "+%s points of armor opening chance on piercing blows"],
		["poison", "Poison Edge", 1.2, "%s%% of your attacks poison"],
		["elem", "Elemental Edge", 1.2, "%s%% of your attacks set the target on fire"],
		["elemx", "Effect Power", 6.0, "+%s%% burning and poison damage"],
	]],
	["res", "Resilience", Color(0.5, 0.7, 1.0), "Life and resistances", [
		["vit", "Vitality", 4.0, "+%s%% max life"],
		["rphys", "Physical Resist", 2.0, "%s%% less damage from blows, charges and traps"],
		["rmag", "Magic Resist", 2.5, "%s%% less damage from bolts, blasts and boss spells"],
		["regen", "Regeneration", 0.04, "Heals %s%% of max life every second"],
		["aggro", "Threat", 4.0, "Enemies prefer you %s%% more (for tanks)"],
	]],
	["pre", "Precision", Color(1.0, 0.85, 0.3), "Critical blows", [
		["crit", "Critical Chance", 1.5, "+%s%% crit chance (attacks and spells)"],
		["critd", "Critical Damage", 8.0, "+%s%% crit damage (attacks and spells)"],
	]],
	["agi", "Agility", Color(0.4, 0.95, 0.95), "Dash, run and walk", [
		["walk", "Walk Speed", 1.5, "+%s%% move speed"],
		["run", "Run Speed", 2.5, "+%s%% running speed"],
		["runst", "Endurance", 6.0, "%s%% less stamina to run"],
		["dashst", "Light Step", 5.0, "%s%% less stamina per dash"],
		["dashcd", "Quick Dash", 4.0, "%s%% faster dash recharge"],
	]],
	["int", "Intelligence", Color(0.75, 0.5, 1.0), "Power of the spells", [
		["mdmg", "Magic Damage", 4.0, "+%s%% spell and ability damage"],
		["cast", "Cast Speed", 2.5, "%s%% shorter spell waits and cast times"],
		["size", "Spell Size", 3.0, "+%s%% spell area"],
		["count", "Multicast", 5.0, "%s%% chance for a spell bolt to fire twice"],
		["pspd", "Bolt Speed", 5.0, "+%s%% spell bolt speed"],
		["mpierce", "Magic Pierce", 6.0, "%s%% chance for a spell bolt to pass through"],
	]],
	# 6.5.0 the magic schools (magic.gd), the other half of Intelligence: power, and spells at ranks 1, 4, 7, 10
	["sch", "Schools", Color(0.95, 0.55, 0.85), "Intelligence: magic schools", [
		["s_fire", "Fire School", 6.0, "+%s%% Fire spells. Teaches one at ranks 1, 4, 7, 10"],
		["s_ice", "Ice School", 6.0, "+%s%% Ice spells. Teaches one at ranks 1, 4, 7, 10"],
		["s_storm", "Storm School", 6.0, "+%s%% Storm spells. Teaches one at ranks 1, 4, 7, 10"],
		["s_poison", "Poison School", 6.0, "+%s%% Poison spells. Teaches one at ranks 1, 4, 7, 10"],
		["s_necro", "Necro School", 6.0, "+%s%% Necro spells. Teaches one at ranks 1, 4, 7, 10"],
		["s_demon", "Demonic School", 6.0, "+%s%% Demonic spells. Teaches one at ranks 1, 4, 7, 10"],
		["s_holy", "Divine School", 6.0, "+%s%% Divine spells. Teaches one at ranks 1, 4, 7, 10"],
	]],
]

## 6.7.0 multihit: a basic melee blow lands on the nearest BLOW_TARGETS enemies, one more per 2 ranks of Cleave.
## Class abilities, ultimates, spells and burning ground have no limit.
const BLOW_TARGETS := 3
static func blow_targets(p: Dictionary) -> int:
	return BLOW_TARGETS + rank(p, "cleave") / 2

## A save from before 6.4.0 gets this flag once its old talents are turned into points
const CONVERTED := "at_v"

static func ranks(p: Dictionary) -> Dictionary:
	var a = p.get("at", null)
	return a if a is Dictionary else {}

static func rank(p: Dictionary, sub: String) -> int:
	return int(ranks(p).get(sub, 0))

## The total of a sub skill: rank times its value per rank
static func val(p: Dictionary, sub: String) -> float:
	var r := rank(p, sub)
	return 0.0 if r == 0 else r * per(sub)

## The same as a multiplier, 1 + val / 100
static func mult(p: Dictionary, sub: String) -> float:
	return 1.0 + val(p, sub) / 100.0

## The same as a cut, 1 - val / 100
static func cut(p: Dictionary, sub: String) -> float:
	return maxf(0.05, 1.0 - val(p, sub) / 100.0)

static func find(sub: String) -> Array: ## [attribute index, sub index], [-1, -1] when unknown
	for ai in LIST.size():
		var subs: Array = LIST[ai][4]
		for si in subs.size():
			if subs[si][0] == sub: return [ai, si]
	return [-1, -1]

static func per(sub: String) -> float:
	var f := find(sub)
	return 0.0 if f[0] < 0 else float(LIST[f[0]][4][f[1]][2])

## Points the next rank costs, going from rank r to r + 1: 1, 1, 1, 1, 2, 2, 2, 2, 3, 3
static func cost(r: int) -> int:
	return 1 + r / 4

## Points a sub skill took to reach rank r
static func spent_to(r: int) -> int:
	var n := 0
	for k in r: n += cost(k)
	return n

## Points put in an attribute (all its sub skills)
static func points_in(p: Dictionary, ai: int) -> int:
	var n := 0
	for s in LIST[ai][4]: n += spent_to(rank(p, str(s[0])))
	return n

static func can(p: Dictionary, sub: String) -> bool:
	if find(sub)[0] < 0: return false
	var r := rank(p, sub)
	return r < MAX and int(p.get("tp", 0)) >= cost(r)

## The words of a sub skill with its total now (or at rank r)
static func words(sub: String, r: int) -> String:
	var f := find(sub)
	if f[0] < 0: return ""
	var s: Array = LIST[f[0]][4][f[1]]
	var v := float(s[2]) * r
	var vs := ("%.2f" % v).rstrip("0").rstrip(".") if v != int(v) else str(int(v))
	return str(s[3]) % vs

## Code of a sub skill for the net: attribute * 16 + sub
static func code(sub: String) -> int:
	var f := find(sub)
	return -1 if f[0] < 0 else f[0] * 16 + f[1]

static func from_code(c: int) -> String:
	var ai := c / 16; var si := c % 16
	if c < 0 or ai >= LIST.size() or si >= LIST[ai][4].size(): return ""
	return str(LIST[ai][4][si][0])

## Puts points in a sub skill. w is the World (for the float and the life). True when it went up.
static func spend(w, p: Dictionary, sub: String) -> bool:
	if not can(p, sub): return false
	var r := rank(p, sub)
	p["tp"] = int(p["tp"]) - cost(r)
	var a := ranks(p).duplicate()
	a[sub] = r + 1
	p["at"] = a
	var f := find(sub)
	if w != null:
		w._spawn_float(p["x"], p["y"] - 0.6, "%s %d!" % [str(LIST[f[0]][4][f[1]][1]).to_upper(), r + 1], "gold")
		w._armor_life(p) # Vitality
	return true

## The old talent branches (1 Might, 2 Fortitude, 3 Arcana, 4 Scouting) for the AI command TALENT n
const OLD_BRANCH := {1: "phys", 2: "vit", 3: "mdmg", 4: "walk"}

## A hero saved with the four old talents: takes back what they baked into the stats and returns
## every point. Runs once (CONVERTED), and on a hero with no talents it only sets the flag.
static func convert_old(w, p: Dictionary) -> int:
	if int(p.get(CONVERTED, 0)) >= 1: return 0
	var mi := int(p.get("t_might", 0)); var fo := int(p.get("t_fort", 0))
	var ar := int(p.get("t_arc", 0)); var sc := int(p.get("t_scout", 0))
	var c: Dictionary = w.CLASSES.get(str(p.get("cls", "Warrior")), w.CLASSES["Warrior"])
	if mi > 0:
		p["atk"] = maxi(int(c["atk"]), int(p["atk"]) - mi)
		p["crit"] = maxf(float(c["crit"]), float(p["crit"]) - 0.02 * mi)
	if fo > 0:
		p["max_hp"] = maxi(1, int(p["max_hp"]) - 5 * fo)
		p["hp"] = clampi(int(p["hp"]), 0 if not p.get("alive", true) else 1, int(p["max_hp"]))
		p["def"] = maxi(int(c["def"]), int(p["def"]) - fo)
	if ar > 0:
		if not w.uses_fury(p):
			p["max_mp"] = maxf(1.0, float(p["max_mp"]) - 3.0 * ar)
			p["mp"] = minf(float(p["mp"]), float(p["max_mp"]))
		p["ls"] = maxf(float(c["ls"]), float(p["ls"]) - 0.05 * (ar / 5))
	if sc > 0:
		p["spd"] = maxf(float(c["spd"]), float(p["spd"]) - 0.05 * sc)
		p["vis"] = maxi(int(c["vis"]), int(p["vis"]) - sc / 5)
	var back := mi + fo + ar + sc
	p["tp"] = int(p.get("tp", 0)) + back
	p["t_might"] = 0; p["t_fort"] = 0; p["t_arc"] = 0; p["t_scout"] = 0
	p[CONVERTED] = 1
	if not p.has("at") or not p["at"] is Dictionary: p["at"] = {}
	return back

# ---------------------------------------------------------------- what the World asks

## How much a basic attack of weapon wt gains, for the damage (Strength)
static func attack_mult(w, p: Dictionary, ranged: bool) -> float:
	var m := 1.0 + val(p, "ranged" if ranged else "phys") / 100.0
	if w.Dual.off_weapon(p).is_empty(): m += val(p, "single") / 100.0
	return m

## Attack speed (Combat Agility): divides the cooldown
static func speed_mult(p: Dictionary, ranged: bool) -> float:
	return 1.0 + val(p, "rspd" if ranged else "mspd") / 100.0

## Dodge points of Evasion, bent by the armor: light 1.4x, heavy 0.5x
static func dodge(p: Dictionary, ws: Array) -> float:
	var v := val(p, "dodge")
	if v <= 0.0: return 0.0
	var bare := maxf(0.0, 1.0 - float(ws[0]) - float(ws[1]) - float(ws[2]))
	return v * (float(ws[0]) * 1.4 + float(ws[1]) * 1.0 + float(ws[2]) * 0.5 + bare * 1.2)

## Damage a hero takes: magic is a bolt, a blast or a boss spell, the rest is physical
const MAGIC_SRC := ["Projectile", "Ember Imp blast", "Boss attack"]
## 6.6.0 the damage types that are magic (foes.gd MAGIC); the physical ones are slash, pierce, blunt
const MAGIC_TYPES := ["fire", "ice", "storm", "poison", "necro", "holy"]
static func taken(p: Dictionary, dmg: int, src: String) -> int:
	var c := cut(p, "rmag" if src in MAGIC_SRC or src in MAGIC_TYPES else "rphys")
	return dmg if c >= 1.0 else maxi(1, int(round(dmg * c)))

## Extra chance of a damage type effect (Dexterity), in 0..1
static func proc_bonus(p: Dictionary, kind: String) -> float:
	match kind:
		"s": return val(p, "bleedc") / 100.0
		"p": return val(p, "apenc") / 100.0
		"b": return val(p, "impactc") / 100.0
	return 0.0

## Crit of spells and abilities: they had none before 6.4.0, only Precision gives it
static func spell_crit(p: Dictionary) -> float:
	return val(p, "crit") / 100.0

## Tank threat: the distance enemies see to this hero is multiplied by this
static func threat(p: Dictionary) -> float:
	return maxf(0.4, 1.0 - val(p, "aggro") / 100.0)
