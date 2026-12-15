extends RefCounted
# Loot on the floor and the pet that fetches it.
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

## A new drop on the floor for hero pid. kind "G" is a piece of gear (it), "M" a gem (g).
static func drop(w, pid: String, pos: Vector2, d: Dictionary) -> void:
	var ang: float = w.rng.randf() * TAU
	var at: Vector2 = pos + Vector2.from_angle(ang) * w.rng.randf_range(0.2, 0.7)
	if not w._can_stand(at.x, at.y): at = pos
	d["x"] = at.x; d["y"] = at.y; d["o"] = pid; d["t0"] = snappedf(w.time_s, 0.1)
	w.items.append(d)

static func gear(w, pid: String, pos: Vector2, item: Dictionary, r_idx: int) -> void:
	var d := {"k": "G", "ik": Items.kind_of(item), "ti": r_idx, "nm": str(item["name"]), "it": item}
	if item.has("set"): d["st"] = 1 # a set piece: a green beam
	drop(w, pid, pos, d)

static func gem(w, pid: String, pos: Vector2, c: String) -> void:
	drop(w, pid, pos, {"k": "M", "g": c})

## Called for each hero in the pickup loop. True when the item was taken.
static func take(w, p: Dictionary, pid: String, it: Dictionary) -> bool:
	if str(it.get("o", "")) != pid: return false
	give(w, p, it)
	return true

static func give(w, p: Dictionary, it: Dictionary) -> void:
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
		w._give_gear(p, it["it"], int(it.get("ti", 0)))
	elif it["k"] == "VE": # an Essence of a Void lord, for the Void forge
		var li := int(it.get("e", 0))
		if not p.get("ve") is Dictionary: p["ve"] = {}
		p["ve"][str(li)] = int(p["ve"].get(str(li), 0)) + 1
		w._spawn_float(p["x"], p["y"] - 0.5, "+1 %s" % w.VoidR.LORDS[li]["ess"].to_upper(), "crit")
		w.stat_add(p, "essence", 1)

## The guest can draw a gear drop from its icon and name.
static func net_copy(it: Dictionary) -> Dictionary:
	if it["k"] != "G": return it
	var o := it.duplicate()
	o.erase("it")
	return o

# ---------- The pet ----------
static func tick_pets(w, dt: float) -> void:
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]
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
				give(w, p, carry)
				pet["c"] = {}
				w.stat_add(p, "pet", 1)
				w._spawn_float(p["x"], p["y"] - 1.0, "PET BROUGHT IT", "ok")
			goal = Vector2(p["x"], p["y"])
		elif p["alive"]:
			var best := -1; var bd := PET_R
			for i in w.items.size():
				var it: Dictionary = w.items[i]
				if str(it.get("o", "")) != pid: continue
				if w.time_s - float(it.get("t0", 0.0)) < 1.2 and w.time_s >= float(it.get("t0", 0.0)): continue # let the hero see it fall first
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

## The stairs: the pet saves the best pieces left on the floor, and what it carried
static func floor_ends(w) -> void:
	for it in w.items:
		if not it["k"] in ["G", "M", "VE"]: continue
		var pid := str(it.get("o", ""))
		if not w.players.has(pid): continue
		if it["k"] in ["M", "VE"] or int(it.get("ti", 0)) >= PET_RESCUE:
			give(w, w.players[pid], it)
	for pid in w.pets.keys():
		var pet: Dictionary = w.pets[pid]
		if not pet["c"].is_empty() and w.players.has(pid): give(w, w.players[pid], pet["c"])
		pet["c"] = {}
