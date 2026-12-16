extends RefCounted
# The Market (6.1.0): every sanctuary from floor 10 has a hall of pedestals on the way in (items "MK").
# Four rows of five, one row per way of fighting, so nobody finds a row of things they cannot use:
#   0 Blades and plate   two melee weapons, plate, a helm or a shield, one more melee piece
#   1 Bows and leather   two ranged weapons, leather, a hood, a light off hand or short blade
#   2 Staffs and robes   two staffs, wands or scepters, a robe or a hat, two spell scrolls (6.5.0)
#   3 Jewels             a ring, an amulet, a talisman, a cloak and boots
# Quality follows the floor (rolled like a goblin's prize, never Common), prices follow the floor and
# the rarity and move up to 30% either way. Every hero buys their own copy of a pedestal, once: what one
# friend buys stays there for the others.
const Items := preload("res://items.gd")
const Magic := preload("res://magic.gd")
const FROM := 10
const WIDTH := 16 ## columns of the hall, west of the sanctuary
const REACH := 0.95
const COL := Color(0.45, 0.9, 0.75)
const ROW_NAME := ["Blades and plate", "Bows and leather", "Staffs and robes", "Jewels"]
const MELEE := ["Sword", "Axe", "Spear", "Dagger", "Hammer", "Greatsword", "Katana", "Flail", "Club", "Scythe",
	"Battleaxe", "Maul", "Poleaxe", "Halberd", "Mace", "Knuckles", "Shortsword"]
const RANGED := ["Bow", "Longbow", "Crossbow", "Throwing"]
const MAGIC := ["Staff", "Wand", "Scepter"]
## What each row holds: lists to pick one kind from, in order
const STOCK := [
	[MELEE, MELEE, ["armor"], ["Helm", "Shield"], MELEE + ["armor", "Helm", "Shield"]],
	[RANGED, RANGED, ["Leather"], ["Hood"], ["Buckler", "Shortsword", "Dagger", "Spear", "Throwing"]],
	[MAGIC, MAGIC, ["Robe", "Hat"], ["Scroll"], ["Scroll"]],
	[["ring"], ["Amulet"], ["Talisman"], ["Cloak"], ["Boots"]],
]
const PRICE_T := [1.0, 1.6, 2.8, 5.0, 9.0, 16.0, 28.0, 50.0]
const SPREAD := 0.3

static func width(w, fl: int) -> int:
	return WIDTH if w.is_safe_floor(fl) and fl >= FROM else 0

## Carves the hall west of the sanctuary and puts the pedestals in it. Called by gen_floor.
static func build(w) -> void:
	if int(w.mkt_w) <= 0: return
	var h := int(w.h)
	w._carve_room(Rect2i(2, 2, WIDTH - 3, h - 4))
	for x in range(WIDTH - 1, WIDTH + 2): # the way into the sanctuary, three wide
		for y in range(int(h / 2) - 1, int(h / 2) + 2): w._set_tile(x, y, ".")
	var rows := [3, 5, h - 6, h - 4]
	for r in 4:
		var used := []
		for c in 5:
			var pool: Array = (STOCK[r][c] as Array).filter(func(k): return not k in used)
			if pool.is_empty(): pool = STOCK[r][c]
			var kind := str(pool[w.rng.randi() % pool.size()])
			if kind == "Scroll": # 6.5.0 a spell scroll: buying it teaches the spell
				var sp: String = Magic.ORDER[w.rng.randi() % Magic.ORDER.size()]
				while sp in used: sp = Magic.ORDER[w.rng.randi() % Magic.ORDER.size()]
				used.append(sp)
				w.items.append({"k": "MK", "x": 4 + c * 2 + 0.5, "y": rows[r] + 0.5, "ro": r, "ik": "Scroll", "ti": 2 + int(Magic.SPELLS[sp][2]), "sp": sp,
					"nm": Magic.name_of(sp) + " Scroll", "pr": Magic.scroll_price(w, sp), "by": []})
				continue
			used.append(kind)
			var ti: int = Items.pick(Items.odds("prize", w.floor_num), w.rng.randf())
			var it: Dictionary = w.make_item(Items.slot_of(kind), ti, "Warrior", kind)
			w.items.append({"k": "MK", "x": 4 + c * 2 + 0.5, "y": rows[r] + 0.5, "ro": r, "ik": kind, "ti": ti, "nm": str(it["name"]),
				"pr": price(w, it, ti), "by": [], "it": it, "sc": snappedf(w.item_score(it), 0.01)})

static func price(w, it: Dictionary, ti: int) -> int:
	var base: float = (60.0 + w.floor_num * 15.0) * float(PRICE_T[clampi(ti, 0, PRICE_T.size() - 1)])
	if it.has("set"): base *= 1.25
	base *= 1.0 + w.rng.randf_range(-SPREAD, SPREAD)
	return maxi(5, int(round(base / 5.0)) * 5)

static func near(w, p: Dictionary) -> Dictionary:
	var best := {}; var bd := REACH
	for it in w.items:
		if it["k"] != "MK": continue
		var d := Vector2(it["x"] - p["x"], it["y"] - p["y"]).length()
		if d < bd: bd = d; best = it
	return best

static func owns(ped: Dictionary, pid: String) -> bool:
	return pid in (ped.get("by", []) as Array)

## Door key next to a pedestal: buys this hero's copy
static func use(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	var ped := near(w, p)
	if ped.is_empty(): return false
	if owns(ped, pid):
		w.log_line = "You already bought this one"; return true
	var cost := int(ped["pr"])
	if ped.has("sp") and Magic.knows(p, str(ped["sp"])):
		w.log_line = "You already know %s" % Magic.name_of(str(ped["sp"])); return true
	if int(p["gold"]) < cost:
		w._spawn_float(p["x"], p["y"] - 0.6, "NEED %dG" % cost, "err")
		w.log_line = "Not enough gold, %dG needed" % cost
		return true
	if ped.has("sp"): # a scroll is read at once
		p["gold"] = int(p["gold"]) - cost
		(ped["by"] as Array).append(pid)
		Magic.learn(w, p, str(ped["sp"]))
		w.stat_add(p, "market", 1)
		return true
	var item: Dictionary = (ped["it"] as Dictionary).duplicate(true)
	if str(w.gear_plan(p, item)[1]) in ["", "sell"]: # never bought only to be sold at once by a full bag
		w._spawn_float(p["x"], p["y"] - 0.6, "BAG FULL", "err")
		w.log_line = "Your bag is full"
		return true
	p["gold"] = int(p["gold"]) - cost
	(ped["by"] as Array).append(pid)
	w._give_gear(p, item, int(ped["ti"]))
	w.stat_add(p, "market", 1)
	w._spawn_float(p["x"], p["y"] - 0.8, "BOUGHT", "gold")
	w.log_line = "%s bought %s" % [p["name"], ped["nm"]]
	return true
