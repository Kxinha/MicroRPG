extends RefCounted
# What is on screen while playing: the life and mana globes, the action bar, the buffs and the small hero card.
# main.gd owns the drawing kit (m). (No class_name: code packs mount after the engine has read its class list.)

const Spells := preload("res://spells.gd")
const Magic := preload("res://magic.gd")
const Items := preload("res://items.gd")
const Pylons := preload("res://pylons.gd")
const Aspects := preload("res://aspects.gd")
const SLOT := 52.0
const STEP := 56.0
## Buffs and ailments: [key of the hero, icon, name, what it does, good]
const BUFFS := [
	["rage_t", "sp_b_rage", "Rage", "You hit 30% harder", true],
	["haste_t", "sp_b_haste", "Haste", "You attack 25% faster and walk 10% faster", true],
	["spirit_t", "totem", "Spirits", "A Spirit Totem makes you hit 15% harder", true],
	["ward_t", "sp_b_ward", "Ward", "You take 20% less damage", true],
	["guard_t", "sp_last_stand", "Guard", "You take half damage", true],
	["angel_t", "sp_guardian_angel", "Angel", "A deadly blow leaves you at 1 HP", true],
	["renew_t", "sp_b_renew", "Renew", "You heal 4% of your life per second", true],
	["bone_t", "sp_bone_shield", "Bones", "Bones absorb the damage", true],
	["hide_t", "sp_smoke_bomb", "Hidden", "Enemies lose you", true],
	["grace_t", "sp_healing_wave", "Aura of Life", "A Cleric nearby heals you 1% per second", true],
	["wind_t", "sp_dash", "Aura of Wind", "A Shaman nearby makes you attack 10% faster", true],
	["prot_t", "sp_divine_shield", "Aura of Protection", "A Paladin nearby cuts the damage you take by 10%", true],
	["poison_t", "goo0", "Poison", "You lose life every second", false],
	["slow_t", "ice0", "Slow", "You walk slower", false],
	["hbl_t", "blood0", "Bleed", "A cut: you lose life every second", false],
	["hbu_t", "fire0", "Burn", "Fire on you: you lose life every second", false],
	["sun_t", "sp_shield_bash", "Broken", "A pierce broke your armor: it holds half", false],
	["daz_t", "sp_earthquake", "Dazed", "A heavy blow: you attack 25% slower", false],
	["wit_t", "grave", "Wither", "Necrotic: every heal on you is halved", false],
	["doom_t", "reaper", "Doom", "Heal a lot before it ends, or die", false],
]
var m: Node2D
var _tip := {} # the tooltip of this frame: {at, title, lines, col}

func _init(main: Node2D) -> void:
	m = main

func _hov(r: Rect2) -> bool:
	return r.has_point(m.get_local_mouse_position())

# ---------- globes ----------
## The staff's spells leave the bar when the bar, both globes and the side buttons would not fit across
static func staff_raised(n: int, width: float) -> bool:
	return n > 0 and STEP * 7.0 + 104.0 + 12.0 + n * 46.0 + 284.0 > width

## Outline of the liquid in a globe around its centre: the waving surface, then the bowl. The waves
## never dip below the bowl, a crossed outline can't be filled ("Invalid polygon data")
static func globe_pts(rad: float, ratio: float, t: float, seed_n: float) -> PackedVector2Array:
	var top := rad * (1.0 - 2.0 * ratio) # height of the surface from the centre
	var half := sqrt(maxf(0.0, rad * rad - top * top))
	var pts := PackedVector2Array()
	for k in 9: # the surface waves a little
		var x := lerpf(-half, half, k / 8.0)
		var y := top + (sin(t * 2.6 + seed_n + k * 0.9) * 1.8 if k > 0 and k < 8 and ratio < 0.99 else 0.0)
		if k > 0 and k < 8: y = minf(y, sqrt(maxf(0.0, rad * rad - x * x)) - 0.75)
		pts.append(Vector2(x, y))
	var a0 := atan2(top, half); var a1 := PI - a0
	for k in range(1, 24): pts.append(Vector2.from_angle(lerpf(a0, a1, k / 24.0)) * rad)
	return pts

func _globe(c: Vector2, rad: float, ratio: float, col: Color, big: String, small: String, seed_n: float) -> void:
	ratio = clampf(ratio, 0.0, 1.0)
	m.draw_circle(c + Vector2(0, 3), rad + 7.0, Color(0, 0, 0, 0.55))
	m.draw_circle(c, rad + 6.0, Color(0.16, 0.12, 0.08))
	m.draw_circle(c, rad + 1.0, Color(0.03, 0.02, 0.03))
	if ratio >= 0.985:
		var fp := PackedVector2Array(); var fc := PackedColorArray()
		for k in 40:
			var v := Vector2.from_angle(k * TAU / 40.0) * rad
			fp.append(c + v); fc.append(col.lightened(0.22).lerp(col.darkened(0.6), (v.y + rad) / (2.0 * rad)))
		m.draw_polygon(fp, fc)
	elif ratio > 0.005:
		var top := rad * (1.0 - 2.0 * ratio)
		var half := sqrt(maxf(0.0, rad * rad - top * top))
		var pts := globe_pts(rad, ratio, m.world.time_s, seed_n); var cols := PackedColorArray()
		for i in pts.size():
			cols.append(col.lightened(0.22).lerp(col.darkened(0.6), clampf((pts[i].y + rad) / (2.0 * rad), 0.0, 1.0)))
			pts[i] += c
		if half > 1.0: m.draw_polygon(pts, cols)
	m._glow(c + Vector2(-rad * 0.3, -rad * 0.38), rad * 0.55, Color(1, 1, 1, 0.22))
	m.draw_arc(c, rad + 1.0, 0.0, TAU, 48, Color(0, 0, 0, 0.8), 2.0)
	m.draw_arc(c, rad + 4.0, 0.0, TAU, 48, Color(0.72, 0.55, 0.26), 3.0)
	m.draw_arc(c, rad + 5.5, PI * 1.05, PI * 1.6, 20, Color(1.0, 0.9, 0.6, 0.7), 1.5)
	m._to(c + Vector2(-rad, 4), big, 16, Color.WHITE, rad * 2.0, 1)
	m._to(c + Vector2(-rad, 20), small, 10, Color(1, 1, 1, 0.75), rad * 2.0, 1)

# ---------- one slot ----------
## The dark pie of a cooldown, clipped to the square. ratio 1 = the whole slot
func _pie(c: Vector2, half: float, ratio: float, col := Color(0, 0, 0, 0.68)) -> void:
	if ratio <= 0.01: return
	if ratio >= 0.99:
		m.draw_rect(Rect2(c - Vector2(half, half), Vector2(half, half) * 2.0), col); return
	var pts := PackedVector2Array([c])
	var to := TAU * ratio
	var k := 0
	while k * TAU / 32.0 < to - 0.01:
		pts.append(_edge(c, half, -PI * 0.5 - k * TAU / 32.0)); k += 1
	pts.append(_edge(c, half, -PI * 0.5 - to))
	m.draw_colored_polygon(pts, col)

func _edge(c: Vector2, half: float, a: float) -> Vector2:
	var v := Vector2.from_angle(a)
	return c + v * (half / maxf(absf(v.x), absf(v.y)))

## r square, icon of actors.png, key cap, cooldown left and its full length, ok = can be paid for
func _slot(r: Rect2, icon: String, key: String, left: float, full: float, ok: bool, act: Callable, accent: Color, note := "", known := true) -> bool:
	var ready := known and ok and left <= 0.0
	m._btns.append([r, act])
	var hov := _hov(r)
	m._box(r.grow(2), Color(0, 0, 0, 0.75), Color(0, 0, 0, 0), 7)
	m._grad(r, Color(0.17, 0.15, 0.18), Color(0.05, 0.05, 0.07))
	m._sprite(icon, r.get_center(), r.size.x - 8.0, false, (Color.WHITE if ok else Color(0.45, 0.5, 0.8)) if known else Color(0.16, 0.16, 0.19))
	if known and left > 0.0:
		_pie(r.get_center(), r.size.x * 0.5, left / maxf(0.01, full))
		m._to(Vector2(r.position.x, r.get_center().y + 7), ("%.1f" % left) if left < 3.0 else str(ceili(left)), 19, Color(1.0, 0.95, 0.7), r.size.x, 1)
	m._box(r, Color(0, 0, 0, 0), Color(1, 1, 1, 0.9) if hov else (accent if ready else Color(0.34, 0.29, 0.22)), 5, 2)
	if ready: m.draw_rect(Rect2(r.position + Vector2(4, 2), Vector2(r.size.x - 8, 1)), Color(1, 1, 1, 0.25))
	if note != "": m._to(r.position + Vector2(0, 14), note, 11, m.UI_TEXT if ok else m.UI_RED, r.size.x - 4, 2)
	# the key cap hangs under the slot
	var kw := maxf(18.0, 10.0 + key.length() * 7.0)
	var kr := Rect2(r.get_center().x - kw * 0.5, r.end.y - 9, kw, 15)
	m._box(kr, Color(0.06, 0.05, 0.06), accent if ready else Color(0.34, 0.29, 0.22), 4)
	m._t(kr.position + Vector2(0, 12), key, 11, m.UI_GOLD if known else m.UI_DIM, kw, 1)
	return hov

## Icon of an ability: 0 the class skill, 1 to 5 the spells, 6 the ultimate
func key_of(i: int) -> String:
	return m.ctl.name(m.Controls.SLOTS[i])

func icon_of(cls: String, i: int) -> String:
	if i == 0: return "sp_e_" + cls
	return "sp_f_" + cls if i == 6 else str(Spells.of(cls)[i - 1][3])

func text_of(cls: String, i: int) -> String:
	if i == 0: return SKILL_TEXT.get(cls, "")
	return ULT_TEXT.get(cls, "") if i == 6 else str(Spells.of(cls)[i - 1][4])

const SKILL_TEXT := {
	"Warrior": "Spin and cut everyone around, then taunt them to you", "Rogue": "Dash through the shadows with a deadly stab that poisons",
	"Mage": "Arcane bolts fly in every direction, one more per rank", "Paladin": "Heal yourself and your friends, take no damage for a moment",
	"Ranger": "Three arrows at once, five from rank 5", "Shaman": "A totem that shoots, heals friends and makes them hit 15% harder",
	"Summoner": "Raise a skeleton that fights until it is slain, 6 at most", "Cleric": "Heal every friend nearby, now and for 4 more seconds"}
const ULT_TEXT := {
	"Warrior": "Split the earth and crush everyone near", "Rogue": "Strike the 10 closest enemies, even behind walls, and poison all around",
	"Mage": "Meteors fall on the 8 closest enemies and leave burning ground", "Paladin": "Raise the fallen, heal 60% and shield the whole party",
	"Ranger": "Arrows fly in every direction, then rain around you for 6 s", "Shaman": "Four spirit totems rise around you",
	"Summoner": "Six more skeletons rise and fight until slain, nothing else is lost", "Cleric": "Raise the fallen, heal everyone fully, Rage and Renew for all"}

func tip(at: Vector2, title: String, lines: Array, col: Color, below := false) -> void:
	_tip = {"at": at, "title": title, "lines": lines, "col": col, "below": below}

## Drawn last of all by main.gd, over every banner and toast
func _draw_tip(vs: Vector2) -> void:
	if _tip.is_empty(): return
	var f := ThemeDB.fallback_font
	var w := 270.0
	var h := 34.0
	var hs: Array = []
	for l in _tip["lines"]:
		var lh: float = f.get_multiline_string_size(str(l[0]), HORIZONTAL_ALIGNMENT_LEFT, w - 24.0, 14).y
		hs.append(lh); h += lh + 3.0
	var at: Vector2 = _tip["at"]
	var p := Vector2(clampf(at.x - w * 0.5, 6.0, vs.x - w - 6.0), at.y if _tip.get("below", false) else maxf(6.0, at.y - h))
	m._frame(Rect2(p, Vector2(w, h)), _tip["col"])
	m._title(p + Vector2(12, 22), str(_tip["title"]), 15, _tip["col"])
	var y := p.y + 28.0
	for i in hs.size():
		m.draw_multiline_string(f, Vector2(p.x + 12, y + 12), str(_tip["lines"][i][0]), HORIZONTAL_ALIGNMENT_LEFT, w - 24.0, 14, -1, _tip["lines"][i][1])
		y += hs[i] + 3.0

## The Empowers an ability has, like "Fierce x2, Quick"
func aug_text(me: Dictionary, i: int) -> String:
	var w: World = m.world; var out: PackedStringArray = []
	for k in World.AUG_KEYS:
		var n := w.aug_n(me, i, k)
		if n > 0: out.append(str(World.AUGS[k][0]) + (" x%d" % n if n > 1 else ""))
	return ", ".join(out)

## What the rank of an ability gives now
func rank_text(up: int) -> String:
	if up <= 0: return "+0% power"
	return "+%d%% power, +%d%% area, +%d%% time, %d%% less wait, %d%% less cost" % [roundi((World.ab_pow_of(up) - 1.0) * 100.0), roundi((World.ab_area_of(up) - 1.0) * 100.0), roundi((World.ab_time_of(up) - 1.0) * 100.0), roundi((1.0 - World.ab_wait_of(up)) * 100.0), roundi((1.0 - World.ab_cost_of(up)) * 100.0)]

func skill_wait(me: Dictionary, i: int) -> float:
	var w: World = m.world
	if i >= 1 and i <= 5: return Spells.cooldown(w, me, i - 1)
	return w.skill_wait(me)

func cost_of(me: Dictionary, i: int) -> float:
	if i == 6: return 0.0
	return m.world.skill_cost(me) if i == 0 else Spells.cost(m.world, me, i - 1)

func _cast(i: int) -> void:
	match i:
		0: m.click_skill = true
		6: m.net.send_inv("ult")
		_:
			if not m.world.is_safe: m.net.send_inv("spell", i - 1)

## 6.5.0 a school spell on a key or a staff key: its icon, wait and cost, no ranks
func _school_slot(me: Dictionary, r: Rect2, id: String, key: String, act: Callable, staff: bool) -> void:
	var w: World = m.world
	var col: Color = Magic.SCHOOL_COL.get(Magic.school_of(id), m.UI_BLUE)
	var cost := Magic.cost(w, me, id)
	var hov := _slot(r, Magic.icon_of(id), key, Magic.left(me, id), Magic.wait(w, me, id), float(me["mp"]) >= cost, act, col, str(ceili(cost)))
	m.draw_rect(Rect2(r.position + Vector2(3, r.size.y - 5.0), Vector2(r.size.x - 6.0, 2)), Color(col, 0.85)) # the school's stripe
	if hov:
		var lines: Array = [[Magic.words_of(id) + ".", m.UI_TEXT], [Magic.info(w, me, id), col]]
		lines.append(["A spell of your staff, +20% while you hold it" if staff else "Change the spell keys in the Spellbook (%s)" % m.ctl.name("skills"), m.UI_DIM])
		tip(Vector2(r.get_center().x, r.position.y - 28.0), Magic.name_of(id), lines, col)

func _cast_staff(k: int) -> void:
	if not m.world.is_safe: m.net.send_inv("spell", 5 + k)

func draw(vs: Vector2, me: Dictionary) -> void:
	var w: World = m.world
	var cls := str(me["cls"])
	var fury := w.uses_fury(me)
	var sps: Array = Magic.staff_spells(Magic.held_staff(me)) # 6.5.0 a staff adds its 3 spells
	var stx := 12.0 + sps.size() * 46.0 if not sps.is_empty() else 0.0
	# 6.8.0 a narrow screen (4:3, 5:4, 16:10, the default 10:7 window) has no room for the staff spells on the
	# bar: the mana globe went off the edge under the side buttons. They get a small plate over the potion.
	var raised := staff_raised(sps.size(), vs.x)
	if raised: stx = 0.0
	var total := STEP * 7.0 + 12.0 + 46.0 * 2.0 + stx
	var x := roundf(vs.x * 0.5 - total * 0.5); var y := vs.y - 72.0
	var gl := Vector2(x - 56.0, vs.y - 54.0); var gr := Vector2(x + total + 52.0, vs.y - 54.0)
	# The plate behind everything
	var plate := Rect2(x - 40.0, vs.y - 80.0, total + 76.0, 80.0)
	m._grad(plate, Color(0.13, 0.11, 0.12, 0.96), Color(0.04, 0.035, 0.045, 0.98))
	m.draw_rect(Rect2(plate.position, Vector2(plate.size.x, 2)), Color(0.72, 0.55, 0.26))
	m.draw_rect(Rect2(plate.position + Vector2(0, 2), Vector2(plate.size.x, 1)), Color(0, 0, 0, 0.8))
	# XP along the bottom
	var xr := Rect2(x, vs.y - 7.0, total, 5.0)
	m._bar(xr, float(me["xp"]) / maxf(1.0, float(w.xp_for_next(int(me["lv"])))), Color(0.62, 0.42, 0.95))
	for k in range(1, 10): m.draw_rect(Rect2(x + total * k / 10.0, vs.y - 7.0, 1, 5), Color(0, 0, 0, 0.7))
	if _hov(xr.grow(3)): tip(Vector2(vs.x * 0.5, vs.y - 84), "Level %d" % int(me["lv"]), [["%s of %s XP" % [m._short(int(me["xp"])), m._short(w.xp_for_next(int(me["lv"])))], m.UI_TEXT]], m.UI_VIOLET)
	# Abilities
	var free := w.ab_points(me)
	for i in 7:
		var r := Rect2(x + i * STEP, y, SLOT, SLOT)
		var known := w.ab_known(me, i); var up := w.ab_up(me, i)
		var left := 0.0; var full := 1.0; var ok := true; var note := ""
		var accent: Color = Color(1.0, 0.5, 0.2) if fury else Color(0.45, 0.62, 1.0)
		if i == 6:
			var ur := clampf(float(me.get("ult", 0)) / float(World.ULT_MAX), 0.0, 1.0)
			accent = m.UI_GOLD; left = 0.0
			if ur >= 1.0:
				m._glow(r.get_center(), 48.0 + sin(w.time_s * 6.0) * 5.0, Color(1.0, 0.75, 0.2, 0.75))
				m.draw_arc(r.get_center(), 38.0, w.time_s * 2.0, w.time_s * 2.0 + TAU * 0.75, 26, Color(1.0, 0.85, 0.4, 0.8), 2.0)
			else: ok = false
			var hov6 := _slot(r, icon_of(cls, i), key_of(i), 0.0, 1.0, true, _cast.bind(i), accent if ur >= 1.0 else Color(0.34, 0.29, 0.22), "")
			if ur < 1.0:
				_pie(r.get_center(), SLOT * 0.5 - 2.0, 1.0 - ur)
				m._to(Vector2(r.position.x, r.get_center().y + 6), "%d%%" % int(ur * 100.0), 14, m.UI_TEXT, SLOT, 1)
			if hov6: _ability_tip(me, i, r)
		elif Magic.slot(me, i - 1) == "-": # 6.5.0 an empty spell key
			m._btns.append([r, func(): pass])
			m._box(r.grow(2), Color(0, 0, 0, 0.6), Color(0, 0, 0, 0), 7)
			m._box(r, Color(0.06, 0.055, 0.07, 0.9), Color(0.3, 0.26, 0.2), 5, 2)
			m._to(Vector2(r.position.x, r.get_center().y + 5), "EMPTY", 10, m.UI_DIM, SLOT, 1)
			if _hov(r): tip(Vector2(r.get_center().x, r.position.y - 28.0), "Empty key", [["Put a spell here in the Spellbook (%s)" % m.ctl.name("skills"), m.UI_DIM]], m.UI_DIM)
			continue
		elif Magic.slot(me, i - 1) != "": # 6.5.0 a school spell on this key
			_school_slot(me, r, Magic.slot(me, i - 1), key_of(i), _cast.bind(i), false)
			continue
		else:
			var cost := cost_of(me, i)
			ok = float(me["mp"]) >= cost
			full = skill_wait(me, i)
			if i == 0: left = float(me.get("skill_cd", 0.0))
			elif me.get("sp_cd", null) is Array: left = float(Spells.cds(me)[i - 1])
			note = str(ceili(cost)) if known else ""
			if _slot(r, icon_of(cls, i), key_of(i), left, full, ok, _cast.bind(i), accent, note, known): _ability_tip(me, i, r)
			if not known:
				m._to(Vector2(r.position.x, r.get_center().y + 2), "LEVEL", 9, m.UI_DIM, SLOT, 1)
				m._to(Vector2(r.position.x, r.get_center().y + 16), str(Spells.LEVELS[i - 1]), 14, m.UI_DIM, SLOT, 1)
		# rank pips on the left edge
		for k in up: m.draw_rect(Rect2(r.position + Vector2(3, SLOT - 14.0 - k * 4.0), Vector2(5, 3)), m.UI_GOLD)
		if known and w.aug_pending(me, i) > 0: # an Empower waits: a violet star on the corner
			var sc := r.position + Vector2(SLOT - 9.0, 9.0)
			m._glow(sc, 14.0 + sin(w.time_s * 6.0) * 3.0, Color(World.AUG_COL, 0.7))
			var pts := PackedVector2Array()
			for k in 10: pts.append(sc + Vector2.from_angle(-PI * 0.5 + k * PI / 5.0) * (7.0 if k % 2 == 0 else 3.0))
			m.draw_colored_polygon(pts, World.AUG_COL)
		if free > 0 and w.ab_can(me, i): # a point to spend here
			var pr := Rect2(r.get_center().x - 10, y - 24, 20, 18)
			m._btns.append([pr, m.net.send_inv.bind("ability", i)])
			m._box(pr, Color(0.55, 0.38, 0.06) if not _hov(pr) else Color(0.95, 0.7, 0.2), Color(1.0, 0.85, 0.4), 5, 2)
			m.draw_rect(Rect2(pr.get_center() - Vector2(5, 1), Vector2(10, 2)), Color.WHITE)
			m.draw_rect(Rect2(pr.get_center() - Vector2(1, 5), Vector2(2, 10)), Color.WHITE)
			if _hov(pr): _ability_tip(me, i, r)
	# Dash and potion
	var dx := x + STEP * 7.0 + 12.0
	var dash_full := w.dash_cd_full(me)
	var St := World.Stamina
	if _slot(Rect2(dx, y + 8, 42, 42), "sp_dash", m.ctl.name("dash"), float(me.get("dash_cd", 0.0)), dash_full, St.can_dash(me), func(): m.click_dash = true, Color(0.5, 0.85, 1.0)):
		tip(Vector2(dx + 21, y), "Dash", [["A quick step that nothing can hurt. It also crosses lava.", m.UI_TEXT], ["Costs %d stamina. Hold %s to run." % [int(St.dash_cost(me)), m.ctl.name("dash")], St.COL]], Color(0.5, 0.85, 1.0))
	# 6.2.0 the stamina bar over dash and potion: only the dash and running use it
	var sr := Rect2(dx, y - 1, 88, 7)
	var sf := clampf(St.of(me) / St.max_of(me), 0.0, 1.0)
	m.draw_rect(sr, Color(0, 0, 0, 0.7))
	var scol: Color = Color(0.9, 0.35, 0.25) if bool(me.get("winded", false)) else (St.COL if St.can_dash(me) else St.COL.darkened(0.45))
	m.draw_rect(Rect2(sr.position + Vector2(1, 1), Vector2((sr.size.x - 2) * sf, sr.size.y - 2)), scol)
	m.draw_rect(Rect2(sr.position.x + 1 + (sr.size.x - 2) * St.DASH_COST / St.max_of(me), sr.position.y, 1, sr.size.y), Color(0, 0, 0, 0.8))
	if Rect2(sr.position - Vector2(0, 4), sr.size + Vector2(0, 8)).has_point(m.get_local_mouse_position()):
		tip(Vector2(dx + 44, y - 4), "Stamina %d / %d" % [int(St.of(me)), int(St.max_of(me))], [["The dash costs %d. Holding %s runs %d%% faster and drains it." % [int(St.dash_cost(me)), m.ctl.name("dash"), int(round((St.RUN_MULT - 1.0) * 100.0))], m.UI_TEXT], ["Attacks never use it. It refills a moment after you stop. Light armor refills it faster, heavy armor slower.", m.UI_DIM]], St.COL)
	if _slot(Rect2(dx + 46, y + 8, 42, 42), "sp_i_potion", m.ctl.name("potion"), 0.0, 1.0, int(me["pot"]) > 0, func(): m.click_pot = true, Color(0.95, 0.35, 0.4), "x%d" % int(me["pot"])):
		tip(Vector2(dx + 67, y), "Potion", [["Heals 30% of your life and cures poison. You have %d." % int(me["pot"]), m.UI_TEXT]], m.UI_RED)
	# 6.5.0 the held staff's 3 spells, after the potion
	var sx := x + total + 30.0 - sps.size() * 46.0 # raised: the row ends where the plate does
	if raised and not sps.is_empty():
		var rp := Rect2(sx - 8.0, vs.y - 128.0, sps.size() * 46.0 + 12.0, 50.0) # under the sanctuary shop strip
		m._grad(rp, Color(0.13, 0.11, 0.12, 0.96), Color(0.04, 0.035, 0.045, 0.98))
		m.draw_rect(Rect2(rp.position, Vector2(rp.size.x, 2)), Color(0.72, 0.55, 0.26))
	for k in sps.size():
		var sr2 := Rect2(dx + 46.0 * 2.0 + 12.0 + k * 46.0, y + 8, 42, 42)
		if raised: sr2 = Rect2(sx + k * 46.0, vs.y - 123.0, 42, 42)
		_school_slot(me, sr2, str(sps[k]), m.ctl.name("staff%d" % (k + 1)), _cast_staff.bind(k), true)
	# Globes
	var hr := float(me["hp"]) / maxf(1.0, float(me["max_hp"]))
	if hr <= 0.3: m._glow(gl, 78.0, Color(1.0, 0.1, 0.1, 0.35 + sin(w.time_s * 8.0) * 0.2))
	_globe(gl, 42.0, hr, Color(0.82, 0.10, 0.12) if float(me.get("poison_t", 0.0)) <= 0.0 else Color(0.35, 0.65, 0.15), m._short(int(me["hp"])), "of " + m._short(int(me["max_hp"])), 0.0)
	if int(me.get("bone", 0)) > 0:
		m.draw_arc(gl, 48.0, -PI * 0.5, -PI * 0.5 + TAU * clampf(float(me["bone"]) / maxf(1.0, float(me["max_hp"])), 0.0, 1.0), 30, Color(0.9, 0.95, 1.0), 4.0)
	var mr := float(me["mp"]) / maxf(1.0, float(me["max_mp"]))
	if fury:
		if w.fury_full(me): m._glow(gr, 76.0 + sin(w.time_s * 10.0) * 5.0, Color(1.0, 0.4, 0.05, 0.6))
		_globe(gr, 42.0, mr, Color(0.8, 0.25, 0.05).lerp(Color(1.0, 0.6, 0.1), mr), str(int(me["mp"])), "FURY", 2.0)
	else: _globe(gr, 42.0, mr, Color(0.14, 0.32, 0.92), m._short(int(me["mp"])), "of " + m._short(int(me["max_mp"])), 2.0)
	_buffs(vs, me)
	_side(vs, me)

func _ability_tip(me: Dictionary, i: int, r: Rect2) -> void:
	var w: World = m.world
	var cls := str(me["cls"]); var up := w.ab_up(me, i); var known := w.ab_known(me, i)
	var lines: Array = [[text_of(cls, i) + ".", m.UI_TEXT]]
	if not known: lines.append(["Learned at level %d" % Spells.LEVELS[i - 1], m.UI_RED])
	else:
		if i == 6: lines.append(["Charges as you hit and kill", m.UI_DIM])
		else: lines.append(["%d %s, every %.1f s" % [ceili(cost_of(me, i)), "fury" if w.uses_fury(me) else "mana", skill_wait(me, i)], m.UI_DIM])
		lines.append(["Rank %d of 10   %s" % [up + 1, rank_text(up)], m.UI_GOLD])
		if not w.augs_of(me, i).is_empty(): lines.append(["Empowers: " + aug_text(me, i), World.AUG_COL])
		if w.aug_pending(me, i) > 0: lines.append(["EMPOWER READY: pick one in the %s screen" % m.ctl.name("skills"), World.AUG_COL])
		elif up < World.AB_MAX: lines.append(["Ranks 4, 7 and 10 each let you pick an Empower", m.UI_DIM])
		if w.ab_can(me, i): lines.append(["Click + or press Ctrl+%s to raise it" % key_of(i), m.UI_GREEN])
	tip(Vector2(r.get_center().x, r.position.y - 28.0), w.ab_name(me, i), lines, m.CLS_COL.get(cls, m.UI_BLUE))

# ---------- buffs ----------
const BS := 34.0 ## size of a buff icon
var _bmax := {} ## the longest time seen of each running buff, for its sweep

## Over the action bar: what helps the hero on the left, what hurts on the right in red, each with a sweep
## of the time it has left. Ailments also carry their name, they are what kills.
func _buffs(vs: Vector2, me: Dictionary) -> void:
	var good: Array = []; var bad: Array = []
	for b in BUFFS:
		var t := float(me.get(b[0], 0.0))
		if t <= 0.0:
			_bmax.erase(b[0]); continue
		if b[0] == "bone_t" and int(me.get("bone", 0)) <= 0: continue
		var aura: bool = b[0] in ["grace_t", "wind_t", "prot_t"]
		if t > float(_bmax.get(b[0], 0.0)) + 0.05: _bmax[b[0]] = t # new or refreshed
		var sweep := 1.0 if aura else clampf(t / maxf(0.01, float(_bmax[b[0]])), 0.0, 1.0)
		(good if b[4] else bad).append([b[1], b[2], b[3], "" if aura else str(ceili(t)), b[4], sweep])
	if int(me.get("venom", 0)) > 0: good.append(["sp_poison_blade", "Venom", "Your next hits poison", str(int(me["venom"])), true, 1.0])
	if int(me.get("combo", 0)) >= 2: good.append(["sp_i_gold", "Combo", "Kills in a row", "x%d" % int(me["combo"]), true, 1.0])
	var pk := Pylons.active(me)
	if pk != "": good.append(["shrine", Pylons.NAME[pk], Pylons.INFO[pk], str(ceili(float(me["pyl_t"]))), true, 1.0])
	if float(me.get("mom_t", 0.0)) > 0.0 and int(me.get("mom", 0)) > 0: good.append(["sp_b_rage", "Momentum", "+%d%% damage from your kills" % (int(me["mom"]) * m.world.asp(me, "momentum")), "x%d" % int(me["mom"]), true, 1.0])
	if float(me.get("elx_t", 0.0)) > 0.0: good.append(["sp_b_renew", "Elixir", "+%d%% damage" % m.world.asp(me, "elixir"), str(ceili(float(me["elx_t"]))), true, 1.0])
	if m.world.asp(me, "bulwark") > 0 and m.world.time_s - float(me.get("hit_at", -99.0)) >= Aspects.BULWARK_WAIT: good.append(["sp_divine_shield", "Barrier", "The next blow is soaked up to %d%% of your life" % m.world.asp(me, "bulwark"), "", true, 1.0])
	if good.is_empty() and bad.is_empty(): return
	var step := BS + 6.0
	var gap := 18.0 if not good.is_empty() and not bad.is_empty() else 0.0
	var x := roundf(vs.x * 0.5 - (good.size() * step + gap + bad.size() * step - 6.0) * 0.5); var y := vs.y - 138.0
	for b in good:
		_buff(Rect2(x, y, BS, BS), b); x += step
	x += gap
	for b in bad:
		_buff(Rect2(x, y, BS, BS), b); x += step

func _buff(r: Rect2, b: Array) -> void:
	var good: bool = b[4]
	var c := r.get_center()
	var col: Color = Color(0.85, 0.68, 0.3) if good else m.UI_RED
	if not good: m._glow(c, 30.0 + sin(m.world.time_s * 7.0) * 4.0, Color(1.0, 0.12, 0.1, 0.45))
	m._box(r, Color(0.05, 0.05, 0.07, 0.92), col, 5, 2)
	m._sprite(b[0], c, 28.0)
	if float(b[5]) < 0.999: _pie(c, BS * 0.5 - 2.0, 1.0 - float(b[5]), Color(0, 0, 0, 0.55))
	if b[3] != "": m._to(r.position + Vector2(0, BS - 3.0), b[3], 11, Color.WHITE, BS - 3.0, 2)
	if not good: m._to(Vector2(c.x - 40.0, r.position.y - 4.0), b[1], 10, Color(1.0, 0.45, 0.4), 80.0, 1)
	if _hov(r): tip(Vector2(c.x, r.position.y - 6.0), b[1], [[b[2], m.UI_TEXT]], m.UI_GOLD if good else m.UI_RED)

# ---------- the small buttons on the right ----------
func _side(vs: Vector2, me: Dictionary) -> void:
	var tp: int = int(me.get("tp", 0)) + m.world.ab_points(me)
	var l := [["sp_i_bag", m.ctl.name("inventory"), "Inventory", m.open_bag, str(me["inv"].size())], ["sp_i_book", m.ctl.name("skills"), "Abilities and attributes", m.open_skills, str(tp) if tp > 0 else ""], ["sp_i_map", m.ctl.name("map"), "Map", func(): m.map_open = true, ""], ["sp_i_anvil", "ESC", "Menu", m.open_pause, ""]]
	for i in l.size():
		var r := Rect2(vs.x - 42.0, vs.y - 170.0 + i * 41.0, 36, 36)
		m._btns.append([r, l[i][3]])
		var hov := _hov(r); var glow: bool = i == 1 and tp > 0
		if glow: m._glow(r.get_center(), 34.0 + sin(m.world.time_s * 4.0) * 4.0, Color(1.0, 0.75, 0.2, 0.6))
		m._box(r, Color(0.07, 0.06, 0.08, 0.92), m.UI_GOLD if hov or glow else Color(0.42, 0.34, 0.2), 6, 2)
		m._sprite(l[i][0], r.get_center() - Vector2(0, 3), 26.0, false, Color.WHITE if hov else Color(0.85, 0.85, 0.85))
		m._to(r.position + Vector2(0, 34), l[i][1], 10, m.UI_GOLD, 36, 1)
		if l[i][4] != "": m._to(r.position + Vector2(0, 11), l[i][4], 11, m.UI_GOLD if glow else m.UI_TEXT, 34, 2)
		if hov: tip(Vector2(vs.x - 140.0, r.position.y + 34.0), l[i][2], [["Key %s" % l[i][1], m.UI_DIM]], m.UI_GOLD)

## Who you are, small, on the top left corner
func card(me: Dictionary) -> void:
	var col: Color = m.CLS_COL.get(me["cls"], m.UI_BLUE)
	var r := Rect2(8, 8, 196, 48)
	m._grad(r, Color(0.12, 0.10, 0.12, 0.9), Color(0.04, 0.04, 0.05, 0.9))
	m._box(r, Color(0, 0, 0, 0), Color(0.42, 0.34, 0.2), 4, 1)
	m._box(Rect2(12, 12, 40, 40), col.darkened(0.6), col, 5, 2)
	m._draw_doll(str(me["cls"]), me["gear"], Vector2(32, 31), 38.0)
	m._box(Rect2(40, 40, 22, 15), Color(0.06, 0.05, 0.06), m.UI_GOLD, 4)
	m._t(Vector2(40, 52), str(int(me["lv"])), 11, m.UI_GOLD, 22, 1)
	m._t(Vector2(68, 26), str(me["name"]).substr(0, 14), 13, col, 76)
	m._sprite("sp_i_gold", Vector2(152, 21), 18.0)
	m._t(Vector2(162, 26), m._short(int(me["gold"])), 12, m.UI_GOLD)
	m._t(Vector2(68, 46), "ATK %s   DEF %s" % [m._short(int(me["atk"]) + m.world.gear_stat(me, "atk")), m._short(int(me["def"]) + m.world.gear_stat(me, "def"))], 11, m.UI_DIM)
