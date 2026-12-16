extends RefCounted
# Every piece of gear in the game: names, powers and how rare it is. No state here.
# world.gd rolls the drops with odds(), and the catalog shows the same odds(), so it never lies.

const RARITIES := ["Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic", "Ancient", "Void"]
const VOID_T := 7 ## the Void rarity never drops by luck: only the lords of the Void and the Void forge give it
const ESSENCE_ROW := 35 ## the six Essences of the Void lords, in items.png
# The catalog shows the kinds in this order, in groups. ROW is the row of each one in items.png.
const KINDS := ["Sword", "Axe", "Spear", "Dagger", "Hammer", "Bow", "Crossbow", "Staff",
	"Greatsword", "Katana", "Wand", "Flail", "Longbow", "Club", "Scythe", "Scepter",
	"armor", "Leather", "Robe", "Helm", "Hood", "Hat", "Boots", "Cloak",
	"ring", "Amulet", "Talisman", "Shield", "Buckler", "Quiver", "Tome", "Fetish", "Phylactery", "Relic",
	"Battleaxe", "Maul", "Poleaxe", "Halberd", "Mace", "Knuckles", "Shortsword", "Throwing"]
const GROUPS := [["Weapons", 0, 8], ["Class weapons", 8, 16], ["Armor", 16, 24], ["Jewels, off hand", 24, 34], ["Arsenal", 34, 42]]
const ROW := {"Sword": 0, "Axe": 1, "Spear": 2, "Dagger": 3, "Hammer": 4, "Bow": 5, "Crossbow": 6, "Staff": 7, "armor": 8, "ring": 9,
	"Leather": 10, "Robe": 11, "Helm": 12, "Hood": 13, "Hat": 14, "Boots": 15, "Amulet": 16, "Talisman": 17, "Greatsword": 18, "Katana": 19,
	"Wand": 20, "Flail": 21, "Longbow": 22, "Club": 23, "Scythe": 24, "Scepter": 25, "Buckler": 26, "Cloak": 27, "Tome": 28, "Shield": 29,
	"Quiver": 30, "Fetish": 31, "Phylactery": 32, "Relic": 33,
	"Battleaxe": 36, "Maul": 37, "Poleaxe": 38, "Halberd": 39, "Mace": 40, "Knuckles": 41, "Shortsword": 42, "Throwing": 43}
const MISC_ROW := 34 # potion, gold, chest
# Every slot a hero wears, and how much of the floor value a piece of that slot gets
const SLOTS := ["weapon", "armor", "head", "off", "ring", "neck", "back", "feet"]
const SLOT_NAME := {"weapon": "Weapon", "armor": "Armor", "head": "Head", "off": "Off hand", "ring": "Ring", "neck": "Neck", "back": "Back", "feet": "Feet"}
const SLOT_SCALE := {"weapon": 1.0, "armor": 1.0, "ring": 1.0, "head": 0.5, "off": 0.5, "neck": 0.6, "back": 0.6, "feet": 0.3}
const SLOT_WEIGHT := {"weapon": 3, "armor": 2, "head": 1, "off": 1, "ring": 1, "neck": 1, "back": 1, "feet": 1}
const SLOT_OF := {"armor": "armor", "Leather": "armor", "Robe": "armor", "Helm": "head", "Hood": "head", "Hat": "head",
	"Boots": "feet", "Cloak": "back", "ring": "ring", "Amulet": "neck", "Talisman": "neck",
	"Shield": "off", "Buckler": "off", "Quiver": "off", "Tome": "off", "Fetish": "off", "Phylactery": "off", "Relic": "off"}
# What the strength of each kind does (weapons: damage)
const STAT := {"armor": "def", "Leather": "def", "Robe": "def", "Helm": "def", "Hood": "def", "Hat": "def", "Shield": "def", "Buckler": "def", "Fetish": "def",
	"Quiver": "atk", "Tome": "atk", "Phylactery": "atk", "Relic": "atk", "ring": "crit", "Amulet": "xp", "Talisman": "gold", "Cloak": "mana", "Boots": "spd"}
const STAT_TEXT := {"atk": "Its strength is added to your damage.", "def": "Its strength is added to your defense.", "crit": "Every point of strength is worth 1.5% crit.",
	"xp": "Every point is worth 1% more XP, up to 100%.", "gold": "Every point is worth 1% more gold, up to 100%.",
	"mana": "Every point is worth 2% faster mana, up to 300%. Fury classes gain 1% more fury, up to 100%.", "spd": "Every point is worth 1% speed, up to 35%."}
# Who can use it. Nobody finds gear of another class. Missing = every class.
const USERS := {"Sword": ["Warrior", "Rogue", "Paladin"], "Axe": ["Warrior", "Paladin"], "Spear": ["Warrior", "Rogue", "Ranger", "Shaman", "Summoner"],
	"Dagger": ["Rogue", "Summoner"], "Hammer": ["Warrior", "Paladin", "Shaman", "Cleric"], "Bow": ["Ranger"], "Crossbow": ["Ranger"],
	"Staff": ["Mage", "Shaman", "Summoner", "Cleric"], "Greatsword": ["Warrior"], "Katana": ["Rogue"], "Wand": ["Mage"], "Flail": ["Paladin"],
	"Longbow": ["Ranger"], "Club": ["Shaman"], "Scythe": ["Summoner"], "Scepter": ["Cleric"],
	"armor": ["Warrior", "Paladin"], "Leather": ["Rogue", "Ranger", "Shaman"], "Robe": ["Mage", "Summoner", "Cleric"],
	"Helm": ["Warrior", "Paladin"], "Hood": ["Rogue", "Ranger", "Shaman"], "Hat": ["Mage", "Summoner", "Cleric"],
	"Shield": ["Warrior", "Paladin"], "Buckler": ["Rogue"], "Quiver": ["Ranger"], "Tome": ["Mage"], "Fetish": ["Shaman"], "Phylactery": ["Summoner"], "Relic": ["Cleric"],
	"Battleaxe": ["Warrior"], "Maul": ["Warrior", "Paladin"], "Poleaxe": ["Warrior", "Paladin"], "Halberd": ["Warrior"], "Mace": ["Paladin", "Shaman", "Cleric"],
	"Knuckles": ["Rogue", "Shaman"], "Shortsword": ["Rogue", "Ranger"], "Throwing": ["Rogue", "Ranger"]}
const KIND_NAME := {"armor": "Plate", "ring": "Ring", "Club": "War Club", "Fetish": "Spirit Rune", "Relic": "Holy Relic",
	"Sword": "Longsword", "Bow": "Light Bow", "Greatsword": "Claymore", "Battleaxe": "Battle Axe", "Shortsword": "Short Sword", "Throwing": "Throwing Knives"}
## Every class may wear these (6.0.0). USERS of them only says who finds them more often.
## Off hand pieces that feed a class mechanic (Quiver, Tome, Fetish, Phylactery, Relic) stay with their class.
const OPEN_SLOTS := ["weapon", "armor", "head"]
const OPEN_KINDS := ["Shield", "Buckler"]
# Rows as KINDS, columns as RARITIES. tools/build_items.py holds the icons.
const NAMES := {
	"Sword": ["Worn Sword", "Soldier's Sword", "Blue Falchion", "Royal Claymore", "Ashen Oath", "Starfall Edge", "Dawn of the First King", "Edge of the Last Second"],
	"Axe": ["Chipped Axe", "Woodsman's Axe", "Broad Axe", "Bloodmoon Axe", "Headsman's Due", "Emberheart", "Worldsplitter", "Axe That Cuts Echoes"],
	"Spear": ["Crude Spear", "Militia Spear", "Elven Spear", "Tidecaller Spear", "Gravewhisper", "Wyrmpiercer", "Spine of the Deep", "Spear Through Tomorrow"],
	"Dagger": ["Dull Dagger", "Hunter's Dagger", "Elven Dagger", "Assassin's Dagger", "Nightfang", "Voidfang", "The Vampire's Tooth", "Knife of No Shadow"],
	"Hammer": ["Wooden Hammer", "Iron Hammer", "War Hammer", "Thorned Hammer", "Skullcrusher", "Anvil of Storms", "Heart of the Mountain", "Hammer of the Silent Bell"],
	"Bow": ["Short Bow", "Hunting Bow", "Long Bow", "Silverstring Bow", "Starcaller", "Skyrender", "Horizon's End", "Bow Strung with Starlight"],
	"Crossbow": ["Old Crossbow", "Guard's Crossbow", "Heavy Crossbow", "Siege Crossbow", "Oathbreaker", "Hellbolt", "Silence of Kings", "The Unblinking Bolt"],
	"Staff": ["Gnarled Staff", "Apprentice Staff", "Sage's Staff", "Serpent Staff", "Last Lantern", "Tempest Rod", "Voice of the Abyss", "Staff of the Swallowed Sky"],
	"Greatsword": ["Bastard Sword", "Zweihander", "Knight's Greatsword", "Claymore of Ruin", "Three Fates", "Sword of Power", "Doom Knight's Oath", "Blade That Was Never Forged"],
	"Katana": ["Curved Blade", "Silver Sabre", "Katana", "Moonlit Katana", "Demonsteel", "Muramasa", "Bloodbane", "Moonless Iaito"],
	"Wand": ["Twig Wand", "Copper Wand", "Silver Wand", "Golden Wand", "Ivory Wand", "Prism Wand", "Wand of Wishes", "Wand of Inverted Wishes"],
	"Flail": ["Chain Flail", "Spiked Flail", "Morning Flail", "Great Flail", "Dire Flail", "Holy Scourge", "Dawnbringer", "Chain of Falling Stars"],
	"Longbow": ["Yew Longbow", "Elm Longbow", "Warden's Longbow", "Ironwood Longbow", "Sunfire Longbow", "Heartseeker", "Piercer of Stars", "Horizon Eater"],
	"Club": ["Knotted Club", "Giant Club", "Ogre Club", "Spiked Club", "Bone Goad", "Shillelagh", "Rod of the Underworld", "Club of the Unborn God"],
	"Scythe": ["Farm Scythe", "Reaper's Scythe", "Grim Scythe", "Bardiche", "Scythe of Curses", "Finisher", "Gravewarden", "Reaper of Reapers"],
	"Scepter": ["Oak Scepter", "Bronze Scepter", "Silver Scepter", "Bishop's Scepter", "Infernal Sceptre", "Sceptre of Torment", "Brilliance", "Sceptre of the Upside-down Saint"],
	"armor": ["Chain Shirt", "Ring Mail", "Scale Mail", "Gilded Plate", "Shroud of Dusk", "Wyrmscale Aegis", "Deepforged Shell", "Plate of Empty Space"],
	"Leather": ["Hide Jerkin", "Studded Leather", "Elven Leather", "Troll Hide Coat", "Bogscale Harness", "Viperskin Mail", "Sunscale Raiment", "Skin of the Lurker"],
	"Robe": ["Novice Robe", "Scholar's Robe", "Moonweave Robe", "Archmage Robe", "Nightveil", "Robe of Storms", "Mantle of the Cosmos", "Robe Woven from Night"],
	"Helm": ["Iron Cap", "Barbute", "Visored Helm", "Horned Helm", "Crimson Crest", "Valkyrie Helm", "Crown of Ash", "Helm with No Face"],
	"Hood": ["Cloth Hood", "Scout's Cap", "Ranger Cowl", "Plumed Helm", "Viper Mask", "Thornwreath", "Mask of the Old Hunt", "Hood of the Static Child"],
	"Hat": ["Straw Hat", "Pointed Hat", "Starry Cap", "Conjurer's Hat", "Witch's Brim", "Cornuthaum", "Jester of Fates", "Hat of the Singing Mouth"],
	"Boots": ["Sandals", "Leather Boots", "Riding Boots", "Iron Greaves", "Fernstep Boots", "Tigerstripe Treads", "Gilded Sabatons", "Boots That Walk on Ceilings"],
	"Cloak": ["Rag Cloak", "Traveler's Cloak", "Blue Mantle", "Crimson Cape", "Shadow Cloak", "Bloodwing Cape", "Dragonskin Cloak", "Cloak of Dead Stars"],
	"ring": ["Copper Ring", "Silver Ring", "Jade Ring", "Ruby Ring", "Band of Echoes", "Eye of the Deep", "Seal of the Endless", "Ring Around Nothing"],
	"Amulet": ["Tin Pendant", "Bone Pendant", "Watcher's Eye", "Hunter's Eye", "Eye of the Hunt", "Brooch of the Seer", "Face of the Allseer", "Eye That Watches Back"],
	"Talisman": ["Glass Charm", "Jade Charm", "Ember Charm", "Celtic Knot", "Sunstone Talisman", "Heart of Vitality", "Four Winds", "Heart of a Fallen Star"],
	"Shield": ["Heater Shield", "Oak Shield", "Herald's Shield", "Elven Shield", "Tower Shield", "Jeweled Aegis", "Shield of Reflection", "Shield of the Event Horizon"],
	"Buckler": ["Wooden Buckler", "Dwarven Buckler", "Studded Buckler", "Round Shield", "Duelist's Buckler", "Serpent Kite", "Mirror of Louise", "Mirror That Shows No One"],
	"Quiver": ["Orcish Quiver", "Elven Quiver", "Silver Quiver", "Arcane Quiver", "Ember Quiver", "Bloodfeather Quiver", "Quiver of Dawn", "Quiver of Comet Tails"],
	"Tome": ["Dusty Tome", "Leather Grimoire", "Tome of Tides", "Tome of Stars", "Book of the Dead", "Prismatic Codex", "Golden Codex", "Book of Unwritten Names"],
	"Fetish": ["River Stone", "Etched Rune", "Swamp Rune", "Elven Rune", "Tomb Rune", "Rune of Fire", "Rune of the Wilds", "Rune of the Hollow Choir"],
	"Phylactery": ["Finger Bone", "Cursed Rune", "Skull Lantern", "Void Rune", "Blood Rune", "Lich Orb", "Phantom Mirror", "Phylactery of the Unmade"],
	"Relic": ["Empty Phial", "Phial of Light", "Old Lamp", "Sacred Lamp", "Wishing Lamp", "Crystal of Grace", "Orb of Saints", "Lantern of the Last Star"],
	"Battleaxe": ["Notched Battle Axe", "Soldier's Battle Axe", "Twin Moon Axe", "Warlord's Cleaver", "Gorefeast", "Wrath of the Hills", "Axe of the Sunken Throne", "Axe That Splits the Hour"],
	"Maul": ["Stone Maul", "Iron Maul", "Siege Maul", "Thunder Maul", "Gravebell", "Mountainfall", "Fist of the Old Titan", "Maul of the Quiet Collapse"],
	"Poleaxe": ["Rusty Poleaxe", "Guard's Poleaxe", "Lucerne Hammer", "Knight's Poleaxe", "Crowsbeak", "Bastion Breaker", "Oath of the Iron Gate", "Poleaxe of Folded Walls"],
	"Halberd": ["Pike Hook", "Halberd", "Glaive", "Royal Halberd", "Widow's Reach", "Dragonwatch", "Halberd of the Long Night", "Halberd That Reaches Yesterday"],
	"Mace": ["Wooden Mace", "Flanged Mace", "Iron Mace", "Templar Mace", "Bonebreaker", "Morning Sun", "Mace of the First Dawn", "Mace of the Hollow Star"],
	"Knuckles": ["Cloth Wraps", "Leather Gloves", "Iron Knuckles", "Spiked Gauntlets", "Fists of Ember", "Tiger Claws", "Hands of the Mountain", "Grip of the Empty Hand"],
	"Shortsword": ["Rusty Gladius", "Gladius", "Elven Short Sword", "Duelist's Blade", "Quickblade", "Whisper", "Fang of the Old King", "Blade Between Seconds"],
	"Throwing": ["Rusty Knives", "Throwing Knives", "Balanced Knives", "Silver Knives", "Wasp Stingers", "Starfall Darts", "Fangs of the Night Wind", "Knives That Never Land"]
}
# Powers: the numbers are for the last rarities, most kinds from Legendary on (3 numbers)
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
	"Greatsword": ["Titan's Grip", "Critical hits deal %d%% more damage", [30, 50, 80]],
	"Katana": ["Iaido", "%d%% of hits strike twice", [15, 25, 40]],
	"Wand": ["Frostbite", "%d%% of hits freeze the enemy for a moment", [20, 30, 45]],
	"Flail": ["Judgment", "+%d%% damage to undead and demons", [30, 50, 80]],
	"Longbow": ["Deadeye", "+%d%% damage to enemies 4 steps away or more", [25, 40, 60]],
	"Club": ["Ancestral Mend", "Hits heal the most hurt ally near you for %d%% of their life", [1, 2, 3]],
	"Scythe": ["Soul Harvest", "+%d%% damage for each of your skeletons", [10, 15, 25]],
	"Scepter": ["Radiance", "Healing bolts heal %d%% more", [30, 50, 80]],
	"armor": ["Phoenix", "Once per floor, survive a killing blow with %d%% life", [20, 35, 50]],
	"Leather": ["Evasion", "%d%% of hits miss you", [8, 12, 18]],
	"Robe": ["Mana Shield", "%d%% of the damage is paid with mana", [25, 40, 60]],
	"Helm": ["Last Stand", "Below 30%% life you take %d%% less damage", [20, 30, 45]],
	"Hood": ["Keen Eye", "+%d%% crit chance", [5, 8, 12]],
	"Hat": ["Arcane Mind", "Skill and spells cost %d%% less", [20, 30, 45]],
	"Boots": ["Windwalk", "Dash is ready %d%% sooner", [20, 30, 45]],
	"Cloak": ["Fleet", "+%d%% speed", [6, 10, 15]],
	"ring": ["Resonance", "The ultimate charges %d%% faster", [20, 35, 60]],
	"Amulet": ["Hunter's Eye", "Arrows point to the last %d enemies of the floor", [2, 3, 5, 8, 12]],
	"Talisman": ["Second Wind", "Potions heal %d%% more", [25, 40, 60]],
	"Shield": ["Bastion", "%d%% of hits are blocked down to 1 damage", [10, 15, 22]],
	"Buckler": ["Riposte", "When hit, strike back for %d%% of your attack", [60, 100, 160]],
	"Quiver": ["Split Shot", "%d%% of shots fire a second arrow", [25, 40, 60]],
	"Tome": ["Spellweave", "The skill is ready %d%% sooner", [20, 30, 45]],
	"Fetish": ["Ancestors", "Totems last %d%% longer", [30, 50, 80]],
	"Phylactery": ["Bone Lord", "Skeletons hit %d%% harder", [30, 50, 80]],
	"Relic": ["Sanctuary", "Mass Heal heals %d%% more", [25, 40, 60]],
	"Battleaxe": ["Rend", "%d%% of hits open a deep wound that bleeds three times as hard", [30, 45, 65]],
	"Maul": ["Earthshaker", "%d%% of hits shake the ground and stun every enemy around", [12, 18, 26]],
	"Poleaxe": ["Sunder", "+%d%% damage to armored, shielded and stunned enemies", [35, 55, 85]],
	"Halberd": ["Sweep", "+%d%% damage to enemies at the far end of your reach", [30, 45, 70]],
	"Mace": ["Crushing", "%d%% of hits crush the armor: the enemy takes 25%% more damage for 4 s", [25, 40, 60]],
	"Knuckles": ["Combo", "Every 5th hit deals %d%% more damage", [100, 160, 250]],
	"Shortsword": ["Duelist", "+%d%% damage when no other enemy is near your target", [30, 45, 70]],
	"Throwing": ["Fan", "%d%% of throws send two more knives", [20, 30, 45]]
}
# No luck at all finds these before the floor below
const FIRST_FLOOR := [1, 1, 1, 3, 10, 25, 45, 51]
const WEIGHT := [1000.0, 320.0, 60.0, 9.0, 1.8, 0.3, 0.05, 0.0]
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
	return str(it.get("wt", "Sword")) if s == "weapon" else str(it.get("kd", s))

static func slot_of(kind: String) -> String:
	return str(SLOT_OF.get(kind, "weapon"))

static func kind_name(kind: String) -> String:
	return str(KIND_NAME.get(kind, kind))

static func is_open(kind: String) -> bool:
	return slot_of(kind) in OPEN_SLOTS or kind in OPEN_KINDS

static func can_use(kind: String, cls: String) -> bool:
	return not USERS.has(kind) or cls in USERS[kind] or is_open(kind)

## Found more often by its USERS, the open kinds by everyone else too
static func favors(kind: String, cls: String) -> bool:
	return not USERS.has(kind) or cls in USERS[kind]

static func users_text(kind: String) -> String:
	if not USERS.has(kind): return "Every class"
	if is_open(kind): return "Every class, found most by " + ", ".join(USERS[kind])
	return ", ".join(USERS[kind])

# The kinds of a slot that a class finds most (its own); "" = all of them
static func kinds_for(slot: String, cls: String) -> Array:
	var out := []
	for k in KINDS:
		if slot_of(k) == slot and (cls == "" or favors(k, cls)): out.append(k)
	return out

# The kinds of a slot a class may find when luck looks past its own gear
static func open_kinds(slot: String) -> Array:
	var out := []
	for k in KINDS:
		if slot_of(k) == slot and is_open(k): out.append(k)
	return out

static func group_of(idx: int) -> int:
	for g in GROUPS.size():
		if idx < int(GROUPS[g][2]): return g
	return 0

static func tier_of(it: Dictionary) -> int:
	return maxi(0, RARITIES.find(str(it.get("r", "Common"))))

static func id_of(it: Dictionary) -> String:
	return "%s:%d" % [kind_of(it), tier_of(it)]

# The default rags of a new hero and the empty slots are not a find
static func is_find(it: Dictionary) -> bool:
	return int(it.get("v", 0)) > 0 and NAMES.has(kind_of(it))

# Strength of the power of a kind, 0 when that rarity has none
static func power(kind: String, tier: int) -> int:
	if not POWERS.has(kind) or tier < first_power(kind): return 0
	var v := int(POWERS[kind][2][mini(tier, 6) - first_power(kind)])
	return int(round(v * 1.5)) if tier >= VOID_T else v # Void: half again the Ancient power

static func first_power(kind: String) -> int:
	return 7 - POWERS[kind][2].size() if POWERS.has(kind) else 99

static func item_power(it: Dictionary, kind: String) -> int:
	return power(kind, tier_of(it)) if kind_of(it) == kind else 0

static func power_text(kind: String, tier: int) -> String:
	var v := power(kind, tier)
	return "" if v == 0 else str(POWERS[kind][1]) % v

# Chance of each rarity once something drops there. They add up to 1.
static func odds(source: String, fl: int, cursed := false, hell := false, extra := 1.0, void_ := false) -> Array[float]:
	var s: Dictionary = SOURCES[source]
	var luck := float(s["luck"]) * (1.0 + 0.5 * minf(fl, 100.0) / 100.0) * (1.25 if cursed else 1.0) * (VOID_LUCK if void_ else (HELL_LUCK if hell else 1.0)) * extra
	var out: Array[float] = []
	var total := 0.0
	for i in RARITIES.size():
		var open: bool = i >= int(s["min"]) and fl >= int(FIRST_FLOOR[i])
		out.append(float(WEIGHT[i]) * pow(luck, i) if open else 0.0)
		total += out[i]
	for i in out.size(): out[i] /= total
	return out

const HELL_LUCK := 2.6 ## Hell is rare and brutal, so its gear is the best there is
const HELL_DROPS := 3.0
const VOID_LUCK := 3.4 ## the Void is rarer and crueler than Hell, so it beats Hell's gear too
const VOID_DROPS := 4.0
static func drop_chance(source: String, cursed := false, hell := false, void_ := false) -> float:
	return minf(1.0, float(SOURCES[source]["chance"]) * (2.0 if cursed else 1.0) * (VOID_DROPS if void_ else (HELL_DROPS if hell else 1.0)))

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
