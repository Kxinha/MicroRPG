extends RefCounted
# Achievements of this PC, kept in user://achievements.json ({id: date}). They are checked once a
# second against the hero being played (also as a guest: the host sends the run stats "st").
# The hard ones pay Soul Embers, the rest only shine on the list.
const FILE := "user://achievements.json"

## [id, name, what to do, embers, group]
const LIST := [
	["first_blood", "First Blood", "Defeat your first enemy", 0, "Slayer"],
	["hunter", "Hunter", "Defeat 500 enemies in one run", 0, "Slayer"],
	["slaughter", "Slaughter", "Defeat 5000 enemies in one run", 1, "Slayer"],
	["boss1", "Giant Slayer", "Defeat a boss", 0, "Slayer"],
	["boss50", "Boss Hunter", "Defeat 50 bosses in one run", 1, "Slayer"],
	["arch", "Demon Slayer", "Defeat the Archdemon Malgoroth", 1, "Slayer"],
	["arch_solo", "Alone Against Hell", "Defeat the Archdemon with no party", 3, "Slayer"],
	["unmaker", "Unmade the Unmaker", "Defeat Nhal'Zeth, the lord of the Void", 3, "Slayer"],
	["unmaker_solo", "Alone in the Void", "Defeat Nhal'Zeth with no party", 5, "Slayer"],
	["elder", "Elder Bane", "Defeat an elder of the deep (floor 195 and deeper)", 2, "Slayer"],
	["f10", "Into the Dark", "Reach floor 10", 0, "Depth"],
	["f25", "Deeper Still", "Reach floor 25", 0, "Depth"],
	["f50", "Halfway to Hell", "Reach floor 50", 0, "Depth"],
	["f100", "The Hundredth", "Reach floor 100", 1, "Depth"],
	["f200", "Second Realm", "Reach floor 200", 1, "Depth"],
	["f500", "Abyss Walker", "Reach floor 500", 2, "Depth"],
	["f1000", "Endless", "Reach floor 1000", 3, "Depth"],
	["hell_clean", "Teetotaler", "Cross a whole Hell without drinking a potion", 2, "Depth"],
	["trial", "Trial by Fire", "Win a Trial Altar", 0, "Depth"],
	["trial_win", "Trial Complete", "Finish the Trial mode", 0, "Depth"],
	["hard_win", "Hardened", "Finish the Hard mode", 1, "Depth"],
	["daily", "Daily Madness", "Finish a Daily Challenge", 2, "Depth"],
	["lv50", "Veteran", "Reach level 50", 0, "Hero"],
	["lv100", "Legend", "Reach level 100", 1, "Hero"],
	["rich", "Dragon Hoard", "Carry 1,000,000 gold", 1, "Hero"],
	["plus10", "Master Smith", "Wear a piece upgraded to +10", 0, "Hero"],
	["myth", "Mythic Find", "Find a Mythic piece", 0, "Loot"],
	["ancient", "Ancient Power", "Find an Ancient piece", 1, "Loot"],
	["gem1", "Shiny", "Find a gem", 0, "Loot"],
	["gem5", "Perfection", "Fuse a Perfect gem", 1, "Loot"],
	["jeweler", "Jeweler", "Fill three sockets of one piece", 0, "Loot"],
	["pet100", "Good Bat", "Your pet brings you 100 pieces in one run", 0, "Loot"],
	["horde", "Horde Breaker", "Break The Horde", 0, "Events"],
	["ghost", "Ghostly Deal", "Buy from the Ghost Merchant", 0, "Events"],
	["party6", "Full Party", "Play with six heroes on the same floor", 0, "Events"],
	["boss2", "Twice Blessed Giant", "Defeat a boss with two affixes", 1, "Slayer"],
	["pact1", "Blood Price", "Seal a pact at a red altar", 0, "Daring"],
	["heat5", "Playing with Fire", "Bind all three curses of a sanctuary", 1, "Daring"],
	["heat15", "Inferno", "Survive 10 curses in one run", 2, "Daring"],
	["heat27", "Every Curse", "Survive 30 curses in one run", 5, "Daring"],
	["bounty1", "Contract Killer", "Finish a bounty", 0, "Daring"],
	["bounty25", "Bounty Hunter", "Finish 25 bounties in one run", 1, "Daring"],
	["gamble10", "High Roller", "Wager 10 times at the Gambler in one run", 0, "Daring"],
	["set4", "Matching Outfit", "Wear four pieces of one set", 0, "Loot"],
	["set6", "Full Regalia", "Wear six pieces of one set", 1, "Loot"],
	["scholar", "Scholar", "Know 10 aspects in your book", 1, "Loot"],
	["nemesis", "Settled the Score", "Slay your nemesis", 1, "Slayer"],
	["nemesis3", "Old Rival", "Slay a nemesis of level 3 or more", 2, "Slayer"],
]
var m: Node2D
var got := {}   ## id -> date
var toast := {} ## the last unlocked one, shown for a few seconds
var _t := 0.0
var scroll := 0.0
var path := FILE

func _init(main: Node2D, p := FILE) -> void:
	m = main; path = p
	var d = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	if d is Dictionary:
		for k in d.keys():
			if find(str(k)) >= 0: got[str(k)] = str(d[k])

func save() -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f: f.store_string(JSON.stringify(got))

static func find(id: String) -> int:
	for i in LIST.size():
		if LIST[i][0] == id: return i
	return -1

## True when the hero did it. w is the World, p the hero being played.
static func done(id: String, w, p: Dictionary) -> bool:
	match id:
		"first_blood": return int(p.get("kills", 0)) >= 1
		"hunter": return int(p.get("kills", 0)) >= 500
		"slaughter": return int(p.get("kills", 0)) >= 5000
		"boss1": return int(p.get("boss_kills", 0)) >= 1
		"boss50": return int(p.get("boss_kills", 0)) >= 50
		"arch": return w.stat(p, "arch") >= 1
		"arch_solo": return w.stat(p, "arch_solo") >= 1
		"elder": return w.stat(p, "elder") >= 1
		"unmaker": return w.stat(p, "unmaker") >= 1
		"unmaker_solo": return w.stat(p, "unmaker_solo") >= 1
		"f10": return w.floor_num >= 10
		"f25": return w.floor_num >= 25
		"f50": return w.floor_num >= 50
		"f100": return w.floor_num >= 100
		"f200": return w.floor_num >= 200
		"f500": return w.floor_num >= 500
		"f1000": return w.floor_num >= 1000
		"hell_clean": return w.stat(p, "hell_clean") >= 1
		"trial": return w.stat(p, "trial") >= 1
		"trial_win": return w.won and w.mode == "TRIAL"
		"hard_win": return w.won and w.mode == "HARD"
		"daily": return w.won and w.mode == "DAILY"
		"lv50": return int(p.get("lv", 1)) >= 50
		"lv100": return int(p.get("lv", 1)) >= 100
		"rich": return int(p.get("gold", 0)) >= 1000000
		"plus10":
			for s in p.get("gear", {}).keys():
				if int(p["gear"][s].get("up", 0)) >= 10: return true
			return false
		"myth": return w.stat(p, "best_r") >= 5
		"ancient": return w.stat(p, "best_r") >= 6
		"gem1": return w.stat(p, "gems") >= 1
		"gem5": return w.stat(p, "gem_tier") >= 5
		"jeweler": return w.stat(p, "full_so") >= 3
		"pet100": return w.stat(p, "pet") >= 100
		"horde": return w.stat(p, "horde") >= 1
		"ghost": return w.stat(p, "ghost") >= 1
		"party6": return w.players.size() >= 6
		"boss2": return w.stat(p, "boss2") >= 1
		"pact1": return w.stat(p, "pacts") >= 1
		"heat5": return w.Curses.heat(w) >= 3
		"heat15": return w.curse_won >= 10
		"heat27": return w.curse_won >= 30
		"bounty1": return w.stat(p, "bounties") >= 1
		"bounty25": return w.stat(p, "bounties") >= 25
		"gamble10": return w.stat(p, "gamble") >= 10
		"set4", "set6":
			var c: Dictionary = w.Sets.counts(p, w.Items.SLOTS)
			for k in c.keys():
				if int(c[k]) >= (4 if id == "set4" else 6): return true
			return false
		"scholar": return w.Aspects.book(p).size() >= 10
		"nemesis": return w.stat(p, "nemesis") >= 1
		"nemesis3": return w.stat(p, "nemesis_lv") >= 3
	return false

## Once a second while playing
func check(dt: float) -> void:
	_t += dt
	if _t < 1.0: return
	_t = 0.0
	var w = m.world
	if not w.players.has(m.net.my_pid): return
	var p: Dictionary = w.players[m.net.my_pid]
	for a in LIST:
		if got.has(a[0]) or not done(a[0], w, p): continue
		got[a[0]] = Time.get_date_string_from_system()
		save()
		toast = {"id": a[0], "t": Time.get_ticks_msec()}
		if int(a[3]) > 0: m.et.add(int(a[3]), "Achievement: %s" % a[1], "ach")

func embers_total() -> int:
	var n := 0
	for a in LIST: n += int(a[3])
	return n

# ---------- drawing ----------
func draw_toast(vs: Vector2) -> void:
	if toast.is_empty(): return
	var age := (Time.get_ticks_msec() - int(toast["t"])) / 1000.0
	if age > 5.0: toast = {}; return
	var a: Array = LIST[find(str(toast["id"]))]
	var slide := clampf(age * 4.0, 0.0, 1.0) * clampf((5.0 - age) * 3.0, 0.0, 1.0)
	var r := Rect2(vs.x * 0.5 - 200, 96 - (1.0 - slide) * 80.0, 400, 62)
	m._grad(r, Color(0.20, 0.15, 0.05, 0.96 * slide), Color(0.08, 0.06, 0.03, 0.96 * slide))
	m._box(r, Color(0, 0, 0, 0), Color(m.UI_GOLD, slide), 8, 2)
	m._sprite("trophy", r.position + Vector2(32, 31), 40.0, false, Color(1, 1, 1, slide))
	m._t(r.position + Vector2(60, 22), "ACHIEVEMENT UNLOCKED", 11, Color(m.UI_GOLD, slide))
	m._title(r.position + Vector2(60, 44), str(a[1]), 17, Color(1, 1, 1, slide))
	if int(a[3]) > 0: m._t(r.position + Vector2(0, 44), "+%d Soul Ember%s" % [a[3], "s" if int(a[3]) > 1 else ""], 12, Color(1.0, 0.62, 0.25, slide), r.size.x - 14, 2)
	m.queue_redraw()

func draw(vs: Vector2) -> void:
	m._menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(360, minf(330, vs.y * 0.5 - 16)), Vector2(720, minf(660, vs.y - 32)))
	m._panel(r, "ACHIEVEMENTS   %d / %d" % [got.size(), LIST.size()], m.UI_GOLD)
	var row := 46.0
	var view := Rect2(r.position + Vector2(14, 48), Vector2(r.size.x - 28, r.size.y - 100))
	scroll = clampf(scroll, 0.0, maxf(0.0, LIST.size() * row - view.size.y))
	for i in LIST.size():
		var a: Array = LIST[i]
		var y := view.position.y + i * row - scroll
		if y < view.position.y - 2 or y + row - 4 > view.end.y + 2: continue
		var has := got.has(a[0])
		var b := Rect2(view.position.x, y, view.size.x, row - 4)
		m._grad(b, Color(0.22, 0.17, 0.07) if has else Color(0.09, 0.085, 0.10), Color(0.10, 0.08, 0.04) if has else Color(0.05, 0.05, 0.06))
		m._box(b, Color(0, 0, 0, 0), m.UI_GOLD if has else m.UI_LINE, 5, 1)
		m._sprite("trophy", b.position + Vector2(22, b.size.y * 0.5), 30.0, false, Color.WHITE if has else Color(0.3, 0.3, 0.35, 0.8))
		m._t(b.position + Vector2(46, 18), str(a[1]), 14, m.UI_GOLD if has else m.UI_TEXT)
		m._t(b.position + Vector2(46, 35), str(a[2]), 11, m.UI_DIM)
		var right := str(got[a[0]]) if has else str(a[4])
		m._t(Vector2(b.position.x, b.position.y + 18), right, 11, m.UI_GREEN if has else m.UI_DIM, b.size.x - 12, 2)
		if int(a[3]) > 0:
			m._t(Vector2(b.position.x, b.position.y + 35), "+%d Soul Ember%s" % [a[3], "s" if int(a[3]) > 1 else ""], 11, Color(1.0, 0.62, 0.25) if not has else m.UI_DIM, b.size.x - 12, 2)
	m._t(Vector2(r.position.x, r.end.y - 40), "%d Soul Embers in all, the hard ones pay. Mouse wheel or arrows scroll" % embers_total(), 11, m.UI_DIM, r.size.x, 1)
	m._btn_text(Rect2(r.position.x + r.size.x * 0.5 - 90, r.end.y - 34, 180, 28), "ESC", "Back", func(): m.screen = "MENU", false, m.UI_RED)
