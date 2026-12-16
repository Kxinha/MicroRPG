class_name World
extends RefCounted

const P_RAD := 0.26
const DIRS := {
	"N": Vector2(0, -1), "S": Vector2(0, 1), "E": Vector2(1, 0), "W": Vector2(-1, 0),
	"NE": Vector2(0.7, -0.7), "NW": Vector2(-0.7, -0.7), "SE": Vector2(0.7, 0.7), "SW": Vector2(-0.7, 0.7),
	"STOP": Vector2.ZERO
}
const CLASSES := {
	"Warrior": {"hp": 24, "mp": 100, "atk": 4, "def": 2, "spd": 3.5, "crit": 0.10, "ls": 0.05, "vis": 5, "ranged": false, "skill": "Whirlwind", "mp_cost": 20},
	"Rogue":   {"hp": 16, "mp": 100, "atk": 4, "def": 0, "spd": 4.3, "crit": 0.28, "ls": 0.10, "vis": 6, "ranged": false, "skill": "Shadowstep", "mp_cost": 20},
	"Mage":    {"hp": 14, "mp": 32, "atk": 3, "def": 0, "spd": 3.6, "crit": 0.15, "ls": 0.00, "vis": 6, "ranged": true,  "skill": "Arcane Nova", "mp_cost": 8},
	"Paladin": {"hp": 22, "mp": 18, "atk": 3, "def": 2, "spd": 3.4, "crit": 0.10, "ls": 0.08, "vis": 5, "ranged": false, "skill": "Holy Aegis", "mp_cost": 7},
	"Ranger":  {"hp": 18, "mp": 100, "atk": 4, "def": 1, "spd": 4.1, "crit": 0.22, "ls": 0.05, "vis": 7, "ranged": true,  "skill": "Volley", "mp_cost": 20},
	"Shaman":  {"hp": 18, "mp": 20, "atk": 3, "def": 1, "spd": 3.7, "crit": 0.12, "ls": 0.04, "vis": 6, "ranged": true,  "skill": "Spirit Totem", "mp_cost": 7},
	"Summoner": {"hp": 15, "mp": 22, "atk": 3, "def": 0, "spd": 3.7, "crit": 0.10, "ls": 0.03, "vis": 6, "ranged": true, "skill": "Raise Skeleton", "mp_cost": 12},
	"Cleric":  {"hp": 17, "mp": 26, "atk": 3, "def": 1, "spd": 3.7, "crit": 0.08, "ls": 0.00, "vis": 6, "ranged": true, "skill": "Mass Heal", "mp_cost": 7}
}
const ULTS := {
	"Warrior": "Earthsplitter", "Rogue": "Blade Storm", "Mage": "Meteor Shower", "Paladin": "Divine Light",
	"Ranger": "Arrow Storm", "Shaman": "Spirit Surge", "Summoner": "Bone Army", "Cleric": "Resurrection"
}
const ULT_MAX := 100
## These fight with Fury (kept in "mp", always up to 100) instead of mana: it starts empty, only weapon hits fill it,
## it stays until it is spent, and the spells it pays for hit 2.6 times as hard. A full bar also attacks faster.
const FURY := ["Warrior", "Rogue", "Ranger"]
const FURY_MAX := 100.0
const FURY_HIT := 15.5      ## fury per second of weapon cooldown spent on a hit
const FURY_HASTE := 1.25    ## attack speed while the bar is full
## What makes each class special, always on (_class_passive)
const PASSIVES := {
	"Warrior": ["Blood Rage", "The more life you lose, the harder you hit, up to +40%"],
	"Rogue": ["Backstab", "+60% damage to enemies that are stunned or did not see you, +35% to poisoned ones"],
	"Mage": ["Shatter", "+50% damage to enemies that burn, freeze or are slowed. Your hits set them on fire"],
	"Paladin": ["Righteous Blow", "Every 4th hit is doubled and heals the party near you"],
	"Ranger": ["Long Shot", "The farther the enemy, the harder you hit, up to +40%"],
	"Shaman": ["Static", "Every 5th hit throws lightning at two more enemies"],
	"Summoner": ["Soul Eater", "Every kill, yours or of your minions, gives back 6% of your mana"],
	"Cleric": ["Grace", "Every 3rd hit heals the most hurt hero near you"],
}

func uses_fury(p: Dictionary) -> bool:
	return str(p.get("cls", "")) in FURY

func fury_full(p: Dictionary) -> bool:
	return uses_fury(p) and float(p["mp"]) >= FURY_MAX - 0.5

# Mana classes get their bar back. Fury only comes from hitting.
func _refill(p: Dictionary) -> void:
	if not uses_fury(p): p["mp"] = p["max_mp"]

# One swing or shot that landed on n enemies
func _gain_fury(p: Dictionary, secs: float, n: int, crit: bool) -> void:
	if n <= 0 or not uses_fury(p) or Muts.no_mana(self): return
	var was_full := fury_full(p)
	var g := FURY_HIT * secs * (1.0 + 0.25 * mini(4, n - 1)) * (1.5 if crit else 1.0)
	g *= 1.0 + minf(100.0, gear_stat(p, "mana")) / 100.0 + (ev(p, "mana") + gear_mod(p, "mana")) / 100.0
	p["mp"] = minf(FURY_MAX, float(p["mp"]) + g)
	if fury_full(p) and not was_full: _spawn_float(p["x"], p["y"] - 0.8, "FURY FULL!", "crit")
## Burn and poison grow with the hero who lit them (5.24.0). Before they were a flat 2 + floor/4, nothing at depth.
func dot_power(p: Dictionary) -> int:
	return int(p.get("atk", 1)) + gear_stat(p, "atk") + int(p.get("m_atk", 0))
func ignite(e: Dictionary, p: Dictionary, secs: float, mult := 0.3) -> void:
	var d := maxi(1, int(dot_power(p) * mult * Attrs.mult(p, "elemx")))
	if float(e.get("burn_t", 0.0)) <= 0.0 or d > int(e.get("burn_d", 0)): e["burn_d"] = d
	e["burn_t"] = maxf(float(e.get("burn_t", 0.0)), secs)
func envenom(e: Dictionary, p: Dictionary, secs: float, mult := 0.5) -> void:
	var d := maxi(1, int(dot_power(p) * mult * Attrs.mult(p, "elemx")))
	if float(e.get("psn_t", 0.0)) <= 0.0 or d > int(e.get("psn_d", 0)): e["psn_d"] = d
	e["psn_t"] = maxf(float(e.get("psn_t", 0.0)), secs)
## Mana classes that live on spells get it back faster
const MANA_FLOW := {"Mage": 3.2, "Summoner": 1.4}
const ROLES := {"Warrior": "TANK", "Paladin": "TANK", "Cleric": "HEALER", "Shaman": "SUPPORT"} # others: DAMAGE
const ENEMY_DEFS := {
	"S": {"name": "Slime",           "hp": 6,  "atk": 1, "spd": 1.4, "ai": "chase"},
	"G": {"name": "Goblin",          "hp": 5,  "atk": 1, "spd": 2.3, "ai": "flank"},
	"O": {"name": "Orc Brute",       "hp": 12, "atk": 3, "spd": 1.3, "ai": "charger", "nokb": true},
	"A": {"name": "Skeleton Archer", "hp": 5,  "atk": 2, "spd": 1.7, "ai": "kiter"},
	"W": {"name": "Dark Mage",       "hp": 6,  "atk": 3, "spd": 1.5, "ai": "kiter"},
	"K": {"name": "Shadow Assassin", "hp": 7,  "atk": 3, "spd": 2.6, "ai": "ambush"},
	"H": {"name": "Necromancer",     "hp": 9,  "atk": 2, "spd": 1.4, "ai": "necro"},
	"V": {"name": "Vampire",         "hp": 10, "atk": 3, "spd": 2.2, "ai": "vamp"},
	"R": {"name": "Wraith",          "hp": 7,  "atk": 2, "spd": 1.5, "ai": "phase"},
	"T": {"name": "Stone Golem",     "hp": 18, "atk": 4, "spd": 1.0, "ai": "tank"},
	"L": {"name": "Lich",            "hp": 14, "atk": 4, "spd": 1.5, "ai": "lich"},
	"D": {"name": "Demon",           "hp": 18, "atk": 5, "spd": 2.0, "ai": "boss"},
	"X": {"name": "Frost Wyrm",      "hp": 22, "atk": 5, "spd": 1.6, "ai": "kiter"},
	"Z": {"name": "Void Stalker",    "hp": 16, "atk": 6, "spd": 2.8, "ai": "ambush"},
	"E": {"name": "Ember Imp",       "hp": 4,  "atk": 4, "spd": 3.0, "ai": "bomber"},
	"J": {"name": "Splitter Jelly",  "hp": 10, "atk": 2, "spd": 1.3, "ai": "chase"},
	"N": {"name": "Shield Knight",   "hp": 14, "atk": 3, "spd": 1.6, "ai": "shield"},
	"F": {"name": "Hellhound",       "hp": 12, "atk": 5, "spd": 3.0, "ai": "flank"},
	"U": {"name": "Tormentor",       "hp": 12, "atk": 6, "spd": 1.7, "ai": "kiter"},
	"Y": {"name": "Hell Knight",     "hp": 22, "atk": 6, "spd": 1.7, "ai": "shield"},
	"B": {"name": "Dungeon Boss",    "hp": 26, "atk": 4, "spd": 1.8, "ai": "boss"}
}

const Items := preload("res://items.gd") # names, powers and rarity of all gear
const Deep := preload("res://deep.gd") # the creatures of floor 61 and deeper
const Spells := preload("res://spells.gd") # mana spells on keys 1, 2, 3
const Gems := preload("res://gems.gd") # gems and sockets
const Loot := preload("res://loot.gd") # loot on the floor and the pet
const Gamble := preload("res://gamble.gd") # the Gambler idol of the sanctuaries
const Mercs := preload("res://mercs.gd") # mercenaries hired in the sanctuaries
const Nemesis := preload("res://nemesis.gd") # the elite that felled a hero comes back for more
const Events := preload("res://events.gd") # rare events of a floor
const VoidR := preload("res://voidrealm.gd") # the things, lords and Essences of the Void
const Aspects := preload("res://aspects.gd") # legendary powers on any Legendary+ piece
const Pylons := preload("res://pylons.gd") # pylons: short party buffs found on the floors
const Pacts := preload("res://pacts.gd") # altars of pact: a harder floor that pays more
const Curses := preload("res://curses.gd") # curse sigils in sanctuaries: ten hard floors for a Tribute
const Bounties := preload("res://bounties.gd") # optional floor contracts that pay a Bounty Cache
const Sets := preload("res://sets.gd") # set items: 2, 4 and 6 worn pieces wake bonuses
const Elites := preload("res://elites.gd") # what the elite affixes do
const Muts := preload("res://mutators.gd") # the deadly mutators of floor 10 and deeper
const Market := preload("res://market.gd") # the hall of pedestals of the sanctuaries (6.1.0)
const Arms := preload("res://arms.gd") # slash, pierce and blunt, and the weight of the armor (6.0.0)
const Stamina := preload("res://stamina.gd") # the dash and running share one bar (6.2.0)
const Dual := preload("res://dual.gd") # a melee weapon in the off hand swings too (6.3.0)
const Attrs := preload("res://attrs.gd") # seven attributes with sub skills, in place of the talents (6.4.0)
const Magic := preload("res://magic.gd") # magic schools, scrolls, staff spells, spell keys (6.5.0)
const Foes := preload("res://foes.gd") # damage types of the monsters, their effects, armor resistances (6.6.0)
const RARITIES := Items.RARITIES
const TRIAL_CHARGE := 1.2 # seconds standing on the altar to start it
const AFFIXES := ["Vampiric", "Swift", "Armored", "Berserk", "Arcane", "Relentless", "Molten", "Frozen", "Teleporter", "Splitter", "Shielded"]
## Takes the hit but never flies back: Relentless elites, Orc Brutes and Stone Golems keep walking at you
func no_knockback(e: Dictionary) -> bool:
	return str(e.get("ai", "")) == "tank" or Elites.has(e, "Relentless") or bool(ENEMY_DEFS.get(str(e.get("k", "")), {}).get("nokb", false))

# Weapon types: each one plays differently (cooldown, reach, area, damage)
const WEAPONS := {
	"Sword":    {"cd": 0.42, "reach": 0.85, "rad": 1.05, "mult": 1.00, "ranged": false, "crit": 0.00},
	"Axe":      {"cd": 0.60, "reach": 0.80, "rad": 1.45, "mult": 1.35, "ranged": false, "crit": 0.00},
	"Spear":    {"cd": 0.52, "reach": 1.65, "rad": 0.85, "mult": 1.12, "ranged": false, "crit": 0.03},
	"Dagger":   {"cd": 0.26, "reach": 0.70, "rad": 0.85, "mult": 0.70, "ranged": false, "crit": 0.12},
	"Hammer":   {"cd": 0.75, "reach": 0.85, "rad": 1.30, "mult": 1.65, "ranged": false, "crit": 0.00},
	"Bow":      {"cd": 0.45, "ranged": true, "pspd": 7.5, "mult": 1.00, "crit": 0.04, "life": 1.3},
	"Staff":    {"cd": 0.55, "ranged": true, "pspd": 5.5, "mult": 1.25, "crit": 0.00, "life": 1.3},
	"Crossbow": {"cd": 0.85, "ranged": true, "pspd": 10.0, "mult": 1.75, "crit": 0.06, "life": 1.1},
	"Greatsword": {"cd": 0.68, "reach": 0.95, "rad": 1.50, "mult": 1.55, "ranged": false, "crit": 0.02},
	"Katana":   {"cd": 0.34, "reach": 0.85, "rad": 0.95, "mult": 0.85, "ranged": false, "crit": 0.15},
	"Wand":     {"cd": 0.32, "ranged": true, "pspd": 8.0, "mult": 0.75, "crit": 0.05, "life": 1.1},
	"Flail":    {"cd": 0.62, "reach": 0.90, "rad": 1.40, "mult": 1.40, "ranged": false, "crit": 0.00},
	"Longbow":  {"cd": 0.60, "ranged": true, "pspd": 9.5, "mult": 1.35, "crit": 0.08, "life": 1.5},
	"Club":     {"cd": 0.55, "reach": 0.85, "rad": 1.20, "mult": 1.25, "ranged": false, "crit": 0.00},
	"Scythe":   {"cd": 0.58, "reach": 1.20, "rad": 1.35, "mult": 1.20, "ranged": false, "crit": 0.02},
	"Scepter":  {"cd": 0.50, "ranged": true, "pspd": 6.0, "mult": 1.10, "crit": 0.00, "life": 1.3},
	# Arsenal (6.0.0): long reach is slow, short reach is fast; damage per second stays close
	"Battleaxe": {"cd": 0.74, "reach": 0.95, "rad": 1.55, "mult": 1.62, "ranged": false, "crit": 0.00},
	"Maul":     {"cd": 0.98, "reach": 0.95, "rad": 1.45, "mult": 2.15, "ranged": false, "crit": 0.00},
	"Poleaxe":  {"cd": 0.80, "reach": 1.50, "rad": 1.20, "mult": 1.62, "ranged": false, "crit": 0.02},
	"Halberd":  {"cd": 0.84, "reach": 1.80, "rad": 1.10, "mult": 1.62, "ranged": false, "crit": 0.02},
	"Mace":     {"cd": 0.56, "reach": 0.85, "rad": 1.15, "mult": 1.30, "ranged": false, "crit": 0.00},
	"Knuckles": {"cd": 0.22, "reach": 0.55, "rad": 0.75, "mult": 0.56, "ranged": false, "crit": 0.06},
	"Shortsword": {"cd": 0.32, "reach": 0.72, "rad": 0.92, "mult": 0.80, "ranged": false, "crit": 0.06},
	"Throwing": {"cd": 0.30, "ranged": true, "pspd": 9.0, "mult": 0.66, "crit": 0.08, "life": 0.9}
}
const CLASS_WEAPONS := {
	"Warrior": ["Sword", "Axe", "Hammer", "Spear", "Greatsword", "Battleaxe", "Maul", "Poleaxe", "Halberd"],
	"Rogue":   ["Dagger", "Sword", "Spear", "Katana", "Shortsword", "Knuckles", "Throwing"],
	"Mage":    ["Staff", "Wand"],
	"Paladin": ["Hammer", "Sword", "Axe", "Flail", "Mace", "Maul", "Poleaxe"],
	"Ranger":  ["Bow", "Crossbow", "Spear", "Longbow", "Shortsword", "Throwing"],
	"Shaman":  ["Staff", "Hammer", "Spear", "Club", "Mace", "Knuckles"],
	"Summoner": ["Staff", "Dagger", "Spear", "Scythe"],
	"Cleric":  ["Staff", "Hammer", "Scepter", "Mace"]
}
# Bonus stats rolled on Rare+ gear (values are percent, thorns is flat)
## How much faster than its start each class may ever get (shop, talents, relics). Tanks barely move faster.
const SPD_ROOM := {"Warrior": 0.25, "Paladin": 0.15, "Rogue": 0.9, "Ranger": 0.7, "Mage": 0.35, "Shaman": 0.35, "Summoner": 0.35, "Cleric": 0.35}
const SPD_GEAR_MAX := 25.0 ## percent of speed that gear, mods and the Cloak power may add together

func spd_cap(p: Dictionary) -> float:
	var c: Dictionary = CLASSES.get(str(p.get("cls", "Warrior")), CLASSES["Warrior"])
	return float(c["spd"]) + float(SPD_ROOM.get(str(p.get("cls", "")), 0.35))

func spd_full(p: Dictionary) -> bool:
	return float(p["spd"]) >= spd_cap(p) - 0.001

const MOD_KEYS := ["crit", "ls", "gold", "xp", "spd", "thorns"]
const MOD_COUNT := {"Common": 0, "Uncommon": 0, "Rare": 1, "Epic": 1, "Legendary": 2, "Mythic": 2, "Ancient": 3, "Void": 4}
const BAG_START := 10 ## every hero starts with a small bag
const BAG_MAX := 50   ## bought in the sanctuary shop, 5 more slots each time, and it costs a lot
const BAG_STEP := 5
static func bag_cap(p: Dictionary) -> int:
	return clampi(int(p.get("bag", BAG_START)), BAG_START, BAG_MAX)
static func auto_equip(p: Dictionary) -> bool:
	return bool(p.get("aeq", true))
## 5.22.0, what a full bag does with a new piece. Both off: the piece waits on the floor, "BAG FULL".
## Sell when full sells the new piece. Swap the worst takes it when it beats the weakest piece of the
## bag and sells that one instead. Locked pieces and pieces holding gems are never sold
static func sell_full(p: Dictionary) -> bool:
	return bool(p.get("sfl", false))
static func swap_worst(p: Dictionary) -> bool:
	return bool(p.get("swp", false))
# One biome every ten floors, each with its tiles (main.gd), its music (game_audio.gd), its
# natives (half of the enemies, once the floor is deep enough for them), its boss, the liquid
# that fills its pools ("=") and how often a floor is dark. After floor 100 they come again.
const BIOMES := [
	{"name": "Damp Crypt", "natives": ["A", "S"], "liquid": "", "dark": 0.35},
	{"name": "Goblin Warren", "natives": ["G", "G", "O"], "liquid": "", "dark": 0.30},
	{"name": "Drowned Mire", "natives": ["S", "J", "R"], "liquid": "ACID", "dark": 0.45},
	{"name": "Sunken Tomb", "natives": ["A", "N", "H"], "liquid": "TAR", "dark": 0.40},
	{"name": "Frozen Catacombs", "natives": ["X", "R"], "liquid": "FROST", "dark": 0.30},
	{"name": "Crystal Caverns", "natives": ["T", "K", "W"], "liquid": "ACID", "dark": 0.40},
	{"name": "Obsidian Vault", "natives": ["N", "T", "K"], "liquid": "LAVA", "dark": 0.45},
	{"name": "Volcanic Core", "natives": ["E", "D", "O"], "liquid": "LAVA", "dark": 0.35},
	{"name": "Flesh Pits", "natives": ["V", "J", "D"], "liquid": "ACID", "dark": 0.50},
	{"name": "Abyssal Depths", "natives": ["Z", "L", "R"], "liquid": "VOID", "dark": 0.60},
	# not in the rotation: past floor 50 a whole stretch of nine floors may turn into Hell (see is_hell)
	{"name": "Infernal Rift", "natives": ["F", "U", "Y", "D", "E"], "liquid": "LAVA", "dark": 0.0},
	# not in the rotation either, rarer and crueler than Hell: the Void (see is_void)
	{"name": "The Void", "natives": ["Z", "R", "L", "K"], "liquid": "VOID", "dark": 1.0}
]
const ROTATION := 10 ## biomes that take turns; the last one of BIOMES is Hell
const HELL := 10
const HELL_FROM := 51 ## the first floor Hell may start on
const HELL_CHANCE := 0.03 ## chance that a stretch of nine floors past floor 50 is Hell
const HELL_POOL: Array[String] = ["F", "U", "Y", "D", "E", "Z"]
## The Void: 1% of the stretches from floor 81 on (81-89, 91-99, 101-109...), in every mode but the Daily
## (Hard only raises Hell, never the Void). Lords on every floor in a dedicated arena, x5 and x9 the most
## lords and the biggest arenas, x9 the cruelest.
## Pitch black, the dark pulses and hurts whoever stands away from a lit brazier, potions heal half,
## no rest healing, the Reaper comes sooner, and the enemies hit harder than in Hell. It pays the most.
const VOID := 11
const VOID_CHANCE := 0.01
const VOID_FROM := 81 ## the first floor the Void may start on
const VOID_POOL: Array[String] = VoidR.POOL
const VOID_HP := 2.2   ## against a normal floor (Hell is 1.6)
const VOID_ATK := 2.4  ## (Hell is 1.9)
const VOID_PAY := 3.0  ## gold and experience (Hell is 2.0)
const VOID_POT := 0.5  ## potions heal half
const VOID_PULSE := 18.0 ## seconds between two pulses of the dark
const VOID_PULSE_DMG := 0.12 ## of the max life, true damage, away from the light
const VOID_WARDEN := 16 ## BOSS_KINDS: the first lord of the Void (voidrealm.gd LORDS)
const VOID_LORD := 17   ## Nhal'Zeth, always on the last floor of the Void, stronger than the Archdemon
const VOID_CROWD := 2.6 ## how many more things crawl on a floor of the Void
const VOID_LORD_PARTY := 0.5 ## each extra hero gives the lords of the Void half their life again (on top of party_hp)
const STAR_RAD := 6 ## fallen stars "*" light the arenas of the Void

# One unique boss per biome (floors x5 and x9), with its own minions and special attack
const BOSS_KINDS := [
	{"name": "Bone Tyrant",       "minion": "A", "special": "summon", "zone": "rain"},
	{"name": "Goblin Warlord",    "minion": "G", "special": "charge", "zone": "line"},
	{"name": "Rot Mother",        "minion": "J", "special": "summon", "zone": "meteor"},
	{"name": "Buried King",       "minion": "N", "special": "spiral", "zone": "cross"},
	{"name": "Frost Matriarch",   "minion": "R", "special": "nova", "zone": "ring"},
	{"name": "Prism Widow",       "minion": "K", "special": "blink", "zone": "ring"},
	{"name": "Obsidian Colossus", "minion": "T", "special": "shock", "zone": "slam"},
	{"name": "Magma Lord",        "minion": "W", "special": "spiral", "zone": "meteor"},
	{"name": "Flesh Titan",       "minion": "V", "special": "charge", "zone": "slam"},
	{"name": "Abyss Herald",      "minion": "Z", "special": "blink", "zone": "cross"},
	{"name": "Gatekeeper of Hell", "minion": "F", "special": "spiral", "zone": "meteor"},
	{"name": "Archdemon Malgoroth", "minion": "Y", "special": "inferno", "zone": "slam"},
	# the elders take turns on floors 195, 295, 395... (deep.gd)
	{"name": "Ysgarth the World Serpent", "minion": "i", "special": "coils", "zone": "wave"},
	{"name": "Mother of Eyes",    "minion": "a", "special": "gaze", "zone": "cross"},
	{"name": "Kharvath, Storm King", "minion": "e", "special": "storm", "zone": "rain"},
	{"name": "The Last Star",     "minion": "n", "special": "gravity", "zone": "wave"},
	# the Void (VOID_WARDEN, VOID_LORD), after the elders so deep.gd never picks them
	{"name": "Warden of Nothing", "minion": "y", "special": "hollow", "zone": "cross"},
	{"name": "Nhal'Zeth the Unmaker", "minion": "z", "special": "unmake", "zone": "wave"},
	{"name": "The Choir Without Throats", "minion": "C", "special": "choir", "zone": "ring"},
	{"name": "Gnaw, Eater of Stars", "minion": "I", "special": "devour", "zone": "meteor"},
	{"name": "The Inverted Saint", "minion": "M", "special": "invert", "zone": "slam"},
	{"name": "Mother of Static", "minion": "P", "special": "static", "zone": "rain"}
]
const HELL_HP := 1.6  ## life, attack, gold and experience of Hell against a normal floor (its gear is in items.gd)
const HELL_ATK := 1.9
const HELL_PAY := 2.0
const ARCHDEMON := 11 ## the lord at the end of Hell, much stronger than any other boss
const EMBER_CHANCE := 0.01 ## Soul Ember from a boss of a floor ending in 9 (eternal.gd has the tree)

var rng := RandomNumberGenerator.new()
var map_seed := 1337
var floor_num := 1
var w := 22
var h := 16
var time_s := 0.0
var is_safe := false
var mkt_w := 0 ## columns of the Market hall west of a sanctuary, 0 without one
## The middle of the sanctuary room itself, east of the Market hall
func sanct_cx() -> int:
	return mkt_w + int((w - mkt_w) / 2)
var grid: PackedStringArray = []
var explored: PackedByteArray = []
var visible_map: PackedByteArray = []
var players: Dictionary = {}
var enemies: Array = []
var items: Array = []
var projectiles: Array = [] # [{x,y,vx,vy,dmg,t,from_player,pid,col}]
var slashes: Array = []
var totems: Array = [] # Shaman Spirit Totems: [{x,y,t,cd,pid,dmg}]; Summoner skeletons add kind "skel"
var floats: Array = []
var zones: Array = [] # telegraphed boss attacks: [{x,y,rad,t,max,dmg,slow}], they hit when t ends
var stairs := Vector2(1.5, 1.5)
var clear_awarded := false
var log_line := "Welcome to MicroRPG"
var _next_eid := 1
var spawn_pt := Vector2i(3, 8)
var pets := {}  # pid -> {x, y, c (the loot it carries), t}, loot.gd
var event := {} # the rare event of this floor, events.gd: {k, t, ...}
var pact := {} # the pact of this floor, pacts.gd: {k, by}
var bounty := {} # the contract of this floor, bounties.gd
var nemesis := {} # the nemesis of the run, nemesis.gd: {k, nm, af, lv, due, vic}
var gambles := {} # wagers of each hero at the Gambler of this sanctuary: {pid: count}
var curses := {} # curses of this stretch, curses.gd: {key: 1}, lifted in the next sanctuary
var curse_won := 0 # curses the party lived through this run
var hell_wish := 0 # 5.21.0 Death Wish taken this run: each one +10% Hell per stretch from floor 51
var void_wish := 0 # 5.21.0 Lifeless Void taken this run: each one +10% Void per stretch from floor 81
var curse_vote := {} # multiplayer: a sigil the party is voting on (curses.gd)
var vote_out := {} # the last vote's result, shown a moment on every screen
var curse_q: Array = [] # the Horde: slain monsters waiting to rise again, host only, curses.gd
var betrayed: Array = [] # mercenaries Betrayal sent away until the curses lift
var pings: Array = [] # map marks of the party: [{x, y, k, pid, t, n}]
# Debug mode (main.gd, only with MICRORPG_DEBUG=1 or --debug, solo): never saved
var dbg_god := {}  # pid -> true: life never drops
var dbg_hide := {} # pid -> true: enemies do not see or hunt the hero
var dbg_power := {} # pid -> true: the hero hits 1000 times harder
var _drop_at := Vector2.INF # where the loot of the kill being paid falls
# Floor mutators: random twists on normal floors (F4+, not boss/sanctuary). The deadly ones of
# mutators.gd join from floor 10 (Muts.FROM)
const MUTATORS := {
	"Darkness":  "Torches burn low, 2 less sight. +30% XP",
	"Swarm":     "More monsters, each one weaker. +30% XP",
	"Gold Rush": "Double gold from everything",
	"Frenzy":    "Monsters 25% faster. +40% XP",
	"Cursed":    "No life regeneration. Double gear drops of better rarity",
	# Deep only (floor 100+): these push the party to lean on its healer and tank
	"Brittle":   "Potions heal half. +50% XP",
	"Ironhide":  "Monsters 50% tougher. +50% gold and XP",
	# Deadly (mutators.gd), floor 10+
	"Bloodmoon": Muts.LIST["Bloodmoon"][0], "Vengeful": Muts.LIST["Vengeful"][0], "Splitter": Muts.LIST["Splitter"][0],
	"Thorns": Muts.LIST["Thorns"][0], "Silence": Muts.LIST["Silence"][0], "Drought": Muts.LIST["Drought"][0],
	"Bleeding": Muts.LIST["Bleeding"][0], "Glass Cannon": Muts.LIST["Glass Cannon"][0], "Hunted": Muts.LIST["Hunted"][0],
	"Collapse": Muts.LIST["Collapse"][0], "Doom Clock": Muts.LIST["Doom Clock"][0], "Leech Floor": Muts.LIST["Leech Floor"][0],
	"Mirror": Muts.LIST["Mirror"][0], "No Retreat": Muts.LIST["No Retreat"][0], "Elite Pack": Muts.LIST["Elite Pack"][0],
	"Pandemonium": Muts.LIST["Pandemonium"][0]
}
const DEEP_MUTATORS := ["Brittle", "Ironhide"]
var mutator := ""
var mut_x := {} # state of a deadly mutator on this floor, mutators.gd
var _force_elite := 0 # Elite Pack: elites this room still owes
var dark := false # see _pick_dark
const LIT_MAX := 14
const BRAZIER_RAD := 5
var _lit: Array[Vector2i] = [] # braziers that burn
var _sight_cache := {} # what each hero and brazier sees, until a tile changes
var map_rev := 0 # changes whenever a new map exists (network and minimap use it)
var tile_log: Array = [] # tiles changed after generation: [x, y, ch], flushed by Net
var _log_tiles := false
var need_kills := 999999 # kills that open the stairs on this floor
var floor_kills := 0
var net_left := -1 # client side: values computed by the host
var net_open := false
var _vis_key := ""
var vis_rev := 0 # grows whenever the fog or a tile changes: the drawing reuses its ground until then
var _tick_n := 0
var layout := "" # "" = rooms, "Cavern", "Pillar Hall"
# Rune seals of the deep: the stairs stay shut until every rune is lit. st 0 = asleep, 1 = wardens alive, 2 = lit
const RUNE_FLOOR := 25
const RUNE_CHARGE := 1.5
var runes: Array = []
# Portals link two far rooms: [x, y, pair]. The Reaper comes for whoever lingers on a deep floor.
var portals: Array = []
var reaper: Dictionary = {} # {left, on, x, y, cd}
const REAPER_FLOOR := 30
var trial: Dictionary = {} # Trial Altar: {x,y,wave,chg}; wave 0 = waiting, 1..trial_waves() = fighting, left = enemies of the wave

## Ways to play, picked when a run starts. TRIAL ends on floor 50 (60 when its rare Hell of 51 to 59 shows up),
## HARD ends on floor 100 and half of its stretches past 50 are Hell, ENDLESS never ends.
const MODES := {
	"TRIAL": {"name": "Trial", "goal": 50, "hell": HELL_CHANCE},
	"HARD": {"name": "Hard", "goal": 100, "hell": 0.5},
	"ENDLESS": {"name": "Endless", "goal": 0, "hell": HELL_CHANCE},
	"DAILY": {"name": "Daily", "goal": 30, "hell": 0.0}
}
const MODE_PAY := {"TRIAL": 1, "HARD": 3, "DAILY": 2}
## Daily Challenge: one map for everyone each day (UTC), solo, and cruel on purpose.
## Only a hero with a good part of the Eternal Talents is meant to see floor 30.
const DAILY_HP := 2.6   ## life of every enemy and boss
const DAILY_ATK := 2.4  ## their attack
const DAILY_POT := 0.6  ## potions heal less
const DAILY_GOLD := 1.5 ## and the gold is a little better, the shop matters
const DAILY_MUTATORS := ["Darkness", "Frenzy", "Cursed", "Brittle", "Ironhide"]

## Today in UTC as YYYY-MM-DD, the same for every player in the world
static func daily_date(unix := -1.0) -> String:
	return Time.get_date_string_from_unix_time(int(Time.get_unix_time_from_system() if unix < 0.0 else unix))

## The seed of a day: every player gets the same floors, enemies and mutators
static func daily_seed(date: String) -> int:
	var h := 2166136261
	for c in ("MicroRPG daily " + date).to_utf8_buffer(): h = ((h ^ c) * 16777619) & 0x7fffffff
	return 1000 + h % 89999000 # Soul Embers for clearing the mode, every hero gets them
var mode := "ENDLESS"
var daily_day := "" # the UTC day of a Daily Challenge run, "" for the other modes
var daily_ranked := false # this Daily run is the first of its day on this PC (daily.gd)
var won := false # the goal floor of the mode was reached: the run is complete
var ember_out: Array = [] # Soul Embers earned this tick, [pid, n, why, kind]; Net hands them out

func init_game(seed_val: int = 1337, run_mode := "ENDLESS") -> void:
	net_left = -1
	mode = run_mode if MODES.has(run_mode) else "ENDLESS"
	daily_day = ""; daily_ranked = false
	won = false; ember_out.clear()
	curses = {}; nemesis = {}; curse_won = 0; curse_q = []; betrayed = []; hell_wish = 0; void_wish = 0; curse_vote = {}; vote_out = {}
	map_seed = seed_val
	floor_num = 1
	time_s = 0.0
	players.clear()
	gen_floor()

func is_safe_floor(fl: int) -> bool:
	return fl > 0 and fl % 10 == 0

func realm_tier() -> int:
	return 1 + int((floor_num - 1) / 100)

func biome_name() -> String:
	var t := "T%d " % realm_tier() if realm_tier() > 1 else ""
	if is_safe: return t + "Sanctuary"
	return t + str(BIOMES[biome_idx()]["name"])

# Ten floors each: the place changes right after every sanctuary
func biome_idx() -> int:
	if is_void(floor_num): return VOID
	if is_hell(floor_num): return HELL
	return int((floor_num - 1) / 10) % ROTATION

## Past floor 50, any stretch of nine floors between two sanctuaries may be Hell, by luck.
## Comes from the seed of the run, so it is the same for every hero of the party and in saves.
## A Trial only has the stretch 51 to 59; Hard rolls a coin for each of its five.
func is_hell(fl: int) -> bool:
	if fl < HELL_FROM or is_safe_floor(fl): return false
	if mode == "TRIAL" and fl > 59: return false
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 131 + int((fl - 1) / 10) * 7919
	return lr.randf() < Curses.hell_chance(self, float(MODES[mode]["hell"])) and not is_void(fl)

## The Void takes a stretch with its own roll, 1% in every mode from floor 81 (none in the Daily,
## a Trial never gets that deep). When both roll, the Void wins.
func is_void(fl: int) -> bool:
	if fl < VOID_FROM or is_safe_floor(fl) or mode == "DAILY" or mode == "TRIAL": return false
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 263 + int((fl - 1) / 10) * 104723
	return lr.randf() < Curses.void_chance(self, VOID_CHANCE)

## Hell or the Void: the cursed stretches that keep their own monsters and pay the best loot
func cursed_stretch() -> bool:
	return biome_idx() >= HELL

func is_void_end(fl: int) -> bool:
	return is_void(fl) and fl % 10 == 9

## Life, attack and pay of the place against a normal floor
func biome_hp() -> float:
	return VOID_HP if biome_idx() == VOID else (HELL_HP if biome_idx() == HELL else 1.0)

func biome_atk() -> float:
	return VOID_ATK if biome_idx() == VOID else (HELL_ATK if biome_idx() == HELL else 1.0)

## The floor that completes the run, 0 for Endless. A Trial that drew Hell ends on 60, past it.
func goal_floor() -> int:
	var g := int(MODES[mode]["goal"])
	if mode == "TRIAL" and is_hell(51): g = 60
	return g

## What the HUD tells: a Trial keeps its Hell a secret until floor 50
func shown_goal() -> int:
	if mode == "TRIAL" and floor_num < 50: return 50
	return goal_floor()

func _win_run() -> void:
	won = true
	var pay: int = MODE_PAY.get(mode, 0)
	for pid in players.keys():
		var p: Dictionary = players[pid]
		p["alive"] = true; p["hp"] = maxi(1, int(p["hp"]))
		ember_out.append([pid, pay, "%s complete, floors 1 to %d" % [MODES[mode]["name"], floor_num], mode.to_lower()])
		_spawn_float(p["x"], p["y"] - 0.8, "%s COMPLETE!" % str(MODES[mode]["name"]).to_upper(), "crit")
	log_line = "%s complete. Every hero earns %d Soul Ember%s" % [str(MODES[mode]["name"]), pay, "s" if pay > 1 else ""]

## The last floor of a Hell stretch, where the Archdemon waits
## The rules of this floor's mutator (Pandemonium names its two)
func mutator_text() -> String:
	return Muts.text(self)

func is_hell_end(fl: int) -> bool:
	return is_hell(fl) and fl % 10 == 9

func is_boss_floor(fl: int) -> bool:
	if is_void(fl): return true # every floor of the Void has its lords, x5 and x9 the most
	return fl % 10 in [5, 9] # x5 and x9, right before the sanctuary. Hell ends on x9

func liquid() -> String:
	var l := str(BIOMES[biome_idx()]["liquid"])
	return l if l != "" else "LAVA"

# Dark floors: short sight, braziers "b" to light on the way (a lit one is "B"). Lit floors:
# the rooms are seen whole. Comes from the seed, so saves and clients agree without sending it.
func _pick_dark() -> bool:
	if is_void(floor_num) and not is_safe: return true # always pitch black, only the stars of the arena shine
	if Curses.has(self, "gloom") and not is_safe: return true
	if is_safe or floor_num < 3 or is_boss_floor(floor_num) or is_hell(floor_num): return false
	if mutator == "Darkness" or floor_num == 3: return true
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 43 + floor_num * 32452843
	return lr.randf() < float(BIOMES[biome_idx()]["dark"])

func sight(p: Dictionary) -> int:
	var v := int(p["vis"])
	if mutator == "Darkness": return Curses.sight(self, maxi(2, v - 2))
	return Curses.sight(self, maxi(3, v - 2) if dark else mini(LIT_MAX, v + 5))

func weapon_type(p: Dictionary) -> String:
	var wt := str(p["gear"]["weapon"].get("wt", ""))
	if WEAPONS.has(wt): return wt
	return CLASS_WEAPONS.get(p.get("cls", "Warrior"), ["Sword"])[0]

func gear_mod(p: Dictionary, key: String) -> float:
	var total := ev(p, key) if key in ["gold", "xp", "spd"] else 0.0 # Eternal Talents add to these three
	for sk in Items.SLOTS:
		var it: Dictionary = p["gear"].get(sk, {})
		var mods = it.get("mods", {})
		if typeof(mods) == TYPE_DICTIONARY:
			total += float(mods.get(key, 0))
		if it.has("so"): total += Gems.item_bonus(it, key)
	total += Sets.mod(p, key, Items.SLOTS)
	if Curses.gear_mult(self) < 1.0: # Ruin halves the gear, not the Eternal Talents
		var et := ev(p, key) if key in ["gold", "xp", "spd"] else 0.0
		total = et + (total - et) * Curses.gear_mult(self)
	return total

## A bonus of the Eternal Talents (eternal.gd) this hero carries from run to run, 0 without it
func ev(p: Dictionary, key: String) -> float:
	var e = p.get("et", null)
	return float(e.get(key, 0.0)) if e is Dictionary else 0.0

## Gives a hero its Eternal Talents. The flat ones change the stats by the difference with what it had,
## so a loaded save takes the tree as it is now. A fresh run also gets the starting potions.
func set_eternal(p: Dictionary, fx: Dictionary, fresh: bool) -> void:
	var old: Dictionary = p.get("et", {}) if p.get("et", {}) is Dictionary else {}
	var dv := func(k: String) -> float: return float(fx.get(k, 0.0)) - float(old.get(k, 0.0))
	var life := int(dv.call("hp")) + int(dv.call("hplv") * int(p.get("lv", 1)))
	p["max_hp"] = maxi(1, int(p["max_hp"]) + life); p["hp"] = clampi(int(p["hp"]) + maxi(0, life), 1, int(p["max_hp"]))
	p["def"] = int(p["def"]) + int(dv.call("def"))
	p["crit"] = float(p["crit"]) + dv.call("crit") / 100.0
	p["ls"] = float(p["ls"]) + dv.call("ls") / 100.0
	p["vis"] = int(p["vis"]) + int(dv.call("vis"))
	if fresh: p["pot"] = int(p["pot"]) + int(fx.get("pot", 0))
	p["et"] = fx.duplicate()

# Sum of the strength of the gear whose kind does this (items.gd STAT, weapons are "atk")
func gear_stat(p: Dictionary, stat: String) -> int:
	var total := 0
	for sk in Items.SLOTS:
		var it: Dictionary = p["gear"].get(sk, {})
		if it.is_empty(): continue
		var k := Items.kind_of(it)
		if (sk == "weapon" and stat == "atk") or str(Items.STAT.get(k, "")) == stat: total += int(it.get("v", 0))
	return int(total * Curses.gear_mult(self))

# Power of the worn piece of a kind, 0 when it has none
func gpow(p: Dictionary, kind: String) -> int:
	return int(Items.item_power(p["gear"].get(Items.slot_of(kind), {}), kind) * Curses.gear_mult(self))

## Strength of an aspect (aspects.gd) on the worn pieces, 0 without it
func asp(p: Dictionary, key: String) -> int:
	var total := 0
	var g = p.get("gear", null)
	if not g is Dictionary: return 0
	for sk in Items.SLOTS:
		var it: Dictionary = g.get(sk, {})
		if str(it.get("asp", "")) == key: total += Aspects.value(key, Items.tier_of(it))
	if key in Sets.aspects(p, Items.SLOTS): total += Aspects.value(key, Sets.ASPECT_TIER) # 4 pieces of a set
	return total

var _minion_src := false ## the hit being dealt comes from a minion or totem (aspect Warlord)
var _asp_t := 0.0
const STATUS_KEYS := ["stun_t", "slow_t", "burn_t", "psn_t"]

## Extra damage of the aspects and pylons, added to the multiplier of a hit
func _asp_dmg(p: Dictionary, e: Dictionary) -> float:
	var m := 0.0
	if _minion_src: m += asp(p, "warlord") / 100.0
	m += asp(p, "glass") / 100.0
	if float(p["hp"]) < float(p["max_hp"]) * 0.5: m += asp(p, "berserk") / 100.0
	if float(p.get("mom_t", 0.0)) > 0.0: m += int(p.get("mom", 0)) * asp(p, "momentum") / 100.0
	if float(p.get("elx_t", 0.0)) > 0.0: m += asp(p, "elixir") / 100.0
	if e["k"] == "B": m += asp(p, "kingslayer") / 100.0
	var pr := asp(p, "predator")
	if pr > 0:
		for k in STATUS_KEYS:
			if float(e.get(k, 0.0)) > 0.0: m += pr / 100.0; break
	return m + Pylons.dmg_bonus(p)

## Lightning, sparks, stars and the culling edge, after a hit landed. These hits never chain into more.
func _asp_procs(p: Dictionary, e: Dictionary, dmg: int, is_crit: bool) -> void:
	var cull := asp(p, "cull")
	if cull > 0 and e["k"] != "B" and int(e["hp"]) > 0 and float(e["hp"]) < float(e["max_hp"]) * cull / 100.0:
		e["hp"] = 0; _spawn_float(e["x"], e["y"] - 0.5, "CULLED", "crit")
	var st := asp(p, "storm")
	if st > 0 and rng.randi() % 100 < st:
		var o := _near_foe(e, 4.0)
		if not o.is_empty():
			o["hp"] -= dmg * 2; o["flash"] = 0.14
			slashes.append({"x": o["x"], "y": o["y"], "t": 0.3, "crit": true, "rad": 0.6, "bx": e["x"], "by": e["y"]})
			_spawn_float(o["x"], o["y"], "ZAP -%d" % (dmg * 2), "crit")
	var arc := asp(p, "arc")
	if arc > 0 and is_crit:
		var left := arc
		for o in enemies:
			if left <= 0: break
			if o["id"] == e["id"] or int(o["hp"]) <= 0 or Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() > 3.0: continue
			left -= 1
			o["hp"] -= maxi(1, dmg / 2); o["flash"] = 0.14
			slashes.append({"x": o["x"], "y": o["y"], "t": 0.25, "crit": true, "rad": 0.5, "bx": e["x"], "by": e["y"]})
	var sf := asp(p, "starfall")
	if sf > 0:
		p["sfn"] = int(p.get("sfn", 0)) + 1
		if int(p["sfn"]) >= Aspects.STAR_EVERY:
			p["sfn"] = 0
			var hurt := maxi(1, int(p["atk"]) * sf / 100)
			for o in enemies:
				if int(o["hp"]) > 0 and Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() <= 2.2:
					o["hp"] -= hurt; o["flash"] = 0.14
			slashes.append({"x": e["x"], "y": e["y"], "t": 0.4, "crit": true, "rad": 2.2})
			_spawn_float(e["x"], e["y"] - 0.7, "STARFALL -%d" % hurt, "gold")

## The closest living foe to another one, within dist
func _near_foe(e: Dictionary, dist: float) -> Dictionary:
	var best: Dictionary = {}; var bd := dist
	for o in enemies:
		if o["id"] == e["id"] or int(o["hp"]) <= 0: continue
		var d := Vector2(o["x"] - e["x"], o["y"] - e["y"]).length()
		if d < bd and has_los(e["x"], e["y"], o["x"], o["y"]): bd = d; best = o
	return best

## What the aspects of the killer do when a foe falls
func _asp_on_kill(p: Dictionary, e: Dictionary, gold: int) -> void:
	if asp(p, "momentum") > 0:
		p["mom"] = mini(Aspects.MOMENTUM_MAX, int(p.get("mom", 0)) + 1); p["mom_t"] = Aspects.MOMENTUM_T
	var bb := asp(p, "bloodbath")
	if bb > 0 and p["alive"]: p["hp"] = mini(int(p["max_hp"]), int(p["hp"]) + maxi(1, int(int(p["max_hp"]) * bb / 100.0 * deep_heal())))
	var sy := asp(p, "siphon")
	if sy > 0: p["mp"] = minf(100.0 if uses_fury(p) else float(p["max_mp"]), float(p["mp"]) + (100.0 if uses_fury(p) else float(p["max_mp"])) * sy / 100.0)
	if asp(p, "swift") > 0 and rng.randi() % 100 < asp(p, "swift"): p["dash_cd"] = 0.0
	if asp(p, "midas") > 0 and rng.randi() % 100 < asp(p, "midas"):
		Loot.drop(self, _pid_of(p), Vector2(e["x"], e["y"]) + Vector2(0.4, 0.2), {"k": "$", "v": maxi(1, gold * 3)})
	var ch := asp(p, "chain")
	if ch > 0 and not e.get("chn", false):
		var hurt := maxi(1, int(e["max_hp"]) * ch / 100)
		if e["k"] == "B": hurt = mini(hurt, int(p["atk"]) * 6)
		for o in enemies:
			if o["id"] == e["id"] or int(o["hp"]) <= 0 or Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() > 2.0: continue
			var h := hurt if o["k"] != "B" else mini(hurt, int(o["max_hp"]) / 20) # bosses only feel a scratch
			o["hp"] -= h; o["flash"] = 0.14; o["chn"] = true
			_spawn_float(o["x"], o["y"], "-%d" % h, "crit", int(o["id"]))
		slashes.append({"x": e["x"], "y": e["y"], "t": 0.35, "crit": true, "rad": 2.0})

## A blow on a hero after its defense: barriers, stone, glass, friends' guardians, frost and thorns
func _asp_taken(p: Dictionary, dmg: int) -> int:
	var bw := asp(p, "bulwark")
	if bw > 0 and time_s - float(p.get("hit_at", -99.0)) >= Aspects.BULWARK_WAIT:
		var cap := maxi(1, int(int(p["max_hp"]) * bw / 100.0))
		var soak := mini(dmg, cap)
		dmg -= soak
		_spawn_float(p["x"], p["y"] - 0.5, "BARRIER", "ok")
	p["hit_at"] = time_s
	var m := 1.0 - asp(p, "stone") / 100.0 + asp(p, "glass") / 300.0 - Pylons.guard(p) + Pacts.hurt_mult(self)
	var gd := 0
	for q in players.values():
		if q != p and q["alive"] and Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() <= 5.0: gd = maxi(gd, asp(q, "guardian"))
	m -= gd / 100.0
	if dmg > 0: dmg = maxi(1, int(round(dmg * maxf(0.2, m))))
	var fr := asp(p, "frost")
	if fr > 0 and rng.randi() % 100 < fr:
		for e in enemies:
			if Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() < 1.6: Spells._stun(e, 1.2, true)
	var tc := asp(p, "thorncoat")
	if tc > 0 and dmg > 0:
		var best: Dictionary = {}; var bd := 2.5
		for e in enemies:
			var d := Vector2(e["x"] - p["x"], e["y"] - p["y"]).length()
			if d < bd: bd = d; best = e
		if not best.is_empty():
			var back := maxi(1, dmg * tc / 100)
			best["hp"] -= back; best["flash"] = 0.14
			_spawn_float(best["x"], best["y"], "-%d THORN" % back, "dmg", int(best.get("id", -1)))
	return dmg

## Echo: some casts cost nothing
func echo_refund(p: Dictionary, cost: float) -> void:
	var e := 100 if Pylons.free_cast(p) else asp(p, "echo")
	if e > 0 and cost > 0.0 and rng.randi() % 100 < e:
		p["mp"] = float(p["mp"]) + cost
		if e < 100: _spawn_float(p["x"], p["y"] - 0.9, "ECHO", "gold")

## Timers of the aspects, and the burning aura once a second
func _tick_aspects(dt: float) -> void:
	_asp_t += dt
	var sec := _asp_t >= 1.0
	if sec: _asp_t = 0.0
	for p in players.values():
		if float(p.get("mom_t", 0.0)) > 0.0:
			p["mom_t"] = float(p["mom_t"]) - dt
			if p["mom_t"] <= 0.0: p["mom"] = 0
		if float(p.get("elx_t", 0.0)) > 0.0: p["elx_t"] = maxf(0.0, float(p["elx_t"]) - dt)
		if not sec or not p["alive"] or is_safe: continue
		var em := asp(p, "ember")
		if em <= 0: continue
		var hurt := maxi(1, int(p["atk"]) * em / 100)
		for e in enemies:
			if int(e["hp"]) > 0 and Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() <= 2.0:
				e["hp"] -= hurt; e["burn_t"] = maxf(float(e.get("burn_t", 0.0)), 1.2)
				_spawn_float(e["x"], e["y"], "-%d" % hurt, "crit", int(e["id"]))

## Name of a piece from its kind, rarity and aspect
func title_item(it: Dictionary) -> void:
	var kind := Items.kind_of(it)
	if not Items.NAMES.has(kind): return
	var base := str(Items.NAMES[kind][Items.tier_of(it)])
	var a := str(it.get("asp", ""))
	var st := str(it.get("set", ""))
	it["name"] = (Aspects.prefix(a) + " " if Aspects.valid(a) else "") + (Sets.part(st) + " " if Sets.valid(st) else "") + base

# ---------- Ability ranks: 0 is the skill (E), 1 to 5 the spells, 6 the ultimate (F) ----------
# Every level gives a point, also the levels a hero already had, so nothing has to be saved but the ranks.
const AB_N := 7
const AB_MAX := 9 ## upgrades, so ranks go from 1 to 10
func ab_up(p: Dictionary, i: int) -> int:
	var a = p.get("ab", null)
	return clampi(int(a[i]), 0, AB_MAX) if a is Array and i >= 0 and i < a.size() else 0

func ab_cost(up: int) -> int: # points from this rank to the next one
	return 1 if up < 4 else 2

func ab_points(p: Dictionary) -> int:
	var n := int(p.get("lv", 1)) - 1
	for i in AB_N:
		for k in ab_up(p, i): n -= ab_cost(k)
	return n

func ab_known(p: Dictionary, i: int) -> bool:
	return i == 0 or i == 6 or Spells.known(p, i - 1)

func ab_can(p: Dictionary, i: int) -> bool:
	return i >= 0 and i < AB_N and ab_known(p, i) and ab_up(p, i) < AB_MAX and ab_points(p) >= ab_cost(ab_up(p, i))

func upgrade_ability(pid: String, i: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	if not ab_can(p, i): return false
	var a: Array = []
	for k in AB_N: a.append(ab_up(p, k))
	a[i] += 1
	p["ab"] = a
	_spawn_float(p["x"], p["y"] - 0.6, "%s RANK %d!" % [ab_name(p, i).to_upper(), a[i] + 1], "gold")
	if int(a[i]) in AUG_AT: _spawn_float(p["x"], p["y"] - 1.1, "EMPOWER READY!", "crit")
	pass
	return true

func ab_name(p: Dictionary, i: int) -> String:
	var cls := str(p["cls"])
	if i == 0: return str(CLASSES[cls]["skill"]) if CLASSES.has(cls) else "Skill"
	return str(ULTS.get(cls, "Ultimate")) if i == 6 else str(Spells.of(cls)[i - 1][0])

static func ab_pow_of(up: int) -> float: return 1.0 + 0.12 * up ## damage and healing (rank 10 = +108%)
static func ab_area_of(up: int) -> float: return 1.0 + 0.05 * up ## rank 10 = +45%
static func ab_time_of(up: int) -> float: return 1.0 + 0.06 * up
static func ab_wait_of(up: int) -> float: return 1.0 - 0.035 * up ## rank 10 = 31.5% less wait
static func ab_cost_of(up: int) -> float: return 1.0 - 0.03 * up ## rank 10 = 27% less mana or fury
static func ab_more_of(up: int) -> int: return int(up >= 4) + int(up >= AB_MAX) ## more minions

# ---------- Empowers (5.24.0): ranks 4, 7 and 10 of every ability each let the hero pick one ----------
# Picked during the run, kept with the hero, and the same one may be picked again (they stack).
const AUG_AT := [3, 6, 9] ## upgrades that open a pick (ranks 4, 7 and 10)
const AUG_KEYS := ["fierce", "wide", "long", "quick", "cheap"]
const AUGS := {
	"fierce": ["Fierce", "+30% damage and healing, minions hit harder and live longer"],
	"wide": ["Wide", "+30% area"],
	"long": ["Lasting", "+40% time: fire, clouds, rains, buffs and timed summons last longer"],
	"quick": ["Quick", "25% less wait. On the ultimate: it charges 30% faster"],
	"cheap": ["Thrifty", "35% less mana or fury"],
}
const AUG_COL := Color(0.78, 0.55, 1.0)
func augs_of(p: Dictionary, i: int) -> Array:
	var a = p.get("aug", null)
	if not a is Array or i < 0 or i >= a.size() or not a[i] is Array: return []
	return a[i]
func aug_n(p: Dictionary, i: int, key: String) -> int:
	return augs_of(p, i).count(key)
## Which Empowers the ability may take (the ultimate costs nothing, so no Thrifty)
func aug_choices(i: int) -> Array:
	return AUG_KEYS.slice(0, 4) if i == 6 else AUG_KEYS
func aug_pending(p: Dictionary, i: int) -> int:
	var up := ab_up(p, i); var n := 0
	for k in AUG_AT: n += int(up >= k)
	return maxi(0, n - augs_of(p, i).size())
func aug_any(p: Dictionary) -> bool:
	for i in AB_N:
		if ab_known(p, i) and aug_pending(p, i) > 0: return true
	return false
## code = ability index * 10 + choice index
func pick_aug(pid: String, code: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	var i := code / 10; var c := code % 10
	if i < 0 or i >= AB_N or not ab_known(p, i) or aug_pending(p, i) <= 0: return false
	var ch := aug_choices(i)
	if c < 0 or c >= ch.size(): return false
	var a: Array = []
	var old = p.get("aug", [])
	for k in AB_N: a.append((old[k] as Array).duplicate() if old is Array and k < old.size() and old[k] is Array else [])
	a[i].append(ch[c])
	p["aug"] = a
	_spawn_float(p["x"], p["y"] - 0.6, "%s: %s!" % [ab_name(p, i).to_upper(), str(AUGS[ch[c]][0]).to_upper()], "gold")
	return true
## Rank and Empowers together, for ability i
func ab_m(p: Dictionary, i: int) -> float: return ab_pow_of(ab_up(p, i)) * (1.0 + 0.3 * aug_n(p, i, "fierce"))
func ab_a(p: Dictionary, i: int) -> float: return ab_area_of(ab_up(p, i)) * (1.0 + 0.3 * aug_n(p, i, "wide")) * Attrs.mult(p, "size")
func ab_t(p: Dictionary, i: int) -> float: return ab_time_of(ab_up(p, i)) * (1.0 + 0.4 * aug_n(p, i, "long"))
func ab_w(p: Dictionary, i: int) -> float: return ab_wait_of(ab_up(p, i)) * pow(0.75, aug_n(p, i, "quick"))
func ab_c(p: Dictionary, i: int) -> float: return ab_cost_of(ab_up(p, i)) * pow(0.65, aug_n(p, i, "cheap"))
## The wait of the class skill (E)
func skill_wait(p: Dictionary) -> float:
	return 2.8 * ab_w(p, 0) * (1.0 - gpow(p, "Tome") / 100.0) * (1.0 - ev(p, "cdr") / 100.0)

## Healers and supports (Cleric, Shaman): every rank spreads their healing much wider and makes it
## stronger than the plain ranks do, and their off hand (Holy Relic, Spirit Rune) adds more the rarer it is
const HEAL_AREA_RANK := 0.08 ## radius per rank (rank 10 = +72%)
const HEAL_POW_RANK := 0.05  ## healing per rank, on top of ab_pow_of
const HEAL_ITEM_AREA := 0.05 ## radius per rarity tier of the off hand (Void = +35%)
const HEAL_ITEM_POW := 0.06  ## healing per rarity tier of the off hand (Void = +42%)
func is_support(p: Dictionary) -> bool:
	return str(ROLES.get(p["cls"], "")) in ["HEALER", "SUPPORT"]
func heal_tier(p: Dictionary) -> int:
	if not is_support(p): return 0
	var it: Dictionary = p.get("gear", {}).get("off", {})
	return Items.tier_of(it) if not it.is_empty() else 0
func heal_area(p: Dictionary, up: int) -> float:
	if not is_support(p): return ab_area_of(up)
	return 1.0 + HEAL_AREA_RANK * up + HEAL_ITEM_AREA * heal_tier(p)
func heal_pow(p: Dictionary, up: int) -> float:
	if not is_support(p): return ab_pow_of(up)
	return ab_pow_of(up) * (1.0 + HEAL_POW_RANK * up) * (1.0 + HEAL_ITEM_POW * heal_tier(p))

## Tanks (Warrior, Paladin): a taunt pulls every enemy around onto them for a few seconds.
## The reach grows with the rank and with the rarity of the shield; the lords of the Void listen for half as long
const TAUNT_R := 5.0       ## tiles at rank 1
const TAUNT_R_RANK := 0.6  ## more tiles per rank
const TAUNT_R_SHIELD := 0.5 ## more tiles per rarity tier of the shield
func taunt_reach(p: Dictionary, up: int) -> float:
	var sh: Dictionary = p.get("gear", {}).get("off", {})
	return TAUNT_R + TAUNT_R_RANK * up + (TAUNT_R_SHIELD * Items.tier_of(sh) if not sh.is_empty() else 0.0)
func taunt_area(pid: String, up: int, dur: float) -> int:
	var p: Dictionary = players[pid]
	var r := taunt_reach(p, up); var n := 0
	p["taunt_t"] = maxf(float(p.get("taunt_t", 0.0)), dur)
	for e in enemies:
		if Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() > r or str(e.get("ai", "")) == "flee": continue
		var lord: bool = e["k"] == "B" and int(e.get("bk", 0)) >= VOID_WARDEN
		e["zz"] = false; e["state"] = "CHASE"; e["mem_t"] = 0.0
		e["tnt"] = pid; e["tnt_t"] = dur * (0.5 if lord else 1.0)
		e["hunt"] = pid; e["hunt_t"] = maxf(float(e.get("hunt_t", 0.0)), HUNT_T)
		n += 1
	slashes.append({"x": p["x"], "y": p["y"], "t": 0.5, "crit": false, "rad": r, "taunt": true})
	_spawn_float(p["x"], p["y"] - 0.6, "TAUNT! x%d" % n if n > 0 else "TAUNT!", "gold")
	return n

func item_score(it: Dictionary) -> float:
	var sc := float(it.get("v", 0))
	var mods = it.get("mods", {})
	if typeof(mods) == TYPE_DICTIONARY:
		for k in mods.keys(): sc += float(mods[k]) * 0.25
	return sc

func req_level_for_next() -> int:
	return 1 if is_safe else max(1, 1 + int(floor_num * 0.85))

func xp_for_next(lv: int) -> int:
	# Long-term exponential curve (hundreds/thousands of hours to max)
	return int(25.0 * pow(float(lv), 1.85))

func stairs_unlocked() -> bool:
	# Never softlock: clearing all enemies on the floor ALWAYS unlocks the stairs!
	if net_left >= 0: return net_open
	if won or (goal_floor() > 0 and floor_num >= goal_floor()): return false # the run ends here
	if is_safe: return true
	if trial_active() or runes_left() > 0: return false
	return enemies.is_empty() or (floor_kills >= need_kills and not boss_alive())

func shop_cost(pid: String, slot: int) -> int:
	if not players.has(pid): return 999
	var p: Dictionary = players[pid]
	var off := 1.0 - ev(p, "shop") / 100.0 # Haggler, Golden Touch
	match slot:
		1: return int(ceil((15 + int(p["u_atk"]) * 12) * off)) # +2 ATK
		2: return int(ceil((15 + int(p["u_hp"]) * 12) * off))  # +6 MAX HP
		3: return int(ceil((20 + int(p["u_def"]) * 15) * off)) # +1 DEF
		4: return 999999 if spd_full(p) and int(p["vis"]) >= 9 else int(ceil((30 + int(p["u_spd"]) * 30) * off)) # +0.1 SPD & +1 VISION
		5: return int(ceil((10 + floor_num) * off))            # +1 Potion
		6: return 999999 if bag_cap(p) >= BAG_MAX else int(ceil(600.0 * pow((bag_cap(p) - BAG_START) / BAG_STEP + 1.0, 1.7) * off)) # +5 bag slots, dear
	return 999

## The old talent branches 1 to 4 (the AI command TALENT n) now put a point in a sub skill
func spend_talent(pid: String, branch: int) -> bool:
	return spend_attr(pid, str(Attrs.OLD_BRANCH.get(branch, "")))

## 6.4.0 a point (or more, by rank) in a sub skill of the attributes
func spend_attr(pid: String, sub: String) -> bool:
	if not players.has(pid): return false
	return Attrs.spend(self, players[pid], sub)

## How much a critical blow multiplies: Eternal Talents and Precision
func crit_mult(p: Dictionary) -> float:
	return 1.75 + (ev(p, "critd") + Attrs.val(p, "critd")) / 100.0

func buy_upgrade(pid: String, slot: int) -> bool:
	if not is_safe or not players.has(pid): return false
	var p: Dictionary = players[pid]
	if not p["alive"]: return false
	var cost := shop_cost(pid, slot)
	if p["gold"] < cost:
		log_line = "Not enough gold, %dG needed" % cost
		return false
	p["gold"] -= cost
	match slot:
		1: p["u_atk"] += 1; p["atk"] += 2; _spawn_float(p["x"], p["y"], "+2 ATK", "ok"); pass
		2: p["u_hp"] += 1; p["max_hp"] += 6; p["hp"] = p["max_hp"]; _spawn_float(p["x"], p["y"], "+6 HP", "ok"); pass
		3: p["u_def"] += 1; p["def"] += 1; _spawn_float(p["x"], p["y"], "+1 DEF", "ok"); pass
		4:
			if spd_full(p) and int(p["vis"]) >= 9: p["gold"] += cost; log_line = "Boots and torch are at their limit"; return false
			p["u_spd"] += 1; p["spd"] = minf(spd_cap(p), float(p["spd"]) + 0.1); p["vis"] = min(9, int(p["vis"]) + 1)
			_spawn_float(p["x"], p["y"], "+VIS" if spd_full(p) else "+SPD +VIS", "ok"); pass
		5: p["pot"] += 1; _spawn_float(p["x"], p["y"], "+1 POT", "ok"); pass
		6:
			if bag_cap(p) >= BAG_MAX: p["gold"] += cost; log_line = "The bag is at its largest"; return false
			p["bag"] = bag_cap(p) + BAG_STEP; _spawn_float(p["x"], p["y"], "BAG %d SLOTS" % p["bag"], "ok"); pass
		7: return ascend_player(pid)
		_: return false
	return true

func ascend_player(pid: String) -> bool:
	if not is_safe or floor_num < 100 or not players.has(pid) or mode != "ENDLESS":
		return false
	var p: Dictionary = players[pid]
	p["asc"] = int(p.get("asc", 0)) + 1
	p["atk"] += 5; p["def"] += 3; p["max_hp"] += 20; p["hp"] = p["max_hp"]
	floor_num = 1
	gen_floor()
	log_line = "%s ascended to tier %d. XP and gold +15%% for good" % [p["name"], p["asc"]]
	return true

# Endless growth: floor 1 is a handful of rooms and every floor is a little larger than the last
## The dedicated arena of a Void floor: huge, and even bigger on x5 and x9
func void_arena(fl: int) -> Vector2i:
	return Vector2i(40, 30) if fl % 10 in [5, 9] else Vector2i(30, 22)

func floor_size(fl: int) -> Vector2i:
	if is_safe_floor(fl): return Vector2i(24 + Market.width(self, fl), 14)
	# The first 50 floors stay small and packed, so a new hero reaches the stairs fast
	if fl <= SMALL_FLOORS: return _small_size(fl)
	var g := pow(clampf(fl, 1.0, 100.0), 0.75)
	if fl > 100: g += 1.1 * (sqrt(fl - 95.0) - sqrt(5.0)) # slower and slower, but it never stops
	var big := Vector2i(mini(320, 27 + int(g * 3.1)), mini(220, 20 + int(g * 2.1)))
	if fl >= 100: return big
	# Floors 51 to 99 grow from the small size into the big one, a little every floor
	var t := float(fl - SMALL_FLOORS) / float(100 - SMALL_FLOORS)
	var sm := _small_size(SMALL_FLOORS)
	return Vector2i(roundi(lerpf(sm.x, big.x, t)), roundi(lerpf(sm.y, big.y, t)))

const SMALL_FLOORS := 50 ## up to here the maps are small and full of monsters
const EASY_FLOORS := 20  ## up to here the monsters are weak: new players are still learning
func _small_size(fl: int) -> Vector2i:
	return Vector2i(22 + roundi(fl * 0.4), 16 + roundi(fl * 0.28))

# About how many rooms fit a floor
func room_count(fl: int) -> int:
	var sz := floor_size(fl)
	return maxi(4, roundi(2.0 + sz.x * sz.y / 190.0))

# Enemies per room: the small first floors are packed, the bonus fades from floor 50 to 100
func room_enemies(fl: int) -> float:
	var base := 1.0 + 1.3 * (1.0 - exp(-float(fl - 1) / 30.0))
	var packed := 2.5 + minf(fl, SMALL_FLOORS) * 0.08
	return base + packed * clampf(float(100 - fl) / float(100 - SMALL_FLOORS), 0.0, 1.0)

## Early monsters are many but weak: 0 at floor 1, 1 from floor EASY_FLOORS on
func early01(fl: int) -> float:
	return clampf(float(fl - 1) / float(EASY_FLOORS), 0.0, 1.0)

## Gear and gold of the first floors: less, so not everything comes at once (1 from floor 40 on)
func early_loot(fl: int) -> float:
	return clampf(0.35 + float(fl - 1) / 60.0, 0.35, 1.0)

# Share of the floor that must die before the stairs open. Huge floors ask for less than everything.
func kill_quota(fl: int) -> float:
	if is_void(fl): return 0.45 # the Void is three times as crowded
	return clampf(1.0 - float(fl - 20) * 0.005, 0.55, 1.0)

func enemies_left() -> int:
	if net_left >= 0: return net_left
	return clampi(need_kills - floor_kills, 0, enemies.size())

func boss_alive() -> bool:
	for e in enemies:
		if e["k"] == "B": return true
	return false

func _count_kill(e: Dictionary) -> void:
	if int(e.get("hp", 0)) <= 0:
		Elites.on_death(self, e); Curses.on_death(self, e); Bounties.on_kill(self, e); Nemesis.on_kill(self, e)
	if not e.get("minion", false): floor_kills += 1
	if floor_kills == need_kills and not enemies.is_empty() and not boss_alive():
		log_line = "Light %d runes to open the stairs" % runes_left() if runes_left() > 0 else "The stairs are open"

func gen_floor() -> void:
	curse_q.clear()
	is_safe = is_safe_floor(floor_num)
	mkt_w = Market.width(self, floor_num)
	var fsz := floor_size(floor_num)
	# The Void: every floor ends in a dedicated arena of its own, built east of the rooms
	var arena := void_arena(floor_num) if is_void(floor_num) and not is_safe_floor(floor_num) else Vector2i.ZERO
	w = fsz.x + (arena.x + 5 if arena.x > 0 else 0); h = maxi(fsz.y, arena.y + 6)
	var room_w := w - (arena.x + 5 if arena.x > 0 else 0)
	map_rev += 1; tile_log.clear(); _log_tiles = false; _vis_key = ""
	_mask_ok = false; _flows.clear()
	need_kills = 999999; floor_kills = 0
	rng.seed = map_seed + floor_num * 997
	grid.clear()
	for _y in h:
		grid.append("#".repeat(w))
	explored = PackedByteArray()
	explored.resize(w * h)
	visible_map = PackedByteArray()
	visible_map.resize(w * h)
	enemies.clear()
	Loot.floor_ends(self)
	items.clear(); _gold_at.clear()
	event = {}; pact = {}; bounty = {}; gambles = {}
	pings.clear()
	projectiles.clear()
	slashes.clear()
	# What walks with a hero comes along: minions, holy circles, bladestorms
	totems = totems.filter(func(t): return t.get("kind", "") in ["skel", "holy", "storm"] and players.has(t["pid"]) and (players[t["pid"]]["alive"] or t.get("merc", false)))
	Mercs.expire(self)
	zones.clear()
	floats.clear()
	trial = {}
	runes.clear()
	portals.clear()
	reaper = {}
	void_t = VOID_PULSE
	clear_awarded = is_safe
	mutator = ""
	layout = ""
	dark = false
	if mode == "DAILY" and not is_safe:
		mutator = DAILY_MUTATORS[rng.randi() % DAILY_MUTATORS.size()]
	elif not is_safe and floor_num >= 4 and not is_boss_floor(floor_num) and rng.randf() < clampf(0.3 + (floor_num - 100) * 0.003, 0.3, 0.6):
		var mk: Array = MUTATORS.keys()
		if floor_num < 100: mk = mk.filter(func(m): return not m in DEEP_MUTATORS)
		if floor_num < Muts.FROM: mk = mk.filter(func(m): return not Muts.is_deadly(m))
		mutator = str(mk[rng.randi() % mk.size()])
	Muts.roll(self)

	var spawn_c := Vector2i(3, int(h / 2))
	var st := Vector2i(w - 3, int(h / 2))

	if is_safe:
		mkt_w = Market.width(self, floor_num)
		_carve_room(Rect2i(2 + mkt_w, 2, w - 4 - mkt_w, h - 4))
		_set_tile(sanct_cx(), int(h / 2), "M")
		Market.build(self)
		_set_tile(st.x, st.y, ">")
		stairs = Vector2(st.x + 0.5, st.y + 0.5)
		explored.fill(1)
		visible_map.fill(1)
		for pid in players.keys():
			players[pid]["hp"] = players[pid]["max_hp"]
			_refill(players[pid])
			players[pid]["alive"] = true
		log_line = "Sanctuary. Life and mana restored"
		Curses.place(self)
		Gamble.place(self)
		Mercs.place(self)
		Loot.place_perch(self)
	else:
		var rooms: Array[Rect2i] = []
		var max_rooms := room_count(floor_num)
		var hall := clampf(float(floor_num - 8) * 0.015, 0.0, 0.3) # chance of a large hall
		for _i in max_rooms * 8:
			var rw := rng.randi_range(5, 15 if rng.randf() < hall else mini(11, 8 + int(floor_num / 5)))
			var rh := rng.randi_range(4, 11 if rng.randf() < hall else mini(8, 6 + int(floor_num / 8)))
			var rx := rng.randi_range(1, room_w - rw - 2)
			var ry := rng.randi_range(1, h - rh - 2)
			var r := Rect2i(rx, ry, rw, rh)
			var ok := true
			for o in rooms:
				if r.grow(1).intersects(o): ok = false; break
			if ok:
				_carve_room(r)
				if rooms.size() > 0:
					_carve_corridor(_nearest_room(rooms, r).get_center(), r.get_center())
				rooms.append(r)
			if rooms.size() >= max_rooms: break
		if rooms.is_empty():
			var fb := Rect2i(2, 2, w - 4, h - 4)
			_carve_room(fb); rooms.append(fb)

		var lord_floor := is_boss_floor(floor_num)
		if rooms.size() > 2:
			# The stairs go to the room farthest from the start
			var far := 1
			for i in range(1, rooms.size()):
				if rooms[i].get_center().distance_squared_to(rooms[0].get_center()) > rooms[far].get_center().distance_squared_to(rooms[0].get_center()): far = i
			var fr := rooms[far]; rooms.remove_at(far); rooms.append(fr)
		# The Void: the dedicated arena past the farthest room becomes the last room (lords and stairs)
		if arena.x > 0:
			var ay := clampi(rooms[-1].get_center().y - arena.y / 2, 2, h - arena.y - 2)
			var ar := Rect2i(w - arena.x - 2, ay, arena.x, arena.y)
			_carve_room(ar)
			_carve_corridor(rooms[-1].get_center(), ar.get_center())
			rooms.append(ar)
		# Boss arena: the last room is grown into a bigger hall
		elif lord_floor and rooms.size() > 1:
			var big := rooms[-1].grow(2).intersection(Rect2i(1, 1, w - 2, h - 2))
			_carve_room(big)
			rooms[-1] = big
		# Extra loop corridors so the map is not a single line
		for _l in rooms.size() / 3:
			var a := rooms[rng.randi() % rooms.size()]
			var b := rooms[rng.randi() % rooms.size()]
			if a.get_center().distance_to(b.get_center()) > 40.0: continue
			if a != b: _carve_corridor(a.get_center(), b.get_center())
		_widen()

		spawn_c = rooms[0].get_center()
		st = rooms[-1].get_center()
		stairs = Vector2(st.x + 0.5, st.y + 0.5)
		_set_tile(st.x, st.y, ">")
		dark = _pick_dark()
		layout = _pick_layout()
		if layout == "": _place_doors(rooms)
		else: _carve_layout(rooms)
		# Room shapes: pillars and lava pools (never on room centers, never blocking)
		var pools := str(BIOMES[biome_idx()]["liquid"]) != ""
		for i in range(1, rooms.size()):
			var r := rooms[i]
			var c := r.get_center()
			var roll_s := rng.randf()
			if layout == "" and roll_s < 0.25 and r.size.x >= 5 and r.size.y >= 5 and not (lord_floor and i == rooms.size() - 1):
				for py in range(r.position.y + 1, r.end.y - 1, 2):
					for px in range(r.position.x + 1, r.end.x - 1, 2):
						if Vector2i(px, py).distance_to(c) >= 1.5 and _tile(px, py) == ".":
							_set_tile(px, py, "#")
			elif pools and roll_s < (0.85 if cursed_stretch() else 0.6) and r.size.x >= 4 and r.size.y >= 4:
				var lx := rng.randi_range(r.position.x, r.end.x - 3)
				var ly := rng.randi_range(r.position.y, r.end.y - 2)
				for oy in 2:
					for ox in 3:
						var q := Vector2i(lx + ox, ly + oy)
						if q.distance_to(c) >= 1.5 and _tile(q.x, q.y) == ".":
							_set_tile(q.x, q.y, "=")

		var vd := biome_idx() == VOID
		_void_lords = VoidR.pick_lords(VoidR.boss_count(players.size(), floor_num % 10 in [5, 9]), is_void_end(floor_num), rng) if vd else []
		if vd: # the Void crawls even in the first room, just not on top of the heroes
			for c in int(room_enemies(floor_num) * VOID_CROWD + rooms[0].get_area() / 40):
				var ep := _rand_floor_in(rooms[0])
				if Vector2(ep).distance_to(Vector2(spawn_c)) >= 5.0: _spawn_enemy(ep, false)
		for i in range(1, rooms.size()):
			var r := rooms[i]
			var count := int((room_enemies(floor_num) + rng.randf()) * Curses.horde_mult(self)) + (1 if mutator == "Swarm" else 0) + int(r.get_area() / 60)
			if vd: count = int(count * VOID_CROWD) + 1
			if Curses.has(self, "horde"): count = mini(count, maxi(0, Curses.HORDE_CAP - enemies.size()))
			# Boss floors: one boss, two after floor 100, three after floor 200. The Void: two to four lords
			var lords := (_void_lords.size() if vd else mini(3, 1 + int(floor_num / 100))) if lord_floor and i == rooms.size() - 1 else 0
			if not vd and i == rooms.size() - 1: lords = maxi(lords, Curses.bosses(self)) # the Tyrant: two bosses on every floor
			if vd and lords > 0: count += 10 + 3 * players.size() + int(r.get_area() / 25) # and the arena is full of their servants
			_force_elite = Muts.pack(self)
			for c in maxi(count, lords):
				var ep := _rand_floor_in(r)
				if ep != st or c < lords:
					_spawn_enemy(ep, c < lords)
			if vd and lords > 0:
				for l in _void_lords: # each lord brings two of its own servants
					for _m in 2: _spawn_enemy(_rand_floor_in(r), false, str(BOSS_KINDS[int(l)]["minion"]))
				_place_stars(r)
			if floor_num >= 3 and rng.randf() < 0.035:
				_spawn_treasure_goblin(_rand_floor_in(r))
			if rng.randf() < 0.55:
				var ip := _rand_floor_in(r)
				if ip != st:
					var roll := rng.randf()
					if roll < 0.12:
						items.append({"k": "C", "x": ip.x + 0.5, "y": ip.y + 0.5, "v": 10 + floor_num * 4})
					elif roll < 0.46:
						items.append({"k": "!", "x": ip.x + 0.5, "y": ip.y + 0.5, "v": 8})
					else:
						items.append({"k": "$", "x": ip.x + 0.5, "y": ip.y + 0.5, "v": 4 + floor_num * 3})
			if floor_num >= 2 and rng.randf() < 0.45:
				var tp := _rand_floor_in(r)
				if tp != st and _tile(tp.x, tp.y) == ".":
					_set_tile(tp.x, tp.y, "^")
			if i == 1 and rng.randf() < 0.55:
				var sp := r.get_center()
				if sp != st and _tile(sp.x, sp.y) == ".":
					_set_tile(sp.x, sp.y, "&")
			elif i == 2 and rng.randf() < 0.5:
				var mp_p := r.get_center()
				if mp_p != st and _tile(mp_p.x, mp_p.y) == ".":
					_set_tile(mp_p.x, mp_p.y, "~")
		_place_braziers(rooms)
		_place_secrets(rooms)
		Pylons.place(self, rooms)
		Pacts.place(self, rooms)
		need_kills = ceili(enemies.size() * kill_quota(floor_num) * (0.3 if Curses.has(self, "horde") else 1.0))
		_place_guardians()
		Muts.after_spawn(self)
		_place_runes(rooms)
		# Optional Trial Altar in a middle room (stand on it to start)
		if floor_num >= 3 and not lord_floor and rooms.size() >= 4 and rng.randf() < 0.4:
			var tc := rooms[rng.randi_range(mini(3, rooms.size() - 2), rooms.size() - 2)].get_center()
			if tc != st and tc != spawn_c and _tile(tc.x, tc.y) == "." and not _rune_at(tc):
				trial = {"x": tc.x + 0.5, "y": tc.y + 0.5, "wave": 0, "chg": 0.0}
		_place_portals(rooms)
		_place_mimics()
		Bounties.place(self)
		Nemesis.place(self)
		if runes_left() > 0 and Bounties.kind(self) == "swift": bounty["lim"] = float(bounty["lim"]) + 25.0 * runes_left()
		if floor_num >= REAPER_FLOOR: reaper = {"left": reaper_time(), "on": false, "x": 0.0, "y": 0.0, "cd": 0.0}
		if Muts.has(self, "Doom Clock"): reaper = {"left": Muts.DOOM_T, "on": false, "x": 0.0, "y": 0.0, "cd": 0.0}
		if is_void(floor_num) and (mutator == "" or is_void_end(floor_num) or floor_num % 10 == 1):
			log_line = "Nhal'Zeth the Unmaker waits in the dark" if is_void_end(floor_num) else "The Void. Stay close to the light. It ends on floor %d" % (int(floor_num / 10) * 10 + 9)
		elif is_hell(floor_num) and (mutator == "" or is_hell_end(floor_num) or floor_num % 10 == 1):
			log_line = "Malgoroth the Archdemon rules this floor" if is_hell_end(floor_num) else "Hell. It ends on floor %d" % (int(floor_num / 10) * 10 + 9)
		elif mutator != "":
			log_line = "%s. %s" % [mutator, mutator_text()]
		else:
			log_line = "%s F%d - " % [biome_name(), floor_num] + ("It is dark. Light the braziers" if dark else "Search the rooms") + ", clear enemies & reach LV %d" % req_level_for_next()

	spawn_pt = spawn_c
	var idx := 0
	for pid in players.keys():
		var pos := _find_free_near(spawn_c, idx)
		var p: Dictionary = players[pid]
		p["x"] = pos.x + 0.5; p["y"] = pos.y + 0.5; p["doom_t"] = 0.0
		p["best_fl"] = max(int(p.get("best_fl", 1)), floor_num)
		if is_hell_end(floor_num - 1) and p["alive"] and not bool(p.get("hpot", false)) and bool(p.get("hin", false)): stat_add(p, "hell_clean", 1)
		if is_hell(floor_num) and not is_hell(floor_num - 1): p["hpot"] = false; p["hin"] = true
		elif not is_hell(floor_num): p["hin"] = false
		if ev(p, "ult0") > 0.0: p["ult"] = maxi(int(p.get("ult", 0)), int(ULT_MAX * ev(p, "ult0") / 100.0)) # Battery
		_milestone(p)
		if not p["alive"]:
			p["alive"] = true
			p["hp"] = max(1, int(p["max_hp"] / 2))
		idx += 1
	Loot.land_carried(self)
	if is_safe: Curses.tribute(self)
	var tn := 0
	for t in totems:
		var p: Dictionary = players[t["pid"]]
		t["x"] = p["x"]; t["y"] = p["y"]
		if t["kind"] == "skel": # fresh for the new floor
			t["t"] = maxf(float(t["t"]), float(t.get("life", SKEL_LIFE)))
			if t.has("mhp") and is_safe: t["hp"] = t["mhp"] # Summoner minions only mend in the sanctuaries
			var tp := Vector2(p["x"], p["y"]) + Vector2.from_angle(tn * 2.1) * 0.9
			if _can_stand(tp.x, tp.y): t["x"] = tp.x; t["y"] = tp.y
			tn += 1
	if not is_safe: Events.roll(self)
	update_visibility()
	_log_tiles = true

# Some corridors are two tiles wide, so the floor feels less like a maze of pipes
func _widen() -> void:
	var add: Array[Vector2i] = []
	for y in range(2, h - 2):
		for x in range(2, w - 2):
			if grid[y][x] != ".": continue
			# a whole stretch of corridor is widened or none of it
			if (int(x / 9) * 7 + int(y / 9) * 13 + map_seed + floor_num) % 2 == 0: continue
			if grid[y][x - 1] == "#" and grid[y][x + 1] == "#" and grid[y - 1][x] == "." and grid[y + 1][x] == ".": add.append(Vector2i(x + 1, y))
			elif grid[y - 1][x] == "#" and grid[y + 1][x] == "#" and grid[y][x - 1] == "." and grid[y][x + 1] == ".": add.append(Vector2i(x, y + 1))
	for q in add: _set_tile(q.x, q.y, ".")

func _place_braziers(rooms: Array[Rect2i]) -> void:
	_find_lit() # the stars of a Void arena already shine
	if not dark: return
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 53 + floor_num * 49979687
	var vd := biome_idx() == VOID # the Void lives on its braziers: one in every room, the first one too
	for i in range(0 if vd else 1, rooms.size()):
		if lr.randf() < 0.3 and not vd: continue
		for _t in 8:
			var q := Vector2i(lr.randi_range(rooms[i].position.x, rooms[i].end.x - 1), lr.randi_range(rooms[i].position.y, rooms[i].end.y - 1))
			if _tile(q.x, q.y) == "." and q != rooms[i].get_center():
				_set_tile(q.x, q.y, "b"); break

## The Void breathes: every VOID_PULSE seconds the dark hurts whoever stands away from a lit brazier.
## Boss floors have no braziers, there it only warns and hits a bit less often.
var void_t := VOID_PULSE
var _void_lords: Array = [] # the lords of this floor of the Void (BOSS_KINDS indexes)

## Essences from the servants of the lords, Essences and Void pieces from the lords themselves
func _void_drops(p: Dictionary, e: Dictionary, is_b: bool) -> void:
	var li := VoidR.lord_of_bk(int(e.get("bk", -1))) if is_b else VoidR.lord_of_minion(str(e["k"]))
	if li < 0: return
	if not is_b:
		if rng.randf() < VoidR.ESS_DROP * (1.0 + ev(p, "drop") / 100.0): Loot.drop(self, _pid_of(p), _drop_at, {"k": "VE", "e": li})
		return
	for qid in players.keys():
		var q: Dictionary = players[qid]
		if not q["alive"]: continue
		for _n in 2: Loot.drop(self, qid, _drop_at, {"k": "VE", "e": li})
		if rng.randf() < (0.4 if int(e["bk"]) == VOID_LORD else VoidR.VOID_ITEM) * (1.0 + (ev(q, "luck") + gear_mod(q, "luck")) / 100.0):
			var it := make_item(_pick_slot(), Items.VOID_T, str(q.get("cls", "Warrior")))
			log_line = "%s found a Void piece, %s" % [q["name"], it["name"]]
			_spawn_float(_drop_at.x, _drop_at.y - 1.3, "VOID", "crit")
			Loot.gear(self, qid, _drop_at, it, Items.VOID_T)

## The Void forge: five Essences of one kind turn an Ancient piece into a Void piece of the same kind.
## The Essence decides a big extra bonus stat (voidrealm.gd LORDS mod). Costs gold too.
func void_cost(it: Dictionary) -> int:
	return reforge_cost(it) * 3

func can_void(p: Dictionary, it: Dictionary, li: int) -> bool:
	if it.is_empty() or str(it.get("r", "")) != "Ancient" or li < 0 or li >= VoidR.LORDS.size(): return false
	return int((p.get("ve", {}) as Dictionary).get(str(li), 0)) >= VoidR.INFUSE if p.get("ve") is Dictionary else false

func void_infuse(pid: String, idx: int, li: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	if not can_void(p, it, li) or not _pay(p, void_cost(it)): return false
	p["ve"][str(li)] = int(p["ve"][str(li)]) - VoidR.INFUSE
	var kind := Items.kind_of(it)
	var up := int(it.get("up", 0))
	var v0 := maxi(int(round(int(it.get("v0", it["v"])) * 1.45)), int(round(Items.base_value(floor_num, Items.VOID_T) * float(Items.SLOT_SCALE.get(str(it["slot"]), 1.0)))))
	it["r"] = "Void"; it["v0"] = v0; it["v"] = upgraded_value(it, up)
	title_item(it)
	it["mods"] = {}
	for _k in _mod_count(it): _roll_mod(it)
	var mk := str(VoidR.LORDS[li]["mod"])
	it["mods"][mk] = int(it["mods"].get(mk, 0)) + (4 + int(floor_num / 12) if mk == "thorns" else 18 + int(floor_num / 6))
	while (it.get("so", []) as Array).size() < 3: # a Void piece has every socket open
		if not it.has("so"): it["so"] = []
		it["so"].append("")
	it["ess"] = li
	_spawn_float(p["x"], p["y"] - 0.6, "VOID FORGED!", "crit")
	log_line = "%s forged with %s" % [it["name"], VoidR.LORDS[li]["ess"]]
	stat_add(p, "void_forge", 1)
	return true

## Fallen stars light the arena of the Void: walkable tiles "*" that shine like lit braziers
func _place_stars(r: Rect2i) -> void:
	var n := maxi(6, int(r.get_area() / 16))
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 61 + floor_num * 7727
	for _i in n:
		for _t in 10:
			var q := Vector2i(lr.randi_range(r.position.x, r.end.x - 1), lr.randi_range(r.position.y, r.end.y - 1))
			if _tile(q.x, q.y) == "." and q != Vector2i(int(stairs.x), int(stairs.y)):
				_set_tile(q.x, q.y, "*"); break
	_find_lit()
func _tick_void(dt: float) -> void:
	if biome_idx() != VOID or is_safe or won: return
	var before := void_t
	void_t -= dt
	if before > 3.0 and void_t <= 3.0:
		log_line = "The Void stirs. Get to the light"
		for p in players.values():
			if p["alive"] and not in_light(p): _spawn_float(p["x"], p["y"] - 0.9, "THE DARK STIRS", "err")
	if void_t > 0.0: return
	void_t = VOID_PULSE * (1.4 if is_boss_floor(floor_num) else 1.0)
	for p in players.values():
		if p["alive"] and not in_light(p): _true_damage(p, VOID_PULSE_DMG, "the Void")

func in_light(p: Dictionary) -> bool:
	for q in _lit:
		if Vector2(q.x + 0.5, q.y + 0.5).distance_squared_to(Vector2(p["x"], p["y"])) <= (BRAZIER_RAD + 0.5) * (BRAZIER_RAD + 0.5): return true
	return false

func _find_lit() -> void:
	_lit.clear()
	for y in grid.size():
		for ch in ["B", "*"]:
			var x := grid[y].find(ch)
			while x >= 0:
				_lit.append(Vector2i(x, y)); x = grid[y].find(ch, x + 1)

# Own generator, so choosing a layout never shifts the other random rolls of the floor
func _pick_layout() -> String:
	if floor_num < 3 or is_boss_floor(floor_num): return ""
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 31 + floor_num * 7919
	var roll := lr.randf()
	if floor_num >= CATA_FLOOR and roll > 0.80: return "Catacombs"
	return "Cavern" if roll < 0.30 else ("Pillar Hall" if roll < 0.45 else "")

# Both layouts only dig extra floor (so everything stays connected) and then add lone rocks
func _carve_layout(rooms: Array[Rect2i]) -> void:
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 37 + floor_num * 104729
	if layout == "Pillar Hall":
		var box := rooms[0]
		for r in rooms: box = box.merge(r)
		for y in range(box.position.y, box.end.y):
			for x in range(box.position.x, box.end.x):
				if _tile(x, y) == "#": _set_tile(x, y, ".")
		for y in range(box.position.y + 2, box.end.y - 2, 4):
			for x in range(box.position.x + 2, box.end.x - 2, 4): _try_rock(x, y, rooms)
		return
	if layout == "Catacombs":
		_carve_catacombs(rooms, lr)
		return
	for r in rooms:
		# Several short random walks from each room chew the walls into cave shapes
		for _k in 5:
			var q := r.get_center()
			for _s in 26:
				q += [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN][lr.randi() % 4]
				q.x = clampi(q.x, 1, w - 2); q.y = clampi(q.y, 1, h - 2)
				if _tile(q.x, q.y) == "#": _set_tile(q.x, q.y, ".")
				# two tiles wide, so caves never feel like thin corridors
				if q.x + 1 <= w - 2 and _tile(q.x + 1, q.y) == "#": _set_tile(q.x + 1, q.y, ".")
		for _k in 3: _try_rock(lr.randi_range(r.position.x, r.end.x - 1), lr.randi_range(r.position.y, r.end.y - 1), rooms)

# Catacombs (deep floors): long winding one-tile tunnels branch off every room and end in
# dead ends; some dead ends hide a gold cache, most are just a waste of time
const CATA_FLOOR := 60
func _carve_catacombs(rooms: Array[Rect2i], lr: RandomNumberGenerator) -> void:
	var dirs: Array[Vector2i] = [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]
	for r in rooms:
		for _k in 2:
			var q := r.get_center(); var d: Vector2i = dirs[lr.randi() % 4]
			var dug := 0
			for _s in 40 + mini(60, int(floor_num / 20)):
				if lr.randf() < 0.25: d = dirs[lr.randi() % 4]
				var n := q + d
				if n.x < 2 or n.y < 2 or n.x > w - 3 or n.y > h - 3: d = dirs[lr.randi() % 4]; continue
				q = n
				if _tile(q.x, q.y) == "#": _set_tile(q.x, q.y, "."); dug += 1
			if dug >= 12 and _tile(q.x, q.y) == "." and lr.randf() < 0.35:
				items.append({"k": "C", "x": q.x + 0.5, "y": q.y + 0.5, "v": 15 + floor_num * 4, "sec": true})

# A rock needs open floor on all 8 sides: it can never close a path
func _try_rock(x: int, y: int, rooms: Array[Rect2i]) -> void:
	for oy in range(-1, 2):
		for ox in range(-1, 2):
			if _tile(x + ox, y + oy) != ".": return
	for r in rooms:
		if Vector2(r.get_center()).distance_to(Vector2(x, y)) < 1.5: return
	_set_tile(x, y, "#")

func _nearest_room(rooms: Array[Rect2i], r: Rect2i) -> Rect2i:
	var c := r.get_center()
	var best := rooms[0]
	for o in rooms:
		if o.get_center().distance_squared_to(c) < best.get_center().distance_squared_to(c): best = o
	return best

# Secret rooms: a hidden 3x3 vault behind a cracked wall "%". Hit the crack, shoot it or dash into it.
const SHRINE_FLOOR := 50
var shrine_placed := false
var _vaults: Array[Vector2i] = []
func _place_secrets(rooms: Array[Rect2i]) -> void:
	shrine_placed = false
	_vaults.clear()
	if floor_num < 2: return
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 41 + floor_num * 15485863
	var want := mini(12, 1 + int(floor_num / 25))
	if floor_num < 25 and lr.randf() < 0.35: return
	for _t in want * 40:
		if want <= 0: return
		var r := rooms[lr.randi() % rooms.size()]
		var dir: Vector2i = [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN][lr.randi() % 4]
		var q := Vector2i(lr.randi_range(r.position.x, r.end.x - 1), lr.randi_range(r.position.y, r.end.y - 1))
		while _tile(q.x, q.y) != "#": q += dir
		var door := q
		var vault := Rect2i(door + dir * 2 - Vector2i.ONE, Vector2i(3, 3))
		var area := vault.grow(1)
		if area.position.x < 1 or area.position.y < 1 or area.end.x > w - 1 or area.end.y > h - 1: continue
		var front := door - dir
		if _tile(front.x, front.y) != ".": continue
		var solid := true
		for y in range(area.position.y, area.end.y):
			for x in range(area.position.x, area.end.x):
				if _tile(x, y) != "#": solid = false
		if not solid: continue
		_carve_room(vault)
		_set_tile(door.x, door.y, "%")
		var c := vault.get_center()
		_vaults.append(c)
		for k in 1 + (1 if lr.randf() < 0.5 else 0):
			items.append({"k": "C", "x": c.x + 0.5 + k, "y": c.y + 0.5, "v": 20 + floor_num * 6, "sec": true})
		items.append({"k": "!", "x": c.x - 0.5, "y": c.y + 0.5, "v": 8, "sec": true})
		# Deep floors: the first vault hides a shrine that blesses the whole party
		if floor_num >= SHRINE_FLOOR and not shrine_placed:
			shrine_placed = true
			items.append({"k": "B", "x": c.x + 0.5, "y": c.y - 0.5, "v": 0, "sec": true})
		want -= 1

# Secret shrine: full heal and +1 potion for every living hero, cleanses doom
func _bless_party(_by: Dictionary) -> void:
	for pid in players.keys():
		var q: Dictionary = players[pid]
		if q["hp"] <= 0: continue
		q["hp"] = q["max_hp"]; q["pot"] += 1
		if q.has("doom_t"): q["doom_t"] = 0.0
		_spawn_float(q["x"], q["y"], "BLESSED", "gold")
	log_line = "Secret shrine. The party is blessed"

# From floor 75 deeper vaults are guarded: one more enemy per 75 floors (max 3) waits inside
const GUARD_FLOOR := 75
func _place_guardians() -> void:
	if floor_num < GUARD_FLOOR: return
	var per := mini(3, int(floor_num / GUARD_FLOOR))
	for c in _vaults:
		for k in per:
			var n := enemies.size()
			_spawn_enemy(c + Vector2i(k - 1, 1), false)
			if enemies.size() > n: enemies[-1]["grd"] = true

func runes_left() -> int:
	var n := 0
	for ru in runes:
		if int(ru["st"]) < 2: n += 1
	return n

func _rune_at(q: Vector2i) -> bool:
	for ru in runes:
		if int(ru["x"]) == q.x and int(ru["y"]) == q.y: return true
	return false

func rune_count(fl: int) -> int:
	if fl < RUNE_FLOOR or is_safe_floor(fl): return 0
	return clampi(int(fl / 25), 1, 6)

# Each rune goes to the room farthest from the start, the stairs and the other runes: the whole map must be walked
func _place_runes(rooms: Array[Rect2i]) -> void:
	var taken: Array[Vector2i] = [rooms[0].get_center(), rooms[-1].get_center()]
	for _n in rune_count(floor_num):
		var best := Vector2i(-1, -1); var best_d := 4.0
		for i in range(1, rooms.size() - 1):
			var c := rooms[i].get_center()
			if _tile(c.x, c.y) != ".": continue
			var d := INF
			for t in taken: d = minf(d, Vector2(c).distance_to(Vector2(t)))
			if d > best_d: best_d = d; best = c
		if best.x < 0: return
		taken.append(best)
		runes.append({"x": best.x + 0.5, "y": best.y + 0.5, "st": 0, "chg": 0.0})

func _tick_runes(dt: float) -> void:
	for i in runes.size():
		var ru: Dictionary = runes[i]
		match int(ru["st"]):
			0:
				var on_it := false
				for p in players.values():
					if p["alive"] and Vector2(p["x"] - ru["x"], p["y"] - ru["y"]).length() < 0.8: on_it = true
				ru["chg"] = minf(RUNE_CHARGE, float(ru["chg"]) + dt) if on_it else 0.0
				if float(ru["chg"]) >= RUNE_CHARGE: _wake_rune(i)
			1:
				var fighting := false
				for e in enemies:
					if int(e.get("rune", -1)) == i: fighting = true; break
				if not fighting: _light_rune(i)

func _wake_rune(i: int) -> void:
	var ru: Dictionary = runes[i]
	ru["st"] = 1
	var pool := _enemy_pool()
	for n in mini(9, 2 + int(floor_num / 60) + maxi(0, players.size() - 1)):
		_spawn_minion(pool[rng.randi() % pool.size()], ru["x"], ru["y"])
		var e: Dictionary = enemies[-1]
		e["rune"] = i
		if n == 0:
			e["affix"] = str(AFFIXES[rng.randi() % AFFIXES.size()])
			e["name"] = "Warden " + str(e["name"])
			e["max_hp"] = int(e["max_hp"]) * 3; e["hp"] = e["max_hp"]
	_spawn_float(ru["x"], ru["y"] - 0.6, "THE WARDENS WAKE!", "err")
	log_line = "Slay the wardens to light the rune"

func _light_rune(i: int) -> void:
	var ru: Dictionary = runes[i]
	ru["st"] = 2
	_spawn_float(ru["x"], ru["y"] - 0.6, "RUNE LIT!", "gold")
	items.append({"k": "C", "x": ru["x"], "y": ru["y"], "v": 15 + floor_num * 5})
	for p in players.values():
		if p["alive"]: _refill(p)
	log_line = "All runes lit" if runes_left() == 0 else "Rune lit, %d left" % runes_left()

func portal_pairs(fl: int) -> int:
	return clampi(int(fl / 40), 0, 3)

func _place_portals(rooms: Array[Rect2i]) -> void:
	var want := portal_pairs(floor_num)
	if want == 0: return
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 53 + floor_num * 32452843
	var free: Array[Vector2i] = []
	for i in range(1, rooms.size() - 1):
		var c := rooms[i].get_center()
		if _tile(c.x, c.y) != "." or _rune_at(c): continue
		if not trial.is_empty() and int(trial["x"]) == c.x and int(trial["y"]) == c.y: continue
		if not free.has(c): free.append(c)
	for n in want:
		for _try in 30:
			if free.size() < 2: return
			var a: Vector2i = free[lr.randi() % free.size()]
			var b: Vector2i = free[lr.randi() % free.size()]
			if Vector2(a).distance_to(Vector2(b)) < 25.0: continue
			free.erase(a); free.erase(b)
			portals.append([a.x + 0.5, a.y + 0.5, n]); portals.append([b.x + 0.5, b.y + 0.5, n])
			break

func _tick_portal(p: Dictionary) -> void:
	var here := -1
	for i in portals.size():
		if Vector2(p["x"] - portals[i][0], p["y"] - portals[i][1]).length() < 0.55: here = i
	if here < 0: p["ported"] = false
	elif not p.get("ported", false):
		for j in portals.size():
			if j != here and int(portals[j][2]) == int(portals[here][2]):
				p["x"] = float(portals[j][0]); p["y"] = float(portals[j][1]); p["ported"] = true
				_spawn_float(p["x"], p["y"], "WARP", "ok")
				return

# Some chests bite. Watchful heroes notice they do not glow.
func _place_mimics() -> void:
	if floor_num < 15: return
	var lr := RandomNumberGenerator.new()
	lr.seed = map_seed * 59 + floor_num * 49979687
	for it in items:
		if it["k"] == "C" and not it.get("sec", false) and lr.randf() < 0.2: it["mim"] = true

func _wake_mimic(it: Dictionary) -> void:
	var pool := _enemy_pool()
	_spawn_minion(pool[rng.randi() % pool.size()], it["x"], it["y"])
	var e: Dictionary = enemies[-1]
	e["x"] = it["x"]; e["y"] = it["y"]
	e["mim"] = true; e["name"] = "Mimic"; e["affix"] = str(AFFIXES[rng.randi() % AFFIXES.size()])
	e["max_hp"] = int(e["max_hp"]) * 4; e["hp"] = e["max_hp"]
	_spawn_float(it["x"], it["y"] - 0.4, "MIMIC!", "err")
	log_line = "It was a mimic"

func reaper_time() -> float:
	var lord := (120.0 if cursed_stretch() else 60.0) if is_boss_floor(floor_num) else 0.0 # bosses take long
	return ((240.0 + w * h / 30.0 + runes.size() * 40.0) * (0.65 if biome_idx() == VOID else 1.0) + lord) * (2.5 if Curses.has(self, "horde") else 1.0)

func _tick_reaper(dt: float) -> void:
	if reaper.is_empty() or players.is_empty(): return
	if trial_active() and not reaper["on"]: return # it waits for a trial to end
	var before := float(reaper["left"])
	reaper["left"] = before - dt
	if before > 60.0 and reaper["left"] <= 60.0: log_line = "The Reaper arrives in one minute"
	if reaper["left"] > 0.0: return
	if not reaper["on"]:
		reaper["on"] = true; reaper["x"] = spawn_pt.x + 0.5; reaper["y"] = spawn_pt.y + 0.5; reaper["cd"] = 2.0
		log_line = "The Reaper is here. It cannot die. Reach the stairs"
	reaper["cd"] = maxf(0.0, float(reaper["cd"]) - dt)
	var at := Vector2(reaper["x"], reaper["y"])
	var prey: Dictionary = {}; var bd := INF
	for p in players.values():
		var d := at.distance_to(Vector2(p["x"], p["y"]))
		if p["alive"] and d < bd: bd = d; prey = p
	if prey.is_empty(): return
	# Slower than any hero at first, and through walls. It never tires.
	var spd := minf(3.2, 1.5 - float(reaper["left"]) * 0.008)
	at = at.move_toward(Vector2(prey["x"], prey["y"]), spd * dt)
	reaper["x"] = at.x; reaper["y"] = at.y
	if bd < 0.9 and float(reaper["cd"]) <= 0.0 and float(prey["invuln"]) <= 0.5:
		reaper["cd"] = 1.3
		_true_damage(prey, 0.4, "the Reaper")

# Depth trophies: once per hero, forever. Each makes the next stretch a little less hopeless.
const MILESTONES := [50, 100, 200, 300, 500, 750, 1000, 1500, 2000]
func _milestone(p: Dictionary) -> void:
	if not floor_num in MILESTONES: return
	var got: Array = p.get("ms", [])
	if got.has(floor_num): return
	got.append(floor_num); p["ms"] = got
	p["max_hp"] = int(p["max_hp"] * 1.08); p["hp"] = p["max_hp"]
	p["atk"] = int(p["atk"] * 1.06) + 1; p["pot"] += 3; p["tp"] = int(p.get("tp", 0)) + 3
	_spawn_float(p["x"], p["y"] - 0.8, "DEPTH %d" % floor_num, "crit")
	log_line = "Depth %d. Life +8%%, attack +6%%, 3 attribute points, 3 potions" % floor_num

func _solid(ch: String) -> bool:
	return ch == "#" or ch == "%" or ch == "+"

# Breaks every cracked wall touching the point
func _break_cracks(x: float, y: float, rad: float) -> void:
	for ty in range(int(floor(y - rad)), int(floor(y + rad)) + 1):
		for tx in range(int(floor(x - rad)), int(floor(x + rad)) + 1):
			if _tile(tx, ty) != "%": continue
			if Vector2(clampf(x, tx, tx + 1), clampf(y, ty, ty + 1)).distance_to(Vector2(x, y)) > rad: continue
			_set_tile(tx, ty, ".")
			_vis_key = ""
			_spawn_float(tx + 0.5, ty + 0.5, "SECRET FOUND!", "gold")
			log_line = "Secret vault"

# Enemies far from every hero sleep: no AI cost, so huge floors stay light
const WAKE_DIST := 20.0
func _update_sleep(e: Dictionary) -> void:
	var near := false
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if absf(p["x"] - e["x"]) < WAKE_DIST and absf(p["y"] - e["y"]) < WAKE_DIST: near = true; break
	e["zz"] = not near

# HP growth: exponential early, then slow and endless (never overflows, floor 1000+ works)
func hp_scale() -> float:
	var fl := float(floor_num)
	if fl <= 60.0: return pow(1.035, fl - 1.0)
	return pow(1.035, 59.0) * pow(fl / 60.0, 0.75)

## Past floor 50 the monsters get a real push on top of the old curves (5.18.0, the user found 50+ too easy):
## life +4% and attack +2.5% per floor until floor 100 (x3 life, x2.25 attack there), then slower and endless
const DEPTH_FROM := 50
const DEPTH_HP := 0.04
const DEPTH_ATK := 0.025
const DEPTH_HP_DEEP := 0.004 ## per floor past 100
const DEPTH_ATK_DEEP := 0.002

func depth_hp() -> float:
	if floor_num <= DEPTH_FROM: return 1.0
	return 1.0 + DEPTH_HP * float(mini(floor_num, 100) - DEPTH_FROM) + DEPTH_HP_DEEP * float(maxi(0, floor_num - 100))

func depth_atk() -> float:
	if floor_num <= DEPTH_FROM: return 1.0
	return 1.0 + DEPTH_ATK * float(mini(floor_num, 100) - DEPTH_FROM) + DEPTH_ATK_DEEP * float(maxi(0, floor_num - 100))

# Enemy attack: quadratic until floor 100, then a softer endless curve
func deep_atk(base: float, per_floor: float, growth: float) -> float:
	var fl := float(mini(floor_num, 100))
	var v := (base + fl * per_floor) * (1.0 + fl * growth)
	# Past 100 it outgrows any armor: veterans must lean on the team
	return v if floor_num <= 100 else v * pow(float(floor_num) / 100.0, 1.55)

# Life of a boss, in plain enemies of its floor: 4 at the start, 10 from floor 40 on, 14 in Hell
func boss_life() -> float:
	return lerpf(4.0, 10.0, clampf((floor_num - 5) / 35.0, 0.0, 1.0)) * (1.6 if biome_idx() == VOID else (1.4 if biome_idx() == HELL else 1.0))

# Attack of a boss against a plain enemy: up to double. Very deep in Hell less, or one hit would be death
func boss_might() -> float:
	var v := lerpf(1.3, 2.0, clampf((floor_num - 5) / 35.0, 0.0, 1.0))
	return minf(v, lerpf(2.0, 1.5, clampf((floor_num - 100) / 200.0, 0.0, 1.0))) if cursed_stretch() else v

# Bigger teams meet tougher enemies (solo is not affected)
func party_hp() -> float:
	return 1.0 + 0.45 * maxf(0.0, players.size() - 1)

func party_atk() -> float:
	return 1.0 + 0.06 * maxf(0.0, players.size() - 1)

# The deep curse: potions, life steal and passive regen fade after floor 30. Healer magic does not.
func deep_heal() -> float:
	return clampf(1.0 - float(floor_num - 30) * 0.0095, 0.35, 1.0)

# Armor never blocks everything on deep floors
func chip_damage() -> float:
	return clampf(0.25 + float(floor_num) * 0.0015, 0.25, 0.38)

func is_tank(p: Dictionary) -> bool:
	return str(ROLES.get(p["cls"], "")) == "TANK"

# Healing also washes the Doom mark away
func _soothe(q: Dictionary, amount: int) -> void:
	if float(q.get("doom_t", 0.0)) <= 0.0: return
	q["doom"] = float(q.get("doom", 0.0)) - amount
	if q["doom"] <= 0.0:
		q["doom_t"] = 0.0
		_spawn_float(q["x"], q["y"] - 0.4, "DOOM CLEANSED", "ok")

var _healer: Dictionary = {} # who is healing right now, for the Eternal bonus "care"
func _heal_hero(q: Dictionary, amount: int) -> void:
	amount = int(amount * (1.0 + (ev(q, "heal") + (ev(_healer, "care") if not _healer.is_empty() else 0.0)) / 100.0) * Foes.heal_mult(q)) # withered: half (6.6.0)
	if q["alive"]: _soothe(q, amount)
	if not q["alive"] or int(q["hp"]) >= int(q["max_hp"]): return
	q["hp"] = mini(int(q["max_hp"]), int(q["hp"]) + amount)
	_spawn_float(q["x"], q["y"], "+%d HP" % amount, "ok")

static func enemy_def(k: String) -> Dictionary:
	if VoidR.DEFS.has(k): return VoidR.DEFS[k]
	return Deep.DEFS[k] if Deep.DEFS.has(k) else ENEMY_DEFS[k]

func _enemy_pool() -> Array[String]:
	var fl := floor_num
	var pool: Array[String] = ["S", "G"]
	if fl >= 2: pool.append("A")
	if fl >= 3: pool.append("O")
	if fl >= 4: pool.append("W")
	if fl >= 5: pool.append("K")
	if fl >= 6: pool.append("H")
	if fl >= 7: pool.append("V")
	if fl >= 8: pool.append("R")
	if fl >= 9: pool.append("T")
	if fl >= 12: pool.append("L")
	if fl >= 15: pool.append("D")
	if fl >= 18: pool.append("X")
	if fl >= 22: pool.append("Z")
	if fl >= 6: pool.append("E")
	if fl >= 8: pool.append("J")
	if fl >= 14: pool.append("N")
	if fl > 150: pool = pool.filter(func(x): return not x in ["S", "G", "A", "O"]) # nothing that weak lives so deep
	if biome_idx() == HELL: return HELL_POOL.duplicate() # only demons in Hell
	if biome_idx() == VOID: return VOID_POOL.duplicate() # only things of the dark in the Void
	# Half of the enemies are natives of the biome
	var home: Array = BIOMES[biome_idx()]["natives"].filter(func(k): return k in pool)
	var n := pool.size()
	for i in n:
		if not home.is_empty(): pool.append(str(home[i % home.size()]))
	return pool

func _spawn_enemy(ep: Vector2i, boss: bool, force := "") -> void:
	var fl := floor_num
	var k := "B" if boss else (force if force != "" else "S")
	if not boss and force == "":
		var pool := _enemy_pool()
		k = pool[rng.randi() % pool.size()]
		# Deeper than 60 the strange ones come. Hell keeps its demons.
		if fl > 60 and not cursed_stretch() and rng.randf() < Deep.share(fl): k = Deep.pick(fl, rng)
	var d: Dictionary = enemy_def(k)
	var scale := hp_scale() # exponential but gentle: gear and levels keep up
	var grow := 1.0 + 0.65 * clampf(float(fl - 1) / 24.0, 0.0, 1.0) # heroes outgrow the first floors
	var is_elite := (not boss) and floor_num >= 8 and rng.randf() < (minf(0.45, (floor_num - 3) * 0.009) if floor_num <= 100 else minf(0.75, 0.45 + (floor_num - 100) * 0.0005)) + Curses.elite_bonus(self)
	if not boss and not is_elite and _force_elite > 0: is_elite = true # Elite Pack
	if is_elite and _force_elite > 0: _force_elite -= 1
	var affix: String = str(AFFIXES[rng.randi() % AFFIXES.size()]) if is_elite else ""
	var hp := int(round((float(d["hp"]) + fl * 2.5) * scale * grow * (1.8 if is_elite else 1.0) * party_hp()))
	var atk := int(round(deep_atk(float(d["atk"]), 1.1, 0.025) * (1.35 if is_elite else 1.0) * party_atk()))
	hp = int(round(hp * depth_hp())); atk = int(round(atk * depth_atk()))
	if fl < EASY_FLOORS and mode != "DAILY": # many monsters on the first floors, but soft ones
		var soft := early01(fl)
		atk = maxi(1, int(round(atk * (0.6 + 0.4 * soft))))
		if not boss: hp = maxi(1, int(round(hp * (0.65 + 0.35 * soft))))
	var spd := float(d["spd"]) * (1.25 if affix == "Swift" else (1.12 if affix == "Relentless" else 1.0)) * (1.25 if mutator == "Frenzy" else 1.0)
	if mutator == "Swarm" and not boss: hp = maxi(1, int(hp * 0.65))
	if mutator == "Ironhide": hp = int(hp * 1.5)
	if cursed_stretch(): # Hell and the Void are much harder, and pay for it (see the drops)
		hp = int(hp * biome_hp()); atk = int(round(atk * biome_atk()))
	var ename: String = (affix + " " + str(d["name"])) if is_elite else str(d["name"])
	hp = maxi(1, int(hp * float(d.get("hm", 1.0)))); atk = int(round(atk * float(d.get("am", 1.0))))
	var rk := 0 if boss else Deep.roll_rank(fl, rng)
	if rk > 0: # a veteran of the deep
		var rd: Array = Deep.RANKS[rk - 1]
		hp = int(hp * float(rd[2])); atk = int(round(atk * float(rd[3]))); ename = str(rd[1]) + " " + ename
	# Bosses are measured against a plain enemy of their floor, and nothing else has more than half their life
	var boss_hp := (9.0 + fl * 2.5) * scale * grow * party_hp() * (1.5 if mutator == "Ironhide" else 1.0) * biome_hp() * boss_life() * depth_hp()
	if not boss: hp = mini(hp, int(boss_hp * 0.5))
	var bk := -1
	if boss:
		hp = int(boss_hp)
		atk = int(round(atk * boss_might()))
		bk = biome_idx()
		if biome_idx() == VOID:
			var n_l := enemies.filter(func(o): return o["k"] == "B").size()
			bk = int(_void_lords[n_l % _void_lords.size()]) if not _void_lords.is_empty() else VOID_WARDEN
			hp = int(hp * 2.0 * (1.0 + VOID_LORD_PARTY * maxf(0.0, players.size() - 1))) # a lot of life, and much more for a big party
			if bk == VOID_LORD: hp = int(hp * 1.9); atk = int(round(atk * 1.2))
			if fl % 10 == 9: hp = int(hp * 1.4); atk = int(round(atk * 1.15)) # the end of the Void is the cruelest
		elif is_hell_end(fl):
			bk = ARCHDEMON
			hp = int(hp * 1.7); atk = int(round(atk * 1.15))
		elif Deep.is_elder_floor(fl) and not cursed_stretch():
			bk = Deep.elder(fl)
			hp = int(hp * 1.5); atk = int(round(atk * 1.1))
		ename = str(BOSS_KINDS[bk]["name"])
		if floor_num % 25 == 0:
			ename = "Ancient " + ename.trim_prefix("The ")
			hp = int(hp * 1.25); atk = int(round(atk * 1.1))
	if mode == "DAILY": hp = int(hp * DAILY_HP); atk = int(round(atk * DAILY_ATK))
	enemies.append({
		"id": _next_eid, "k": k, "name": ename, "ai": d["ai"], "affix": affix,
		"x": ep.x + 0.5, "y": ep.y + 0.5, "hx": ep.x + 0.5, "hy": ep.y + 0.5,
		"hp": hp, "max_hp": hp, "atk": atk, "spd": spd,
		"cd": 0.5, "flash": 0.0, "burn_t": 0.0, "burn_tick": 0.0, "state": "PATROL",
		"mem_x": ep.x + 0.5, "mem_y": ep.y + 0.5, "mem_t": 0.0,
		"tele_t": 0.0, "chg_t": 0.0, "chg_dx": 0.0, "chg_dy": 0.0, "pat_t": 0.0, "pat_dx": 0.0, "pat_dy": 0.0,
		"bk": bk, "rk": rk, "enr": false, "sp_t": 4.0, "life": -1.0
	})
	_next_eid += 1
	if affix != "": Elites.on_spawn(self, enemies[-1], rng)
	elif boss: Elites.on_boss(self, enemies[-1], rng)
	Curses.on_spawn(self, enemies[-1], boss)
	Muts.on_spawn(self, enemies[-1])
	if Pacts.active(self) == "blood": enemies[-1]["atk"] = int(round(int(enemies[-1]["atk"]) * 1.6))
	elif Pacts.active(self) == "flesh": enemies[-1]["max_hp"] = int(int(enemies[-1]["max_hp"]) * 1.8); enemies[-1]["hp"] = enemies[-1]["max_hp"]

func _spawn_treasure_goblin(ep: Vector2i) -> void:
	var hp := int(round((8.0 + floor_num * 3.0) * hp_scale() * depth_hp()))
	enemies.append({
		"id": _next_eid, "k": "Q", "name": "Treasure Goblin", "ai": "flee", "affix": "",
		"x": ep.x + 0.5, "y": ep.y + 0.5, "hx": ep.x + 0.5, "hy": ep.y + 0.5,
		"hp": hp, "max_hp": hp, "atk": 0, "spd": 3.2,
		"cd": 0.5, "flash": 0.0, "burn_t": 0.0, "burn_tick": 0.0, "state": "PATROL",
		"mem_x": ep.x + 0.5, "mem_y": ep.y + 0.5, "mem_t": 0.0,
		"tele_t": 0.0, "chg_t": 0.0, "chg_dx": 0.0, "chg_dy": 0.0, "pat_t": 0.0, "pat_dx": 0.0, "pat_dy": 0.0,
		"bk": -1, "enr": false, "sp_t": 0.0, "life": -1.0
	})
	_next_eid += 1

func _spawn_minion(k: String, x: float, y: float) -> void:
	var d: Dictionary = enemy_def(k)
	var fl := floor_num
	var hp := int(round((float(d["hp"]) + fl * 1.5) * hp_scale() * party_hp() * minf(1.2, float(d.get("hm", 1.0))) * depth_hp()))
	var atk := int(round(deep_atk(float(d["atk"]), 0.8, 0.02) * party_atk() * biome_atk() * depth_atk()))
	if mode == "DAILY": hp = int(hp * DAILY_HP); atk = int(round(atk * DAILY_ATK))
	for t in 8:
		var a := rng.randf() * TAU
		var nx := x + cos(a) * 1.4; var ny := y + sin(a) * 1.4
		if _can_stand(nx, ny):
			x = nx; y = ny; break
	enemies.append({
		"id": _next_eid, "k": k, "name": str(d["name"]), "ai": d["ai"], "affix": "",
		"x": x, "y": y, "hx": x, "hy": y, "hp": hp, "max_hp": hp, "atk": atk, "spd": float(d["spd"]),
		"cd": 0.8, "flash": 0.0, "burn_t": 0.0, "burn_tick": 0.0, "state": "CHASE",
		"mem_x": x, "mem_y": y, "mem_t": 3.0,
		"tele_t": 0.0, "chg_t": 0.0, "chg_dx": 0.0, "chg_dy": 0.0, "pat_t": 0.0, "pat_dx": 0.0, "pat_dy": 0.0,
		"bk": -1, "enr": false, "sp_t": 0.0, "life": -1.0, "minion": true
	})
	_next_eid += 1

func add_player(pid: String, pname: String = "", cls: String = "Warrior") -> void:
	if players.has(pid): return
	if not CLASSES.has(cls): cls = "Warrior"
	var c: Dictionary = CLASSES[cls]
	var pos := _find_free_near(spawn_pt, players.size())
	# Late joiners appear next to the party instead of in a random corner
	for oid in players.keys():
		if players[oid]["alive"]:
			pos = _find_free_near(Vector2i(int(players[oid]["x"]), int(players[oid]["y"])), 1); break
	players[pid] = {
		"name": pname if pname != "" else "P" + pid.substr(0, 3), "cls": cls,
		"x": pos.x + 0.5, "y": pos.y + 0.5, "fx": 1.0, "fy": 0.0,
		"ix": 0.0, "iy": 0.0, "atk_req": false, "dash_req": false, "skill_req": false,
		"cd": 0.0, "dash_cd": 0.0, "dash_t": 0.0, "skill_cd": 0.0, "invuln": 0.0, "flash": 0.0,
		"poison_t": 0.0, "poison_tick": 0.0, "slow_t": 0.0,
		"hp": c["hp"], "max_hp": c["hp"], "mp": 0.0 if cls in FURY else float(c["mp"]), "max_mp": float(c["mp"]),
		"atk": c["atk"], "def": c["def"], "spd": c["spd"], "crit": c["crit"], "ls": c["ls"], "vis": c["vis"],
		"xp": 0, "lv": 1, "tp": 0, "pot": 2, "gold": 0, "kills": 0, "asc": 0, "relics": 0, "best_fl": 1,
		"combo": 0, "combo_t": 0.0, "ult": 0,
		"t_might": 0, "t_fort": 0, "t_arc": 0, "t_scout": 0, "at": {}, "book": [], "sl": ["", "", "", "", ""],
		"m_atk": 1, "m_def": 1, "m_exp": 1, "m_atk_xp": 0, "m_def_xp": 0, "m_exp_xp": 0,
		"gear": _default_gear(cls),
		"inv": [], "bag": BAG_START, "aeq": true, "sfl": false, "swp": false,
		"u_atk": 0, "u_hp": 0, "u_def": 0, "u_spd": 0, "alive": true
	}
	update_visibility()
	log_line = "%s joined as %s" % [players[pid]["name"], cls]
	if floor_num in MILESTONES: _milestone(players[pid]) # late joiners get it too

func _default_gear(cls: String) -> Dictionary:
	var wt: String = CLASS_WEAPONS.get(cls, ["Sword"])[0]
	return {
		"weapon": {"slot": "weapon", "name": "Rusty " + wt, "r": "Common", "v": 0, "wt": wt, "mods": {}},
		"armor": {"slot": "armor", "name": "Cloth Tunic", "r": "Common", "v": 0, "mods": {}},
		"ring": {"slot": "ring", "name": "Iron Band", "r": "Common", "v": 0, "mods": {}},
		"head": _empty("head"), "off": _empty("off"), "neck": _empty("neck"), "back": _empty("back"), "feet": _empty("feet")
	}

func _empty(slot: String) -> Dictionary:
	return {"slot": slot, "kd": "", "name": "Empty", "r": "Common", "v": 0, "mods": {}}

func remove_player(pid: String) -> void:
	players.erase(pid)

## The full dash cooldown of a hero: Boots, Eternal talents and the armor weight change it
func dash_cd_full(p: Dictionary) -> float:
	return Stamina.DASH_CD * (1.0 - gpow(p, "Boots") / 100.0) * (1.0 - ev(p, "dash") / 100.0) * (1.0 + Arms.fx(p, "dash") / 100.0) * Attrs.cut(p, "dashcd")

func set_input(pid: String, dx: float, dy: float, atk: bool, use_pot: bool, dash: bool = false, skill: bool = false, aim := Vector2.ZERO, run := false) -> void:
	if not players.has(pid): return
	var p: Dictionary = players[pid]
	if not p["alive"]: return
	p["run"] = run; p["atk_h"] = atk
	var v := Vector2(dx, dy)
	if v.length() > 1.0: v = v.normalized()
	p["ix"] = v.x; p["iy"] = v.y
	# The hero looks where the mouse points, whatever way the feet go. Without a mouse it looks where it walks.
	p["aim_d"] = aim.length() # tiles to the cursor, 0 without a mouse
	if aim.length_squared() > 0.01 or v.length_squared() > 0.01:
		var f := (aim if aim.length_squared() > 0.01 else v).normalized()
		p["fx"] = f.x; p["fy"] = f.y
	if atk: p["atk_req"] = true; p["atk_buf"] = 0.18 # a click a little too early still counts
	if dash: p["dash_req"] = true
	if skill: p["skill_req"] = true
	if use_pot and (Pacts.no_potions(self) or Curses.no_potions(self)) and p["pot"] > 0 and int(time_s * 2.0) != int(float(p.get("np_t", -1.0)) * 2.0):
		p["np_t"] = time_s; _spawn_float(p["x"], p["y"] - 0.6, "NO POTIONS", "err")
	elif use_pot and p["pot"] > 0 and (p["hp"] < p["max_hp"] or float(p.get("poison_t", 0.0)) > 0.0):
		p["pot"] -= 1
		stat_add(p, "pots", 1)
		Bounties.on_potion(self)
		if is_hell(floor_num): p["hpot"] = true
		var heal: int = maxi(1, int(maxf(8 + int(p["lv"]) * 2, int(p["max_hp"]) * 0.3) * deep_heal() * (0.5 if mutator == "Brittle" else 1.0) * (VOID_POT if biome_idx() == VOID else 1.0) * (DAILY_POT if mode == "DAILY" else 1.0) * Curses.heal_mult(self) * (1.0 + (gpow(p, "Talisman") + ev(p, "heal")) / 100.0)))
		p["hp"] = min(p["max_hp"], p["hp"] + heal)
		_soothe(p, heal)
		p["poison_t"] = 0.0; p["slow_t"] = 0.0
		Foes.cure(p) # bleeding, burning and the rest too (6.6.0)
		_spawn_float(p["x"], p["y"], "+%d" % heal, "ok")
		pass
		if asp(p, "elixir") > 0: p["elx_t"] = 8.0

func apply_ai_cmd(pid: String, cmd: String) -> void:
	var tokens := cmd.strip_edges().to_upper().split(" ", false)
	if tokens.size() >= 2 and tokens[0] == "BUY":
		buy_upgrade(pid, int(tokens[1])); return
	if tokens.size() >= 2 and tokens[0] == "TALENT":
		spend_talent(pid, int(tokens[1])); return
	if tokens.size() >= 2 and tokens[0] == "ABILITY":
		upgrade_ability(pid, int(tokens[1])); return
	if tokens.size() >= 2 and tokens[0] == "SPELL":
		cast_spell(pid, int(tokens[1]) - 1); return
	var dx := 0.0; var dy := 0.0; var atk := false; var pot := false; var dash := false; var skill := false; var has_dir := false; var run := false
	for t in tokens:
		if DIRS.has(t): dx = DIRS[t].x; dy = DIRS[t].y; has_dir = true
		elif t == "ATK" or t == "A": atk = true
		elif t == "DASH" or t == "D": dash = true
		elif t == "RUN": run = true
		elif t == "SKILL" or t == "SK": skill = true
		elif t == "U": pot = true
		elif t == "DOOR": use_door(pid); return
	if players.has(pid):
		var p: Dictionary = players[pid]
		set_input(pid, dx if has_dir else p["ix"], dy if has_dir else p["iy"], atk, pot, dash, skill, Vector2.ZERO, run)

## Section timer of the tick for tests/bench_crowd.gd (microseconds per part), off in the game
var prof_on := false
var prof := {}
var _pf_t := 0
func _pf(n: String) -> void:
	var now := Time.get_ticks_usec()
	prof[n] = int(prof.get(n, 0)) + now - _pf_t
	_pf_t = now

func tick(dt: float) -> void:
	if prof_on: _pf_t = Time.get_ticks_usec()
	time_s += dt
	Bounties.tick(self)
	Curses.vote_tick(self)
	Curses.tick(self, dt)
	Muts.tick(self, dt)
	if prof_on: _pf("curses")
	_bodies = totems.filter(func(t): return t.has("mhp"))
	for i in range(slashes.size() - 1, -1, -1):
		slashes[i]["t"] -= dt
		if slashes[i]["t"] <= 0.0: slashes.remove_at(i)
	tick_floats(dt)
	if prof_on: _pf("fx")

	# Projectiles (player & enemy)
	for i in range(projectiles.size() - 1, -1, -1):
		var pr: Dictionary = projectiles[i]
		pr["x"] += pr["vx"] * dt; pr["y"] += pr["vy"] * dt; pr["t"] -= dt
		if pr["t"] <= 0.0 or _solid(_tile(int(pr["x"]), int(pr["y"]))):
			if pr.get("from_player", false): _break_cracks(pr["x"], pr["y"], 0.3)
			projectiles.remove_at(i); continue
		var hit := false
		if pr.get("from_player", false):
			for ei in range(enemies.size() - 1, -1, -1):
				var e: Dictionary = enemies[ei]
				if absf(e["x"] - pr["x"]) < 0.55 and Vector2(e["x"] - pr["x"], e["y"] - pr["y"]).length() < 0.55:
					if pr.get("pierce", false):
						if e["id"] in pr["hit"]: continue
						pr["hit"].append(e["id"])
					if float(pr.get("stun", 0.0)) > 0.0: Spells._stun(e, float(pr["stun"]))
					if pr.has("psn") and players.has(pr["pid"]): envenom(e, players[pr["pid"]], 4.0, 0.5 * float(pr["psn"])) # Fan of Knives
					if float(pr.get("boom", 0.0)) > 0.0 and players.has(pr["pid"]): # Explosive Arrow
						var bc := Vector2(pr["x"], pr["y"])
						var bf = pr.get("boom_fire", null)
						if bf is Array and bf.size() == 3: Spells._ground(self, str(pr["pid"]), bc, "fire", float(bf[0]), int(bf[1]), float(bf[2]))
						slashes.append({"x": bc.x, "y": bc.y, "t": 0.4, "crit": true, "rad": float(pr["boom"]), "fire": true})
						for o in Spells._around(self, bc, float(pr["boom"])):
							if o["id"] != e["id"]: Spells._hit(self, players[pr["pid"]], o, int(pr["boom_dmg"]), (Vector2(o["x"], o["y"]) - bc).normalized())
						ei = mini(ei, enemies.size() - 1)
						if ei < 0 or enemies[ei]["id"] != e["id"]: hit = true; break
					if pr.has("el") and players.has(pr["pid"]): Magic.touch(self, players[pr["pid"]], e, str(pr["el"]), int(pr["dmg"])) # 6.5.0 school bolts
					if players.has(pr["pid"]):
						_gain_fury(players[pr["pid"]], float(pr.get("fury", 0.0)), 1 if pr.has("fury") else 0, bool(pr.get("crit", false)))
						_minion_src = bool(pr.get("mn", false))
						if pr.has("fury") and not _minion_src: _blow_wt = str(pr.get("wt", ""))
						_hit_el = str(pr.get("el", "")) if not _minion_src else ""
						_hit_enemy(players[pr["pid"]], ei, pr["dmg"], bool(pr.get("crit", false)), Vector2(pr["vx"], pr["vy"]).normalized())
						_hit_el = ""
						_minion_src = false; _blow_wt = ""
					if pr.get("pierce", false): continue
					hit = true; break
			if not hit and pr.get("col", "") == "heal":
				# Cleric bolts mend the first hurt ally they touch
				for pid in players.keys():
					var q: Dictionary = players[pid]
					if pid == pr["pid"] or not q["alive"] or (int(q["hp"]) >= int(q["max_hp"]) and float(q.get("doom_t", 0.0)) <= 0.0): continue
					if Vector2(q["x"] - pr["x"], q["y"] - pr["y"]).length() < 0.6:
						var hb := maxi(int(pr["dmg"]), int(q["max_hp"] * 0.05))
						if players.has(pr["pid"]): hb = int(hb * (1.0 + gpow(players[pr["pid"]], "Scepter") / 100.0)); _healer = players[pr["pid"]]
						_heal_hero(q, hb); _healer = {}
						hit = true; break
		else:
			for pid in players.keys():
				var p: Dictionary = players[pid]
				if p["alive"] and Vector2(p["x"] - pr["x"], p["y"] - pr["y"]).length() < 0.45:
					_pierce = pr.get("dw", false)
					_dmg_type = Foes.shot_type(pr)
					_damage_player(p, pr["dmg"], "Projectile")
					hit = true; break
			if not hit:
				for t in _bodies:
					if int(t["hp"]) > 0 and Vector2(float(t["x"]) - pr["x"], float(t["y"]) - pr["y"]).length() < 0.4:
						_hurt_minion(t, int(pr["dmg"]), "A shot")
						hit = true; break
		if hit: projectiles.remove_at(i)
	if prof_on: _pf("proj")

	_minion_src = true
	_tick_totems(dt)
	_minion_src = false
	if prof_on: _pf("totems")
	_tick_auras(dt)
	_tick_aspects(dt)
	Pylons.tick(self, dt)
	Loot.tick_pets(self, dt)
	Events.tick(self, dt)
	for i in range(pings.size() - 1, -1, -1):
		pings[i]["t"] = float(pings[i]["t"]) - dt
		if pings[i]["t"] <= 0.0: pings.remove_at(i)
	if _tick_downed(dt): return
	_tick_trial(dt)
	_tick_runes(dt)
	_tick_reaper(dt)
	_tick_void(dt)
	_tick_zones(dt)
	if prof_on: _pf("misc")

	# Players
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if not p["alive"]: continue
		p["cd"] = maxf(0.0, p["cd"] - dt)
		p["dash_cd"] = maxf(0.0, p["dash_cd"] - dt)
		p["dash_t"] = maxf(0.0, p["dash_t"] - dt)
		p["skill_cd"] = maxf(0.0, p["skill_cd"] - dt)
		p["invuln"] = maxf(0.0, p["invuln"] - dt)
		p["flash"] = maxf(0.0, p["flash"] - dt)
		p["slow_t"] = maxf(0.0, float(p.get("slow_t", 0.0)) - dt)
		p["taunt_t"] = maxf(0.0, float(p.get("taunt_t", 0.0)) - dt)
		Spells.tick(p, dt, self, pid)
		Magic.tick(p, dt)
		if float(p.get("doom_t", 0.0)) > 0.0:
			_tick_doom(p, dt)
			if not p["alive"]: continue
		if float(p.get("combo_t", 0.0)) > 0.0:
			p["combo_t"] = maxf(0.0, float(p["combo_t"]) - dt)
			if p["combo_t"] <= 0.0: p["combo"] = 0
		if float(p.get("poison_t", 0.0)) > 0.0:
			p["poison_t"] = maxf(0.0, float(p["poison_t"]) - dt)
			p["poison_tick"] = float(p.get("poison_tick", 0.0)) + dt
			if p["poison_tick"] >= 1.0:
				p["poison_tick"] = 0.0
				var pd := maxi(1, int(p.get("psn_d", 1))) # 6.6.0 a poison monster's hit poisons by its size
				p["hp"] = max(1, int(p["hp"]) - pd)
				_spawn_float(p["x"], p["y"], "-%d PSN" % pd, "err")
			if p["poison_t"] <= 0.0: p["psn_d"] = 1
		Foes.tick(self, p, dt)
		if not uses_fury(p) and not Muts.no_mana(self): p["mp"] = minf(float(p["max_mp"]), float(p["mp"]) + (1.2 + float(p["max_mp"]) * 0.012) * dt * float(MANA_FLOW.get(str(p["cls"]), 1.0)) * (1.0 + minf(300.0, gear_stat(p, "mana") * 2.0) / 100.0) * (1.0 + (ev(p, "mana") + gear_mod(p, "mana")) / 100.0))
		if (ev(p, "regen") > 0.0 or Attrs.rank(p, "regen") > 0) and mutator != "Cursed" and biome_idx() != VOID and not Curses.no_regen(self) and p["hp"] < p["max_hp"]: # Regrowth, Lifebloom
			p["rg"] = float(p.get("rg", 0.0)) + float(p["max_hp"]) * (ev(p, "regen") / 1000.0 + Attrs.val(p, "regen") / 100.0) * dt * deep_heal()
			if p["rg"] >= 1.0: p["hp"] = mini(int(p["max_hp"]), int(p["hp"]) + int(p["rg"])); p["rg"] = float(p["rg"]) - int(p["rg"])
		if enemies.is_empty() and mutator != "Cursed" and biome_idx() != VOID and not Curses.no_regen(self) and float(p.get("poison_t", 0.0)) <= 0.0 and p["hp"] < p["max_hp"] and int(time_s * 2.0) != int((time_s - dt) * 2.0):
			p["hp"] = min(p["max_hp"], int(p["hp"]) + 1)

		_armor_life(p)
		if p["dash_req"] and Curses.no_dash(self): p["dash_req"] = false # Sloth
		if p["dash_req"] and p["dash_cd"] <= 0.0 and Stamina.pay_dash(self, p):
			p["dash_cd"] = dash_cd_full(p); p["dash_t"] = 0.16; p["invuln"] = 0.22 + ev(p, "phase")
			var go := Vector2(p["ix"], p["iy"]) # the dash follows the feet, not the mouse
			if go.length_squared() < 0.01: go = Vector2(p["fx"], p["fy"])
			p["ddx"] = go.normalized().x; p["ddy"] = go.normalized().y
		p["dash_req"] = false

		if p["skill_req"] and p["skill_cd"] <= 0.0:
			_cast_class_skill(pid, p)
		p["skill_req"] = false

		var move_x: float = p.get("ddx", p["fx"]) if p["dash_t"] > 0.0 else p["ix"]
		var move_y: float = p.get("ddy", p["fy"]) if p["dash_t"] > 0.0 else p["iy"]
		var slow_mult := (0.6 if float(p.get("slow_t", 0.0)) > 0.0 else 1.0) * Stamina.tick(self, p, dt, Arms.fx(p, "st"))
		var spd: float = minf(float(p["spd"]), spd_cap(p)) * (1.0 + minf(SPD_GEAR_MAX + ev(p, "spdcap"), gear_mod(p, "spd") + gear_stat(p, "spd") + gpow(p, "Cloak")) / 100.0) * (2.5 if p["dash_t"] > 0.0 else slow_mult) * (0.45 if float(p.get("chan_t", 0.0)) > 0.0 else 1.0) * (1.1 if float(p.get("haste_t", 0.0)) > 0.0 else 1.0) * Curses.speed_mult(self) * (1.0 + Arms.fx(p, "spd") / 100.0) * Attrs.mult(p, "walk")
		_move_player_smooth(p, move_x * spd * dt, move_y * spd * dt)
		if p["dash_t"] > 0.0: _break_cracks(p["x"] + move_x * 0.4, p["y"] + move_y * 0.4, 0.35)

		p["atk_buf"] = maxf(0.0, float(p.get("atk_buf", 0.0)) - dt)
		if (p["atk_req"] or p["atk_buf"] > 0.0) and p["cd"] <= 0.0:
			p["atk_buf"] = 0.0
			var wt := weapon_type(p)
			var wd: Dictionary = WEAPONS[wt]
			p["cd"] = float(wd["cd"]) * Foes.atk_wait(p) * Dual.cd_mult(self, p) / Attrs.speed_mult(p, bool(wd["ranged"])) / (FURY_HASTE if fury_full(p) else 1.0) / (1.0 + ev(p, "aspd") / 100.0) / (1.25 if float(p.get("haste_t", 0.0)) > 0.0 else 1.0) / (1.1 if float(p.get("wind_t", 0.0)) > 0.0 else 1.0)
			if float(p.get("aim_d", 0.0)) <= 0.0: _aim_help(p, wd)
			var eff_crit: float = minf(0.85, float(p["crit"]) + gear_stat(p, "crit") * 0.015 + float(wd["crit"]) + (gear_mod(p, "crit") + gpow(p, "Hood") + Attrs.val(p, "crit")) / 100.0)
			var is_crit := rng.randf() < eff_crit
			var base_dmg := float(p["atk"]) * float(wd["mult"]) * (crit_mult(p) if is_crit else 1.0)
			if wd["ranged"]:
				var ps := float(wd["pspd"])
				projectiles.append({
					"x": p["x"] + p["fx"] * 0.4, "y": p["y"] + p["fy"] * 0.4,
					"vx": p["fx"] * ps, "vy": p["fy"] * ps, "dmg": int(round(base_dmg)), "t": float(wd["life"]),
					"from_player": true, "pid": pid, "col": "heal" if p["cls"] == "Cleric" else "arc", "crit": is_crit, "wt": wt, "fury": float(wd["cd"])
				})
				if wt == "Throwing" and gpow(p, "Throwing") > 0 and rng.randi() % 100 < gpow(p, "Throwing"):
					for side in [-0.22, 0.22]:
						var knife: Dictionary = projectiles[-1].duplicate()
						var ka: float = Vector2(p["fx"], p["fy"]).angle() + float(side)
						knife["vx"] = cos(ka) * ps; knife["vy"] = sin(ka) * ps; knife.erase("fury")
						projectiles.append(knife)
				if gpow(p, "Quiver") > 0 and rng.randi() % 100 < gpow(p, "Quiver"):
					var second: Dictionary = projectiles[-1].duplicate()
					var sa := Vector2(p["fx"], p["fy"]).angle() + 0.18
					second["vx"] = cos(sa) * ps; second["vy"] = sin(sa) * ps; second.erase("n")
					projectiles.append(second)
			else:
				var landed := _melee_blow(p, pid, wt, wd, base_dmg * Dual.main_mult(self, p), is_crit, 0)
				if Dual.active(self, p): # 6.3.0 the off hand swings the other way
					var owt := str(Dual.off_weapon(p)["wt"])
					_off_blow = true
					landed += _melee_blow(p, pid, owt, WEAPONS[owt], float(p["atk"]) * Dual.off_mult(self, p) * (crit_mult(p) if is_crit else 1.0), is_crit, 1)
					_off_blow = false
				_gain_fury(p, float(wd["cd"]), landed, is_crit)
		p["atk_req"] = false

		for ii in range(items.size() - 1, -1, -1):
			var it: Dictionary = items[ii]
			if Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < 0.6:
				if it.has("o"):
					if Loot.take(self, p, pid, it): items.remove_at(ii)
					continue
				if it["k"] == "SC": # 6.5.0 a spell scroll: teaches whoever does not know it yet
					if Magic.take_scroll(self, p, it): items.remove_at(ii)
					continue
				if it.has("gf"): # 6.2.0 a gift left by a hero: the first one to walk over it
					if Loot.take_gift(self, p, pid, it): items.remove_at(ii)
					continue
				if it["k"] in ["P", "A", "K", "J", "H", "PT", "MK"]:
					continue # the Ghost Merchant, altars of pact and curse sigils wait for the door key
				if it["k"] == "Y":
					Pylons.activate(self, p, it); items.remove_at(ii); continue
				if it["k"] == "!": p["pot"] += 1; _spawn_float(p["x"], p["y"], "+1 POT", "ok")
				elif it["k"] == "B": _bless_party(p)
				elif it.get("mim", false): _wake_mimic(it)
				elif it["k"] == "C":
					Bounties.on_chest(self, it)
					Magic.maybe_scroll(self, Vector2(it["x"], it["y"]), 0.3 if it.get("sec", false) else 0.07)
					p["gold"] += it["v"]; _spawn_float(p["x"], p["y"], "+%dG" % it["v"], "gold")
					_drop_at = Vector2(it["x"], it["y"])
					_try_gear_drop(p, "vault" if it.get("sec", false) else "chest")
					_drop_at = Vector2.INF
				else: p["gold"] += it["v"]; _spawn_float(p["x"], p["y"], "+%dG" % it["v"], "gold")
				items.remove_at(ii)

		var pt_x := int(floor(p["x"])); var pt_y := int(floor(p["y"]))
		if _tile(pt_x, pt_y) == "^" and p["invuln"] <= 0.0:
			_damage_player(p, 2 + int(floor_num / 2), "Spike Trap")
		elif _tile(pt_x, pt_y) == "=" and p["dash_t"] <= 0.0 and int(time_s * 2.0) != int((time_s - dt) * 2.0):
			var lava_dmg: int = 1 + int(floor_num / 6)
			p["hp"] -= lava_dmg; p["flash"] = 0.12
			_spawn_float(p["x"], p["y"], "-%d %s" % [lava_dmg, liquid()], "err")
			if p["hp"] <= 0 and not _dbg_save(p):
				p["hp"] = 0; p["alive"] = false; log_line = "%s fell into the %s" % [p["name"], liquid().to_lower()]
				continue
		elif _tile(pt_x, pt_y) == "b":
			_set_tile(pt_x, pt_y, "B")
			_vis_key = ""
			_spawn_float(p["x"], p["y"], "BRAZIER LIT", "gold")
			pass
		elif _tile(pt_x, pt_y) == "&":
			_set_tile(pt_x, pt_y, ".")
			_activate_shrine(p)
		elif _tile(pt_x, pt_y) == "~":
			_set_tile(pt_x, pt_y, ".")
			if uses_fury(p):
				p["rage_t"] = 12.0 # a spring cannot give fury, so it gives strength
				_spawn_float(p["x"], p["y"], "RAGE!", "crit")
			else:
				p["mp"] = p["max_mp"]
				_spawn_float(p["x"], p["y"], "FULL MP!", "ok")
			log_line = "Arcane Spring. Damage +30%% for 12 s" if uses_fury(p) else "Arcane Spring. Mana restored"

		if not portals.is_empty(): _tick_portal(p)
		if Vector2(stairs.x - p["x"], stairs.y - p["y"]).length() < 0.5 and stairs_unlocked():
			Pacts.on_stairs(self)
			Bounties.on_stairs(self)
			floor_num += 1
			gen_floor()
			for oid in players.keys(): # Bottomless Flask
				var q: Dictionary = players[oid]
				if ev(q, "potfloor") > 0.0: q["pot"] = int(q["pot"]) + int(ev(q, "potfloor"))
			if goal_floor() > 0 and floor_num >= goal_floor() and not won: _win_run()
			return

	if prof_on: _pf("players")
	refresh_visibility()
	if prof_on: _pf("vis")
	_tick_enemies(dt)

## Support classes help whoever stands near, all the time
const AURA_R := 5.0
const AURAS := {"Cleric": ["Aura of Life", "Friends within 5 steps heal 1% of their life per second", "grace_t"],
	"Shaman": ["Aura of Wind", "Friends within 5 steps attack 10% faster", "wind_t"],
	"Paladin": ["Aura of Protection", "Friends within 5 steps take 10% less damage", "prot_t"]}
var _aura_t := 0.0
func _tick_auras(dt: float) -> void:
	_aura_t += dt
	if _aura_t < 0.5: return
	_aura_t = 0.0
	for p in players.values():
		if not p["alive"] or not AURAS.has(p["cls"]): continue
		for q in Spells._friends(self, Vector2(p["x"], p["y"]), AURA_R): q[AURAS[p["cls"]][2]] = 1.2
	if mutator == "Cursed": return
	for q in players.values(): # healing over time: 4% a second from Renew, 1% from the Cleric's aura
		var pct := (0.02 if float(q.get("renew_t", 0.0)) > 0.0 else 0.0) + (0.005 if float(q.get("grace_t", 0.0)) > 0.0 else 0.0)
		if pct <= 0.0 or not q["alive"]: continue
		var f := float(q.get("hot", 0.0)) + float(q["max_hp"]) * pct
		q["hot"] = f - int(f)
		if int(f) > 0 and int(q["hp"]) < int(q["max_hp"]):
			q["hp"] = mini(int(q["max_hp"]), int(q["hp"]) + int(f)); _soothe(q, int(f))

func _tick_totems(dt: float) -> void:
	for i in range(totems.size() - 1, -1, -1):
		var t: Dictionary = totems[i]
		if not is_safe and (not t.has("mhp") or t.get("fade", false)): t["t"] = float(t["t"]) - dt # summons rest in the sanctuaries; school summons fade even for a Summoner (6.5.0)
		t["cd"] = maxf(0.0, float(t["cd"]) - dt)
		if t["t"] <= 0.0 or not players.has(t["pid"]) or (t.has("mhp") and int(t["hp"]) <= 0):
			if t.has("mhp") and int(t["hp"]) <= 0: _spawn_float(t["x"], t["y"] - 0.4, "SLAIN", "err")
			totems.remove_at(i); continue
		if t.get("kind", "") == "skel":
			_tick_skeleton(t, i, dt); continue
		if t.get("kind", "") in ["holy", "trap", "rain", "storm", "frost", "stormt", "fire", "toxic", "bones"]:
			if _tick_ground(t): totems.remove_at(i)
			continue
		if t["cd"] > 0.0: continue
		var best: Dictionary = {}; var bd := 6.0
		for e in enemies:
			var d := Vector2(e["x"] - t["x"], e["y"] - t["y"]).length()
			if d < bd and has_los(t["x"], t["y"], e["x"], e["y"]): bd = d; best = e
		if best.is_empty(): continue
		t["cd"] = 0.7
		var dir := Vector2(best["x"] - t["x"], best["y"] - t["y"]).normalized()
		projectiles.append({"x": t["x"], "y": t["y"], "vx": dir.x * 6.0, "vy": dir.y * 6.0, "dmg": t["dmg"], "t": 1.3, "from_player": true, "mn": true, "pid": t["pid"], "col": "spirit"})
		# Totems also mend and strengthen the heroes nearby
		var mend := 0.015 * float(t.get("m", 1.0))
		for q in Spells._friends(self, Vector2(t["x"], t["y"]), float(t.get("r", TOTEM_R))):
			q["spirit_t"] = maxf(float(q.get("spirit_t", 0.0)), 1.5)
			if int(q["hp"]) < int(q["max_hp"]):
				q["hp"] = mini(int(q["max_hp"]), int(q["hp"]) + maxi(1, int(q["max_hp"] * mend)))
				_soothe(q, maxi(1, int(q["max_hp"] * mend)))

# Spell ground: holy circles, snare traps and rains of arrows. True = it is used up.
func _tick_ground(t: Dictionary) -> bool:
	if not players.has(t["pid"]) or (float(t["cd"]) > 0.0 and str(t["kind"]) not in ["holy", "storm", "bones"]): return false
	var p: Dictionary = players[t["pid"]]
	var c := Vector2(t["x"], t["y"])
	match str(t["kind"]):
		"trap": # it blows up under the first one and holds everyone near (5.24.0)
			for e in enemies:
				if c.distance_to(Vector2(e["x"], e["y"])) < 0.8 and str(e.get("ai", "")) != "phase":
					var tr := float(t.get("r", 1.0))
					slashes.append({"x": c.x, "y": c.y, "t": 0.35, "crit": true, "rad": tr})
					_spawn_float(c.x, c.y - 0.4, "SNARED!", "gold")
					for o in Spells._around(self, c, tr):
						Spells._stun(o, float(t.get("st", 2.2)))
						Spells._hit(self, p, o, int(t["dmg"]), (Vector2(o["x"], o["y"]) - c).normalized())
					return true
		"holy":
			# The circle walks with its caster. A saved one from before has no radius of its own
			c = Vector2(p["x"], p["y"]); t["x"] = c.x; t["y"] = c.y
			if float(t["cd"]) > 0.0: return false
			t["cd"] = 0.5
			var hr := float(t.get("r", 3.5))
			for e in Spells._around(self, c, hr): Spells._hit(self, p, e, int(t["dmg"]), Vector2.ZERO)
			_healer = p
			for q in Spells._friends(self, c, hr):
				q["ward_t"] = maxf(float(q.get("ward_t", 0.0)), 1.0)
				if int(q["hp"]) < int(q["max_hp"]): _heal_hero(q, maxi(1, int(q["max_hp"] * 0.03 * float(t.get("m", 1.0)))))
			_healer = {}
		"storm": # Bladestorm follows its warrior
			c = Vector2(p["x"], p["y"]); t["x"] = c.x; t["y"] = c.y
			if float(t["cd"]) > 0.0: return false
			t["cd"] = 0.3
			slashes.append({"x": c.x, "y": c.y, "t": 0.2, "crit": false, "rad": 1.8})
			for e in Spells._around(self, c, float(t.get("r", 1.9))): Spells._hit(self, p, e, int(t["dmg"]), (Vector2(e["x"], e["y"]) - c).normalized())
		"frost": # Blizzard
			t["cd"] = 0.4
			var fa := Vector2.from_angle(rng.randf() * TAU) * rng.randf() * 2.6
			slashes.append({"x": c.x + fa.x, "y": c.y + fa.y, "t": 0.25, "crit": false, "rad": 0.6, "ice": true})
			for e in Spells._around(self, c, float(t.get("r", 3.2))):
				Spells._slow(e, 1.0)
				if rng.randf() < 0.15: Spells._stun(e, 0.8, true)
				Spells._hit(self, p, e, int(t["dmg"]), Vector2.ZERO)
		"stormt": # Storm Totem: lightning to the 2 nearest enemies
			t["cd"] = 0.5
			for q in Spells._friends(self, c, float(t.get("r", 5.0))): q["haste_t"] = maxf(float(q.get("haste_t", 0.0)), 1.5)
			var near: Array = Spells._around(self, c, 6.0)
			near.sort_custom(func(a, b): return c.distance_squared_to(Vector2(a["x"], a["y"])) < c.distance_squared_to(Vector2(b["x"], b["y"])))
			for k in mini(2, near.size()):
				var e: Dictionary = near[k]
				slashes.append({"x": e["x"], "y": e["y"], "t": 0.22, "crit": true, "rad": 0.6, "bx": c.x, "by": c.y - 0.5})
				Spells._stun(e, 0.3)
				Spells._hit(self, p, e, int(t["dmg"]), Vector2.ZERO)
		"fire": # Flame Wave, Meteor craters, Explosive Arrow, Meteor Shower
			t["cd"] = 0.5
			_ground_src = 2 if t.get("nu", false) else 1
			for e in Spells._around(self, c, float(t.get("r", 1.0))):
				ignite(e, p, 1.5, 0.25)
				Spells._hit(self, p, e, int(t["dmg"]), Vector2.ZERO)
			_ground_src = 0
		"toxic": # Smoke Bomb
			t["cd"] = 0.5
			_ground_src = 1
			for e in Spells._around(self, c, float(t.get("r", 2.4))):
				envenom(e, p, 2.5, 0.5 * float(t.get("pm", 1.0)))
				Spells._hit(self, p, e, int(t["dmg"]), Vector2.ZERO)
			_ground_src = 0
		"bones": # Bone Shield: bones spin around the Summoner
			c = Vector2(p["x"], p["y"]); t["x"] = c.x; t["y"] = c.y
			if float(t["cd"]) > 0.0: return false
			t["cd"] = 0.4
			_ground_src = 1
			for e in Spells._around(self, c, float(t.get("r", 1.9))): Spells._hit(self, p, e, int(t["dmg"]), (Vector2(e["x"], e["y"]) - c).normalized())
			_ground_src = 0
		"rain":
			t["cd"] = 0.3
			var a := Vector2.from_angle(rng.randf() * TAU) * rng.randf() * float(t.get("r", 1.9)) * 0.85
			slashes.append({"x": c.x + a.x, "y": c.y + a.y, "t": 0.18, "crit": false, "rad": 0.45, "wt": "Bow"})
			_ground_src = 2 if t.get("nu", false) else 0
			for e in Spells._around(self, c, float(t.get("r", 1.9))): Spells._hit(self, p, e, int(t["dmg"]), Vector2.ZERO)
			_ground_src = 0
	return false

# Summoner skeleton: fights the nearest visible enemy, otherwise follows its hero.
# Its hits stagger normal enemies (they attack later); bosses ignore that.
const SKEL_MAX := 6
const SKEL_LIFE := 30.0
## Summoner minions never fade with time: they only have life (share of the summoner's max life).
## They mend in the sanctuaries; killing them costs the summoner a lot of mana to raise them again.
const MINION_HP := {"skel": 0.45, "army": 0.35, "archer": 0.35, "golem": 1.3, "demon": 2.0,
	"fgolem": 1.0, "igolem": 1.2, "sprite": 0.4, "plague": 0.7, "dead": 0.8, "imp": 0.5, "seraph": 0.5} # 6.5.0 school summons
## The Summoner's demon (5.24.0): twice the life and damage it had, a bigger body, and it roars
## every few seconds so the monsters around leave the heroes and go for it
const DEMON_ROAR_EVERY := 5.0
const DEMON_ROAR_R := 5.5
const DEMON_ROAR_T := 3.5
func minion_body(p: Dictionary, mk: String, m: float, t: Dictionary) -> Dictionary:
	if str(p.get("cls", "")) != "Summoner": return t
	var hp := maxi(5, int(float(p["max_hp"]) * float(MINION_HP.get(mk, 0.4)) * m * (1.0 + gpow(p, "Phylactery") / 100.0)))
	t["hp"] = hp; t["mhp"] = hp; t["t"] = 99.0; t["life"] = 99.0 # time never runs out
	return t

## Monsters hit the Summoner's minions that stand next to them
func _hurt_minion(t: Dictionary, raw: int, by: String) -> void:
	var d := maxi(1, int(raw * 0.8))
	t["hp"] = int(t["hp"]) - d
	t["hit_t"] = 0.2
	if not t.has("fid"): _fid += 1; t["fid"] = _fid # a crowd beating one skeleton shows one growing number (5.25.0)
	_spawn_float(t["x"], t["y"] - 0.3, "-%d" % d, "err", (1 << 41) + int(t["fid"]))
	if int(t["hp"]) <= 0: pass

var _bodies: Array = [] ## minions that can be hurt, refreshed every tick
var _gold_at := {} ## host: "pid|x|y" -> that hero's gold pile on that tile (Loot.drop joins new gold into it)
var _fid := 0 ## host: last number given to a minion so its damage numbers join like a monster's
## 0 a blow or spell, 1 burning ground or a cloud (charges the ultimate slowly), 2 ground left by an ultimate (charges nothing)
var _ground_src := 0
func _minion_in_reach(e: Dictionary, reach: float) -> Dictionary:
	var best: Dictionary = {}; var bd := reach
	for t in _bodies:
		if int(t["hp"]) <= 0: continue
		var d := Vector2(float(t["x"]) - float(e["x"]), float(t["y"]) - float(e["y"])).length()
		if d < bd: bd = d; best = t
	return best
const ARMY_MAX := 6     ## skeletons of the ultimate, they count apart
const TOTEM_R := 3.5    ## how far a Spirit Totem mends and strengthens
## Minion kinds: speed, reach, attack wait, how far it looks for enemies
const MINIONS := {
	"skel": {"spd": 4.0, "reach": 0.95, "cd": 0.75, "see": 6.0},
	"archer": {"spd": 3.6, "reach": 6.0, "cd": 1.0, "see": 7.0},
	"golem": {"spd": 2.6, "reach": 1.2, "cd": 1.4, "see": 6.0},
	"wolf": {"spd": 6.2, "reach": 0.9, "cd": 0.5, "see": 7.0},
	"demon": {"spd": 3.8, "reach": 1.5, "cd": 0.9, "see": 7.5},
	# 6.5.0 the summons of the magic schools (magic.gd SUMMON_MK); Magic.touch puts their school on every blow
	"fgolem": {"spd": 2.8, "reach": 1.2, "cd": 1.3, "see": 6.0, "sch": "fire"},
	"igolem": {"spd": 2.6, "reach": 1.2, "cd": 1.4, "see": 6.0, "sch": "ice"},
	"sprite": {"spd": 4.4, "reach": 5.5, "cd": 0.8, "see": 7.0, "sch": "storm"},
	"plague": {"spd": 4.0, "reach": 0.95, "cd": 0.7, "see": 6.5, "sch": "poison"},
	"dead": {"spd": 3.6, "reach": 1.0, "cd": 0.8, "see": 6.5, "sch": "necro"},
	"imp": {"spd": 4.0, "reach": 5.0, "cd": 1.0, "see": 7.0, "sch": "demon"},
	"seraph": {"spd": 4.2, "reach": 5.5, "cd": 0.9, "see": 7.0, "sch": "holy"},
}
func _demon_roar(t: Dictionary, dt: float) -> void:
	if not t.has("did"): t["did"] = rng.randi() % 1000000 + 1
	t["roar"] = float(t.get("roar", 1.0)) - dt
	if float(t["roar"]) > 0.0: return
	var n := 0
	for e in enemies:
		if Vector2(e["x"] - t["x"], e["y"] - t["y"]).length() > DEMON_ROAR_R or str(e.get("ai", "")) == "flee": continue
		if not has_los(t["x"], t["y"], e["x"], e["y"]): continue
		var lord: bool = e["k"] == "B" and int(e.get("bk", 0)) >= VOID_WARDEN
		e["dtn"] = int(t["did"]); e["dtn_t"] = DEMON_ROAR_T * (0.3 if lord else (0.6 if e["k"] == "B" else 1.0))
		e["state"] = "CHASE"; e["zz"] = false
		n += 1
	t["roar"] = DEMON_ROAR_EVERY if n > 0 else 1.0
	if n > 0:
		slashes.append({"x": t["x"], "y": t["y"], "t": 0.5, "crit": false, "rad": DEMON_ROAR_R, "taunt": true, "fire": true})
		_spawn_float(t["x"], t["y"] - 0.9, "ROAR! x%d" % n, "crit")

## A monster the demon roared at walks to it and claws it. True = it spent its turn on the demon
func _chase_demon(e: Dictionary, dt: float) -> bool:
	e["dtn_t"] = float(e["dtn_t"]) - dt
	var dm: Dictionary = {}
	for b in _bodies:
		if int(b.get("did", -1)) == int(e.get("dtn", 0)) and int(b["hp"]) > 0: dm = b; break
	if dm.is_empty() or float(e.get("tnt_t", 0.0)) > 0.0: e["dtn_t"] = 0.0; return false
	var to := Vector2(dm["x"] - e["x"], dm["y"] - e["y"])
	var d := to.length()
	if d > 11.0: e["dtn_t"] = 0.0; return false
	if d > 0.9:
		_move_enemy(e, to / maxf(0.01, d), dt)
	elif float(e["cd"]) <= 0.0:
		e["cd"] = 0.95
		_hurt_minion(dm, int(e["atk"]), str(e["name"]))
	return true

func _tick_skeleton(t: Dictionary, idx: int, dt: float) -> void:
	var p: Dictionary = players[t["pid"]]
	t["hit_t"] = maxf(0.0, float(t.get("hit_t", 0.0)) - dt)
	if not p["alive"]: return
	var mk := str(t.get("mk", "skel"))
	var md: Dictionary = MINIONS.get(mk, MINIONS["skel"])
	if mk == "demon" and not t.get("merc", false): _demon_roar(t, dt)
	var best := -1; var bd: float = md["see"]
	for ei in enemies.size():
		var e: Dictionary = enemies[ei]
		var d := Vector2(e["x"] - t["x"], e["y"] - t["y"]).length()
		if d < bd and has_los(t["x"], t["y"], e["x"], e["y"]): bd = d; best = ei
	var pos := Vector2(t["x"], t["y"])
	var hero := Vector2(p["x"], p["y"])
	var dist := pos.distance_to(hero)
	if dist > 9.0 or (best < 0 and dist > 4.0 and not has_los(t["x"], t["y"], p["x"], p["y"])):
		t["x"] = p["x"]; t["y"] = p["y"] # lost behind walls: reappear next to the hero
		return
	var goal := pos
	if best >= 0:
		var e: Dictionary = enemies[best]
		var to_e := Vector2(e["x"] - t["x"], e["y"] - t["y"])
		if bd < float(md["reach"]) or (mk == "demon" and bd < 5.0 and float(t["cd"]) <= 0.0):
			if float(t["cd"]) <= 0.0:
				t["cd"] = float(md["cd"]); t["hit_t"] = 0.2
				var dir := to_e.normalized()
				match mk:
					"archer":
						projectiles.append({"x": t["x"], "y": t["y"], "vx": dir.x * 9.0, "vy": dir.y * 9.0, "dmg": int(t["dmg"]), "t": 1.0, "from_player": true, "mn": true, "pid": t["pid"], "col": "arc", "wt": "Bow"})
					"golem", "fgolem", "igolem": # crushes all around and stuns
						var gs := str(md.get("sch", ""))
						slashes.append({"x": t["x"] + dir.x * 0.6, "y": t["y"] + dir.y * 0.6, "t": 0.3, "crit": true, "rad": 1.6, "fire": gs == "fire", "ice": gs == "ice"})
						for o in Spells._around(self, pos + dir * 0.6, 1.6):
							Spells._stun(o, 0.6 if gs != "ice" else 1.0, gs == "ice")
							if gs != "": Magic.touch(self, p, o, gs, int(t["dmg"]))
							Spells._hit(self, p, o, int(t["dmg"]), (Vector2(o["x"], o["y"]) - pos).normalized())
					"sprite", "imp", "seraph": # 6.5.0 school summons that shoot their school
						var gs := str(md["sch"])
						projectiles.append({"x": t["x"], "y": t["y"], "vx": dir.x * 8.5, "vy": dir.y * 8.5, "dmg": int(t["dmg"]), "t": 1.0, "from_player": true, "mn": true, "pid": t["pid"], "col": Magic.BOLT_COL[gs], "el": gs, "crit": true})
					"demon":
						if bd > 1.3: # a fireball from afar
							projectiles.append({"x": t["x"], "y": t["y"], "vx": dir.x * 7.5, "vy": dir.y * 7.5, "dmg": int(t["dmg"]), "t": 1.0, "from_player": true, "mn": true, "pid": t["pid"], "col": "fire", "crit": true})
						else:
							slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": true, "rad": 1.8, "fire": true})
							for o in Spells._around(self, Vector2(e["x"], e["y"]), 1.8):
								ignite(o, p, 3.0, 0.5); Spells._hit(self, p, o, int(t["dmg"]), dir)
					_:
						slashes.append({"x": e["x"], "y": e["y"], "t": 0.12, "crit": false, "rad": 0.5})
						if e["k"] != "B" and not no_knockback(e): e["cd"] = maxf(float(e.get("cd", 0.0)), 0.45)
						if mk == "wolf": Spells._slow(e, 1.2)
						if md.has("sch"): Magic.touch(self, p, e, str(md["sch"]), int(t["dmg"])) # plague beast, dead knight
						if best < enemies.size() and is_same(enemies[best], e): _hit_enemy(p, best, int(t["dmg"]), false, dir)
			if mk != "demon" or bd < 1.5: return
		goal = Vector2(e["x"], e["y"])
		if mk in ["archer", "sprite", "imp", "seraph"] and bd < 3.0: goal = pos - to_e # keeps its distance
	else:
		goal = hero + Vector2.from_angle(float(idx) * 2.1 + 0.6) * 1.2
		if not _can_stand(goal.x, goal.y): goal = hero
		if pos.distance_to(goal) < 0.25: return
	var mv := (goal - pos).normalized() * float(md["spd"]) * dt
	if _can_stand(pos.x + mv.x, pos.y): t["x"] = pos.x + mv.x
	if _can_stand(t["x"], pos.y + mv.y): t["y"] = pos.y + mv.y

# Co-op: stand next to a downed ally for 2.5 s to revive them.
# If the whole party (2+ heroes) is down, the floor restarts after 4 s instead of hanging forever.
var wipe_t := 0.0
func _tick_downed(dt: float) -> bool:
	if players.is_empty(): return false
	var any_alive := false
	for pid in players.keys():
		if players[pid]["alive"]: any_alive = true; break
	if not any_alive:
		if players.size() < 2: return false
		wipe_t += dt
		if wipe_t >= 4.0:
			wipe_t = 0.0
			for pid in players.keys():
				var q: Dictionary = players[pid]
				q["gold"] = int(q["gold"] * 0.8)
			gen_floor()
			log_line = "The party fell. Floor %d starts over, 20%% of the gold is lost" % floor_num
			return true
		return false
	wipe_t = 0.0
	for pid in players.keys():
		var d: Dictionary = players[pid]
		if d["alive"]: continue
		var helper := ""
		for oid in players.keys():
			var o: Dictionary = players[oid]
			if o["alive"] and Vector2(o["x"] - d["x"], o["y"] - d["y"]).length() < 1.3:
				helper = oid; break
		if helper == "":
			d["rev_t"] = 0.0; continue
		var hq: Dictionary = players[helper]
		d["rev_t"] = float(d.get("rev_t", 0.0)) + dt * (1.0 + maxf(ev(hq, "revive"), ev(d, "revive")) / 100.0)
		if d["rev_t"] >= 2.5:
			d["rev_t"] = 0.0; d["alive"] = true
			d["hp"] = max(1, int(d["max_hp"] * minf(1.0, 0.4 + maxf(ev(hq, "revhp"), ev(d, "revhp")) / 100.0))); d["invuln"] = 1.5
			d["doom_t"] = 0.0; d["poison_t"] = 0.0; d["slow_t"] = 0.0
			_spawn_float(d["x"], d["y"], "REVIVED!", "ok")
			log_line = "%s revived %s" % [players[helper]["name"], d["name"]]
	return false

# Keyboard only: the blow turns to the closest enemy ahead, or to one that is right next to the hero
func _aim_help(p: Dictionary, wd: Dictionary) -> void:
	var reach := 7.0 if wd["ranged"] else float(wd["reach"]) + float(wd["rad"])
	var face := Vector2(p["fx"], p["fy"]); var bd := reach; var best := face
	for e in enemies:
		var v := Vector2(e["x"] - p["x"], e["y"] - p["y"])
		if v.length() < bd and v.length() > 0.05 and (v.length() < 1.4 or face.dot(v.normalized()) > 0.6) and has_los(p["x"], p["y"], e["x"], e["y"]):
			bd = v.length(); best = v.normalized()
	p["fx"] = best.x; p["fy"] = best.y

func skill_cost(p: Dictionary) -> float:
	var lvc := 1.0 + float(p.get("lv", 1)) * 0.02 if str(p["cls"]) == "Summoner" else 1.0 # raising the dead stays costly
	return float(CLASSES.get(p["cls"], CLASSES["Warrior"])["mp_cost"]) * lvc * (1.0 - gpow(p, "Hat") / 100.0) * (1.0 - ev(p, "mpcost") / 100.0) * ab_c(p, 0)

func _cast_class_skill(pid: String, p: Dictionary) -> void:
	if Muts.silenced(self, p): return
	var cost := skill_cost(p)
	if float(p["mp"]) < cost:
		if uses_fury(p): _spawn_float(p["x"], p["y"] - 0.6, "NO FURY", "err"); p["skill_cd"] = 0.3
		return
	p["mp"] -= cost
	echo_refund(p, cost)
	p["skill_cd"] = skill_wait(p)
	_healer = p
	_class_skill(pid, p)
	_healer = {}

func _class_skill(pid: String, p: Dictionary) -> void:
	var up := ab_up(p, 0)
	var m := ab_m(p, 0); var area := ab_a(p, 0); var long := ab_t(p, 0); var more := ab_more_of(up)
	var hwide := 1.0 + 0.3 * aug_n(p, 0, "wide"); var hfierce := 1.0 + 0.3 * aug_n(p, 0, "fierce") # Empowers on healers
	match p["cls"]:
		"Warrior":
			slashes.append({"x": p["x"], "y": p["y"], "t": 0.22, "crit": true, "rad": 1.85 * area})
			for ei in range(enemies.size() - 1, -1, -1):
				var e: Dictionary = enemies[ei]
				var d := Vector2(e["x"] - p["x"], e["y"] - p["y"])
				if d.length() <= 1.85 * area and has_los(p["x"], p["y"], e["x"], e["y"]):
					_hit_enemy(p, ei, int(p["atk"] * 2.2 * m), true, d.normalized())
			taunt_area(pid, up, 4.0 * long)
			pass
		"Rogue":
			p["dash_t"] = 0.22; p["invuln"] = 0.35; p["ddx"] = p["fx"]; p["ddy"] = p["fy"]
			var hp2 := Spells._reach(self, Vector2(p["x"], p["y"]), Vector2(p["fx"], p["fy"]).normalized(), 1.1)
			var hx: float = hp2.x; var hy: float = hp2.y
			slashes.append({"x": hx, "y": hy, "t": 0.18, "crit": true, "rad": 1.3 * area})
			for ei in range(enemies.size() - 1, -1, -1):
				if Vector2(enemies[ei]["x"] - hx, enemies[ei]["y"] - hy).length() <= 1.3 * area and has_los(p["x"], p["y"], enemies[ei]["x"], enemies[ei]["y"]):
					envenom(enemies[ei], p, 4.0, 0.6 * m)
					_hit_enemy(p, ei, int(p["atk"] * 4 * m), true, Vector2(p["fx"], p["fy"]))
			pass
		"Mage":
			var bolts := 6 + up
			for k in bolts:
				var ang := k * TAU / bolts
				projectiles.append({
					"x": p["x"], "y": p["y"], "vx": cos(ang) * 6.0, "vy": sin(ang) * 6.0,
					"dmg": int(p["atk"] * 1.8 * m) + 2, "t": 1.1, "from_player": true, "pid": pid, "col": "arc"
				})
			pass
		"Paladin":
			var heal: int = maxi(6 + int(p["lv"]) * 2, int(p["max_hp"] * 0.15))
			heal = int(heal * m)
			p["hp"] = min(p["max_hp"], p["hp"] + heal)
			p["invuln"] = 2.0 * long; taunt_area(pid, up, 4.0 * long)
			slashes.append({"x": p["x"], "y": p["y"], "t": 0.4, "crit": false, "rad": 6.0 * area, "heal": true})
			for qid in players.keys():
				var q: Dictionary = players[qid]
				if qid != pid and Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() < 6.0 * area:
					_heal_hero(q, int(heal / 2))
					if q["alive"]: q["ward_t"] = maxf(float(q.get("ward_t", 0.0)), 4.0 * long)
			_spawn_float(p["x"], p["y"], "AEGIS +%d" % heal, "ok")
			pass
		"Cleric":
			for qid in players.keys():
				var q: Dictionary = players[qid]
				if Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() > 8.0 * heal_area(p, up) * hwide: continue
				_heal_hero(q, int(maxi(6 + int(p["lv"]) * 2, int(q["max_hp"] * 0.22)) * heal_pow(p, up) * hfierce * (1.0 + gpow(p, "Relic") / 100.0)))
				if q["alive"]:
					q["poison_t"] = 0.0; q["slow_t"] = 0.0
					q["renew_t"] = maxf(float(q.get("renew_t", 0.0)), 4.0 * long)
			slashes.append({"x": p["x"], "y": p["y"], "t": 0.45, "crit": false, "rad": 8.0 * heal_area(p, up) * hwide, "heal": true})
			pass
		"Shaman":
			# Max 2 Spirit Totems per Shaman: the oldest one fades when a third is planted. The others never count
			var mine := totems.filter(func(t): return t["pid"] == pid and t.get("kind", "") == "" and not t.get("army", false))
			if mine.size() >= 2 + more: totems.erase(mine[0])
			totems.append({"x": p["x"] + p["fx"] * 0.6, "y": p["y"] + p["fy"] * 0.6, "t": 8.0 * long * (1.0 + gpow(p, "Fetish") / 100.0), "cd": 0.0, "pid": pid, "dmg": int(p["atk"] * m) + 1, "r": TOTEM_R * heal_area(p, up) * hwide, "m": heal_pow(p, up) * hfierce})
			p["hp"] = min(p["max_hp"], p["hp"] + 3 + int(p["lv"]))
			_spawn_float(p["x"], p["y"], "TOTEM!", "ok")
			pass
		"Summoner":
			# Over the limit the oldest skeleton of this skill crumbles. No other minion is ever touched
			var bones := totems.filter(func(t): return t["pid"] == pid and t.get("kind", "") == "skel" and str(t.get("mk", "skel")) == "skel" and not t.get("army", false) and not t.get("merc", false))
			if bones.size() >= SKEL_MAX + more: totems.erase(bones[0])
			var sx: float = p["x"] + p["fx"] * 0.6; var sy: float = p["y"] + p["fy"] * 0.6
			if not _can_stand(sx, sy): sx = p["x"]; sy = p["y"]
			totems.append(minion_body(p, "skel", m, {"kind": "skel", "x": sx, "y": sy, "t": SKEL_LIFE * long, "life": SKEL_LIFE * long, "cd": 0.3, "hit_t": 0.0, "pid": pid, "dmg": maxi(2, int(p["atk"] * 0.7 * m * (1.0 + gpow(p, "Phylactery") / 100.0)))}))
			_spawn_float(sx, sy, "RISE!", "ok")
			pass
		"Ranger":
			var base_a := Vector2(p["fx"], p["fy"]).angle()
			for s in ([-0.22, 0.0, 0.22] if up < 4 else [-0.36, -0.18, 0.0, 0.18, 0.36]):
				var a: float = base_a + float(s)
				projectiles.append({
					"x": p["x"], "y": p["y"], "vx": cos(a) * 7.8, "vy": sin(a) * 7.8,
					"dmg": int(p["atk"] * 2.4 * m) + 2, "t": 1.3, "from_player": true, "pid": pid, "col": "arc", "wt": "Bow"
				})
			pass

# Ultimate: fills with hits and kills, kept between floors, spent all at once (key F)
func _charge_ult(p: Dictionary, amount: int) -> void:
	var before := int(p.get("ult", 0))
	var reso := Items.item_power(p["gear"]["ring"], "ring") + ev(p, "ult") + 30.0 * aug_n(p, 6, "quick") # Quick Empower on the ultimate
	if reso > 0: # whole points now, the rest is kept for the next hit
		var f := float(p.get("ult_f", 0.0)) + amount * reso / 100.0
		amount += int(f); p["ult_f"] = f - int(f)
	p["ult"] = mini(ULT_MAX, before + amount)
	if before < ULT_MAX and int(p["ult"]) >= ULT_MAX:
		_spawn_float(p["x"], p["y"] - 0.8, "ULTIMATE READY!", "crit")

func cast_spell(pid: String, i: int) -> bool:
	if players.has(pid) and players[pid]["alive"] and not is_safe and Muts.silenced(self, players[pid]): return false
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	if i >= 5 and i < 8: # 6.5.0 the staff keys
		var ss := Magic.staff_spells(Magic.held_staff(p))
		return i - 5 < ss.size() and Magic.cast(self, pid, str(ss[i - 5]), true)
	var sl := Magic.slot(p, i)
	if sl == "-": return false # an empty key
	if sl != "": return Magic.cast(self, pid, sl, false) # a school spell on this key
	return Spells.cast(self, pid, i)

## 6.5.0 what a spell key holds: key * 64 + Magic.ORDER index, or Magic.CLASS_SPELL / Magic.EMPTY
func set_spell_slot(pid: String, code: int) -> bool:
	return players.has(pid) and Magic.set_slot(players[pid], code)

func cast_ult(pid: String) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	if not p["alive"] or is_safe or int(p.get("ult", 0)) < ULT_MAX: return false
	if Muts.silenced(self, p): return false
	var uname: String = ULTS.get(p["cls"], "Earthsplitter")
	var up := ab_up(p, 6)
	var m := ab_m(p, 6); var area := ab_a(p, 6); var long := ab_t(p, 6); var more := ab_more_of(up)
	_spawn_float(p["x"], p["y"] - 0.8, uname.to_upper() + "!", "crit")
	match p["cls"]:
		"Rogue":
			p["invuln"] = maxf(float(p["invuln"]), 1.5)
			_ult_strike(p, 5.5 * area, 3.5 * m, 10 + more * 2, false)
			for e in enemies: # and the blades were poisoned
				if Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() <= 5.5 * area: envenom(e, p, 6.0 * long, 1.0 * m)
		"Mage": # meteors on the closest enemies, each leaves burning ground
			var found: Array = []
			for e in enemies:
				var d := Vector2(e["x"] - p["x"], e["y"] - p["y"]).length()
				if d <= 7.5 * area and has_los(p["x"], p["y"], e["x"], e["y"]): found.append([d, Vector2(e["x"], e["y"])])
			found.sort_custom(func(a, b): return a[0] < b[0])
			for f in found.slice(0, 8 + more * 2):
				var spot: Vector2 = f[1]
				slashes.append({"x": spot.x, "y": spot.y, "t": 0.45, "crit": true, "rad": 1.6 * area, "fire": true})
				for o in Spells._around(self, spot, 1.6 * area):
					ignite(o, p, 3.0, 0.5 * m)
					Spells._hit(self, p, o, int(p["atk"] * 2.2 * m), (Vector2(o["x"], o["y"]) - spot).normalized())
				var fl: Dictionary = Spells._ground(self, pid, spot, "fire", 6.0 * long, maxi(1, int(p["atk"] * 0.5 * m)), 1.4 * area)
				fl["nu"] = true # the ultimate's own fire never charges the next one
		"Cleric":
			for qid in players.keys():
				var q: Dictionary = players[qid]
				q["alive"] = true; q["rev_t"] = 0.0; q["hp"] = q["max_hp"]
				q["invuln"] = maxf(float(q["invuln"]), 2.0 * long)
				q["poison_t"] = 0.0; q["slow_t"] = 0.0; q["doom_t"] = 0.0
				q["renew_t"] = 8.0 * long; q["rage_t"] = maxf(float(q.get("rage_t", 0.0)), 8.0 * long)
			_ult_strike(p, 4.0 * area, 1.5 * m, 99, true)
		"Paladin":
			for qid in players.keys():
				var q: Dictionary = players[qid]
				if not q["alive"]:
					q["alive"] = true; q["hp"] = 0; q["rev_t"] = 0.0
				q["hp"] = mini(int(q["max_hp"]), int(q["hp"]) + int(q["max_hp"] * 0.6 * m))
				q["invuln"] = maxf(float(q["invuln"]), 3.0 * long); q["ward_t"] = 10.0 * long
				q["poison_t"] = 0.0; q["slow_t"] = 0.0; q["doom_t"] = 0.0
			_ult_strike(p, 3.0 * area, 1.5 * m, 99, true)
		"Ranger":
			for k in 24:
				var a := k * TAU / 24.0
				projectiles.append({"x": p["x"], "y": p["y"], "vx": cos(a) * 8.0, "vy": sin(a) * 8.0,
					"dmg": int(p["atk"] * 2.0 * m), "t": 1.3, "from_player": true, "pid": pid, "col": "arc", "crit": true, "wt": "Bow"})
			# then a storm of arrows keeps falling around where you stood
			var storm: Dictionary = Spells._ground(self, pid, Vector2(p["x"], p["y"]), "rain", 6.0 * long, maxi(1, int(p["atk"] * 1.2 * m)), 4.0 * area)
			storm["nu"] = true # the ultimate's own rain never charges the next one
		"Shaman":
			for k in 4:
				var tp := Vector2(p["x"], p["y"]) + Vector2.from_angle(k * TAU / 4.0) * 1.3
				if not _can_stand(tp.x, tp.y): tp = Vector2(p["x"], p["y"])
				totems.append({"x": tp.x, "y": tp.y, "t": 10.0 * long, "cd": k * 0.15, "pid": pid, "dmg": int(p["atk"] * 1.5 * m) + 1, "army": true, "r": TOTEM_R * area, "m": m})
		"Summoner":
			totems = totems.filter(func(t): return t["pid"] != pid or not t.get("army", false)) # only the last army goes
			for k in ARMY_MAX + more * 2:
				var sp := Vector2(p["x"], p["y"]) + Vector2.from_angle(k * TAU / (ARMY_MAX + more * 2.0)) * 1.0
				if not _can_stand(sp.x, sp.y): sp = Vector2(p["x"], p["y"])
				totems.append(minion_body(p, "army", m, {"kind": "skel", "x": sp.x, "y": sp.y, "t": SKEL_LIFE * long, "life": SKEL_LIFE * long, "cd": k * 0.1, "hit_t": 0.0, "pid": pid, "dmg": maxi(3, int(p["atk"] * 1.1 * m)), "army": true}))
		_:
			slashes.append({"x": p["x"], "y": p["y"], "t": 0.3, "crit": true, "rad": 4.0})
			_ult_strike(p, 3.4 * area, 3.0 * m, 99, true)
	p["ult"] = 0 # after the hits, so an ultimate never recharges itself
	pass
	return true

# Hits the nearest visible enemies around the hero. need_los false = also around corners
func _ult_strike(p: Dictionary, rad: float, mult: float, max_hits: int, need_los: bool) -> void:
	var found: Array = []
	for e in enemies:
		var d := Vector2(e["x"] - p["x"], e["y"] - p["y"]).length()
		if d <= rad and (not need_los or has_los(p["x"], p["y"], e["x"], e["y"])): found.append([d, e])
	found.sort_custom(func(a, b): return a[0] < b[0])
	for f in found.slice(0, max_hits):
		var e: Dictionary = f[1]
		var ei := enemies.find(e)
		if ei < 0: continue
		slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": true, "rad": 1.4})
		_hit_enemy(p, ei, int(p["atk"] * mult), true, Vector2(e["x"] - p["x"], e["y"] - p["y"]).normalized())

## Heavy and medium armor give life (Arms WEIGHT_FX). Kept in "arm_hp" so a change of armor moves max life
## by the difference, like the Eternal Talents do.
func _armor_life(p: Dictionary) -> void:
	var had := int(p.get("arm_hp", 0))
	var want := int(round((int(p["max_hp"]) - had) * (Arms.fx(p, "hp") + Attrs.val(p, "vit")) / 100.0)) # heavy armor, Vitality
	if want == had: return
	p["max_hp"] = maxi(1, int(p["max_hp"]) + want - had)
	if p["alive"]: p["hp"] = clampi(int(p["hp"]) + maxi(0, want - had), 1, int(p["max_hp"]))
	else: p["hp"] = mini(int(p["hp"]), int(p["max_hp"]))
	p["arm_hp"] = want

## One melee swing of a hero: the trail and every enemy it reaches. n 1 swings the other way (off hand)
func _melee_blow(p: Dictionary, pid: String, wt: String, wd: Dictionary, dmg: float, is_crit: bool, n: int) -> int:
	var reach := float(wd["reach"])
	# The blow stops at the first wall: it never lands on the other side
	var hpt := Spells._reach(self, Vector2(p["x"], p["y"]), Vector2(p["fx"], p["fy"]).normalized(), reach)
	var hx: float = hpt.x
	var hy: float = hpt.y
	_break_cracks(hx, hy, 0.5)
	var sl := {"x": hx, "y": hy, "t": 0.15, "crit": is_crit, "rad": float(wd["rad"]), "wt": wt, "ox": p["x"], "oy": p["y"], "pid": pid}
	if n > 0: sl["n"] = n
	slashes.append(sl)
	var face := Vector2(p["fx"], p["fy"])
	var near: Array = [] # [distance, index] of every enemy the swing reaches
	for ei in enemies.size():
		var e: Dictionary = enemies[ei]
		var ev := Vector2(e["x"] - p["x"], e["y"] - p["y"])
		# the circle of the blow, or a wide swing in front of the hero, or someone on top of the hero
		if not has_los(p["x"], p["y"], e["x"], e["y"]): continue # behind a wall or a closed door
		var in_swing := ev.length() <= reach + float(wd["rad"]) * 0.75 and (ev.length() < 0.5 or face.dot(ev.normalized()) > 0.5)
		if in_swing or Vector2(e["x"] - hx, e["y"] - hy).length() <= float(wd["rad"]):
			near.append([ev.length(), ei])
	# 6.7.0 multihit: only the nearest few take the blow (3, one more per 2 ranks of Cleave)
	near.sort_custom(func(a, b): return a[0] < b[0])
	near.resize(mini(near.size(), Attrs.blow_targets(p)))
	var picked: Array = []
	for c in near: picked.append(enemies[int(c[1])])
	# hit from the highest index down so a death does not move the ones still waiting
	near.sort_custom(func(a, b): return a[1] > b[1])
	var landed := 0
	for c in near:
		var ei := int(c[1])
		if ei >= enemies.size() or not picked.any(func(x): return is_same(x, enemies[ei])): continue
		landed += 1
		_blow_wt = wt
		_hit_enemy(p, ei, int(round(dmg)), is_crit, Vector2(p["fx"], p["fy"]) * (1.8 if wt in ["Hammer", "Maul"] else 1.0))
		_blow_wt = ""
	return landed

var _off_blow := false ## the blow _hit_enemy is landing comes from the off hand weapon (6.3.0)
var _blow_wt := "" ## the weapon of the blow that _hit_enemy is landing, "" for spells, minions and the rest
func _hit_enemy(p: Dictionary, ei: int, dmg: int, is_crit: bool, kb: Vector2) -> void:
	var e: Dictionary = enemies[ei]
	if is_crit and Curses.no_crit(self): # Iron: no blow is critical
		is_crit = false; dmg = maxi(1, int(round(dmg / crit_mult(p))))
	var hand: Dictionary = Dual.off_weapon(p) if _off_blow else p["gear"]["weapon"]
	var eff_dmg: int = dmg + (int(int(hand.get("v", 0)) * Dual.OFF_POWER * Attrs.mult(p, "dual") * Curses.gear_mult(self)) if _off_blow else gear_stat(p, "atk")) + int(p["m_atk"]) - 1
	var gdmg := gear_mod(p, "dmg") # Starstone gems
	if gdmg > 0.0: eff_dmg = int(round(eff_dmg * (1.0 + gdmg / 100.0)))
	if not _minion_src: eff_dmg = _attr_hit(p, e, eff_dmg)
	if not dbg_power.is_empty() and dbg_power.has(_pid_of(p)): eff_dmg *= 1000
	if float(p.get("rage_t", 0.0)) > 0.0: eff_dmg = int(eff_dmg * 1.3)
	if float(p.get("spirit_t", 0.0)) > 0.0: eff_dmg = int(eff_dmg * 1.15)
	if int(p.get("venom", 0)) > 0:
		p["venom"] = int(p["venom"]) - 1
		envenom(e, p, 4.0, 1.0 * float(p.get("venom_m", 1.0)))
	if Elites.has(e, "Armored"):
		eff_dmg = max(1, int(eff_dmg * 0.7))
	var wkind := Items.kind_of(hand)
	var pow_v := Items.item_power(hand, wkind)
	if pow_v > 0: eff_dmg = _weapon_power(p, e, wkind, pow_v, eff_dmg, is_crit)
	if _blow_wt != "": eff_dmg = Arms.on_hit(self, p, e, _blow_wt, eff_dmg, is_crit) # slash, pierce, blunt
	elif float(e.get("shred_t", 0.0)) > 0.0: eff_dmg = int(round(eff_dmg * (1.0 + float(e.get("shred_m", Arms.SHRED))))) # an open armor lets spells in too
	_healer = p
	eff_dmg = _class_passive(p, e, eff_dmg)
	_healer = {}
	var em := 1.0 + ev(p, "dmg") / 100.0 # Eternal Talents
	if e["k"] == "B": em += ev(p, "boss") / 100.0
	elif e.get("affix", "") != "" or int(e.get("rk", 0)) > 0 or Deep.DEFS.has(e["k"]) or VoidR.DEFS.has(e["k"]): em += ev(p, "elite") / 100.0
	if ev(p, "exec") > 0.0 and float(e["hp"]) < float(e["max_hp"]) * 0.25: em += ev(p, "exec") / 100.0
	em += _asp_dmg(p, e)
	if em != 1.0: eff_dmg = maxi(1, int(eff_dmg * em))
	if e["k"] == "N":
		# Shield Knight blocks hits that come from the side it is facing
		var face := Vector2(float(e.get("face_x", 0.0)), float(e.get("face_y", 0.0)))
		if face.length_squared() > 0.01 and kb.normalized().dot(face) < -0.3:
			eff_dmg = max(1, int(eff_dmg * 0.2))
			_spawn_float(e["x"], e["y"] - 0.3, "BLOCK", "dmg")
	if int(e.get("shd", 0)) > 0: eff_dmg = Elites.absorb(self, e, eff_dmg)
	eff_dmg = int(eff_dmg * Muts.dmg_mult(self)) # Glass Cannon
	e["hp"] -= eff_dmg
	Muts.on_player_hit(self, p, eff_dmg) # Thorns
	if _ground_src == 0: _charge_ult(p, 1)
	elif _ground_src == 1: # burning ground and clouds tick fast: a fifth of a point, or the ultimate would feed itself
		p["ult_g"] = float(p.get("ult_g", 0.0)) + 0.2
		if float(p["ult_g"]) >= 1.0: p["ult_g"] = float(p["ult_g"]) - 1.0; _charge_ult(p, 1)
	e["flash"] = 0.14
	e["state"] = "CHASE"
	e["mem_x"] = p["x"]; e["mem_y"] = p["y"]; e["mem_t"] = 5.0
	if float(e.get("hunt_t", 0.0)) <= 0.0: # hit from the dark: it comes looking for you
		for k in players:
			if is_same(players[k], p): e["hunt"] = k; e["hunt_t"] = HUNT_T; break
	if _ground_src == 0: p["m_atk_xp"] = int(p.get("m_atk_xp", 0)) + 1 # mastery comes from blows, not from fire on the floor
	if p["m_atk_xp"] >= int(p["m_atk"]) * 15:
		p["m_atk_xp"] = 0; p["m_atk"] += 1
	if p["cls"] == "Mage" or weapon_type(p) in ["Staff", "Wand"]:
		ignite(e, p, 3.0, 0.3 if p["cls"] == "Mage" else 0.1)
	if not no_knockback(e):
		var kx: float = e["x"] + kb.x * 0.32; var ky: float = e["y"] + kb.y * 0.32
		if _can_stand(kx, e["y"]): e["x"] = kx
		if _can_stand(e["x"], ky): e["y"] = ky
	var eff_ls := float(p["ls"]) + gear_mod(p, "ls") / 100.0
	if eff_ls > 0.0 and p["hp"] < p["max_hp"] and not Curses.no_leech(self):
		var steal := mini(ceili(eff_dmg * eff_ls * deep_heal()), maxi(2, int(p["max_hp"] * 0.06)))
		p["hp"] = min(p["max_hp"], p["hp"] + steal)
	_spawn_float(e["x"], e["y"], "-%d" % eff_dmg, "crit" if is_crit else "dmg", int(e["id"]))
	if not _minion_src: _asp_procs(p, e, eff_dmg, is_crit)
	if e["hp"] <= 0 and not Deep.cheats_death(self, e):
		if ev(p, "onkill") > 0.0 and p["alive"]: p["hp"] = mini(int(p["max_hp"]), int(p["hp"]) + maxi(1, int(p["max_hp"] * ev(p, "onkill") / 100.0)))
		_award_enemy_kill(p, e)
		enemies.remove_at(ei)
		_count_kill(e)
		_check_floor_clear_bonus()

## 6.4.0 the attributes on a hit: Strength on attacks, Intelligence and Precision on spells,
## Dexterity's poison and fire edges on attacks. Returns the damage.
## 6.6.0 a monster weak against the hit says so now and then
func _weak_mult(e: Dictionary, m: float) -> float:
	if m > 1.01 and rng.randf() < 0.06: _spawn_float(e["x"], e["y"] - 0.7, "WEAK", "gold")
	elif m < 0.99 and rng.randf() < 0.06: _spawn_float(e["x"], e["y"] - 0.7, "RESISTS", "err")
	return m

func _attr_hit(p: Dictionary, e: Dictionary, dmg: int) -> int:
	if _blow_wt != "": # a basic attack, melee or ranged
		var ranged := bool(WEAPONS.get(_blow_wt, {}).get("ranged", false))
		var m := Attrs.attack_mult(self, p, ranged) * _weak_mult(e, Foes.hit_mult(e, _blow_wt, ""))
		if Attrs.rank(p, "poison") > 0 and rng.randf() * 100.0 < Attrs.val(p, "poison"): envenom(e, p, 4.0, 0.5)
		if Attrs.rank(p, "elem") > 0 and rng.randf() * 100.0 < Attrs.val(p, "elem"): ignite(e, p, 3.0, 0.3)
		return dmg if m == 1.0 else maxi(1, int(round(dmg * m)))
	var sm := Attrs.mult(p, "mdmg") * (_weak_mult(e, Foes.vs(e, _hit_el)) if _hit_el != "" else 1.0) # spells, abilities and what they leave on the ground
	if _ground_src == 0 and Attrs.rank(p, "crit") > 0 and not Curses.no_crit(self) and rng.randf() < Attrs.spell_crit(p):
		sm *= crit_mult(p) - 0.25 # spells crit for 1.5x, Critical Damage adds on top
		_spawn_float(e["x"], e["y"] - 0.5, "CRIT", "crit")
	return dmg if sm == 1.0 else maxi(1, int(round(dmg * sm)))

# What makes each class special (PASSIVES). Returns the damage of the hit.
func _class_passive(p: Dictionary, e: Dictionary, dmg: int) -> int:
	p["hits"] = (int(p.get("hits", 0)) + 1) % 60
	var n := int(p["hits"])
	match str(p["cls"]):
		"Warrior":
			return int(dmg * (1.0 + 0.4 * (1.0 - clampf(float(p["hp"]) / maxf(1.0, float(p["max_hp"])), 0.0, 1.0))))
		"Rogue":
			if str(e.get("state", "")) == "PATROL" or float(e.get("stun_t", 0.0)) > 0.0 or float(p.get("hide_t", 0.0)) > 0.0:
				_spawn_float(e["x"], e["y"] - 0.5, "BACKSTAB!", "gold")
				return int(dmg * 1.6)
			if float(e.get("psn_t", 0.0)) > 0.0: return int(dmg * 1.35) # poison opens the way (5.24.0)
		"Mage":
			if float(e.get("burn_t", 0.0)) > 0.0 or float(e.get("stun_t", 0.0)) > 0.0 or float(e.get("slow_t", 0.0)) > 0.0: return int(dmg * 1.5)
		"Ranger":
			return int(dmg * (1.0 + 0.4 * clampf((Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() - 1.5) / 5.0, 0.0, 1.0)))
		"Paladin":
			if n % 4 == 0:
				for q in players.values():
					if Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() < 5.0: _heal_hero(q, maxi(1, int(q["max_hp"] * 0.03 * deep_heal())))
				slashes.append({"x": e["x"], "y": e["y"], "t": 0.25, "crit": false, "rad": 0.9, "heal": true})
				return dmg * 2
		"Shaman":
			if n % 5 == 0:
				var left := 2
				for o in enemies:
					if left == 0: break
					if o["id"] == e["id"] or int(o["hp"]) <= 0 or Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() > 3.5 or not has_los(e["x"], e["y"], o["x"], o["y"]): continue
					left -= 1
					var hurt := maxi(1, int(dmg * 0.6))
					o["hp"] -= hurt; o["flash"] = 0.14 # the dead are swept at the start of the next enemy tick
					slashes.append({"x": o["x"], "y": o["y"], "t": 0.25, "crit": true, "rad": 0.5, "bx": e["x"], "by": e["y"]})
					_spawn_float(o["x"], o["y"], "-%d" % hurt, "dmg", int(o["id"]))
		"Cleric":
			if n % 3 == 0:
				var low: Dictionary = {}; var lr := 1.0
				for q in players.values():
					var r := float(q["hp"]) / maxf(1.0, float(q["max_hp"]))
					if q["alive"] and r < lr and Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() < 7.0: lr = r; low = q
				if not low.is_empty(): _heal_hero(low, maxi(1, int(low["max_hp"] * 0.04 * deep_heal())))
	return dmg

# Legendary and better weapons (items.gd POWERS). Returns the damage of the hit.
func _weapon_power(p: Dictionary, e: Dictionary, kind: String, v: int, dmg: int, is_crit: bool) -> int:
	match kind:
		"Sword":
			if rng.randi() % 100 < v: ignite(e, p, 3.0, 0.2)
		"Axe":
			if float(e["hp"]) < float(e["max_hp"]) * 0.4: return dmg + dmg * v / 100
		"Spear":
			if e["k"] == "B" or str(e.get("affix", "")) != "": return dmg + dmg * v / 100
		"Dagger":
			if is_crit: p["hp"] = mini(int(p["max_hp"]), int(p["hp"]) + maxi(1, int(v * deep_heal())))
		"Hammer":
			if e["k"] != "B" and rng.randi() % 100 < v:
				e["cd"] = maxf(float(e["cd"]), 1.2)
				_spawn_float(e["x"], e["y"] - 0.4, "STUN", "dmg")
		"Crossbow":
			if int(e["hp"]) >= int(e["max_hp"]): return dmg + dmg * v / 100
		"Bow":
			for o in enemies:
				if o["id"] == e["id"] or int(o["hp"]) <= 0 or Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() > 2.5: continue
				var hurt := maxi(1, dmg * v / 100)
				o["hp"] -= hurt; o["flash"] = 0.14 # the dead are swept at the start of the next enemy tick
				_spawn_float(o["x"], o["y"], "-%d" % hurt, "dmg", int(o["id"]))
				break
		"Greatsword":
			if is_crit: return dmg + dmg * v / 100
		"Katana":
			if rng.randi() % 100 < v:
				_spawn_float(e["x"], e["y"] - 0.4, "TWICE", "dmg")
				return dmg * 2
		"Wand":
			if e["k"] != "B" and rng.randi() % 100 < v:
				e["cd"] = maxf(float(e["cd"]), 1.0)
				_spawn_float(e["x"], e["y"] - 0.4, "FROZEN", "dmg")
		"Flail":
			if e["k"] in ["A", "H", "V", "R", "L", "D", "E", "Z", "c", "d", "m", "q", "r"] or e["k"] == "B": return dmg + dmg * v / 100
		"Longbow":
			if Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() >= 4.0: return dmg + dmg * v / 100
		"Club":
			var low: Dictionary = {}; var lr := 1.0
			for qid in players.keys():
				var q: Dictionary = players[qid]
				var qr := float(q["hp"]) / maxf(1.0, float(q["max_hp"]))
				if q["alive"] and qr < lr and Vector2(q["x"] - p["x"], q["y"] - p["y"]).length() < 6.0: low = q; lr = qr
			if not low.is_empty(): low["hp"] = mini(int(low["max_hp"]), int(low["hp"]) + maxi(1, int(low["max_hp"]) * v / 100))
		"Maul":
			if rng.randi() % 100 < v:
				_spawn_float(e["x"], e["y"] - 0.5, "QUAKE", "crit")
				slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": true, "rad": 1.6})
				for o in enemies:
					if o["k"] != "B" and Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() < 1.8: o["stun_t"] = maxf(float(o.get("stun_t", 0.0)), 0.9)
		"Poleaxe":
			if Elites.has(e, "Armored") or int(e.get("shd", 0)) > 0 or float(e.get("stun_t", 0.0)) > 0.0 or e["k"] == "N": return dmg + dmg * v / 100
		"Halberd":
			if Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() >= 1.4: return dmg + dmg * v / 100
		"Mace":
			if rng.randi() % 100 < v: Arms.shred(e, 0.25, 4.0)
		"Knuckles":
			p["combo"] = (int(p.get("combo", 0)) + 1) % 5
			if int(p["combo"]) == 0: return dmg + dmg * v / 100
		"Shortsword":
			for o in enemies:
				if o["id"] != e["id"] and Vector2(o["x"] - e["x"], o["y"] - e["y"]).length() < 2.0: return dmg
			return dmg + dmg * v / 100
		"Scythe":
			var bones := 0
			for t in totems:
				if t.get("kind", "") == "skel" and players.get(t["pid"]) == p: bones += 1
			return dmg + dmg * v * mini(bones, 8) / 100
	return dmg

func _check_floor_clear_bonus() -> void:
	if clear_awarded or is_safe or not enemies.is_empty() or trial_active(): return
	clear_awarded = true
	var bonus_g := 10 + floor_num * 4
	var bonus_xp := 15 + floor_num * 5
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if not p["alive"]: continue
		p["gold"] += bonus_g; _grant_xp(p, bonus_xp)
		_spawn_float(p["x"], p["y"] - 0.6, "FLOOR CLEARED", "gold")
	log_line = "Floor cleared. %dG and %d XP" % [bonus_g, bonus_xp]

func trial_active() -> bool:
	return int(trial.get("wave", 0)) > 0

func _tick_trial(dt: float) -> void:
	if trial.is_empty(): return
	if not trial_active():
		var on_it := false
		for pid in players.keys():
			var p: Dictionary = players[pid]
			if p["alive"] and Vector2(p["x"] - trial["x"], p["y"] - trial["y"]).length() < 0.6: on_it = true
		trial["chg"] = minf(TRIAL_CHARGE, float(trial["chg"]) + dt) if on_it else 0.0
		if float(trial["chg"]) >= TRIAL_CHARGE: _trial_wave(1)
		return
	var left := 0
	for e in enemies:
		if not e.get("trial", false): continue
		left += 1
		if float(e.get("hunt_t", 0.0)) <= 0.0: _trial_hunt(e) # nobody wanders off
	trial["left"] = left
	if left > 0: return
	var n := int(trial["wave"])
	if n >= trial_waves():
		_finish_trial(); return
	if n % 5 == 0: # a breath after each champion
		for p in players.values():
			if p["alive"]: _heal_hero(p, int(p["max_hp"] * 0.25))
	_trial_wave(n + 1)

# 3 waves at first, 5 on floors 30 to 50, 20 on floor 100, 30 on floor 200, then one more each 25 floors up to 50
func trial_waves() -> int:
	var fl := float(floor_num)
	if fl < 30: return 3
	if fl <= 50: return 5
	if fl <= 100: return int(lerpf(5.0, 20.0, (fl - 50.0) / 50.0))
	if fl <= 200: return int(lerpf(20.0, 30.0, (fl - 100.0) / 100.0))
	return mini(50, 30 + int((fl - 200.0) / 25.0))

func _trial_hunt(e: Dictionary) -> void:
	var best := INF
	for pid in players:
		var p: Dictionary = players[pid]
		var d := Vector2(p["x"] - e["x"], p["y"] - e["y"]).length_squared()
		if p["alive"] and d < best and not dbg_hide.has(pid):
			best = d; e["hunt"] = pid; e["hunt_t"] = HUNT_T

func _trial_wave(n: int) -> void:
	trial["wave"] = n
	var waves := trial_waves()
	var pool := _enemy_pool()
	var top := 6 if waves <= 5 else 8 + mini(4, int(floor_num / 100))
	var count := n + 1 + int(floor_num / 15)
	if waves > 3: count = int(lerpf(4.0 if waves <= 5 else 6.0, top, float(n) / waves)) # long trials grow little by little
	count = mini(top, count + maxi(0, players.size() - 1))
	var grow := float(n - 1) * 0.02 if waves > 3 else 0.0 # each wave is a bit stronger than the last
	for i in count:
		var k: String = pool[rng.randi() % pool.size()]
		if floor_num > 60 and not cursed_stretch() and rng.randf() < Deep.share(floor_num): k = Deep.pick(floor_num, rng)
		_spawn_minion(k, trial["x"], trial["y"])
		var e: Dictionary = enemies[-1]
		e["trial"] = true
		_trial_hunt(e)
		var life := 1.0 + grow
		e["atk"] = int(round(e["atk"] * (1.0 + grow * 0.6)))
		if i == 0 and (n == waves or (waves > 3 and n % 5 == 0)):
			e["affix"] = str(AFFIXES[rng.randi() % AFFIXES.size()])
			e["name"] = "Champion " + str(e["name"])
			life *= 2.0 if waves == 3 else (6.0 if n == waves else 3.0)
		e["max_hp"] = int(e["max_hp"] * life); e["hp"] = e["max_hp"]
	trial["left"] = count
	_spawn_float(trial["x"], trial["y"] - 0.6, "WAVE %d/%d" % [n, waves], "err")
	log_line = "Wave %d of %d" % [n, waves]

func _finish_trial() -> void:
	trial = {}
	for qid in players.keys():
		if players[qid]["alive"]: stat_add(players[qid], "trial", 1)
	var waves := trial_waves()
	var prizes := maxi(1, int(waves / 4)) # longer trials pay more
	var gold := (20 + floor_num * 6) * waves / 3
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if not p["alive"]: continue
		p["gold"] += gold
		p["hp"] = mini(int(p["max_hp"]), int(p["hp"]) + int(p["max_hp"] * 0.4))
		_spawn_float(p["x"], p["y"] - 0.6, "TRIAL WON", "gold")
		for _i in prizes: _roll_gear_drop(p, "prize")
	log_line = "Trial complete. %s for every hero standing" % ("One prize" if prizes == 1 else "%d prizes" % prizes)
	_check_floor_clear_bonus()

func _award_enemy_kill(p: Dictionary, e: Dictionary) -> void:
	if e.get("mim", false):
		_roll_gear_drop(p, "prize")
	var is_b: bool = (e["k"] == "B")
	var is_gob: bool = (e["k"] == "Q")
	var is_min: bool = bool(e.get("minion", false))
	var rk := int(e.get("rk", 0))
	var is_el: bool = (e.get("affix", "") != "") or rk > 0
	Deep.on_death(self, e)
	var gx: float = e["x"]; var gy: float = e["y"]
	_drop_at = Vector2(gx, gy)
	_void_drops(p, e, is_b)
	if not is_min: Magic.maybe_scroll(self, Vector2(gx, gy), 0.35 if is_b else (0.04 if is_el else 0.004)) # 6.5.0
	p["kills"] += 1
	_charge_ult(p, 30 if is_b else (2 if is_min else (12 if is_el else 7)))
	if is_b: zones.clear() # no unfair hits after the fight
	if is_b: p["boss_kills"] = int(p.get("boss_kills", 0)) + 1
	Muts.on_kill(self, p, e)
	if e["k"] == "J" and not e.get("minion", false):
		for _s in 2: _spawn_minion("S", gx, gy)
		_spawn_float(gx, gy, "SPLIT!", "err")
	p["combo"] = min(5, int(p.get("combo", 0)) + 1)
	p["combo_t"] = 5.5
	var asc_mult := (1.0 + float(p.get("asc", 0)) * 0.15) * (1.0 + float(p["combo"] - 1) * 0.10)
	var min_mult := 0.3 if is_min else 1.0
	var mut_xp := 1.3 if mutator in ["Darkness", "Swarm"] else (1.4 if mutator == "Frenzy" else (1.5 if mutator in DEEP_MUTATORS else 1.0))
	var mut_g := (2.0 if mutator == "Gold Rush" else (1.5 if mutator == "Ironhide" else 1.0)) * (DAILY_GOLD if mode == "DAILY" else 1.0)
	var xp_gain := int(round(((25 + floor_num * 6) if is_b else (6 + floor_num * 2.5)) * (1.6 if is_el else 1.0) * asc_mult * min_mult * mut_xp * (1.0 + (gear_mod(p, "xp") + minf(100.0, gear_stat(p, "xp"))) / 100.0)))
	var g_gain := int(round(((30 + floor_num * 7) if is_b else (3 + floor_num * 2)) * (1.6 if is_el else 1.0) * asc_mult * min_mult * mut_g * (1.0 + (gear_mod(p, "gold") + minf(100.0, gear_stat(p, "gold"))) / 100.0)))
	if is_gob: g_gain *= 8
	g_gain = int(g_gain * Pylons.gold_mult(p) * Pacts.gold_mult(self) * Curses.gold_mult(self) * Muts.gold_mult(self))
	xp_gain = int(xp_gain * Pacts.xp_mult(self) * Curses.xp_mult(self) * Muts.xp_mult(self))
	if floor_num < EASY_FLOORS and mode != "DAILY" and not is_b: # packed first floors: each monster pays a bit less
		xp_gain = maxi(1, int(round(xp_gain * (0.6 + 0.4 * early01(floor_num)))))
		g_gain = maxi(1, int(round(g_gain * early_loot(floor_num))))
	if cursed_stretch():
		var bp := VOID_PAY if biome_idx() == VOID else HELL_PAY
		xp_gain = int(xp_gain * bp); g_gain = int(g_gain * bp)
	if not is_min and (rk > 0 or Deep.DEFS.has(e["k"]) or VoidR.DEFS.has(e["k"])): # the strange ones pay better
		var pay := (1.3 if Deep.DEFS.has(e["k"]) or VoidR.DEFS.has(e["k"]) else 1.0) * (1.0 + 0.4 * rk)
		xp_gain = int(xp_gain * pay); g_gain = int(g_gain * pay)
	_grant_xp(p, xp_gain)
	Loot.drop(self, _pid_of(p), _drop_at, {"k": "$", "v": g_gain})
	# The whole team grows: healers and tanks earn too, even without the last hit
	for oid in players.keys():
		var o: Dictionary = players[oid]
		if o == p or not o["alive"]: continue
		if not is_b: _grant_xp(o, int(ceil(xp_gain * 0.6)))
		Loot.drop(self, oid, _drop_at, {"k": "$", "v": int(ceil(g_gain * 0.6))})
	if is_b:
		# Boss loot is shared: every living hero gets an item and a relic
		for qid in players.keys():
			var q: Dictionary = players[qid]
			if not q["alive"]: continue
			var bk := int(e.get("bk", -1))
			var lord := bk == ARCHDEMON # the lord of Hell pays five times, with the best odds
			var unmaker := bk == VOID_LORD # the lord of the Void pays even more, and always a Soul Ember
			var elder := bk >= Deep.FIRST_ELDER and bk < VOID_WARDEN
			if lord: stat_add(q, "arch", 1); stat_add(q, "arch_solo", int(players.size() == 1))
			if unmaker: stat_add(q, "unmaker", 1); stat_add(q, "unmaker_solo", int(players.size() == 1))
			if elder: stat_add(q, "elder", 1)
			if str(e.get("affix2", "")) != "": stat_add(q, "boss2", 1)
			for _n in (7 if unmaker else (5 if lord else (3 if biome_idx() == VOID else (2 if elder or biome_idx() == HELL else 1)))) + int(ev(q, "bossdrop")): _roll_gear_drop(q, "ancient" if floor_num % 25 == 0 or lord or elder or cursed_stretch() else "boss")
			_try_gem_drop(q, "ancient" if floor_num % 25 == 0 or cursed_stretch() else "boss")
			if unmaker:
				ember_out.append([qid, 1, "Nhal'Zeth the Unmaker fell on floor %d" % floor_num, "boss"])
				_spawn_float(q["x"], q["y"] - 1.6, "SOUL EMBER!", "crit")
			_award_boss_relic(q)
			# The bosses of floors ending in 9 may leave a Soul Ember for each hero: 1 in 100, twice that with Ember Seeker
			if floor_num % 10 == 9 and randf() < EMBER_CHANCE * (1.0 + ev(q, "ember") / 100.0):
				ember_out.append([qid, 1, "%s dropped it on floor %d" % [e["name"], floor_num], "boss"])
				_spawn_float(q["x"], q["y"] - 1.2, "SOUL EMBER!", "crit")
				log_line = "%s found a Soul Ember" % q["name"]
			if q != p: _grant_xp(q, int(xp_gain * 0.6))
	elif not is_min:
		for q in players.values():
			if not q["alive"]: continue
			if is_gob: _roll_gear_drop(q, "prize")
			else:
				for _n in 1 + rk: _try_gear_drop(q, "elite" if is_el else "enemy")
	var well := Items.item_power(p["gear"]["weapon"], "Staff")
	if str(p["cls"]) == "Summoner": p["mp"] = minf(float(p["max_mp"]), float(p["mp"]) + float(p["max_mp"]) * 0.06)
	if well > 0 and not uses_fury(p): p["mp"] = minf(float(p["max_mp"]), float(p["mp"]) + well)
	pass
	_asp_on_kill(p, e, g_gain)
	Pacts.on_kill(self, p, e)
	_drop_at = Vector2.INF
	Events.on_kill(self, p, e)

func _grant_xp(p: Dictionary, amount: int) -> void:
	p["xp"] += amount
	while p["xp"] >= xp_for_next(p["lv"]):
		p["xp"] -= xp_for_next(p["lv"])
		p["lv"] += 1; p["tp"] = int(p.get("tp", 0)) + 1; p["max_hp"] += 4 + int(ev(p, "hplv")); p["hp"] = p["max_hp"]; p["max_mp"] += 0.0 if uses_fury(p) else 2.0; _refill(p); p["atk"] += 1
		_spawn_float(p["x"], p["y"] - 0.4, "LEVEL %d" % p["lv"], "ok")
		log_line = "%s reached level %d" % [p["name"], p["lv"]]
		var si := Spells.LEVELS.find(int(p["lv"]))
		if si >= 0:
			_spawn_float(p["x"], p["y"] - 1.0, "NEW SPELL", "gold")
			log_line = "%s learned %s" % [p["name"], Spells.of(str(p["cls"]))[si][0]]

func _award_boss_relic(p: Dictionary) -> void:
	p["relics"] = int(p.get("relics", 0)) + 1
	var r := rng.randi() % 4
	if r == 0:
		p["max_hp"] += 8; p["hp"] = p["max_hp"]; _spawn_float(p["x"], p["y"] - 0.6, "TITAN CORE +8 LIFE", "crit")
	elif r == 1:
		p["ls"] = minf(0.5, float(p["ls"]) + 0.02); _spawn_float(p["x"], p["y"] - 0.6, "BLOOD GEM +2% LEECH", "crit")
	elif r == 2:
		p["atk"] += 2; _spawn_float(p["x"], p["y"] - 0.6, "WAR CREST +2 ATK", "crit")
	else:
		p["spd"] = minf(spd_cap(p), float(p["spd"]) + 0.1); _spawn_float(p["x"], p["y"] - 0.6, "WIND FEATHER +SPEED", "crit")

const OPEN_FIND := 0.25
func make_item(slot: String, r_idx: int, cls: String = "Warrior", kind := "") -> Dictionary:
	var rar: String = RARITIES[r_idx]
	if kind == "":
		var pool: Array = CLASS_WEAPONS.get(cls, ["Sword"]) if slot == "weapon" else Items.kinds_for(slot, cls)
		# 6.0.0: weapons, armor, helmets and shields are open to every class. A fourth of the finds look past your own gear
		if slot in Items.OPEN_SLOTS and rng.randf() < OPEN_FIND: pool = Items.open_kinds(slot)
		if pool.is_empty(): pool = Items.kinds_for(slot, "")
		kind = str(pool[rng.randi() % pool.size()])
	var val := maxi(1, int(round(Items.base_value(floor_num, r_idx) * float(Items.SLOT_SCALE.get(slot, 1.0)))))
	var it := {"slot": slot, "r": rar, "v": val, "mods": {}}
	if slot == "weapon": it["wt"] = kind
	elif kind != slot: it["kd"] = kind
	for _m in MOD_COUNT[rar]: _roll_mod(it)
	var so := Gems.roll_sockets(rar, rng)
	if not so.is_empty(): it["so"] = so
	var a := Aspects.roll(r_idx, rng)
	if a != "": it["asp"] = a
	var st := Sets.roll(r_idx, floor_num, mode == "DAILY", rng)
	if st != "": it["set"] = st
	title_item(it)
	if slot == "weapon" and Magic.is_staff(it): it["sps"] = Magic.staff_spells(it) # 6.5.0 three spells of a school
	if Foes.has_res(it): it["rs"] = Foes.res_kind(it) # 6.6.0 physical, magic or balanced resistance
	return it

func _try_gear_drop(p: Dictionary, source: String) -> bool:
	_try_gem_drop(p, source)
	var early := early_loot(floor_num) if source in ["enemy", "elite", "chest"] and mode != "DAILY" else 1.0
	if rng.randf() >= Items.drop_chance(source, mutator == "Cursed", biome_idx() == HELL, biome_idx() == VOID) * early * (1.0 + ev(p, "drop") / 100.0) * (2.0 if event.get("k", "") == "moon" else 1.0) * Pylons.drop_mult(p) * Pacts.drop_mult(self) * Curses.drop_mult(self) * Muts.drop_mult(self): return false
	_roll_gear_drop(p, source)
	return true

func _pick_slot() -> String:
	var total := 0
	for s in Items.SLOTS: total += int(Items.SLOT_WEIGHT[s])
	var roll := rng.randi() % total
	for s in Items.SLOTS:
		roll -= int(Items.SLOT_WEIGHT[s])
		if roll < 0: return s
	return "weapon"

# Gives one piece of gear that the class of the hero can use. How good it may be depends
# on where it came from and how deep.
func _roll_gear_drop(p: Dictionary, source: String) -> void:
	var r_idx := Items.pick(Items.odds(source, floor_num, mutator == "Cursed", biome_idx() == HELL, 1.0 + (ev(p, "luck") + gear_mod(p, "luck") + Curses.luck(self) + Muts.luck(self)) / 100.0, biome_idx() == VOID), rng.randf())
	var slot := _pick_slot()
	var item := make_item(slot, r_idx, str(p.get("cls", "Warrior")))
	var item_name: String = item["name"]
	var at := _drop_at if _drop_at.is_finite() else Vector2(p["x"], p["y"])
	if r_idx >= 4:
		log_line = "%s found %s, %s" % [p["name"], item_name, RARITIES[r_idx]]
		_spawn_float(at.x, at.y - 0.9, RARITIES[r_idx].to_upper(), "crit")
	if item.has("set"):
		log_line = "%s found %s, %s set" % [p["name"], item_name, Sets.name_of(str(item["set"]))]
		_spawn_float(at.x, at.y - 1.3, "SET ITEM!", "ok")
	Loot.gear(self, _pid_of(p), at, item, r_idx)

func _pid_of(p: Dictionary) -> String:
	for pid in players.keys():
		if players[pid] == p: return pid
	return ""

## A gem for this hero, sometimes: the kind of the biome, deeper floors give better ones
func _try_gem_drop(p: Dictionary, source: String) -> void:
	var ch := float(Gems.DROP.get(source, 0.0)) * (3.0 if biome_idx() == VOID else (2.0 if biome_idx() == HELL else 1.0)) * (1.0 + (ev(p, "drop") + gear_mod(p, "luck")) / 100.0)
	if event.get("k", "") == "moon": ch *= 2.0
	ch *= (1.0 + asp(p, "jeweler") / 100.0) * Pacts.drop_mult(self) * Curses.drop_mult(self)
	if rng.randf() >= ch: return
	var c := Gems.code(Gems.kind_for(biome_idx(), cursed_stretch(), rng), Gems.tier_for(floor_num, source, rng))
	var at := _drop_at if _drop_at.is_finite() else Vector2(p["x"], p["y"])
	Loot.gem(self, _pid_of(p), at, c)

## A piece for a hero: worn at once when it is better, or into the bag. False when a full bag
## has no room for it (see sell_full and swap_worst): a piece from the floor then stays there, any
## other piece (a reward) falls at the hero's feet, so nothing is ever lost or sold by surprise
func _give_gear(p: Dictionary, item: Dictionary, r_idx: int, from_floor := false) -> bool:
	var plan := gear_plan(p, item)
	if str(plan[1]) == "":
		bag_full(p)
		if not from_floor: Loot.gear(self, _pid_of(p), Vector2(p["x"], p["y"]), item, r_idx)
		return false
	Sets.learn(p, item)
	stat_max(p, "best_r", r_idx)
	if plan[0]:
		var slot := str(item["slot"])
		var cur: Dictionary = p["gear"].get(slot, _empty(slot))
		p["gear"][slot] = item
		_spawn_float(p["x"], p["y"] - 0.5, "EQUIPPED", "crit")
		if _worth_keeping(cur): _stow(p, cur, str(plan[1]))
	else:
		_stow(p, item, str(plan[1]))
	return true

## What taking this piece would do: [worn at once, where the piece left over goes]. The place is
## "bag" a free cell, "swap" in place of the weakest piece (sold), "sell" sold at once, "" no room
func gear_plan(p: Dictionary, item: Dictionary) -> Array:
	var slot := str(item["slot"])
	var cur: Dictionary = p["gear"].get(slot, _empty(slot))
	# Weapons of another type play differently, so they wait in the bag. The rusty starter is dropped for any of the class.
	var same_type: bool = slot != "weapon" or str(item.get("wt", "")) == weapon_type(p) or (int(cur.get("v", 0)) == 0 and str(item.get("wt", "")) in CLASS_WEAPONS.get(p["cls"], []))
	var mine := Items.can_use(Items.kind_of(item), str(p["cls"])) # never another class's gear
	var cs := str(cur.get("set", "")) # never break a set bonus the hero has by itself
	var keeps_set: bool = cs == "" or str(item.get("set", "")) == cs or Sets.worn(p, cs, Items.SLOTS) < 2
	if auto_equip(p) and mine and same_type and keeps_set and not cur.get("lk", false) and not _has_gems(cur) and item_score(item) > item_score(cur):
		return [true, bag_room(p, cur, true) if _worth_keeping(cur) else "bag"]
	return [false, bag_room(p, item)]

func _worth_keeping(it: Dictionary) -> bool:
	return int(it.get("v", 0)) > 0 or not it.get("mods", {}).is_empty()

## Where a piece fits in the bag ("bag", "swap", "sell" or "" when it does not). A piece taken off
## to wear a better one is the weakest of all when it loses to the weakest of the bag: Swap sells it
func bag_room(p: Dictionary, item: Dictionary, taken_off := false) -> String:
	if p["inv"].size() < bag_cap(p): return "bag"
	if swap_worst(p):
		var wi := worst_idx(p)
		if wi >= 0 and keep_score(p, item) > keep_score(p, p["inv"][wi]): return "swap"
		if taken_off: return "sell"
	if sell_full(p): return "sell"
	return ""

## The worth of a piece to its hero: a piece the class cannot use is worth nothing
func keep_score(p: Dictionary, it: Dictionary) -> float:
	if not Items.can_use(Items.kind_of(it), str(p["cls"])): return -1.0
	return item_score(it)

## The weakest piece of the bag that may be sold: never a locked one nor one holding gems. -1 when none
func worst_idx(p: Dictionary) -> int:
	var wi := -1; var lo := INF
	for i in p["inv"].size():
		var q: Dictionary = p["inv"][i]
		if q.get("lk", false) or _has_gems(q): continue
		var sc := keep_score(p, q)
		if sc < lo: lo = sc; wi = i
	return wi

## The green arrow over loot: this piece beats the weakest piece of the bag (an empty bag too)
func beats_worst(p: Dictionary, kind: String, score: float) -> bool:
	if not Items.can_use(kind, str(p["cls"])): return false
	if p["inv"].is_empty(): return true
	var wi := worst_idx(p)
	return wi >= 0 and score > keep_score(p, p["inv"][wi])

## True when the hero (or its pet) can take this piece now
func can_take_gear(p: Dictionary, item: Dictionary) -> bool:
	return str(gear_plan(p, item)[1]) != ""

var carried: Array = [] ## gear a full bag had no room for when the floor ended, it lands on the next one
var _bf_t := {} ## when each hero last heard "BAG FULL", so standing on loot does not flood the screen
func bag_full(p: Dictionary) -> void:
	var pid := _pid_of(p)
	if time_s - float(_bf_t.get(pid, -99.0)) < 1.5 and time_s >= float(_bf_t.get(pid, -99.0)): return
	_bf_t[pid] = time_s
	_spawn_float(p["x"], p["y"] - 0.6, "BAG FULL", "err")
	log_line = "%s's bag is full. Inventory (I) has Sell when full and Swap the worst" % p["name"]

func _stow(p: Dictionary, item: Dictionary, room: String) -> void:
	match room:
		"bag":
			p["inv"].append(item)
			_spawn_float(p["x"], p["y"] - 0.5, str(item["name"]), "ok")
		"swap":
			var wi := worst_idx(p)
			var old: Dictionary = p["inv"][wi]
			var g := sell_value(old)
			p["gold"] += g
			p["inv"][wi] = item
			_spawn_float(p["x"], p["y"] - 0.5, str(item["name"]), "ok")
			_spawn_float(p["x"], p["y"] - 1.0, "SWAP +%dG" % g, "gold")
			log_line = "%s sold %s for %dG to make room" % [p["name"], old["name"], g]
		_:
			var g := sell_value(item)
			p["gold"] += g
			_spawn_float(p["x"], p["y"] - 0.5, "BAG FULL +%dG" % g, "gold")

## Gives a hero every piece of its loot lying on this floor (tests and the end of a run)
func pick_up_all(pid: String) -> int:
	if not players.has(pid): return 0
	var n := 0
	for ii in range(items.size() - 1, -1, -1):
		if Loot.take(self, players[pid], pid, items[ii]): items.remove_at(ii); n += 1
	return n

func _has_gems(it: Dictionary) -> bool:
	for g in it.get("so", []):
		if str(g) != "": return true
	return false

# ---------- Run stats of a hero (achievements.gd reads them) ----------
func stat_add(p: Dictionary, key: String, n: int) -> void:
	if not p.get("st") is Dictionary: p["st"] = {}
	p["st"][key] = int(p["st"].get(key, 0)) + n

func stat_max(p: Dictionary, key: String, v: int) -> void:
	if not p.get("st") is Dictionary: p["st"] = {}
	p["st"][key] = maxi(int(p["st"].get(key, 0)), v)

func stat(p: Dictionary, key: String) -> int:
	var st = p.get("st", null)
	return int(st.get(key, 0)) if st is Dictionary else 0

# ---------- Gems: bag codes in p["gems"], sockets in it["so"]. Pieces as in the forge (bag 0..19, worn 100+) ----------
func gem_count(p: Dictionary, c: String) -> int:
	var g = p.get("gems", null)
	return int(g.get(c, 0)) if g is Dictionary else 0

func _gem_take(p: Dictionary, c: String, n: int) -> bool:
	if gem_count(p, c) < n: return false
	p["gems"][c] = gem_count(p, c) - n
	if int(p["gems"][c]) <= 0: p["gems"].erase(c)
	return true

func socket_gem(pid: String, idx: int, c: String) -> bool:
	if not players.has(pid) or not Gems.valid(c): return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	if it.is_empty(): return false
	var s := Gems.free_socket(it)
	if s < 0: log_line = "%s has no free socket" % it.get("name", "It"); return false
	if not _gem_take(p, c, 1): return false
	it["so"][s] = c
	_spawn_float(p["x"], p["y"] - 0.5, "SOCKETED %s" % Gems.name_of(c), "crit")
	log_line = "%s set into %s" % [Gems.name_of(c), it["name"]]
	stat_max(p, "full_so", _filled(it))
	return true

func _filled(it: Dictionary) -> int:
	var n := 0
	for g in it.get("so", []):
		if str(g) != "": n += 1
	return n

func unsocket_gem(pid: String, idx: int, s: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	if it.is_empty() or s < 0 or s >= Gems.sockets(it): return false
	var c := str(it["so"][s])
	if c == "": return false
	if not _pay(p, Gems.unsocket_cost(c, floor_num)): return false
	it["so"][s] = ""
	if not p.get("gems") is Dictionary: p["gems"] = {}
	p["gems"][c] = gem_count(p, c) + 1
	log_line = "%s removed from %s" % [Gems.name_of(c), it["name"]]
	return true

func drill_socket(pid: String, idx: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	if it.is_empty() or int(it.get("v", 0)) <= 0: return false
	if Gems.sockets(it) >= Gems.socket_max(it): log_line = "%s cannot hold more sockets" % it["name"]; return false
	if not _pay(p, Gems.drill_cost(it, floor_num)): return false
	if not it.get("so") is Array: it["so"] = []
	it["so"].append("")
	_spawn_float(p["x"], p["y"] - 0.5, "NEW SOCKET", "gold")
	log_line = "New socket on %s" % it["name"]
	return true

func fuse_gems(pid: String, c: String) -> bool:
	if not players.has(pid) or not Gems.valid(c): return false
	var p: Dictionary = players[pid]
	var kt := Gems.parse(c)
	if int(kt[1]) >= Gems.TIERS or gem_count(p, c) < 3: return false
	if not _pay(p, Gems.fuse_cost(int(kt[1]), floor_num)): return false
	_gem_take(p, c, 3)
	var up := Gems.code(int(kt[0]), int(kt[1]) + 1)
	p["gems"][up] = gem_count(p, up) + 1
	stat_max(p, "gem_tier", int(kt[1]) + 1)
	_spawn_float(p["x"], p["y"] - 0.5, "FUSED %s!" % Gems.name_of(up), "crit")
	log_line = "Three gems fused into a %s" % Gems.name_of(up)
	return true

## A mark on the map for the whole party: "go" here, "foe" there, "help" me
func add_ping(pid: String, x: float, y: float, k: String) -> void:
	if not players.has(pid) or not k in ["go", "foe", "help", "loot"]: return
	if not is_finite(x) or not is_finite(y): return
	var n := 0
	for g in pings:
		if g["pid"] == pid: n += 1
	if n >= 3: # no more than three marks each, the oldest goes
		for i in pings.size():
			if pings[i]["pid"] == pid: pings.remove_at(i); break
	_fx_n += 1
	pings.append({"x": snappedf(clampf(x, 0.0, w), 0.1), "y": snappedf(clampf(y, 0.0, h), 0.1), "k": k, "pid": pid, "t": 6.0, "n": _fx_n, "nm": str(players[pid]["name"])})

func sell_value(it: Dictionary) -> int:
	return max(2, int(round(item_score(it) * 2.0 * (1.0 + RARITIES.find(str(it.get("r", "Common"))) * 0.5))))

func equip_inv_item(pid: String, idx: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	if idx < 0 or idx >= p["inv"].size(): return false
	var it: Dictionary = p["inv"][idx]
	var slot: String = it["slot"]
	if not Items.can_use(Items.kind_of(it), str(p["cls"])):
		log_line = "Only %s can use %s" % [Items.users_text(Items.kind_of(it)), it["name"]]
		return false
	var old: Dictionary = p["gear"].get(slot, _empty(slot))
	p["gear"][slot] = it
	old["slot"] = "weapon" if old.has("wt") else slot # a weapon taken out of the off hand stays a weapon
	if str(old.get("name", "")) == "Empty": p["inv"].remove_at(idx) # an empty slot goes nowhere
	else: p["inv"][idx] = old
	return true

## 6.3.0 a melee weapon of the bag into the off hand (what it held goes to the bag)
func equip_off(pid: String, idx: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	if idx < 0 or idx >= p["inv"].size(): return false
	var it: Dictionary = p["inv"][idx]
	if not Dual.fits_off(self, it):
		log_line = "Only melee weapons go in the off hand"; return false
	var old: Dictionary = p["gear"].get("off", _empty("off"))
	p["gear"]["off"] = it
	if str(old.get("name", "")) == "Empty": p["inv"].remove_at(idx)
	else: p["inv"][idx] = old
	_spawn_float(p["x"], p["y"] - 0.5, "OFF HAND", "crit")
	return true

# ---------- The forge: pieces of the bag are 0 to 19, the worn ones 100 + their place in Items.SLOTS ----------
const UP_MAX := 10
func item_at(p: Dictionary, idx: int) -> Dictionary:
	if idx >= 100: return p["gear"].get(Items.SLOTS[idx - 100], {}) if idx - 100 < Items.SLOTS.size() else {}
	return p["inv"][idx] if idx >= 0 and idx < p["inv"].size() else {}

func upgraded_value(it: Dictionary, up: int) -> int:
	var v0 := int(it.get("v0", it.get("v", 0)))
	return v0 + maxi(up, int(round(v0 * 0.06 * up)))

func upgrade_cost(it: Dictionary) -> int:
	var up := int(it.get("up", 0))
	var rar := 1.0 + RARITIES.find(str(it.get("r", "Common"))) * 0.5
	return int((15.0 + float(it.get("v0", it.get("v", 0))) * rar) * (1.0 + 0.5 * up))

func reforge_cost(it: Dictionary) -> int:
	return int(40.0 + float(it.get("v0", it.get("v", 0))) * 2.0 * (1.0 + RARITIES.find(str(it.get("r", "Common"))) * 0.5))

func can_upgrade(it: Dictionary) -> bool:
	return int(it.get("v", 0)) > 0 and int(it.get("up", 0)) < UP_MAX

func can_reforge(it: Dictionary) -> bool:
	return not it.is_empty() and _mod_count(it) > 0

func _mod_count(it: Dictionary) -> int:
	return int(MOD_COUNT.get(str(it.get("r", "Common")), 0)) + int(int(it.get("up", 0)) >= 5) + int(int(it.get("up", 0)) >= UP_MAX)

func _roll_mod(it: Dictionary) -> void:
	var r_idx := maxi(0, RARITIES.find(str(it.get("r", "Common"))))
	var mk: String = MOD_KEYS[rng.randi() % MOD_KEYS.size()]
	var mv := rng.randi_range(3, 6) + r_idx * 2 + int(floor_num / 15)
	if mk == "thorns": mv = 1 + r_idx + int(floor_num / 8)
	it["mods"][mk] = int(it["mods"].get(mk, 0)) + mv

func _pay(p: Dictionary, cost: int) -> bool:
	if int(p["gold"]) < cost:
		log_line = "Not enough gold, %dG needed" % cost
		return false
	p["gold"] = int(p["gold"]) - cost
	return true

## One more level for a piece: +6% strength, and a bonus stat at +5 and at +10
func upgrade_item(pid: String, idx: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	if it.is_empty() or not can_upgrade(it) or not _pay(p, upgrade_cost(it)): return false
	if not it.has("v0"): it["v0"] = int(it["v"])
	it["up"] = int(it.get("up", 0)) + 1
	it["v"] = upgraded_value(it, int(it["up"]))
	if int(it["up"]) in [5, UP_MAX]: _roll_mod(it)
	_spawn_float(p["x"], p["y"] - 0.5, "+%d" % it["up"], "gold")
	log_line = "%s upgraded to +%d" % [it["name"], it["up"]]
	return true

## New random bonus stats for a piece that has them
func reforge_item(pid: String, idx: int) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	if not can_reforge(it) or not _pay(p, reforge_cost(it)): return false
	it["mods"] = {}
	for _k in _mod_count(it): _roll_mod(it)
	_spawn_float(p["x"], p["y"] - 0.5, "REFORGED", "gold")
	log_line = "%s reforged" % it["name"]
	return true

## Aspects at the forge: Extract puts the aspect of a bag piece in the hero's book (the piece is gone),
## Imprint writes an aspect of the book on a Legendary or better piece (bag or worn)
func extract_aspect(pid: String, idx: int) -> bool:
	if not players.has(pid) or idx < 0 or idx >= 100: return false
	var p: Dictionary = players[pid]
	var it := item_at(p, idx)
	var a := str(it.get("asp", ""))
	if not Aspects.valid(a) or it.get("lk", false): return false
	if not _pay(p, Aspects.extract_cost(Items.tier_of(it), floor_num)): return false
	if not p.get("aspb") is Array: p["aspb"] = []
	var fresh: bool = not a in p["aspb"]
	if fresh: p["aspb"].append(a)
	p["inv"].remove_at(idx)
	_spawn_float(p["x"], p["y"] - 0.6, "ASPECT LEARNED!" if fresh else "ASPECT KNOWN", "crit" if fresh else "gold")
	log_line = ("Aspect learned, %s" if fresh else "Aspect already known, %s") % Aspects.name_of(a)
	return true

func imprint_aspect(pid: String, idx: int, a: String) -> bool:
	if not players.has(pid) or not Aspects.valid(a): return false
	var p: Dictionary = players[pid]
	if not a in Aspects.book(p): return false
	var it := item_at(p, idx)
	if not Aspects.can_hold(it, Items) or str(it.get("asp", "")) == a: return false
	if not _pay(p, Aspects.imprint_cost(Items.tier_of(it), floor_num)): return false
	it["asp"] = a
	title_item(it)
	_spawn_float(p["x"], p["y"] - 0.6, "IMPRINTED!", "crit")
	log_line = "%s imprinted on %s" % [Aspects.name_of(a), it["name"]]
	return true

## Attunes a piece (Epic or better) to a set the hero learned, for gold
func attune_set(pid: String, idx: int, k: String) -> bool:
	if not players.has(pid) or not Sets.valid(k): return false
	var p: Dictionary = players[pid]
	if not k in Sets.known(p): return false
	var it := item_at(p, idx)
	if not Sets.can_attune(it, Items) or str(it.get("set", "")) == k: return false
	if not _pay(p, Sets.attune_cost(Items.tier_of(it), floor_num)): return false
	it["set"] = k
	title_item(it)
	_spawn_float(p["x"], p["y"] - 0.6, "ATTUNED!", "crit")
	log_line = "%s attuned to the %s set" % [it["name"], Sets.name_of(k)]
	return true

## Auto equip on or off: off, drops always go to the bag (a piece that lights rooms or shows treasure stays on)
func toggle_auto_equip(pid: String) -> bool:
	if not players.has(pid): return false
	var p: Dictionary = players[pid]
	p["aeq"] = not auto_equip(p)
	log_line = "Auto equip %s" % ("on" if p["aeq"] else "off")
	return true

## The two full bag switches of the inventory: "sfl" Sell when full, "swp" Swap the worst
func toggle_bag_rule(pid: String, k: String) -> bool:
	if not players.has(pid) or not k in ["sfl", "swp"]: return false
	var p: Dictionary = players[pid]
	p[k] = not bool(p.get(k, false))
	log_line = "%s %s" % ["Sell when full" if k == "sfl" else "Swap the worst", "on" if p[k] else "off"]
	return true

## A locked piece is never sold and never replaced by a drop
func lock_item(pid: String, idx: int) -> bool:
	if not players.has(pid): return false
	var it := item_at(players[pid], idx)
	if it.is_empty() or str(it.get("name", "")) == "Empty": return false
	it["lk"] = not it.get("lk", false)
	return true

func unequip_item(pid: String, idx: int) -> bool:
	if not players.has(pid) or idx < 101 or idx - 100 >= Items.SLOTS.size(): return false # a weapon is always in hand
	var p: Dictionary = players[pid]; var slot: String = Items.SLOTS[idx - 100]
	var it: Dictionary = p["gear"].get(slot, {})
	if it.is_empty() or str(it.get("name", "")) == "Empty" or p["inv"].size() >= bag_cap(p): return false
	p["inv"].append(it)
	p["gear"][slot] = _empty(slot)
	return true

func sell_inv_item(pid: String, idx: int) -> int:
	if not players.has(pid): return 0
	var p: Dictionary = players[pid]
	if idx < 0 or idx >= p["inv"].size(): return 0
	if p["inv"][idx].get("lk", false): log_line = "%s is locked" % p["inv"][idx]["name"]; return 0
	var g := sell_value(p["inv"][idx])
	p["inv"].remove_at(idx)
	p["gold"] += g
	_spawn_float(p["x"], p["y"], "+%dG" % g, "gold")
	return g

# Sells every bag item that is worse than what is equipped in its slot
func sell_junk(pid: String) -> int:
	if not players.has(pid): return 0
	var p: Dictionary = players[pid]
	var total := 0
	for i in range(p["inv"].size() - 1, -1, -1):
		var it: Dictionary = p["inv"][i]
		if not it.get("lk", false) and item_score(it) <= item_score(p["gear"].get(it["slot"], {})) and RARITIES.find(str(it["r"])) < 4:
			total += sell_value(it)
			p["inv"].remove_at(i)
	p["gold"] += total
	if total > 0:
		_spawn_float(p["x"], p["y"], "+%dG" % total, "gold")
		log_line = "Junk sold for %dG" % total
	return total

func sort_inv(pid: String) -> void:
	if not players.has(pid): return
	var arr: Array = players[pid]["inv"]
	arr.sort_custom(func(a, b): return item_score(a) > item_score(b))

func sell_all_inv(pid: String) -> int:
	if not players.has(pid): return 0
	var p: Dictionary = players[pid]
	var total := 0
	for it in p["inv"]:
		if not it.get("lk", false): total += sell_value(it)
	p["inv"] = p["inv"].filter(func(it): return it.get("lk", false))
	p["gold"] += total
	if total > 0:
		_spawn_float(p["x"], p["y"], "+%dG" % total, "gold")
		log_line = "Spare gear sold for %dG" % total
	return total

func _tick_enemies(dt: float) -> void:
	for i in range(enemies.size() - 1, -1, -1):
		var e: Dictionary = enemies[i]
		if float(e.get("burn_t", 0.0)) > 0.0:
			e["burn_t"] = maxf(0.0, float(e["burn_t"]) - dt)
			e["burn_tick"] = float(e.get("burn_tick", 0.0)) + dt
			if e["burn_tick"] >= 0.6:
				e["burn_tick"] = 0.0
				var bd := maxi(2 + int(floor_num / 4), int(e.get("burn_d", 0)))
				e["hp"] -= bd
				_spawn_float(e["x"], e["y"], "-%d BRN" % bd, "crit", int(e["id"]))
		if float(e.get("psn_t", 0.0)) > 0.0:
			e["psn_t"] = maxf(0.0, float(e["psn_t"]) - dt)
			e["psn_tick"] = float(e.get("psn_tick", 0.0)) + dt
			if e["psn_tick"] >= 0.8:
				e["psn_tick"] = 0.0
				e["hp"] -= int(e.get("psn_d", 1))
				_spawn_float(e["x"], e["y"], "-%d PSN" % int(e.get("psn_d", 1)), "ok", int(e["id"]))
		Arms.tick_bleed(self, e, dt)
		if e.get("fled", false): # a new nemesis slips away to come back later
			slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": true, "rad": 0.9})
			enemies.remove_at(i)
			_count_kill(e)
			continue
		if e["hp"] <= 0 and not Deep.cheats_death(self, e):
			var killer_pid := _nearest_player_any(e["x"], e["y"])
			if killer_pid != "" and not e.get("boom", false):
				_award_enemy_kill(players[killer_pid], e)
			enemies.remove_at(i)
			_count_kill(e)
			_check_floor_clear_bonus()
			continue
		# Treasure Goblin escapes through a portal after a while
		if e["k"] == "Q" and e["state"] == "CHASE":
			if float(e["life"]) < 0.0: e["life"] = 12.0
			e["life"] = float(e["life"]) - dt
			if e["life"] <= 0.0:
				_spawn_float(e["x"], e["y"], "ESCAPED!", "err")
				log_line = "The Treasure Goblin escaped"
				enemies.remove_at(i)
				_count_kill(e)
				_check_floor_clear_bonus()
	if prof_on: _pf("en_dot_death")
	_tick_n += 1
	var c_rate := Curses.attack_rate(self) # Haste: monsters ready their blows twice as fast
	_dw_flush()
	for e in enemies:
		_dw_flush(); _dw_e = e.get("dw", false); _dt_e = Foes.of(e) # what the last one shot or cast keeps its mark
		if (_tick_n + int(e["id"])) % 12 == 0: _update_sleep(e)
		if e.get("zz", false): continue
		# Failsafe: a non-ghost enemy pushed into a wall is moved back to the nearest floor tile
		if e.get("ai", "") != "phase" and not _can_stand(e["x"], e["y"]):
			var fp := _find_free_near(Vector2i(int(e["x"]), int(e["y"])), 0)
			for r in range(1, 4):
				if _can_stand(fp.x + 0.5, fp.y + 0.5): break
				fp = _find_free_near(Vector2i(int(e["x"]), int(e["y"])), r)
			e["x"] = fp.x + 0.5; e["y"] = fp.y + 0.5
		e["cd"] = maxf(0.0, e["cd"] - dt * c_rate)
		e["flash"] = maxf(0.0, e["flash"] - dt)
		if float(e.get("fuse", 0.0)) > 0.0:
			e["fuse"] = float(e["fuse"]) - dt
			if e["fuse"] <= 0.0 and e["hp"] > 0:
				for pid in players.keys():
					var bp: Dictionary = players[pid]
					if bp["alive"] and Vector2(bp["x"] - e["x"], bp["y"] - e["y"]).length() < 1.8:
						_damage_player(bp, int(e["atk"]) * 2, "Ember Imp blast")
				slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": true, "rad": 3.2})
				_spawn_float(e["x"], e["y"], "BOOM!", "err")
				e["boom"] = true; e["hp"] = 0
			continue
		e["mem_t"] = maxf(0.0, e["mem_t"] - dt)
		if float(e.get("slow_t", 0.0)) > 0.0: e["slow_t"] = maxf(0.0, float(e["slow_t"]) - dt)
		if float(e.get("stun_t", 0.0)) > 0.0:
			e["stun_t"] = maxf(0.0, float(e["stun_t"]) - dt)
			e["tele_t"] = 0.0; e["chg_t"] = 0.0
			continue

		if e.has("pull_t"): Deep.pull(self, e, dt, 8.0 if e["k"] == "B" else 6.0)
		# Telegraph -> Charge execution
		if e["tele_t"] > 0.0:
			e["tele_t"] -= dt
			if e["tele_t"] <= 0.0:
				e["chg_t"] = 0.38
			continue
		if e["chg_t"] > 0.0:
			e["chg_t"] -= dt
			var nx: float = e["x"] + e["chg_dx"] * float(e["spd"]) * 3.1 * dt
			var ny: float = e["y"] + e["chg_dy"] * float(e["spd"]) * 3.1 * dt
			if _can_stand(nx, e["y"]): e["x"] = nx
			if _can_stand(e["x"], ny): e["y"] = ny
			for pid in players.keys():
				var p: Dictionary = players[pid]
				if p["alive"] and Vector2(p["x"] - e["x"], p["y"] - e["y"]).length() < 0.75:
					_pierce = e.get("dw", false)
					_dmg_type = Foes.of(e); _dmg_odds = Foes.chance(e)
					_damage_player(p, int(e["atk"]) + 1, str(e["name"]) + " Charge")
					e["chg_t"] = 0.0; break
			continue

		if float(e.get("dtn_t", 0.0)) > 0.0 and _chase_demon(e, dt): continue # the Summoner's demon roared at it
		var lord: bool = e["k"] == "B" and int(e.get("bk", 0)) >= VOID_WARDEN
		var tpid := _nearest_visible_player(e["x"], e["y"], LORD_SIGHT if lord else 7.5)
		if float(e.get("tnt_t", 0.0)) > 0.0: # taunted: only the tank matters
			e["tnt_t"] = float(e["tnt_t"]) - dt
			var tk := str(e.get("tnt", ""))
			if players.has(tk) and players[tk]["alive"] and not dbg_hide.has(tk) and float(players[tk].get("hide_t", 0.0)) <= 0.0:
				e["hunt"] = tk; e["hunt_t"] = maxf(float(e.get("hunt_t", 0.0)), 1.0)
				var tq: Dictionary = players[tk]
				tpid = tk if Vector2(tq["x"] - e["x"], tq["y"] - e["y"]).length() < 12.0 and has_los(e["x"], e["y"], tq["x"], tq["y"]) else ""
			else: e["tnt_t"] = 0.0
		if not _bodies.is_empty() and float(e["cd"]) <= 0.0 and float(e.get("tnt_t", 0.0)) <= 0.0 and float(e.get("tele_t", 0.0)) <= 0.0:
			var hd := 0.8
			if tpid != "": hd = minf(hd, Vector2(players[tpid]["x"] - e["x"], players[tpid]["y"] - e["y"]).length())
			var mn := _minion_in_reach(e, hd)
			if not mn.is_empty(): # a minion is in the way: it takes the blow
				e["cd"] = 0.95
				_hurt_minion(mn, int(e["atk"]), str(e["name"]))
				continue
		if tpid != "":
			var p: Dictionary = players[tpid]
			if e["state"] != "CHASE" and str(e.get("hunt", "")) == "": _alert_pack(e, tpid)
			e["state"] = "CHASE"
			e["mem_x"] = p["x"]; e["mem_y"] = p["y"]; e["mem_t"] = 4.5
			e["hunt"] = tpid; e["hunt_t"] = LORD_HUNT_T if lord else HUNT_T
			var diff := Vector2(p["x"] - e["x"], p["y"] - e["y"])
			var dist := diff.length()
			var dir := diff / maxf(0.01, dist)
			var walk := _walk_dir(e, tpid, dir) # around walls when the straight way is blocked
			if e["k"] == "N": e["face_x"] = dir.x; e["face_y"] = dir.y
			var ai: String = e["ai"]
			if ai == "flee":
				_move_enemy(e, -dir, dt)
				continue
			if str(e.get("affix", "")) != "": Elites.tick(self, e, p, dir, dist, dt)
			if Deep.DEFS.has(e["k"]): Deep.act(self, e, p, dir, dist, dt)
			elif VoidR.DEFS.has(e["k"]): VoidR.act(self, e, p, dir, dist, dt)
			if ai == "boss" and int(e.get("bk", -1)) >= 0:
				_boss_phase(e, p, dir, dt)

			if dist < 0.8 and e["cd"] <= 0.0:
				e["cd"] = 0.95
				_pierce = e.get("dw", false)
				_dmg_type = Foes.of(e); _dmg_odds = Foes.chance(e)
				_damage_player(p, Elites.melee_atk(e), str(e["name"]))
				Elites.on_melee(self, e, p)
				Muts.on_enemy_melee(self, e) # Bloodmoon
				if ai == "vamp" or Elites.has(e, "Vampiric"):
					e["hp"] = min(e["max_hp"], e["hp"] + max(1, int(e["atk"] / 2)))
					_spawn_float(e["x"], e["y"], "+HP", "ok")
				if e["k"] in ["S", "K", "Z"]:
					p["poison_t"] = 3.5
				elif e["k"] in ["R", "H"]:
					p["slow_t"] = 2.5
			elif (ai == "charger" or ai == "boss") and dist > 2.2 and dist < 5.8 and e["cd"] <= 0.0:
				e["cd"] = 2.6; e["tele_t"] = 0.55; e["chg_dx"] = dir.x; e["chg_dy"] = dir.y
			elif ai == "kiter":
				if dist < 2.6:
					_move_enemy(e, -dir, dt) # Kite away!
				elif dist > 5.0:
					_move_enemy(e, walk, dt)
				if e["cd"] <= 0.0 and dist < 6.5:
					e["cd"] = 1.7
					projectiles.append({"x": e["x"], "y": e["y"], "vx": dir.x * 4.6, "vy": dir.y * 4.6, "dmg": e["atk"], "t": 1.8, "from_player": false, "col": "enemy"})
			elif ai == "lich":
				if dist < 3.0: _move_enemy(e, -dir, dt)
				if e["cd"] <= 0.0:
					e["cd"] = 2.1
					for a in [0.0, PI * 0.5, PI, PI * 1.5]:
						projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * 4.5, "vy": sin(a) * 4.5, "dmg": e["atk"], "t": 1.9, "from_player": false, "col": "enemy"})
			elif ai == "necro" or (ai == "boss" and e["cd"] <= 0.0):
				if dist < 2.8: _move_enemy(e, -dir, dt)
				if e["cd"] <= 0.0:
					e["cd"] = 2.2
					var base_a := dir.angle()
					var spread := [-0.35, 0.0, 0.35] if ai == "necro" else [-0.5, -0.25, 0.0, 0.25, 0.5]
					for s in spread:
						var a: float = base_a + float(s)
						projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * 4.2, "vy": sin(a) * 4.2, "dmg": e["atk"], "t": 1.8, "from_player": false, "col": "enemy"})
			elif ai == "bomber":
				if dist < 1.4:
					e["fuse"] = 0.7; _spawn_float(e["x"], e["y"] - 0.4, "!!", "err")
				else:
					_move_enemy(e, walk, dt)
			elif ai == "shield":
				e["face_x"] = dir.x; e["face_y"] = dir.y
				_move_enemy(e, walk, dt)
			elif ai == "flank" and walk == dir:
				var perp := Vector2(-dir.y, dir.x) * (1.0 if int(e["id"]) % 2 == 0 else -1.0)
				_move_enemy(e, (dir + perp * 0.45).normalized(), dt)
			else:
				_move_enemy(e, walk, dt)
			if lord and dist > 1.6 and float(e["tele_t"]) <= 0.0: _move_enemy(e, walk, dt * LORD_RUSH) # it never lets you breathe
		elif _hunting(e):
			# It saw you before: it follows the real way to you, around walls and through corridors
			e["state"] = "CHASE"
			e["hunt_t"] = float(e["hunt_t"]) - dt
			var hp: Dictionary = players[e["hunt"]]
			var hd := _path_dir(e, str(e["hunt"]))
			if hd == Vector2.ZERO: hd = Vector2(hp["x"] - e["x"], hp["y"] - e["y"]).normalized()
			_move_enemy(e, hd, dt * (1.0 + LORD_RUSH * 1.5) if lord else dt) # a lord runs you down across the floor
		elif e["mem_t"] > 0.0:
			var mdiff := Vector2(e["mem_x"] - e["x"], e["mem_y"] - e["y"])
			if mdiff.length() > 0.4:
				_move_enemy(e, mdiff.normalized(), dt)
			else:
				e["mem_t"] = 0.0; e["state"] = "PATROL"
		else:
			e["state"] = "PATROL"
			e["pat_t"] -= dt
			if e["pat_t"] <= 0.0:
				e["pat_t"] = rng.randf_range(1.2, 2.5)
				var ang := rng.randf() * TAU
				e["pat_dx"] = cos(ang); e["pat_dy"] = sin(ang)
			_move_enemy(e, Vector2(e["pat_dx"], e["pat_dy"]) * 0.45, dt)
	_dw_flush()
	if prof_on: _pf("en_ai")

# ---------- Deep bosses test the team ----------
# F30 Crush: a huge blow on one hero. A tank in its path takes it instead; walls and distance also break it.
# F45 Doom: one hero bleeds life until healed enough. F60 Burden: everyone must share one circle.
const CRUSH_T := 2.6
const DOOM_T := 10.0

func boss_mechs() -> Array:
	var m: Array = []
	if floor_num >= 30: m.append("crush")
	if floor_num >= 45: m.append("doom")
	if floor_num >= 60: m.append("soak")
	return m

func _depth01() -> float: # 0 at floor 30, 1 from floor 100 on
	return clampf((floor_num - 30) / 70.0, 0.0, 1.0)

# Damage that ignores armor: a share of the hero's own life
func _true_damage(p: Dictionary, frac: float, src: String) -> void:
	var dmg := maxi(1, int(p["max_hp"] * frac))
	p["hp"] = int(p["hp"]) - dmg; p["flash"] = 0.16
	_spawn_float(p["x"], p["y"], "-%d" % dmg, "err", _float_src(p))
	if p["hp"] <= 0 and (_dbg_save(p) or _eternal_save(p)): return
	if p["hp"] <= 0:
		p["hp"] = 0; p["alive"] = false
		log_line = "%s was slain by %s" % [p["name"], src]

func _living() -> Array:
	return players.keys().filter(func(i): return players[i]["alive"])

func _boss_mech(e: Dictionary, p: Dictionary, dt: float) -> void:
	if float(e.get("cr_t", 0.0)) > 0.0: return
	e["mech_t"] = float(e.get("mech_t", 6.0)) - dt
	if e["mech_t"] > 0.0: return
	e["mech_t"] = 8.0 if e["enr"] else 11.0
	var pool := boss_mechs()
	var live := _living()
	if pool.is_empty() or live.is_empty(): return
	var n := int(e.get("mech_n", 0)); e["mech_n"] = n + 1
	var vid: String = live[rng.randi() % live.size()]
	var v: Dictionary = players[vid]
	match str(pool[n % pool.size()]):
		"crush":
			e["cr_t"] = CRUSH_T
			# Prefers whoever is not a tank
			var soft := live.filter(func(i): return not is_tank(players[i]) and Vector2(players[i]["x"] - e["x"], players[i]["y"] - e["y"]).length() < 9.0)
			if not soft.is_empty(): vid = soft[rng.randi() % soft.size()]
			else: vid = str(players.find_key(p))
			e["cr_id"] = vid
			log_line = "%s readies Crush on %s. A tank must step in" % [e["name"], players[vid]["name"]]
		"doom":
			v["doom_t"] = DOOM_T if live.size() > 1 else DOOM_T * 0.6
			v["doom"] = v["max_hp"] * (0.22 + 0.13 * _depth01())
			log_line = "%s is doomed. Heal them before it ends" % v["name"]
			_spawn_float(v["x"], v["y"] - 0.4, "DOOMED!", "err")
		"soak":
			zones.append({"x": v["x"], "y": v["y"], "rad": 1.9, "t": 3.2, "max": 3.2, "dmg": 0, "slow": false, "soak": true})
			log_line = "Burden. Everyone into the golden circle"

# Runs for every boss, even when its victim hides
func _tick_crush(e: Dictionary, dt: float) -> void:
	if float(e.get("cr_t", 0.0)) <= 0.0: return
	var vid := str(e.get("cr_id", ""))
	if not players.has(vid) or not players[vid]["alive"]:
		e["cr_t"] = 0.0; return
	var v: Dictionary = players[vid]
	# A tank in the path, or one taunting close by, steals the blow
	if not is_tank(v):
		var a := Vector2(e["x"], e["y"]); var b := Vector2(v["x"], v["y"])
		for pid in players.keys():
			var q: Dictionary = players[pid]
			if not q["alive"] or not is_tank(q): continue
			var qp := Vector2(q["x"], q["y"])
			var near_line := Geometry2D.get_closest_point_to_segment(qp, a, b).distance_to(qp) < 0.9
			if near_line or (float(q.get("taunt_t", 0.0)) > 0.0 and qp.distance_to(a) < 5.0):
				e["cr_id"] = pid; v = q
				_spawn_float(q["x"], q["y"] - 0.4, "INTERCEPT!", "gold")
				break
	e["cr_t"] = maxf(0.0, float(e["cr_t"]) - dt)
	if e["cr_t"] > 0.0: return
	if Vector2(v["x"] - e["x"], v["y"] - e["y"]).length() > 9.0 or not has_los(e["x"], e["y"], v["x"], v["y"]):
		_spawn_float(v["x"], v["y"], "ESCAPED", "ok"); return
	if float(v["invuln"]) > 0.5: # Holy Aegis and ultimates block it, a dash does not
		_spawn_float(v["x"], v["y"], "BLOCKED", "ok"); return
	slashes.append({"x": v["x"], "y": v["y"], "t": 0.25, "crit": true, "rad": 1.6})
	_true_damage(v, 0.25 + 0.10 * _depth01() if is_tank(v) else 0.60 + 0.32 * _depth01(), "a CRUSH")

func _tick_doom(p: Dictionary, dt: float) -> void:
	p["doom_t"] = maxf(0.0, float(p["doom_t"]) - dt)
	if not boss_alive():
		p["doom_t"] = 0.0; return
	p["doom_tick"] = float(p.get("doom_tick", 0.0)) + dt
	if p["doom_tick"] >= 1.0:
		p["doom_tick"] = 0.0
		var per := 0.07 + 0.05 * _depth01()
		_true_damage(p, per if players.size() > 1 else per * 0.6, "Doom")

# The fewer shoulders, the heavier. A tank counts as two. Nobody inside: everybody pays.
func _burst_soak(z: Dictionary) -> void:
	var live := _living()
	var inside: Array = []; var heads := 0
	for pid in live:
		var p: Dictionary = players[pid]
		if Vector2(p["x"] - z["x"], p["y"] - z["y"]).length() <= float(z["rad"]):
			inside.append(p); heads += 2 if is_tank(p) else 1
	if inside.is_empty():
		for pid in live: _true_damage(players[pid], 0.55, "the Burden")
		return
	var each := clampf(0.35 * live.size() / heads, 0.12, 0.9)
	for p in inside: _true_damage(p, each, "the Burden")

func _boss_phase(e: Dictionary, p: Dictionary, dir: Vector2, dt: float) -> void:
	var kind: Dictionary = BOSS_KINDS[clampi(int(e["bk"]), 0, BOSS_KINDS.size() - 1)]
	if not e["enr"] and e["hp"] <= e["max_hp"] / 2:
		e["enr"] = true
		e["spd"] = float(e["spd"]) * 1.3
		e["atk"] = int(round(e["atk"] * 1.2))
		e["sp_t"] = 0.5
		log_line = "%s is enraged" % e["name"]
		_spawn_float(e["x"], e["y"] - 0.6, "ENRAGED!", "err")
		for _m in 2: _spawn_minion(str(kind["minion"]), e["x"], e["y"])
	_boss_mech(e, p, dt)
	e["zn_t"] = float(e.get("zn_t", 2.5)) - dt
	if e["zn_t"] <= 0.0:
		e["zn_t"] = 3.4 if e["enr"] else 4.6
		_boss_zones(e, str(kind["zone"]), dir)
	e["sp_t"] = float(e["sp_t"]) - dt
	if e["sp_t"] > 0.0: return
	e["sp_t"] = 3.2 if e["enr"] else 5.0
	var dmg := int(e["atk"])
	if int(e["bk"]) >= VOID_WARDEN: # the lords of the Void keep calling their servants
		var mine := 0
		for o in enemies:
			if o.get("minion", false) and str(o["k"]) == str(kind["minion"]): mine += 1
		if mine < 6:
			for _m in (2 if e["enr"] else 1): _spawn_minion(str(kind["minion"]), e["x"], e["y"])
	match str(kind["special"]):
		"summon":
			var alive := 0
			for o in enemies:
				if o.get("minion", false): alive += 1
			if alive < 4: _spawn_minion(str(kind["minion"]), e["x"], e["y"])
		"charge":
			e["tele_t"] = 0.4; e["chg_dx"] = dir.x; e["chg_dy"] = dir.y
		"nova":
			for k in 12:
				var a := k * TAU / 12.0
				projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * 4.0, "vy": sin(a) * 4.0, "dmg": dmg, "t": 2.0, "from_player": false, "col": "ice"})
		"shock":
			for k in 16:
				var a := k * TAU / 16.0
				projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * 3.2, "vy": sin(a) * 3.2, "dmg": dmg + 1, "t": 1.4, "from_player": false, "col": "enemy"})
		"spiral":
			var base: float = time_s * 1.7
			for k in 8:
				var a := base + k * TAU / 8.0
				projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * 4.6, "vy": sin(a) * 4.6, "dmg": dmg, "t": 2.0, "from_player": false, "col": "enemy"})
		"coils", "gaze", "storm", "gravity": Deep.boss_special(self, e, kind, dir)
		"hollow", "choir", "devour", "invert", "static", "unmake": VoidR.boss_special(self, e, kind, dir)
		"inferno": # the Archdemon: a double spiral of fire and its knights
			var base2: float = time_s * 2.1
			for k in 14:
				var a := base2 + k * TAU / 14.0
				var sp := 4.2 if k % 2 == 0 else 3.0
				projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * sp, "vy": sin(a) * sp, "dmg": dmg, "t": 2.4, "from_player": false, "col": "fire"})
			var guards := 0
			for o in enemies:
				if o.get("minion", false): guards += 1
			if guards < 3: _spawn_minion(str(kind["minion"]), e["x"], e["y"])
		"blink":
			var ang := rng.randf() * TAU
			var bx: float = p["x"] + cos(ang) * 2.5; var by: float = p["y"] + sin(ang) * 2.5
			if _can_stand(bx, by):
				e["x"] = bx; e["y"] = by
				_spawn_float(bx, by, "BLINK", "err")
			for s2 in [-0.3, 0.0, 0.3]:
				var a2: float = Vector2(p["x"] - e["x"], p["y"] - e["y"]).angle() + float(s2)
				projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a2) * 5.0, "vy": sin(a2) * 5.0, "dmg": dmg, "t": 1.6, "from_player": false, "col": "enemy"})

# Ground attacks: red circles warn first, then hit everyone still inside (dash also avoids them)
func _boss_zones(e: Dictionary, style: String, dir: Vector2) -> void:
	var warn := 0.9 if e["enr"] else 1.1
	var dmg := int(round(e["atk"] * 1.3)) + 1
	var c := Vector2(e["x"], e["y"])
	match style:
		"slam": # huge hit around the boss
			_add_zone(c, 2.5, warn, dmg)
		"line": # cracks run from the boss toward the hero
			for k in 5: _add_zone(c + dir * (1.2 + k * 1.3), 0.8, warn * 0.7 + k * 0.14, dmg)
		"ring": # frozen ring: safe close to the boss or far away
			for k in 10: _add_zone(c + Vector2.from_angle(k * TAU / 10.0) * 2.8, 0.85, warn, dmg, true)
		"wave": Deep.wave(self, c, warn, dmg)
		"cross": # a cross through the boss, the diagonals are safe
			var tilt := 0.0 if rng.randf() < 0.5 else PI * 0.25
			for k in 4:
				for step in 3: _add_zone(c + Vector2.from_angle(tilt + k * PI * 0.5) * (1.0 + step * 1.4), 0.75, warn + step * 0.12, dmg)
		_: # "rain" / "meteor": circles over every hero plus some around them
			for pid in players.keys():
				var p: Dictionary = players[pid]
				if not p["alive"]: continue
				var hp := Vector2(p["x"], p["y"])
				_add_zone(hp, 1.2, warn, dmg)
				for _k in (4 if style == "meteor" else 2):
					_add_zone(hp + Vector2.from_angle(rng.randf() * TAU) * rng.randf_range(1.6, 3.2), 0.9, warn + rng.randf() * 0.5, dmg)

func _add_zone(pos: Vector2, rad: float, t: float, dmg: int, slow: bool = false) -> void:
	if _tile(int(floor(pos.x)), int(floor(pos.y))) == "#": return
	zones.append({"x": pos.x, "y": pos.y, "rad": rad, "t": t, "max": t, "dmg": dmg, "slow": slow})

func _tick_zones(dt: float) -> void:
	for e in enemies:
		if e["k"] == "B": _tick_crush(e, dt)
	for i in range(zones.size() - 1, -1, -1):
		var z: Dictionary = zones[i]
		z["t"] = float(z["t"]) - dt
		if z["t"] > 0.0: continue
		zones.remove_at(i)
		if z.get("soak", false):
			_burst_soak(z); continue
		slashes.append({"x": z["x"], "y": z["y"], "t": 0.2, "crit": true, "rad": float(z["rad"]) * 1.4})
		for pid in players.keys():
			var p: Dictionary = players[pid]
			if not p["alive"] or p["invuln"] > 0.0: continue
			if Vector2(p["x"] - z["x"], p["y"] - z["y"]).length() <= float(z["rad"]):
				_pierce = z.get("dw", false)
				_dmg_type = str(z.get("dt", "ice" if z.get("slow", false) else "necro")); _dmg_odds = Foes.CHANCE * 1.5
				_damage_player(p, int(z["dmg"]), "Boss attack")
				if z.get("slow", false): p["slow_t"] = 2.0

# ---------- Finding the way: one distance map per hero, shared by every enemy ----------
const HUNT_T := 12.0   # seconds an enemy keeps looking for a hero it saw
const LORD_SIGHT := 15.0   # a lord of the Void sees twice as far
const LORD_HUNT_T := 1.0e9 # and once it saw you it never stops hunting (only hiding or death breaks it)
const LORD_RUSH := 0.45    # extra speed while it closes in
const FLOW_R := 26     # steps the map reaches around the hero
var _walls := PackedByteArray()
var _mask_ok := false
var _flows := {}       # pid -> [tile, time, PackedInt32Array]

func _hunting(e: Dictionary) -> bool:
	if float(e.get("hunt_t", 0.0)) <= 0.0: return false
	var pid := str(e.get("hunt", ""))
	if not players.has(pid) or not players[pid]["alive"] or float(players[pid].get("hide_t", 0.0)) > 0.0 or dbg_hide.has(pid):
		e["hunt_t"] = 0.0; e["hunt"] = ""
		if e["k"] == "B" and int(e.get("bk", 0)) >= VOID_WARDEN: # a lord that lost its prey takes the next hero, wherever it is
			var nx := _nearest_player_any(e["x"], e["y"])
			if nx != "" and float(players[nx].get("hide_t", 0.0)) <= 0.0 and not dbg_hide.has(nx):
				e["hunt"] = nx; e["hunt_t"] = LORD_HUNT_T; return true
		return false
	return true

# The first one to see you warns the others close by
func _alert_pack(e: Dictionary, pid: String) -> void:
	for o in enemies:
		if o == e or o.get("zz", false) or str(o.get("ai", "")) == "flee": continue
		if absf(o["x"] - e["x"]) < 6.0 and absf(o["y"] - e["y"]) < 6.0 and float(o.get("hunt_t", 0.0)) <= 0.0:
			o["hunt"] = pid; o["hunt_t"] = HUNT_T * 0.7

func _wall_mask() -> PackedByteArray:
	if _mask_ok and _walls.size() == w * h: return _walls
	_walls.resize(w * h)
	for y in h:
		var row := grid[y] if y < grid.size() else ""
		for x in w:
			_walls[y * w + x] = 1 if x >= row.length() or _solid(row[x]) else 0
	_mask_ok = true
	return _walls

func _flow(pid: String) -> PackedInt32Array:
	var p: Dictionary = players[pid]
	var at := Vector2i(int(p["x"]), int(p["y"]))
	var f: Array = _flows.get(pid, [])
	if not f.is_empty() and (f[0] == at or time_s - float(f[1]) < 0.3): return f[2]
	var m := _wall_mask()
	var d := PackedInt32Array(); d.resize(w * h); d.fill(-1)
	if at.x < 0 or at.y < 0 or at.x >= w or at.y >= h: return d
	var q := PackedInt32Array(); q.resize(w * h)
	var head := 0; var tail := 0
	var s := at.y * w + at.x
	d[s] = 0; q[tail] = s; tail += 1
	while head < tail:
		var c := q[head]; head += 1
		var dc := d[c]
		if dc >= FLOW_R: continue
		var cx := c % w
		for n in [c - 1 if cx > 0 else -1, c + 1 if cx < w - 1 else -1, c - w, c + w]:
			if n < 0 or n >= w * h or d[n] >= 0 or m[n] == 1: continue
			d[n] = dc + 1; q[tail] = n; tail += 1
	_flows[pid] = [at, time_s, d]
	return d

# Next step on the shortest way to the hero, ZERO when the map does not reach the enemy
func _path_dir(e: Dictionary, pid: String) -> Vector2:
	var d := _flow(pid)
	var ex := int(e["x"]); var ey := int(e["y"])
	if ex < 1 or ey < 1 or ex >= w - 1 or ey >= h - 1: return Vector2.ZERO
	var cur := d[ey * w + ex]
	if cur < 0: return Vector2.ZERO
	var p: Dictionary = players[pid]
	if cur == 0: return Vector2(p["x"] - e["x"], p["y"] - e["y"]).normalized()
	var m := _walls
	var best := cur; var to := Vector2i(-1, -1)
	for o in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1), Vector2i(1, 1), Vector2i(-1, 1), Vector2i(1, -1), Vector2i(-1, -1)]:
		var v := d[(ey + o.y) * w + ex + o.x]
		if v < 0 or v >= best: continue
		if o.x != 0 and o.y != 0 and (m[ey * w + ex + o.x] == 1 or m[(ey + o.y) * w + ex] == 1): continue # no cutting corners
		best = v; to = Vector2i(ex + o.x, ey + o.y)
	if to.x < 0: return Vector2.ZERO
	return (Vector2(to.x + 0.5, to.y + 0.5) - Vector2(e["x"], e["y"])).normalized()

# Straight at the hero when the body fits through, else along the map
func _walk_dir(e: Dictionary, pid: String, dir: Vector2) -> Vector2:
	if (_tick_n + int(e["id"])) % 4 == 0 or not e.has("blk"):
		var p: Dictionary = players[pid]
		var side := Vector2(-dir.y, dir.x) * (P_RAD + 0.04)
		e["blk"] = not (has_los(e["x"] + side.x, e["y"] + side.y, p["x"] + side.x, p["y"] + side.y) and has_los(e["x"] - side.x, e["y"] - side.y, p["x"] - side.x, p["y"] - side.y))
	if not e["blk"]: return dir
	var pd := _path_dir(e, pid)
	return pd if pd != Vector2.ZERO else dir

func _move_enemy(e: Dictionary, dir: Vector2, dt: float) -> void:
	var spd: float = e["spd"] * (0.5 if float(e.get("slow_t", 0.0)) > 0.0 else 1.0)
	var dx: float = dir.x * spd * dt
	var dy: float = dir.y * spd * dt
	if e.get("ai", "") == "phase":
		# Wraith only phases when actively chasing so it never gets stuck inside walls idle
		if e.get("state", "") == "CHASE" or _tile(int(floor(e["x"])), int(floor(e["y"]))) == "#":
			e["x"] = clampf(e["x"] + dx, 1.5, float(w) - 1.5)
			e["y"] = clampf(e["y"] + dy, 1.5, float(h) - 1.5)
			return
	if absf(dx) > 0.0001:
		var nx: float = e["x"] + dx
		if _can_stand(nx, e["y"]): e["x"] = nx
		else:
			var cy: float = floor(e["y"]) + 0.5
			if absf(cy - float(e["y"])) > 0.02 and _can_stand(nx, cy):
				e["y"] += signf(cy - float(e["y"])) * minf(absf(cy - float(e["y"])), absf(dx))
	if absf(dy) > 0.0001:
		var ny: float = e["y"] + dy
		if _can_stand(e["x"], ny): e["y"] = ny
		else:
			var cx: float = floor(e["x"]) + 0.5
			if absf(cx - float(e["x"])) > 0.02 and _can_stand(cx, ny):
				e["x"] += signf(cx - float(e["x"])) * minf(absf(cx - float(e["x"])), absf(dy))

func update_visibility() -> void:
	vis_rev += 1
	if is_safe:
		explored.fill(1); visible_map.fill(1); return
	visible_map.fill(0)
	_sight_cache.clear()
	_see_all()

func _see_all() -> void:
	var old := _sight_cache
	_sight_cache = {}
	var from: Array = []
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if p["alive"]: from.append(Vector3i(int(p["x"]), int(p["y"]), sight(p)))
	var heroes := from.size()
	for q in _lit:
		for i in heroes:
			if absi(q.x - from[i].x) < 30 and absi(q.y - from[i].y) < 24:
				from.append(Vector3i(q.x, q.y, BRAZIER_RAD)); break
	for k in from:
		var seen: PackedInt32Array = old[k] if old.has(k) else _see_from(k.x, k.y, k.z)
		_sight_cache[k] = seen
		for i in seen:
			visible_map[i] = 1
			explored[i] = 1

# Recursive shadow casting: every tile is looked at about once, however far the hero sees
const OCTANTS := [[1, 0, 0, 1], [0, 1, 1, 0], [0, -1, 1, 0], [-1, 0, 0, 1], [-1, 0, 0, -1], [0, -1, -1, 0], [0, 1, -1, 0], [1, 0, 0, -1]]
func _see_from(cx: int, cy: int, rad: int) -> PackedInt32Array:
	var out := PackedInt32Array()
	if cx < 0 or cy < 0 or cx >= w or cy >= h: return out
	out.append(cy * w + cx)
	for o in OCTANTS: _cast(out, cx, cy, rad, 1, 1.0, 0.0, o)
	return out

func _cast(out: PackedInt32Array, cx: int, cy: int, rad: int, row: int, start: float, end: float, o: Array) -> void:
	if start < end: return
	var stop := false
	var next := start
	for d in range(row, rad + 1):
		if stop: return
		for dx in range(-d, 1):
			var l := (dx - 0.5) / (-d + 0.5); var r := (dx + 0.5) / (-d - 0.5)
			if start < r: continue
			if end > l: break
			var x: int = cx + dx * int(o[0]) - d * int(o[1]); var y: int = cy + dx * int(o[2]) - d * int(o[3])
			var out_of := x < 0 or y < 0 or x >= w or y >= h
			if not out_of and dx * dx + d * d <= rad * rad + rad: out.append(y * w + x)
			var wall := out_of or _solid(grid[y][x])
			if stop:
				if wall: next = r
				else: stop = false; start = next
			elif wall and d < rad:
				stop = true
				_cast(out, cx, cy, rad, d + 1, start, l, o)
				next = r

## 5.25.0: the same walk as before, but it reads the wall mask (one byte a tile) instead of cutting a
## one letter string out of the map at every step. A Horde floor asks this tens of thousands of times a second.
func has_los(x0: float, y0: float, x1: float, y1: float) -> bool:
	var diff := Vector2(x1 - x0, y1 - y0) # the same steps to the last bit: a Vector2, like before
	var steps := int(ceil(diff.length() * 3.0))
	if steps <= 1: return true
	var m := _wall_mask()
	var ex := int(floor(x1)); var ey := int(floor(y1))
	for i in range(1, steps):
		var t := float(i) / float(steps)
		var cx := int(floor(x0 + diff.x * t))
		var cy := int(floor(y0 + diff.y * t))
		if cx == ex and cy == ey: break
		if cx < 0 or cy < 0 or cx >= w or cy >= h or m[cy * w + cx] == 1: return false
	return true

func is_tile_visible(x: int, y: int) -> bool:
	if x < 0 or y < 0 or x >= w or y >= h: return false
	return visible_map[y * w + x] == 1

func is_tile_explored(x: int, y: int) -> bool:
	if x < 0 or y < 0 or x >= w or y >= h: return false
	return explored[y * w + x] == 1

## 5.21.0: set right before _damage_player when the blow comes from a Deathbound boss (a dark wish):
## it skips armor, dodge, block, the tank's guard and every gear or talent defense. Spell buffs
## (Bone Shield, Avatar of War, holy circles, the Paladin's aura, Guardian Angel) still protect.
var _pierce := false
## Enemy shots and boss circles made while a Deathbound boss acts carry its mark (see _tick_enemies)
var _dw_e := false; var _dw_pr := 0; var _dw_zn := 0
var _dt_e := "" ## 6.6.0 the damage type of the monster acting now: its shots and zones carry it
var _dmg_type := "" ## the type of the blow _damage_player is landing ("" = from its source)
var _dmg_odds := -1.0 ## the chance of its effect (-1 = Foes.CHANCE)
var _hit_el := "" ## the school of the spell _hit_enemy is landing (monsters weak or hard against it)
func _dw_flush() -> void:
	if _dw_e:
		for i in range(mini(_dw_pr, projectiles.size()), projectiles.size()): projectiles[i]["dw"] = true
		for i in range(mini(_dw_zn, zones.size()), zones.size()): zones[i]["dw"] = true
	if _dt_e != "": # 6.6.0 what a monster shot or cast is of its type
		for i in range(mini(_dw_pr, projectiles.size()), projectiles.size()):
			if not projectiles[i].get("from_player", false) and not projectiles[i].has("dt"): projectiles[i]["dt"] = _dt_e
		for i in range(mini(_dw_zn, zones.size()), zones.size()):
			if not zones[i].has("dt"): zones[i]["dt"] = _dt_e
	_dw_e = false; _dt_e = ""; _dw_pr = projectiles.size(); _dw_zn = zones.size()

func _damage_player(p: Dictionary, raw: int, src: String) -> void:
	var pierce := _pierce; _pierce = false
	var dtype := _dmg_type if _dmg_type != "" else Foes.src_type(src); _dmg_type = ""
	var odds := _dmg_odds if _dmg_odds >= 0.0 else Foes.CHANCE; _dmg_odds = -1.0
	if p["invuln"] > 0.0: return
	var foe := src != "Spike Trap"
	if foe: raw = Curses.blow(self, p, raw) # Brittle Bones
	if not pierce and (rng.randi() % 100 < gpow(p, "Leather") or randf() * 100.0 < ev(p, "dodge") + Arms.fx(p, "dodge") + Attrs.dodge(p, Arms.weights(p))):
		p["invuln"] = 0.2; _spawn_float(p["x"], p["y"], "DODGE", "ok"); return
	var total_def: int = 0 if pierce else int((int(p["def"]) + gear_stat(p, "def") + int(p["m_def"]) - 1) * Foes.def_mult(p)) # an armor broken by a pierce holds half
	var dmg: int = maxi(1, raw if pierce else maxi(raw - total_def, ceili(raw * chip_damage())))
	if not pierce:
		if is_tank(p): dmg = maxi(1, int(dmg * 0.65)) # tanks shrug off a third of every hit
		if float(p["hp"]) < float(p["max_hp"]) * 0.3: dmg = maxi(1, dmg - dmg * gpow(p, "Helm") / 100)
		if rng.randi() % 100 < gpow(p, "Shield"):
			dmg = 1; _spawn_float(p["x"], p["y"] - 0.4, "BLOCK", "ok")
	var shield := 0 if pierce else gpow(p, "Robe")
	if shield > 0 and not uses_fury(p):
		var paid := mini(dmg * shield / 100, int(p["mp"]))
		dmg -= paid; p["mp"] = float(p["mp"]) - paid
	var rip := gpow(p, "Buckler")
	if rip > 0:
		for ei in enemies.size():
			if Vector2(enemies[ei]["x"] - p["x"], enemies[ei]["y"] - p["y"]).length() < 1.4:
				enemies[ei]["hp"] -= maxi(1, int(p["atk"]) * rip / 100); enemies[ei]["flash"] = 0.14
				break # the dead are swept at the start of the next enemy tick
	if int(p.get("bone", 0)) > 0:
		var soak := mini(dmg, int(p["bone"]))
		p["bone"] = int(p["bone"]) - soak; dmg -= soak
		if dmg <= 0:
			p["invuln"] = 0.2; _spawn_float(p["x"], p["y"], "ABSORB", "ok"); return
	if float(p.get("guard_t", 0.0)) > 0.0: dmg = maxi(1, dmg / 2) # Avatar of War, Last Stand
	if float(p.get("ward_t", 0.0)) > 0.0: dmg = maxi(1, int(dmg * 0.8)) # holy circles, Aegis
	if float(p.get("prot_t", 0.0)) > 0.0: dmg = maxi(1, int(dmg * 0.9)) # Paladin's aura
	if not pierce:
		if ev(p, "dr") > 0.0: dmg = maxi(1, int(round(dmg * (1.0 - ev(p, "dr") / 100.0))))
		var wdr := Arms.fx(p, "dr") # heavy armor
		if wdr > 0.0: dmg = maxi(1, int(round(dmg * (1.0 - wdr / 100.0))))
		var gdr := minf(30.0, gear_mod(p, "dr")) # Obsidian gems
		if gdr > 0.0: dmg = maxi(1, int(round(dmg * (1.0 - gdr / 100.0))))
		dmg = _asp_taken(p, dmg)
		dmg = Attrs.taken(p, dmg, dtype) # Physical and Magic Resist
		dmg = Foes.gear_cut(p, dtype, dmg) # and what the armor rolled (6.6.0)
	if dmg <= 0:
		p["invuln"] = 0.2; return
	if not pierce and ev(p, "maxhit") > 0.0: dmg = mini(dmg, maxi(1, int(int(p["max_hp"]) * ev(p, "maxhit") / 100.0))) # Unbreakable
	p["hp"] -= dmg; p["flash"] = 0.16; p["invuln"] = 0.30
	if foe: Curses.bleed(self, p, dmg) # Fury
	if p["hp"] <= 0 and float(p.get("angel_t", 0.0)) > 0.0:
		p["angel_t"] = 0.0; p["hp"] = 1; p["invuln"] = 1.5
		_spawn_float(p["x"], p["y"] - 0.8, "ANGEL", "gold")
	p["m_def_xp"] = int(p.get("m_def_xp", 0)) + 1
	if p["m_def_xp"] >= int(p["m_def"]) * 12:
		p["m_def_xp"] = 0; p["m_def"] += 1
	_spawn_float(p["x"], p["y"], "-%d" % dmg, "err", _float_src(p))
	if foe: Foes.afflict(self, p, dtype, dmg, odds) # 6.6.0 bleeding, burning, chilled...
	var thorns := int(gear_mod(p, "thorns")) + int(int(p["atk"]) * (ev(p, "thorn") + gear_mod(p, "thornp")) / 100.0)
	if thorns > 0:
		for ei in range(enemies.size() - 1, -1, -1):
			if Vector2(enemies[ei]["x"] - p["x"], enemies[ei]["y"] - p["y"]).length() < 1.3:
				enemies[ei]["hp"] -= thorns
				_spawn_float(enemies[ei]["x"], enemies[ei]["y"], "-%d THORN" % thorns, "dmg", int(enemies[ei]["id"]))
				break # killed enemies are cleaned up at the start of the next enemy tick
	var px := gpow(p, "armor")
	if p["hp"] <= 0 and px > 0 and int(p.get("phx", 0)) != floor_num:
		p["phx"] = floor_num; p["invuln"] = 1.5
		p["hp"] = maxi(1, int(p["max_hp"]) * px / 100)
		_spawn_float(p["x"], p["y"] - 0.8, "PHOENIX!", "crit")
	if p["hp"] <= 0 and (_dbg_save(p) or _eternal_save(p)): return
	if p["hp"] <= 0:
		p["hp"] = 0; p["alive"] = false
		log_line = "%s has fallen" % p["name"]
		Nemesis.on_down(self, p, src)
	elif players.size() == 1 and int(p["hp"]) < int(p["max_hp"]) * Nemesis.NEAR:
		Nemesis.on_down(self, p, src) # a lone hero brought to the brink counts too

## Debug god mode: the blow lands but the hero is back to full life
func _dbg_save(p: Dictionary) -> bool:
	for pid in dbg_god:
		if players.get(pid) == p:
			p["hp"] = int(p["max_hp"]); p["alive"] = true
			return true
	return false

## Debug: straight to the next floor, as if the stairs were taken
func dbg_next_floor() -> void:
	floor_num += 1
	gen_floor()
	if goal_floor() > 0 and floor_num >= goal_floor() and not won: _win_run()

## Debug: the run moves to a seed where floor fl is in the Void and goes there
func dbg_void(fl: int) -> void:
	if mode == "TRIAL" or mode == "DAILY": mode = "ENDLESS"
	var tries := 0
	while not is_void(fl) and tries < 100000: map_seed += 1; tries += 1
	floor_num = fl
	gen_floor()

## Debug: next to the nearest living boss (or the stairs when there is none)
func dbg_to_boss(pid: String) -> void:
	if not players.has(pid): return
	var p: Dictionary = players[pid]
	var best: Dictionary = {}; var bd := INF
	for e in enemies:
		if e["k"] != "B": continue
		var d := Vector2(e["x"], e["y"]).distance_to(Vector2(p["x"], p["y"]))
		if d < bd: bd = d; best = e
	var to := Vector2(best["x"], best["y"]) if not best.is_empty() else Vector2(-1, -1)
	if best.is_empty():
		for y in grid.size():
			var x := str(grid[y]).find(">")
			if x >= 0: to = Vector2(x + 0.5, y + 0.5); break
	if to.x < 0: return
	for r in [2.5, 1.5, 3.5, 1.0]:
		for a in 8:
			var q: Vector2 = to + Vector2(r, 0).rotated(a * TAU / 8.0)
			if _can_stand(q.x, q.y): p["x"] = q.x; p["y"] = q.y; _vis_key = ""; return

## Second Wind and Undying (Eternal Talents): each once per floor, a deadly blow does not kill
func _eternal_save(p: Dictionary) -> bool:
	if ev(p, "cheat") > 0.0 and int(p.get("swf", 0)) != floor_num:
		p["swf"] = floor_num; p["invuln"] = 1.5
		p["hp"] = maxi(1, int(int(p["max_hp"]) * ev(p, "cheat") / 100.0))
		_spawn_float(p["x"], p["y"] - 0.8, "SECOND WIND!", "crit")
		return true
	if ev(p, "undying") > 0.0 and int(p.get("udf", 0)) != floor_num:
		p["udf"] = floor_num; p["invuln"] = 3.0; p["hp"] = int(p["max_hp"])
		_spawn_float(p["x"], p["y"] - 0.8, "UNDYING!", "gold")
		log_line = "%s refused to die" % p["name"]
		return true
	return false

func _activate_shrine(p: Dictionary) -> void:
	var r := rng.randi() % 3
	if r == 0:
		p["atk"] += 1; _spawn_float(p["x"], p["y"], "+1 ATK", "crit")
		log_line = "Shrine of Power. Attack +1"
	elif r == 1:
		p["max_hp"] += 4; p["hp"] = p["max_hp"]; _spawn_float(p["x"], p["y"], "+4 LIFE", "ok")
		log_line = "Shrine of Vitality. Life +4"
	else:
		var bonus := 15 + floor_num * 5
		_grant_xp(p, bonus); _spawn_float(p["x"], p["y"], "+%d XP" % bonus, "ok")
		log_line = "Shrine of Wisdom. %d XP" % bonus

## Callouts that only cluttered the screen: they are not shown at all
const FLOAT_MUTE := ["OPEN", "CLOSED", "WARP", "TOTEM", "RISE", "TWICE", "+HP", "ECHO", "FURY FULL", "SPLIT", "BOOM", "PET BROUGHT IT", "HIRED", "BLINK", "REGROWS", "SLAIN", "VENOM", "BONE SHIELD", "HYMN", "SHIELDED"]

## 5.25.0: a Horde with the Splitter makes hundreds of numbers a second. Each new one used to walk the
## whole list again and again looking for a free line, up to 1.7 ms a number: that froze the host.
## Now a blow on the same monster within FLOAT_JOIN seconds adds to its fresh number ("-120" grows to
## "-240" instead of a second number), only the numbers of the last 0.4 s can push a new one up and they
## are read once, and at most FLOAT_CAP numbers stay on screen (a new damage number takes the place of
## the oldest one). Words like LEVEL UP or +50G are never joined or pushed out.
const FLOAT_JOIN := 0.2
const FLOAT_CAP := 160
## A hero's numbers join like a monster's: one id per hero name, far above any monster id
func _float_src(p: Dictionary) -> int:
	return (1 << 40) + (str(p.get("name", "")).hash() & 0xFFFFFF)
func _spawn_float(x: float, y: float, txt: String, col: String, src := -1) -> void:
	txt = txt.replace("!", "").replace("*", "").strip_edges()
	if txt == "" or txt in FLOAT_MUTE: return
	var amount := 0; var tail := ""
	if src >= 0 and txt.begins_with("-"): # "-123", "-123 BRN", "-123 PSN"
		var sp := txt.find(" ")
		var digits := txt.substr(1, sp - 1) if sp > 0 else txt.substr(1)
		if digits.is_valid_int():
			amount = int(digits); tail = txt.substr(sp) if sp > 0 else ""
	if amount > 0: # the numbers are in the order they were made, the newest last
		for i in range(floats.size() - 1, -1, -1):
			var f: Dictionary = floats[i]
			if float(f["t"]) < 0.8 - FLOAT_JOIN: break
			if int(f.get("src", -1)) == src and str(f.get("tail", "")) == tail and str(f["col"]) == col and absf(float(f["x"]) - x) < 1.0:
				f["v"] = int(f["v"]) + amount
				f["txt"] = "-%d%s" % [f["v"], tail]
				return
	# Stack new texts above recent ones at the same spot so they never overlap
	var ny := y - 0.3
	var near := PackedFloat64Array()
	for i in range(floats.size() - 1, -1, -1):
		var f: Dictionary = floats[i]
		if float(f["t"]) <= 0.4: break
		if absf(float(f["x"]) - x) < 1.5: near.append(float(f["y"]))
	if not near.is_empty():
		near.sort()
		for i in range(near.size() - 1, -1, -1): # from the lowest on screen up: one pass finds the free line
			if near[i] < ny - 0.48: break
			if absf(near[i] - ny) < 0.48: ny = near[i] - 0.5
	var nf := {"x": x, "y": ny, "txt": txt, "col": col, "t": 0.8}
	if amount > 0:
		nf["v"] = amount; nf["src"] = src; nf["tail"] = tail
		if floats.size() >= FLOAT_CAP: # only numbers count: words never take a number's place, nor lose theirs
			var first := -1; var nums := 0
			for i in floats.size():
				if floats[i].has("v"):
					nums += 1
					if first < 0: first = i
			if nums >= FLOAT_CAP: floats.remove_at(first)
	floats.append(nf)

## 5.20.1: timers and positions are full doubles that deflate badly (a hero had 70 of them).
## Rounded to 1/128 they fit a 32 bit float exactly, so the packet sends 4 bytes and they compress.
func _net_q(d: Dictionary) -> Dictionary:
	for k in d.keys():
		var v = d[k]
		if v is float: d[k] = roundf(v * 128.0) / 128.0
	return d

## Floating numbers rise and fade. The host runs it in tick, a guest every drawn frame (5.20.1).
func tick_floats(dt: float) -> bool:
	for i in range(floats.size() - 1, -1, -1):
		floats[i]["t"] -= dt; floats[i]["y"] -= 0.9 * dt
		if floats[i]["t"] <= 0.0: floats.remove_at(i)
	return not floats.is_empty()

# 5.20.1: in a big fight the host had 250 live numbers and sent all of them in every snapshot,
# the biggest part of the packet. Now each number goes only while it is new (a few snapshots, so
# one lost packet does not lose it) and only near a hero, as a short array. The guest keeps it
# and lets it rise and fade by itself.
const NET_FLOAT_NEW := 0.3
func _net_floats() -> Array:
	var out: Array = []
	for f in floats:
		if float(f["t"]) < 0.8 - NET_FLOAT_NEW or not _near_any_player(f["x"], f["y"]): continue
		out.append([int(f.get("n", 0)), roundi(float(f["x"]) * 100.0), roundi(float(f["y"]) * 100.0), f["txt"], f["col"], roundi(float(f["t"]) * 100.0)])
	return out

func _net_floats_in(arr: Array) -> void:
	var known := {}
	for f in floats: known[int(f.get("n", 0))] = f
	for a in arr:
		if not (a is Array and a.size() >= 6): continue
		var had = known.get(int(a[0]))
		if had == null: floats.append({"n": int(a[0]), "x": a[1] / 100.0, "y": a[2] / 100.0, "txt": a[3], "col": a[4], "t": a[5] / 100.0})
		else: had["txt"] = a[3] # 5.25.0: a number that grew on the host (more blows on the same monster)

# Numbers every new effect, so the audio hears each one exactly once (the numbers travel to clients too)
var _fx_n := 0
func tag_fx() -> void:
	for l in [floats, slashes, projectiles]:
		for o in l:
			if not o.has("n"): _fx_n += 1; o["n"] = _fx_n

func to_dict() -> Dictionary:
	return {
		"seed": map_seed, "fl": floor_num, "w": w, "h": h, "safe": is_safe,
		"rev": map_rev, "nk": need_kills, "fk": floor_kills, "t": snappedf(time_s, 0.01), "g": Array(grid), "exp": Array(explored),
		"p": players, "e": enemies, "i": items, "pr": projectiles, "sl": slashes, "tot": totems, "mut": mutator, "mx": mut_x, "lay": layout, "tri": trial, "run": runes, "por": portals, "rea": reaper, "zn": zones, "flts": floats,
		"st": [stairs.x, stairs.y], "log": log_line, "mode": mode, "won": won, "evt": event, "pact": pact, "cur": curses, "cv": 2, "cwn": curse_won, "hw": hell_wish, "vw": void_wish, "bty": bounty, "gmb": gambles, "nem": nemesis, "day": daily_day, "drk": daily_ranked, "pet": pets
	}

const NET_ENEMY_KEYS := ["id", "k", "name", "affix", "affix2", "shd", "x", "y", "hp", "max_hp", "state", "flash", "tele_t", "chg_dx", "chg_dy", "burn_t", "fuse", "face_x", "face_y", "enr", "bk", "cr_t", "cr_id", "mim", "stun_t", "ice", "psn_t", "rk", "wanted", "nem", "stk"]
const NET_RANGE := 17.0

func _near_any_player(x: float, y: float) -> bool:
	for pid in players.keys():
		if absf(players[pid]["x"] - x) < NET_RANGE and absf(players[pid]["y"] - y) < NET_RANGE: return true
	return false

# A monster on the wire, small enough for a Horde floor (5.18.3). Zero values stay home, spots and
# timers are rounded, and the fixed part (kind, name, affixes, max life) only rides along for three
# snapshots after a monster comes near or changes, plus every 10th snapshot. 4.6 KB became 1.6 KB.
const NET_STATIC := ["k", "name", "affix", "affix2", "max_hp", "rk"]
const NET_DEF := {"affix": "", "affix2": "", "flash": 0.0, "tele_t": 0.0, "chg_dx": 0.0, "chg_dy": 0.0, "burn_t": 0.0, "enr": false, "bk": -1, "rk": 0}
var _st_sent := {} # host: enemy id -> [hash of its fixed part, snapshots it still rides along]
var _st_rev := -1
var _net_prev := {} # host: ids in the last snapshot
var _e_static := {} # guest: enemy id -> its fixed part
func _net_enemy(e: Dictionary, full: bool, now_ids: Dictionary) -> Dictionary:
	var o := {}
	for k in NET_ENEMY_KEYS:
		if not e.has(k): continue
		var v = e[k]
		if NET_DEF.has(k) and v == NET_DEF[k]: continue
		o[k] = snappedf(v, 0.01) if v is float else v
	o["x"] = int(round(float(e["x"]) * 100.0)); o["y"] = int(round(float(e["y"]) * 100.0))
	var id = e["id"]; now_ids[id] = true
	var sh := hash([e.get("k"), e.get("name"), e.get("affix"), e.get("affix2"), e.get("max_hp"), e.get("rk")])
	var st = _st_sent.get(id)
	if st == null or int(st[0]) != sh or not _net_prev.has(id):
		st = [sh, 3]; _st_sent[id] = st
	if full or int(st[1]) > 0:
		st[1] = maxi(0, int(st[1]) - 1); o["s"] = 1
	else:
		for k in NET_STATIC: o.erase(k)
	return o

## Guest: puts a monster from the wire back together. False when its fixed part never arrived.
func _net_enemy_in(e: Dictionary) -> bool:
	var id = e.get("id", -1)
	if e.has("s"):
		var st := {}
		for k in NET_STATIC: st[k] = e.get(k, NET_DEF.get(k, 0))
		_e_static[id] = st; e.erase("s")
	elif _e_static.has(id):
		e.merge(_e_static[id])
	else:
		return false
	for k in NET_DEF:
		if not e.has(k): e[k] = NET_DEF[k]
	e["x"] = float(e["x"]) / 100.0; e["y"] = float(e["y"]) / 100.0
	return true

## 5.25.0: a shot on the wire carries only what a guest draws and hears (where it is, where it flies,
## its look and sound) and only near a hero, like the monsters. A Horde fight with the Splitter had
## 500 shots in the air, each one sent whole (damage, owner, pierce list...) to every friend.
const NET_SHOT_KEYS := ["col", "wt", "n", "crit", "from_player"]
func _net_shots() -> Array:
	var out: Array = []
	for o in projectiles:
		if not _near_any_player(o["x"], o["y"]): continue
		var s := {"x": o["x"], "y": o["y"], "vx": o["vx"], "vy": o["vy"]}
		for k in NET_SHOT_KEYS:
			if o.get(k): s[k] = o[k] # an empty look, no tag, false: the guest reads the same default
		out.append(_net_q(s))
	return out

# Light network state: no map, only things near a hero. The map itself travels once per floor.
var _bag_hash := {} # pid -> hash of the bag, gear and Eternal Talents last sent

func to_net(with_bags: bool) -> Dictionary:
	tag_fx()
	var ps := {}
	for pid in players.keys():
		var p: Dictionary = players[pid].duplicate()
		# Bag, gear and Eternal Talents are a third of the packet but rarely change:
		# they go when they change and every 10th packet, in case that one was lost.
		var hb := hash([p.get("inv"), p.get("gear"), p.get("et")])
		if not with_bags and int(_bag_hash.get(pid, 0)) == hb: p.erase("inv"); p.erase("et"); p.erase("gear")
		_bag_hash[pid] = hb
		_net_q(p)
		ps[pid] = p
	var left := enemies_left()
	var seer := 0 # a Hunter's Eye shows the last enemies, so guests need them too
	for pid in players.keys(): seer = maxi(seer, gpow(players[pid], "Amulet"))
	var all := (enemies.size() <= 12 and left <= 3) or enemies.size() <= seer
	var es: Array = []
	if _st_rev != map_rev: _st_rev = map_rev; _st_sent.clear(); _net_prev.clear()
	var now_ids := {}
	for e in enemies:
		if not (all or e["k"] == "B" or _near_any_player(e["x"], e["y"])): continue
		es.append(_net_enemy(e, with_bags, now_ids))
	_net_prev = now_ids
	var its: Array = []
	for it in items:
		if it["k"] == "C" or _near_any_player(it["x"], it["y"]): its.append(Loot.net_copy(it))
	return {"sd": map_seed, "pact": pact, "cur": curses, "cwn": curse_won, "hw": hell_wish, "vw": void_wish, "cvt": curse_vote, "cvo": vote_out, "bty": bounty, "gmb": gambles, "nem": nemesis, "pet": pets, "evt": Events.net_copy(event), "png": pings, "rev": map_rev, "t": snappedf(time_s, 0.01), "p": ps, "e": es, "i": its, "pr": _net_shots(), "sl": slashes,
		"tot": totems, "tri": trial, "run": runes, "por": portals, "rea": reaper, "zn": zones, "flts": _net_floats(), "log": log_line, "left": left, "open": stairs_unlocked()}

func apply_net(d: Dictionary) -> void:
	if int(d.get("rev", -1)) != map_rev: return # its map has not arrived yet
	time_s = float(d["t"])
	var ps: Dictionary = d["p"]
	for pid in ps.keys():
		if not ps[pid].has("inv"): ps[pid]["inv"] = players[pid]["inv"] if players.has(pid) else []
		if not ps[pid].has("et") and players.has(pid) and players[pid].has("et"): ps[pid]["et"] = players[pid]["et"]
		if not ps[pid].has("gear"): ps[pid]["gear"] = players[pid]["gear"] if players.has(pid) and players[pid].has("gear") else _default_gear(str(ps[pid].get("cls", "Warrior")))
	_glide_from(players, ps)
	players = ps
	var old_e := {}
	for e in enemies: old_e[e.get("id", -1)] = e
	var ne: Array = []
	for e in d["e"]:
		if not _net_enemy_in(e): continue
		if old_e.has(e.get("id", -2)): _glide_one(old_e[e["id"]], e)
		ne.append(e)
	d["e"] = ne
	var np: Dictionary = d.get("pet", {})
	_glide_from(pets, np)
	enemies = d["e"]; items = d["i"]; projectiles = d["pr"]; slashes = d["sl"]; totems = d["tot"]
	trial = d["tri"]; runes = d["run"]; portals = d["por"]; reaper = d["rea"]; zones = d["zn"]; _net_floats_in(d["flts"]); log_line = d["log"]
	net_left = int(d["left"]); net_open = bool(d["open"])
	map_seed = int(d.get("sd", map_seed)); pets = np; event = d.get("evt", {}); pings = d.get("png", []); pact = d.get("pact", {}); curses = Curses.clean(d.get("cur", {})); curse_won = int(d.get("cwn", curse_won)); hell_wish = int(d.get("hw", hell_wish)); void_wish = int(d.get("vw", void_wish)); curse_vote = d.get("cvt", {}); vote_out = d.get("cvo", {}); bounty = d.get("bty", {}); gambles = d.get("gmb", {}); nemesis = d.get("nem", {})
	refresh_visibility()

# Guest: the host sends 20 snapshots a second. Heroes, monsters and pets glide from where they are
# drawn to each new spot over one snapshot instead of jumping, so the screen moves at the real frame rate.
var glide_s := 0.05 ## set by Net from the real gap between snapshots (10 or 20 a second)
func _glide_from(old: Dictionary, nw: Dictionary) -> void:
	for k in nw.keys():
		if old.has(k) and old[k] is Dictionary and nw[k] is Dictionary: _glide_one(old[k], nw[k])

func _glide_one(o: Dictionary, n: Dictionary) -> void:
	if not (o.has("x") and n.has("x")): return
	var ox := float(o["x"]); var oy := float(o["y"])
	var tx := float(n["x"]); var ty := float(n["y"])
	if absf(tx - ox) + absf(ty - oy) > 3.0: return # a portal or a dash across the room: jump there
	n["tx"] = tx; n["ty"] = ty
	n["gvx"] = (tx - ox) / glide_s; n["gvy"] = (ty - oy) / glide_s
	n["x"] = ox; n["y"] = oy

## Guest, every drawn frame: moves the glide a step. True while something still moves.
func glide(dt: float) -> bool:
	var moved := false
	for p in players.values(): moved = _glide_step(p, dt) or moved
	for e in enemies: moved = _glide_step(e, dt) or moved
	for pt in pets.values():
		if pt is Dictionary: moved = _glide_step(pt, dt) or moved
	return moved

func _glide_step(d: Dictionary, dt: float) -> bool:
	if not d.has("tx"): return false
	var x := float(d["x"]) + float(d["gvx"]) * dt; var y := float(d["y"]) + float(d["gvy"]) * dt
	var tx := float(d["tx"]); var ty := float(d["ty"])
	if (tx - x) * float(d["gvx"]) <= 0.0: x = tx
	if (ty - y) * float(d["gvy"]) <= 0.0: y = ty
	d["x"] = x; d["y"] = y
	if x == tx and y == ty: d.erase("tx"); d.erase("ty"); d.erase("gvx"); d.erase("gvy")
	return true

# Recomputes the fog only when a hero enters another tile or a wall changed
func refresh_visibility() -> void:
	var key := str(grid.size(), mutator)
	for pid in players.keys():
		var p: Dictionary = players[pid]
		key += "%d,%d,%d,%s;" % [int(p["x"]), int(p["y"]), int(p["vis"]), p["alive"]]
	if key == _vis_key: return
	if _vis_key == "":
		_find_lit()
		_vis_key = key
		update_visibility()
		return
	_vis_key = key
	vis_rev += 1
	if is_safe: return
	visible_map.fill(0)
	_see_all()

func from_dict(d: Dictionary) -> void:
	_e_static.clear()
	map_seed = int(d.get("seed", 1337))
	mode = str(d.get("mode", "ENDLESS")) if MODES.has(str(d.get("mode", ""))) else "ENDLESS"
	won = bool(d.get("won", false))
	daily_day = str(d.get("day", "")) if mode == "DAILY" else ""
	daily_ranked = bool(d.get("drk", false)) and daily_day != ""
	floor_num = int(d.get("fl", 1))
	w = int(d.get("w", 22))
	h = int(d.get("h", 16))
	is_safe = bool(d.get("safe", false))
	time_s = float(d.get("t", 0.0))
	grid = PackedStringArray(d.get("g", []))
	explored = PackedByteArray(d.get("exp", []))
	if explored.size() != w * h:
		explored.resize(w * h)
	visible_map = PackedByteArray()
	visible_map.resize(w * h)
	players = d.get("p", {})
	enemies = d.get("e", [])
	items = d.get("i", []); _gold_at.clear()
	pets = d.get("pet", {}) if d.get("pet") is Dictionary else {}
	projectiles = d.get("pr", [])
	slashes = d.get("sl", [])
	totems = d.get("tot", [])
	mutator = str(d.get("mut", ""))
	mut_x = d.get("mx", {}) if d.get("mx", {}) is Dictionary else {}
	trial = d.get("tri", {})
	runes = d.get("run", []); portals = d.get("por", []); reaper = d.get("rea", {})
	layout = str(d.get("lay", ""))
	zones = d.get("zn", [])
	floats = d.get("flts", [])
	event = d.get("evt", {}) if d.get("evt", {}) is Dictionary else {}
	pact = d.get("pact", {}) if d.get("pact", {}) is Dictionary else {}
	curses = Curses.clean(d.get("cur", {})) if int(d.get("cv", 0)) >= 2 else {}
	curse_won = int(d.get("cwn", 0))
	hell_wish = int(d.get("hw", 0)); void_wish = int(d.get("vw", 0)); curse_vote = {}; vote_out = {}
	bounty = d.get("bty", {}) if d.get("bty", {}) is Dictionary else {}
	gambles = d.get("gmb", {}) if d.get("gmb", {}) is Dictionary else {}
	nemesis = d.get("nem", {}) if d.get("nem", {}) is Dictionary else {}
	for l in [floats, slashes, projectiles]:
		for o in l: _fx_n = maxi(_fx_n, int(o.get("n", 0)))
	clear_awarded = is_safe or enemies.is_empty()
	map_rev = int(d.get("rev", 0)); need_kills = int(d.get("nk", 999999)); floor_kills = int(d.get("fk", 0))
	tile_log.clear(); _log_tiles = true; _vis_key = ""
	_mask_ok = false; _flows.clear()
	var st: Array = d.get("st", [1.5, 1.5])
	stairs = Vector2(float(st[0]), float(st[1]))
	log_line = str(d.get("log", ""))
	dark = _pick_dark()
	_find_lit()
	_migrate_loaded_state()
	update_visibility()

func _migrate_loaded_state() -> void:
	for pid in players.keys():
		var p: Dictionary = players[pid]
		p["hp"] = int(p.get("hp", 16)); p["max_hp"] = int(p.get("max_hp", 16))
		p["mp"] = float(p.get("mp", 10.0)); p["max_mp"] = float(p.get("max_mp", 10.0))
		p["atk"] = int(p.get("atk", 3)); p["def"] = int(p.get("def", 0))
		p["spd"] = float(p.get("spd", 3.5)); p["crit"] = float(p.get("crit", 0.1))
		p["ls"] = float(p.get("ls", 0.0)); p["vis"] = int(p.get("vis", 5))
		p["xp"] = int(p.get("xp", 0)); p["lv"] = int(p.get("lv", 1)); p["tp"] = int(p.get("tp", 0))
		p["t_might"] = int(p.get("t_might", 0)); p["t_fort"] = int(p.get("t_fort", 0))
		p["t_arc"] = int(p.get("t_arc", 0)); p["t_scout"] = int(p.get("t_scout", 0))
		var at: Dictionary = p.get("at", {}) if p.get("at", {}) is Dictionary else {}
		var clean := {}
		for k in at:
			if int(at[k]) > 0 and Attrs.find(str(k))[0] >= 0: clean[str(k)] = mini(Attrs.MAX, int(at[k]))
		p["at"] = clean
		Attrs.convert_old(self, p) # 6.4.0 the four talents become points for the attributes
		p["book"] = Magic.book(p).filter(func(id): return Magic.SPELLS.has(str(id))) # 6.5.0
		var sl := Magic.slots(p).duplicate()
		for k in 5:
			if not (str(sl[k]) in ["", "-"] or Magic.SPELLS.has(str(sl[k]))): sl[k] = ""
		p["sl"] = sl
		p["pot"] = int(p.get("pot", 1)); p["gold"] = int(p.get("gold", 0))
		p["kills"] = int(p.get("kills", 0)); p["asc"] = int(p.get("asc", 0)); p["relics"] = int(p.get("relics", 0)); p["best_fl"] = int(p.get("best_fl", floor_num))
		p["combo"] = int(p.get("combo", 0)); p["combo_t"] = float(p.get("combo_t", 0.0)); p["ult"] = int(p.get("ult", 0))
		p["u_atk"] = int(p.get("u_atk", 0)); p["u_hp"] = int(p.get("u_hp", 0))
		p["u_def"] = int(p.get("u_def", 0)); p["u_spd"] = int(p.get("u_spd", 0)); p["spd"] = minf(float(p.get("spd", 3.5)), spd_cap(p)) # saves from before the speed limit
		p["m_atk"] = int(p.get("m_atk", 1)); p["m_def"] = int(p.get("m_def", 1))
		p["m_atk_xp"] = int(p.get("m_atk_xp", 0)); p["m_def_xp"] = int(p.get("m_def_xp", 0))
		p["poison_t"] = float(p.get("poison_t", 0.0)); p["slow_t"] = float(p.get("slow_t", 0.0))
		p["cls"] = str(p.get("cls", "Warrior"))
		if uses_fury(p): p["max_mp"] = FURY_MAX; p["mp"] = minf(FURY_MAX, float(p["mp"])) # saves from when every class had mana
		if not p.has("inv") or typeof(p["inv"]) != TYPE_ARRAY:
			p["inv"] = []
		if not p.has("bag"): # heroes from before the small bag keep room for what they carry
			p["bag"] = clampi(ceili(p["inv"].size() / float(BAG_STEP)) * BAG_STEP, BAG_START, BAG_MAX)
		p["aeq"] = bool(p.get("aeq", true))
		p["sfl"] = bool(p.get("sfl", false)); p["swp"] = bool(p.get("swp", false))
		if not p.has("gear") or typeof(p["gear"]) != TYPE_DICTIONARY:
			p["gear"] = _default_gear(p["cls"])
		var dg := _default_gear(p["cls"])
		for sk in Items.SLOTS:
			if not p["gear"].has(sk) or typeof(p["gear"][sk]) != TYPE_DICTIONARY:
				p["gear"][sk] = dg[sk]
			var gi: Dictionary = p["gear"][sk]
			gi["slot"] = sk; gi["v"] = int(gi.get("v", 0)); gi["r"] = str(gi.get("r", "Common"))
			if typeof(gi.get("mods", null)) != TYPE_DICTIONARY: gi["mods"] = {}
		if not WEAPONS.has(str(p["gear"]["weapon"].get("wt", ""))):
			p["gear"]["weapon"]["wt"] = dg["weapon"]["wt"]
		for it in p["inv"]:
			it["v"] = int(it.get("v", 0))
			if typeof(it.get("mods", null)) != TYPE_DICTIONARY: it["mods"] = {}
			if str(it.get("slot", "")) == "weapon" and not WEAPONS.has(str(it.get("wt", ""))): it["wt"] = dg["weapon"]["wt"]
	for e in enemies:
		e["hp"] = int(e.get("hp", 5)); e["max_hp"] = int(e.get("max_hp", 5))
		e["atk"] = int(e.get("atk", 2)); e["affix"] = str(e.get("affix", ""))
		e["burn_t"] = float(e.get("burn_t", 0.0)); e["burn_tick"] = float(e.get("burn_tick", 0.0))
		e["bk"] = int(e.get("bk", -1)); e["enr"] = bool(e.get("enr", false))
		e["sp_t"] = float(e.get("sp_t", 4.0)); e["life"] = float(e.get("life", -1.0))

func to_ai_text(pid: String, radius: int = 4) -> String:
	if not players.has(pid): return "ERR:no_player"
	var p: Dictionary = players[pid]
	var px := int(p["x"]); var py := int(p["y"])
	var out := "F:%d(%s) %s HP:%d/%d %s:%d/%d ATK:%d DEF:%d LV:%d POT:%d G:%d EN:%d REQ:%d\n" % [
		floor_num, biome_name(), p["cls"], p["hp"], p["max_hp"], "FURY" if uses_fury(p) else "MP", int(p["mp"]), int(p["max_mp"]),
		p["atk"], p["def"], p["lv"], p["pot"], p["gold"], enemies.size(), req_level_for_next()
	]
	for dy in range(-radius, radius + 1):
		var row := ""
		for dx in range(-radius, radius + 1):
			var x := px + dx; var y := py + dy
			if x < 0 or y < 0 or x >= w or y >= h: row += "#"
			elif not is_tile_explored(x, y): row += "?"
			elif dx == 0 and dy == 0: row += "@"
			elif is_tile_visible(x, y) and _player_cell(x, y, pid): row += "P"
			elif is_tile_visible(x, y) and _enemy_cell(x, y) != "": row += _enemy_cell(x, y)
			elif is_tile_visible(x, y) and _item_cell(x, y) != "": row += _item_cell(x, y)
			else: row += "#" if _tile(x, y) == "%" else _tile(x, y)
		out += row + "\n"
	out += "LOG:%s\nCMD:N,S,E,W,STOP,ATK,DASH,SKILL,SPELL 1-5,U,BUY 1-5,TALENT 1-4,STATE" % log_line
	return out

func _move_player_smooth(p: Dictionary, dx: float, dy: float) -> void:
	if absf(dx) > 0.0001:
		var nx: float = p["x"] + dx
		if _can_stand(nx, p["y"]):
			p["x"] = nx
		else:
			# Corner-nudging: slide smoothly into doorways/corridors
			var cy: float = floor(p["y"]) + 0.5
			var diff_y := cy - float(p["y"])
			if absf(diff_y) > 0.02 and _can_stand(nx, cy):
				p["y"] += signf(diff_y) * minf(absf(diff_y), absf(dx) * 1.1)
	if absf(dy) > 0.0001:
		var ny: float = p["y"] + dy
		if _can_stand(p["x"], ny):
			p["y"] = ny
		else:
			var cx: float = floor(p["x"]) + 0.5
			var diff_x := cx - float(p["x"])
			if absf(diff_x) > 0.02 and _can_stand(cx, ny):
				p["x"] += signf(diff_x) * minf(absf(diff_x), absf(dy) * 1.1)

# Doors are real doors: closed ones block heroes, monsters, arrows and sight.
# Only heroes open or close them, with the door key, from the tile next to it.
func door_near(p: Dictionary) -> Vector2i:
	var best := Vector2i(-1, -1); var bd := 99.0
	var tx := int(floor(p["x"])); var ty := int(floor(p["y"]))
	for dy in range(-1, 2):
		for dx in range(-1, 2):
			var ch := _tile(tx + dx, ty + dy)
			if ch != "+" and ch != "/": continue
			# an open door someone stands in cannot close, so the door next to it wins (two doors in a row)
			if ch == "/" and _door_busy(Vector2i(tx + dx, ty + dy)): continue
			var d := Vector2(tx + dx + 0.5 - p["x"], ty + dy + 0.5 - p["y"]).length()
			if ch == "+": d -= 0.3 # a closed door is what the hero most likely wants
			# prefer the door the hero is facing
			d -= 0.4 * Vector2(tx + dx + 0.5 - p["x"], ty + dy + 0.5 - p["y"]).normalized().dot(Vector2(p["fx"], p["fy"]))
			if d < bd: bd = d; best = Vector2i(tx + dx, ty + dy)
	return best

## Is there anything the door key does right here (a door, the Ghost Merchant, an altar, a sigil, the
## Gambler, a mercenary post)? The client only sends the key when there is.
func can_interact(p: Dictionary) -> bool:
	if not p.get("alive", false): return false
	if event.get("k", "") == "merchant" and Vector2(p["x"], p["y"]).distance_to(Vector2(float(event["x"]), float(event["y"]))) <= 1.8: return true
	if not Pacts.near(self, p).is_empty() or not Curses.near(self, p).is_empty(): return true
	if not Gamble.near(self, p).is_empty() or not Mercs.near(self, p).is_empty(): return true
	if not Loot.near_perch(self, p).is_empty() or not Market.near(self, p).is_empty(): return true
	return door_near(p).x >= 0

func use_door(pid: String) -> void:
	if not players.has(pid): return
	var p: Dictionary = players[pid]
	if not p["alive"]: return
	if Events.use(self, pid): return # the Ghost Merchant
	if Pacts.use(self, pid): return # an altar of pact
	if Curses.use(self, pid): return # a curse sigil in a sanctuary
	if Gamble.use(self, pid): return # the Gambler idol
	if Market.use(self, pid): return # a pedestal of the Market
	if Mercs.use(self, pid): return # a mercenary post
	if Loot.buy_pet(self, pid): return # the bat perch
	var q := door_near(p)
	if q.x < 0: return
	if _tile(q.x, q.y) == "+":
		_set_tile(q.x, q.y, "/"); _vis_key = ""
		_spawn_float(q.x + 0.5, q.y + 0.2, "OPEN", "ok")
		return
	# Closing: nobody may stand in the doorway
	if _door_busy(q): return
	_set_tile(q.x, q.y, "+"); _vis_key = ""
	_spawn_float(q.x + 0.5, q.y + 0.2, "CLOSED", "gold")

func _door_busy(q: Vector2i) -> bool:
	var cell := Rect2(q.x - P_RAD, q.y - P_RAD, 1.0 + P_RAD * 2.0, 1.0 + P_RAD * 2.0)
	for k in players.keys():
		if players[k]["alive"] and cell.has_point(Vector2(players[k]["x"], players[k]["y"])): return true
	for e in enemies:
		if cell.has_point(Vector2(e["x"], e["y"])): return true
	return false

func _place_doors(rooms: Array[Rect2i]) -> void:
	for r in rooms:
		for x in range(r.position.x, r.end.x):
			_try_door(x, r.position.y - 1)
			_try_door(x, r.end.y)
		for y in range(r.position.y, r.end.y):
			_try_door(r.position.x - 1, y)
			_try_door(r.end.x, y)

func _try_door(x: int, y: int) -> void:
	if _tile(x, y) != ".": return
	var h_walls := (_tile(x - 1, y) == "#" and _tile(x + 1, y) == "#")
	var v_walls := (_tile(x, y - 1) == "#" and _tile(x, y + 1) == "#")
	if h_walls != v_walls:
		for n in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			if _tile(x + n.x, y + n.y) in ["+", "/"]: return # never two doors in a row
		_set_tile(x, y, "+")

func _can_stand(x: float, y: float) -> bool: # the four corners of a body, read from the wall mask (5.25.0)
	var x0 := int(floor(x - P_RAD)); var x1 := int(floor(x + P_RAD))
	var y0 := int(floor(y - P_RAD)); var y1 := int(floor(y + P_RAD))
	if x0 < 0 or y0 < 0 or x1 >= w or y1 >= h: return false
	var m := _wall_mask()
	return m[y0 * w + x0] == 0 and m[y1 * w + x0] == 0 and m[y0 * w + x1] == 0 and m[y1 * w + x1] == 0

func _rand_floor_in(r: Rect2i) -> Vector2i:
	for _t in 12:
		var q := Vector2i(rng.randi_range(r.position.x, r.end.x - 1), rng.randi_range(r.position.y, r.end.y - 1))
		if _tile(q.x, q.y) == ".": return q
	return r.get_center()

func _carve_room(r: Rect2i) -> void:
	for y in range(r.position.y, r.end.y):
		for x in range(r.position.x, r.end.x): _set_tile(x, y, ".")

func _carve_corridor(a: Vector2i, b: Vector2i) -> void:
	var x := a.x
	while x != b.x: _set_tile(x, a.y, "."); x += signi(b.x - x)
	var y := a.y
	while y != b.y: _set_tile(b.x, y, "."); y += signi(b.y - y)
	_set_tile(b.x, b.y, ".")

func _tile(x: int, y: int) -> String:
	if x < 0 or y < 0 or x >= w or y >= h: return "#"
	return grid[y][x]

func _set_tile(x: int, y: int, ch: String) -> void:
	var row := grid[y]
	grid[y] = row.substr(0, x) + ch + row.substr(x + 1)
	if _mask_ok:
		_walls[y * w + x] = 1 if _solid(ch) else 0
		_flows.clear()
	vis_rev += 1
	if _log_tiles: tile_log.append([x, y, ch])

func _enemy_cell(x: int, y: int) -> String:
	for e in enemies:
		if int(e["x"]) == x and int(e["y"]) == y: return str(e["k"])
	return ""

func _item_cell(x: int, y: int) -> String:
	for it in items:
		if int(it["x"]) == x and int(it["y"]) == y: return str(it["k"])
	return ""

func _player_cell(x: int, y: int, ignore_pid: String) -> bool:
	for pid in players.keys():
		if pid == ignore_pid: continue
		var p: Dictionary = players[pid]
		if p["alive"] and int(p["x"]) == x and int(p["y"]) == y: return true
	return false

func _nearest_player_any(x: float, y: float) -> String:
	var best := ""; var best_d := 9999.0
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if not p["alive"]: continue
		var d := Vector2(p["x"] - x, p["y"] - y).length()
		if d < best_d: best_d = d; best = pid
	return best

func _nearest_visible_player(x: float, y: float, max_d: float) -> String:
	var best := ""; var best_d := max_d
	for pid in players.keys():
		var p: Dictionary = players[pid]
		if not p["alive"] or float(p.get("hide_t", 0.0)) > 0.0 or dbg_hide.has(pid): continue
		var real := Vector2(p["x"] - x, p["y"] - y).length()
		if real >= max_d: continue
		# Threat: enemies prefer tanks, and a fresh taunt is almost irresistible
		var d := real * (0.2 if float(p.get("taunt_t", 0.0)) > 0.0 else (0.6 if is_tank(p) else 1.0)) * Attrs.threat(p)
		if d < best_d and has_los(x, y, p["x"], p["y"]):
			best_d = d; best = pid
	return best

func _find_free_near(c: Vector2i, offset: int) -> Vector2i:
	for r in range(0, 5):
		for dy in range(-r, r + 1):
			for dx in range(-r, r + 1):
				if maxi(absi(dx), absi(dy)) != r: continue # ring only, so each offset is a new tile
				var x := c.x + dx; var y := c.y + dy
				if not _solid(_tile(x, y)):
					if offset == 0: return Vector2i(x, y)
					offset -= 1
	return _find_free_floor()

func _find_free_floor() -> Vector2i:
	for y in h:
		for x in w:
			if not _solid(_tile(x, y)): return Vector2i(x, y)
	return Vector2i(1, 1)
