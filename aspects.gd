extends RefCounted
# Aspects: a legendary power that may sit on any Legendary or better piece, on top of the power
# of its kind. They are not tied to a class, so two heroes of the same class can play very
# differently. A piece shows it in its name ("Thundering Ashen Oath").
# The forge can Extract the aspect of a piece (the piece is destroyed) into the hero's Aspect
# book, and Imprint any aspect of the book on another Legendary or better piece.
# World.asp(p, key) sums what the worn pieces give; the effects live in world.gd.

## key: [name, prefix of the piece name, text with %d, values for Legendary, Mythic, Ancient, Void]
const LIST := {
	"storm": ["Thunderstruck", "Thundering", "%d%% of your hits call lightning on another foe near the target for twice the damage", [8, 12, 16, 22]],
	"chain": ["Chain Reaction", "Volatile", "Slain foes burst for %d%% of their life on the foes around them", [15, 22, 30, 40]],
	"momentum": ["Momentum", "Surging", "Every kill gives +%d%% damage for 5 s, up to 10 times", [2, 3, 4, 5]],
	"glass": ["Glass Cannon", "Reckless", "+%d%% damage, but you take a third of that more damage", [20, 28, 36, 48]],
	"berserk": ["Bloodlust", "Bloodthirsty", "+%d%% damage while you are below half life", [25, 35, 45, 60]],
	"cull": ["Culling Edge", "Culling", "Foes that are not bosses die at once below %d%% life", [8, 11, 14, 18]],
	"bloodbath": ["Bloodbath", "Butcher's", "Every kill heals %d%% of your life", [1, 2, 3, 4]],
	"ember": ["Burning Aura", "Smoldering", "Foes within 2 steps burn for %d%% of your attack every second", [15, 22, 30, 40]],
	"frost": ["Frost Skin", "Frozen", "When hit, %d%% chance to freeze every foe next to you", [15, 20, 25, 35]],
	"bulwark": ["Bulwark", "Steadfast", "After 4 s without a hit, a barrier takes the next blow up to %d%% of your life", [10, 15, 20, 28]],
	"echo": ["Echo", "Echoing", "%d%% of your spells and skills cost nothing", [12, 18, 24, 32]],
	"stone": ["Stoneskin", "Stoneborn", "You take %d%% less damage", [5, 7, 9, 12]],
	"midas": ["Midas Touch", "Midas'", "Kills have %d%% chance to leave a pile of gold", [10, 15, 20, 28]],
	"jeweler": ["Jeweler", "Faceted", "+%d%% chance to find gems", [30, 45, 60, 90]],
	"swift": ["Swift Kill", "Swift", "Kills have %d%% chance to make your dash ready", [20, 30, 40, 55]],
	"arc": ["Arc Crit", "Sparking", "Critical hits jump to %d foes near the target for half the damage", [1, 2, 2, 3]],
	"elixir": ["Elixir", "Alchemist's", "Potions also give +%d%% damage for 8 s", [20, 30, 40, 55]],
	"guardian": ["Guardian Spirit", "Guardian's", "Friends within 5 steps take %d%% less damage", [6, 9, 12, 16]],
	"starfall": ["Starfall", "Starborn", "Every 12th hit drops a star for %d%% of your attack on every foe around", [150, 220, 300, 420]],
	"siphon": ["Soul Siphon", "Siphoning", "Every kill gives back %d%% of your mana or fury", [4, 6, 8, 11]],
	"warlord": ["Warlord", "Warlord's", "Your minions and totems hit %d%% harder", [20, 30, 45, 65]],
	"predator": ["Predator", "Predatory", "+%d%% damage to foes that are frozen, stunned, slowed or burning", [15, 22, 30, 40]],
	"kingslayer": ["Kingslayer", "Kingslayer's", "+%d%% damage to bosses and lords", [10, 15, 20, 28]],
	"thorncoat": ["Thorncoat", "Thorned", "Foes that hit you take %d%% of the damage back, as many times as they dare", [40, 60, 80, 110]],
}
const KEYS := ["storm", "chain", "momentum", "glass", "berserk", "cull", "bloodbath", "ember", "frost", "bulwark", "echo", "stone",
	"midas", "jeweler", "swift", "arc", "elixir", "guardian", "starfall", "siphon", "warlord", "predator", "kingslayer", "thorncoat"]
const FIRST_TIER := 4 ## Legendary
## Chance a dropped piece comes with an aspect, by rarity from Legendary on
const CHANCE := [0.4, 0.65, 1.0, 1.0]
const COL := Color(1.0, 0.55, 0.2)
const EXTRACT_BASE := 300
const IMPRINT_BASE := 500
const MOMENTUM_T := 5.0
const MOMENTUM_MAX := 10
const BULWARK_WAIT := 4.0
const STAR_EVERY := 12

static func valid(key: String) -> bool:
	return LIST.has(key)

static func can_hold(it: Dictionary, items_script) -> bool:
	return int(it.get("v", 0)) > 0 and items_script.tier_of(it) >= FIRST_TIER

## Strength of an aspect on a piece of a rarity tier (4 Legendary .. 7 Void)
static func value(key: String, tier: int) -> int:
	if not LIST.has(key) or tier < FIRST_TIER: return 0
	var v: Array = LIST[key][3]
	return int(v[clampi(tier - FIRST_TIER, 0, v.size() - 1)])

static func name_of(key: String) -> String:
	return str(LIST[key][0]) if LIST.has(key) else "?"

static func prefix(key: String) -> String:
	return str(LIST[key][1]) if LIST.has(key) else ""

static func text(key: String, tier: int) -> String:
	return "" if not LIST.has(key) else str(LIST[key][2]) % value(key, tier)

## Rolls an aspect for a fresh piece, "" for none
static func roll(tier: int, rng: RandomNumberGenerator) -> String:
	if tier < FIRST_TIER: return ""
	if rng.randf() >= float(CHANCE[clampi(tier - FIRST_TIER, 0, CHANCE.size() - 1)]): return ""
	return str(KEYS[rng.randi() % KEYS.size()])

static func extract_cost(tier: int, fl: int) -> int:
	return int((EXTRACT_BASE + fl * 12) * (1.0 + 0.5 * maxi(0, tier - FIRST_TIER)))

static func imprint_cost(tier: int, fl: int) -> int:
	return int((IMPRINT_BASE + fl * 25) * (1.0 + 0.6 * maxi(0, tier - FIRST_TIER)))

## The aspects a hero has in its book, in list order
static func book(p: Dictionary) -> Array:
	var b = p.get("aspb", [])
	var out := []
	if b is Array:
		for k in KEYS:
			if k in b: out.append(k)
	return out
