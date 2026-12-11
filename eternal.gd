extends RefCounted
# Eternal Talents: a permanent tree paid with Soul Embers, kept in user://eternal.json for every
# hero of this PC, in every mode and every save.
# Soul Embers are rare on purpose: 1 for a finished Trial, 3 for a finished Hard run, and a 1%
# chance from the boss of every floor that ends in 9. The whole tree costs about 1400 of them,
# so the crown at the top takes years.
# world.gd only sees bonuses_of(): a flat {bonus: value} that the host gives each hero (set_eternal).

const Items := preload("res://items.gd")
const ICONS := preload("res://items.png")
const FILE := "user://eternal.json"

const BRANCHES := [
	["WRATH", Color(1.0, 0.40, 0.34), "damage, crits, bosses"],
	["BULWARK", Color(0.50, 0.68, 1.0), "life, armor, survival"],
	["ARCANA", Color(0.74, 0.50, 1.0), "spells, mana, ultimate"],
	["SPIRIT", Color(0.44, 0.95, 0.62), "healing, potions, revives"],
	["SWIFTNESS", Color(0.36, 0.90, 0.95), "speed, dash, attack speed"],
	["FORTUNE", Color(1.0, 0.80, 0.30), "gold, experience, loot"],
]
## Embers that must be spent in the whole tree before a tier opens (tier 10 is the crown)
const GATE := [0, 1, 5, 12, 25, 50, 90, 150, 250, 400, 1200]
## The most any bonus may reach, whatever the tree holds
const CAPS := {"dr": 40.0, "dodge": 25.0, "cdr": 30.0, "shop": 40.0, "mpcost": 40.0, "dash": 50.0, "aspd": 50.0}
const ROMAN := ["ROOT", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "CROWN"]

# How each bonus reads. %s is the value of a rank times the ranks.
const FX := {
	"dmg": "+%s%% damage", "boss": "+%s%% damage to bosses", "elite": "+%s%% damage to elites and deep creatures",
	"crit": "+%s%% critical chance", "critd": "+%s%% critical damage", "exec": "+%s%% damage to enemies under 25%% life",
	"onkill": "Every kill heals %s%% of your life", "ls": "+%s%% life steal",
	"hp": "+%s life", "hplv": "+%s life for every level", "def": "+%s defense", "dr": "%s%% less damage taken",
	"dodge": "%s%% chance to dodge a blow", "thorn": "Foes that hit you take %s%% of your attack",
	"cheat": "Once per floor a deadly blow leaves you alive with %s%% life", "maxhit": "No single blow takes more than %s%% of your life",
	"mana": "+%s%% mana regeneration and fury gain", "spell": "+%s%% spell damage (keys 1 to 5)", "cdr": "%s%% shorter skill and spell cooldowns",
	"ult": "+%s%% ultimate charge", "mpcost": "Skills and spells cost %s%% less", "ult0": "Every floor starts with the ultimate %s%% charged",
	"pot": "+%s potions when a run starts", "heal": "+%s%% healing from potions and allies", "regen": "Regenerate %s%% of your life every 10 s",
	"revive": "Revives %s%% faster, yours and your allies'", "revhp": "Revived heroes stand up with %s%% more life", "care": "+%s%% healing you give",
	"potfloor": "+%s potion on every new floor", "undying": "Once per floor a deadly blow fully heals you instead",
	"spd": "+%s%% move speed, inside the class limit", "spdcap": "+%s%% to the speed limit of your class", "aspd": "+%s%% attack speed",
	"dash": "%s%% shorter dash cooldown", "phase": "Dashing keeps you untouchable %s s longer", "vis": "+%s sight",
	"gold": "+%s%% gold", "xp": "+%s%% experience", "shop": "Sanctuary shop %s%% cheaper", "luck": "+%s%% luck for rare gear",
	"drop": "+%s%% more gear drops", "bossdrop": "Bosses give you %s more item", "ember": "+%s%% Soul Ember chance from bosses",
	"crown": "You wear the crown of the Eternal"
}

# Where a node sits in its branch: tier, side (-1 left, 1 right), ranks, embers per rank, nodes that open it
const SLOTS := {
	"a": [1, 0, 3, 1, ["root"]], "b": [2, 0, 3, 2, ["a"]],
	"cL": [3, -1, 3, 3, ["b"]], "cR": [3, 1, 3, 3, ["b"]],
	"d": [4, 0, 3, 4, ["cL", "cR"]],
	"eL": [5, -1, 3, 6, ["d"]], "eR": [5, 1, 3, 6, ["d"]],
	"kA": [6, -1, 1, 15, ["eL"]], "kB": [6, 1, 1, 15, ["eR"]],
	"gL": [7, -1, 2, 10, ["kA", "kB"]], "gR": [7, 1, 2, 10, ["kA", "kB"]],
	"h": [8, 0, 3, 12, ["gL", "gR"]], "G": [9, 0, 1, 40, ["h"]]
}
# Every branch: [slot, name, icon (items.png kind), {bonus: per rank}, ranks (optional)]
# The two keystones of tier VI (kA, kB) shut each other: a hero walks one of the two paths.
const TREE := [
	[ # WRATH
		["a", "Sharpened Will", "Dagger", {"dmg": 2}],
		["b", "Keen Eye", "Sword", {"crit": 1}],
		["cL", "Brutality", "Axe", {"critd": 10}],
		["cR", "Giant Slayer", "Hammer", {"boss": 5}],
		["d", "Bloodletting", "Katana", {"dmg": 3}],
		["eL", "Butcher", "Scythe", {"elite": 6}],
		["eR", "Cruelty", "Club", {"crit": 1, "critd": 5}],
		["kA", "Executioner", "Greatsword", {"exec": 60}],
		["kB", "Bloodthirst", "Spear", {"onkill": 3}],
		["gL", "Warlord", "Flail", {"dmg": 4}],
		["gR", "Deadeye", "Crossbow", {"crit": 2, "critd": 10}],
		["h", "Ruin", "Greatsword", {"boss": 8, "elite": 8}],
		["G", "Godslayer", "Sword", {"dmg": 10, "boss": 25, "elite": 15}],
	],
	[ # BULWARK
		["a", "Thick Skin", "Leather", {"hp": 8}],
		["b", "Iron Hide", "armor", {"dr": 1}],
		["cL", "Stone Blood", "Helm", {"hplv": 1}],
		["cR", "Spiked Mail", "Buckler", {"thorn": 20}],
		["d", "Steadfast", "Shield", {"dr": 2}],
		["eL", "Bastion", "armor", {"def": 2, "hp": 15}],
		["eR", "Deflection", "Buckler", {"dodge": 2}],
		["kA", "Second Wind", "Talisman", {"cheat": 30}],
		["kB", "Unbreakable", "Shield", {"maxhit": 30}],
		["gL", "Juggernaut", "Helm", {"hplv": 2}],
		["gR", "Fortress", "armor", {"dr": 3}],
		["h", "Living Wall", "Shield", {"dr": 2, "hp": 25}],
		["G", "Aegis Eternal", "Shield", {"dr": 8, "hplv": 2, "thorn": 50}],
	],
	[ # ARCANA
		["a", "Spark", "Wand", {"mana": 5}],
		["b", "Focus", "Staff", {"spell": 3}],
		["cL", "Gathering Storm", "Tome", {"ult": 8}],
		["cR", "Quick Mind", "Hat", {"cdr": 2}],
		["d", "Arcane Mastery", "Staff", {"spell": 4}],
		["eL", "Leyline", "Robe", {"mana": 8}],
		["eR", "Spellweaver", "Wand", {"mpcost": 3}],
		["kA", "Overflow", "Phylactery", {"mpcost": 20}],
		["kB", "Battery", "Tome", {"ult0": 50}],
		["gL", "Archmage", "Hat", {"spell": 6}],
		["gR", "Chronomancy", "ring", {"cdr": 3}],
		["h", "Astral Tide", "Robe", {"mana": 10, "ult": 10}],
		["G", "Infinite Well", "Staff", {"spell": 15, "cdr": 6, "mpcost": 10}],
	],
	[ # SPIRIT
		["a", "Herbalist", "Relic", {"pot": 1}],
		["b", "Mending", "Talisman", {"heal": 5}],
		["cL", "Regrowth", "Fetish", {"regen": 0.5}],
		["cR", "Kinship", "Amulet", {"revive": 25}],
		["d", "Blessed", "Scepter", {"heal": 6}],
		["eL", "Vampiric Soul", "Relic", {"ls": 1}],
		["eR", "Shepherd", "Scepter", {"care": 8}],
		["kA", "Guardian Angel", "Relic", {"revive": 100, "revhp": 30}],
		["kB", "Bottomless Flask", "Talisman", {"potfloor": 1}],
		["gL", "Lifebloom", "Fetish", {"regen": 1}],
		["gR", "Saint", "Scepter", {"care": 12}],
		["h", "Sanctuary", "Talisman", {"heal": 8, "regen": 0.5}],
		["G", "Undying", "Relic", {"undying": 1}],
	],
	[ # SWIFTNESS
		["a", "Light Feet", "Boots", {"spd": 2}],
		["b", "Quickdraw", "Bow", {"aspd": 2}],
		["cL", "Tumbler", "Cloak", {"dash": 6}],
		["cR", "Eagle Eye", "Hood", {"vis": 1}, 1],
		["d", "Flurry", "Quiver", {"aspd": 3}],
		["eL", "Shadow Step", "Cloak", {"dash": 8}],
		["eR", "Slippery", "Leather", {"dodge": 2}],
		["kA", "Phantom", "Hood", {"phase": 0.35, "dash": 10}],
		["kB", "Wind Walker", "Boots", {"spdcap": 10, "spd": 5}],
		["gL", "Blur", "Longbow", {"aspd": 4}],
		["gR", "Ghost", "Cloak", {"dodge": 3}],
		["h", "Tempo", "Quiver", {"aspd": 3, "cdr": 2}],
		["G", "Time Thief", "Boots", {"aspd": 10, "cdr": 5, "dash": 15}],
	],
	[ # FORTUNE
		["a", "Coin Sense", "ring", {"gold": 5}],
		["b", "Scholar", "Amulet", {"xp": 4}],
		["cL", "Haggler", "Talisman", {"shop": 5}],
		["cR", "Lucky Star", "ring", {"luck": 3}],
		["d", "Treasure Hunter", "Amulet", {"drop": 8}],
		["eL", "Prospector", "Talisman", {"gold": 8}],
		["eR", "Sage", "Tome", {"xp": 6}],
		["kA", "Golden Touch", "ring", {"gold": 40, "shop": 10}],
		["kB", "Collector", "Amulet", {"bossdrop": 1}],
		["gL", "Fortune's Favor", "ring", {"luck": 4}],
		["gR", "Hoarder", "Talisman", {"drop": 10}],
		["h", "Kingmaker", "Amulet", {"xp": 8, "gold": 8}],
		["G", "Ember Seeker", "ring", {"ember": 100, "luck": 10}],
	],
]
# Bridges join two neighbour branches and need both: [tier, left branch, name, icon, bonus, ranks, embers]
const BRIDGES := [
	[4, 0, "Battle Hardened", "Greatsword", {"dmg": 2, "dr": 1}, 2, 5],
	[4, 1, "Runic Ward", "Fetish", {"dr": 1, "mana": 5}, 2, 5],
	[4, 2, "Font of Life", "Phylactery", {"spell": 3, "heal": 4}, 2, 5],
	[4, 3, "Second Breath", "Cloak", {"regen": 0.5, "dash": 4}, 2, 5],
	[4, 4, "Opportunist", "Dagger", {"aspd": 2, "gold": 5}, 2, 5],
	[8, 0, "Warbringer", "Axe", {"dmg": 6, "dr": 2}, 1, 25],
	[8, 1, "Spellguard", "Tome", {"dr": 2, "cdr": 3}, 1, 25],
	[8, 2, "Lifeweaver", "Scepter", {"spell": 8, "care": 10}, 1, 25],
	[8, 3, "Wind of Mercy", "Amulet", {"revive": 50, "dodge": 3}, 1, 25],
	[8, 4, "Gilded Haste", "Quiver", {"aspd": 5, "luck": 5}, 1, 25],
]
const BX := 140.0 ## between branches, in tree units
const OX := 38.0  ## left and right nodes of a branch
const TY := 100.0 ## between tiers
const RAD := {"root": 20.0, "node": 17.0, "key": 21.0, "grand": 25.0, "bridge": 16.0, "crown": 30.0}

# ---------- The tree (built once, shared by the host's checks and the screen) ----------
static var _nodes: Array = []
static var _by := {}

static func nodes() -> Array:
	if _nodes.is_empty(): _build()
	return _nodes

static func node(id: String) -> Dictionary:
	if _nodes.is_empty(): _build()
	return _by.get(id, {})

static func _add(d: Dictionary) -> void:
	d["pos"] = Vector2(d["x"], d["y"])
	_nodes.append(d); _by[d["id"]] = d

static func _build() -> void:
	_add({"id": "root", "n": "Spark of Eternity", "b": -1, "t": 0, "x": 0.0, "y": 30.0, "max": 1, "c": 1, "ic": "Fetish", "kind": "root",
		"fx": {"dmg": 3, "hp": 10, "pot": 1}, "req": [], "need": [], "ex": ""})
	for b in TREE.size():
		for row in TREE[b]:
			var s: Array = SLOTS[row[0]]
			var req: Array = []
			for r in s[4]: req.append("root" if r == "root" else "%d%s" % [b, r])
			var sl: String = row[0]
			_add({"id": "%d%s" % [b, sl], "n": row[1], "b": b, "t": s[0], "x": (b - 2.5) * BX + s[1] * OX, "y": -s[0] * TY,
				"max": row[4] if row.size() > 4 else s[2], "c": s[3], "ic": row[2], "fx": row[3], "req": req, "need": [],
				"kind": "key" if sl.begins_with("k") else ("grand" if sl == "G" else "node"),
				"ex": ("%dkB" % b) if sl == "kA" else (("%dkA" % b) if sl == "kB" else "")})
	for br in BRIDGES:
		var t: int = br[0]; var b: int = br[1]
		var a := "%dcR" % b if t == 4 else "%dgR" % b
		var z := "%dcL" % (b + 1) if t == 4 else "%dgL" % (b + 1)
		_add({"id": "x%d_%d" % [t, b], "n": br[2], "b": b, "b2": b + 1, "t": t, "x": (b - 2.0) * BX, "y": -t * TY - 8.0,
			"max": br[5], "c": br[6], "ic": br[3], "fx": br[4], "req": [], "need": [a, z], "kind": "bridge", "ex": ""})
	var gs: Array = []
	for b in TREE.size(): gs.append("%dG" % b)
	_add({"id": "crown", "n": "The Eternal", "b": -1, "t": 10, "x": 0.0, "y": -10 * TY - 50.0, "max": 1, "c": 100, "ic": "Helm", "kind": "crown",
		"fx": {"dmg": 15, "dr": 5, "xp": 15, "gold": 15, "crown": 1}, "req": [], "need": gs, "ex": ""})

## Embers to learn everything a single hero can hold (one keystone per branch)
static func full_cost() -> int:
	var n := 0
	for d in nodes():
		if str(d["id"]).ends_with("kB"): continue
		n += int(d["max"]) * int(d["c"])
	return n

## Sum of every learned rank, with the caps. This is all the game needs to know.
static func bonuses_of(r: Dictionary) -> Dictionary:
	var out := {}
	var cr := clean(r)
	for id in cr.keys():
		var d := node(str(id))
		for k in d["fx"].keys(): out[k] = float(out.get(k, 0.0)) + float(d["fx"][k]) * int(cr[id])
	for k in CAPS.keys():
		if out.has(k): out[k] = minf(float(out[k]), float(CAPS[k]))
	return out

## Ranks that came from a file or from a guest: only real nodes, never past their ranks, one keystone of each pair
static func clean(r) -> Dictionary:
	var out := {}
	if not r is Dictionary: return out
	for id in r.keys():
		var d := node(str(id))
		if d.is_empty(): continue
		var k := clampi(int(r[id]), 0, int(d["max"]))
		if k <= 0 or (d["ex"] != "" and out.has(d["ex"])): continue
		out[str(id)] = k
	return out

static func fx_text(key: String, v: float) -> String:
	var n := ("%d" % int(v)) if is_equal_approx(v, roundf(v)) else ("%.2f" % v).trim_suffix("0")
	var f: String = FX.get(key, key + " %s")
	return f % n if f.contains("%s") else f

## The same bonus in few words, for the summary of the whole tree
const SHORT := {
	"dmg": "+%s%% damage", "boss": "+%s%% vs bosses", "elite": "+%s%% vs elites", "crit": "+%s%% crit chance", "critd": "+%s%% crit damage",
	"exec": "+%s%% vs dying foes", "onkill": "Kills heal %s%%", "ls": "+%s%% life steal", "hp": "+%s life", "hplv": "+%s life per level",
	"def": "+%s defense", "dr": "%s%% less damage", "dodge": "%s%% dodge", "thorn": "Thorns, %s%% of attack", "cheat": "Cheat death, %s%% life",
	"maxhit": "Blows cap at %s%% life", "mana": "+%s%% mana and fury", "spell": "+%s%% spell damage", "cdr": "%s%% faster cooldowns",
	"ult": "+%s%% ultimate charge", "mpcost": "Skills cost %s%% less", "ult0": "Ultimate starts %s%%", "pot": "+%s starting potions",
	"heal": "+%s%% healing taken", "regen": "Regen %s%% life each 10 s", "revive": "Revives %s%% faster", "revhp": "+%s%% life on revive",
	"care": "+%s%% healing given", "potfloor": "+%s potion per floor", "undying": "Undying once per floor", "spd": "+%s%% move speed",
	"spdcap": "+%s%% speed limit", "aspd": "+%s%% attack speed", "dash": "Dash %s%% sooner", "phase": "+%s s dash shield", "vis": "+%s sight",
	"gold": "+%s%% gold", "xp": "+%s%% experience", "shop": "Shop %s%% cheaper", "luck": "+%s%% rare gear luck", "drop": "+%s%% gear drops",
	"bossdrop": "+%s boss item", "ember": "+%s%% ember chance", "crown": "Crown of the Eternal"
}
static func short_text(key: String, v: float) -> String:
	var n := ("%d" % int(v)) if is_equal_approx(v, roundf(v)) else ("%.2f" % v).trim_suffix("0")
	var f: String = SHORT.get(key, FX.get(key, key + " %s"))
	return f % n if f.contains("%s") else f

static func node_text(d: Dictionary, ranks: int) -> String:
	var parts: Array = []
	for k in d["fx"].keys(): parts.append(fx_text(k, float(d["fx"][k]) * ranks))
	return ", ".join(parts)

static func branch_col(d: Dictionary) -> Color:
	if int(d["b"]) < 0: return Color(1.0, 0.82, 0.32)
	var c: Color = BRANCHES[int(d["b"])][1]
	if d.has("b2"): c = c.lerp(BRANCHES[int(d["b2"])][1], 0.5)
	return c

static func tier_icon(t: int) -> int: # rarity column of items.png: the higher, the rarer the icon
	return [0, 0, 1, 1, 2, 3, 4, 4, 5, 6, 6][clampi(t, 0, 10)]

# ---------- The profile of this PC ----------
var m: Node2D # main.gd, which owns the drawing kit
var embers := 0       # to spend
var earned := 0       # ever found
var ranks := {}       # node id -> ranks
var stats := {"trial": 0, "hard": 0, "boss": 0}
var history: Array = [] # [date, embers, why], newest first

var file := FILE      # tests use another one

func _init(main: Node2D, path := FILE) -> void:
	m = main; file = path
	var d = JSON.parse_string(FileAccess.get_file_as_string(file)) if FileAccess.file_exists(file) else null
	if typeof(d) != TYPE_DICTIONARY: return
	embers = maxi(0, int(d.get("embers", 0))); earned = maxi(embers, int(d.get("earned", 0)))
	ranks = clean(d.get("ranks", {}))
	if d.get("stats") is Dictionary:
		for k in stats.keys(): stats[k] = int(d["stats"].get(k, 0))
	if d.get("history") is Array: history = d["history"].slice(0, 20)

func save() -> void:
	var f := FileAccess.open(file, FileAccess.WRITE)
	if f: f.store_string(JSON.stringify({"embers": embers, "earned": earned, "ranks": ranks, "stats": stats, "history": history}, " "))

func bonuses() -> Dictionary:
	return bonuses_of(ranks)

func rank(id: String) -> int:
	return int(ranks.get(id, 0))

func spent() -> int:
	var n := 0
	for id in ranks.keys(): n += int(ranks[id]) * int(node(id)["c"])
	return n

## Why this node cannot take one more rank now, "" when it can
func why_not(id: String) -> String:
	var d := node(id)
	if d.is_empty(): return "?"
	if rank(id) >= int(d["max"]): return "Mastered"
	if d["ex"] != "" and rank(d["ex"]) > 0: return "You walk the path of %s. Reset to change" % node(d["ex"])["n"]
	var t := int(d["t"])
	if spent() < int(GATE[t]): return "Tier %s opens after %d embers spent in the tree (%d now)" % [ROMAN[t], GATE[t], spent()]
	if not d["req"].is_empty():
		var ok := false
		for r in d["req"]: ok = ok or rank(r) > 0
		if not ok: return "Learn %s first" % " or ".join(d["req"].map(func(r): return node(r)["n"]))
	var miss: Array = d["need"].filter(func(r): return rank(r) <= 0)
	if not miss.is_empty(): return "Needs %s" % (", ".join(miss.map(func(r): return node(r)["n"])) if miss.size() <= 3 else "%d more nodes below" % miss.size())
	if embers < int(d["c"]): return "Needs %d Soul Ember%s (you have %d)" % [d["c"], "s" if int(d["c"]) > 1 else "", embers]
	return ""

## Open to learn once the embers come: only the price is missing
func reachable(id: String) -> bool:
	var w := why_not(id)
	return w == "" or w.begins_with("Needs ") and w.contains("Soul Ember")

func learn(id: String) -> bool:
	if why_not(id) != "": return false
	embers -= int(node(id)["c"])
	ranks[id] = rank(id) + 1
	_flash = {"id": id, "t": Time.get_ticks_msec()}
	save()
	return true

func reset() -> void:
	embers += spent(); ranks.clear(); save()

func add(n: int, why: String, kind: String) -> void:
	if n <= 0: return
	embers += n; earned += n
	if stats.has(kind): stats[kind] = int(stats[kind]) + n
	history.push_front([Time.get_date_string_from_system(), n, why])
	if history.size() > 20: history.resize(20)
	save()
	toast = {"n": n, "why": why, "t": Time.get_ticks_msec()}

# ---------- The screen ----------
const TOP := 52.0
const BOTTOM := 126.0
var cam := Vector2(0, -120)
var zoom := 1.0
var sel := "root"
var hov := ""
var summary := false
var _pressing := false
var _moved := 0.0
var _reset_t := -99999
var _flash := {}
var toast := {}

func open() -> void:
	m.screen = "ETERNAL"; summary = false
	# Start on the first node that can be learned now, else on the highest one learned
	sel = "root"
	var top := INF
	for d in nodes():
		if why_not(d["id"]) == "": sel = d["id"]; break
		if rank(d["id"]) > 0 and float(d["y"]) < top: top = d["y"]; sel = d["id"]
	zoom = 1.0
	_focus(sel, true)

func _view(vs: Vector2) -> Rect2:
	return Rect2(0, TOP, vs.x, vs.y - TOP - BOTTOM)

func to_screen(p: Vector2, vs: Vector2) -> Vector2:
	return _view(vs).get_center() + (p - cam) * zoom

func _clamp() -> void:
	zoom = clampf(zoom, 0.32, 1.6)
	cam.x = clampf(cam.x, -420.0, 420.0); cam.y = clampf(cam.y, -1130.0, 60.0)

func _focus(id: String, center := false) -> void:
	var d := node(id)
	if d.is_empty(): return
	var vs: Vector2 = m.get_viewport_rect().size
	var v := _view(vs).grow(-60.0)
	if center or not v.has_point(to_screen(d["pos"], vs)): cam = d["pos"]
	_clamp()

func node_at(mp: Vector2, vs: Vector2) -> String:
	if not _view(vs).has_point(mp): return ""
	var best := ""; var bd := INF
	for d in nodes():
		var dd: float = to_screen(d["pos"], vs).distance_to(mp)
		if dd < (float(RAD[d["kind"]]) + 5.0) * zoom and dd < bd: bd = dd; best = d["id"]
	return best

func input(ev: InputEvent) -> void:
	var vs: Vector2 = m.get_viewport_rect().size
	if ev is InputEventMouseButton:
		if ev.button_index == MOUSE_BUTTON_LEFT:
			if ev.pressed:
				if m._click(ev.position): return
				_pressing = _view(vs).has_point(ev.position) and not summary; _moved = 0.0
			elif _pressing:
				_pressing = false
				if _moved < 7.0:
					var id := node_at(ev.position, vs)
					if id != "":
						if id == sel: learn(id)
						sel = id
		elif ev.pressed and ev.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN] and not summary:
			_zoom_at(ev.position, 1.12 if ev.button_index == MOUSE_BUTTON_WHEEL_UP else 1.0 / 1.12)
	elif ev is InputEventMouseMotion:
		if _pressing and ev.button_mask & MOUSE_BUTTON_MASK_LEFT:
			_moved += ev.relative.length()
			cam -= ev.relative / zoom; _clamp()
		hov = node_at(ev.position, vs)
		m._hover_at(ev.position)
	m.queue_redraw()

func _zoom_at(mp: Vector2, f: float) -> void:
	var vs: Vector2 = m.get_viewport_rect().size
	var before := cam + (mp - _view(vs).get_center()) / zoom
	zoom *= f; _clamp()
	cam = before - (mp - _view(vs).get_center()) / zoom; _clamp()

func key(k: int) -> bool: # false closes the screen
	match k:
		KEY_ESCAPE:
			if summary: summary = false; return true
			return false
		KEY_TAB: summary = not summary
		KEY_ENTER, KEY_KP_ENTER, KEY_SPACE: learn(sel)
		KEY_R: _reset_click()
		KEY_F, KEY_HOME:
			if zoom > 0.5: zoom = 0.34; cam = Vector2(0, -520)
			else: zoom = 1.0; _focus(sel, true)
			_clamp()
		KEY_EQUAL, KEY_KP_ADD: _zoom_at(_view(m.get_viewport_rect().size).get_center(), 1.15)
		KEY_MINUS, KEY_KP_SUBTRACT: _zoom_at(_view(m.get_viewport_rect().size).get_center(), 1.0 / 1.15)
		KEY_LEFT, KEY_A: _step(Vector2.LEFT)
		KEY_RIGHT, KEY_D: _step(Vector2.RIGHT)
		KEY_UP, KEY_W: _step(Vector2.UP)
		KEY_DOWN, KEY_S: _step(Vector2.DOWN)
	return true

# Arrow keys jump to the closest node that way
func _step(dir: Vector2) -> void:
	var at: Vector2 = node(sel)["pos"]
	var best := ""; var bs := INF
	for d in nodes():
		var v: Vector2 = d["pos"] - at
		if v.length() < 1.0: continue
		var dot := v.normalized().dot(dir)
		if dot < 0.45: continue
		var sc := v.length() * (2.2 - dot * 1.2)
		if sc < bs: bs = sc; best = d["id"]
	if best != "": sel = best; _focus(sel)

func _reset_click() -> void:
	if Time.get_ticks_msec() - _reset_t < 3000:
		reset(); _reset_t = -99999
	else: _reset_t = Time.get_ticks_msec()

# A glowing ember: the icon of the currency
func ember_icon(c: Vector2, s: float) -> void:
	m._glow(c, s * 1.5, Color(1.0, 0.45, 0.1, 0.55))
	m.draw_colored_polygon(PackedVector2Array([c + Vector2(0, -s), c + Vector2(s * 0.62, s * 0.05), c + Vector2(0, s * 0.8), c + Vector2(-s * 0.62, s * 0.05)]), Color(1.0, 0.42, 0.08))
	m.draw_colored_polygon(PackedVector2Array([c + Vector2(0, -s * 0.45), c + Vector2(s * 0.3, s * 0.15), c + Vector2(0, s * 0.55), c + Vector2(-s * 0.3, s * 0.15)]), Color(1.0, 0.9, 0.45))

func _icon(c: Vector2, px: float, d: Dictionary, mod := Color.WHITE) -> void:
	var kind: String = d["ic"]
	if not Items.ROW.has(kind): return
	m.draw_texture_rect_region(ICONS, Rect2(c - Vector2(px, px) * 0.5, Vector2(px, px)), Rect2(tier_icon(int(d["t"])) * 34 + 1, int(Items.ROW[kind]) * 34 + 1, 32, 32), mod)

func _shape(c: Vector2, r: float, kind: String, fill: Color, line: Color, lw: float) -> void:
	var pts := PackedVector2Array()
	var n := {"key": 4, "bridge": 4, "grand": 8, "crown": 10}.get(kind, 0) as int
	if n == 0:
		m.draw_circle(c, r, fill)
		m.draw_arc(c, r, 0.0, TAU, 28, line, lw, true)
		return
	for i in n:
		var a := TAU * i / n - PI * 0.5
		var rr := r * (0.78 if kind == "crown" and i % 2 == 1 else 1.0)
		pts.append(c + Vector2(cos(a), sin(a)) * rr)
	m.draw_colored_polygon(pts, fill)
	pts.append(pts[0])
	m.draw_polyline(pts, line, lw, true)

func draw(vs: Vector2) -> void:
	m.draw_rect(Rect2(Vector2.ZERO, vs), Color(0.018, 0.022, 0.04))
	var view := _view(vs)
	# Far stars that drift slower than the tree
	for i in 90:
		var sx := fposmod(i * 211.7 + i * i * 3.1 - cam.x * zoom * 0.25, vs.x)
		var sy := fposmod(i * 97.3 + i * i * 7.7 - cam.y * zoom * 0.25, vs.y)
		var a := 0.15 + 0.35 * float(i % 4) / 3.0
		m.draw_rect(Rect2(sx, sy, 1.5 if i % 5 else 2.5, 1.5 if i % 5 else 2.5), Color(0.75, 0.82, 1.0, a))
	var spent_now := spent()
	# Tier bands: a line and the price of the tier on the left
	for t in range(0, 11):
		var y := to_screen(Vector2(0, -t * TY), vs).y
		if y < view.position.y + 34.0 or y > view.end.y + 20.0: continue
		var open := spent_now >= int(GATE[t])
		m.draw_line(Vector2(0, y), Vector2(vs.x, y), Color(0.3, 0.36, 0.5, 0.10 if open else 0.22), 1.0)
		m._to(Vector2(8, y - 4), ROMAN[t], 12, Color(0.7, 0.76, 0.9, 0.8) if open else Color(1.0, 0.45, 0.4, 0.9))
		if not open: m._to(Vector2(8, y + 12), "opens at %d spent" % GATE[t], 10, Color(1.0, 0.55, 0.45, 0.85))
	# Lines between nodes
	var lw := clampf(3.0 * zoom, 1.2, 4.0)
	for d in nodes():
		var b: Vector2 = to_screen(d["pos"], vs)
		for pid in d["req"] + d["need"]:
			var pd := node(pid)
			var a: Vector2 = to_screen(pd["pos"], vs)
			if not view.grow(40.0).intersects(Rect2(a, Vector2.ZERO).expand(b)): continue
			var col := branch_col(d)
			if rank(pid) > 0 and rank(d["id"]) > 0: m.draw_line(a, b, Color(col, 0.95), lw, true)
			elif rank(pid) > 0: m.draw_line(a, b, Color(col.darkened(0.35), 0.6), lw * 0.7, true)
			else: m.draw_line(a, b, Color(0.22, 0.26, 0.36, 0.55), maxf(1.0, lw * 0.45), true)
	# The nodes
	var now := Time.get_ticks_msec()
	for d in nodes():
		var c: Vector2 = to_screen(d["pos"], vs)
		var r: float = float(RAD[d["kind"]]) * zoom
		if not view.grow(r + 30.0).has_point(c): continue
		var id: String = d["id"]
		var k := rank(id); var mx := int(d["max"])
		var col := branch_col(d)
		var why := why_not(id)
		var shut: bool = d["ex"] != "" and rank(d["ex"]) > 0 and k == 0
		var fill := Color(0.05, 0.055, 0.08); var line := Color(0.24, 0.28, 0.38); var lwid := 1.5; var imod := Color(0.45, 0.45, 0.5, 0.8)
		if k >= mx:
			m._glow(c, r * 2.1, Color(col, 0.35))
			fill = col.darkened(0.55); line = col.lightened(0.25); lwid = 3.0; imod = Color.WHITE
		elif k > 0:
			fill = col.darkened(0.72); line = col; lwid = 2.5; imod = Color(1, 1, 1, 0.95)
		elif why == "":
			fill = Color(0.09, 0.08, 0.05); line = m.UI_GOLD; lwid = 2.5; imod = Color(1, 1, 1, 0.9)
		elif reachable(id):
			fill = Color(0.07, 0.08, 0.11); line = col.darkened(0.25); lwid = 2.0; imod = Color(0.85, 0.85, 0.9, 0.85)
		if shut: line = Color(0.55, 0.2, 0.2, 0.8); imod = Color(0.4, 0.3, 0.3, 0.6)
		if id == sel: _shape(c, r + 6.0 * zoom, d["kind"], Color(0, 0, 0, 0), Color(1, 1, 1, 0.9), 2.0)
		elif id == hov: _shape(c, r + 4.0 * zoom, d["kind"], Color(0, 0, 0, 0), Color(1, 1, 1, 0.45), 1.5)
		_shape(c, r, d["kind"], fill, line, lwid)
		_icon(c, r * 1.3, d, imod)
		if shut:
			m.draw_line(c - Vector2(r, r) * 0.5, c + Vector2(r, r) * 0.5, Color(0.9, 0.25, 0.25, 0.8), 2.0)
		if not _flash.is_empty() and _flash["id"] == id and now - int(_flash["t"]) < 700:
			var f := (now - int(_flash["t"])) / 700.0
			m.draw_arc(c, r * (1.0 + f * 1.6), 0.0, TAU, 32, Color(1.0, 0.85, 0.4, 1.0 - f), 3.0)
			m.queue_redraw()
		if mx > 1 and zoom >= 0.5:
			var rt := "%d/%d" % [k, mx]
			m._to(c + Vector2(-30, r + 12.0 * minf(zoom, 1.0)), rt, int(clampf(11.0 * zoom, 9.0, 13.0)), col.lightened(0.3) if k > 0 else m.UI_DIM, 60, 1)
		if zoom >= 0.75 and (d["kind"] in ["key", "grand", "crown", "root"] or zoom >= 1.3):
			m._to(c + Vector2(-70, -r - 6.0), str(d["n"]), int(clampf(11.0 * zoom, 10.0, 14.0)), col.lightened(0.2) if k > 0 else Color(0.8, 0.84, 0.92, 0.9), 140, 1)
	# Branch names follow the camera at the top of the view, on their own strip
	m.draw_rect(Rect2(0, view.position.y, vs.x, 24), Color(0.03, 0.035, 0.06, 0.88))
	for b in BRANCHES.size():
		var bx := to_screen(Vector2((b - 2.5) * BX, 0), vs).x
		if bx < -60.0 or bx > vs.x + 60.0: continue
		m._to(Vector2(bx - 60, view.position.y + 16), BRANCHES[b][0], clampi(int(15.0 * zoom), 8, 12), BRANCHES[b][1], 120, 1)
	_top(vs)
	_bottom(vs)
	if summary: _summary(vs)

func _top(vs: Vector2) -> void:
	m._box(Rect2(0, 0, vs.x, TOP), Color(0.04, 0.05, 0.08, 0.97), m.UI_LINE, 0)
	m._t(Vector2(14, 22), "ETERNAL TALENTS", 18, m.UI_GOLD)
	m._t(Vector2(14, 42), "Forever, for every hero of this PC", 11, m.UI_DIM)
	ember_icon(Vector2(222, 26), 11.0)
	m._t(Vector2(240, 25), "%d" % embers, 22, Color(1.0, 0.7, 0.3))
	m._t(Vector2(240, 43), "Soul Ember%s" % ("" if embers == 1 else "s"), 11, m.UI_DIM)
	var full := full_cost()
	m._t(Vector2(330, 22), "Spent %d of %d" % [spent(), full], 12, m.UI_TEXT)
	m._bar(Rect2(330, 30, 150, 9), float(spent()) / full, m.UI_GOLD)
	var armed := Time.get_ticks_msec() - _reset_t < 3000
	m._btn_text(Rect2(vs.x - 314, 10, 104, 32), "TAB", "Info", func(): summary = not summary, summary, m.UI_GOLD)
	m._btn_text(Rect2(vs.x - 204, 10, 92, 32), "R", "Sure?" if armed else "Reset", _reset_click, armed, m.UI_RED)
	m._btn_text(Rect2(vs.x - 106, 10, 96, 32), "ESC", "Back", func(): m.screen = "MENU", false, m.UI_BLUE)
	if armed: m.queue_redraw()

func _bottom(vs: Vector2) -> void:
	var r := Rect2(0, vs.y - BOTTOM, vs.x, BOTTOM)
	m._box(r, Color(0.04, 0.05, 0.08, 0.97), m.UI_LINE, 0)
	var d := node(sel)
	if d.is_empty(): return
	var col := branch_col(d)
	var k := rank(sel); var mx := int(d["max"])
	var x := 14.0; var y := r.position.y
	m._box(Rect2(x, y + 12, 62, 62), col.darkened(0.7), col, 8, 2)
	_icon(Vector2(x + 31, y + 43), 50.0, d)
	var bname: String = "ROOT" if int(d["b"]) < 0 and d["kind"] == "root" else ("CROWN" if d["kind"] == "crown" else (BRANCHES[int(d["b"])][0] + ((" + " + BRANCHES[int(d["b2"])][0]) if d.has("b2") else "")))
	var kinds := {"key": "KEYSTONE", "grand": "GRAND KEYSTONE", "bridge": "BRIDGE", "crown": "THE TOP", "root": "THE ROOT", "node": "TALENT"}
	m._t(Vector2(x + 76, y + 30), str(d["n"]), 18, col.lightened(0.15))
	m._t(Vector2(x + 76, y + 47), "%s   %s   TIER %s   rank %d of %d" % [kinds[d["kind"]], bname, ROMAN[int(d["t"])], k, mx], 11, m.UI_DIM)
	var lx := x + 76.0; var ly := y + 68.0; var lw := vs.x - 300.0
	if k > 0: m._t(Vector2(lx, ly), "Now:  " + node_text(d, k), 13, m.UI_GREEN, lw); ly += 18.0
	if k < mx: m._t(Vector2(lx, ly), ("Next rank:  " if k > 0 else "Learn it:  ") + node_text(d, k + 1), 13, m.UI_TEXT if k > 0 else m.UI_BLUE, lw); ly += 18.0
	if d["ex"] != "": m._t(Vector2(lx, ly), "Choose one path: %s or %s, never both" % [d["n"], node(d["ex"])["n"]], 11, m.UI_VIOLET, lw); ly += 16.0
	elif d["kind"] == "crown": m._t(Vector2(lx, ly), "Needs the six Grand Keystones", 11, m.UI_VIOLET, lw)
	# Price and the button
	var bx := vs.x - 212.0
	var why := why_not(sel)
	m._t(Vector2(bx, y + 24), "Rank price", 11, m.UI_DIM)
	ember_icon(Vector2(bx + 82, y + 20), 7.0)
	m._t(Vector2(bx + 94, y + 25), "%d" % int(d["c"]), 15, Color(1.0, 0.7, 0.3))
	if k >= mx:
		m._box(Rect2(bx, y + 36, 196, 40), col.darkened(0.6), col, 6, 2)
		m._t(Vector2(bx, y + 62), "MASTERED", 15, col.lightened(0.3), 196, 1)
	else:
		m._btn_text(Rect2(bx, y + 36, 196, 40), "ENT", "Learn", learn.bind(sel), why == "", m.UI_GOLD if why == "" else m.UI_LINE)
		if why != "": m.draw_multiline_string(ThemeDB.fallback_font, Vector2(bx, y + 92), why, HORIZONTAL_ALIGNMENT_LEFT, 200, 11, 2, m.UI_RED)
	m._t(Vector2(0, vs.y - 6), "Click a node, click it again to learn   |   drag or arrows to move   |   wheel or F to zoom", 10, m.UI_DIM, vs.x - 230, 1)

func _summary(vs: Vector2) -> void:
	var r := Rect2(vs * 0.5 - Vector2(370, 230), Vector2(740, 460))
	m._panel(r, "YOUR ETERNAL POWER", m.UI_GOLD, 0.55)
	var bon := bonuses()
	var x := r.position.x + 24; var y := r.position.y + 62
	if bon.is_empty(): m._t(Vector2(x, y), "Nothing yet. The first Soul Ember goes to the root of the tree.", 13, m.UI_DIM, 340)
	var order: Array = FX.keys()
	var shown := 0
	for k in order:
		if not bon.has(k): continue
		var cap := " (max)" if CAPS.has(k) and float(bon[k]) >= float(CAPS[k]) else ""
		m._t(Vector2(x + (shown / 20) * 182, y + (shown % 20) * 17), short_text(k, float(bon[k])) + cap, 11, m.UI_GREEN if cap == "" else m.UI_GOLD, 180)
		shown += 1
	var rx := r.position.x + 400; var ry := r.position.y + 62
	var learned := 0; var all_ranks := 0; var got_ranks := 0
	for d in nodes():
		all_ranks += int(d["max"]); got_ranks += rank(d["id"])
		if rank(d["id"]) > 0: learned += 1
	m._t(Vector2(rx, ry), "PROGRESS", 13, m.UI_BLUE); ry += 20
	for l in ["Nodes learned  %d of %d" % [learned, nodes().size()], "Ranks  %d of %d" % [got_ranks, all_ranks], "Embers spent  %d of %d" % [spent(), full_cost()],
			"Crown  %s" % ("WORN" if rank("crown") > 0 else "far above")]:
		m._t(Vector2(rx, ry), l, 12, m.UI_TEXT); ry += 17
	ry += 10
	m._t(Vector2(rx, ry), "HOW TO FIND SOUL EMBERS", 13, Color(1.0, 0.7, 0.3)); ry += 20
	for l in ["Finish a Trial (floors 1 to 50): 1 ember", "Finish Hard (floors 1 to 100): 3 embers", "Boss of a floor ending in 9: 1% chance", "Ember Seeker doubles that chance"]:
		m._t(Vector2(rx, ry), l, 12, m.UI_TEXT); ry += 17
	ry += 10
	m._t(Vector2(rx, ry), "FOUND  %d   (Trials %d, Hard %d, bosses %d)" % [earned, stats["trial"], stats["hard"], stats["boss"]], 12, m.UI_DIM); ry += 20
	for h in history.slice(0, 5):
		m._t(Vector2(rx, ry), "%s  +%d  %s" % [h[0], int(h[1]), h[2]], 11, m.UI_DIM, 320); ry += 15
	m._t(Vector2(r.position.x, r.end.y - 14), "TAB or ESC closes", 11, m.UI_DIM, r.size.x, 1)

## The card that tells a Soul Ember arrived, on any screen
func draw_toast(vs: Vector2) -> void:
	if toast.is_empty(): return
	var age := (Time.get_ticks_msec() - int(toast["t"])) / 1000.0
	if age > 7.0: toast = {}; return
	var a := clampf(minf(age * 3.0, (7.0 - age) * 1.5), 0.0, 1.0)
	var r := Rect2(vs.x * 0.5 - 210, 96, 420, 74)
	m._box(r, Color(0.08, 0.04, 0.02, 0.92 * a), Color(1.0, 0.6, 0.2, a), 10, 2)
	ember_icon(r.position + Vector2(38, 37), 16.0)
	m._t(r.position + Vector2(70, 30), "+%d SOUL EMBER%s" % [toast["n"], "S" if int(toast["n"]) > 1 else ""], 20, Color(1.0, 0.72, 0.3, a))
	m._t(r.position + Vector2(70, 52), str(toast["why"]), 12, Color(1.0, 0.92, 0.8, a), 340)
	m._t(r.position + Vector2(70, 66), "Spend it in Eternal Talents, on the main menu", 10, Color(0.8, 0.75, 0.7, a), 340)
	m.queue_redraw()
