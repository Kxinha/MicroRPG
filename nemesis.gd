extends RefCounted
# Nemesis (5.13.0): an elite or veteran that brings a hero down earns a name ("Vorgath the Skeleton")
# and leaves (a lone hero only has to be brought under 15% life, as a solo death ends the run). Two floors later it comes back, stronger, and keeps coming back on every normal floor
# until someone slays it. Every hero it fells makes it grow a level (more life and attack, a second
# affix from level 2). Slaying it pays every living hero boss loot per level and a pile of gold.
# One nemesis at a time per run: World.nemesis = {k, nm, af, lv, due, vic}, {} when there is none.

const DELAY := 2
const NEAR := 0.15
const COL := Color(1.0, 0.3, 0.25)
const SYL_A := ["Vor", "Gra", "Mal", "Kel", "Zur", "Thra", "Ul", "Dre", "Sko", "Bha", "Nyx", "Or", "Ska", "Va", "Hro", "Gul"]
const SYL_B := ["gath", "mok", "zar", "eth", "rax", "dun", "goth", "ira", "kul", "mash", "oth", "rek", "vyn", "zul", "ash", "grim"]

static func active(w) -> bool:
	return w.nemesis is Dictionary and not w.nemesis.is_empty()

## A name for a new nemesis, from the run's seed and the floor
static func make_name(w, kind_name: String) -> String:
	var lr := RandomNumberGenerator.new()
	lr.seed = w.map_seed * 31 + w.floor_num * 7907 + kind_name.hash()
	return "%s%s the %s" % [SYL_A[lr.randi() % SYL_A.size()], SYL_B[lr.randi() % SYL_B.size()], kind_name]

## A hero just fell to src: the elite that did it becomes (or grows as) the nemesis
static func on_down(w, p: Dictionary, src: String) -> void:
	var best: Dictionary = {}; var bd := 8.0
	for e in w.enemies:
		if e["k"] == "B" or e.get("minion", false) or e["k"] == "Q": continue
		var nm := str(e["name"])
		if src != nm and not src.begins_with(nm): continue
		var d := Vector2(e["x"] - p["x"], e["y"] - p["y"]).length()
		if d < bd: bd = d; best = e
	if best.is_empty(): return
	if int(best.get("nem", 0)) > 0: # it struck again, and grows (once a floor)
		if int(best.get("gf", -1)) == w.floor_num: return
		best["gf"] = w.floor_num
		var lv := int(best["nem"]) + 1
		best["nem"] = lv
		best["hp"] = best["max_hp"]; best["atk"] = int(round(int(best["atk"]) * 1.15))
		if active(w): w.nemesis["lv"] = lv; w.nemesis["vic"] = str(p["name"])
		w._spawn_float(best["x"], best["y"] - 0.9, "NEMESIS GROWS!", "err")
		w.log_line = "%s fell to %s again. It grows to level %d" % [p["name"], best["name"], lv]
		return
	if active(w): return # one nemesis at a time
	if str(best.get("affix", "")) == "" and int(best.get("rk", 0)) <= 0: return # only elites and veterans remember
	var kn := str(w.enemy_def(str(best["k"])).get("name", "Beast"))
	w.nemesis = {"k": str(best["k"]), "nm": make_name(w, kn), "af": str(best.get("affix", "")), "lv": 1, "due": w.floor_num + DELAY, "vic": str(p["name"])}
	best["fled"] = true
	w._spawn_float(best["x"], best["y"] - 0.9, "IT WILL REMEMBER", "err")
	w.log_line = "%s felled %s and slipped away. It will hunt you as %s" % [best["name"], p["name"], w.nemesis["nm"]]

## On a fresh floor: the nemesis comes back when it is due (never in sanctuaries, boss or Void floors)
static func place(w) -> void:
	if not active(w) or w.is_safe or w.is_boss_floor(w.floor_num) or w.biome_idx() == w.VOID: return
	if w.floor_num < int(w.nemesis.get("due", 0)): return
	var best := -1; var bd := -1.0
	for i in w.enemies.size(): # where a far monster stands
		var e: Dictionary = w.enemies[i]
		if e["k"] == "B" or e.get("minion", false) or e.get("wanted", false): continue
		var d := Vector2(e["x"], e["y"]).distance_to(Vector2(w.spawn_pt))
		if d > bd: bd = d; best = i
	if best < 0: return
	var at := Vector2i(int(w.enemies[best]["x"]), int(w.enemies[best]["y"]))
	w._spawn_enemy(at, false, str(w.nemesis["k"]))
	var e: Dictionary = w.enemies[-1]
	var lv := int(w.nemesis["lv"])
	e["nem"] = lv
	e["name"] = str(w.nemesis["nm"])
	e["affix"] = str(w.nemesis.get("af", "")) if str(w.nemesis.get("af", "")) != "" else str(w.AFFIXES[w.rng.randi() % w.AFFIXES.size()])
	e.erase("affix2")
	if lv >= 2:
		var a2: String = w.AFFIXES[w.rng.randi() % w.AFFIXES.size()]
		if a2 != e["affix"]: e["affix2"] = a2
	if w.Elites.has(e, "Shielded"): e["shd"] = maxi(1, int(int(e["max_hp"]) * 0.3))
	e["max_hp"] = int(int(e["max_hp"]) * (2.5 + 0.5 * lv)); e["hp"] = e["max_hp"]
	e["atk"] = int(round(int(e["atk"]) * (1.25 + 0.1 * lv)))
	w.log_line = "Your nemesis is here: %s, level %d" % [e["name"], lv]

## The nemesis fell
static func on_kill(w, e: Dictionary) -> void:
	var lv := int(e.get("nem", 0))
	if lv <= 0: return
	w.nemesis = {}
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]
		if not p["alive"]: continue
		w._drop_at = Vector2(e["x"], e["y"])
		for _i in mini(5, lv + 1): w._roll_gear_drop(p, "boss")
		w._drop_at = Vector2.INF
		w.Loot.drop(w, pid, Vector2(e["x"], e["y"]), {"k": "$", "v": int((100 + w.floor_num * 30) * lv * w.Curses.gold_mult(w))})
		w.stat_add(p, "nemesis", 1)
		w.stat_max(p, "nemesis_lv", lv)
		w._spawn_float(p["x"], p["y"] - 1.0, "NEMESIS SLAIN!", "crit")
	w.log_line = "%s is slain at last (level %d)" % [e["name"], lv]
