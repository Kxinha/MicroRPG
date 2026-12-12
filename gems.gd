extends RefCounted
# Gems: one kind for each of the ten biomes, five tiers. A gem sits in a socket of a piece of gear
# and adds its bonus to the hero while the piece is worn (World.gear_mod reads them).
# Gems drop on the floor like gear; the biome decides which kind. Three of a tier fuse into one of
# the next tier at the forge, so tiers 4 and 5 are only made, never found.
# Codes are "kind_tier" strings, the same in bags (p["gems"] = {code: count}) and sockets (it["so"]).

## [name, bonus key of World.gear_mod, value per tier, what it does, biome it comes from]
const KINDS := [
	["Ruby", "ls", [1, 2, 3, 4, 6], "%s%% life steal"],
	["Emerald", "gold", [6, 12, 18, 26, 36], "+%s%% gold"],
	["Sapphire", "xp", [6, 12, 18, 26, 36], "+%s%% experience"],
	["Topaz", "crit", [1, 2, 3, 4, 6], "+%s%% critical chance"],
	["Frost Shard", "spd", [1, 2, 3, 4, 5], "+%s%% move speed"],
	["Amethyst", "mana", [6, 12, 18, 26, 36], "+%s%% mana and fury"],
	["Obsidian", "dr", [1, 2, 3, 4, 6], "%s%% less damage taken"],
	["Starstone", "dmg", [2, 4, 6, 9, 12], "+%s%% damage"],
	["Bloodstone", "thornp", [10, 20, 30, 45, 60], "Foes that hit you take %s%% of your attack"],
	["Onyx", "luck", [4, 8, 12, 18, 25], "+%s%% better loot"],
]
const TIER_NAME := ["Chipped", "Flawed", "", "Flawless", "Perfect"]
const TIER_COL := [Color(0.70, 0.70, 0.70), Color(0.45, 0.85, 0.45), Color(0.40, 0.70, 1.0), Color(0.75, 0.45, 1.0), Color(1.0, 0.65, 0.20)]
const TIERS := 5
const FOUND_MAX := 3 ## the best tier a gem may drop with, deep floors only
## Sockets a piece may have at most, by rarity, and the chance it comes with each one
const SOCKET_MAX := {"Common": 1, "Uncommon": 1, "Rare": 2, "Epic": 2, "Legendary": 3, "Mythic": 3, "Ancient": 3, "Void": 3}
const SOCKET_ODDS := {"Common": 0.0, "Uncommon": 0.10, "Rare": 0.35, "Epic": 0.50, "Legendary": 0.65, "Mythic": 0.80, "Ancient": 1.0, "Void": 1.0}
## Chance a kill or chest leaves a gem
const DROP := {"enemy": 0.006, "elite": 0.03, "chest": 0.10, "vault": 0.30, "boss": 0.45, "ancient": 0.80, "prize": 0.25}

static func code(kind: int, tier: int) -> String:
	return "%d_%d" % [clampi(kind, 0, KINDS.size() - 1), clampi(tier, 1, TIERS)]

## [kind, tier], or [-1, 0] for a bad code
static func parse(c: String) -> Array:
	var a := c.split("_")
	if a.size() != 2 or not a[0].is_valid_int() or not a[1].is_valid_int(): return [-1, 0]
	var k := int(a[0]); var t := int(a[1])
	if k < 0 or k >= KINDS.size() or t < 1 or t > TIERS: return [-1, 0]
	return [k, t]

static func valid(c: String) -> bool:
	return int(parse(c)[0]) >= 0

static func name_of(c: String) -> String:
	var kt := parse(c)
	if kt[0] < 0: return "?"
	var tn: String = TIER_NAME[kt[1] - 1]
	return (tn + " " if tn != "" else "") + str(KINDS[kt[0]][0])

static func stat_of(c: String) -> String:
	var kt := parse(c)
	return str(KINDS[kt[0]][1]) if kt[0] >= 0 else ""

static func value(c: String) -> float:
	var kt := parse(c)
	return float(KINDS[kt[0]][2][kt[1] - 1]) if kt[0] >= 0 else 0.0

static func text(c: String) -> String:
	var kt := parse(c)
	if kt[0] < 0: return ""
	return str(KINDS[kt[0]][3]) % str(int(value(c)))

static func sprite(c: String) -> String:
	return "gem_%d" % maxi(0, int(parse(c)[0]))

static func col(c: String) -> Color:
	return TIER_COL[clampi(int(parse(c)[1]) - 1, 0, TIERS - 1)]

## Sum of one bonus over every socket of a piece
static func item_bonus(it: Dictionary, key: String) -> float:
	var so = it.get("so", null)
	if not so is Array: return 0.0
	var t := 0.0
	for g in so:
		if g is String and g != "" and stat_of(g) == key: t += value(g)
	return t

static func sockets(it: Dictionary) -> int:
	var so = it.get("so", null)
	return so.size() if so is Array else 0

static func free_socket(it: Dictionary) -> int:
	var so = it.get("so", null)
	if not so is Array: return -1
	for i in so.size():
		if str(so[i]) == "": return i
	return -1

static func socket_max(it: Dictionary) -> int:
	return int(SOCKET_MAX.get(str(it.get("r", "Common")), 1))

## The sockets a new piece is born with
static func roll_sockets(rar: String, rng: RandomNumberGenerator) -> Array:
	var out: Array = []
	var odds := float(SOCKET_ODDS.get(rar, 0.0))
	for _i in int(SOCKET_MAX.get(rar, 1)):
		if rng.randf() < odds: out.append("")
		else: break
	return out

## The kind of gem a floor gives: its biome, Hell gives any of them
static func kind_for(biome: int, hell: bool, rng: RandomNumberGenerator) -> int:
	if hell or biome < 0 or biome >= KINDS.size(): return rng.randi() % KINDS.size()
	return biome

## Deeper floors give better gems: tier 2 from floor 40, tier 3 from floor 120
static func tier_for(fl: int, source: String, rng: RandomNumberGenerator) -> int:
	var t := 1
	var up := clampf((fl - 20) / 100.0, 0.0, 0.7) + (0.25 if source in ["boss", "ancient", "vault"] else 0.0)
	while t < FOUND_MAX and rng.randf() < up:
		t += 1; up *= 0.5
	return t

## Gold to fuse three gems into one of the next tier
static func fuse_cost(tier: int, fl: int) -> int:
	return int(round(40.0 * tier * tier * (1.0 + fl / 15.0)))

## Gold to drill one more socket into a piece
static func drill_cost(it: Dictionary, fl: int) -> int:
	return int(round((60.0 + float(it.get("v", 1)) * 6.0) * pow(2.5, sockets(it)) * (1.0 + fl / 40.0)))

## Gold to take a gem out of a socket without breaking it
static func unsocket_cost(c: String, fl: int) -> int:
	return int(round(15.0 * int(parse(c)[1]) * (1.0 + fl / 20.0)))
