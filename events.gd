extends RefCounted
# Rare events of a floor, lighter than the mutators and much rarer. They come from the seed of the
# floor, so every hero of a party (and everyone in the Daily) meets the same one.
#  rain      Gold Rain: coins fall around the heroes for 45 s
#  moon      Blood Moon: monsters are stronger, drops and gems twice as likely, gold +50%
#  horde     The Horde: three waves hunt the party, a chest for each hero after the last one
#  merchant  Ghost Merchant: sells each hero one rare piece of its class, door key to buy

const FROM := 6
const CHANCE := 0.08
const Items := preload("res://items.gd")
const KINDS := ["rain", "moon", "horde", "merchant"]
const NAME := {"rain": "GOLD RAIN", "moon": "BLOOD MOON", "horde": "THE HORDE", "merchant": "GHOST MERCHANT"}
const INFO := {"rain": "gold falls from the ceiling for 45 s", "moon": "foes stronger, double loot",
	"horde": "three waves are coming", "merchant": "a rare piece for sale, find him"}
const RAIN_T := 45.0
const HORDE_WAVES := 3
const HORDE_FIRST := 15.0
const HORDE_GAP := 25.0

static func roll(w) -> void:
	w.event = {}
	if w.floor_num < FROM or w.is_boss_floor(w.floor_num) or w.is_hell(w.floor_num): return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 7177 + w.floor_num * 131
	if lr.randf() >= CHANCE: return
	var k: String = KINDS[lr.randi() % KINDS.size()]
	w.event = {"k": k, "t": 0.0}
	match k:
		"moon":
			for e in w.enemies:
				e["max_hp"] = int(e["max_hp"] * 1.35); e["hp"] = e["max_hp"]; e["atk"] = int(round(e["atk"] * 1.3))
		"horde":
			w.event["wave"] = 0; w.event["next"] = HORDE_FIRST; w.event["left"] = 0
		"merchant":
			var spot := _far_spot(w, lr, 8.0)
			if spot.x < 0: w.event = {}; return
			w.items.append({"k": "P", "x": spot.x + 0.5, "y": spot.y + 0.5})
			w.event["x"] = spot.x + 0.5; w.event["y"] = spot.y + 0.5
			w.event["offers"] = {}
	w.log_line = "EVENT %s: %s" % [NAME[k], INFO[k]]

## A floor tile at least dist steps from where the heroes start
static func _far_spot(w, lr: RandomNumberGenerator, dist: float) -> Vector2i:
	for _i in 300:
		var x := lr.randi_range(1, w.w - 2); var y := lr.randi_range(1, w.h - 2)
		if w._tile(x, y) == "." and Vector2(x, y).distance_to(Vector2(w.spawn_pt)) >= dist and Vector2(x, y).distance_to(w.stairs) > 2.0:
			return Vector2i(x, y)
	return Vector2i(-1, -1)

static func tick(w, dt: float) -> void:
	if w.event.is_empty(): return
	var ev: Dictionary = w.event
	ev["t"] = float(ev["t"]) + dt
	match str(ev["k"]):
		"rain":
			if float(ev["t"]) > RAIN_T: return
			ev["acc"] = float(ev.get("acc", 0.0)) + dt
			while float(ev["acc"]) >= 0.55:
				ev["acc"] = float(ev["acc"]) - 0.55
				var alive: Array = _alive(w)
				if alive.is_empty(): return
				var p: Dictionary = alive[w.rng.randi() % alive.size()]
				for _try in 8:
					var c: Vector2 = Vector2(p["x"], p["y"]) + Vector2(w.rng.randf_range(-5, 5), w.rng.randf_range(-5, 5))
					if w._tile(int(c.x), int(c.y)) == "." and w.is_tile_visible(int(c.x), int(c.y)):
						w.items.append({"k": "$", "x": int(c.x) + 0.5, "y": int(c.y) + 0.5, "v": 3 + w.floor_num * 2, "rain": true})
						break
		"horde":
			var wave := int(ev["wave"])
			if wave < HORDE_WAVES and float(ev["t"]) >= float(ev["next"]):
				_horde_wave(w, wave + 1)
			elif wave >= HORDE_WAVES and int(ev["left"]) <= 0 and not ev.get("done", false):
				ev["done"] = true
				for pid in w.players.keys():
					var p: Dictionary = w.players[pid]
					if not p["alive"]: continue
					w.items.append({"k": "C", "x": p["x"] + 0.6, "y": p["y"], "v": 20 + w.floor_num * 6, "sec": true})
					w.stat_add(p, "horde", 1)
				w.log_line = "THE HORDE IS BROKEN! A chest for every hero"
		"merchant":
			for pid in w.players.keys():
				var p: Dictionary = w.players[pid]
				if p["alive"] and not ev["offers"].has(pid) and Vector2(p["x"], p["y"]).distance_to(Vector2(ev["x"], ev["y"])) < 4.0:
					ev["offers"][pid] = _offer(w, p)

static func _alive(w) -> Array:
	var out: Array = []
	for pid in w.players.keys():
		if w.players[pid]["alive"]: out.append(w.players[pid])
	return out

static func _horde_wave(w, n: int) -> void:
	var ev: Dictionary = w.event
	ev["wave"] = n; ev["next"] = float(ev["t"]) + HORDE_GAP
	var pool: Array = w._enemy_pool()
	var count: int = 3 + n + 2 * maxi(0, w.players.size() - 1)
	var alive: Array = _alive(w)
	if alive.is_empty(): return
	var lr := RandomNumberGenerator.new(); lr.seed = w.map_seed * 31 + w.floor_num * 17 + n
	for i in count:
		var p: Dictionary = alive[i % alive.size()]
		var at := Vector2(-1, -1)
		for _try in 40:
			var c := Vector2(p["x"], p["y"]) + Vector2.from_angle(lr.randf() * TAU) * lr.randf_range(9.0, 14.0)
			if w._tile(int(c.x), int(c.y)) == "." and not w.is_tile_visible(int(c.x), int(c.y)):
				at = Vector2(int(c.x) + 0.5, int(c.y) + 0.5); break
		if at.x < 0: continue
		w._spawn_minion(str(pool[lr.randi() % pool.size()]), at.x, at.y)
		var e: Dictionary = w.enemies[-1]
		e["hd"] = true
		e["max_hp"] = int(e["max_hp"] * 1.3); e["hp"] = e["max_hp"]
		w._trial_hunt(e)
		ev["left"] = int(ev["left"]) + 1
	w.log_line = "THE HORDE: wave %d of %d is coming!" % [n, HORDE_WAVES]
	for p in alive: w._spawn_float(p["x"], p["y"] - 1.0, "HORDE WAVE %d" % n, "err")

static func on_kill(w, p: Dictionary, e: Dictionary) -> void:
	if e.get("hd", false) and w.event.get("k", "") == "horde":
		w.event["left"] = maxi(0, int(w.event["left"]) - 1)
		p["gold"] += 2 + w.floor_num # the horde pays a bit more

## What the Ghost Merchant keeps for one hero: Epic to Mythic, its class only
static func _offer(w, p: Dictionary) -> Dictionary:
	var r_idx := 3
	var roll: float = w.rng.randf()
	if roll < 0.10: r_idx = 5
	elif roll < 0.45: r_idx = 4
	var item: Dictionary = w.make_item(w._pick_slot(), r_idx, str(p["cls"]))
	var price := int(round(w.sell_value(item) * 5.0 + w.floor_num * 25))
	return {"it": item, "nm": str(item["name"]), "r": str(item["r"]), "ik": Items.kind_of(item), "ti": r_idx, "price": price, "sold": false}

## Door key next to the merchant: buys the hero's offer
static func use(w, pid: String) -> bool:
	var ev: Dictionary = w.event
	if ev.get("k", "") != "merchant" or not w.players.has(pid): return false
	var p: Dictionary = w.players[pid]
	if Vector2(p["x"], p["y"]).distance_to(Vector2(ev["x"], ev["y"])) > 1.8: return false
	var o: Dictionary = ev["offers"].get(pid, {})
	if o.is_empty(): return true
	if o["sold"]: w.log_line = "The Ghost Merchant has nothing more for you"; return true
	if int(p["gold"]) < int(o["price"]):
		w.log_line = "Not enough gold: %s costs %dG" % [o["nm"], o["price"]]
		w._spawn_float(p["x"], p["y"] - 0.6, "NEED %dG" % o["price"], "err")
		return true
	p["gold"] = int(p["gold"]) - int(o["price"])
	o["sold"] = true
	w._give_gear(p, o["it"], int(o["ti"]))
	w.stat_add(p, "ghost", 1)
	w.log_line = "%s bought %s from the Ghost Merchant" % [p["name"], o["nm"]]
	return true

## Guests only need what they draw
static func net_copy(ev: Dictionary) -> Dictionary:
	if not ev.has("offers"): return ev
	var o := ev.duplicate()
	var offers := {}
	for pid in ev["offers"].keys():
		var of: Dictionary = ev["offers"][pid].duplicate()
		of.erase("it")
		offers[pid] = of
	o["offers"] = offers
	return o
