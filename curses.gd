extends RefCounted
# Curse Sigils (5.15.0): every sanctuary from floor 10 shows three sigils. The door key next to one binds
# its curse to the party until the next sanctuary, ten floors of real pain. Take none, one, two or all three.
# While a curse holds, gold, XP and drops are much richer; reaching the next sanctuary alive pays a Tribute
# (one strong piece per curse for every hero, a Soul Ember for all three) and lifts the curses.
# The first ten floors are never cursed: the first sigils stand in the sanctuary of floor 10.
# Items are {"k": "K", "ck": key, "x", "y"}; the run keeps World.curses = {key: 1} and World.curse_won.

## key: [name, what it does, glyph of hud_fx.gd]
const LIST := {
	"tyrant": ["Sigil of the Tyrant", "Bosses have 300% more life and deal 300% more damage", "crown"],
	"horde": ["Sigil of the Horde", "Ten times as many monsters", "swarm"],
	"iron": ["Sigil of Iron", "Monsters have 200% more life", "iron"],
	"fury": ["Sigil of Fury", "Monsters deal 150% more damage", "sword"],
	"chosen": ["Sigil of the Chosen", "Every monster is an elite", "star"],
	"famine": ["Sigil of Famine", "Potions heal 75% less and life never regenerates", "flask"],
	"haste": ["Sigil of Haste", "Monsters move 50% faster", "haste"],
	"gloom": ["Sigil of Gloom", "Every floor is dark and your sight is halved", "eye"],
	"embers": ["Sigil of Embers", "Every slain monster bursts into flame", "flame"],
	"reaper": ["Sigil of the Reaper", "The Reaper hunts every floor and comes twice as soon", "hourglass"],
}
const KEYS := ["tyrant", "horde", "iron", "fury", "chosen", "famine", "haste", "gloom", "embers", "reaper"]
const FROM := 10
const COL := Color(0.72, 0.30, 1.0)
const REACH := 1.4
## While cursed, per curse held
const GOLD_PER := 0.75
const DROP_PER := 0.60
const LUCK_PER := 30.0
## The Horde pays each monster this much, ten times as many of them still pay three times as much
const HORDE_PAY := 0.3
const HORDE_X := 10.0
## Monsters on one floor never go past this, whatever the Horde says (the game must stay smooth)
const HORDE_CAP := 900

static func has(w, key: String) -> bool:
	return w.curses is Dictionary and w.curses.has(key)

## How many curses hold the party right now (0 to 3)
static func heat(w) -> int:
	return w.curses.size() if w.curses is Dictionary else 0

## The floor where the curses of this stretch lift: the next sanctuary
static func until(w) -> int:
	return int(w.floor_num / 10) * 10 + 10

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
	return 0.25 if has(w, "famine") else 1.0

static func no_regen(w) -> bool:
	return has(w, "famine")

## Sight of a hero under Gloom
static func sight(w, v: int) -> int:
	return maxi(2, int(v / 2)) if has(w, "gloom") else v

## Reaper on every floor, and sooner. The Horde gives it longer, there is ten times as much to cut through
static func reaper_on(w) -> bool:
	return has(w, "reaper")

static func reaper_mult(w) -> float:
	return (0.5 if has(w, "reaper") else 1.0) * (2.5 if has(w, "horde") else 1.0)

## A new monster of a cursed floor
static func on_spawn(w, e: Dictionary, boss: bool) -> void:
	if heat(w) <= 0 or w.is_safe: return
	var life := (3.0 if has(w, "iron") else 1.0) * (4.0 if boss and has(w, "tyrant") else 1.0)
	if life > 1.0:
		e["max_hp"] = int(float(e["max_hp"]) * life); e["hp"] = e["max_hp"]
	var dmg := (2.5 if has(w, "fury") else 1.0) * (4.0 if boss and has(w, "tyrant") else 1.0)
	if dmg > 1.0: e["atk"] = int(round(float(e["atk"]) * dmg))
	if has(w, "haste") and e.has("spd"): e["spd"] = float(e["spd"]) * 1.5

## A monster died: Embers always leaves fire where it fell
static func on_death(w, e: Dictionary) -> void:
	if not has(w, "embers") or e.get("minion", false): return
	w._add_zone(Vector2(e["x"], e["y"]), 1.2, 2.2, maxi(1, int(e["atk"])))

## Three sigils in the sanctuary, from the run's seed
static func place(w) -> void:
	if not w.is_safe or w.floor_num < FROM or w.mode == "DAILY": return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 7919 + w.floor_num * 104729
	var pool: Array = KEYS.duplicate()
	for i in pool.size(): # shuffle with the seed
		var j := lr.randi_range(i, pool.size() - 1)
		var t = pool[i]; pool[i] = pool[j]; pool[j] = t
	var cx := int(w.w / 2); var y := 3
	for i in 3:
		w.items.append({"k": "K", "ck": pool[i], "x": cx + (i - 1) * 4 + 0.5, "y": y + 0.5})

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
	if not w.curses is Dictionary: w.curses = {}
	w.curses[k] = 1
	w.items.erase(it)
	w.stat_add(p, "curses", 1)
	w.log_line = "" # every screen plays the CURSE BOUND banner (hud_fx.gd)
	return true

## A sanctuary: the curses of the last ten floors lift, and the party is paid for surviving them
static func tribute(w) -> void:
	var n := heat(w)
	if n <= 0: return
	w.curse_won += n
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]
		w._drop_at = Vector2(p["x"], p["y"])
		for _i in n: w._roll_gear_drop(p, "boss")
		var g := int((300 + w.floor_num * 90) * n)
		p["gold"] = int(p["gold"]) + g
		if n >= 3: w.ember_out.append([pid, 1, "Three curses survived to floor %d" % w.floor_num, "curse"])
	w._drop_at = Vector2.INF
	w.log_line = "The curses lift. Tribute paid for %d curse%s" % [n, "" if n == 1 else "s"]
	w.curses = {}

## Short rules of a curse for tooltips
static func lines(k: String) -> Array:
	return [str(LIST[k][1])]
