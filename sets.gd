extends RefCounted
# Set items: from floor 15, some Epic or better pieces belong to a set (it["set"] = key). Wearing pieces of
# the same set on different slots wakes its bonuses: 2 pieces add stats (read through World.gear_mod),
# 4 pieces give the set's aspect power at Mythic strength (read through World.asp), 6 pieces make the hero
# hit 25% harder and take 10% less damage. Any class can find any set; the piece itself is of its class.

## key: [name, name part on the piece, colour, 2 piece mods {gear_mod key: value}, 4 piece aspect, theme]
const LIST := {
	"herald": ["Storm Herald", "Herald's", Color(0.55, 0.8, 1.0), {"crit": 8}, "storm", "crit and lightning"],
	"warden": ["Grave Warden", "Warden's", Color(0.7, 0.75, 0.8), {"dr": 8, "thorns": 20}, "guardian", "a wall for the party"],
	"moon": ["Bloodmoon", "Bloodmoon", Color(0.9, 0.25, 0.3), {"ls": 6}, "bloodbath", "drink life"],
	"king": ["Gilded King", "Gilded", Color(1.0, 0.82, 0.3), {"gold": 40, "luck": 15}, "midas", "riches"],
	"frost": ["Frostbound", "Frostbound", Color(0.6, 0.95, 1.0), {"spd": 8}, "frost", "cold and speed"],
	"seer": ["Starseer", "Starseer's", Color(0.85, 0.7, 1.0), {"mana": 30}, "starfall", "spells and stars"],
	"wolf": ["Warmonger", "Warmonger's", Color(1.0, 0.5, 0.25), {"dmg": 12}, "berserk", "raw damage"],
	"thorn": ["Thornheart", "Thornheart", Color(0.45, 0.9, 0.45), {"thornp": 30}, "thorncoat", "pain returned"],
	"legion": ["Black Legion", "Legion", Color(0.75, 0.55, 0.95), {"xp": 25, "mana": 15}, "warlord", "minions and totems"],
}
const KEYS := ["herald", "warden", "moon", "king", "frost", "seer", "wolf", "thorn", "legion"]
const FROM := 15
const CHANCE := [0.0, 0.0, 0.0, 0.07, 0.11, 0.13, 0.15, 0.15] # by rarity tier
const ASPECT_TIER := 5 # 4 pieces give the aspect as strong as on a Mythic piece
const SIX_DMG := 25
const SIX_DR := 10
const COL := Color(0.4, 1.0, 0.55) # the green of set texts

static func valid(key: String) -> bool:
	return LIST.has(key)

static func name_of(key: String) -> String:
	return str(LIST[key][0]) if LIST.has(key) else ""

static func part(key: String) -> String:
	return str(LIST[key][1]) if LIST.has(key) else ""

static func colour(key: String) -> Color:
	return LIST[key][2] if LIST.has(key) else COL

## A set for a new piece, or "" (never before floor FROM, never in the Daily so it stays fair)
static func roll(tier: int, fl: int, daily: bool, rng: RandomNumberGenerator) -> String:
	if daily or fl < FROM or tier < 0 or tier >= CHANCE.size(): return ""
	if rng.randf() >= float(CHANCE[tier]): return ""
	return str(KEYS[rng.randi() % KEYS.size()])

## How many worn pieces of this set the hero has
static func worn(p: Dictionary, key: String, slots: Array) -> int:
	var g = p.get("gear", null)
	if not g is Dictionary: return 0
	var n := 0
	for sk in slots:
		var it = g.get(sk, null)
		if it is Dictionary and str(it.get("set", "")) == key: n += 1
	return n

## {set key: pieces worn} for every set the hero wears at least one piece of
static func counts(p: Dictionary, slots: Array) -> Dictionary:
	var out := {}
	var g = p.get("gear", null)
	if not g is Dictionary: return out
	for sk in slots:
		var it = g.get(sk, null)
		if it is Dictionary:
			var k := str(it.get("set", ""))
			if LIST.has(k): out[k] = int(out.get(k, 0)) + 1
	return out

## Bonus of the worn sets to a World.gear_mod key
static func mod(p: Dictionary, key: String, slots: Array) -> float:
	var t := 0.0
	var c := counts(p, slots)
	for k in c.keys():
		var n := int(c[k])
		if n >= 2: t += float(LIST[k][3].get(key, 0))
		if n >= 6:
			if key == "dmg": t += SIX_DMG
			elif key == "dr": t += SIX_DR
	return t

## The aspect the worn sets give through their 4 piece bonus, as [key, tier] pairs
static func aspects(p: Dictionary, slots: Array) -> Array:
	var out := []
	var c := counts(p, slots)
	for k in c.keys():
		if int(c[k]) >= 4: out.append(str(LIST[k][4]))
	return out

## Lines that explain the set on the item card, with how many pieces the hero wears now
static func card_lines(key: String, have: int, aspects_script) -> Array:
	if not LIST.has(key): return []
	var mods: Dictionary = LIST[key][3]
	var parts := []
	for m in mods.keys(): parts.append("+%d%s %s" % [int(mods[m]), "" if m == "thorns" else "%", MOD_NAME.get(m, m)])
	var asp := str(LIST[key][4])
	return [
		["%s set  (%d of 6 worn)" % [name_of(key), have], true],
		["2: " + ", ".join(parts), have >= 2],
		["4: " + aspects_script.name_of(asp) + " power", have >= 4],
		["6: +%d%% damage, -%d%% damage taken" % [SIX_DMG, SIX_DR], have >= 6],
	]

const MOD_NAME := {"crit": "crit", "dr": "less damage taken", "thorns": "thorns", "ls": "life steal", "gold": "gold", "luck": "better loot",
	"spd": "speed", "mana": "mana speed", "dmg": "damage", "thornp": "attack as thorns", "xp": "XP"}

# ---------- Attunement (the forge's Sets tab) ----------
# A hero learns a set the first time one of its pieces comes into its hands (p["setb"]). At the forge,
# any Epic or better piece can be attuned to a learned set, for gold. It is how a set gets finished
# on purpose instead of waiting for luck.
const ATTUNE_TIER := 3

static func learn(p: Dictionary, it: Dictionary) -> void:
	var k := str(it.get("set", ""))
	if not LIST.has(k): return
	if not p.get("setb") is Array: p["setb"] = []
	if not k in p["setb"]: p["setb"].append(k)

## The sets this hero knows, in the order of LIST
static func known(p: Dictionary) -> Array:
	var b = p.get("setb", [])
	var have := {}
	if b is Array:
		for k in b: have[str(k)] = true
	for it in p.get("inv", []): # saves from before 5.10 learn from what the hero carries
		if it is Dictionary: have[str(it.get("set", ""))] = true
	var g = p.get("gear", {})
	if g is Dictionary:
		for it in g.values():
			if it is Dictionary: have[str(it.get("set", ""))] = true
	var out := []
	for k in KEYS:
		if have.has(k): out.append(k)
	return out

static func can_attune(it: Dictionary, items_script) -> bool:
	return int(it.get("v", 0)) > 0 and items_script.tier_of(it) >= ATTUNE_TIER

static func attune_cost(tier: int, fl: int) -> int:
	return int((400 + fl * 25) * (1.0 + 0.6 * maxi(0, tier - ATTUNE_TIER)))
