extends RefCounted
# The Gambler (5.11.0): every sanctuary from floor 10 has a golden idol (item "J"). The door key next to
# it pays gold for a random piece of gear, rolled like a goblin's prize (never Common). Every wager of
# the same hero in the same sanctuary costs 60% more. A hero who knows sets often gets an Epic or better
# piece of one of them, so gold can chase a set too. Gold that would rot in the bag gets a use.

const FROM := 10
const REACH := 1.4
const COL := Color(1.0, 0.78, 0.25)
const GROW := 1.6
const KNOWN_SET := 0.35 ## an Epic+ wager takes a set the hero knows this often

static func place(w) -> void:
	if not w.is_safe or w.floor_num < FROM: return
	var cx := int(w.w / 2) - 6; var cy := int(w.h / 2) # between the way in and the shop
	for d in 6:
		for c in [Vector2i(cx - d, cy), Vector2i(cx, cy + d), Vector2i(cx, cy - d)]:
			if w._tile(c.x, c.y) == "." and Vector2(c.x + 0.5, c.y + 0.5).distance_to(w.stairs) > 1.5:
				w.items.append({"k": "J", "x": c.x + 0.5, "y": c.y + 0.5})
				return

static func near(w, p: Dictionary) -> Dictionary:
	for it in w.items:
		if it["k"] == "J" and Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < REACH: return it
	return {}

## How many times this hero wagered in this sanctuary
static func count(w, pid: String) -> int:
	if not w.gambles is Dictionary: return 0
	return int(w.gambles.get(pid, 0))

static func cost(w, pid: String) -> int:
	return int((150 + w.floor_num * 30) * pow(GROW, count(w, pid)))

## Door key next to the idol
static func use(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	var idol := near(w, p)
	if idol.is_empty(): return false
	var c := cost(w, pid)
	if int(p["gold"]) < c:
		w._spawn_float(p["x"], p["y"] - 0.6, "NEED %dG" % c, "err")
		w.log_line = "%s needs %dG to wager" % [p["name"], c]
		return true
	p["gold"] = int(p["gold"]) - c
	if not w.gambles is Dictionary: w.gambles = {}
	w.gambles[pid] = count(w, pid) + 1
	var luck: float = 1.0 + (w.ev(p, "luck") + w.gear_mod(p, "luck")) / 100.0
	var r_idx: int = w.Items.pick(w.Items.odds("prize", w.floor_num, false, false, luck), w.rng.randf())
	var item: Dictionary = w.make_item(w._pick_slot(), r_idx, str(p.get("cls", "Warrior")))
	var kn: Array = w.Sets.known(p)
	if r_idx >= w.Sets.ATTUNE_TIER and not kn.is_empty() and w.floor_num >= w.Sets.FROM and not item.has("set") and w.rng.randf() < KNOWN_SET:
		item["set"] = str(kn[w.rng.randi() % kn.size()])
		w.title_item(item)
	w.stat_add(p, "gamble", 1)
	var at := Vector2(idol["x"], idol["y"] + 1.0)
	w.Loot.gear(w, pid, at, item, r_idx)
	var rn: String = w.RARITIES[r_idx]
	w._spawn_float(idol["x"], idol["y"] - 0.9, ("* %s! *" % rn.to_upper()) if r_idx >= 4 else rn.to_upper(), "crit" if r_idx >= 4 else "gold")
	w.log_line = "%s wagered %dG and won %s %s" % [p["name"], c, rn, item["name"]]
	return true
