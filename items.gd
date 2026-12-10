extends RefCounted
# Every piece of gear in the game: names, powers and how rare it is. No state here.
# world.gd rolls the drops with odds(), and the catalog shows the same odds(), so it never lies.

const RARITIES := ["Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic", "Ancient"]
const KINDS := ["Sword", "Axe", "Spear", "Dagger", "Hammer", "Bow", "Crossbow", "Staff", "armor", "ring"]
# Rows as KINDS, columns as RARITIES. tools/build_items.py holds the icons in the same order.
const NAMES := {
	"Sword": ["Worn Sword", "Soldier's Sword", "Blue Falchion", "Royal Claymore", "Ashen Oath", "Starfall Edge", "Dawn of the First King"],
	"Axe": ["Chipped Axe", "Woodsman's Axe", "Broad Axe", "Bloodmoon Axe", "Headsman's Due", "Emberheart", "Worldsplitter"],
	"Spear": ["Crude Spear", "Militia Spear", "Elven Spear", "Tidecaller Spear", "Gravewhisper", "Wyrmpiercer", "Spine of the Deep"],
	"Dagger": ["Dull Dagger", "Hunter's Dagger", "Elven Dagger", "Assassin's Dagger", "Nightfang", "Voidfang", "The Vampire's Tooth"],
	"Hammer": ["Wooden Hammer", "Iron Hammer", "War Hammer", "Thorned Hammer", "Skullcrusher", "Anvil of Storms", "Heart of the Mountain"],
	"Bow": ["Short Bow", "Hunting Bow", "Long Bow", "Silverstring Bow", "Starcaller", "Skyrender", "Horizon's End"],
	"Crossbow": ["Old Crossbow", "Guard's Crossbow", "Heavy Crossbow", "Siege Crossbow", "Oathbreaker", "Hellbolt", "Silence of Kings"],
	"Staff": ["Gnarled Staff", "Apprentice Staff", "Sage's Staff", "Serpent Staff", "Last Lantern", "Tempest Rod", "Voice of the Abyss"],
	"armor": ["Leather Vest", "Ring Mail", "Scale Mail", "Gilded Plate", "Shroud of Dusk", "Wyrmscale Aegis", "Deepforged Shell"],
	"ring": ["Copper Ring", "Silver Ring", "Jade Ring", "Ruby Ring", "Band of Echoes", "Eye of the Deep", "Seal of the Endless"]
}
# From Legendary up every kind has its own power. Numbers are for Legendary, Mythic and Ancient.
const FIRST_POWER := 4
const POWERS := {
	"Sword": ["Wildfire", "%d%% of hits set the enemy on fire", [25, 40, 60]],
	"Axe": ["Executioner", "+%d%% damage to enemies below 40%% life", [30, 45, 70]],
	"Spear": ["Giant Slayer", "+%d%% damage to bosses and elites", [20, 30, 45]],
	"Dagger": ["Blood Drinker", "Critical hits give back %d life", [2, 4, 7]],
	"Hammer": ["Concussion", "%d%% of hits stun the enemy for a moment", [20, 30, 45]],
	"Bow": ["Ricochet", "Arrows also hurt a second enemy nearby for %d%%", [30, 45, 65]],
	"Crossbow": ["Ambush", "+%d%% damage to enemies at full life", [40, 60, 90]],
	"Staff": ["Mana Well", "Every kill gives back %d mana", [2, 3, 5]],
	"armor": ["Phoenix", "Once per floor, survive a killing blow with %d%% life", [20, 35, 50]],
	"ring": ["Resonance", "The ultimate charges %d%% faster", [20, 35, 60]]
}
# No luck at all finds these before the floor below
const FIRST_FLOOR := [1, 1, 1, 3, 10, 25, 45]
const WEIGHT := [1000.0, 320.0, 60.0, 9.0, 1.8, 0.3, 0.05]
# Where gear comes from: chance that it drops at all, luck, and the worst it can be
const SOURCES := {
	"enemy": {"name": "Enemy", "chance": 0.025, "luck": 1.0, "min": 0},
	"elite": {"name": "Elite", "chance": 0.07, "luck": 1.3, "min": 0},
	"chest": {"name": "Chest", "chance": 0.35, "luck": 1.25, "min": 0},
	"vault": {"name": "Hidden chest", "chance": 0.60, "luck": 1.5, "min": 0},
	"prize": {"name": "Goblin, mimic, trial", "chance": 1.0, "luck": 1.7, "min": 1},
	"boss": {"name": "Boss", "chance": 1.0, "luck": 2.0, "min": 1},
	"ancient": {"name": "Boss of floor 25, 50...", "chance": 1.0, "luck": 2.4, "min": 2}
}

static func kind_of(it: Dictionary) -> String:
	var s := str(it.get("slot", "ring"))
	return str(it.get("wt", "Sword")) if s == "weapon" else s

static func tier_of(it: Dictionary) -> int:
	return maxi(0, RARITIES.find(str(it.get("r", "Common"))))

static func id_of(it: Dictionary) -> String:
	return "%s:%d" % [kind_of(it), tier_of(it)]

# The default rags of a new hero are not a find
static func is_find(it: Dictionary) -> bool:
	return int(it.get("v", 0)) > 0 and NAMES.has(kind_of(it))

# Strength of the power of a kind, 0 when that rarity has none
static func power(kind: String, tier: int) -> int:
	if tier < FIRST_POWER or not POWERS.has(kind): return 0
	return int(POWERS[kind][2][mini(tier, 6) - FIRST_POWER])

static func item_power(it: Dictionary, kind: String) -> int:
	return power(kind, tier_of(it)) if kind_of(it) == kind else 0

static func power_text(kind: String, tier: int) -> String:
	var v := power(kind, tier)
	return "" if v == 0 else str(POWERS[kind][1]) % v

# Chance of each rarity once something drops there. They add up to 1.
static func odds(source: String, fl: int, cursed := false) -> Array[float]:
	var s: Dictionary = SOURCES[source]
	var luck := float(s["luck"]) * (1.0 + 0.5 * minf(fl, 100.0) / 100.0) * (1.25 if cursed else 1.0)
	var out: Array[float] = []
	var total := 0.0
	for i in RARITIES.size():
		var open: bool = i >= int(s["min"]) and fl >= int(FIRST_FLOOR[i])
		out.append(float(WEIGHT[i]) * pow(luck, i) if open else 0.0)
		total += out[i]
	for i in out.size(): out[i] /= total
	return out

static func drop_chance(source: String, cursed := false) -> float:
	return minf(1.0, float(SOURCES[source]["chance"]) * (2.0 if cursed else 1.0))

# What fights or openings it takes to see this rarity there, 0 when it cannot happen
static func one_in(source: String, fl: int, tier: int) -> float:
	var p := drop_chance(source) * odds(source, fl)[tier]
	return 0.0 if p <= 0.0 else 1.0 / p

static func pick(list: Array[float], roll: float) -> int:
	for i in list.size():
		roll -= list[i]
		if roll < 0.0 and list[i] > 0.0: return i
	for i in range(list.size() - 1, -1, -1):
		if list[i] > 0.0: return i
	return 0

# Plain strength range of a kind and rarity on a floor
static func base_value(fl: int, tier: int) -> int:
	return maxi(1, int(round((1.0 + float(fl) * 0.4) * (1.0 + float(tier) * 0.65))))
