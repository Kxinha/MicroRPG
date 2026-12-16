extends RefCounted
# The screen of key T: the abilities and their ranks, and the attributes (6.4.0, were the talents).
const Spells := preload("res://spells.gd")
const Attrs := preload("res://attrs.gd")
const Magic := preload("res://magic.gd")
const W := 720.0
const H := 520.0
var m: Node2D
var tab := 1 # 0 attributes, 1 abilities, 2 spellbook (6.5.0)
const TABS := [1, 0, 2] # the order of the tab buttons
var book_sel := "fire_bolt" # the spell picked on the spellbook page
var attr := 0 # the attribute shown on the attributes page
var sub := 0 # its sub skill under the keys
var _aug_hint := "" # what the Empower chip under the mouse does, shown on the bottom line

func _init(main: Node2D) -> void:
	m = main

func open(me: Dictionary) -> void:
	tab = 0 if int(me.get("tp", 0)) > 0 and m.world.ab_points(me) <= 0 else 1

func key(k: int, act := "") -> bool: # false closes it; act is the game action of the key
	if k == KEY_ESCAPE: return false
	if k in [KEY_TAB, KEY_RIGHT]: tab = TABS[(TABS.find(tab) + 1) % TABS.size()]
	elif k == KEY_LEFT: tab = TABS[(TABS.find(tab) + TABS.size() - 1) % TABS.size()]
	elif tab == 2:
		var si: int = m.Controls.SLOTS.find(act)
		if si >= 1 and si <= 5: _put(si - 1, Magic.ORDER.find(book_sel))
		elif k in [KEY_UP, KEY_W, KEY_DOWN, KEY_S]:
			var n := Magic.ORDER.find(book_sel) + (-4 if k in [KEY_UP, KEY_W] else 4)
			book_sel = Magic.ORDER[posmod(n, Magic.ORDER.size())]
	elif tab == 0:
		if k >= KEY_1 and k <= KEY_9 and k - KEY_1 < Attrs.LIST.size(): _pick(k - KEY_1)
		elif k in [KEY_UP, KEY_W]: sub = maxi(0, sub - 1)
		elif k in [KEY_DOWN, KEY_S]: sub = mini(Attrs.LIST[attr][4].size() - 1, sub + 1)
		elif k in [KEY_ENTER, KEY_KP_ENTER, KEY_SPACE]: m.net.send_inv("attr", Attrs.code(str(Attrs.LIST[attr][4][sub][0])))
	else:
		var i: int = m.Controls.SLOTS.find(act)
		if i >= 0: m.net.send_inv("ability", i)
	return true

func draw(vs: Vector2, me: Dictionary) -> void:
	var r := Rect2(vs * 0.5 - Vector2(W, H) * 0.5, Vector2(W, H))
	m._panel(r, ["ATTRIBUTES", "ABILITIES", "SPELLBOOK"][tab], m.UI_GOLD, 0.55)
	var ap: int = m.world.ab_points(me); var tp := int(me.get("tp", 0))
	for i in 3:
		var b := Rect2(r.end.x - 498 + i * 164, r.position.y + 9, 156, 30)
		var t: int = TABS[i]
		m._btn(b, func(): tab = t, tab == t, m.UI_GOLD)
		m._t(b.position + Vector2(10, 20), ["Abilities", "Attributes", "Spellbook"][i], 14, m.UI_TEXT)
		var note := "%d known" % Magic.known(me).size()
		if i < 2:
			var n: int = [ap, tp][i]
			note = "%d point%s" % [n, "" if n == 1 else "s"]
		m._t(b.position + Vector2(0, 20), note, 12, m.UI_GOLD if i < 2 and [ap, tp][i] > 0 else m.UI_DIM, 146, 2)
	if tab == 1: _abilities(r, me, ap)
	elif tab == 2: _book(r, me)
	else: _talents(r, me, tp)
	var foot: String = ["1 to %d attribute, Up Down and Enter, or click" % Attrs.LIST.size(), "Click or the ability keys raise a rank", "Click a spell, then a key. Spell keys put it there too"][tab]
	m._t(Vector2(r.position.x, r.end.y - 12), foot + "   |   TAB changes page   |   %s or ESC closes" % m.ctl.name("skills"), 11, m.UI_DIM, W, 1)

func _abilities(r: Rect2, me: Dictionary, ap: int) -> void:
	var w: World = m.world
	var cls := str(me["cls"])
	var x := r.position.x + 18; var y := r.position.y + 50
	for i in 7:
		var b := Rect2(x, y + i * 56.0, W - 36.0, 52)
		var up := w.ab_up(me, i); var known := w.ab_known(me, i); var can := w.ab_can(me, i)
		m._btn(b, m.net.send_inv.bind("ability", i), can, m.UI_GOLD if can else m.UI_LINE)
		var ic := Rect2(b.position + Vector2(5, 4), Vector2(44, 44))
		m._grad(ic, Color(0.2, 0.17, 0.2), Color(0.05, 0.05, 0.07))
		m._sprite(m.hud.icon_of(cls, i), ic.get_center(), 40.0, false, Color.WHITE if known else Color(0.2, 0.2, 0.24))
		m._box(ic, Color(0, 0, 0, 0), m.UI_GOLD if known else m.UI_LINE, 5, 2)
		m._key(b.position + Vector2(58, 6), m.hud.key_of(i), maxf(22.0, 10.0 + m.hud.key_of(i).length() * 7.0))
		m._t(b.position + Vector2(maxf(86.0, 74.0 + m.hud.key_of(i).length() * 7.0), 21), w.ab_name(me, i), 15, m.UI_TEXT if known else m.UI_DIM)
		if not known: m._t(b.position + Vector2(0, 20), "learned at level %d" % Spells.LEVELS[i - 1], 12, m.UI_RED, b.size.x - 12, 2)
		var pend := w.aug_pending(me, i) if known else 0
		if pend <= 0: m._t(b.position + Vector2(58, 36), m.hud.text_of(cls, i), 11, m.UI_DIM, 392)
		if not known: continue
		var tag: String = m.hud.aug_text(me, i)
		if pend > 0: tag = (tag + "   " if tag != "" else "") + "PICK AN EMPOWER"
		if tag != "": m._t(b.position + Vector2(58, 21), tag, 11, World.AUG_COL, 392, 2)
		if pend > 0: _aug_chips(b, me, i)
		else: m._t(b.position + Vector2(58, 48), ("Now " + m.hud.rank_text(up)) if up > 0 else "Each rank: +12% power, +5% area, +6% time, -3.5% wait, -3% cost", 10, m.UI_GREEN if up > 0 else Color(m.UI_DIM, 0.7), 392)
		# ten ranks
		for k in 10:
			var pr := Rect2(b.position + Vector2(458 + k * 11, 13), Vector2(9, 11))
			m._box(pr, m.UI_GOLD if k <= up else Color(0.03, 0.03, 0.04), Color(0.5, 0.38, 0.14), 3)
		m._t(b.position + Vector2(458, 42), "Rank %d of 10" % (up + 1), 11, m.UI_TEXT)
		if up >= World.AB_MAX: m._t(b.position + Vector2(0, 32), "MAX", 14, m.UI_GOLD, b.size.x - 34, 2)
		else:
			var c := w.ab_cost(up)
			var pb := Rect2(b.end.x - 108, b.position.y + 9, 98, 34)
			m._grad(pb, Color(0.62, 0.43, 0.1) if can else Color(0.14, 0.13, 0.15), Color(0.32, 0.2, 0.03) if can else Color(0.08, 0.08, 0.09))
			m._box(pb, Color(0, 0, 0, 0), m.UI_GOLD if can else m.UI_LINE, 5, 1)
			m._t(pb.position + Vector2(0, 22), "+ %d point%s" % [c, "" if c == 1 else "s"], 13, Color.WHITE if can else m.UI_DIM, 98, 1)
	y += 7 * 56.0
	var ps: Array = World.PASSIVES[cls]
	m._t(Vector2(x, y + 10), "Always on   %s: %s" % [ps[0], ps[1]], 11, m.CLS_COL.get(cls, m.UI_BLUE), W - 36.0, 1)
	if World.AURAS.has(cls): m._t(Vector2(x, y + 25), "Aura   %s: %s" % [World.AURAS[cls][0], World.AURAS[cls][1]], 11, m.UI_GREEN, W - 36.0, 1)
	if _aug_hint != "": m._t(Vector2(x, y + 40), _aug_hint, 12, World.AUG_COL, W - 36.0, 1)
	else: m._t(Vector2(x, y + 40), "A point per level, ranks 6 to 10 cost two. Ranks 4, 7, 10: pick an Empower. Ranks 5, 10: one more minion.", 11, m.UI_DIM, W - 36.0, 1)
	_aug_hint = ""

## The Empower pick of a row: one chip per choice, clicked after the row button so the chip wins
func _aug_chips(b: Rect2, me: Dictionary, i: int) -> void:
	var w: World = m.world
	var ch: Array = w.aug_choices(i)
	for c in ch.size():
		var cr := Rect2(b.position + Vector2(58 + c * 79.0, 29), Vector2(75, 20))
		var hov: bool = m._btn(cr, m.net.send_inv.bind("aug", i * 10 + c), false, World.AUG_COL)
		m._box(cr, Color(0, 0, 0, 0), World.AUG_COL, 5, 1)
		m._t(cr.position + Vector2(0, 14), str(World.AUGS[ch[c]][0]), 11, Color.WHITE, cr.size.x, 1)
		if hov: _aug_hint = str(World.AUGS[ch[c]][0]) + ": " + str(World.AUGS[ch[c]][1]) + ". Picking it again later stacks it."

## 6.4.0 the attributes page: the seven attributes on the left, the sub skills of the chosen one on the right
func _pick(ai: int) -> void:
	attr = clampi(ai, 0, Attrs.LIST.size() - 1); sub = 0

func _talents(r: Rect2, me: Dictionary, pts: int) -> void:
	var x := r.position.x + 18; var y := r.position.y + 50
	var step := minf(56.0, 404.0 / Attrs.LIST.size()) # 6.5.0 an 8th: the schools
	for ai in Attrs.LIST.size():
		var a: Array = Attrs.LIST[ai]
		var b := Rect2(x, y + ai * step, 206, step - 4.0)
		var col: Color = a[2]
		m._btn(b, _pick.bind(ai), attr == ai, col)
		m._key(b.position + Vector2(10, 6), str(ai + 1), 20)
		m._t(b.position + Vector2(38, 20), str(a[1]), 15, col)
		var n := Attrs.points_in(me, ai)
		m._t(b.position + Vector2(0, 20), str(n), 15, m.UI_TEXT if n > 0 else m.UI_DIM, 194, 2)
		m._t(b.position + Vector2(38, step - 13.0), str(a[3]), 10, m.UI_DIM, 160)
	var at: Array = Attrs.LIST[attr]
	var subs: Array = at[4]
	sub = clampi(sub, 0, subs.size() - 1)
	var rx := x + 220.0; var rw := r.end.x - 18.0 - rx
	m._t(Vector2(rx + 4, y + 18), str(at[1]).to_upper(), 17, at[2])
	m._t(Vector2(rx, y + 18), "%d point%s to spend" % [pts, "" if pts == 1 else "s"], 13, m.UI_GOLD if pts > 0 else m.UI_DIM, rw - 4, 2)
	var rh := minf(46.0, 362.0 / subs.size())
	for si in subs.size():
		var s: Array = subs[si]
		var key := str(s[0])
		var rk := Attrs.rank(me, key)
		var can := Attrs.can(me, key)
		var b := Rect2(rx, y + 30 + si * rh, rw, rh - 4)
		if m._btn(b, m.net.send_inv.bind("attr", Attrs.code(key)), si == sub, at[2] if can else m.UI_LINE): sub = si
		m._t(b.position + Vector2(12, 17), str(s[1]), 13, m.UI_TEXT if rk > 0 else m.UI_DIM)
		var now := Attrs.words(key, rk) if rk > 0 else "Rank 1: " + Attrs.words(key, 1)
		m._t(b.position + Vector2(12, rh - 10), now, 10, m.UI_GREEN if rk > 0 else Color(m.UI_DIM, 0.8), rw - 56)
		for k in Attrs.MAX:
			m._box(Rect2(b.position + Vector2(rw - 216 + k * 9, 8), Vector2(7, 9)), at[2] if k < rk else Color(0.03, 0.03, 0.04), Color(at[2], 0.45), 2)
		if rk >= Attrs.MAX: m._t(b.position + Vector2(0, 21), "MAX", 13, m.UI_GOLD, rw - 10, 2)
		else:
			var c := Attrs.cost(rk)
			m._t(b.position + Vector2(0, 21), "+ %d" % c, 13, Color.WHITE if can else m.UI_DIM, rw - 10, 2)
	m._t(Vector2(rx, r.end.y - 34), "A point per level, 3 per ascension. Ranks 5 to 8 cost 2, ranks 9 and 10 cost 3.", 10, m.UI_DIM, rw, 1)

# ---------------------------------------------------------------- 6.5.0 the spellbook
## Puts spell number v of Magic.ORDER (or Magic.CLASS_SPELL / Magic.EMPTY) on spell key i
func _put(i: int, v: int) -> void:
	if v < 0: return
	m.net.send_inv("slot", i * 64 + v)

func _pick_spell(id: String) -> void:
	book_sel = id

## Every school spell: the 7 schools in rows, known ones bright. On the right the one picked and the 5 keys
func _book(r: Rect2, me: Dictionary) -> void:
	var w: World = m.world
	var x := r.position.x + 18; var y := r.position.y + 52
	var sl := Magic.slots(me)
	for si in Magic.SCHOOLS.size():
		var sch: String = Magic.SCHOOLS[si]
		var col: Color = Magic.SCHOOL_COL[sch]
		var ry := y + si * 52.0
		m._t(Vector2(x, ry + 20), str(Magic.SCHOOL_NAME[sch]), 14, col)
		var rk := Attrs.rank(me, "s_" + sch)
		m._t(Vector2(x, ry + 38), "rank %d" % rk if rk > 0 else "no ranks", 10, m.UI_TEXT if rk > 0 else m.UI_DIM)
		var four: Array = Magic.ORDER.filter(func(id): return Magic.school_of(id) == sch)
		for n in four.size():
			var id: String = four[n]
			var cr := Rect2(x + 84 + n * 52.0, ry, 48, 48)
			var known := Magic.knows(me, id)
			m._btn(cr, _pick_spell.bind(id), book_sel == id, col)
			m._sprite(Magic.icon_of(id), cr.get_center(), 40.0, false, Color.WHITE if known else Color(0.22, 0.22, 0.26))
			if not known: m._t(cr.position + Vector2(0, 44), "R%d" % Magic.LEARN_AT[n], 10, Color(col, 0.7), 44, 2)
			var on_key := sl.find(id)
			if on_key >= 0: m._key(cr.position + Vector2(2, 2), m.hud.key_of(on_key + 1), 18)
	# the picked spell
	var rx := x + 300.0; var rw := r.end.x - 18.0 - rx
	var id := book_sel
	var col: Color = Magic.SCHOOL_COL[Magic.school_of(id)]
	var known := Magic.knows(me, id)
	m._box(Rect2(rx, y, rw, 148), Color(0.05, 0.045, 0.06, 0.9), Color(col, 0.6), 6, 1)
	m._sprite(Magic.icon_of(id), Vector2(rx + 34, y + 34), 52.0, false, Color.WHITE if known else Color(0.35, 0.35, 0.4))
	m._t(Vector2(rx + 68, y + 24), Magic.name_of(id).to_upper(), 16, col)
	m._t(Vector2(rx + 68, y + 44), Magic.info(w, me, id), 11, m.UI_TEXT, rw - 76)
	m.draw_multiline_string(ThemeDB.fallback_font, Vector2(rx + 12, y + 82), Magic.words_of(id) + ".", HORIZONTAL_ALIGNMENT_LEFT, rw - 24, m.fs(12), 3, m.UI_TEXT)
	var how := "KNOWN FOR GOOD" if known else "Learn it with a scroll, or %s rank %d in Attributes" % [Magic.SCHOOL_NAME[Magic.school_of(id)], Magic.LEARN_AT[int(Magic.SPELLS[id][2])]]
	m._t(Vector2(rx + 12, y + 136), how, 11, m.UI_GREEN if known else m.UI_RED, rw - 24)
	# the five keys
	var ky := y + 162.0
	m._t(Vector2(rx, ky + 12), "SPELL KEYS", 13, m.UI_GOLD)
	m._t(Vector2(rx, ky + 12), "click a key to put %s there" % Magic.name_of(id) if known else "pick a known spell first", 10, m.UI_DIM, rw, 2)
	var cls := str(me["cls"])
	var kw := (rw - 4.0 * 6.0) / 5.0
	for i in 5:
		var kx := rx + i * (kw + 6.0)
		var b := Rect2(kx, ky + 22, kw, 70)
		var cur := str(sl[i])
		var put := Magic.ORDER.find(id) if known else -1
		m._btn(b, _put.bind(i, put), cur == id, col)
		m._key(Vector2(b.get_center().x - 14, b.position.y + 4), m.hud.key_of(i + 1), 28)
		if cur == "-": m._t(b.position + Vector2(0, 50), "EMPTY", 11, m.UI_DIM, kw, 1)
		elif cur == "":
			var ck: bool = w.ab_known(me, i + 1)
			m._sprite(m.hud.icon_of(cls, i + 1), b.get_center() + Vector2(0, 8), 34.0, false, Color.WHITE if ck else Color(0.25, 0.25, 0.3))
			m._t(b.position + Vector2(0, 66), "class", 9, m.UI_DIM, kw, 1)
		else:
			m._sprite(Magic.icon_of(cur), b.get_center() + Vector2(0, 8), 34.0)
			m._t(b.position + Vector2(0, 66), Magic.name_of(cur), 9, Magic.SCHOOL_COL[Magic.school_of(cur)], kw, 1)
		var cb := Rect2(kx, ky + 96, kw, 20); var eb := Rect2(kx, ky + 120, kw, 20)
		m._btn(cb, _put.bind(i, Magic.CLASS_SPELL), cur == "", m.UI_LINE)
		m._t(cb.position + Vector2(0, 14), "Class", 11, m.UI_TEXT if cur != "" else m.UI_DIM, kw, 1)
		m._btn(eb, _put.bind(i, Magic.EMPTY), cur == "-", m.UI_LINE)
		m._t(eb.position + Vector2(0, 14), "Empty", 11, m.UI_TEXT if cur != "-" else m.UI_DIM, kw, 1)
	# the staff
	var sy := ky + 156.0
	var st := Magic.held_staff(me)
	if st.is_empty():
		m._t(Vector2(rx, sy + 12), "A Staff, Wand or Scepter in hand adds its 3 spells on %s, %s, %s, 20%% stronger." % [m.ctl.name("staff1"), m.ctl.name("staff2"), m.ctl.name("staff3")], 11, m.UI_DIM, rw)
	else:
		var names: PackedStringArray = []
		for sid in Magic.staff_spells(st): names.append(Magic.name_of(str(sid)))
		m._t(Vector2(rx, sy + 12), "YOUR %s  (%s, %s, %s)" % [str(st.get("wt", "Staff")).to_upper(), m.ctl.name("staff1"), m.ctl.name("staff2"), m.ctl.name("staff3")], 12, Magic.SCHOOL_COL.get(Magic.staff_school(st), m.UI_GOLD))
		m._t(Vector2(rx, sy + 30), ", ".join(names), 11, m.UI_TEXT, rw)
	m.draw_multiline_string(ThemeDB.fallback_font, Vector2(rx, sy + 56), "Scrolls drop from bosses, elites and chests, and the Market sells them. Read one and the spell is yours for good. Schools ranks teach at 1, 4, 7 and 10.", HORIZONTAL_ALIGNMENT_LEFT, rw, m.fs(10), 4, m.UI_DIM)
