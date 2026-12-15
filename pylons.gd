extends RefCounted
# Pylons: glowing stones that some floors hide in a room. The first hero to touch one gives the
# whole living party a strong buff for a short time, so finding it changes how the next fight goes.
#  power    +50% damage
#  fortune  gear and gems drop twice as often, +100% gold
#  aegis    40% less damage taken
#  conduit  lightning strikes up to 3 foes around every hero, again and again
#  arcane   skills and spells cost nothing
# Items on the floor are {"k": "Y", "pk": kind}. Heroes keep p["pyl"] (kind) and p["pyl_t"] (seconds left).

const KINDS := ["power", "fortune", "aegis", "conduit", "arcane"]
const NAME := {"power": "Pylon of Power", "fortune": "Pylon of Fortune", "aegis": "Pylon of the Aegis", "conduit": "Conduit Pylon", "arcane": "Arcane Pylon"}
const INFO := {"power": "+50% damage", "fortune": "double drops, +100% gold", "aegis": "40% less damage taken",
	"conduit": "lightning strikes the foes around you", "arcane": "skills and spells cost nothing"}
const COL := {"power": Color(1.0, 0.35, 0.25), "fortune": Color(1.0, 0.85, 0.25), "aegis": Color(0.45, 0.75, 1.0),
	"conduit": Color(0.7, 0.85, 1.0), "arcane": Color(0.8, 0.45, 1.0)}
const TIME := 30.0
const FROM := 3
const ZAP_EVERY := 0.7
const ZAP_R := 5.0

static func active(p: Dictionary) -> String:
	return str(p.get("pyl", "")) if float(p.get("pyl_t", 0.0)) > 0.0 else ""

static func dmg_bonus(p: Dictionary) -> float:
	return 0.5 if active(p) == "power" else 0.0

static func drop_mult(p: Dictionary) -> float:
	return 2.0 if active(p) == "fortune" else 1.0

static func gold_mult(p: Dictionary) -> float:
	return 2.0 if active(p) == "fortune" else 1.0

static func guard(p: Dictionary) -> float:
	return 0.4 if active(p) == "aegis" else 0.0

static func free_cast(p: Dictionary) -> bool:
	return active(p) == "arcane"

## How many pylons a floor gets, from its own seed so every hero of a party sees the same
static func count(w) -> int:
	if w.floor_num < FROM or w.is_safe_floor(w.floor_num) or w.mode == "DAILY" and w.floor_num < 5: return 0
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 9341 + w.floor_num * 577
	var ch := 0.30 + minf(0.25, w.floor_num / 400.0)
	var n := int(lr.randf() < ch)
	if w.floor_num >= 100 and lr.randf() < 0.35: n += 1
	return n

static func place(w, rooms: Array) -> void:
	var n := count(w)
	if n <= 0 or rooms.size() < 3: return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 7919 + w.floor_num * 313
	for _i in n:
		for _try in 30:
			var r: Rect2i = rooms[lr.randi_range(1, rooms.size() - 1)]
			var c := Vector2i(lr.randi_range(r.position.x + 1, r.end.x - 2), lr.randi_range(r.position.y + 1, r.end.y - 2))
			if w._tile(c.x, c.y) != "." or (Vector2(c) + Vector2(0.5, 0.5)).distance_to(w.stairs) < 1.5 or Vector2(c).distance_to(Vector2(w.spawn_pt)) < 6.0: continue
			var busy := false
			for it in w.items:
				if int(it["x"]) == c.x and int(it["y"]) == c.y: busy = true; break
			if busy: continue
			w.items.append({"k": "Y", "pk": KINDS[lr.randi() % KINDS.size()], "x": c.x + 0.5, "y": c.y + 0.5})
			break

## A hero touched it: every living hero gets the buff
static func activate(w, p: Dictionary, it: Dictionary) -> void:
	var k := str(it.get("pk", "power"))
	if not k in KINDS: k = "power"
	for q in w.players.values():
		if not q["alive"]: continue
		q["pyl"] = k; q["pyl_t"] = TIME
		w._spawn_float(q["x"], q["y"] - 1.0, NAME[k].to_upper() + "!", "gold")
	w.stat_add(p, "pylons", 1)
	w.log_line = "%s woke the %s: %s for %d s" % [p["name"], NAME[k], INFO[k], int(TIME)]

static func tick(w, dt: float) -> void:
	for p in w.players.values():
		if float(p.get("pyl_t", 0.0)) <= 0.0: continue
		p["pyl_t"] = maxf(0.0, float(p["pyl_t"]) - dt)
		if str(p.get("pyl", "")) != "conduit" or not p["alive"]: continue
		p["zap"] = float(p.get("zap", 0.0)) + dt
		if float(p["zap"]) < ZAP_EVERY: continue
		p["zap"] = 0.0
		var left := 3
		var hurt := maxi(1, int(int(p["atk"]) * 0.8 + w.gear_stat(p, "atk") * 0.8))
		for e in w.enemies:
			if left <= 0: break
			if int(e["hp"]) <= 0 or Vector2(e["x"] - p["x"], e["y"] - p["y"]).length() > ZAP_R or not w.has_los(p["x"], p["y"], e["x"], e["y"]): continue
			left -= 1
			var h := hurt if e["k"] != "B" else maxi(1, hurt / 2)
			e["hp"] -= h; e["flash"] = 0.14
			w.slashes.append({"x": e["x"], "y": e["y"], "t": 0.25, "crit": true, "rad": 0.5, "bx": p["x"], "by": p["y"]})
			w._spawn_float(e["x"], e["y"], "-%d" % h, "crit")
