extends RefCounted
# Curse Sigils: every sanctuary from floor 10 shows three sigils. Standing next to one and pressing the
# door key binds its curse to the rest of the run, for the whole party. Each curse taken (they stack up
# to MAX_STACK) adds one Heat, and Heat makes every drop, gold and XP richer for good. Taking none is fine.
# It is how a run gets as hard and as rich as the players want, with no end.
# Items are {"k": "K", "ck": key, "x", "y"}; the run keeps World.curses = {key: stacks}.

## key: [name, text of one stack]
const LIST := {
	"iron": ["Sigil of Iron", "monsters have 30% more life"],
	"fury": ["Sigil of Fury", "monsters hit 20% harder"],
	"haste": ["Sigil of Haste", "monsters move 10% faster"],
	"horde": ["Sigil of the Horde", "20% more monsters"],
	"chosen": ["Sigil of the Chosen", "many more elites"],
	"famine": ["Sigil of Famine", "potions heal 20% less"],
	"embers": ["Sigil of Embers", "slain monsters may leave fire behind"],
	"tyrant": ["Sigil of the Tyrant", "bosses have 40% more life"],
	"gloom": ["Sigil of Gloom", "you see one step less"],
}
const KEYS := ["iron", "fury", "haste", "horde", "chosen", "famine", "embers", "tyrant", "gloom"]
const MAX_STACK := 3
const FROM := 10
const COL := Color(0.65, 0.35, 1.0)
const REACH := 1.4
const DROP_PER_HEAT := 0.10
const GOLD_PER_HEAT := 0.12
const LUCK_PER_HEAT := 6.0

static func stacks(w, key: String) -> int:
	return int(w.curses.get(key, 0)) if w.curses is Dictionary else 0

static func heat(w) -> int:
	var h := 0
	if w.curses is Dictionary:
		for k in w.curses.keys(): h += int(w.curses[k])
	return h

static func drop_mult(w) -> float:
	return 1.0 + heat(w) * DROP_PER_HEAT

static func gold_mult(w) -> float:
	return 1.0 + heat(w) * GOLD_PER_HEAT

static func luck(w) -> float:
	return heat(w) * LUCK_PER_HEAT

static func elite_bonus(w) -> float:
	return 0.12 * stacks(w, "chosen")

static func horde_mult(w) -> float:
	return 1.0 + 0.2 * stacks(w, "horde")

static func heal_mult(w) -> float:
	return maxf(0.2, 1.0 - 0.2 * stacks(w, "famine"))

static func sight(w) -> int:
	return stacks(w, "gloom")

## A new monster of a cursed run
static func on_spawn(w, e: Dictionary, boss: bool) -> void:
	if heat(w) <= 0: return
	var life := 1.0 + 0.3 * stacks(w, "iron") + (0.4 * stacks(w, "tyrant") if boss else 0.0)
	if life > 1.0:
		e["max_hp"] = int(int(e["max_hp"]) * life); e["hp"] = e["max_hp"]
	var f := stacks(w, "fury")
	if f > 0: e["atk"] = int(round(int(e["atk"]) * (1.0 + 0.2 * f)))
	var hs := stacks(w, "haste")
	if hs > 0 and e.has("spd"): e["spd"] = float(e["spd"]) * (1.0 + 0.1 * hs)

## A monster died: Embers may leave fire where it fell
static func on_death(w, e: Dictionary) -> void:
	var s := stacks(w, "embers")
	if s <= 0 or e.get("minion", false): return
	if w.rng.randf() < 0.2 * s:
		w._add_zone(Vector2(e["x"], e["y"]), 1.0, 1.6, maxi(1, int(e["atk"]) / 2))

## Three sigils in the sanctuary, from the run's seed, never one at its most
static func place(w) -> void:
	if not w.is_safe or w.floor_num < FROM or w.mode == "DAILY": return
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 7919 + w.floor_num * 104729
	var pool := []
	for k in KEYS:
		if stacks(w, k) < MAX_STACK: pool.append(k)
	for i in pool.size(): # shuffle with the seed
		var j := lr.randi_range(i, pool.size() - 1)
		var t = pool[i]; pool[i] = pool[j]; pool[j] = t
	var cx := int(w.w / 2); var y := 3
	for i in mini(3, pool.size()):
		w.items.append({"k": "K", "ck": pool[i], "x": cx + (i - 1) * 4 + 0.5, "y": y + 0.5})

static func near(w, p: Dictionary) -> Dictionary:
	for it in w.items:
		if it["k"] == "K" and Vector2(it["x"] - p["x"], it["y"] - p["y"]).length() < REACH: return it
	return {}

## Door key next to a sigil: its curse binds the run, the other sigils of the sanctuary fade
static func use(w, pid: String) -> bool:
	var p: Dictionary = w.players[pid]
	var it := near(w, p)
	if it.is_empty(): return false
	var k := str(it.get("ck", ""))
	if not LIST.has(k): return false
	if not w.curses is Dictionary: w.curses = {}
	w.curses[k] = mini(MAX_STACK, stacks(w, k) + 1)
	for i in range(w.items.size() - 1, -1, -1):
		if w.items[i]["k"] == "K": w.items.remove_at(i)
	w.stat_add(p, "curses", 1)
	for q in w.players.values():
		w._spawn_float(q["x"], q["y"] - 1.0, "HEAT %d" % heat(w), "crit")
	w.log_line = "%s took the %s: %s. Heat %d, loot +%d%%, gold and XP +%d%%" % [p["name"], LIST[k][0], LIST[k][1], heat(w), int(round(heat(w) * DROP_PER_HEAT * 100)), int(round(heat(w) * GOLD_PER_HEAT * 100))]
	return true

## One line for the HUD
static func badge(w) -> String:
	var parts := []
	for k in KEYS:
		var s := stacks(w, k)
		if s > 0: parts.append(str(LIST[k][0]).trim_prefix("Sigil of ").trim_prefix("the ") + ("" if s == 1 else " x%d" % s))
	return "HEAT %d  %s" % [heat(w), ", ".join(parts)]
