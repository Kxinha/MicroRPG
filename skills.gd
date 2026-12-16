extends RefCounted
# The screen of key T: the abilities and their ranks, and the attributes (6.4.0, were the talents).
const Spells := preload("res://spells.gd")
const Attrs := preload("res://attrs.gd")
const W := 720.0
const H := 520.0
var m: Node2D
var tab := 1 # 0 attributes, 1 abilities
var attr := 0 # the attribute shown on the attributes page
var sub := 0 # its sub skill under the keys
var _aug_hint := "" # what the Empower chip under the mouse does, shown on the bottom line

func _init(main: Node2D) -> void:
	m = main

func open(me: Dictionary) -> void:
	tab = 0 if int(me.get("tp", 0)) > 0 and m.world.ab_points(me) <= 0 else 1

func key(k: int, act := "") -> bool: # false closes it; act is the game action of the key
	if k == KEY_ESCAPE: return false
	if k in [KEY_TAB, KEY_LEFT, KEY_RIGHT]: tab = 1 - tab
	elif tab == 0:
		if k >= KEY_1 and k <= KEY_7: _pick(k - KEY_1)
		elif k in [KEY_UP, KEY_W]: sub = maxi(0, sub - 1)
		elif k in [KEY_DOWN, KEY_S]: sub = mini(Attrs.LIST[attr][4].size() - 1, sub + 1)
		elif k in [KEY_ENTER, KEY_KP_ENTER, KEY_SPACE]: m.net.send_inv("attr", Attrs.code(str(Attrs.LIST[attr][4][sub][0])))
	else:
		var i: int = m.Controls.SLOTS.find(act)
		if i >= 0: m.net.send_inv("ability", i)
	return true

func draw(vs: Vector2, me: Dictionary) -> void:
	var r := Rect2(vs * 0.5 - Vector2(W, H) * 0.5, Vector2(W, H))
	m._panel(r, "ABILITIES" if tab == 1 else "ATTRIBUTES", m.UI_GOLD, 0.55)
	var ap: int = m.world.ab_points(me); var tp := int(me.get("tp", 0))
	for i in 2:
		var b := Rect2(r.end.x - 396 + i * 186, r.position.y + 9, 178, 30)
		var t: int = [1, 0][i]; var n: int = [ap, tp][i]
		m._btn(b, func(): tab = t, tab == t, m.UI_GOLD)
		m._t(b.position + Vector2(12, 20), ["Abilities", "Attributes"][i], 14, m.UI_TEXT)
		m._t(b.position + Vector2(0, 20), "%d point%s" % [n, "" if n == 1 else "s"], 12, m.UI_GOLD if n > 0 else m.UI_DIM, 166, 2)
	if tab == 1: _abilities(r, me, ap)
	else: _talents(r, me, tp)
	m._t(Vector2(r.position.x, r.end.y - 12), ("Click or the ability keys raise a rank" if tab == 1 else "1 to 7 attribute, Up Down and Enter, or click") + "   |   TAB changes page   |   %s or ESC closes" % m.ctl.name("skills"), 11, m.UI_DIM, W, 1)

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
	for ai in Attrs.LIST.size():
		var a: Array = Attrs.LIST[ai]
		var b := Rect2(x, y + ai * 56.0, 206, 52)
		var col: Color = a[2]
		m._btn(b, _pick.bind(ai), attr == ai, col)
		m._key(b.position + Vector2(10, 8), str(ai + 1), 20)
		m._t(b.position + Vector2(38, 22), str(a[1]), 15, col)
		var n := Attrs.points_in(me, ai)
		m._t(b.position + Vector2(0, 22), str(n), 15, m.UI_TEXT if n > 0 else m.UI_DIM, 194, 2)
		m._t(b.position + Vector2(38, 42), str(a[3]), 10, m.UI_DIM, 160)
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
