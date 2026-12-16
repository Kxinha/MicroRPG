extends RefCounted
# The screen of key T: the abilities and their ranks, and the talents.
const Spells := preload("res://spells.gd")
const W := 720.0
const H := 520.0
var m: Node2D
var tab := 1 # 0 talents, 1 abilities
var _aug_hint := "" # what the Empower chip under the mouse does, shown on the bottom line

func _init(main: Node2D) -> void:
	m = main

func open(me: Dictionary) -> void:
	tab = 0 if int(me.get("tp", 0)) > 0 and m.world.ab_points(me) <= 0 else 1

func key(k: int, act := "") -> bool: # false closes it; act is the game action of the key
	if k == KEY_ESCAPE: return false
	if k in [KEY_TAB, KEY_LEFT, KEY_RIGHT]: tab = 1 - tab
	elif tab == 0:
		if k >= KEY_1 and k <= KEY_4: m.net.send_talent(k - KEY_1 + 1)
	else:
		var i: int = m.Controls.SLOTS.find(act)
		if i >= 0: m.net.send_inv("ability", i)
	return true

func draw(vs: Vector2, me: Dictionary) -> void:
	var r := Rect2(vs * 0.5 - Vector2(W, H) * 0.5, Vector2(W, H))
	m._panel(r, "ABILITIES" if tab == 1 else "TALENTS", m.UI_GOLD, 0.55)
	var ap: int = m.world.ab_points(me); var tp := int(me.get("tp", 0))
	for i in 2:
		var b := Rect2(r.end.x - 396 + i * 186, r.position.y + 9, 178, 30)
		var t: int = [1, 0][i]; var n: int = [ap, tp][i]
		m._btn(b, func(): tab = t, tab == t, m.UI_GOLD)
		m._t(b.position + Vector2(12, 20), ["Abilities", "Talents"][i], 14, m.UI_TEXT)
		m._t(b.position + Vector2(0, 20), "%d point%s" % [n, "" if n == 1 else "s"], 12, m.UI_GOLD if n > 0 else m.UI_DIM, 166, 2)
	if tab == 1: _abilities(r, me, ap)
	else: _talents(r, me, tp)
	m._t(Vector2(r.position.x, r.end.y - 12), ("Click or the ability keys raise a rank" if tab == 1 else "Click or keys 1 to 4") + "   |   TAB changes page   |   %s or ESC closes" % m.ctl.name("skills"), 11, m.UI_DIM, W, 1)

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

func _talents(r: Rect2, me: Dictionary, _pts: int) -> void:
	var rows := [["Might", "t_might", "+1 attack and +2% crit", m.UI_RED, "sp_b_rage"], ["Fortitude", "t_fort", "+5 life and +1 defense", m.UI_GREEN, "sp_b_ward"], ["Arcana", "t_arc", "+3 mana or fury gain, +5% life steal every 5", m.UI_BLUE, "sp_chain_lightning"], ["Scouting", "t_scout", "+speed, +5% XP and gold, +sight every 5", m.UI_GOLD, "sp_b_haste"]]
	for i in 4:
		var b := Rect2(r.position.x + 18 + (i % 2) * 346.0, r.position.y + 58 + int(i / 2) * 200.0, 338, 190)
		var n := int(me.get(rows[i][1], 0)); var col: Color = rows[i][3]
		m._btn(b, m.net.send_talent.bind(i + 1), false, col)
		m._glow(b.position + Vector2(169, 60), 70.0, Color(col, 0.18))
		m._sprite(rows[i][4], b.position + Vector2(169, 58), 64.0)
		m._key(b.position + Vector2(10, 10), str(i + 1), 22)
		m._title(b.position + Vector2(0, 38), str(n), 22, m.UI_TEXT, 322, 2)
		m._title(b.position + Vector2(0, 120), rows[i][0], 19, col, 338, 1)
		m._t(b.position + Vector2(0, 142), rows[i][2], 12, m.UI_DIM, 338, 1)
		for k in 5: m._box(Rect2(b.position + Vector2(110 + k * 24, 158), Vector2(20, 9)), col if k < (n % 5 if n % 5 != 0 or n == 0 else 5) else Color(0.03, 0.03, 0.04), Color(col, 0.4), 3)
	m._t(Vector2(r.position.x, r.end.y - 44), "Every level gives a talent point. They make you stronger for the whole run.", 12, m.UI_DIM, W, 1)
