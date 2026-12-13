extends RefCounted
# The Void (5.3.0): the rarest and cruelest stretch of the deep. Every floor is a boss floor with
# two lords (three with 3 to 4 heroes, four with 5 or 6) in a big arena lit by fallen stars, the rest
# of the floor is pitch black and full of the strangest things that ever crawled. Each lord brings
# its own servants, and each servant drops the Essence of its lord: five of one kind turn an Ancient
# piece into a Void piece in the forge, and the kind of Essence decides its extra bonus.

## The things of the Void. Same fields as deep.gd DEFS (hm/am = life/attack against the base formula).
const DEFS := {
	"b": {"name": "Wretched Star", "hp": 9, "atk": 5, "spd": 1.8, "ai": "kiter", "hm": 1.0, "am": 1.05, "px": 30.0, "cry": "shade", "every": 3.5,
		"lore": "A star that fell and never stopped screaming. It spits its own light at you."},
	"k": {"name": "Starcursed Mass", "hp": 20, "atk": 4, "spd": 1.3, "ai": "chase", "hm": 1.5, "am": 1.0, "px": 36.0, "cry": "slime", "every": 2.0,
		"lore": "Every face it ever ate is still on it, and they all blink at once."},
	"s": {"name": "Lurking Horror", "hp": 11, "atk": 6, "spd": 2.7, "ai": "ambush", "hm": 0.9, "am": 1.15, "px": 30.0, "cry": "beast", "every": 4.5,
		"lore": "You only see it when it is already inside your shadow."},
	"t": {"name": "Apocalypse Crab", "hp": 18, "atk": 6, "spd": 2.2, "ai": "charger", "hm": 1.3, "am": 1.1, "px": 36.0, "cry": "orc", "every": 3.5,
		"lore": "Walks sideways out of the end of the world. Its claws close on time itself."},
	"u": {"name": "Ancient Zyme", "hp": 10, "atk": 5, "spd": 1.5, "ai": "kiter", "hm": 1.0, "am": 1.0, "px": 30.0, "cry": "slime", "every": 4.0,
		"lore": "A mould older than light. It rots the air you breathe."},
	"v": {"name": "The Watching Mass", "hp": 24, "atk": 5, "spd": 1.1, "ai": "tank", "hm": 1.6, "am": 1.05, "px": 36.0, "cry": "slime", "every": 4.0,
		"lore": "A lump of flesh that grew eyes instead of skin. Every one of them is looking at you, and some blink out of time."},
	"w": {"name": "Macabre Mass", "hp": 14, "atk": 5, "spd": 2.6, "ai": "chase", "hm": 1.1, "am": 1.05, "px": 32.0, "cry": "beast", "every": 3.0,
		"lore": "A wheel of arms and legs that rolls toward warm things."},
	"x": {"name": "The Unborn", "hp": 12, "atk": 6, "spd": 1.8, "ai": "phase", "hm": 1.0, "am": 1.1, "px": 30.0, "cry": "shade", "every": 4.5,
		"lore": "It was never born, so walls never learned to stop it."},
	# the servants of the lords (summoned by them, a few wait in the arena)
	"y": {"name": "Hollow Thrall", "hp": 12, "atk": 6, "spd": 2.4, "ai": "flank", "hm": 1.2, "am": 1.1, "px": 32.0, "cry": "shade", "every": 4.0,
		"lore": "A knight with nothing inside the armour, not even a name."},
	"z": {"name": "The Unmade", "hp": 14, "atk": 6, "spd": 2.0, "ai": "phase", "hm": 1.3, "am": 1.1, "px": 32.0, "cry": "shade", "every": 4.0,
		"lore": "What is left of someone Nhal'Zeth erased. It wants to erase you too."},
	"C": {"name": "Singing Mouth", "hp": 10, "atk": 5, "spd": 1.7, "ai": "kiter", "hm": 1.1, "am": 1.1, "px": 30.0, "cry": "shade", "every": 2.5,
		"lore": "A mouth with no face that sings one note, forever."},
	"I": {"name": "Starving Star", "hp": 9, "atk": 7, "spd": 3.0, "ai": "bomber", "hm": 0.8, "am": 1.2, "px": 28.0, "cry": "imp", "every": 3.0,
		"lore": "A little star so hungry it bursts when it bites."},
	"M": {"name": "Upside-down Pilgrim", "hp": 16, "atk": 6, "spd": 1.6, "ai": "shield", "hm": 1.4, "am": 1.1, "px": 32.0, "cry": "giant", "every": 4.0,
		"lore": "It walks on its head toward a temple that is under the floor."},
	"P": {"name": "Static Child", "hp": 9, "atk": 6, "spd": 2.8, "ai": "flank", "hm": 0.9, "am": 1.15, "px": 28.0, "cry": "imp", "every": 3.0,
		"lore": "It flickers between here and the channel nobody watches."},
}
const POOL: Array[String] = ["b", "k", "s", "t", "u", "v", "w", "x", "b", "s", "w"]

## The lords, in World.BOSS_KINDS from World.VOID_WARDEN on, with their servant, Essence and the
## bonus stat that Essence gives (World.MOD_KEYS).
const LORDS := [
	{"bk": 16, "minion": "y", "ess": "Hollow Ash", "mod": "ls", "lore": "Guards a door that leads nowhere."},
	{"bk": 17, "minion": "z", "ess": "Unmaking Shard", "mod": "crit", "lore": "The lord of the Void. What it touches never was."},
	{"bk": 18, "minion": "C", "ess": "Silent Hymn", "mod": "xp", "lore": "A choir of mouths that lost their throats and want yours."},
	{"bk": 19, "minion": "I", "ess": "Swallowed Light", "mod": "thorns", "lore": "It eats stars, and you are full of light."},
	{"bk": 20, "minion": "M", "ess": "Inverted Halo", "mod": "gold", "lore": "A saint who prayed upside down until heaven fell."},
	{"bk": 21, "minion": "P", "ess": "Static Tear", "mod": "spd", "lore": "A screen that learned to hate whoever watches it."},
]
const INFUSE := 5 ## Essences of one kind that turn an Ancient piece into a Void piece
const ESS_DROP := 0.45 ## a servant drops its lord's Essence
const VOID_ITEM := 0.10 ## each hero, from each lord killed (the lord of the Void: 0.4)

static func lord_of_bk(bk: int) -> int:
	for i in LORDS.size():
		if int(LORDS[i]["bk"]) == bk: return i
	return -1

static func lord_of_minion(k: String) -> int:
	for i in LORDS.size():
		if str(LORDS[i]["minion"]) == k: return i
	return -1

## Lords on every floor of the Void: 2, 3 with three or four heroes, 4 with five or six
## x5 and x9 (big): 2 lords, 3 from 3 heroes, 4 from 5. The other floors: 1, 2 from 4 heroes
static func boss_count(heroes: int, big := true) -> int:
	if not big: return 1 + int(heroes >= 4)
	return 2 + int(heroes >= 3) + int(heroes >= 5)

## The lords of a floor, all different. The last floor of the Void always has Nhal'Zeth.
static func pick_lords(n: int, last: bool, rng: RandomNumberGenerator) -> Array:
	var all: Array = []
	for l in LORDS: all.append(int(l["bk"]))
	var out: Array = []
	all.erase(17) # Nhal'Zeth only rules the end of the Void (x9)
	if last: out.append(17)
	while out.size() < n and not all.is_empty():
		var i := rng.randi() % all.size()
		out.append(all[i]); all.remove_at(i)
	return out

## Attacks of the lords: big ground attacks and strings of hits that land one after the other
static func boss_special(w, e: Dictionary, kind: Dictionary, dir: Vector2) -> void:
	var me := Vector2(e["x"], e["y"])
	var dmg := float(e["atk"]) * 1.25
	var heroes: Array = w.players.values().filter(func(p): return p["alive"])
	match str(kind["special"]):
		"hollow": # three quick lunges toward the hero, each leaves a cross on the ground
			for n in 3:
				var at: Vector2 = me + dir * (1.4 + n * 1.5)
				for k in 4: Deep._zone(w, at + Vector2.from_angle(k * PI * 0.5) * 0.9, 0.7, 0.55 + n * 0.3, dmg)
				Deep._zone(w, at, 0.9, 0.55 + n * 0.3, dmg)
		"choir": # three rings of song, each a bit wider and later
			for r in 3:
				var cnt := 10 + r * 4
				for k in cnt: Deep._zone(w, me + Vector2.from_angle(k * TAU / cnt + r * 0.2) * (1.6 + r * 1.4), 0.6, 0.6 + r * 0.4, dmg)
			for k in 12: Deep._shot(w, e, w.time_s + k * TAU / 12.0, 3.6)
		"devour": # pulls everyone in, then five bites land one after the other on each hero
			e["pull_t"] = 1.2
			w._spawn_float(e["x"], e["y"] - 0.8, "DEVOUR!", "err")
			for p in heroes:
				for n in 5: Deep._zone(w, Vector2(p["x"], p["y"]) + Vector2.from_angle(n * 1.3) * (0.3 * n), 0.85, 0.5 + n * 0.28, dmg)
		"invert": # everything far from the saint burns, only close to it is safe; then a burst of light
			for r in [3.2, 4.6]:
				var cnt := int(r * 4.0)
				for k in cnt: Deep._zone(w, me + Vector2.from_angle(k * TAU / cnt) * r, 0.9, 1.0 + (r - 3.2) * 0.3, dmg)
			for k in 16: Deep._shot(w, e, k * TAU / 16.0, 4.6, "fire")
		"static": # the screen flickers: small hits all around every hero at random moments
			for p in heroes:
				for n in 7: Deep._zone(w, Vector2(p["x"], p["y"]) + Vector2.from_angle(w.rng.randf() * TAU) * w.rng.randf_range(0.0, 2.6), 0.65, 0.45 + w.rng.randf() * 1.3, dmg)
		"unmake": # the lord of the Void: collapse, then waves, then a spiral of nothing
			e["pull_t"] = 1.5
			w._spawn_float(e["x"], e["y"] - 0.8, "UNMAKE!", "err")
			Deep._zone(w, me, 2.6, 1.6, dmg * 1.4)
			Deep.wave(w, me, 1.9, int(dmg))
			for k in 18: Deep._shot(w, e, w.time_s * 2.3 + k * TAU / 18.0, 3.0 if k % 2 == 0 else 4.4)

## Name of a hero's essences, as "Hollow Ash x3, Static Tear x1"
static func essences_text(p: Dictionary) -> String:
	var parts: Array = []
	var ve: Dictionary = p.get("ve", {}) if p.get("ve") is Dictionary else {}
	for i in LORDS.size():
		var n := int(ve.get(str(i), 0))
		if n > 0: parts.append("%s x%d" % [LORDS[i]["ess"], n])
	return ", ".join(parts)

## The Essence a hero has the most of (for the forge), -1 when none
static func best_essence(p: Dictionary) -> int:
	var ve: Dictionary = p.get("ve", {}) if p.get("ve") is Dictionary else {}
	var best := -1; var bn := 0
	for i in LORDS.size():
		var n := int(ve.get(str(i), 0))
		if n > bn: bn = n; best = i
	return best

## The trick of each thing of the Void while it sees a hero (like deep.gd act)
static func act(w, e: Dictionary, p: Dictionary, dir: Vector2, dist: float, dt: float) -> void:
	var k := str(e["k"])
	if e.get("minion", false) and not DEFS.has(k): return
	e["trick"] = float(e.get("trick", float(DEFS[k]["every"]) * 0.5)) - dt
	if e["trick"] > 0.0: return
	e["trick"] = float(DEFS[k]["every"]) * w.rng.randf_range(0.9, 1.2)
	var me := Vector2(e["x"], e["y"]); var it := Vector2(p["x"], p["y"]); var atk := float(e["atk"])
	match k:
		"b": # spits its own light in a fan
			for s in [-0.5, -0.25, 0.0, 0.25, 0.5]: Deep._shot(w, e, dir.angle() + s, 5.0, "void")
		"k": # every face screams at once
			w._spawn_float(e["x"], e["y"] - 0.4, "SCREAMS", "err")
			Deep._zone(w, me, 1.8, 0.9, atk * 0.9)
		"s", "x": # out of your shadow, behind you
			if dist < 1.5 or dist > 7.0: e["trick"] = 0.6; return
			var b := it + dir * 1.1
			if not w._can_stand(b.x, b.y): e["trick"] = 0.5; return
			e["x"] = b.x; e["y"] = b.y; e["cd"] = 0.6
			w._spawn_float(b.x, b.y - 0.4, "BEHIND YOU", "err")
			Deep._zone(w, b, 1.2, 0.55, atk)
		"t": # two claws that close on where you stand and where you go
			var go := Vector2(float(p.get("ix", 0.0)), float(p.get("iy", 0.0)))
			Deep._zone(w, it, 1.0, 0.8, atk * 1.2)
			Deep._zone(w, it + go * 2.0, 1.0, 1.0, atk * 1.2)
		"u": # rot in the air you breathe, it slows
			Deep._zone(w, it, 1.6, 1.1, atk * 0.8, true)
		"v": # every eye stares at once: a slow gaze in all directions, and the floor under you goes numb
			w._spawn_float(e["x"], e["y"] - 0.4, "IT SEES YOU", "err")
			for i in 6: Deep._shot(w, e, dir.angle() + i * TAU / 6.0 + w.rng.randf_range(-0.2, 0.2), 3.2, "void")
			Deep._zone(w, it, 1.3, 1.0, atk * 0.8, true)
		"w": # rolls, leaving arms behind it
			Deep._zone(w, me, 0.9, 1.2, atk * 0.7)
		"y": Deep._shot(w, e, dir.angle(), 6.5, "void")
		"z": # erases the spot you stand on
			Deep._zone(w, it, 1.1, 0.75, atk * 1.2)
		"C": # one note, all around
			for i in 8: Deep._shot(w, e, i * TAU / 8.0, 4.2, "void")
		"M": # its temple is under you, the floor opens from below
			for n in 3: Deep._zone(w, it - dir * (n * 1.2), 0.8, 0.8 + n * 0.15, atk)
		"P": # flickers, three cracks of static near you
			for n in 3: Deep._zone(w, it + Vector2(w.rng.randf_range(-2.0, 2.0), w.rng.randf_range(-2.0, 2.0)), 0.8, 0.7 + n * 0.12, atk)

const Deep := preload("res://deep.gd")
