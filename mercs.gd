extends RefCounted
# Mercenaries (5.12.0): every sanctuary from floor 10 has three hiring posts (item "H"). The door key
# next to one hires that fighter for gold. A mercenary walks with its hero like a Summoner minion (a
# totem of kind "skel" with "merc": true, life instead of time), follows it from floor to floor, and
# One per hero; a new hire replaces it. Posts only stand when one hero plays alone (5.14.1), cost a lot
# and the contract ends after floor yy9: a mercenary hired on floor 30 fights through floor 39 and
# leaves when the next sanctuary comes, where a new one can be hired.

const FROM := 10
const REACH := 1.4
const COL := Color(1.0, 0.85, 0.55)
## key: [name, minion kind, life x hero life, damage x hero attack, what it does]
const KINDS := {
	"guard": ["Sellsword Guard", "golem", 1.6, 0.6, "Tank. Draws the attacks of nearby monsters"],
	"archer": ["Hired Archer", "archer", 0.7, 0.85, "Ranged damage from a safe distance"],
	"imp": ["Bound Imp", "demon", 1.0, 1.0, "Fire damage, up close and at range"],
}
const ORDER := ["guard", "archer", "imp"]

static func place(w) -> void:
	if not w.is_safe or w.floor_num < FROM or w.players.size() != 1: return
	var cx: int = w.sanct_cx(); var y := int(w.h) - 4
	for i in ORDER.size():
		var c := Vector2i(cx + (i - 1) * 4, y)
		for d in 3: # the room is open floor, but never on the stairs
			if w._tile(c.x, c.y - d) == "." and Vector2(c.x + 0.5, c.y - d + 0.5).distance_to(w.stairs) > 1.5:
				w.items.append({"k": "H", "mk": ORDER[i], "x": c.x + 0.5, "y": c.y - d + 0.5})
				break

static func near(w, p: Dictionary) -> Dictionary:
	for it in w.items:
		if it["k"] == "H" and Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < REACH: return it
	return {}

## Dear on purpose (5.15.0): about two thirds of what a hero has saved by that floor
static func cost(w) -> int:
	return 3000 + 22 * w.floor_num * w.floor_num

## The last floor a mercenary hired on floor fl fights on: the yy9 floor of its ten
static func until_of(fl: int) -> int:
	return int(fl / 10) * 10 + 9

## Contracts that ran out (past their yy9 floor) end when a floor is made
static func expire(w) -> void:
	for i in range(w.totems.size() - 1, -1, -1):
		var t: Dictionary = w.totems[i]
		if not t.get("merc", false): continue
		if not t.has("until"): t["until"] = until_of(w.floor_num - 1) # hired before 5.14.1
		if w.floor_num > int(t["until"]): w.totems.remove_at(i)

## The mercenary of this hero, or {}
static func of(w, pid: String) -> Dictionary:
	for t in w.totems:
		if t.get("merc", false) and str(t["pid"]) == pid: return t
	return {}

static func _stats(p: Dictionary, k: String) -> Array:
	var d: Array = KINDS[k]
	return [maxi(10, int(float(p["max_hp"]) * float(d[2]))), maxi(2, int(float(p["atk"]) * float(d[3])))]

## Door key next to a post
static func use(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	var post := near(w, p)
	if post.is_empty(): return false
	var k := str(post.get("mk", ""))
	if not KINDS.has(k): return false
	var c := cost(w)
	if int(p["gold"]) < c:
		w._spawn_float(p["x"], p["y"] - 0.6, "NEED %dG" % c, "err")
		w.log_line = "Not enough gold, %dG needed" % c
		return true
	p["gold"] = int(p["gold"]) - c
	var old := of(w, pid)
	if not old.is_empty(): w.totems.erase(old)
	var s := _stats(p, k)
	w.totems.append({"kind": "skel", "mk": str(KINDS[k][1]), "merc": true, "mn": k, "x": post["x"], "y": post["y"] - 1.0,
		"t": 99.0, "life": 99.0, "cd": 0.3, "hit_t": 0.0, "pid": pid, "dmg": s[1], "hp": s[0], "mhp": s[0], "until": until_of(w.floor_num)})
	w.stat_add(p, "mercs", 1)
	w.log_line = "%s hired until floor %d" % [KINDS[k][0], until_of(w.floor_num)]
	return true

## In every sanctuary the mercenaries heal and match their hero's strength again
static func refresh(w) -> void:
	for t in w.totems:
		if not t.get("merc", false) or not w.players.has(t["pid"]): continue
		var k := str(t.get("mn", "guard"))
		if not KINDS.has(k): continue
		var s := _stats(w.players[t["pid"]], k)
		t["mhp"] = s[0]; t["hp"] = s[0]; t["dmg"] = s[1]
