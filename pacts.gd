extends RefCounted
# Altars of Pact: a dark altar some floors hide. Stand next to it and press the door key to take
# its pact for the whole party: the floor gets harder, and pays for it. Nothing happens by walking
# over it, so nobody takes a pact by accident. One pact per floor; it ends on the stairs.
# Items on the floor are {"k": "A", "pk": kind}; the pact taken lives in World.pact = {"k", "by"}.

const KINDS := ["blood", "flesh", "swarm", "glass", "greed"]
const NAME := {"blood": "Pact of Blood", "flesh": "Pact of Flesh", "swarm": "Pact of the Swarm", "glass": "Pact of Glass", "greed": "Pact of Greed"}
const COST := {"blood": "monsters hit 60% harder", "flesh": "monsters have 80% more life", "swarm": "a pack of elites rises at the altar",
	"glass": "you take 50% more damage", "greed": "potions do not work"}
const GAIN := {"blood": "gear and gems drop twice as often", "flesh": "double XP, +50% gold", "swarm": "every one of them drops a piece of gear",
	"glass": "a Legendary or better piece for every hero on the stairs", "greed": "+150% gold"}
const COL := Color(0.85, 0.15, 0.25)
const FROM := 8
const CHANCE := 0.22
const REACH := 1.4

static func active(w) -> String:
	return str(w.pact.get("k", "")) if w.pact is Dictionary else ""

static func drop_mult(w) -> float:
	return 2.0 if active(w) == "blood" else 1.0

static func gold_mult(w) -> float:
	match active(w):
		"flesh": return 1.5
		"greed": return 2.5
	return 1.0

static func xp_mult(w) -> float:
	return 2.0 if active(w) == "flesh" else 1.0

static func hurt_mult(w) -> float:
	return 0.5 if active(w) == "glass" else 0.0

static func no_potions(w) -> bool:
	return active(w) == "greed"

## One altar on some floors, from the floor's own seed
static func place(w, rooms: Array) -> void:
	if w.floor_num < FROM or w.is_safe_floor(w.floor_num) or w.mode == "DAILY" or rooms.size() < 3: return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 6007 + w.floor_num * 991
	if lr.randf() >= CHANCE: return
	var k: String = KINDS[lr.randi() % KINDS.size()]
	for _try in 40:
		var r: Rect2i = rooms[lr.randi_range(1, rooms.size() - 1)]
		var c := Vector2i(lr.randi_range(r.position.x + 1, r.end.x - 2), lr.randi_range(r.position.y + 1, r.end.y - 2))
		if w._tile(c.x, c.y) != "." or (Vector2(c) + Vector2(0.5, 0.5)).distance_to(w.stairs) < 2.0 or Vector2(c).distance_to(Vector2(w.spawn_pt)) < 6.0: continue
		var busy := false
		for it in w.items:
			if int(it["x"]) == c.x and int(it["y"]) == c.y: busy = true; break
		if busy: continue
		w.items.append({"k": "A", "pk": k, "x": c.x + 0.5, "y": c.y + 0.5})
		return

## The altar next to a hero, or {}
static func near(w, p: Dictionary) -> Dictionary:
	for it in w.items:
		if it["k"] == "A" and Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < REACH: return it
	return {}

## Door key next to an altar: take the pact. True when the key was used for it.
static func use(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	var it := near(w, p)
	if it.is_empty(): return false
	if active(w) != "":
		w._spawn_float(p["x"], p["y"] - 0.6, "ONE PACT PER FLOOR", "err"); return true
	var k := str(it.get("pk", "blood"))
	if not k in KINDS: k = "blood"
	w.items.erase(it)
	w.pact = {"k": k, "by": str(p["name"])}
	match k:
		"blood":
			for e in w.enemies: e["atk"] = int(round(int(e["atk"]) * 1.6))
		"flesh":
			for e in w.enemies:
				e["max_hp"] = int(int(e["max_hp"]) * 1.8); e["hp"] = int(int(e["hp"]) * 1.8)
		"swarm":
			var n := 3 + mini(5, int(w.floor_num / 40))
			for _i in n:
				var spot: Vector2i = w._find_free_near(Vector2i(int(it["x"]), int(it["y"])), 2)
				var before: int = w.enemies.size()
				w._spawn_enemy(spot, false)
				if w.enemies.size() > before:
					var e: Dictionary = w.enemies[-1]
					if str(e.get("affix", "")) == "":
						e["affix"] = w.AFFIXES[w.rng.randi() % w.AFFIXES.size()]
						e["name"] = str(e["affix"]) + " " + str(e["name"])
						e["max_hp"] = int(int(e["max_hp"]) * 1.8); e["hp"] = e["max_hp"]; e["atk"] = int(round(int(e["atk"]) * 1.35))
					e["pk_drop"] = true; e["state"] = "CHASE"; e["hunt"] = pid; e["hunt_t"] = 20.0
					e["minion"] = true # they do not raise the kill quota
	w.stat_add(p, "pacts", 1)
	for q in w.players.values():
		w._spawn_float(q["x"], q["y"] - 1.0, NAME[k].to_upper(), "err")
	w.log_line = "%s sealed the %s" % [p["name"], NAME[k]]
	return true

## A monster of the Swarm died: its piece of gear
static func on_kill(w, p: Dictionary, e: Dictionary) -> void:
	if e.get("pk_drop", false): w._roll_gear_drop(p, "elite")

## Taking the stairs: the Pact of Glass pays, then every pact ends
static func on_stairs(w) -> void:
	if active(w) == "glass":
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]
			if not p["alive"]: continue
			var r := 4 + int(w.rng.randf() < 0.25) + int(w.rng.randf() < 0.05)
			var it: Dictionary = w.make_item(w._pick_slot(), mini(r, 6), str(p["cls"]))
			var mine: Dictionary = w.Sets.counts(p, w.Items.SLOTS)
			if not mine.is_empty() and w.rng.randf() < 0.5: # often a piece of a set the hero already wears
				it["set"] = mine.keys()[w.rng.randi() % mine.size()]; w.title_item(it)
			w._give_gear(p, it, mini(r, 6))
			w._spawn_float(p["x"], p["y"] - 1.0, "GLASS PACT PAID!", "crit")
	w.pact = {}
