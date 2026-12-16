extends RefCounted
# Curse Sigils (5.16.0): every sanctuary from floor 10 shows five sigils. Three are Void sigils (dark, a skull
# over the circle) that make the monsters monstrous; two are Red sigils that weaken the heroes. The door key
# next to one binds its curse to the party until the next sanctuary, ten floors of real pain. Take any.
# While a curse holds, gold, XP and drops are much richer; reaching the next sanctuary alive pays a Tribute
# (two strong pieces per curse for every hero, a Soul Ember from two curses on, two for all five) and lifts them.
# The first ten floors are never cursed: the first sigils stand in the sanctuary of floor 10.
# Items are {"k": "K", "ck": key, "x", "y"}; the run keeps World.curses = {key: 1} and World.curse_won.

## key: [name, what it does, glyph of hud_fx.gd, tier]
const LIST := {
	"tyrant": ["Sigil of the Tyrant", "Three bosses on every floor, with 1400% more life and 2400% more damage", "crown", "void"],
	"horde": ["Sigil of the Horde", "Ten times as many monsters, the slain rise again after 8 seconds until the stairs open, and the risen come back 50% stronger", "swarm", "void"],
	"iron": ["Sigil of Iron", "Monsters have 1400% more life, never take critical hits and shrug off half of every stun and slow", "iron", "void"],
	"fury": ["Sigil of Fury", "Monsters deal 800% more damage and every blow bleeds you for 60% more over 3 seconds", "sword", "void"],
	"chosen": ["Sigil of the Chosen", "Every monster is an elite with four affixes and twice the life", "star", "void"],
	"haste": ["Sigil of Haste", "Monsters move and attack two and a half times as fast", "haste", "void"],
	"embers": ["Sigil of Embers", "Slain monsters burst into flame and explode for 35% of your life in a wider blast", "flame", "void"],
	"splitter": ["Sigil of the Splitter", "Every monster splits in two when it dies, three times over, and the halves keep 60% of the life and 90% of the damage", "split", "void"],
	"vengeance": ["Sigil of Vengeance", "Every death makes the monsters nearby 100% stronger, up to twenty times", "rage", "void"],
	"brittle": ["Sigil of Brittle Bones", "Monsters land critical hits 35% of the time, for eight times the damage", "crack", "void"],
	"famine": ["Sigil of Famine", "Potions do nothing, life never regenerates and life steal is gone", "flask", "red"],
	"gloom": ["Sigil of Gloom", "Every floor is dark, you see one tile and the map is gone", "eye", "red"],
	"sloth": ["Sigil of Sloth", "You move 55% slower and cannot dash or run", "anchor", "red"],
	"ruin": ["Sigil of Ruin", "Your gear is worth only 30%", "broken", "red"],
	"betrayal": ["Sigil of Betrayal", "Your pet, mercenaries and summons leave you, and the monsters gain 50% more life", "dagger", "red"],
	# 5.21.0 the two dark wishes at the bottom of the sanctuary (Hard and Endless only), see WISH_KEYS
	"deathwish": ["Death Wish", "Three bosses on every floor, their blows ignore your armor, dodge and block", "horns", "wish"],
	"lifeless": ["Lifeless Void", "Three bosses on every floor, their blows ignore your armor, dodge and block", "abyss", "wish"],
}
## 5.21.0: the dark wishes. They stand apart at the bottom of every sanctuary of Hard and Endless and pay
## no gold, XP, drops or Tribute. What they pay: each one taken adds WISH_STEP to the chance that a stretch
## is Hell (from floor 51, Death Wish) or the Void (from floor 81, Lifeless Void), for the rest of the run,
## and it stacks. Never past WISH_CAP, so it is never certain. Their pain lasts to the next sanctuary.
const WISH_KEYS := ["deathwish", "lifeless"]
const WISH_STEP := 0.10
const WISH_CAP := 0.95
const WISH_MODES := ["HARD", "ENDLESS"]
const WISH_HELL := Color(1.0, 0.26, 0.1)
const WISH_ABYSS := Color(0.66, 0.24, 1.0)
const WISH_NOTE := "Only spell buffs, yours or a friend's, still shield you from them"
const BOUND_PREFIX := "Deathbound " ## the bosses a wish brings, their blows ignore every defense
## Multiplayer: binding any sigil asks the party first, the yes must outnumber the no
const VOTE_T := 20.0
const VOID_KEYS := ["tyrant", "horde", "iron", "fury", "chosen", "haste", "embers", "splitter", "vengeance", "brittle"]
const RED_KEYS := ["famine", "gloom", "sloth", "ruin", "betrayal"]
const KEYS := VOID_KEYS + RED_KEYS
const VOID_N := 3 ## Void sigils in a sanctuary
const RED_N := 2 ## Red sigils in a sanctuary
const FROM := 10
const COL := Color(0.58, 0.30, 1.0) ## the Void: a dark violet glow
const VOID_DARK := Color(0.05, 0.0, 0.1)
const RED := Color(1.0, 0.22, 0.18)
const REACH := 1.4
## While cursed, per curse held
const GOLD_PER := 0.75 ## 5.20.2: was 1.5, four curses paid +600%, too much
const DROP_PER := 0.6 ## 5.20.2: was 1.2
const LUCK_PER := 30.0
const TRIBUTE_PIECES := 2 ## strong pieces per curse for every hero
## The Horde pays each monster this much, ten times as many of them still pay three times as much
const HORDE_PAY := 0.3
const HORDE_X := 10.0
const HORDE_RISE := 8.0 ## seconds before a slain monster of the Horde rises again
## Monsters on one floor never go past this, whatever the Horde or the Splitter say (the game must stay smooth)
const HORDE_CAP := 900
const TYRANT_HP := 15.0
const TYRANT_ATK := 25.0
const TYRANT_BOSSES := 3
const IRON_HP := 15.0
const FURY_ATK := 9.0
const BLEED := 0.6 ## share of a Fury blow that bleeds out over BLEED_T seconds
const BLEED_T := 3.0
const HASTE := 2.5
const EMBER_BLAST := 0.35 ## share of the max life an exploding corpse takes
const EMBER_R := 2.2
const SPLIT_GEN := 3 ## a monster splits, its halves split once more
const SPLIT_HP := 0.6
const SPLIT_ATK := 0.9
const VENGE_R := 4.0
const VENGE_STEP := 1.0
const VENGE_MAX := 20.0 ## never more than twenty times its own damage
const BRITTLE_CH := 0.35
const BRITTLE_X := 8.0
const SLOTH := 0.45
const RUIN := 0.3
const GLOOM_SIGHT := 1
## 5.19.0: curses stack. Every curse held makes every monster of the stretch this much tougher on top
const HEAT_HP := 0.6
const HEAT_ATK := 0.4
const CHOSEN_HP := 2.0
const BETRAY_HP := 1.5
const RISEN := 1.5 ## a monster the Horde raises again

static func has(w, key: String) -> bool:
	return w.curses is Dictionary and w.curses.has(key)

static func is_void(k: String) -> bool:
	return LIST.has(k) and str(LIST[k][3]) == "void"

static func is_wish(k: String) -> bool:
	return k in WISH_KEYS

## The colour of a sigil: the Void ones glow dark violet, the Red ones blood red, the wishes their own
static func col(k: String) -> Color:
	if k == "deathwish": return WISH_HELL
	if k == "lifeless": return WISH_ABYSS
	return COL if is_void(k) else RED

## How many curses hold the party right now (0 to 5). The wishes do not count: they pay nothing
static func heat(w) -> int:
	if not w.curses is Dictionary: return 0
	var n := 0
	for k in w.curses.keys():
		if not str(k) in WISH_KEYS: n += 1
	return n

## A wish holds this stretch: three bosses that ignore defenses
static func wish_on(w) -> bool:
	return (has(w, "deathwish") or has(w, "lifeless")) and not w.is_safe

## Chance of Hell / the Void per stretch with the wishes taken so far
static func hell_chance(w, base: float) -> float:
	return minf(WISH_CAP, base + int(w.hell_wish) * WISH_STEP) if int(w.hell_wish) > 0 else base

static func void_chance(w, base: float) -> float:
	return minf(WISH_CAP, base + int(w.void_wish) * WISH_STEP) if int(w.void_wish) > 0 else base

## The floor where the curses of this stretch lift: the next sanctuary
static func until(w) -> int:
	return int(w.floor_num / 10) * 10 + 10

## Old saves and old hosts may hold curses that are gone (the Reaper): drop them
static func clean(cur) -> Dictionary:
	var out := {}
	if cur is Dictionary:
		for k in cur.keys():
			if LIST.has(str(k)): out[str(k)] = 1
	return out

static func _pay(w) -> float:
	return HORDE_PAY if has(w, "horde") else 1.0

static func gold_mult(w) -> float:
	return (1.0 + heat(w) * GOLD_PER) * _pay(w)

static func xp_mult(w) -> float:
	return gold_mult(w)

static func drop_mult(w) -> float:
	return (1.0 + heat(w) * DROP_PER) * _pay(w)

static func luck(w) -> float:
	return heat(w) * LUCK_PER

static func elite_bonus(w) -> float:
	return 1.0 if has(w, "chosen") else 0.0

static func horde_mult(w) -> float:
	return HORDE_X if has(w, "horde") else 1.0

static func heal_mult(w) -> float:
	return 1.0

## Famine: potions do nothing at all
static func no_potions(w) -> bool:
	return has(w, "famine") and not w.is_safe

static func no_regen(w) -> bool:
	return has(w, "famine")

static func no_leech(w) -> bool:
	return has(w, "famine") and not w.is_safe

## Sight of a hero under Gloom
static func sight(w, v: int) -> int:
	return mini(v, GLOOM_SIGHT) if has(w, "gloom") and not w.is_safe else v

static func no_map(w) -> bool:
	return has(w, "gloom") and not w.is_safe

static func speed_mult(w) -> float:
	return SLOTH if has(w, "sloth") and not w.is_safe else 1.0

static func no_dash(w) -> bool:
	return has(w, "sloth") and not w.is_safe

## Ruin: what the worn gear gives is halved
static func gear_mult(w) -> float:
	return RUIN if has(w, "ruin") and not w.is_safe else 1.0

static func no_crit(w) -> bool:
	return has(w, "iron") and not w.is_safe

## How fast the monsters get their next blow ready
static func attack_rate(w) -> float:
	return HASTE if has(w, "haste") and not w.is_safe else 1.0

## The Tyrant: how many bosses wait on this floor (0 = the floor decides)
static func bosses(w) -> int:
	return TYRANT_BOSSES if (has(w, "tyrant") or has(w, "deathwish") or has(w, "lifeless")) and not w.is_safe else 0

## A new monster of a cursed floor
static func on_spawn(w, e: Dictionary, boss: bool) -> void:
	if boss and wish_on(w) and not e.get("dw", false):
		e["dw"] = true; e["name"] = BOUND_PREFIX + str(e["name"])
	if heat(w) <= 0 or w.is_safe: return
	var hh := float(heat(w))
	var life := (IRON_HP if has(w, "iron") else 1.0) * (TYRANT_HP if boss and has(w, "tyrant") else 1.0) * (1.0 + hh * HEAT_HP)
	if has(w, "chosen"): life *= CHOSEN_HP
	if has(w, "betrayal"): life *= BETRAY_HP
	if life > 1.0:
		e["max_hp"] = int(float(e["max_hp"]) * life); e["hp"] = e["max_hp"]
	var dmg := (FURY_ATK if has(w, "fury") else 1.0) * (TYRANT_ATK if boss and has(w, "tyrant") else 1.0) * (1.0 + hh * HEAT_ATK)
	if has(w, "iron"): e["iron"] = true
	if dmg > 1.0: e["atk"] = int(round(float(e["atk"]) * dmg))
	if has(w, "haste") and e.has("spd"): e["spd"] = float(e["spd"]) * HASTE
	if has(w, "chosen") and not boss and not e.get("minion", false) and str(e.get("affix", "")) == "":
		var a0: String = w.AFFIXES[w.rng.randi() % w.AFFIXES.size()] # every single one is an elite
		e["affix"] = a0; e["name"] = a0 + " " + str(e["name"])
		if a0 == "Shielded": e["shd"] = maxi(1, int(int(e["max_hp"]) * 0.3))
		if a0 == "Swift": e["spd"] = float(e["spd"]) * 1.25
	if has(w, "chosen") and not boss and str(e.get("affix", "")) != "":
		var pool: Array = w.AFFIXES.duplicate()
		pool.erase(str(e["affix"])); pool.erase(str(e.get("affix2", "")))
		for slot in ["affix2", "affix3", "affix4"]:
			if str(e.get(slot, "")) != "" or pool.is_empty(): continue
			var a: String = pool[w.rng.randi() % pool.size()]
			pool.erase(a)
			e[slot] = a
			e["name"] = a + " " + str(e["name"])
			if a == "Shielded": e["shd"] = maxi(1, int(int(e["max_hp"]) * 0.3))
			if a == "Swift": e["spd"] = float(e["spd"]) * 1.25

## A monster died
static func on_death(w, e: Dictionary) -> void:
	if heat(w) <= 0 or w.is_safe or e.get("minion", false): return
	var at := Vector2(e["x"], e["y"])
	if has(w, "embers"):
		w._add_zone(at, 1.2, 2.2, maxi(1, int(e["atk"])))
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]
			if not p["alive"] or float(p["invuln"]) > 0.0: continue
			if at.distance_to(Vector2(p["x"], p["y"])) < EMBER_R:
				w._true_damage(p, EMBER_BLAST, "an exploding corpse")
				p["invuln"] = 0.3
		w.slashes.append({"x": at.x, "y": at.y, "t": 0.35, "crit": true, "rad": EMBER_R, "fire": true})
	if has(w, "vengeance"):
		for o in w.enemies:
			if is_same(o, e) or int(o["hp"]) <= 0: continue
			if absf(float(o["x"]) - at.x) > VENGE_R or at.distance_to(Vector2(o["x"], o["y"])) > VENGE_R: continue
			var base := int(o.get("atk0", o["atk"]))
			o["atk0"] = base
			o["vg"] = minf(VENGE_MAX, float(o.get("vg", 1.0)) + VENGE_STEP)
			o["atk"] = int(round(base * float(o["vg"])))
	if has(w, "splitter") and e["k"] != "B" and int(e.get("sg", 0)) < SPLIT_GEN:
		for i in 2:
			if w.enemies.size() >= HORDE_CAP: break
			var c: Dictionary = e.duplicate(true)
			c["id"] = w._next_eid; w._next_eid += 1
			c["sg"] = int(e.get("sg", 0)) + 1
			c["split"] = true # the Splitter affix never splits these again
			c["max_hp"] = maxi(1, int(int(e["max_hp"]) * SPLIT_HP)); c["hp"] = c["max_hp"]
			var a0 := int(e.get("atk0", e["atk"]))
			c["atk"] = maxi(1, int(round(a0 * SPLIT_ATK))); c.erase("atk0"); c.erase("vg")
			c["shd"] = 0; c["flash"] = 0.0; c["cd"] = 0.6; c["state"] = "CHASE"
			var off := Vector2(0.35 if i == 0 else -0.35, 0.0)
			if w._can_stand(at.x + off.x, at.y): c["x"] = at.x + off.x
			w.enemies.append(c)
		w._spawn_float(at.x, at.y - 0.5, "SPLIT!", "err")
	if has(w, "horde") and e["k"] != "B" and int(e.get("sg", 0)) == 0 and not floor_open(w):
		w.curse_q.append({"k": str(e["k"]), "t": float(w.time_s) + HORDE_RISE})

static func floor_open(w) -> bool:
	return w.floor_kills >= w.need_kills and not w.boss_alive()

## Every tick of the host: the Horde rises again, Fury bleeds, Betrayal sends the helpers away
static func tick(w, dt: float) -> void:
	if heat(w) <= 0 or w.is_safe:
		if not w.curse_q.is_empty(): w.curse_q.clear()
		return
	if has(w, "fury"):
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]
			if float(p.get("bld_t", 0.0)) <= 0.0 or not p["alive"]: continue
			p["bld_t"] = float(p["bld_t"]) - dt
			p["bld_acc"] = float(p.get("bld_acc", 0.0)) + float(p.get("bld_d", 0.0)) * dt
			if float(p["bld_acc"]) >= 1.0:
				var n := int(p["bld_acc"])
				p["bld_acc"] = float(p["bld_acc"]) - n
				p["hp"] = int(p["hp"]) - n; p["flash"] = 0.1
				if int(p["hp"]) <= 0:
					if w._dbg_save(p) or w._eternal_save(p): continue
					p["hp"] = 0; p["alive"] = false; p["bld_t"] = 0.0
					w.log_line = "%s bled out" % p["name"]
	if has(w, "horde") and not w.curse_q.is_empty():
		if floor_open(w):
			w.curse_q.clear()
		else:
			var keep: Array = []
			for q in w.curse_q:
				if float(q["t"]) > float(w.time_s) or w.enemies.size() >= HORDE_CAP: keep.append(q); continue
				var spot := _far_spot(w)
				if spot.x < 0: keep.append(q); continue
				w._spawn_enemy(spot, false, str(q["k"]))
				var r: Dictionary = w.enemies[-1] # back from the dead, and angrier
				r["max_hp"] = int(float(r["max_hp"]) * RISEN); r["hp"] = r["max_hp"]; r["atk"] = int(round(float(r["atk"]) * RISEN))
			w.curse_q = keep
	if has(w, "betrayal"): send_away(w)

## A floor tile away from every living hero, (-1, -1) when none was found
static func _far_spot(w) -> Vector2i:
	for _t in 24:
		var c := Vector2i(w.rng.randi_range(1, w.w - 2), w.rng.randi_range(1, w.h - 2))
		if w._tile(c.x, c.y) != ".": continue
		var ok := true
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]
			if p["alive"] and Vector2(p["x"], p["y"]).distance_to(Vector2(c.x + 0.5, c.y + 0.5)) < 8.0: ok = false; break
		if ok: return c
	return Vector2i(-1, -1)

## A blow of a monster on a hero, before armor. Brittle may make it a crit, Fury makes it bleed
static func blow(w, p: Dictionary, raw: int) -> int:
	if heat(w) <= 0 or w.is_safe: return raw
	if has(w, "brittle") and w.rng.randf() < BRITTLE_CH:
		raw = int(round(raw * BRITTLE_X))
		w._spawn_float(p["x"], p["y"] - 0.7, "CRUSHED!", "crit")
	return raw

static func bleed(w, p: Dictionary, dmg: int) -> void:
	if not has(w, "fury") or w.is_safe or dmg <= 0: return
	var d := dmg * BLEED / BLEED_T
	if float(p.get("bld_t", 0.0)) > 0.0: d += float(p.get("bld_d", 0.0)) * float(p["bld_t"]) / BLEED_T # the old wound keeps bleeding
	p["bld_t"] = BLEED_T; p["bld_d"] = d

## Betrayal: summons, mercenaries and the pet leave until the curse lifts. Mercenaries wait to come back
static func send_away(w) -> void:
	for i in range(w.totems.size() - 1, -1, -1):
		var t: Dictionary = w.totems[i]
		if str(t.get("kind", "")) != "skel": continue
		if t.get("merc", false) and w.betrayed.size() < 12: w.betrayed.append(t)
		w.totems.remove_at(i)
	for pid in w.pets.keys():
		var pet: Dictionary = w.pets[pid]
		if not (pet.get("c", {}) as Dictionary).is_empty() and w.players.has(pid):
			if not w.Loot.give(w, w.players[pid], pet["c"]): w.Loot.put_back(w, pid, w.players[pid], pet["c"]) # what it carried is not lost
	w.pets.clear()

static func pets_away(w) -> bool:
	return has(w, "betrayal") and not w.is_safe

## Three Void sigils and two Red ones in the sanctuary, from the run's seed: Red, Void, Void, Void, Red.
## In Hard and Endless the two wishes stand apart in the bottom corners
static func place(w) -> void:
	if not w.is_safe or w.floor_num < FROM or w.mode == "DAILY": return
	if w.mode in WISH_MODES:
		var by := int(w.h) - 4
		for i in WISH_KEYS.size():
			w.items.append({"k": "K", "ck": WISH_KEYS[i], "x": (int(w.mkt_w) + 4 if i == 0 else int(w.w) - 4) + 0.5, "y": by + 0.5})
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 7919 + w.floor_num * 104729
	var vp := _shuffled(VOID_KEYS, lr)
	var rp := _shuffled(RED_KEYS, lr)
	var row: Array = [rp[0], vp[0], vp[1], vp[2], rp[1]]
	var cx: int = w.sanct_cx(); var y := 3
	for i in row.size():
		w.items.append({"k": "K", "ck": row[i], "x": cx + (i - 2) * 4 + 0.5, "y": y + 0.5})

static func _shuffled(keys: Array, lr: RandomNumberGenerator) -> Array:
	var pool: Array = keys.duplicate()
	for i in pool.size():
		var j := lr.randi_range(i, pool.size() - 1)
		var t = pool[i]; pool[i] = pool[j]; pool[j] = t
	return pool

static func near(w, p: Dictionary) -> Dictionary:
	for it in w.items:
		if it["k"] == "K" and Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < REACH: return it
	return {}

## Door key next to a sigil: its curse binds the party until the next sanctuary
static func use(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	var it := near(w, p)
	if it.is_empty(): return false
	var k := str(it.get("ck", ""))
	if not LIST.has(k): return false
	if not w.curse_vote.is_empty():
		w.log_line = "The party is still voting on %s" % str(LIST.get(str(w.curse_vote.get("k", "")), ["a sigil"])[0])
		return true
	if w.players.size() > 1: # the party decides
		w.curse_vote = {"k": k, "by": pid, "nm": str(p.get("name", "A hero")), "yes": [pid], "no": [], "end": float(w.time_s) + VOTE_T}
		w.log_line = "%s wants to bind %s. Vote yes or no" % [str(p.get("name", "A hero")), str(LIST[k][0])]
		_vote_check(w)
		return true
	bind(w, pid, it)
	return true

## The curse takes hold: the sigil goes, a wish raises its chance for the rest of the run
static func bind(w, pid: String, it: Dictionary) -> void:
	var k := str(it.get("ck", ""))
	if not w.curses is Dictionary: w.curses = {}
	w.curses[k] = 1
	w.items.erase(it)
	if k == "deathwish": w.hell_wish = int(w.hell_wish) + 1
	elif k == "lifeless": w.void_wish = int(w.void_wish) + 1
	if w.players.has(pid): w.stat_add(w.players[pid], "curses", 1)
	w.log_line = "" # every screen plays the CURSE BOUND banner (hud_fx.gd)

## A hero's vote (the one who asked already said yes). One vote each
static func vote(w, pid: String, yes: bool) -> void:
	var v: Dictionary = w.curse_vote
	if v.is_empty() or not w.players.has(pid) or pid in v["yes"] or pid in v["no"]: return
	(v["yes"] if yes else v["no"]).append(pid)
	_vote_check(w)

## Host, every tick: a vote ends when the answer can no longer change or its time is up
static func vote_tick(w) -> void:
	if w.curse_vote.is_empty(): return
	if not w.is_safe: w.curse_vote = {}; return
	_vote_check(w)

static func _vote_check(w) -> void:
	var v: Dictionary = w.curse_vote
	var y := 0; var n := 0
	for q in v["yes"]:
		if w.players.has(q): y += 1
	for q in v["no"]:
		if w.players.has(q): n += 1
	var left := maxi(0, w.players.size() - y - n)
	var ok: bool
	if y > n + left: ok = true # even if the rest say no, the yes wins
	elif y + left <= n: ok = false # even if the rest say yes, it cannot pass
	elif float(w.time_s) >= float(v["end"]): ok = y > n # time is up: the votes cast decide
	else: return
	var k := str(v["k"])
	w.curse_vote = {}
	w.vote_out = {"k": k, "ok": ok, "y": y, "n": n, "t": float(w.time_s)}
	var it := {}
	for o in w.items:
		if o["k"] == "K" and str(o.get("ck", "")) == k: it = o; break
	if ok and not it.is_empty():
		bind(w, str(v["by"]), it)
	else:
		w.log_line = "The party refused %s, %d yes and %d no" % [str(LIST[k][0]), y, n]

## Soul Embers the Tribute pays every hero for n curses
static func embers_for(n: int) -> int:
	return 2 if n >= VOID_N + RED_N else (1 if n >= 2 else 0)

## A sanctuary: the curses of the last ten floors lift, and the party is paid for surviving them
static func tribute(w) -> void:
	var n := heat(w)
	w.curse_q.clear()
	_bring_back(w)
	if n <= 0: # only wishes, or nothing: they lift without pay
		w.curses = {}
		return
	w.curse_won += n
	var em := embers_for(n)
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]
		w._drop_at = Vector2(p["x"], p["y"])
		for _i in n * TRIBUTE_PIECES: w._roll_gear_drop(p, "boss")
		var g := int((300 + w.floor_num * 90) * n)
		p["gold"] = int(p["gold"]) + g
		if em > 0: w.ember_out.append([pid, em, "%d curses survived to floor %d" % [n, w.floor_num], "curse"])
	w._drop_at = Vector2.INF
	w.log_line = "The curses lift. Tribute paid for %d curse%s" % [n, "" if n == 1 else "s"]
	w.curses = {}

## The mercenaries Betrayal sent away come back to their heroes
static func _bring_back(w) -> void:
	for t in w.betrayed:
		if not w.players.has(t["pid"]) or w.floor_num > int(t.get("until", 999999)): continue
		var p: Dictionary = w.players[t["pid"]]
		t["x"] = float(p["x"]) + 0.8; t["y"] = float(p["y"]) + 0.6
		w.totems.append(t)
	w.betrayed.clear()

## Short rules of a curse for tooltips
static func lines(k: String) -> Array:
	return [str(LIST[k][1])]
