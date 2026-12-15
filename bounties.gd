extends RefCounted
# Bounties: from floor 5, about one normal floor in three posts a contract for the party. Doing it pays a
# Bounty Cache to every living hero (a vault grade gear roll and gold); failing it costs nothing.
#   wanted   a marked elite somewhere on the floor: slay it
#   elites   slay N elites on this floor
#   swift    take the stairs within T seconds
#   sober    take the stairs without drinking a potion
#   chests   open every chest of the floor
# The contract lives in World.bounty = {k, need, have, t0, lim, done, fail, id}.

const KINDS := ["wanted", "elites", "swift", "sober", "chests"]
const NAME := {"wanted": "WANTED", "elites": "ELITE HUNT", "swift": "SWIFT DESCENT", "sober": "SOBER RUN", "chests": "TREASURE HUNT"}
const COL := Color(1.0, 0.75, 0.35)
const FROM := 5
const CHANCE := 0.33

static func active(w) -> bool:
	return w.bounty is Dictionary and not w.bounty.is_empty() and not w.bounty.get("done", false) and not w.bounty.get("fail", false)

static func kind(w) -> String:
	return str(w.bounty.get("k", "")) if w.bounty is Dictionary else ""

## A contract for this floor, from its seed (after the monsters and chests are placed)
static func place(w) -> void:
	w.bounty = {}
	if w.is_safe or w.floor_num < FROM or w.is_boss_floor(w.floor_num) or w.is_void(w.floor_num): return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 3301 + w.floor_num * 15485863
	if lr.randf() >= CHANCE: return
	var pool := KINDS.duplicate()
	var chests := 0
	for it in w.items:
		if it["k"] == "C" and not it.get("mim", false) and not it.get("sec", false): chests += 1
	if chests < 2: pool.erase("chests")
	var k: String = pool[lr.randi() % pool.size()]
	var b := {"k": k, "need": 1, "have": 0, "t0": w.time_s, "lim": 0.0, "done": false, "fail": false}
	match k:
		"wanted":
			var best := -1; var bd := -1.0
			for i in w.enemies.size():
				var e: Dictionary = w.enemies[i]
				if e["k"] == "B" or e.get("minion", false) or e["k"] == "Q": continue
				var d := Vector2(e["x"], e["y"]).distance_to(Vector2(w.spawn_pt))
				if d > bd: bd = d; best = i
			if best < 0: return
			var e: Dictionary = w.enemies[best]
			if str(e.get("affix", "")) == "":
				e["affix"] = w.AFFIXES[lr.randi() % w.AFFIXES.size()]
			e["max_hp"] = int(int(e["max_hp"]) * 2.5); e["hp"] = e["max_hp"]
			e["atk"] = int(round(int(e["atk"]) * 1.3))
			e["name"] = "Wanted " + str(e["name"]); e["wanted"] = true
			b["id"] = int(e["id"])
		"elites":
			var have := 0
			for e in w.enemies:
				if str(e.get("affix", "")) != "" and not e.get("minion", false): have += 1
			if have < 2: # make sure there are enough
				for e in w.enemies:
					if have >= 3: break
					if e["k"] != "B" and str(e.get("affix", "")) == "" and not e.get("minion", false):
						e["affix"] = w.AFFIXES[lr.randi() % w.AFFIXES.size()]; e["name"] = str(e["affix"]) + " " + str(e["name"])
						e["max_hp"] = int(int(e["max_hp"]) * 1.8); e["hp"] = e["max_hp"]; have += 1
			b["need"] = clampi(int(have * 0.6), 2, 6)
		"swift":
			b["lim"] = float(60 + int(w.need_kills * 1.6) + int(w.w * w.h / 120))
		"chests":
			b["need"] = chests
	w.bounty = b

## A monster died
static func on_kill(w, e: Dictionary) -> void:
	if not active(w) or int(e.get("hp", 1)) > 0: return
	match kind(w):
		"wanted":
			if e.get("wanted", false): _win(w)
		"elites":
			if str(e.get("affix", "")) != "" and not e.get("minion", false):
				w.bounty["have"] = int(w.bounty["have"]) + 1
				if int(w.bounty["have"]) >= int(w.bounty["need"]): _win(w)

static func on_potion(w) -> void:
	if active(w) and kind(w) == "sober": _lose(w, "a potion was drunk")

static func on_chest(w, it: Dictionary) -> void:
	if not active(w) or kind(w) != "chests" or it.get("sec", false): return
	w.bounty["have"] = int(w.bounty["have"]) + 1
	if int(w.bounty["have"]) >= int(w.bounty["need"]): _win(w)

static func tick(w) -> void:
	if active(w) and kind(w) == "swift" and left(w) <= 0.0: _lose(w, "too slow")

static func left(w) -> float:
	return float(w.bounty.get("lim", 0.0)) - (w.time_s - float(w.bounty.get("t0", 0.0)))

## The party takes the stairs: the stairs contracts pay here
static func on_stairs(w) -> void:
	if not active(w): return
	if kind(w) in ["swift", "sober"]: _win(w)

static func _lose(w, why: String) -> void:
	w.bounty["fail"] = true
	w.log_line = "Bounty failed: %s" % why
	for q in w.players.values():
		if q["alive"]: w._spawn_float(q["x"], q["y"] - 1.0, "BOUNTY FAILED", "err")

## Every living hero gets a Bounty Cache
static func _win(w) -> void:
	w.bounty["done"] = true
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]
		if not p["alive"]: continue
		w._drop_at = Vector2(p["x"], p["y"])
		w._roll_gear_drop(p, "vault")
		w._drop_at = Vector2.INF
		var g := int((40 + w.floor_num * 12) * w.Curses.gold_mult(w))
		w.Loot.drop(w, pid, Vector2(p["x"], p["y"]), {"k": "$", "v": g})
		w.stat_add(p, "bounties", 1)
		w._spawn_float(p["x"], p["y"] - 1.0, "BOUNTY DONE!", "crit")
	w.log_line = "Bounty done: %s. Every hero got a Bounty Cache" % NAME[kind(w)]

## The line under the floor title
static func text(w) -> String:
	if not w.bounty is Dictionary or w.bounty.is_empty(): return ""
	var k := kind(w)
	if w.bounty.get("done", false): return "%s  done, cache paid" % NAME[k]
	if w.bounty.get("fail", false): return "%s  failed" % NAME[k]
	match k:
		"wanted": return "WANTED  slay the marked elite"
		"elites": return "ELITE HUNT  %d of %d elites" % [int(w.bounty["have"]), int(w.bounty["need"])]
		"swift": return "SWIFT DESCENT  stairs in %d s" % maxi(0, int(ceil(left(w))))
		"sober": return "SOBER RUN  reach the stairs with no potion"
		"chests": return "TREASURE HUNT  %d of %d chests" % [int(w.bounty["have"]), int(w.bounty["need"])]
	return ""
