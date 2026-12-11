extends RefCounted
## The creatures of the deep (4.9.0). From floor 61 on new kinds keep appearing all the way to floor 1501,
## each with a trick of its own on top of a normal way to move ("ai", see world.gd).
##   from = first floor, hm and am = life and attack against a normal enemy of that floor,
##   px = size on screen, cry = voice in game_audio.gd, rare = how often it is picked
const DEFS := {
	"a": {"name": "Dread Eye", "from": 61, "hp": 8, "atk": 4, "spd": 1.5, "ai": "kiter", "hm": 0.9, "am": 1.0, "px": 28.0, "cry": "shade", "every": 5.0},
	"c": {"name": "Plague Hulk", "from": 71, "hp": 20, "atk": 4, "spd": 1.2, "ai": "chase", "hm": 1.3, "am": 1.0, "px": 34.0, "cry": "slime", "every": 1.6},
	"d": {"name": "Banshee", "from": 81, "hp": 9, "atk": 4, "spd": 1.9, "ai": "phase", "hm": 0.85, "am": 1.0, "px": 28.0, "cry": "shade", "every": 5.5},
	"e": {"name": "Storm Elemental", "from": 101, "hp": 10, "atk": 5, "spd": 2.0, "ai": "kiter", "hm": 1.0, "am": 1.0, "px": 30.0, "cry": "shade", "every": 4.0},
	"f": {"name": "Blood Priest", "from": 121, "hp": 9, "atk": 3, "spd": 1.7, "ai": "kiter", "hm": 0.9, "am": 0.9, "px": 28.0, "cry": "shade", "every": 4.0},
	"g": {"name": "Dread Centaur", "from": 141, "hp": 14, "atk": 5, "spd": 2.3, "ai": "charger", "hm": 1.1, "am": 1.1, "px": 34.0, "cry": "orc", "every": 3.5},
	"h": {"name": "Rift Stalker", "from": 161, "hp": 12, "atk": 6, "spd": 2.6, "ai": "chase", "hm": 1.0, "am": 1.15, "px": 30.0, "cry": "beast", "every": 4.5},
	"i": {"name": "Hydra", "from": 201, "hp": 26, "atk": 5, "spd": 1.5, "ai": "chase", "hm": 1.6, "am": 1.1, "px": 40.0, "cry": "roar", "every": 3.2},
	"j": {"name": "Juggernaut", "from": 251, "hp": 30, "atk": 6, "spd": 1.4, "ai": "tank", "hm": 1.8, "am": 1.2, "px": 40.0, "cry": "giant", "every": 4.5},
	"l": {"name": "Elder Dragon", "from": 301, "hp": 30, "atk": 6, "spd": 1.7, "ai": "chase", "hm": 1.9, "am": 1.2, "px": 46.0, "cry": "roar", "every": 4.5, "rare": 0.6},
	"m": {"name": "Undying Knight", "from": 351, "hp": 22, "atk": 6, "spd": 2.0, "ai": "shield", "hm": 1.2, "am": 1.2, "px": 34.0, "cry": "orc", "every": 99.0},
	"n": {"name": "Fallen Seraph", "from": 401, "hp": 18, "atk": 6, "spd": 2.2, "ai": "kiter", "hm": 1.3, "am": 1.15, "px": 36.0, "cry": "shade", "every": 3.8},
	"o": {"name": "Devourer", "from": 501, "hp": 30, "atk": 7, "spd": 1.5, "ai": "tank", "hm": 1.8, "am": 1.25, "px": 42.0, "cry": "roar", "every": 6.0},
	"p": {"name": "Time Warden", "from": 701, "hp": 20, "atk": 6, "spd": 2.0, "ai": "kiter", "hm": 1.4, "am": 1.2, "px": 36.0, "cry": "giant", "every": 6.5},
	"q": {"name": "Star Spawn", "from": 1001, "hp": 26, "atk": 7, "spd": 1.8, "ai": "chase", "hm": 1.7, "am": 1.25, "px": 40.0, "cry": "roar", "every": 5.0},
	"r": {"name": "World Ender", "from": 1501, "hp": 40, "atk": 8, "spd": 2.0, "ai": "charger", "hm": 3.0, "am": 1.4, "px": 56.0, "cry": "roar", "every": 3.5, "rare": 0.3},
}
## Veterans of the deep: [first floor, title, life, attack]
const RANKS := [[101, "Dread", 1.5, 1.15], [401, "Mythic", 1.8, 1.25], [1001, "Eternal", 2.2, 1.35]]
const RANK_COL := [Color(0.75, 0.3, 1.0, 0.55), Color(1.0, 0.3, 0.45, 0.6), Color(0.35, 1.0, 0.95, 0.65)]
const ZONES_MAX := 45 ## marks on the ground at once, so the floor stays readable and cheap
const FIRST_ELDER := 12 ## World.BOSS_KINDS from here on only rule floors 195, 295, 395...

static func is_elder_floor(fl: int) -> bool:
	return fl >= 195 and fl % 100 == 95

static func elder(fl: int) -> int:
	return FIRST_ELDER + (int(fl / 100) - 1) % 4

## Chance that an enemy of this floor is one of these
static func share(fl: int) -> float:
	return 0.0 if fl < 61 else clampf(0.2 + (fl - 60) * 0.00125, 0.2, 0.75)

## The three newest kinds are the most common
static func pick(fl: int, rng: RandomNumberGenerator) -> String:
	var ks: Array = DEFS.keys().filter(func(k): return fl >= int(DEFS[k]["from"]))
	var tot := 0.0; var ws: Array = []
	for i in ks.size():
		var wt: float = (2.0 if i >= ks.size() - 3 else 1.0) * float(DEFS[ks[i]].get("rare", 1.0))
		ws.append(wt); tot += wt
	var roll := rng.randf() * tot
	for i in ks.size():
		roll -= float(ws[i])
		if roll <= 0.0: return str(ks[i])
	return str(ks[-1])

## 0 for a common enemy, 1 to 3 for a veteran
static func roll_rank(fl: int, rng: RandomNumberGenerator) -> int:
	if fl < 101 or rng.randf() > minf(0.2, 0.06 + fl * 0.0001): return 0
	var n := 0
	for r in RANKS:
		if fl >= int(r[0]): n += 1
	return n

static func _zone(w, at: Vector2, rad: float, t: float, dmg: float, slow := false) -> void:
	if w.zones.size() < ZONES_MAX: w._add_zone(at, rad, t, maxi(1, int(dmg)), slow)

static func _shot(w, e: Dictionary, a: float, spd: float, col := "enemy") -> void:
	w.projectiles.append({"x": e["x"], "y": e["y"], "vx": cos(a) * spd, "vy": sin(a) * spd, "dmg": e["atk"], "t": 1.9, "from_player": false, "col": col})

## The trick of each kind, while it sees a hero
static func act(w, e: Dictionary, p: Dictionary, dir: Vector2, dist: float, dt: float) -> void:
	var k := str(e["k"])
	if k == "i" and int(e["hp"]) < int(e["max_hp"]): # the Hydra grows back when left alone
		e["grow"] = (float(e.get("grow", 0.0)) + dt) if float(e.get("flash", 0.0)) <= 0.0 else 0.0
		if e["grow"] > 2.5:
			e["grow"] = 1.5
			e["hp"] = mini(int(e["max_hp"]), int(e["hp"]) + int(e["max_hp"] * 0.04))
			w._spawn_float(e["x"], e["y"], "REGROWS", "ok")
	e["trick"] = float(e.get("trick", float(DEFS[k]["every"]) * 0.4)) - dt
	if e["trick"] > 0.0: return
	var me := Vector2(e["x"], e["y"]); var it := Vector2(p["x"], p["y"]); var atk := float(e["atk"])
	e["trick"] = float(DEFS[k]["every"]) * w.rng.randf_range(0.9, 1.15)
	match k:
		"a": # a gaze burns the straight line to the hero
			for n in 6: _zone(w, me + dir * (1.0 + n * 1.1), 0.65, 0.8 + n * 0.05, atk * 1.2)
		"c": _zone(w, me, 0.9, 1.0, atk * 0.6) # rot behind each step
		"d":
			if dist > 4.0: e["trick"] = 0.5; return
			w._spawn_float(e["x"], e["y"] - 0.4, "SCREAM!", "err")
			_zone(w, me, 2.4, 1.0, atk * 0.9, true)
		"e": # lightning where the hero is and where it is going
			var go := Vector2(float(p.get("ix", 0.0)), float(p.get("iy", 0.0)))
			_zone(w, it, 0.9, 0.9, atk * 1.1)
			_zone(w, it + go * 2.2, 0.9, 1.1, atk * 1.1)
			_zone(w, it + go.rotated(0.7) * 3.2 + Vector2(0.4, 0.0), 0.9, 1.3, atk * 1.1)
		"f":
			var n := 0
			for o in w.enemies:
				if n >= 4: break
				if o == e or o["k"] == "B" or int(o["hp"]) >= int(o["max_hp"]) or Vector2(o["x"], o["y"]).distance_to(me) > 6.0: continue
				o["hp"] = mini(int(o["max_hp"]), int(o["hp"]) + maxi(1, int(o["max_hp"] * 0.12))); n += 1
				w._spawn_float(o["x"], o["y"], "BLOOD HEAL", "ok")
			if n == 0: e["trick"] = 1.0
		"g":
			for s in [-0.2, 0.0, 0.2]: _shot(w, e, dir.angle() + s, 6.5)
		"h": # steps out of a rift behind the hero, the ground warns first
			if dist < 1.5 or dist > 7.0: e["trick"] = 0.6; return
			var b := it + dir * 1.1
			if not w._can_stand(b.x, b.y): e["trick"] = 0.5; return
			e["x"] = b.x; e["y"] = b.y; e["cd"] = 0.7
			w._spawn_float(b.x, b.y - 0.4, "RIFT!", "err")
			_zone(w, b, 1.3, 0.6, atk * 1.1)
		"i":
			for s in [-0.6, -0.3, 0.0, 0.3, 0.6]: _shot(w, e, dir.angle() + s, 4.6)
		"j":
			if dist > 3.5: e["trick"] = 0.5; return
			w._spawn_float(e["x"], e["y"] - 0.4, "QUAKE!", "err")
			_zone(w, me, 2.3, 1.0, atk * 1.5, true)
		"l": # a cone of fire that widens
			w._spawn_float(e["x"], e["y"] - 0.5, "BREATH!", "err")
			for n in 5: _zone(w, me + dir * (1.3 + n * 1.25), 0.65 + n * 0.22, 0.8 + n * 0.12, atk * 1.3)
		"n":
			for n in 10: _shot(w, e, w.time_s * 1.3 + n * TAU / 10.0, 3.8, "ice")
		"o": # drags the hero in, then bites the ground
			w._spawn_float(e["x"], e["y"] - 0.5, "DEVOUR!", "err")
			e["pull_t"] = 0.8
			_zone(w, me, 1.9, 1.5, atk * 1.6)
		"p":
			if float(p["invuln"]) > 0.0: e["trick"] = 0.4; return
			p["slow_t"] = 2.5; p["dash_cd"] = maxf(float(p["dash_cd"]), 2.0); p["skill_cd"] = float(p["skill_cd"]) + 1.5
			w._spawn_float(p["x"], p["y"] - 0.5, "TIME STOLEN!", "err")
			_zone(w, it, 1.2, 1.3, atk)
		"q":
			var kin := 0
			for o in w.enemies:
				if o.get("minion", false): kin += 1
			if kin < 4: w._spawn_minion("Z", e["x"], e["y"])
			for n in 6: _shot(w, e, dir.angle() + n * TAU / 6.0, 4.4)
		"r":
			w._spawn_float(e["x"], e["y"] - 0.6, "END!", "err")
			_zone(w, it, 1.3, 1.0, atk * 1.4)
			for n in 8: _zone(w, me + Vector2.from_angle(n * TAU / 8.0) * 3.0, 0.9, 1.3, atk * 1.2)

## The pull of a Devourer or of the Last Star, ran for every one of them even out of sight
static func pull(w, e: Dictionary, dt: float, reach := 6.0) -> void:
	if float(e.get("pull_t", 0.0)) <= 0.0: return
	e["pull_t"] = float(e["pull_t"]) - dt
	for p in w.players.values():
		if not p["alive"] or float(p.get("hide_t", 0.0)) > 0.0 or float(p["dash_t"]) > 0.0: continue
		var d := Vector2(e["x"] - p["x"], e["y"] - p["y"])
		if d.length() > reach or d.length() < 1.0 or not w.has_los(e["x"], e["y"], p["x"], p["y"]): continue
		var s := d.normalized() * 2.6 * dt
		if w._can_stand(p["x"] + s.x, p["y"]): p["x"] += s.x
		if w._can_stand(p["x"], p["y"] + s.y): p["y"] += s.y

## True when it gets up again instead of dying
static func cheats_death(w, e: Dictionary) -> bool:
	if str(e["k"]) != "m" or e.get("risen", false): return false
	e["risen"] = true
	e["hp"] = maxi(1, int(e["max_hp"] * 0.5))
	e["stun_t"] = 1.2; e["burn_t"] = 0.0; e["psn_t"] = 0.0
	w._spawn_float(e["x"], e["y"] - 0.4, "RISE!", "err")
	return true

static func on_death(w, e: Dictionary) -> void:
	if str(e["k"]) == "c": _zone(w, Vector2(e["x"], e["y"]), 1.9, 0.9, float(e["atk"]) * 1.3)

## Elder bosses
static func boss_special(w, e: Dictionary, kind: Dictionary, dir: Vector2) -> void:
	var me := Vector2(e["x"], e["y"])
	match str(kind["special"]):
		"gaze":
			for s in [-0.6, 0.0, 0.6]:
				for n in 6: _zone(w, me + dir.rotated(s) * (1.2 + n * 1.2), 0.75, 0.8 + n * 0.06, float(e["atk"]) * 1.2)
		"storm":
			for p in w.players.values():
				if not p["alive"]: continue
				for n in 5: _zone(w, Vector2(p["x"], p["y"]) + Vector2.from_angle(n * TAU / 5.0) * 1.8, 0.9, 0.9 + n * 0.12, float(e["atk"]) * 1.2)
			for n in 8: _shot(w, e, n * TAU / 8.0, 6.0)
		"gravity":
			e["pull_t"] = 1.5
			w._spawn_float(e["x"], e["y"] - 0.8, "COLLAPSE!", "err")
			_zone(w, me, 2.8, 2.0, float(e["atk"]) * 1.6)
		"coils":
			for n in 12: _shot(w, e, w.time_s * 1.9 + n * TAU / 12.0, 3.4 if n % 2 == 0 else 5.0)

## Rings that open one after the other: run through the gap behind each
static func wave(w, c: Vector2, warn: float, dmg: int) -> void:
	for r in 3:
		var n := 6 + r * 4
		for k in n: _zone(w, c + Vector2.from_angle(k * TAU / n + r * 0.3) * (1.4 + r * 1.5), 0.6, warn + r * 0.45, dmg)
