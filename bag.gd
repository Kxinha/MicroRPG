extends RefCounted
# The inventory (key I): the hero with what it wears, the bag, and the forge that upgrades, reforges and locks pieces.
# A piece is 0 to 19 in the bag, or 100 + its place in Items.SLOTS when it is worn.
const Items := preload("res://items.gd")
const Gems := preload("res://gems.gd")
const W := 784.0
const H := 546.0
const CELL := 52.0
const COLS := 5
const PAGE := 20 ## 5 x 4 cells a page, a bag of 50 has 3 pages
var page := 0
const WORN := [["head", "neck"], ["armor", "back"], ["weapon", "off"], ["ring", "feet"]]
var m: Node2D
var sel := 0
var _last_click := 0
var _last_sel := -1
var gem_tab := false ## the lower box shows the gems instead of the forge (G)
var asp_tab := false ## the lower box shows the aspects (G again)
var asp_sel := 0 ## the aspect of the book picked to imprint
var set_tab := false ## the lower box shows set attunement (G a third time)
var set_sel := 0 ## the known set picked to attune
const Aspects := preload("res://aspects.gd")
const Sets := preload("res://sets.gd")
var ess_sel := -1 ## the Essence the Void forge uses (TAB), -1 = the one there is most of
const VoidR := preload("res://voidrealm.gd")

func _ess() -> int:
	var ve: Dictionary = _me().get("ve", {}) if _me().get("ve") is Dictionary else {}
	if ess_sel >= 0 and int(ve.get(str(ess_sel), 0)) > 0: return ess_sel
	return VoidR.best_essence(_me())
var gem_sel := ""    ## gem picked in the pouch
var _hint := ""      ## what a full bag switch does, shown in the right column while the mouse is on it
var gold_open := false ## 6.2.0 the Drop gold box is open (N)
var gold_amt := ""     ## the amount typed there

func _init(main: Node2D) -> void:
	m = main

func _me() -> Dictionary:
	return m.world.players[m.net.my_pid]

func item(i: int) -> Dictionary:
	return m.world.item_at(_me(), i)

static func real(it: Dictionary) -> bool:
	return not it.is_empty() and str(it.get("name", "Empty")) != "Empty"

static func full_name(it: Dictionary) -> String:
	var up := int(it.get("up", 0))
	return str(it.get("name", "?")) + (" +%d" % up if up > 0 else "")

# ---------- input ----------
func act(a: String) -> void:
	if not m.world.players.has(m.net.my_pid): return
	var it := item(sel)
	match a:
		"equip":
			if sel >= 100: m.net.send_inv("unequip", sel)
			elif real(it): m.net.send_equip(sel)
		"sell":
			if sel < 100 and real(it): m.net.send_inv("sell", sel)
		"upgrade", "reforge", "lock":
			if real(it): m.net.send_inv(a, sel)
		"junk", "sort": m.net.send_inv(a); sel = 0
		"tab":
			if set_tab: set_tab = false
			elif asp_tab: asp_tab = false; set_tab = true
			elif gem_tab: gem_tab = false; asp_tab = true
			else: gem_tab = true
		"extract":
			if sel < 100 and real(it) and Aspects.valid(str(it.get("asp", ""))) and not it.get("lk", false): m.net.send_inv("asp_x", sel)
		"imprint":
			var bk := Aspects.book(_me())
			if real(it) and not bk.is_empty(): m.net.send_inv("asp_i:" + str(bk[posmod(asp_sel, bk.size())]), sel)
		"asp_prev": asp_sel -= 1
		"attune":
			var kn := Sets.known(_me())
			if real(it) and not kn.is_empty(): m.net.send_inv("set_a:" + str(kn[posmod(set_sel, kn.size())]), sel)
		"set_prev": set_sel -= 1
		"set_next": set_sel += 1
		"asp_next": asp_sel += 1
		"void":
			if real(it) and m.world.can_void(_me(), it, _ess()): m.net.send_inv("void:%d" % _ess(), sel)
		"drill":
			if real(it): m.net.send_inv("drill", sel)
		"socket":
			if real(it) and gem_sel != "": m.net.send_inv("gem_put:" + gem_sel, sel)
		"fuse":
			if gem_sel != "": m.net.send_inv("fuse:" + gem_sel)
		"all": m.net.send_sell_all(); sel = 0
		"drop":
			if sel < 100 and real(it) and not it.get("lk", false): m.net.send_inv("drop", sel)
		"off":
			if sel < 100 and real(it) and World.Dual.fits_off(m.world, it): m.net.send_inv("off", sel)
		"gold": gold_open = not gold_open; gold_amt = ""
		"gold_go":
			var amt := mini(int(gold_amt), int(_me()["gold"]))
			if amt > 0: m.net.send_inv("gold", amt); gold_open = false; gold_amt = ""
		"aeq": m.net.send_inv("aeq")
		"sfl", "swp": m.net.send_inv(a)
		"catalog":
			if not real(it): it = _me()["gear"]["weapon"]
			m.cat.page = 0; m.cat.sel = Vector2i(Items.tier_of(it), maxi(0, Items.KINDS.find(Items.kind_of(it))))
			m.cat.open("PLAY")

func click(i: int) -> void:
	var now := Time.get_ticks_msec()
	var twice := _last_sel == i and now - _last_click < 400
	sel = i; _last_sel = -1 if twice else i; _last_click = now
	if twice: act("equip")

## Right click: wear it or take it off at once
func right_click(at: Vector2) -> void:
	for c in _cells:
		if c[0].has_point(at): sel = c[1]; act("equip"); return
var _cells: Array = []

## The quick amounts of the Drop gold box
func gold_pick(v: String) -> void:
	var g := int(_me()["gold"])
	match v:
		"half": gold_amt = str(int(g / 2))
		"all": gold_amt = str(g)
		_: gold_amt = str(mini(g, int(gold_amt) + int(v)))

func _gold_key(k: int) -> void:
	if k >= KEY_0 and k <= KEY_9 and gold_amt.length() < 9: gold_amt = str(int(gold_amt + str(k - KEY_0)))
	elif k >= KEY_KP_0 and k <= KEY_KP_9 and gold_amt.length() < 9: gold_amt = str(int(gold_amt + str(k - KEY_KP_0)))
	elif k == KEY_BACKSPACE: gold_amt = gold_amt.substr(0, maxi(0, gold_amt.length() - 1))
	elif k in [KEY_ENTER, KEY_KP_ENTER]: act("gold_go")
	elif k in [KEY_ESCAPE, KEY_N]: gold_open = false

func key(k: int, shift: bool) -> bool: # false closes it
	if gold_open: _gold_key(k); return true
	match k:
		KEY_ESCAPE: return false
		KEY_UP, KEY_W: _move(0, -1)
		KEY_DOWN, KEY_S: _move(0, 1)
		KEY_LEFT, KEY_A: _move(-1, 0)
		KEY_RIGHT, KEY_D: _move(1, 0)
		KEY_ENTER, KEY_KP_ENTER, KEY_E, KEY_SPACE: act("equip")
		KEY_U: act("upgrade")
		KEY_R: act("reforge")
		KEY_L: act("lock")
		KEY_X: act("all" if shift else "sell")
		KEY_J: act("junk")
		KEY_O: act("sort")
		KEY_C: act("catalog")
		KEY_G: act("tab")
		KEY_V: act("void")
		KEY_TAB: ess_sel = (ess_sel + 1) % VoidR.LORDS.size()
		KEY_Q: act("aeq")
		KEY_B, KEY_DELETE: act("drop")
		KEY_H: act("off")
		KEY_N: act("gold")
		KEY_PAGEDOWN, KEY_BRACKETRIGHT: _page(page + 1)
		KEY_PAGEUP, KEY_BRACKETLEFT: _page(page - 1)
		KEY_F:
			if gem_tab: act("fuse")
		KEY_K:
			if gem_tab: act("socket")
			elif asp_tab: act("imprint")
			elif set_tab: act("attune")
		KEY_Z:
			if asp_tab: act("extract")
		KEY_COMMA:
			if asp_tab: act("asp_prev")
			elif set_tab: act("set_prev")
		KEY_PERIOD:
			if asp_tab: act("asp_next")
			elif set_tab: act("set_next")
		_:
			if k >= KEY_1 and k <= KEY_9 and real(item(page * PAGE + k - KEY_1)): sel = page * PAGE + k - KEY_1; act("equip")
	return true

func _move(dx: int, dy: int) -> void:
	if sel < 100:
		var li := sel - page * PAGE
		var cx := li % COLS; var cy := int(li / COLS)
		if dx < 0 and cx == 0: sel = 100 + Items.SLOTS.find(WORN[mini(cy, 3)][1]); return
		cx = posmod(cx + dx, COLS); cy = posmod(cy + dy, 4)
		sel = mini(page * PAGE + cy * COLS + cx, _slots() - 1)
		return
	var s: String = Items.SLOTS[sel - 100]
	for y in 4:
		for x in 2:
			if WORN[y][x] != s: continue
			if dx > 0 and x == 1: sel = page * PAGE + y * COLS; return
			sel = 100 + Items.SLOTS.find(WORN[posmod(y + dy, 4)][clampi(x + dx, 0, 1)])
			return

# ---------- numbers ----------
## What the hero fights with, by name. Used for the sheet and to compare two pieces
func stats(p: Dictionary) -> Array:
	var w: World = m.world
	var wd: Dictionary = World.WEAPONS[w.weapon_type(p)]
	var hit := float(p["atk"]) * float(wd["mult"]) * World.Dual.main_mult(w, p) + w.gear_stat(p, "atk") + int(p.get("m_atk", 1)) - 1
	var crit := minf(85.0, (float(p["crit"]) + w.gear_stat(p, "crit") * 0.015 + float(wd["crit"])) * 100.0 + w.gear_mod(p, "crit") + w.gpow(p, "Hood"))
	var rate := (1.0 + w.ev(p, "aspd") / 100.0) / (float(wd["cd"]) * World.Dual.cd_mult(w, p))
	var both := hit
	if World.Dual.active(w, p): # 6.3.0 the off hand swings with every attack
		both += float(p["atk"]) * World.Dual.off_mult(w, p) + int(World.Dual.off_weapon(p).get("v", 0)) * World.Dual.OFF_POWER + int(p.get("m_atk", 1)) - 1
	return [["Damage", hit, ""], ["Per second", both * rate * (1.0 + crit * 0.0075), ""], ["Defense", float(int(p["def"]) + w.gear_stat(p, "def") + int(p.get("m_def", 1)) - 1), ""], ["Crit", crit, "%"],
		["Life steal", float(p["ls"]) * 100.0 + w.gear_mod(p, "ls"), "%"], ["Speed", minf(World.SPD_GEAR_MAX + w.ev(p, "spdcap"), w.gear_mod(p, "spd") + w.gear_stat(p, "spd") + w.gpow(p, "Cloak")), "%"],
		["Mana speed", minf(300.0, w.gear_stat(p, "mana") * 2.0) + w.gear_mod(p, "mana"), "%"], ["More damage", w.gear_mod(p, "dmg"), "%"], ["Less damage taken", minf(30.0, w.gear_mod(p, "dr")), "%"], ["Better loot", w.gear_mod(p, "luck"), "%"], ["More gold", w.gear_mod(p, "gold") + minf(100.0, w.gear_stat(p, "gold")), "%"], ["More XP", w.gear_mod(p, "xp") + minf(100.0, w.gear_stat(p, "xp")), "%"], ["Thorns", w.gear_mod(p, "thorns"), ""]]

func _with(p: Dictionary, it: Dictionary) -> Dictionary:
	var q := p.duplicate()
	q["gear"] = p["gear"].duplicate()
	q["gear"][it["slot"]] = it
	return q

func _num(v: float) -> String:
	return m._short(roundi(v))

# ---------- drawing ----------
func draw(vs: Vector2) -> void:
	var me := _me()
	var r := Rect2((vs - Vector2(W, H)) * 0.5, Vector2(W, H))
	if sel < 100:
		sel = clampi(sel, 0, _slots() - 1)
		page = int(sel / PAGE)
	page = clampi(page, 0, _pages() - 1)
	_cells.clear()
	_hint = ""
	m._panel(r, "INVENTORY", m.UI_GOLD, 0.55)
	m._sprite("sp_i_gold", Vector2(r.end.x - 118, r.position.y + 26), 26.0)
	m._title(r.position + Vector2(0, 33), m._short(int(me["gold"])), 18, m.UI_GOLD, W - 24.0, 2)
	m._btn_text(Rect2(r.end.x - 282, r.position.y + 13, 118, 24), "N", "Drop gold", act.bind("gold"), gold_open, m.UI_GOLD)
	_hero(Rect2(r.position + Vector2(14, 50), Vector2(230, 482)), me)
	_grid(Rect2(r.position + Vector2(256, 50), Vector2(286, 290)), me)
	if set_tab: _sets(Rect2(r.position + Vector2(256, 350), Vector2(286, 182)), me)
	elif asp_tab: _aspects(Rect2(r.position + Vector2(256, 350), Vector2(286, 182)), me)
	elif gem_tab: _gems(Rect2(r.position + Vector2(256, 350), Vector2(286, 182)), me)
	else: _forge(Rect2(r.position + Vector2(256, 350), Vector2(286, 182)), me)
	_detail(Rect2(r.position + Vector2(554, 50), Vector2(216, 482)), me)
	if gold_open: _gold_box(Rect2(r.end.x - 330, r.position.y + 42, 316, 166), me)

## 6.2.0 Drop gold: type an amount or pick one, it falls in front of you for a friend to take
func _gold_box(b: Rect2, me: Dictionary) -> void:
	m._btns.append([b, func(): pass]) # clicks inside the box never reach the bag under it
	m._box(Rect2(b.position + Vector2(0, 4), b.size), Color(0, 0, 0, 0.6), Color(0, 0, 0, 0), 8)
	m._grad(b, Color(0.12, 0.1, 0.07), Color(0.05, 0.045, 0.04))
	m._box(b, Color(0, 0, 0, 0), m.UI_GOLD, 8, 2)
	m._t(b.position + Vector2(14, 22), "DROP GOLD FOR A FRIEND", 13, m.UI_GOLD)
	var fr := Rect2(b.position + Vector2(14, 32), Vector2(b.size.x - 28, 30))
	m._box(fr, Color(0, 0, 0, 0.75), m.UI_LINE, 5, 1)
	var amt := mini(int(gold_amt), int(me["gold"]))
	var caret := "|" if int(Time.get_ticks_msec() / 500) % 2 == 0 else " "
	m._t(fr.position + Vector2(10, 21), (gold_amt if gold_amt != "" else "") + caret, 16, Color.WHITE)
	m._t(fr.position + Vector2(0, 21), "of " + m._short(int(me["gold"])) + " G", 12, m.UI_DIM, fr.size.x - 10, 2)
	var picks := [["+100", "100"], ["+1K", "1000"], ["+10K", "10000"], ["Half", "half"], ["All", "all"]]
	var pw := (b.size.x - 28 - 4 * 4.0) / 5.0
	for i in picks.size():
		var pr := Rect2(b.position + Vector2(14 + i * (pw + 4.0), 68), Vector2(pw, 26))
		m._btn(pr, gold_pick.bind(picks[i][1]), false, m.UI_GOLD)
		m._t(pr.position + Vector2(0, 18), str(picks[i][0]), 13, m.UI_TEXT, pr.size.x, 1)
	var hw := (b.size.x - 32) * 0.5
	m._btn_text(Rect2(b.position + Vector2(14, 104), Vector2(hw, 32)), "", "Drop", act.bind("gold_go"), amt > 0, m.UI_GOLD, m._short(amt) + " G" if amt > 0 else "")
	m._btn_text(Rect2(b.position + Vector2(18 + hw, 104), Vector2(hw, 32)), "", "Cancel", act.bind("gold"), false, m.UI_RED)
	m._t(b.position + Vector2(0, 156), "Type an amount. Enter drops it, Esc closes", 11, m.UI_DIM, b.size.x, 1)

## One square with a piece in it
func _cell(b: Rect2, i: int, it: Dictionary, me: Dictionary, empty := "") -> void:
	_cells.append([b, i])
	m._btns.append([b, click.bind(i)])
	var has := real(it)
	var col: Color = m._rarity_col(str(it.get("r", "Common"))) if has else Color(0.3, 0.25, 0.18)
	var t := Items.tier_of(it) if has else 0
	m._grad(b, col.darkened(0.55) if has else Color(0.07, 0.065, 0.08), col.darkened(0.85) if has else Color(0.04, 0.04, 0.05))
	if has and t >= 4: m._glow(b.get_center(), 34.0 + sin(Time.get_ticks_msec() / 400.0 + i) * 3.0, Color(col, 0.45))
	if has: m.cat.icon(b.position + (b.size - Vector2(40, 40)) * 0.5, 40.0, Items.kind_of(it), t)
	elif empty != "": m._t(b.position + Vector2(0, b.size.y * 0.5 + 4), empty, 9, Color(0.5, 0.44, 0.36), b.size.x, 1)
	var hov := b.has_point(m.get_local_mouse_position())
	m._box(b, Color(0, 0, 0, 0), Color.WHITE if sel == i else (m.UI_GOLD if hov else (col if has else Color(0.22, 0.19, 0.15))), 4, 3 if sel == i else (2 if has else 1))
	if not has: return
	if int(it.get("up", 0)) > 0: m._to(b.position + Vector2(0, b.size.y - 5), "+%d" % int(it["up"]), 12, m.UI_GOLD, b.size.x - 5, 2)
	if it.get("lk", false): _padlock(b.position + Vector2(10, 12))
	if i < 100:
		var tp := b.position + Vector2(b.size.x - 10, 10)
		if not Items.can_use(Items.kind_of(it), str(me["cls"])):
			m.draw_line(tp - Vector2(4, 4), tp + Vector2(4, 4), m.UI_RED, 2.5); m.draw_line(tp + Vector2(-4, 4), tp + Vector2(4, -4), m.UI_RED, 2.5)
		else:
			var d: float = m.world.item_score(it) - m.world.item_score(me["gear"].get(it["slot"], {}))
			if d > 0.01: m.draw_colored_polygon(PackedVector2Array([tp + Vector2(-6, 4), tp + Vector2(6, 4), tp + Vector2(0, -5)]), m.UI_GREEN)
			elif d < -0.01: m.draw_colored_polygon(PackedVector2Array([tp + Vector2(-6, -4), tp + Vector2(6, -4), tp + Vector2(0, 5)]), Color(m.UI_RED, 0.8))

func _padlock(c: Vector2) -> void:
	m.draw_arc(c + Vector2(0, -2), 4.0, PI, TAU, 10, Color(0, 0, 0, 0.9), 4.0)
	m.draw_arc(c + Vector2(0, -2), 4.0, PI, TAU, 10, m.UI_GOLD, 2.0)
	m._box(Rect2(c - Vector2(6, 2), Vector2(12, 9)), m.UI_GOLD, Color(0, 0, 0, 0.9), 2)

func _hero(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	var cls := str(me["cls"]); var col: Color = m.CLS_COL.get(cls, m.UI_BLUE)
	var mid := r.position.x + r.size.x * 0.5
	for y in 4:
		for x in 2:
			var s: String = WORN[y][x]
			_cell(Rect2(r.position + Vector2(8 if x == 0 else r.size.x - 8 - CELL, 10 + y * 58.0), Vector2(CELL, CELL)), 100 + Items.SLOTS.find(s), me["gear"].get(s, {}), me, str(Items.SLOT_NAME[s]))
	m._glow(Vector2(mid, r.position.y + 130), 88.0, Color(col, 0.28))
	m._shadow(Vector2(mid, r.position.y + 182), 40.0)
	m._draw_doll(cls, me["gear"], Vector2(mid, r.position.y + 128), 106.0)
	m._title(Vector2(r.position.x + 60, r.position.y + 206), str(me["name"]), 15, col, r.size.x - 120, 1)
	m._t(Vector2(r.position.x + 60, r.position.y + 224), "%s  %d" % [cls, int(me["lv"])], 11, m.UI_DIM, r.size.x - 120, 1)
	# The sheet
	var y := r.position.y + 250.0
	m._rule(Vector2(r.position.x + 10, y), r.size.x - 20)
	y += 10.0
	var rows: Array = [["Life", float(me["max_hp"]), ""]] + stats(me)
	var sh: Array = []
	for s in rows:
		if s[0] in ["Mana speed"] and m.world.uses_fury(me): continue
		if s[0] in ["More damage", "Less damage taken", "Better loot"] and float(s[1]) <= 0.0: continue
		sh.append(s)
	for i in sh.size():
		var yy := y + i * 19.0
		if i % 2 == 0: m.draw_rect(Rect2(r.position.x + 8, yy, r.size.x - 16, 19), Color(1, 1, 1, 0.03))
		m._t(Vector2(r.position.x + 14, yy + 14), str(sh[i][0]), 12, m.UI_DIM)
		m._t(Vector2(r.position.x, yy + 14), _num(sh[i][1]) + str(sh[i][2]), 13, m.UI_TEXT, r.size.x - 14, 2)

func _grid(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	var inv: Array = me["inv"]
	m._t(r.position + Vector2(12, 20), "BAG", 13, m.UI_GOLD)
	var cap := World.bag_cap(me)
	m._t(r.position + Vector2(0, 20), "%d / %d" % [inv.size(), cap], 13, m.UI_RED if inv.size() >= cap else m.UI_DIM, r.size.x - 12, 2)
	if _pages() > 1: # page tabs: [ and ] or Page Up / Down
		for k in _pages():
			var tb := Rect2(r.position + Vector2(52 + k * 28.0, 5), Vector2(24, 20))
			m._btn(tb, _page.bind(k), k == page, m.UI_GOLD)
			m._t(tb.position + Vector2(0, 15), str(k + 1), 12, Color.WHITE if k == page else m.UI_DIM, tb.size.x, 1)
	for li in PAGE: # 5.22.0: a little smaller, so the full bag switches fit under them
		var i := page * PAGE + li
		var cb := Rect2(r.position + Vector2(14 + (li % COLS) * 52.0, 28 + int(li / COLS) * 52.0), Vector2(50, 50))
		if i < maxi(inv.size(), cap): _cell(cb, i, inv[i] if i < inv.size() else {}, me)
		elif i < World.BAG_MAX: # not bought yet
			m._grad(cb, Color(0.03, 0.03, 0.035), Color(0.02, 0.02, 0.025))
			m._box(cb, Color(0, 0, 0, 0), Color(0.14, 0.12, 0.1), 4, 1)
			if i == cap: m._t(cb.position + Vector2(0, 30), "Shop", 10, Color(0.45, 0.4, 0.32), cb.size.x, 1)
	var on := World.auto_equip(me)
	var bt := [["Sort", "sort", 58.0], ["Junk", "junk", 58.0], ["Sell all", "all", 70.0], ["Auto" if on else "Manual", "aeq", 76.0]]
	var bx := 7.0
	for i in 4:
		var br := Rect2(r.position + Vector2(bx, 236), Vector2(float(bt[i][2]), 26))
		m._btn(br, act.bind(bt[i][1]), i == 3 and on, m.UI_RED if i == 2 else (m.UI_GREEN if i == 3 and on else m.UI_GOLD))
		m._t(br.position + Vector2(0, 18), str(bt[i][0]), 14, m.UI_TEXT, br.size.x, 1)
		bx += float(bt[i][2]) + 3.0
	# What a full bag does with new loot. Both off: it stays on the floor, nothing is sold by surprise
	var sw := [["Sell when full", "sfl", World.sell_full(me), "SELL WHEN FULL\n\nOn: with the bag full, a new piece is sold for gold at once.\n\nOff: it stays on the floor and BAG FULL shows, nothing is sold by surprise."],
		["Swap the worst", "swp", World.swap_worst(me), "SWAP THE WORST\n\nOn: with the bag full, a piece that beats the weakest piece of the bag takes its place and the weakest is sold.\n\nWith Auto a better piece is worn at once.\n\nLocked pieces and pieces with gems are never sold.\n\nA green arrow over loot under the mouse shows a piece that beats your weakest."]]
	for i in 2:
		var br := Rect2(r.position + Vector2(7 + i * 137.0, 264), Vector2(134, 25))
		var son: bool = sw[i][2]
		if m._btn(br, act.bind(sw[i][1]), son, m.UI_GREEN if son else m.UI_GOLD): _hint = str(sw[i][3])
		var cb := Rect2(br.position + Vector2(8, 6), Vector2(13, 13))
		m._box(cb, m.UI_GREEN if son else Color(0, 0, 0, 0.6), m.UI_GREEN if son else m.UI_DIM, 3, 1)
		if son: m.draw_polyline(PackedVector2Array([cb.position + Vector2(3, 7), cb.position + Vector2(5.5, 10), cb.position + Vector2(10.5, 3)]), Color(0.02, 0.1, 0.03), 2.2)
		m._t(br.position + Vector2(27, 17), str(sw[i][0]), 13, m.UI_TEXT if son else m.UI_DIM, br.size.x - 30)

## Cells that can hold something: the bought ones, or more if an old save carries more
func _slots() -> int:
	return maxi(1, maxi(_me()["inv"].size(), World.bag_cap(_me())))

func _pages() -> int:
	return int(ceil(_slots() / float(PAGE)))

func _page(k: int) -> void:
	page = clampi(k, 0, _pages() - 1)
	if sel < 100: sel = mini(page * PAGE, _slots() - 1)

## Strength of a piece in words
func _power_line(it: Dictionary) -> String:
	var k := Items.kind_of(it)
	if it.get("slot", "") == "weapon": return "damage"
	return {"atk": "damage", "def": "defense", "crit": "precision", "xp": "wisdom", "gold": "fortune", "mana": "mana speed", "spd": "speed"}.get(Items.STAT.get(k, ""), "strength")

func _forge(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	m._sprite("sp_i_anvil", r.position + Vector2(24, 20), 26.0)
	m._title(r.position + Vector2(42, 26), "FORGE", 15, m.UI_GOLD)
	_tab_btn(r, me)
	var it := item(sel)
	if not real(it) or int(it.get("v", 0)) <= 0:
		m._t(Vector2(r.position.x, r.position.y + 96), "Pick a piece to make it stronger" if not real(it) else "This piece is too plain to upgrade", 13, m.UI_DIM, r.size.x, 1)
		return
	var w: World = m.world
	var up := int(it.get("up", 0)); var gold := int(me["gold"])
	for k in World.UP_MAX: # ten steps, the fifth and the last give a bonus stat
		var pr := Rect2(r.position + Vector2(12 + k * 26.4, 40), Vector2(23, 13))
		m._box(pr, m.UI_GOLD if k < up else Color(0.03, 0.03, 0.04), Color(1.0, 0.85, 0.4) if k in [4, 9] else Color(0.42, 0.34, 0.2), 3, 2 if k in [4, 9] else 1)
	if up < World.UP_MAX:
		m._t(r.position + Vector2(12, 72), "Next", 12, m.UI_DIM)
		m._t(r.position + Vector2(46, 72), "%d to %d %s" % [int(it["v"]), w.upgraded_value(it, up + 1), _power_line(it)], 13, m.UI_GREEN)
		var nb := 5 if up < 5 else 10
		m._t(r.position + Vector2(0, 72), "Bonus stat on this upgrade" if up + 1 == nb else "Bonus stat at +%d" % nb, 11, m.UI_GOLD if up + 1 == nb else m.UI_DIM, r.size.x - 12, 2)
	else: m._t(r.position + Vector2(0, 72), "Fully upgraded", 13, m.UI_GOLD, r.size.x, 1)
	var c := w.upgrade_cost(it)
	_big(Rect2(r.position + Vector2(10, 84), Vector2(r.size.x - 20, 40)), "U", "Upgrade to +%d" % (up + 1) if up < World.UP_MAX else "Upgraded", "upgrade", c if up < World.UP_MAX else -1, gold >= c and up < World.UP_MAX, m.UI_GOLD)
	var rc := w.reforge_cost(it); var can := w.can_reforge(it)
	if str(it.get("r", "")) == "Ancient": # the Void forge sits next to the reforge
		var hw := (r.size.x - 26) * 0.5
		_big(Rect2(r.position + Vector2(10, 130), Vector2(hw, 40)), "R", "Reforge", "reforge", rc if can else -1, can and gold >= rc, m.UI_VIOLET)
		var li := _ess(); var vc := w.void_cost(it); var vok := w.can_void(me, it, li) and gold >= vc
		var have := int((me.get("ve", {}) as Dictionary).get(str(li), 0)) if me.get("ve") is Dictionary and li >= 0 else 0
		_big(Rect2(r.position + Vector2(16 + hw, 130), Vector2(hw, 40)), "V", "Void %d/%d" % [have, VoidR.INFUSE], "void", vc if li >= 0 else -1, vok, Color(0.55, 1.0, 0.92))
		if li >= 0:
			m.essence_icon(r.position + Vector2(r.size.x - 34, 10), 22.0, li)
			m._t(r.position + Vector2(0, 181), "%s (TAB): +%s" % [VoidR.LORDS[li]["ess"], VoidR.LORDS[li]["mod"]], 10, m.ESS_COL[li], r.size.x - 12, 2)
		else: m._t(r.position + Vector2(0, 181), "Void Essences come from the servants of the Void lords", 10, m.UI_DIM, r.size.x - 12, 2)
	else:
		_big(Rect2(r.position + Vector2(10, 130), Vector2(r.size.x - 20, 40)), "R", "Reforge bonus stats" if can else "No stats to reforge", "reforge", rc if can else -1, can and gold >= rc, m.UI_VIOLET)

## A wide gold button with its price
func _big(b: Rect2, k: String, label: String, a: String, cost: int, ok: bool, accent: Color) -> void:
	m._btns.append([b, act.bind(a)])
	var hov := b.has_point(m.get_local_mouse_position())
	m._grad(b, accent.darkened(0.45 if hov else 0.6) if ok else Color(0.13, 0.12, 0.13), accent.darkened(0.78) if ok else Color(0.07, 0.07, 0.08))
	m._box(b, Color(0, 0, 0, 0), accent if ok else m.UI_LINE, 5, 2 if hov else 1)
	var my := b.get_center().y
	m._key(Vector2(b.position.x + 8, my - 9), k, 22)
	var narrow := b.size.x < 180.0 and cost >= 0 # half buttons: the price goes under the label
	m._t(Vector2(b.position.x + 38, my + (-1 if narrow else 5)), label, 13 if narrow else 14, Color.WHITE if ok else m.UI_DIM)
	if cost >= 0 and narrow:
		m._t(Vector2(b.position.x, my + 14), m._short(cost) + " G", 11, m.UI_GOLD if ok else m.UI_RED, b.size.x - 8, 2)
	elif cost >= 0:
		m._sprite("sp_i_gold", Vector2(b.end.x - 66, my), 20.0)
		m._t(Vector2(b.position.x, my + 5), m._short(cost), 14, m.UI_GOLD if ok else m.UI_RED, b.size.x - 10, 2)

func _detail(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	var it := item(sel)
	var x := r.position.x + 12; var w := r.size.x - 24
	if _hint != "":
		var hl := _hint.split("\n\n", true, 1)
		m._title(Vector2(x, r.position.y + 40), hl[0], 15, m.UI_GOLD, w, 1)
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, r.position.y + 76), hl[1] if hl.size() > 1 else "", HORIZONTAL_ALIGNMENT_CENTER, w, 14, -1, m.UI_TEXT)
		return
	if not real(it):
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, r.position.y + 90), "Click a piece to see it.\n\nDouble click or right click wears it.\n\nAuto (Q) wears better drops at once, Manual keeps every drop in the bag. Locked pieces (L) are never replaced.\n\nA full bag leaves loot on the floor, unless Sell when full or Swap the worst is on.\n\nGear is rare. Bosses always drop some.", HORIZONTAL_ALIGNMENT_CENTER, w, 15, -1, m.UI_DIM)
		return
	var wl: World = m.world
	var kind := Items.kind_of(it); var t := Items.tier_of(it); var col: Color = m._rarity_col(str(it["r"]))
	var worn := sel >= 100
	m._grad(Rect2(r.position + Vector2(2, 2), Vector2(r.size.x - 4, 92)), col.darkened(0.6), Color(col.darkened(0.85), 0.2))
	var ib := Rect2(r.position + Vector2(r.size.x * 0.5 - 32, 10), Vector2(64, 64))
	m._glow(ib.get_center(), 46.0, Color(col, 0.35))
	m.cat.icon(ib.position, 64.0, kind, t)
	var fn := full_name(it)
	m._title(Vector2(x, r.position.y + 96), fn, 15 if fn.length() < 19 else (12 if fn.length() < 25 else 10), col, w, 1)
	m._t(Vector2(x, r.position.y + 114), "%s %s%s" % [it["r"], Items.kind_name(kind), ", worn" if worn else ""], 12, m.UI_DIM, w, 1)
	var y := r.position.y + 144.0
	m._title(Vector2(x, y), "+%d" % int(it.get("v", 0)), 22, m.UI_TEXT)
	m._t(Vector2(x + 22 + 13 * str(int(it.get("v", 0))).length(), y - 1), _power_line(it), 13, m.UI_DIM)
	y += 18.0
	if it.has("wt"):
		var wd: Dictionary = World.WEAPONS[it["wt"]]
		var reach_t := "" if wd["ranged"] else ", reach %.1f" % (float(wd["reach"]) + float(wd["rad"]) * 0.5)
		m._t(Vector2(x, y), "%s%s%s" % ["Ranged" if wd["ranged"] else "Melee", ", two hands" if str(it["wt"]) in World.Arms.TWO_HANDED else "", reach_t], 11, m.UI_DIM, w); y += 14.0
		m._t(Vector2(x, y), "x%.2f damage every %.2f s" % [wd["mult"], wd["cd"]], 11, m.UI_DIM, w); y += 14.0
		if not wd["ranged"]: # 6.7.0 multihit
			m._t(Vector2(x, y), "A blow hits the nearest %d foes" % World.Attrs.blow_targets(me), 11, m.UI_DIM, w); y += 14.0
		var dtt: String = World.Arms.text(str(it["wt"]))
		if dtt != "": m._t(Vector2(x, y), dtt + ": " + World.Arms.fx_text(str(it["wt"])), 11, Color(1.0, 0.62, 0.5), w); y += 17.0
		else: y += 2.0
		if worn and sel == 100 + Items.SLOTS.find("off"): # 6.3.0 what the off hand does
			m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 2), World.Dual.text(wl, me), HORIZONTAL_ALIGNMENT_LEFT, w, 11, 4, World.Dual.COL); y += 46.0
		if World.Magic.is_staff(it): # 6.5.0 a staff carries 3 spells of one school
			var nm: PackedStringArray = []
			for sid in World.Magic.staff_spells(it): nm.append(World.Magic.name_of(str(sid)))
			m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 2), "Spells on %s %s %s: %s" % [m.ctl.name("staff1"), m.ctl.name("staff2"), m.ctl.name("staff3"), ", ".join(nm)], HORIZONTAL_ALIGNMENT_LEFT, w, 11, 3, World.Magic.SCHOOL_COL.get(World.Magic.staff_school(it), m.UI_BLUE)); y += 32.0
	elif World.Arms.weight_of(kind) >= 0:
		m._t(Vector2(x, y), World.Arms.WEIGHT_TEXT[World.Arms.weight_of(kind)], 11, Color(0.6, 0.85, 1.0), w); y += 17.0
		var rt := World.Foes.res_text(it) # 6.6.0 physical, magic or balanced
		if rt != "": m._t(Vector2(x, y), rt, 11, Color(0.75, 0.7, 1.0) if World.Foes.res_kind(it) == "m" else Color(0.9, 0.85, 0.65), w); y += 15.0
	var mods: Dictionary = it.get("mods", {})
	var two := mods.size() > 2 # many stats: two columns
	var mi := 0
	for k in mods:
		m._t(Vector2(x + (w * 0.5 if two and mi % 2 == 1 else 0.0), y), {"crit": "+%d%% crit", "ls": "+%d%% life steal", "gold": "+%d%% gold", "xp": "+%d%% XP", "spd": "+%d%% speed", "thorns": "%d thorns"}.get(k, "%d") % int(mods[k]), 12 if two else 13, Color(0.55, 0.75, 1.0))
		mi += 1
		if not two or mi % 2 == 0 or mi == mods.size(): y += 16.0
	var so: Array = it.get("so", [])
	var empty := so.filter(func(g): return str(g) == "").size()
	for g in so:
		var gc := str(g)
		if gc == "": continue
		m._sprite(Gems.sprite(gc), Vector2(x + 7, y - 4), 16.0)
		m._t(Vector2(x + 18, y), Gems.text(gc), 12, Gems.col(gc))
		y += 16.0
	if empty > 0:
		m._t(Vector2(x, y), "( ) ".repeat(empty) + ("empty socket" if empty == 1 else "empty sockets"), 12, m.UI_DIM); y += 16.0
	var pw := Items.power_text(kind, t)
	if pw != "":
		var ph: float = ThemeDB.fallback_font.get_multiline_string_size(pw, HORIZONTAL_ALIGNMENT_LEFT, w - 8, 13).y
		m._box(Rect2(x - 4, y - 6, w + 8, ph + 22), col.darkened(0.8), Color(col, 0.5), 5)
		m._t(Vector2(x + 2, y + 7), str(Items.POWERS[kind][0]), 12, m.UI_GOLD)
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x + 2, y + 20), pw, HORIZONTAL_ALIGNMENT_LEFT, w - 8, 13, -1, m.UI_TEXT)
		y += ph + 24.0
	var ak := str(it.get("asp", ""))
	if Aspects.valid(ak):
		var at := Aspects.text(ak, t)
		var ah: float = ThemeDB.fallback_font.get_multiline_string_size(at, HORIZONTAL_ALIGNMENT_LEFT, w - 8, 13).y
		m._box(Rect2(x - 4, y - 6, w + 8, ah + 22), Aspects.COL.darkened(0.82), Color(Aspects.COL, 0.6), 5)
		m._t(Vector2(x + 2, y + 7), "Aspect: " + Aspects.name_of(ak), 12, Aspects.COL)
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x + 2, y + 20), at, HORIZONTAL_ALIGNMENT_LEFT, w - 8, 13, -1, m.UI_TEXT)
		y += ah + 24.0
	var sk := str(it.get("set", ""))
	if Sets.valid(sk): # the set: what 2, 4 and 6 worn pieces give, lit when the hero has them
		var sl: Array = Sets.card_lines(sk, Sets.worn(me, sk, Items.SLOTS), Aspects)
		m._box(Rect2(x - 4, y - 6, w + 8, 16.0 + 13.0 * (sl.size() - 1) + 8.0), Sets.COL.darkened(0.85), Color(Sets.COL, 0.55), 5)
		m._t(Vector2(x + 2, y + 7), str(sl[0][0]), 12, Sets.colour(sk), w - 6)
		for i in range(1, sl.size()):
			m._t(Vector2(x + 2, y + 7 + 13.0 * i + 2.0), str(sl[i][0]), 10, Sets.COL if sl[i][1] else m.UI_DIM, w - 6)
		y += 16.0 + 13.0 * (sl.size() - 1) + 14.0
	var usable := Items.can_use(kind, str(me["cls"]))
	if not usable:
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 6), "Not for your class, sell only.\nOnly %s" % Items.users_text(kind), HORIZONTAL_ALIGNMENT_LEFT, w, 14, 3, m.UI_RED)
	elif not worn and y < r.end.y - 186.0: # what changes if you wear it (when there is room)
		y += 4.0
		m._rule(Vector2(x, y - 8), w)
		m._t(Vector2(x, y + 9), "IF YOU WEAR IT", 10, m.UI_GOLD); y += 26.0
		var a := stats(me); var b := stats(_with(me, it)); var same := true
		for i in a.size():
			var d: float = b[i][1] - a[i][1]
			if absf(d) < 0.5 or y > r.end.y - (164 if not worn else 118): continue
			same = false
			m._t(Vector2(x, y), a[i][0], 12, m.UI_TEXT)
			m._t(Vector2(x, y), "%s%d%s" % ["+" if d > 0 else "", roundi(d), a[i][2]], 13, m.UI_GREEN if d > 0 else m.UI_RED, w, 2); y += 17.0
		if same: m._t(Vector2(x, y), "Nothing changes", 12, m.UI_DIM)
	elif worn and Items.STAT.has(kind) and not it.has("wt"):
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 6), str(Items.STAT_TEXT[Items.STAT[kind]]), HORIZONTAL_ALIGNMENT_LEFT, w, 13, 4, m.UI_DIM)
	var by := r.end.y - 102.0
	var can_off: bool = worn and sel != 100 and me["inv"].size() < World.bag_cap(me)
	var hw := (w + 2) * 0.5
	if not worn and World.Dual.fits_off(wl, it): # 6.3.0 a melee weapon: main hand or off hand
		_big(Rect2(x - 4, by - 46, hw, 38), "E", "Equip", "equip", -1, usable, m.UI_GREEN)
		_big(Rect2(x + hw + 2, by - 46, hw, 38), "H", "Off hand", "off", -1, usable, World.Dual.COL)
	elif not worn: _big(Rect2(x - 4, by - 46, w + 8, 38), "E", "Equip", "equip", -1, usable, m.UI_GREEN)
	else: _big(Rect2(x - 4, by, w + 8, 38), "E", "Take off" if sel != 100 else "In your hands", "equip", -1, can_off, m.UI_BLUE)
	if not worn: # 6.2.0 Lock and Drop (for a friend) side by side, Sell under them
		_big(Rect2(x - 4, by - 2, hw, 38), "L", "Unlock" if it.get("lk", false) else "Lock", "lock", -1, true, m.UI_GOLD)
		_big(Rect2(x + hw + 2, by - 2, hw, 38), "B", "Drop", "drop", -1, not it.get("lk", false), World.Loot.GIFT_COL)
		if not it.get("lk", false): _small_sell(Rect2(x - 4, by + 42, w + 8, 38), wl.sell_value(it))
		else: _big(Rect2(x - 4, by + 42, w + 8, 38), "C", "Catalog", "catalog", -1, true, m.UI_BLUE)
		return
	_big(Rect2(x - 4, by + 44, hw, 38), "L", "Unlock" if it.get("lk", false) else "Lock", "lock", -1, true, m.UI_GOLD)
	_big(Rect2(x + hw + 2, by + 44, hw, 38), "C", "Catalog", "catalog", -1, true, m.UI_BLUE)

## Sell button with its price, half width
func _small_sell(b: Rect2, cost: int) -> void:
	m._btns.append([b, act.bind("sell")])
	var hov := b.has_point(m.get_local_mouse_position())
	m._grad(b, m.UI_RED.darkened(0.45 if hov else 0.6), m.UI_RED.darkened(0.78))
	m._box(b, Color(0, 0, 0, 0), m.UI_RED, 5, 2 if hov else 1)
	var my := b.get_center().y
	m._key(Vector2(b.position.x + 6, my - 15), "X", 20)
	m._t(Vector2(b.position.x + 30, my - 2), "Sell", 13, Color.WHITE)
	m._t(Vector2(b.position.x, my + 13), m._short(cost) + " G", 11, m.UI_GOLD, b.size.x - 6, 2)

## FORGE / GEMS / ASPECTS switch at the top right of the lower box
func _tab_btn(r: Rect2, _me: Dictionary) -> void:
	var b := Rect2(r.end.x - 116, r.position.y + 8, 106, 24)
	m._btn_text(b, "G", "Aspects" if gem_tab else ("Sets" if asp_tab else ("Forge" if set_tab else "Gems")), act.bind("tab"), false, m.UI_VIOLET)

## The gems: sockets of the picked piece, the pouch, socket and fuse
func _gems(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	m._sprite("gem_7", r.position + Vector2(24, 20), 24.0)
	m._title(r.position + Vector2(42, 26), "GEMS", 15, m.UI_VIOLET)
	_tab_btn(r, me)
	var w: World = m.world
	var gold := int(me["gold"])
	var it := item(sel)
	# sockets of the piece
	var y := r.position.y + 40.0
	if real(it) and int(it.get("v", 0)) > 0:
		var so: Array = it.get("so", [])
		for i in so.size():
			var c := Vector2(r.position.x + 26 + i * 40.0, y + 18)
			var b := Rect2(c - Vector2(17, 17), Vector2(34, 34))
			var gc := str(so[i])
			m.draw_circle(c, 16.0, Color(0.03, 0.03, 0.05))
			m.draw_arc(c, 16.0, 0, TAU, 24, Gems.col(gc) if gc != "" else m.UI_LINE, 2.0)
			if gc != "":
				m._sprite(Gems.sprite(gc), c, 30.0)
				m._btns.append([b, _unsocket.bind(i)])
				if b.has_point(m.get_local_mouse_position()):
					m._t(Vector2(r.position.x + 140, y + 8), "click: take out", 10, m.UI_DIM)
					m._t(Vector2(r.position.x + 140, y + 24), "%sG" % m._short(Gems.unsocket_cost(gc, w.floor_num)), 11, m.UI_GOLD)
		if so.size() < Gems.socket_max(it):
			var dc := Gems.drill_cost(it, w.floor_num)
			_mini(Rect2(r.end.x - 120, y + 4, 110, 28), "Drill %sG" % m._short(dc), "drill", gold >= dc)
		elif so.is_empty(): m._t(Vector2(r.position.x + 12, y + 22), "No sockets", 12, m.UI_DIM)
	else:
		m._t(Vector2(r.position.x + 12, y + 22), "Pick a piece for its sockets", 12, m.UI_DIM)
	# the pouch
	y += 42.0
	var pouch: Dictionary = me.get("gems", {}) if me.get("gems", {}) is Dictionary else {}
	var codes := pouch.keys()
	codes.sort_custom(func(a, b): return Gems.parse(a)[0] * 10 + Gems.parse(a)[1] < Gems.parse(b)[0] * 10 + Gems.parse(b)[1])
	if not gem_sel in codes: gem_sel = ""
	if codes.is_empty(): m._t(Vector2(r.position.x, y + 30), "No gems yet. They drop in every biome", 12, m.UI_DIM, r.size.x, 1)
	for i in mini(codes.size(), 16):
		var gc := str(codes[i])
		var b := Rect2(r.position + Vector2(10 + (i % 8) * 33.5, y + int(i / 8) * 33.0), Vector2(31, 31))
		m._btns.append([b, func(): gem_sel = gc])
		m._grad(b, Color(Gems.col(gc), 0.25), Color(0.03, 0.03, 0.05))
		m._box(b, Color(0, 0, 0, 0), Color.WHITE if gem_sel == gc else Color(Gems.col(gc), 0.6), 4, 2 if gem_sel == gc else 1)
		m._sprite(Gems.sprite(gc), b.get_center(), 28.0)
		m._to(b.end - Vector2(3, 3), str(int(pouch[gc])), 10, Color.WHITE, -1, 2)
	y = r.end.y - 34.0
	if gem_sel != "":
		m._t(Vector2(r.position.x + 12, y - 4), "%s: %s" % [Gems.name_of(gem_sel), Gems.text(gem_sel)], 11, Gems.col(gem_sel), r.size.x - 24)
		var can_put := real(it) and Gems.free_socket(it) >= 0
		_mini(Rect2(r.position.x + 10, y + 2, 128, 28), "K  Socket it", "socket", can_put)
		var t := int(Gems.parse(gem_sel)[1])
		var fc := Gems.fuse_cost(t, w.floor_num)
		_mini(Rect2(r.end.x - 138, y + 2, 128, 28), "F  Fuse 3: %sG" % m._short(fc) if t < Gems.TIERS else "Best tier", "fuse", t < Gems.TIERS and int(pouch.get(gem_sel, 0)) >= 3 and gold >= fc)

func _unsocket(i: int) -> void:
	m.net.send_inv("gem_out:%d" % i, sel)

func _mini(b: Rect2, label: String, a: String, ok: bool) -> void:
	m._btns.append([b, act.bind(a)])
	var hov := b.has_point(m.get_local_mouse_position())
	m._grad(b, m.UI_VIOLET.darkened(0.45 if hov else 0.6) if ok else Color(0.13, 0.12, 0.13), m.UI_VIOLET.darkened(0.8) if ok else Color(0.07, 0.07, 0.08))
	m._box(b, Color(0, 0, 0, 0), m.UI_VIOLET if ok else m.UI_LINE, 4, 1)
	m._t(Vector2(b.position.x, b.get_center().y + 5), label, 12, Color.WHITE if ok else m.UI_DIM, b.size.x, 1)

## The aspects: extract the one of the picked piece into the book, imprint one of the book on it
func _aspects(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	m._sprite("sp_i_book", r.position + Vector2(24, 20), 24.0)
	m._title(r.position + Vector2(42, 26), "ASPECTS", 15, Aspects.COL)
	_tab_btn(r, me)
	var w: World = m.world
	var gold := int(me["gold"])
	var it := item(sel)
	var x := r.position.x + 12; var y := r.position.y + 52.0
	var ak := str(it.get("asp", "")) if real(it) else ""
	if not real(it): m._t(Vector2(x, y), "Pick a piece", 12, m.UI_DIM)
	elif Aspects.valid(ak): m._t(Vector2(x, y), "%s: %s" % ["Has", Aspects.name_of(ak)], 12, Aspects.COL, r.size.x - 24)
	elif Aspects.can_hold(it, Items): m._t(Vector2(x, y), "No aspect yet, it can take one", 12, m.UI_DIM)
	else: m._t(Vector2(x, y), "Only Legendary or better holds an aspect", 12, m.UI_DIM, r.size.x - 24)
	var ec := Aspects.extract_cost(Items.tier_of(it), w.floor_num) if Aspects.valid(ak) else -1
	var can_x: bool = Aspects.valid(ak) and sel < 100 and not it.get("lk", false) and gold >= ec
	_mini(Rect2(x - 2, y + 8, r.size.x - 20, 26), ("Z  Extract it (the piece is lost) %sG" % m._short(ec)) if Aspects.valid(ak) else "Z  Extract: nothing to extract", "extract", can_x)
	var bk := Aspects.book(me)
	y += 52.0
	if bk.is_empty():
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y), "Your book of aspects is empty. Extract the aspect of a piece to learn it, then imprint it on any Legendary or better piece.", HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 24, 13, 4, m.UI_DIM)
		return
	var k := str(bk[posmod(asp_sel, bk.size())])
	m._btn_text(Rect2(x - 2, y - 12, 24, 22), "", "<", act.bind("asp_prev"), false, Aspects.COL)
	m._btn_text(Rect2(r.end.x - 34, y - 12, 24, 22), "", ">", act.bind("asp_next"), false, Aspects.COL)
	m._t(Vector2(x, y + 4), "%s  (%d/%d known)" % [Aspects.name_of(k), bk.size(), Aspects.KEYS.size()], 12, Aspects.COL, r.size.x - 24, 1)
	var tier := maxi(Aspects.FIRST_TIER, Items.tier_of(it)) if real(it) else Aspects.FIRST_TIER
	m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 22), Aspects.text(k, tier), HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 24, 13, 2, m.UI_TEXT)
	var ic := Aspects.imprint_cost(Items.tier_of(it), w.floor_num) if real(it) else -1
	var can_i: bool = real(it) and Aspects.can_hold(it, Items) and ak != k and gold >= ic
	_mini(Rect2(x - 2, r.end.y - 34, r.size.x - 20, 26), "K  Imprint %sG" % m._short(ic) if real(it) and Aspects.can_hold(it, Items) else "K  Imprint: needs a Legendary or better", "imprint", can_i)

## The sets: attune an Epic or better piece to a set the hero has learned (K), pick the set with < >
func _sets(r: Rect2, me: Dictionary) -> void:
	m._inset(r)
	m._title(r.position + Vector2(14, 26), "SETS", 15, Sets.COL)
	_tab_btn(r, me)
	var w: World = m.world
	var gold := int(me["gold"])
	var it := item(sel)
	var x := r.position.x + 12; var y := r.position.y + 52.0
	var sk := str(it.get("set", "")) if real(it) else ""
	if not real(it): m._t(Vector2(x, y), "Pick a piece", 12, m.UI_DIM)
	elif Sets.valid(sk): m._t(Vector2(x, y), "Belongs to: " + Sets.name_of(sk), 12, Sets.colour(sk), r.size.x - 24)
	elif Sets.can_attune(it, Items): m._t(Vector2(x, y), "No set yet, it can be attuned", 12, m.UI_DIM, r.size.x - 24)
	else: m._t(Vector2(x, y), "Only Epic or better can be attuned", 12, m.UI_DIM, r.size.x - 24)
	var kn := Sets.known(me)
	y += 30.0
	if kn.is_empty():
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y), "You know no set yet. Sets drop from floor %d; the first piece of a set teaches it, then any Epic or better piece can be attuned to it here." % Sets.FROM, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 24, 13, 4, m.UI_DIM)
		return
	var k := str(kn[posmod(set_sel, kn.size())])
	m._btn_text(Rect2(x - 2, y - 12, 24, 22), "", "<", act.bind("set_prev"), false, Sets.COL)
	m._btn_text(Rect2(r.end.x - 34, y - 12, 24, 22), "", ">", act.bind("set_next"), false, Sets.COL)
	m._t(Vector2(x + 26, y + 4), "%s  (%d/%d known)" % [Sets.name_of(k), kn.size(), Sets.KEYS.size()], 12, Sets.colour(k), r.size.x - 84, 1)
	var sl: Array = Sets.card_lines(k, Sets.worn(me, k, Items.SLOTS), Aspects)
	var ly := y + 22.0
	for i in range(1, sl.size()):
		m._t(Vector2(x, ly), str(sl[i][0]), 10, Sets.COL if sl[i][1] else m.UI_TEXT, r.size.x - 24)
		ly += 15.0
	var ok_piece: bool = real(it) and Sets.can_attune(it, Items)
	var ac := Sets.attune_cost(Items.tier_of(it), w.floor_num) if ok_piece else -1
	var can_a: bool = ok_piece and sk != k and gold >= ac
	var label := "K  Attune %sG" % m._short(ac) if ok_piece else "K  Attune: needs an Epic or better"
	if ok_piece and sk == k: label = "K  Already of this set"
	_mini(Rect2(x - 2, r.end.y - 34, r.size.x - 20, 26), label, "attune", can_a)
