extends RefCounted
## Mana spells on keys 1, 2 and 3: three for every class, learned at levels 3, 6 and 10.
## The class skill (E) and the ultimate (F) stay in world.gd. Everything here runs on the host.
## (No class_name: code packs mount after the engine has read its class list.)

const LEVELS := [3, 6, 10]

## name, mana, cooldown in seconds, icon (a sprite of actors.png), what it does
const LIST := {
	"Warrior": [
		["Shield Bash", 4, 6.0, "sp_shield_bash", "Stuns the enemies in front of you"],
		["War Cry", 6, 14.0, "sp_war_cry", "You and your friends nearby hit 30% harder for 6 s"],
		["Leap Slam", 8, 9.0, "sp_leap_slam", "Jump forward and crush everyone where you land"],
	],
	"Rogue": [
		["Poison Blade", 4, 9.0, "sp_poison_blade", "Your next 6 hits poison"],
		["Smoke Bomb", 6, 15.0, "sp_smoke_bomb", "Vanish for 3 s, enemies lose you"],
		["Fan of Knives", 7, 8.0, "sp_fan_of_knives", "Throws knives all around"],
	],
	"Mage": [
		["Frost Nova", 6, 9.0, "sp_frost_nova", "Freezes the enemies around you"],
		["Blink", 4, 5.0, "sp_blink", "Teleport a few steps forward"],
		["Chain Lightning", 9, 7.0, "sp_chain_lightning", "Lightning that jumps between enemies"],
	],
	"Paladin": [
		["Judgment", 5, 6.0, "sp_judgment", "A holy hammer that flies forward and heals you"],
		["Consecrate", 7, 13.0, "sp_consecrate", "Holy ground that burns enemies and heals friends"],
		["Divine Shield", 9, 22.0, "sp_divine_shield", "You and your friends nearby can't be hurt for 2.5 s"],
	],
	"Ranger": [
		["Snare Trap", 4, 7.0, "sp_snare_trap", "A hidden trap that hurts and holds the enemy"],
		["Piercing Shot", 5, 6.0, "sp_piercing_shot", "An arrow that goes through every enemy"],
		["Rain of Arrows", 8, 10.0, "sp_rain_of_arrows", "Arrows fall on the place you aim at"],
	],
	"Shaman": [
		["Lightning Bolt", 4, 3.5, "sp_lightning_bolt", "A fast bolt that stuns"],
		["Healing Wave", 6, 9.0, "sp_healing_wave", "Heals you and your friends nearby"],
		["Earthquake", 9, 12.0, "sp_earthquake", "Shakes the ground, hurts and stuns everyone near"],
	],
	"Summoner": [
		["Bone Spear", 4, 4.0, "sp_bone_spear", "A spear of bone that goes through enemies"],
		["Bone Shield", 6, 14.0, "sp_bone_shield", "Bones absorb damage for 10 s"],
		["Soul Harvest", 9, 11.0, "sp_soul_harvest", "Drains life from every enemy near you"],
	],
	"Cleric": [
		["Smite", 4, 3.5, "sp_smite", "A holy bolt that hurts enemies"],
		["Sanctuary", 7, 14.0, "sp_sanctuary", "Holy ground that heals friends and burns enemies"],
		["Guardian Angel", 10, 25.0, "sp_guardian_angel", "For 10 s, a deadly blow leaves your friends at 1 HP"],
	],
}

static func of(cls: String) -> Array:
	return LIST.get(cls, LIST["Warrior"])

static func known(p: Dictionary, i: int) -> bool:
	return int(p.get("lv", 1)) >= LEVELS[i]

static func cost(w, p: Dictionary, i: int) -> float:
	return float(of(str(p["cls"]))[i][1]) * (1.0 - w.gpow(p, "Hat") / 100.0) * (1.0 + float(p.get("lv", 1)) * 0.02)

static func cooldown(w, p: Dictionary, i: int) -> float:
	return float(of(str(p["cls"]))[i][2]) * (1.0 - w.gpow(p, "Tome") / 100.0)

## Cooldowns left, one per spell
static func cds(p: Dictionary) -> Array:
	var c = p.get("sp_cd", [])
	if not c is Array or c.size() != 3: c = [0.0, 0.0, 0.0]; p["sp_cd"] = c
	return c

static func tick(p: Dictionary, dt: float) -> void:
	var c := cds(p)
	for i in 3: c[i] = maxf(0.0, float(c[i]) - dt)
	for k in ["hide_t", "rage_t", "angel_t", "bone_t"]:
		if float(p.get(k, 0.0)) > 0.0: p[k] = maxf(0.0, float(p[k]) - dt)
	if float(p.get("bone_t", 0.0)) <= 0.0: p["bone"] = 0

## Returns true when the spell went off
static func cast(w, pid: String, i: int) -> bool:
	if not w.players.has(pid) or i < 0 or i > 2: return false
	var p: Dictionary = w.players[pid]
	if not p["alive"] or w.is_safe: return false
	if not known(p, i):
		w._spawn_float(p["x"], p["y"] - 0.6, "LEVEL %d" % LEVELS[i], "err"); return false
	var c := cds(p)
	if float(c[i]) > 0.0: return false
	var mp := cost(w, p, i)
	if float(p["mp"]) < mp:
		w._spawn_float(p["x"], p["y"] - 0.6, "NO MANA", "err"); return false
	var sp: Array = of(str(p["cls"]))[i]
	p["mp"] = float(p["mp"]) - mp
	c[i] = cooldown(w, p, i)
	var atk := int(p["atk"])
	var at := Vector2(p["x"], p["y"]); var face := Vector2(p["fx"], p["fy"]).normalized()
	if face.length_squared() < 0.5: face = Vector2.RIGHT
	match str(sp[0]):
		"Shield Bash":
			var hc := at + face * 1.0
			w.slashes.append({"x": hc.x, "y": hc.y, "t": 0.2, "crit": true, "rad": 1.2})
			for e in _around(w, hc, 1.4): _stun(e, 1.6); _hit(w, p, e, int(atk * 1.5), face)
		"War Cry":
			for q in _friends(w, at, 6.0): q["rage_t"] = 6.0; w._spawn_float(q["x"], q["y"] - 0.5, "RAGE!", "crit")
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.3, "crit": true, "rad": 3.0})
		"Leap Slam":
			var land := _reach(w, at, face, 3.5)
			p["x"] = land.x; p["y"] = land.y; p["invuln"] = maxf(float(p["invuln"]), 0.4)
			w.slashes.append({"x": land.x, "y": land.y, "t": 0.3, "crit": true, "rad": 3.2})
			for e in _around(w, land, 2.1): _slow(e, 2.5); _hit(w, p, e, int(atk * 2.4), (Vector2(e["x"], e["y"]) - land).normalized())
			w._break_cracks(land.x, land.y, 1.2)
		"Poison Blade":
			p["venom"] = 6; w._spawn_float(p["x"], p["y"] - 0.5, "VENOM", "ok")
		"Smoke Bomb":
			p["hide_t"] = 3.0; p["invuln"] = maxf(float(p["invuln"]), 0.5)
			for e in w.enemies:
				if str(e.get("ai", "")) != "boss": e["mem_t"] = 0.0; e["hunt_t"] = 0.0
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.45, "crit": false, "rad": 2.2})
		"Fan of Knives":
			for k in 12: _shot(w, pid, at, Vector2.from_angle(k * TAU / 12.0), 9.0, int(atk * 1.3), 0.7, "Dagger")
		"Frost Nova":
			for e in _around(w, at, 3.0): _stun(e, 2.5, true); _hit(w, p, e, atk, (Vector2(e["x"], e["y"]) - at).normalized())
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.35, "crit": false, "rad": 3.0, "ice": true})
		"Blink":
			var to := _reach(w, at, face, 4.5)
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.25, "crit": false, "rad": 0.8})
			p["x"] = to.x; p["y"] = to.y; p["invuln"] = maxf(float(p["invuln"]), 0.3)
			w._spawn_float(to.x, to.y - 0.4, "BLINK", "ok")
		"Chain Lightning":
			var from := at; var done := {}
			for jump in 5:
				var best: Dictionary = {}; var bd := 6.5 if jump == 0 else 3.8
				for e in w.enemies:
					if done.has(e["id"]): continue
					var d := from.distance_to(Vector2(e["x"], e["y"]))
					if d < bd and w.has_los(from.x, from.y, e["x"], e["y"]): bd = d; best = e
				if best.is_empty(): break
				done[best["id"]] = true
				var to := Vector2(best["x"], best["y"])
				w.slashes.append({"x": to.x, "y": to.y, "t": 0.3, "crit": true, "rad": 0.7, "bx": from.x, "by": from.y})
				_stun(best, 0.4)
				_hit(w, p, best, int(atk * 2.2), (to - from).normalized())
				from = to
			if done.is_empty(): w._spawn_float(p["x"], p["y"] - 0.6, "NO TARGET", "dmg")
		"Judgment":
			_shot(w, pid, at, face, 8.5, int(atk * 2.6), 1.2, "Hammer", true)
			w._heal_hero(p, maxi(2, int(p["max_hp"] * 0.06)))
		"Consecrate", "Sanctuary":
			w.totems.append({"kind": "holy", "x": at.x, "y": at.y, "t": 5.0, "cd": 0.0, "pid": pid, "dmg": maxi(1, int(atk * 0.7))})
		"Divine Shield":
			for q in _friends(w, at, 6.0):
				q["invuln"] = maxf(float(q["invuln"]), 2.5); w._spawn_float(q["x"], q["y"] - 0.5, "SHIELDED", "gold")
		"Snare Trap":
			var traps: Array = w.totems.filter(func(t): return t["pid"] == pid and t.get("kind", "") == "trap")
			if traps.size() >= 3: w.totems.erase(traps[0])
			var tp := _reach(w, at, face, 1.0)
			w.totems.append({"kind": "trap", "x": tp.x, "y": tp.y, "t": 25.0, "cd": 0.0, "pid": pid, "dmg": int(atk * 3.0)})
		"Piercing Shot":
			_shot(w, pid, at, face, 12.0, int(atk * 2.6), 1.1, "Longbow", true)
		"Rain of Arrows":
			var spot := _reach(w, at, face, 4.0)
			w.totems.append({"kind": "rain", "x": spot.x, "y": spot.y, "t": 3.0, "cd": 0.0, "pid": pid, "dmg": maxi(1, int(atk * 0.9))})
		"Lightning Bolt":
			var pr := _shot(w, pid, at, face, 11.0, int(atk * 1.8), 0.9, "")
			pr["col"] = "arc"; pr["stun"] = 0.8
		"Healing Wave":
			for q in _friends(w, at, 5.0): w._heal_hero(q, maxi(4, int(q["max_hp"] * 0.22)))
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.35, "crit": false, "rad": 2.6, "heal": true})
		"Earthquake":
			for e in _around(w, at, 3.6): _stun(e, 1.2); _hit(w, p, e, int(atk * 2.0), (Vector2(e["x"], e["y"]) - at).normalized())
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.4, "crit": true, "rad": 3.8})
			w._break_cracks(at.x, at.y, 1.6)
		"Bone Spear":
			_shot(w, pid, at, face, 10.0, int(atk * 2.2), 1.0, "Spear", true)
		"Bone Shield":
			p["bone"] = maxi(4, int(p["max_hp"] * 0.35)); p["bone_t"] = 10.0
			w._spawn_float(p["x"], p["y"] - 0.5, "BONE SHIELD", "ok")
		"Soul Harvest":
			var got := 0
			for e in _around(w, at, 4.0):
				_hit(w, p, e, int(atk * 1.4), (Vector2(e["x"], e["y"]) - at).normalized())
				w.slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": false, "rad": 0.6, "bx": at.x, "by": at.y})
				got += 1
			if got > 0: w._heal_hero(p, maxi(2, int(p["max_hp"] * 0.05 * got)))
		"Smite":
			var pr := _shot(w, pid, at, face, 10.0, int(atk * 2.0), 1.0, "")
			pr["col"] = "holy"
		"Guardian Angel":
			for q in _friends(w, at, 7.0): q["angel_t"] = 10.0; w._spawn_float(q["x"], q["y"] - 0.5, "ANGEL", "gold")
	w.log_line = "%s cast %s!" % [p["name"], sp[0]]
	p["spell_n"] = int(p.get("spell_n", 0)) + 1; p["spell_last"] = i
	return true

# ---------------------------------------------------------------- helpers

static func _around(w, c: Vector2, rad: float) -> Array:
	var out: Array = []
	for e in w.enemies:
		if c.distance_to(Vector2(e["x"], e["y"])) <= rad and w.has_los(c.x, c.y, e["x"], e["y"]): out.append(e)
	return out

static func _friends(w, c: Vector2, rad: float) -> Array:
	var out: Array = []
	for pid in w.players.keys():
		var q: Dictionary = w.players[pid]
		if q["alive"] and c.distance_to(Vector2(q["x"], q["y"])) <= rad: out.append(q)
	return out

## Hits one enemy found by id: the list shifts when one dies
static func _hit(w, p: Dictionary, e: Dictionary, dmg: int, kb: Vector2) -> void:
	for k in w.enemies.size():
		if w.enemies[k]["id"] == e["id"]:
			w._hit_enemy(p, k, maxi(1, dmg), true, kb); return

static func _stun(e: Dictionary, t: float, ice := false) -> void:
	if str(e.get("ai", "")) == "boss": t *= 0.3
	e["stun_t"] = maxf(float(e.get("stun_t", 0.0)), t)
	e["ice"] = ice

static func _slow(e: Dictionary, t: float) -> void:
	e["slow_t"] = maxf(float(e.get("slow_t", 0.0)), t)

## The farthest free spot along a line, never through walls
static func _reach(w, from: Vector2, dir: Vector2, dist: float) -> Vector2:
	var best := from
	var steps := int(dist / 0.25)
	for s in range(1, steps + 1):
		var q := from + dir * (s * 0.25)
		if w._solid(w._tile(int(floor(q.x)), int(floor(q.y)))): break
		if w._can_stand(q.x, q.y): best = q
	return best

static func _shot(w, pid: String, at: Vector2, dir: Vector2, spd: float, dmg: int, life: float, wt: String, pierce := false) -> Dictionary:
	var pr := {"x": at.x + dir.x * 0.4, "y": at.y + dir.y * 0.4, "vx": dir.x * spd, "vy": dir.y * spd, "dmg": maxi(1, dmg),
		"t": life, "from_player": true, "pid": pid, "col": "arc", "crit": true, "wt": wt}
	if pierce: pr["pierce"] = true; pr["hit"] = []
	w.projectiles.append(pr)
	return pr
