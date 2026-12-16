extends RefCounted
## Mana spells on keys 1 to 5: five for every class, learned at levels 3, 6, 10, 16 and 24.
## The later ones hit harder, cost more mana, recharge slower and need a cast time
## (the hero glows and channels, then the spell goes off).
## The class skill (E) and the ultimate (F) stay in world.gd. Everything here runs on the host.
## (No class_name: code packs mount after the engine has read its class list.)

const LEVELS := [3, 6, 10, 16, 24]
const N := 5
const Attrs := preload("res://attrs.gd") # Intelligence: cast speed, bolt speed, multicast, pierce (6.4.0)
## Fury classes pay these instead, wait less, and their spells hit FURY_POWER times as hard
const FURY_COST := [20.0, 25.0, 35.0, 60.0, 100.0]
const FURY_POWER := 2.6
const FURY_WAIT := 0.7

## name, mana, cooldown in seconds, icon (a sprite of actors.png), what it does, cast time in seconds
const LIST := {
	"Warrior": [
		["Shield Bash", 4, 6.0, "sp_shield_bash", "Stuns the enemies in front of you"],
		["War Cry", 6, 14.0, "sp_war_cry", "You and your friends nearby hit 30% harder and 25% faster for 6 s"],
		["Leap Slam", 8, 9.0, "sp_leap_slam", "Jump forward and crush everyone where you land"],
		["Bladestorm", 18, 20.0, "sp_bladestorm", "Spin for 3 s, cutting everything around you", 0.0],
		["Avatar of War", 30, 50.0, "sp_avatar", "For 10 s you hit 30% harder and take half damage", 0.8],
	],
	"Rogue": [
		["Poison Blade", 4, 9.0, "sp_poison_blade", "Your next 14 hits poison hard, two more per rank"],
		["Smoke Bomb", 6, 13.0, "sp_smoke_bomb", "Vanish for 3 s and leave a poison cloud that eats enemies for 6 s"],
		["Fan of Knives", 7, 7.0, "sp_fan_of_knives", "Throws 16 poisoned knives all around"],
		["Shadow Dance", 16, 18.0, "sp_shadow_dance", "Jump from enemy to enemy, striking up to 5 of them", 0.0],
		["Death Mark", 28, 30.0, "sp_death_mark", "A huge strike that makes the enemy bleed. If it dies, the mark bursts on all around", 0.5],
	],
	"Mage": [
		["Frost Nova", 6, 9.0, "sp_frost_nova", "Freezes the enemies around you"],
		["Flame Wave", 8, 8.0, "sp_flame_wave", "A wall of fire rolls out where you aim and keeps burning for 6 s"],
		["Chain Lightning", 9, 6.0, "sp_chain_lightning", "Lightning that jumps between up to 7 enemies"],
		["Meteor", 18, 14.0, "sp_meteor", "A meteor falls where you aim and leaves a crater that burns for 10 s", 0.7],
		["Blizzard", 28, 30.0, "sp_blizzard", "A storm of ice for 7 s that hurts and freezes", 1.2],
	],
	"Paladin": [
		["Judgment", 5, 6.0, "sp_judgment", "A holy hammer that flies forward and heals you and your friends"],
		["Consecrate", 7, 13.0, "sp_consecrate", "A holy circle that walks with you, burns enemies, heals and protects friends"],
		["Divine Shield", 9, 22.0, "sp_divine_shield", "You and your friends nearby can't be hurt for 2.5 s"],
		["Lay on Hands", 20, 45.0, "sp_lay_on_hands", "Fully heals the most hurt friend, the others near you heal 30%", 0.5],
		["Last Stand", 30, 60.0, "sp_last_stand", "Friends near you heal 25% and take half damage for 8 s", 1.0],
	],
	"Ranger": [
		["Snare Trap", 4, 7.0, "sp_snare_trap", "A hidden trap that blows up, hurting and holding every enemy near it"],
		["Piercing Shot", 5, 6.0, "sp_piercing_shot", "An arrow that goes through every enemy"],
		["Rain of Arrows", 8, 10.0, "sp_rain_of_arrows", "Arrows rain for 5 s on the place you aim at"],
		["Explosive Arrow", 14, 10.0, "sp_explosive_arrow", "An arrow that explodes on the first enemy and sets the ground on fire for 5 s", 0.3],
		["Call of the Wild", 30, 45.0, "sp_call_wild", "Three wolves fight by your side for 20 s", 1.0],
	],
	"Shaman": [
		["Lightning Bolt", 4, 3.5, "sp_lightning_bolt", "A fast bolt that stuns"],
		["Healing Wave", 6, 9.0, "sp_healing_wave", "Heals you and your friends nearby, who attack 25% faster for 5 s"],
		["Earthquake", 9, 12.0, "sp_earthquake", "Shakes the ground, hurts and stuns everyone near"],
		["Chain Heal", 16, 14.0, "sp_chain_heal", "A heal that jumps between up to 4 friends and protects them for 4 s", 0.0],
		["Storm Totem", 30, 45.0, "sp_storm_totem", "A totem that throws lightning and hastens friends for 12 s", 1.0],
	],
	"Summoner": [
		["Raise Archer", 12, 8.0, "sp_raise_archer", "A skeleton archer shoots for you until it is slain (3 at most)"],
		["Bone Shield", 6, 14.0, "sp_bone_shield", "Bones absorb damage for 10 s and spin around you, cutting the enemies near. Half the bones for friends"],
		["Soul Harvest", 9, 11.0, "sp_soul_harvest", "Drains life from every enemy near you, friends heal half of it"],
		["Bone Golem", 30, 30.0, "sp_bone_golem", "A slow golem that crushes and stuns until it is slain", 1.0],
		["Summon Demon", 44, 60.0, "sp_summon_demon", "A huge demon of fire fights until slain and roars, so the monsters go for it instead of you", 1.8],
	],
	"Cleric": [
		["Smite", 4, 3.5, "sp_smite", "A holy bolt that also heals the most hurt friend"],
		["Sanctuary", 7, 14.0, "sp_sanctuary", "A holy circle that walks with you, heals and protects friends, burns enemies"],
		["Guardian Angel", 10, 25.0, "sp_guardian_angel", "For 10 s, friends take 20% less damage and a deadly blow leaves them at 1 HP"],
		["Holy Nova", 16, 12.0, "sp_holy_nova", "Light bursts from you, hurting enemies and healing friends", 0.0],
		["Divine Hymn", 34, 60.0, "sp_divine_hymn", "Friends heal 50%, can't be hurt for 2.5 s and hit 30% harder for 8 s", 1.5],
	],
}

static func of(cls: String) -> Array:
	return LIST.get(cls, LIST["Warrior"])

static func known(p: Dictionary, i: int) -> bool:
	return int(p.get("lv", 1)) >= LEVELS[i]

static func cost(w, p: Dictionary, i: int) -> float:
	var cut: float = 1.0 - w.ev(p, "mpcost") / 100.0 # Eternal Talents: Spellweaver, Overflow
	cut *= w.ab_c(p, i + 1) # rank and the Thrifty Empower
	if w.uses_fury(p): return FURY_COST[i] * (1.0 - w.gpow(p, "Hat") / 100.0) * cut
	return float(of(str(p["cls"]))[i][1]) * (1.0 - w.gpow(p, "Hat") / 100.0) * (1.0 + float(p.get("lv", 1)) * 0.02) * cut

static func cooldown(w, p: Dictionary, i: int) -> float:
	return float(of(str(p["cls"]))[i][2]) * (FURY_WAIT if w.uses_fury(p) else 1.0) * (1.0 - w.gpow(p, "Tome") / 100.0) * (1.0 - w.ev(p, "cdr") / 100.0) * w.ab_w(p, i + 1) * Attrs.cut(p, "cast")

## Cooldowns left, one per spell
static func cds(p: Dictionary) -> Array:
	var c = p.get("sp_cd", [])
	if not c is Array or c.size() != N:
		var old: Array = c if c is Array else []
		c = []
		for i in N: c.append(float(old[i]) if i < old.size() else 0.0)
		p["sp_cd"] = c
	return c

static func cast_time(p: Dictionary, i: int) -> float:
	var sp: Array = of(str(p["cls"]))[i]
	return float(sp[5]) * Attrs.cut(p, "cast") if sp.size() > 5 else 0.0

static func tick(p: Dictionary, dt: float, w = null, pid := "") -> void:
	var c := cds(p)
	for i in N: c[i] = maxf(0.0, float(c[i]) - dt)
	if float(p.get("chan_t", 0.0)) > 0.0:
		p["chan_t"] = float(p["chan_t"]) - dt
		if p["chan_t"] <= 0.0:
			p["chan_t"] = 0.0
			if w != null and p["alive"] and not w.is_safe: w._healer = p; _effect(w, pid, int(p.get("chan_i", 0))); w._healer = {}; _multicast(w)
	for k in ["hide_t", "rage_t", "angel_t", "bone_t", "guard_t", "storm_t", "haste_t", "ward_t", "renew_t", "spirit_t", "wind_t", "prot_t", "grace_t"]:
		if float(p.get(k, 0.0)) > 0.0: p[k] = maxf(0.0, float(p[k]) - dt)
	if float(p.get("bone_t", 0.0)) <= 0.0: p["bone"] = 0

## Returns true when the spell went off
static func cast(w, pid: String, i: int) -> bool:
	if not w.players.has(pid) or i < 0 or i >= N: return false
	var p: Dictionary = w.players[pid]
	if not p["alive"] or w.is_safe: return false
	if not known(p, i):
		w._spawn_float(p["x"], p["y"] - 0.6, "LEVEL %d" % LEVELS[i], "err"); return false
	var c := cds(p)
	if float(c[i]) > 0.0 or float(p.get("chan_t", 0.0)) > 0.0: return false
	var mp := cost(w, p, i)
	if float(p["mp"]) < mp:
		w._spawn_float(p["x"], p["y"] - 0.6, "NO FURY" if w.uses_fury(p) else "NO MANA", "err"); return false
	var sp: Array = of(str(p["cls"]))[i]
	p["mp"] = float(p["mp"]) - mp
	w.echo_refund(p, mp)
	c[i] = cooldown(w, p, i)
	var ct := cast_time(p, i)
	if ct > 0.0: # the strong ones channel first
		p["chan_t"] = ct; p["chan_max"] = ct; p["chan_i"] = i
		w._spawn_float(p["x"], p["y"] - 0.8, str(sp[0]).to_upper(), "crit")
		pass
		return true
	w._healer = p
	_effect(w, pid, i)
	w._healer = {}
	_multicast(w)
	return true

## The spell itself, right away or when its cast time ends
static func _effect(w, pid: String, i: int) -> void:
	var p: Dictionary = w.players[pid]
	var sp: Array = of(str(p["cls"]))[i]
	var up: int = w.ab_up(p, i + 1) # the rank of this ability
	var m: float = w.ab_m(p, i + 1); var area: float = w.ab_a(p, i + 1); var long: float = w.ab_t(p, i + 1); var more: int = w.ab_more_of(up)
	# healers reach farther and heal more with rank and rare off hands, and with the Wide and Fierce Empowers
	var ha: float = w.heal_area(p, up) * (1.0 + 0.3 * w.aug_n(p, i + 1, "wide")); var hm: float = w.heal_pow(p, up) * (1.0 + 0.3 * w.aug_n(p, i + 1, "fierce"))
	var atk := int(p["atk"] * m * (FURY_POWER if w.uses_fury(p) else 1.0) * (1.0 + w.ev(p, "spell") / 100.0))
	var at := Vector2(p["x"], p["y"]); var face := Vector2(p["fx"], p["fy"]).normalized()
	if face.length_squared() < 0.5: face = Vector2.RIGHT
	match str(sp[0]):
		"Shield Bash":
			var hc := _reach(w, at, face, 1.0)
			w.slashes.append({"x": hc.x, "y": hc.y, "t": 0.2, "crit": true, "rad": 1.2})
			for e in _around(w, hc, 1.4 * area): _stun(e, 1.6); _hit(w, p, e, int(atk * 1.5), face)
		"War Cry":
			for q in _friends(w, at, 9.0 * area): q["rage_t"] = maxf(float(q.get("rage_t", 0.0)), 6.0 * long); q["haste_t"] = 6.0 * long; w._spawn_float(q["x"], q["y"] - 0.5, "RAGE", "crit")
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.3, "crit": true, "rad": 5.0 * area})
			w.taunt_area(pid, up, 5.0 * long) # and every enemy around turns on the warrior
		"Leap Slam":
			var land := _reach(w, at, face, _aimed(p, 3.5))
			p["x"] = land.x; p["y"] = land.y; p["invuln"] = maxf(float(p["invuln"]), 0.4)
			w.slashes.append({"x": land.x, "y": land.y, "t": 0.3, "crit": true, "rad": 3.2})
			for e in _around(w, land, 2.1 * area): _slow(e, 2.5); _hit(w, p, e, int(atk * 2.4), (Vector2(e["x"], e["y"]) - land).normalized())
			w._break_cracks(land.x, land.y, 1.2)
		"Poison Blade":
			p["venom"] = 14 + 2 * up; p["venom_m"] = m; w._spawn_float(p["x"], p["y"] - 0.5, "VENOM", "ok")
		"Smoke Bomb":
			p["hide_t"] = 3.0 * long; p["invuln"] = maxf(float(p["invuln"]), 0.5)
			for e in w.enemies:
				if str(e.get("ai", "")) != "boss": e["mem_t"] = 0.0; e["hunt_t"] = 0.0
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.45, "crit": false, "rad": 2.2})
			var cloud := _ground(w, pid, at, "toxic", 6.0 * long, maxi(1, int(atk * 0.7)), 2.4 * area) # the smoke is poison
			cloud["pm"] = m
		"Fan of Knives":
			for k in 16:
				var kn := _shot(w, pid, at, Vector2.from_angle(k * TAU / 16.0), 9.0, int(atk * 1.9), 0.7 * area, "Dagger")
				kn["psn"] = m
		"Frost Nova":
			for e in _around(w, at, 3.0 * area): _stun(e, 2.5, true); _hit(w, p, e, int(atk * 1.8), (Vector2(e["x"], e["y"]) - at).normalized())
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.35, "crit": false, "rad": 3.0, "ice": true})
		"Flame Wave": # four patches of fire in a line up to the cursor, never through walls
			var end := _reach(w, at, face, maxf(2.2, _aimed(p, 4.5, 5.5)))
			var ln := maxf(1.2, at.distance_to(end)); var done := {}
			for k in 4:
				var spot := at + face * (0.9 + (ln - 0.9) * k / 3.0)
				_ground(w, pid, spot, "fire", 6.0 * long, maxi(1, int(atk * 0.45)), 1.05 * area)
				w.slashes.append({"x": spot.x, "y": spot.y, "t": 0.35, "crit": true, "rad": 1.0 * area, "fire": true})
				for e in _around(w, spot, 1.05 * area):
					if done.has(e["id"]): continue
					done[e["id"]] = true; w.ignite(e, p, 4.0, 0.4 * m)
					_hit(w, p, e, int(atk * 1.6), face)
		"Chain Lightning":
			var from := at; var done := {}
			for jump in 7 + more:
				var best: Dictionary = {}; var bd := 6.5 if jump == 0 else 3.8 * area
				for e in w.enemies:
					if done.has(e["id"]): continue
					var d := from.distance_to(Vector2(e["x"], e["y"]))
					if d < bd and w.has_los(from.x, from.y, e["x"], e["y"]): bd = d; best = e
				if best.is_empty(): break
				done[best["id"]] = true
				var to := Vector2(best["x"], best["y"])
				w.slashes.append({"x": to.x, "y": to.y, "t": 0.3, "crit": true, "rad": 0.7, "bx": from.x, "by": from.y})
				_stun(best, 0.4)
				_hit(w, p, best, int(atk * 2.6), (to - from).normalized())
				from = to
			if done.is_empty(): w._spawn_float(p["x"], p["y"] - 0.6, "NO TARGET", "dmg")
		"Judgment":
			_shot(w, pid, at, face, 8.5, int(atk * 2.6), 1.2, "Hammer", true)
			for q in _friends(w, at, 6.0 * area): w._heal_hero(q, maxi(2, int(q["max_hp"] * 0.06 * m)))
		"Consecrate", "Sanctuary":
			w.totems = w.totems.filter(func(t): return t["pid"] != pid or t.get("kind", "") != "holy") # one circle per hero
			w.totems.append({"kind": "holy", "x": at.x, "y": at.y, "t": 8.0 * long, "cd": 0.0, "pid": pid, "dmg": maxi(1, int(atk * 0.7)), "r": 3.5 * ha, "m": hm})
		"Divine Shield":
			for q in _friends(w, at, 8.0 * area):
				q["invuln"] = maxf(float(q["invuln"]), 2.5 * long); w._spawn_float(q["x"], q["y"] - 0.5, "SHIELDED", "gold")
		"Snare Trap":
			var traps: Array = w.totems.filter(func(t): return t["pid"] == pid and t.get("kind", "") == "trap")
			if traps.size() >= 3 + more: w.totems.erase(traps[0])
			var tp := _reach(w, at, face, _aimed(p, 1.0, 3.0))
			w.totems.append({"kind": "trap", "x": tp.x, "y": tp.y, "t": 25.0, "cd": 0.0, "pid": pid, "dmg": int(atk * 3.0), "r": 1.9 * area, "st": 2.2 * long})
		"Piercing Shot":
			_shot(w, pid, at, face, 12.0, int(atk * 3.2), 1.1, "Longbow", true)
		"Rain of Arrows":
			var spot := _reach(w, at, face, _aimed(p, 4.0, 6.5))
			w.totems.append({"kind": "rain", "x": spot.x, "y": spot.y, "t": 5.0 * long, "cd": 0.0, "pid": pid, "dmg": maxi(1, int(atk * 1.3)), "r": 2.3 * area})
		"Lightning Bolt":
			var pr := _shot(w, pid, at, face, 11.0, int(atk * 1.8), 0.9, "")
			pr["col"] = "arc"; pr["stun"] = 0.8
		"Healing Wave":
			for q in _friends(w, at, 7.0 * ha):
				w._heal_hero(q, maxi(4, int(q["max_hp"] * 0.22 * hm))); q["haste_t"] = 5.0 * long
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.45, "crit": false, "rad": 7.0 * ha, "heal": true})
		"Earthquake":
			for e in _around(w, at, 3.6 * area): _stun(e, 1.2); _hit(w, p, e, int(atk * 2.0), (Vector2(e["x"], e["y"]) - at).normalized())
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.4, "crit": true, "rad": 3.8})
			w._break_cracks(at.x, at.y, 1.6)
		"Bone Shield":
			for q in _friends(w, at, 6.0 * area):
				var bones := maxi(4, int(q["max_hp"] * (0.35 if q == p else 0.18) * m))
				q["bone"] = maxi(int(q.get("bone", 0)), bones); q["bone_t"] = 10.0 * long
			w.totems = w.totems.filter(func(t): return t["pid"] != pid or t.get("kind", "") != "bones") # one ring per hero
			_ground(w, pid, at, "bones", 10.0 * long, maxi(1, int(atk * 0.7)), 1.9 * area)
			w._spawn_float(p["x"], p["y"] - 0.5, "BONE SHIELD", "ok")
		"Soul Harvest":
			var got := 0
			for e in _around(w, at, 4.0 * area):
				_hit(w, p, e, int(atk * 1.4), (Vector2(e["x"], e["y"]) - at).normalized())
				w.slashes.append({"x": e["x"], "y": e["y"], "t": 0.3, "crit": false, "rad": 0.6, "bx": at.x, "by": at.y})
				got += 1
			if got > 0:
				for q in _friends(w, at, 6.0 * area): w._heal_hero(q, maxi(2, int(q["max_hp"] * (0.05 if q == p else 0.025) * m * mini(got, 10))))
		"Smite":
			var pr := _shot(w, pid, at, face, 10.0, int(atk * 2.0), 1.0, "")
			pr["col"] = "holy"
			var hurt: Dictionary = {}; var hr := 1.0
			for q in _friends(w, at, 7.0 * ha):
				var ratio := float(q["hp"]) / maxf(1.0, float(q["max_hp"]))
				if ratio < hr: hr = ratio; hurt = q
			if not hurt.is_empty(): w._heal_hero(hurt, maxi(2, int(hurt["max_hp"] * 0.07 * hm)))
		"Guardian Angel":
			for q in _friends(w, at, 9.0 * area): q["angel_t"] = 10.0 * long; q["ward_t"] = 10.0 * long; w._spawn_float(q["x"], q["y"] - 0.5, "ANGEL", "gold")
		"Bladestorm":
			_ground(w, pid, at, "storm", 3.0 * long, int(atk * 0.9), 1.9 * area)
		"Avatar of War":
			p["rage_t"] = 10.0 * long; p["guard_t"] = 10.0 * long
			w._spawn_float(p["x"], p["y"] - 0.6, "AVATAR OF WAR", "crit")
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.45, "crit": true, "rad": 3.0})
		"Shadow Dance":
			var done := {}; var from := at
			for jump in 5:
				var best: Dictionary = {}; var bd := 6.0
				for e in w.enemies:
					if done.has(e["id"]): continue
					var d := from.distance_to(Vector2(e["x"], e["y"]))
					if d < bd and w.has_los(from.x, from.y, e["x"], e["y"]): bd = d; best = e
				if best.is_empty(): break
				done[best["id"]] = true
				var to := Vector2(best["x"], best["y"])
				var stand := _reach(w, to, (from - to).normalized(), 0.8)
				w.slashes.append({"x": to.x, "y": to.y, "t": 0.25, "crit": true, "rad": 0.8, "bx": from.x, "by": from.y})
				_hit(w, p, best, int(atk * 3.0), (to - from).normalized())
				if w._can_stand(stand.x, stand.y): from = stand
			p["x"] = from.x; p["y"] = from.y; p["invuln"] = maxf(float(p["invuln"]), 0.6)
			if done.is_empty(): w._spawn_float(p["x"], p["y"] - 0.6, "NO TARGET", "dmg")
		"Death Mark":
			var best: Dictionary = {}; var bs := -1.0
			for e in w.enemies:
				var v := Vector2(e["x"], e["y"]) - at
				if v.length() > 7.0 or not w.has_los(at.x, at.y, e["x"], e["y"]): continue
				var s := face.dot(v.normalized()) * 2.0 - v.length() * 0.15
				if s > bs: bs = s; best = e
			if best.is_empty(): w._spawn_float(p["x"], p["y"] - 0.6, "NO TARGET", "dmg")
			else:
				w.slashes.append({"x": best["x"], "y": best["y"], "t": 0.5, "crit": true, "rad": 1.4, "bx": at.x, "by": at.y})
				w._spawn_float(best["x"], best["y"] - 0.9, "DEATH MARK", "crit")
				var bid = best["id"]; var bpos := Vector2(best["x"], best["y"])
				_hit(w, p, best, int(atk * 9.0), face)
				var alive := false
				for e in w.enemies:
					if e["id"] == bid: alive = true; w.envenom(e, p, 6.0 * long, 1.6 * m); break # it bleeds
				if not alive: # the mark bursts
					w.slashes.append({"x": bpos.x, "y": bpos.y, "t": 0.45, "crit": true, "rad": 2.6 * area})
					w._spawn_float(bpos.x, bpos.y - 0.6, "MARK BURST", "crit")
					for e in _around(w, bpos, 2.6 * area): w.envenom(e, p, 4.0, 0.8 * m); _hit(w, p, e, int(atk * 4.0), (Vector2(e["x"], e["y"]) - bpos).normalized())
		"Meteor":
			var spot := _reach(w, at, face, _aimed(p, 5.0, 6.5))
			w.slashes.append({"x": spot.x, "y": spot.y, "t": 0.5, "crit": true, "rad": 2.6, "fire": true})
			for e in _around(w, spot, 2.6 * area):
				w.ignite(e, p, 3.0, 0.5 * m)
				_hit(w, p, e, int(atk * 4.5), (Vector2(e["x"], e["y"]) - spot).normalized())
			w._break_cracks(spot.x, spot.y, 1.6)
			_ground(w, pid, spot, "fire", 10.0 * long, maxi(1, int(atk * 0.6)), 2.4 * area) # the crater burns
		"Blizzard":
			_ground(w, pid, _reach(w, at, face, _aimed(p, 3.0, 5.5)), "frost", 7.0 * long, maxi(1, int(atk * 0.9)), 3.2 * area)
		"Lay on Hands":
			var low: Dictionary = {}; var lr := 2.0
			for q in _friends(w, at, 7.0 * area):
				var r := float(q["hp"]) / maxf(1.0, float(q["max_hp"]))
				if r < lr: lr = r; low = q
			if not low.is_empty():
				for q in _friends(w, at, 7.0 * area):
					if q != low: w._heal_hero(q, maxi(2, int(q["max_hp"] * 0.3 * m)))
				w._heal_hero(low, int(low["max_hp"])); low["poison_t"] = 0.0; low["doom_t"] = 0.0
				w.slashes.append({"x": low["x"], "y": low["y"], "t": 0.45, "crit": false, "rad": 1.4, "heal": true})
				w._spawn_float(low["x"], low["y"] - 0.7, "LAY ON HANDS", "gold")
		"Last Stand":
			for q in _friends(w, at, 7.0 * area):
				q["guard_t"] = 8.0 * long; w._heal_hero(q, maxi(4, int(q["max_hp"] * 0.25 * m)))
				w._spawn_float(q["x"], q["y"] - 0.5, "LAST STAND", "gold")
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.45, "crit": false, "rad": 3.5, "heal": true})
		"Explosive Arrow":
			var pr := _shot(w, pid, at, face, 11.0, int(atk * 2.0), 1.1, "Longbow")
			pr["boom"] = 2.0 * area; pr["boom_dmg"] = int(atk * 3.6)
			pr["boom_fire"] = [5.0 * long, maxi(1, int(atk * 0.5)), 1.7 * area] # the ground keeps burning
		"Call of the Wild":
			for k in 3 + more: _minion(w, pid, at + face.rotated(PI * 0.5 + k * TAU / (3 + more)) * 0.8, "wolf", 20.0 * long, maxi(3, int(atk * 1.2)), 3 + more)
			w._spawn_float(p["x"], p["y"] - 0.6, "PACK CALL", "ok")
		"Chain Heal":
			var from := at; var done := {}
			for jump in 4 + more:
				var best: Dictionary = {}; var bd := 7.0 * ha; var br := 2.0
				for q in _friends(w, from, 7.0 * ha):
					if done.has(q["name"]): continue
					var r := float(q["hp"]) / maxf(1.0, float(q["max_hp"]))
					if r < br or (r == br and from.distance_to(Vector2(q["x"], q["y"])) < bd): br = r; bd = from.distance_to(Vector2(q["x"], q["y"])); best = q
				if best.is_empty(): break
				done[best["name"]] = true
				w._heal_hero(best, maxi(4, int(best["max_hp"] * 0.3 * hm))); best["ward_t"] = maxf(float(best.get("ward_t", 0.0)), 4.0 * long)
				var to := Vector2(best["x"], best["y"])
				w.slashes.append({"x": to.x, "y": to.y, "t": 0.35, "crit": false, "rad": 0.8, "bx": from.x, "by": from.y, "heal": true})
				from = to
		"Storm Totem":
			var tp := _reach(w, at, face, 0.8)
			w.totems.append({"kind": "stormt", "x": tp.x, "y": tp.y, "t": 12.0 * long, "cd": 0.3, "pid": pid, "dmg": int(atk * 1.6), "r": 5.0 * area})
		"Raise Archer":
			_minion(w, pid, _reach(w, at, face, 0.8), "archer", 30.0 * long, maxi(2, int(atk * 0.8)), 3 + more, m)
		"Bone Golem":
			_minion(w, pid, _reach(w, at, face, 1.0), "golem", 30.0 * long, maxi(4, int(atk * 1.8)), 1 + int(more > 1), m)
			w._spawn_float(p["x"], p["y"] - 0.6, "BONE GOLEM", "ok")
		"Summon Demon":
			_minion(w, pid, _reach(w, at, face, 1.0), "demon", 20.0 * long, maxi(12, int(atk * 5.2)), 1 + int(more > 1), m)
			w.slashes.append({"x": at.x + face.x, "y": at.y + face.y, "t": 0.5, "crit": true, "rad": 1.8, "fire": true})
			w._spawn_float(p["x"], p["y"] - 0.6, "DEMON SUMMONED", "crit")
		"Holy Nova":
			for e in _around(w, at, 3.2 * area): _hit(w, p, e, int(atk * 2.2), (Vector2(e["x"], e["y"]) - at).normalized())
			for q in _friends(w, at, 5.0 * ha): w._heal_hero(q, maxi(3, int(q["max_hp"] * 0.15 * hm)))
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.4, "crit": false, "rad": 5.0 * ha, "heal": true})
		"Divine Hymn":
			for q in _friends(w, at, 10.0 * ha):
				w._heal_hero(q, maxi(6, int(q["max_hp"] * 0.5 * hm))); q["invuln"] = maxf(float(q["invuln"]), 2.5 * long); q["rage_t"] = maxf(float(q.get("rage_t", 0.0)), 8.0 * long)
				q["poison_t"] = 0.0; q["slow_t"] = 0.0; q["doom_t"] = 0.0
				w._spawn_float(q["x"], q["y"] - 0.5, "HYMN", "gold")
			w.slashes.append({"x": at.x, "y": at.y, "t": 0.6, "crit": false, "rad": 10.0 * ha, "heal": true})
	pass
	p["spell_n"] = int(p.get("spell_n", 0)) + 1; p["spell_last"] = i

# ---------------------------------------------------------------- helpers

## A minion of the hero: kinds skel, archer, golem, wolf, demon (world.gd _tick_skeleton runs them)
static func _minion(w, pid: String, at: Vector2, mk: String, life: float, dmg: int, most: int, pw := 1.0) -> void:
	var mine: Array = w.totems.filter(func(t): return t["pid"] == pid and t.get("kind", "") == "skel" and str(t.get("mk", "skel")) == mk and not t.get("merc", false))
	while mine.size() >= most: w.totems.erase(mine.pop_front())
	if not w._can_stand(at.x, at.y): at = Vector2(w.players[pid]["x"], w.players[pid]["y"])
	w.totems.append(w.minion_body(w.players[pid], mk, pw, {"kind": "skel", "mk": mk, "x": at.x, "y": at.y, "t": life, "life": life, "cd": 0.4, "hit_t": 0.0, "pid": pid, "dmg": dmg}))
	w.slashes.append({"x": at.x, "y": at.y, "t": 0.3, "crit": false, "rad": 0.9})

static func _ground(w, pid: String, at: Vector2, kind: String, life: float, dmg: int, rad: float) -> Dictionary:
	var g := {"kind": kind, "x": at.x, "y": at.y, "t": life, "life": life, "cd": 0.0, "pid": pid, "dmg": dmg, "r": rad}
	w.totems.append(g)
	return g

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
## 5.25.0: Array.find looks the monster up in native code (each id is unique, so only this very monster
## matches). The old loop read every monster's id in script, for every hit of every area spell.
static func _hit(w, p: Dictionary, e: Dictionary, dmg: int, kb: Vector2) -> void:
	var k: int = w.enemies.find(e)
	if k >= 0: w._hit_enemy(p, k, maxi(1, dmg), true, kb)

static func _stun(e: Dictionary, t: float, ice := false) -> void:
	if str(e.get("ai", "")) == "boss": t *= 0.3
	if e.get("iron", false): t *= 0.5 # Sigil of Iron
	e["stun_t"] = maxf(float(e.get("stun_t", 0.0)), t)
	e["ice"] = ice

static func _slow(e: Dictionary, t: float) -> void:
	if e.get("iron", false): t *= 0.5 # Sigil of Iron
	e["slow_t"] = maxf(float(e.get("slow_t", 0.0)), t)

## How far a spell lands: on the mouse cursor, up to far. Without a mouse, always at dist.
static func _aimed(p: Dictionary, dist: float, far := 0.0) -> float:
	var d := float(p.get("aim_d", 0.0))
	return clampf(d, 0.5, maxf(dist, far)) if d > 0.0 else dist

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
	var p: Dictionary = w.players.get(pid, {})
	spd *= Attrs.mult(p, "pspd")
	if not pierce and Attrs.rank(p, "mpierce") > 0 and w.rng.randf() * 100.0 < Attrs.val(p, "mpierce"): pierce = true
	var twice: bool = Attrs.rank(p, "count") > 0 and w.rng.randf() * 100.0 < Attrs.val(p, "count")
	var pr := {"x": at.x + dir.x * 0.4, "y": at.y + dir.y * 0.4, "vx": dir.x * spd, "vy": dir.y * spd, "dmg": maxi(1, dmg),
		"t": life, "from_player": true, "pid": pid, "col": "arc", "crit": true, "wt": wt}
	if pierce: pr["pierce"] = true; pr["hit"] = []
	if twice: pr["mc"] = true # Multicast: twinned by _multicast once the spell has set it up
	w.projectiles.append(pr)
	return pr

## Multicast (6.4.0): every bolt a spell marked gets a twin a little to the side, with all the spell put on it
static func _multicast(w) -> void:
	var twins: Array = []
	for pr in w.projectiles:
		if not pr.has("mc"): continue
		pr.erase("mc")
		var two: Dictionary = pr.duplicate(true)
		var v := Vector2(float(pr["vx"]), float(pr["vy"])).rotated(0.16)
		two["vx"] = v.x; two["vy"] = v.y
		if two.has("hit"): two["hit"] = []
		twins.append(two)
	w.projectiles.append_array(twins)
