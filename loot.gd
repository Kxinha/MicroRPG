extends RefCounted
# Loot on the floor and the pet that fetches it.
# 5.15.0: nobody starts with a pet. A Bat Familiar waits on a perch in every sanctuary from floor 10 and
# costs a fortune (PET_BASE + PET_SQ x floor squared). It belongs to the hero that bought it for the run.
# Gear and gems no longer jump into the bag: they fall where the enemy died, and only the hero they
# belong to ("o") sees them and picks them up by walking over them. Every hero has its own drops,
# so a party never fights for loot. A little bat follows each hero and flies (over walls) to fetch
# the hero's loot nearby. Pieces of Legendary and better left behind are brought along by the pet
# when the party takes the stairs; the rest stays on the floor that is left.
# Monster gold also belongs to one hero. Map gold, potions and chests stay shared.

const Gems := preload("res://gems.gd")
const Items := preload("res://items.gd")
const PICK_R := 0.6   ## a hero takes its loot this close
const PET_R := 9.0    ## the pet looks for loot this far from its hero
const PET_SPD := 7.5
const PET_RESCUE := 4 ## rarity index the pet always saves when the floor ends (Legendary)
const PET_FROM := 10
const PET_BASE := 6000
const PET_SQ := 30
const PET_COL := Color(0.75, 0.85, 1.0)

static func has_pet(p: Dictionary) -> bool:
	return bool(p.get("pet", false))

static func pet_cost(w) -> int:
	return PET_BASE + PET_SQ * w.floor_num * w.floor_num

## The perch in a sanctuary, while some hero has no pet yet
static func place_perch(w) -> void:
	if not w.is_safe or w.floor_num < PET_FROM: return
	if w.players.values().all(func(q): return has_pet(q)): return
	var cx: int = w.sanct_cx() + 6; var cy := int(w.h / 2) # the other side of the shop from the Gambler
	for d in 5:
		for c in [Vector2i(cx + d, cy), Vector2i(cx, cy + d), Vector2i(cx, cy - d)]:
			if w._tile(c.x, c.y) == "." and Vector2(c.x + 0.5, c.y + 0.5).distance_to(w.stairs) > 1.5:
				w.items.append({"k": "PT", "x": c.x + 0.5, "y": c.y + 0.5}); return

static func near_perch(w, p: Dictionary) -> Dictionary:
	for it in w.items:
		if it["k"] == "PT" and Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < 1.4: return it
	return {}

## Door key at the perch: the hero buys the bat
static func buy_pet(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	if near_perch(w, p).is_empty(): return false
	if has_pet(p): return true
	var c := pet_cost(w)
	if int(p["gold"]) < c:
		w._spawn_float(p["x"], p["y"] - 0.6, "NEED %dG" % c, "err")
		w.log_line = "Not enough gold, %dG needed" % c
		return true
	p["gold"] = int(p["gold"]) - c
	p["pet"] = true
	if w.players.values().all(func(q): return has_pet(q)): w.items.erase(near_perch(w, p)) # nobody left to sell it to
	w.stat_add(p, "pets", 1)
	w.log_line = "The Bat Familiar follows %s now" % p["name"]
	return true

## A new drop on the floor for hero pid. kind "G" is a piece of gear (it), "M" a gem (g).
## 5.25.0: monster gold of a hero that falls on a tile where that hero already has a pile joins the
## pile. The same gold, still the hero's, still taken by walking over it; but the Horde with the Splitter
## used to bury a floor under 8000 piles (one per hero per kill), each one checked by every hero every
## tick and sent to every friend 20 times a second.
static func drop(w, pid: String, pos: Vector2, d: Dictionary) -> void:
	var key := ""
	if str(d.get("k", "")) == "$":
		key = "%s|%d|%d" % [pid, int(floor(pos.x)), int(floor(pos.y))]
		var pile = w._gold_at.get(key)
		if pile != null and w.items.find(pile) >= 0: # still on the floor (not taken, not in the pet's claws)
			pile["v"] = int(pile["v"]) + int(d["v"])
			return
	var ang: float = w.rng.randf() * TAU
	var at: Vector2 = pos + Vector2.from_angle(ang) * w.rng.randf_range(0.2, 0.7)
	if not w._can_stand(at.x, at.y): at = pos
	d["x"] = at.x; d["y"] = at.y; d["o"] = pid; d["t0"] = snappedf(w.time_s, 0.1)
	w.items.append(d)
	if key != "": w._gold_at[key] = d

static func gear(w, pid: String, pos: Vector2, item: Dictionary, r_idx: int) -> void:
	var d := {"k": "G", "ik": Items.kind_of(item), "ti": r_idx, "nm": str(item["name"]), "it": item, "sc": snappedf(w.item_score(item), 0.01)} # sc: the guest's arrow over better loot
	if item.has("set"): d["st"] = 1 # a set piece: a green beam
	drop(w, pid, pos, d)

static func gem(w, pid: String, pos: Vector2, c: String) -> void:
	drop(w, pid, pos, {"k": "M", "g": c})

## Called for each hero in the pickup loop. True when the item was taken.
static func take(w, p: Dictionary, pid: String, it: Dictionary) -> bool:
	if str(it.get("o", "")) != pid: return false
	return give(w, p, it, true)

## False when a full bag had no room for a piece of gear (5.22.0): it was not taken, and the caller
## keeps it (from_floor false makes the piece fall at the hero's feet instead)
static func give(w, p: Dictionary, it: Dictionary, from_floor := true) -> bool:
	if it["k"] == "$":
		var value := int(it["v"])
		p["gold"] += value
		w._spawn_float(p["x"], p["y"], "+%dG" % value, "gold")
	elif it["k"] == "M":
		var c := str(it["g"])
		if not p.get("gems") is Dictionary: p["gems"] = {}
		p["gems"][c] = int(p["gems"].get(c, 0)) + 1
		w._spawn_float(p["x"], p["y"] - 0.5, "GEM %s" % Gems.name_of(c), "crit")
		w.log_line = "%s found a %s (%s)" % [p["name"], Gems.name_of(c), Gems.text(c)]
		w.stat_add(p, "gems", 1)
	elif it["k"] == "G":
		return w._give_gear(p, it["it"], int(it.get("ti", 0)), from_floor)
	elif it["k"] == "VE": # an Essence of a Void lord, for the Void forge
		var li := int(it.get("e", 0))
		if not p.get("ve") is Dictionary: p["ve"] = {}
		p["ve"][str(li)] = int(p["ve"].get(str(li), 0)) + 1
		w._spawn_float(p["x"], p["y"] - 0.5, "+1 %s" % w.VoidR.LORDS[li]["ess"].to_upper(), "crit")
		w.stat_add(p, "essence", 1)
	return true

## A piece the bag had no room for falls back at the hero's feet, still the hero's
static func put_back(w, pid: String, p: Dictionary, it: Dictionary) -> void:
	var d := it.duplicate()
	d["x"] = float(p["x"]); d["y"] = float(p["y"]); d["o"] = pid; d["t0"] = snappedf(w.time_s, 0.1)
	w.items.append(d)

# ---------- 6.2.0 Gifts: gear and gold put on the floor for a friend ----------
# A gift belongs to nobody ("gf" is who left it): every hero sees it and the first one to walk over
# it takes it. The one who left it can take it back after GIFT_BACK seconds. A gift still on the floor
# when the party takes the stairs goes back to whoever left it.
const GIFT_BACK := 3.0
const GIFT_COL := Color(0.55, 0.95, 0.75)

static func _gift_spot(w, p: Dictionary) -> Vector2:
	var at := Vector2(p["x"], p["y"]) + Vector2(p["fx"], p["fy"]).normalized() * 0.7
	return at if w._can_stand(at.x, at.y) else Vector2(p["x"], p["y"])

## A piece of the bag on the floor. Locked pieces stay in the bag.
static func gift_gear(w, pid: String, idx: int) -> bool:
	if not w.players.has(pid): return false
	var p: Dictionary = w.players[pid]
	if idx < 0 or idx >= p["inv"].size(): return false
	var item: Dictionary = p["inv"][idx]
	if item.get("lk", false):
		w.log_line = "%s is locked, unlock it to drop it" % item["name"]; return false
	p["inv"].remove_at(idx)
	var at := _gift_spot(w, p)
	var d := {"k": "G", "ik": Items.kind_of(item), "ti": maxi(0, w.RARITIES.find(str(item["r"]))), "nm": str(item["name"]), "it": item,
		"sc": snappedf(w.item_score(item), 0.01), "gf": pid, "gn": str(p["name"]), "x": at.x, "y": at.y, "t0": snappedf(w.time_s, 0.1)}
	if item.has("set"): d["st"] = 1
	w.items.append(d)
	w._spawn_float(p["x"], p["y"] - 0.6, "DROPPED", "gold")
	return true

## An amount of gold on the floor, any amount up to what the hero has
static func gift_gold(w, pid: String, amount: int) -> int:
	if not w.players.has(pid): return 0
	var p: Dictionary = w.players[pid]
	amount = mini(amount, int(p["gold"]))
	if amount <= 0: return 0
	p["gold"] = int(p["gold"]) - amount
	var at := _gift_spot(w, p)
	w.items.append({"k": "$", "v": amount, "gf": pid, "gn": str(p["name"]), "x": at.x, "y": at.y, "t0": snappedf(w.time_s, 0.1)})
	w._spawn_float(p["x"], p["y"] - 0.6, "-%dG" % amount, "gold")
	return amount

## The pickup loop. True when taken.
static func take_gift(w, p: Dictionary, pid: String, it: Dictionary) -> bool:
	var back := str(it["gf"]) == pid
	if back and w.time_s - float(it.get("t0", 0.0)) < GIFT_BACK and w.time_s >= float(it.get("t0", 0.0)): return false
	if not give(w, p, it, true): return false
	if not back:
		w.log_line = "%s took the gift of %s" % [p["name"], it.get("gn", "a friend")]
		w._spawn_float(p["x"], p["y"] - 0.9, "GIFT", "ok")
		w.stat_add(p, "gifts", 1)
	return true

## The guest can draw a gear drop from its icon and name.
static func net_copy(it: Dictionary) -> Dictionary:
	if it["k"] != "G": return it
	var o := it.duplicate()
	o.erase("it")
	return o

# ---------- The pet ----------
static func tick_pets(w, dt: float) -> void:
	if w.Curses.pets_away(w): return # Betrayal: the pet left until the curses lift
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]
		if not has_pet(p):
			w.pets.erase(pid); continue
		var pet: Dictionary = w.pets.get(pid, {})
		if pet.is_empty():
			pet = {"x": float(p["x"]) - 0.7, "y": float(p["y"]) - 0.7, "c": {}, "t": -1.0}
			w.pets[pid] = pet
		var home: Vector2 = Vector2(p["x"], p["y"]) + Vector2(-0.75, -0.85) + Vector2(cos(w.time_s * 1.7), sin(w.time_s * 2.3)) * 0.18
		var at := Vector2(pet["x"], pet["y"])
		var goal := home
		var carry: Dictionary = pet["c"]
		if not carry.is_empty():
			if at.distance_to(Vector2(p["x"], p["y"])) < 0.7:
				if give(w, p, carry): w.stat_add(p, "pet", 1)
				else: put_back(w, pid, p, carry) # the bag filled up on the way
				pet["c"] = {}
			goal = Vector2(p["x"], p["y"])
		elif p["alive"]:
			var best := -1; var bd := PET_R
			for i in w.items.size():
				var it: Dictionary = w.items[i]
				if str(it.get("o", "")) != pid: continue
				if w.time_s - float(it.get("t0", 0.0)) < 1.2 and w.time_s >= float(it.get("t0", 0.0)): continue # let the hero see it fall first
				if it["k"] == "G" and it.has("it") and not w.can_take_gear(p, it["it"]): continue # no room: it stays, like for the hero
				var dd := Vector2(it["x"], it["y"]).distance_to(Vector2(p["x"], p["y"]))
				if dd < bd: bd = dd; best = i
			if best >= 0:
				var it: Dictionary = w.items[best]
				goal = Vector2(it["x"], it["y"])
				if at.distance_to(goal) < 0.35:
					pet["c"] = it
					w.items.remove_at(best)
		var step := PET_SPD * dt * (1.6 if not carry.is_empty() else 1.0)
		var to := goal - at
		if to.length() > 12.0: at = goal # a new floor or a portal: it catches up at once
		elif to.length() > step: at += to.normalized() * step
		else: at = goal
		pet["x"] = snappedf(at.x, 0.01); pet["y"] = snappedf(at.y, 0.01)
	for pid in w.pets.keys():
		if not w.players.has(pid): w.pets.erase(pid)

## The stairs: the pet saves the best pieces left on the floor, and what it carried. What a full bag
## has no room for comes along and falls at the hero's feet on the next floor (land_carried)
static func floor_ends(w) -> void:
	w.carried = []
	for it in w.items:
		if it.has("gf"): # a gift nobody took goes back to whoever left it
			var gp := str(it["gf"])
			if w.players.has(gp) and not give(w, w.players[gp], it) and it["k"] == "G":
				var back: Dictionary = it.duplicate(); back.erase("gf"); back["o"] = gp; w.carried.append(back)
			continue
		if not it["k"] in ["G", "M", "VE"]: continue
		var pid := str(it.get("o", ""))
		if not w.players.has(pid): continue
		if it["k"] in ["M", "VE"] or (int(it.get("ti", 0)) >= PET_RESCUE and has_pet(w.players[pid])):
			if not give(w, w.players[pid], it) and it["k"] == "G": w.carried.append(it)
	for pid in w.pets.keys():
		var pet: Dictionary = w.pets[pid]
		if not pet["c"].is_empty() and w.players.has(pid):
			if not give(w, w.players[pid], pet["c"]) and pet["c"]["k"] == "G": w.carried.append(pet["c"])
		pet["c"] = {}

static func land_carried(w) -> void:
	for it in w.carried:
		var pid := str(it.get("o", ""))
		if w.players.has(pid): put_back(w, pid, w.players[pid], it)
	w.carried = []
