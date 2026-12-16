extends RefCounted
# The rules of the floor as a row of small icons under the floor title: curses, mutator, pact, event,
# contract, nemesis, hidden shrine, Hell and Void, the Reaper and the missing roles of the deep.
# Hover an icon to read it. Also the vector glyphs (no textures) and the curse animations.
# main.gd owns the drawing kit (m). (No class_name: code packs mount after the engine has read its class list.)

const Curses := preload("res://curses.gd")
const Pacts := preload("res://pacts.gd")
const Events := preload("res://events.gd")
const Bounties := preload("res://bounties.gd")
const SZ := 28.0
const STEP := 32.0
const BG := Color(0.05, 0.04, 0.07, 0.92)
const ORANGE := Color(1.0, 0.62, 0.28)
const MUT_GLYPH := {"Darkness": "moon", "Swarm": "swarm", "Gold Rush": "coin", "Frenzy": "haste", "Cursed": "skull", "Brittle": "flask", "Ironhide": "iron"}
const EV_GLYPH := {"rain": "coin", "moon": "moon", "horde": "swarm", "merchant": "coin"}
const EV_COL := {"rain": Color(1.0, 0.82, 0.3), "moon": Color(1.0, 0.3, 0.3), "horde": Color(1.0, 0.5, 0.3), "merchant": Color(0.6, 0.95, 1.0)}
const BOUND_T := 2.6 ## how long the CURSE BOUND animation lasts
const FLY_AT := 0.45 ## when the glyph leaves the sigil for its place in the row
const FLY_T := 0.75
var m: Node2D
var _seen := {} ## curses already shown, the new ones play their animation
var _seen_ok := false
var _sigils := {} ## where each sigil of this sanctuary stands (they vanish when taken)
var _anims: Array = [] ## {k, t0, at (world), slot (screen)}
var _slots := {} ## curse key: centre of its icon in the row
var _lift_t := -99.0
var _lift_n := 0

func _init(main: Node2D) -> void:
	m = main

static func short_name(k: String) -> String:
	return str(Curses.LIST[k][0]).replace("Sigil of the ", "").replace("Sigil of ", "")

func _now() -> float:
	return Time.get_ticks_msec() / 1000.0

# ---------- glyphs ----------
## A vector glyph centred on c, s is half its size
func glyph(kind: String, c: Vector2, s: float, col: Color) -> void:
	var dk := Color(0.02, 0.01, 0.03, 0.9)
	var lw := maxf(1.5, s * 0.16)
	match kind:
		"skull":
			m.draw_circle(c + Vector2(0, -s * 0.16), s * 0.64, col)
			m.draw_rect(Rect2(c + Vector2(-s * 0.36, s * 0.16), Vector2(s * 0.72, s * 0.5)), col)
			m.draw_circle(c + Vector2(-s * 0.25, -s * 0.14), s * 0.18, dk)
			m.draw_circle(c + Vector2(s * 0.25, -s * 0.14), s * 0.18, dk)
			m.draw_colored_polygon(_pts(c, s, [Vector2(0, 0.08), Vector2(-0.1, 0.28), Vector2(0.1, 0.28)]), dk)
			for i in 3:
				var tx := -0.18 + i * 0.18
				m.draw_line(c + Vector2(tx, 0.44) * s, c + Vector2(tx, 0.66) * s, dk, maxf(1.0, s * 0.08))
		"crown":
			m.draw_colored_polygon(_pts(c, s, [Vector2(-0.78, 0.5), Vector2(-0.78, -0.4), Vector2(-0.4, 0.02), Vector2(0, -0.66), Vector2(0.4, 0.02), Vector2(0.78, -0.4), Vector2(0.78, 0.5)]), col)
			for p in [Vector2(-0.78, -0.48), Vector2(0, -0.74), Vector2(0.78, -0.48)]: m.draw_circle(c + p * s, s * 0.13, col)
			m.draw_line(c + Vector2(-0.78, 0.3) * s, c + Vector2(0.78, 0.3) * s, dk, maxf(1.0, s * 0.1))
		"swarm":
			for p in [Vector2(-0.45, -0.35), Vector2(0.38, -0.45), Vector2(0.0, 0.05), Vector2(-0.5, 0.48), Vector2(0.5, 0.42), Vector2(0.02, -0.72)]:
				m.draw_circle(c + p * s, s * 0.22, col)
				m.draw_circle(c + (p + Vector2(0.06, -0.05)) * s, s * 0.07, dk)
		"iron":
			var sh := _pts(c, s, [Vector2(-0.66, -0.64), Vector2(0.66, -0.64), Vector2(0.66, 0.04), Vector2(0, 0.74), Vector2(-0.66, 0.04)])
			m.draw_colored_polygon(sh, col)
			m.draw_line(c + Vector2(0, -0.5) * s, c + Vector2(0, 0.52) * s, dk, lw)
			m.draw_line(c + Vector2(-0.5, -0.12) * s, c + Vector2(0.5, -0.12) * s, dk, lw)
		"sword":
			m.draw_line(c + Vector2(-0.42, 0.42) * s, c + Vector2(0.62, -0.62) * s, col, maxf(2.0, s * 0.24))
			m.draw_colored_polygon(_pts(c, s, [Vector2(0.5, -0.74), Vector2(0.74, -0.74), Vector2(0.74, -0.5)]), col)
			m.draw_line(c + Vector2(-0.62, 0.02) * s, c + Vector2(-0.02, 0.62) * s, col, maxf(2.0, s * 0.2))
			m.draw_line(c + Vector2(-0.4, 0.4) * s, c + Vector2(-0.66, 0.66) * s, col, maxf(2.0, s * 0.18))
			m.draw_circle(c + Vector2(-0.72, 0.72) * s, s * 0.14, col)
		"star":
			var sp := PackedVector2Array()
			for i in 10:
				var r := 0.8 if i % 2 == 0 else 0.34
				sp.append(c + Vector2.from_angle(-PI * 0.5 + i * PI / 5.0) * r * s)
			m.draw_colored_polygon(sp, col)
		"flask":
			m.draw_circle(c + Vector2(0, 0.24) * s, s * 0.5, col)
			m.draw_rect(Rect2(c + Vector2(-0.17, -0.74) * s, Vector2(0.34, 0.62) * s), col)
			m.draw_rect(Rect2(c + Vector2(-0.26, -0.8) * s, Vector2(0.52, 0.14) * s), col)
			m.draw_line(c + Vector2(-0.22, 0.02) * s, c + Vector2(0.08, 0.3) * s, dk, lw * 0.8)
			m.draw_line(c + Vector2(0.08, 0.3) * s, c + Vector2(-0.08, 0.6) * s, dk, lw * 0.8)
		"haste":
			for dx in [-0.42, 0.18]:
				m.draw_polyline(_pts(c, s, [Vector2(dx - 0.2, -0.6), Vector2(dx + 0.32, 0), Vector2(dx - 0.2, 0.6)]), col, maxf(2.0, s * 0.26))
		"eye":
			var ep := PackedVector2Array()
			for i in 17: ep.append(c + Vector2(lerpf(-0.86, 0.86, i / 16.0), -0.5 * sin(PI * i / 16.0)) * s)
			for i in range(15, 0, -1): ep.append(c + Vector2(lerpf(-0.86, 0.86, i / 16.0), 0.5 * sin(PI * i / 16.0)) * s)
			m.draw_colored_polygon(ep, col)
			m.draw_circle(c, s * 0.3, dk)
			m.draw_circle(c + Vector2(-0.1, -0.1) * s, s * 0.08, col.lerp(Color.WHITE, 0.6))
		"flame", "drop":
			var fp := PackedVector2Array([c + Vector2(0.06 if kind == "flame" else 0.0, -0.82) * s])
			for i in 15: fp.append(c + Vector2(0, 0.22) * s + Vector2.from_angle(lerpf(-0.42, PI + 0.42, i / 14.0)) * s * 0.52)
			m.draw_colored_polygon(fp, col)
			if kind == "flame":
				var ip := PackedVector2Array([c + Vector2(0.02, -0.22) * s])
				for i in 11: ip.append(c + Vector2(0, 0.38) * s + Vector2.from_angle(lerpf(-0.4, PI + 0.4, i / 10.0)) * s * 0.26)
				m.draw_colored_polygon(ip, col.lerp(Color(1, 1, 0.8), 0.6))
		"hourglass":
			m.draw_colored_polygon(_pts(c, s, [Vector2(-0.52, -0.66), Vector2(0.52, -0.66), Vector2(0.06, 0), Vector2(-0.06, 0)]), col)
			m.draw_colored_polygon(_pts(c, s, [Vector2(-0.06, 0), Vector2(0.06, 0), Vector2(0.52, 0.66), Vector2(-0.52, 0.66)]), col)
			m.draw_line(c + Vector2(-0.68, -0.74) * s, c + Vector2(0.68, -0.74) * s, col, lw)
			m.draw_line(c + Vector2(-0.68, 0.74) * s, c + Vector2(0.68, 0.74) * s, col, lw)
			m.draw_colored_polygon(_pts(c, s, [Vector2(-0.26, -0.36), Vector2(0.26, -0.36), Vector2(0, -0.08)]), dk)
		"moon":
			var mp := PackedVector2Array()
			for i in 21: mp.append(c + Vector2.from_angle(lerpf(PI * 0.32, PI * 1.68, i / 20.0) ) * s * 0.7)
			for i in 17: mp.append(c + Vector2(0.3, -0.06) * s + Vector2.from_angle(lerpf(PI * 1.52, PI * 0.48, i / 16.0)) * s * 0.52)
			m.draw_colored_polygon(mp, col)
		"coin":
			m.draw_circle(c, s * 0.7, col)
			m.draw_arc(c, s * 0.5, 0.0, TAU, 20, col.darkened(0.45), maxf(1.0, s * 0.1))
			m.draw_line(c + Vector2(0, -0.32) * s, c + Vector2(0, 0.32) * s, col.darkened(0.45), lw)
		"diamond":
			m.draw_colored_polygon(_pts(c, s, [Vector2(0, -0.76), Vector2(0.56, 0), Vector2(0, 0.76), Vector2(-0.56, 0)]), col)
			m.draw_line(c + Vector2(-0.56, 0) * s, c + Vector2(0.56, 0) * s, dk, maxf(1.0, s * 0.08))
		"scroll":
			m.draw_rect(Rect2(c + Vector2(-0.52, -0.66) * s, Vector2(1.04, 1.32) * s), col)
			for i in 3: m.draw_line(c + Vector2(-0.32, -0.32 + i * 0.3) * s, c + Vector2(0.32, -0.32 + i * 0.3) * s, dk, maxf(1.0, s * 0.1))
		"target":
			m.draw_arc(c, s * 0.64, 0.0, TAU, 24, col, lw)
			m.draw_arc(c, s * 0.3, 0.0, TAU, 16, col, lw)
			for d in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
				m.draw_line(c + d * s * 0.46, c + d * s * 0.9, col, lw)
		"split": # one body tearing into two
			m.draw_circle(c + Vector2(-0.34, 0.1) * s, s * 0.4, col)
			m.draw_circle(c + Vector2(0.34, -0.1) * s, s * 0.4, col)
			m.draw_polyline(_pts(c, s, [Vector2(0.06, -0.8), Vector2(-0.12, -0.3), Vector2(0.1, 0.1), Vector2(-0.1, 0.5), Vector2(0.04, 0.8)]), dk, lw)
		"rage": # stacked arrows, ever stronger
			for i in 3:
				var yy := 0.5 - i * 0.48
				m.draw_colored_polygon(_pts(c, s, [Vector2(-0.6, yy + 0.2), Vector2(0, yy - 0.3), Vector2(0.6, yy + 0.2), Vector2(0.36, yy + 0.32), Vector2(0, yy + 0.02), Vector2(-0.36, yy + 0.32)]), col)
		"crack": # a bone breaking
			m.draw_line(c + Vector2(-0.56, 0.56) * s, c + Vector2(0.56, -0.56) * s, col, maxf(2.0, s * 0.3))
			for p in [Vector2(-0.62, 0.42), Vector2(-0.42, 0.66), Vector2(0.62, -0.42), Vector2(0.42, -0.66)]: m.draw_circle(c + p * s, s * 0.18, col)
			m.draw_polyline(_pts(c, s, [Vector2(-0.22, -0.22), Vector2(0.02, 0.0), Vector2(-0.06, 0.08), Vector2(0.2, 0.26)]), dk, lw)
		"anchor": # a weight chained to the feet
			m.draw_arc(c + Vector2(0, -0.58) * s, s * 0.16, 0.0, TAU, 12, col, lw)
			m.draw_line(c + Vector2(0, -0.42) * s, c + Vector2(0, 0.62) * s, col, lw * 1.3)
			m.draw_line(c + Vector2(-0.34, -0.16) * s, c + Vector2(0.34, -0.16) * s, col, lw)
			m.draw_arc(c + Vector2(0, 0.12) * s, s * 0.56, PI * 0.15, PI * 0.85, 12, col, lw * 1.2)
		"broken": # a shield split down the middle
			m.draw_colored_polygon(_pts(c, s, [Vector2(-0.66, -0.64), Vector2(-0.08, -0.64), Vector2(0.06, -0.2), Vector2(-0.1, 0.2), Vector2(0, 0.74), Vector2(-0.66, 0.04)]), col)
			m.draw_colored_polygon(_pts(c, s, [Vector2(0.06, -0.64), Vector2(0.66, -0.64), Vector2(0.66, 0.04), Vector2(0.12, 0.66), Vector2(0.06, 0.2), Vector2(0.2, -0.2)]), col)
		"dagger": # a knife in the back
			m.draw_colored_polygon(_pts(c, s, [Vector2(0, -0.86), Vector2(0.16, -0.1), Vector2(-0.16, -0.1)]), col)
			m.draw_line(c + Vector2(-0.42, -0.06) * s, c + Vector2(0.42, -0.06) * s, col, lw)
			m.draw_line(c + Vector2(0, -0.06) * s, c + Vector2(0, 0.5) * s, col, lw * 1.2)
			m.draw_circle(c + Vector2(0, 0.62) * s, s * 0.14, col)
		"horns": # Death Wish: a horned skull
			m.draw_colored_polygon(_pts(c, s, [Vector2(-0.42, -0.36), Vector2(-0.98, -0.98), Vector2(-0.74, -0.3), Vector2(-0.56, -0.14)]), col)
			m.draw_colored_polygon(_pts(c, s, [Vector2(0.42, -0.36), Vector2(0.98, -0.98), Vector2(0.74, -0.3), Vector2(0.56, -0.14)]), col)
			glyph("skull", c + Vector2(0, 0.12) * s, s * 0.82, col)
		"abyss": # Lifeless Void: a ring around nothing, pulled inward
			m.draw_circle(c, s * 0.8, col)
			m.draw_circle(c, s * 0.6, dk)
			for i in 3:
				var a0 := i * TAU / 3.0
				m.draw_arc(c, s * (0.28 + 0.1 * i), a0, a0 + 2.3, 10, col, maxf(1.0, lw * 0.7))
			m.draw_circle(c, s * 0.12, col.lerp(Color.WHITE, 0.5))
		"cross":
			m.draw_rect(Rect2(c + Vector2(-0.2, -0.66) * s, Vector2(0.4, 1.32) * s), col)
			m.draw_rect(Rect2(c + Vector2(-0.66, -0.2) * s, Vector2(1.32, 0.4) * s), col)
		_:
			m.draw_circle(c, s * 0.5, col)

func _pts(c: Vector2, s: float, l: Array) -> PackedVector2Array:
	var out := PackedVector2Array()
	for p in l: out.append(c + p * s)
	return out

## One icon of the row: framed glyph, a small number in the corner, a tooltip on hover
func icon(r: Rect2, kind: String, col: Color, badge: String, title: String, lines: Array, pulse := 0.0) -> void:
	var c := r.get_center()
	if pulse > 0.0: m._glow(c, r.size.x * (0.75 + pulse * 0.2), Color(col, 0.35 * pulse))
	m._box(r, BG, col.darkened(0.15), 5, 2)
	glyph(kind, c, r.size.x * 0.34, col.lerp(Color.WHITE, 0.15))
	if badge != "":
		m._to(r.position + Vector2(0, r.size.y + 9), badge, 10, Color.WHITE, r.size.x, 1)
	if m.hud._hov(r.grow(1)):
		m._box(r.grow(1), Color(0, 0, 0, 0), Color.WHITE, 5, 1)
		m.hud.tip(Vector2(c.x, r.end.y + 6.0), title, lines, col, true)

# ---------- the row ----------
## Every rule of this floor: [glyph, colour, badge, title, lines, pulse, curse key]
func entries(me: Dictionary) -> Array:
	var w = m.world
	var out: Array = []
	var gold_x := int(round(Curses.heat(w) * Curses.GOLD_PER * 100.0))
	var drop_x := int(round(Curses.heat(w) * Curses.DROP_PER * 100.0))
	for k in Curses.KEYS:
		if not Curses.has(w, k): continue
		var cl: Array = [[str(Curses.LIST[k][1]), m.UI_RED], ["Until floor %d" % Curses.until(w), m.UI_DIM],
			["Your curses pay +%d%% gold and XP, +%d%% drops" % [gold_x, drop_x], m.UI_GOLD],
			["Reach floor %d alive for the Tribute" % Curses.until(w), m.UI_GOLD]]
		if k == "horde": cl.insert(1, ["Each monster pays a third", m.UI_DIM])
		out.append([Curses.LIST[k][2], Curses.col(k), "", ("Void curse  " if Curses.is_void(k) else "Curse  ") + short_name(k), cl, 0.5 + 0.5 * sin(w.time_s * 2.4), k])
	for k in Curses.WISH_KEYS: # the wishes: their pain while it holds, their chance for the whole run
		var on := Curses.has(w, k)
		var cnt := int(w.hell_wish) if k == "deathwish" else int(w.void_wish)
		if cnt <= 0 and not on: continue
		var wl: Array = []
		if on: wl.append([str(Curses.LIST[k][1]), m.UI_RED]); wl.append([Curses.WISH_NOTE, m.UI_DIM]); wl.append(["Until floor %d" % Curses.until(w), m.UI_DIM])
		wl.append_array(wish_lines(k, 0))
		out.append([Curses.LIST[k][2], Curses.col(k), "%d%%" % roundi(cnt * Curses.WISH_STEP * 100.0), "Dark wish  " + short_name(k) + (" x%d" % cnt if cnt > 1 else ""), wl, (0.5 + 0.5 * sin(w.time_s * 3.1)) if on else 0.0, k if on else ""])
	if w.mutator != "":
		if World.Muts.is_deadly(w.mutator): # deadly mutators of floor 10+, Pandemonium shows its two
			var ml: Array = [[str(World.MUTATORS.get(w.mutator, "")), m.UI_TEXT]] if w.mutator != "Pandemonium" else []
			for k in World.Muts.active(w):
				if w.mutator == "Pandemonium": ml.append([str(k), World.Muts.COL]); ml.append([str(World.MUTATORS.get(k, "")), m.UI_TEXT])
			out.append([World.Muts.glyph(w.mutator), World.Muts.COL, "", w.mutator, ml, 0.4 + 0.4 * sin(w.time_s * 3.0), ""])
		else:
			out.append([MUT_GLYPH.get(w.mutator, "star"), ORANGE, "", w.mutator, [[str(World.MUTATORS.get(w.mutator, "")), m.UI_TEXT]], 0.0, ""])
	var pk: String = Pacts.active(w)
	if pk != "":
		out.append(["drop", Color(1.0, 0.35, 0.42), "", str(Pacts.NAME[pk]), [[_cap(str(Pacts.COST[pk])), m.UI_RED], [_cap(str(Pacts.GAIN[pk])), m.UI_GOLD]], 0.0, ""])
	var ek := str(w.event.get("k", ""))
	if ek != "" and Events.NAME.has(ek):
		var el: Array = [[_cap(str(Events.INFO[ek])), m.UI_TEXT]]; var eb := ""
		if ek == "horde":
			var hw := int(w.event.get("wave", 0))
			if w.event.get("done", false): el = [["Broken. The last wave fell", m.UI_GREEN]]
			elif hw > 0: el = [["Wave %d of %d, %d monsters left" % [hw, Events.HORDE_WAVES, int(w.event.get("left", 0))], m.UI_TEXT]]; eb = "%d/%d" % [hw, Events.HORDE_WAVES]
			else:
				var s := maxi(0, int(float(w.event.get("next", 0.0)) - float(w.event.get("t", 0.0))))
				el = [["It comes in %d s" % s, m.UI_TEXT]]; eb = "%ds" % s
		elif ek == "rain" and float(w.event.get("t", 0.0)) > Events.RAIN_T: el = [["It is over", m.UI_DIM]]
		out.append([EV_GLYPH[ek], EV_COL[ek], eb, _cap(str(Events.NAME[ek]).to_lower()), el, 0.0, ""])
	var btx: String = Bounties.text(w)
	if btx != "":
		var parts := btx.split("  ", false, 1)
		var bcol: Color = m.UI_GREEN if w.bounty.get("done", false) else (m.UI_DIM if w.bounty.get("fail", false) else Bounties.COL)
		out.append(["scroll", bcol, "", "Contract  " + _cap(parts[0].to_lower()), [[_cap(parts[1]) if parts.size() > 1 else "", m.UI_TEXT]], 0.0, ""])
	if World.Nemesis.active(w):
		var nm: Dictionary = w.nemesis
		var here: bool = w.enemies.any(func(o): return int(o.get("nem", 0)) > 0)
		var due := int(nm.get("due", 0))
		var where := "On this floor" if here else ("Hunts you from floor %d" % due if w.floor_num < due else "Hunts you")
		out.append(["target", World.Nemesis.COL, "", "Nemesis  " + str(nm.get("nm", "?")), [["Level %d" % int(nm.get("lv", 1)), m.UI_TEXT], [where, m.UI_RED if here else m.UI_DIM]], 0.6 if here else 0.0, ""])
	for it in w.items:
		if it["k"] == "B":
			out.append(["diamond", m.UI_VIOLET, "", "Hidden shrine", [["A cracked wall hides a party shrine on this floor", m.UI_TEXT]], 0.0, ""])
			break
	if w.dark and not w.is_safe:
		out.append(["moon", Color(0.6, 0.7, 1.0), "", "Dark floor", [["Light the braziers to see further", m.UI_TEXT]], 0.0, ""])
	if w.is_void(w.floor_num):
		out.append(["eye", Color(0.72, 0.45, 1.0), "", "The Void", [["Monsters have %.1fx life and %.1fx damage" % [World.VOID_HP, World.VOID_ATK], m.UI_RED], ["Away from a lit brazier the dark eats you", m.UI_RED], ["Potions are weak, nothing else heals", m.UI_RED]], 0.0, ""])
	elif w.is_hell(w.floor_num):
		out.append(["flame", Color(1.0, 0.35, 0.15), "", "Hell", [["Monsters have %.1fx life and %.1fx damage" % [World.HELL_HP, World.HELL_ATK], m.UI_RED], ["The best loot there is", m.UI_GOLD]], 0.0, ""])
	if w.floor_num >= 100 and not w.is_safe:
		var has := {}
		for pid in w.players.keys():
			var q: Dictionary = w.players[pid]
			if q["alive"]: has[str(World.ROLES.get(q["cls"], "DAMAGE"))] = true
		if not has.has("TANK"): out.append(["iron", m.UI_RED, "", "No tank", [["No tank stands with the party. Deep monsters hit hard", m.UI_TEXT]], 0.5, ""])
		if not has.has("HEALER") and not has.has("SUPPORT"): out.append(["cross", m.UI_RED, "", "No healer", [["No healer stands with the party. Deep floors weaken potions", m.UI_TEXT]], 0.5, ""])
	if not w.reaper.is_empty() and (w.reaper.get("on", false) or float(w.reaper.get("left", 999.0)) < 90.0):
		if w.reaper.get("on", false):
			out.append(["skull", m.UI_RED, "", "The Reaper", [["It hunts you. Take the stairs", m.UI_RED]], 0.6 + 0.4 * sin(w.time_s * 8.0), ""])
		else:
			var rl := int(w.reaper["left"])
			out.append(["hourglass", m.UI_RED, "%ds" % rl, "The Reaper", [["Comes in %d s" % rl, m.UI_RED], ["Clear the floor and go down before it", m.UI_DIM]], 0.4 if rl < 20 else 0.0, ""])
	return out

## What a wish pays: its chance now, and with `more` taken on top
func wish_lines(k: String, more: int) -> Array:
	var w = m.world
	var hell := k == "deathwish"
	var cnt := (int(w.hell_wish) if hell else int(w.void_wish)) + more
	var base: float = float(World.MODES.get(w.mode, World.MODES["ENDLESS"])["hell"]) if hell else World.VOID_CHANCE
	var ch := minf(Curses.WISH_CAP, base + cnt * Curses.WISH_STEP) if cnt > 0 else base
	var place := "Hell" if hell else "the Void"
	var from: int = World.HELL_FROM if hell else World.VOID_FROM
	return [["%s%s comes %d%% more often, taken %d time%s" % ["With this one " if more > 0 else "", place if more > 0 else _cap(place), roundi(cnt * Curses.WISH_STEP * 100.0), cnt, "" if cnt == 1 else "s"], m.UI_GOLD],
		["%s per stretch from floor %d: %d%%, never certain" % [_cap(place), from, roundi(ch * 100.0)], m.UI_GOLD],
		["No gold, XP, drops or Tribute", m.UI_DIM]]

static func _cap(s: String) -> String:
	return s.left(1).to_upper() + s.substr(1) if s != "" else s

## The row, left aligned at x0 under the title box. Returns its height (0 when empty)
func draw_row(x0: float, y0: float, max_w: float, me: Dictionary) -> float:
	var list := entries(me)
	_slots.clear()
	if list.is_empty(): return 0.0
	var n := mini(list.size(), maxi(1, int(max_w / STEP)))
	var now := _now()
	for i in n:
		var e: Array = list[i]
		var r := Rect2(x0 + i * STEP, y0, SZ, SZ)
		if e[6] != "":
			_slots[e[6]] = r.get_center()
			if _flying(e[6], now): continue # the glyph is still on its way from the sigil
		icon(r, e[0], e[1], e[2], e[3], e[4], e[5])
	var badged := false
	for i in n: badged = badged or list[i][2] != ""
	return SZ + (12.0 if badged else 0.0)

func _flying(k: String, now: float) -> bool:
	for a in _anims:
		if a["k"] == k and now - float(a["t0"]) < FLY_AT + FLY_T: return true
	return false

# ---------- curse animations ----------
## Every frame of play: learn where the sigils stand, start the animation of a curse just bound
func watch() -> void:
	var w = m.world
	for it in w.items:
		if it["k"] == "K": _sigils[str(it.get("ck", ""))] = Vector2(it["x"], it["y"])
	var cur: Dictionary = w.curses if w.curses is Dictionary else {}
	if not _seen_ok: # a save loaded or a game joined: what is there was not just taken
		_seen = cur.duplicate(); _seen_ok = true
		return
	var now := _now()
	for k in cur.keys():
		if _seen.has(k) or not Curses.LIST.has(k): continue
		var at: Vector2 = _sigils.get(k, Vector2.INF)
		if at == Vector2.INF and w.players.has(m.net.my_pid): at = Vector2(w.players[m.net.my_pid]["x"], w.players[m.net.my_pid]["y"])
		var t0 := now # curses bound together play one after the other
		for o in _anims: t0 = maxf(t0, float(o["t0"]) + BOUND_T * 0.7)
		_anims.append({"k": k, "t0": t0, "at": at})
		m.shake_t = maxf(m.shake_t, 0.3)
		if Curses.is_wish(k): # a dark wish: a short scream, the screen bleeds red
			m.shake_t = maxf(m.shake_t, 0.55)
			if m.audio != null and m.audio.has_method("wish_scream"): m.audio.wish_scream(k == "lifeless")
	if cur.is_empty() and not _seen.is_empty() and w.is_safe:
		_lift_t = now + 2.8 # after the floor banner of the sanctuary
		_lift_n = _seen.keys().filter(func(q): return not Curses.is_wish(str(q))).size()
	_seen = cur.duplicate()
	var keep: Array = []
	for a in _anims:
		if now - float(a["t0"]) < BOUND_T: keep.append(a)
	_anims = keep

func reset() -> void:
	_seen = {}; _seen_ok = false; _anims.clear(); _sigils.clear(); _lift_t = -99.0

## In world space (zoomed): the shockwave out of the sigil
func draw_world(off: Vector2) -> void:
	var now := _now()
	for a in _anims:
		var t := now - float(a["t0"])
		if t < 0.0 or t > 1.1: continue
		var c: Vector2 = off + Vector2(a["at"]) * m.TILE
		var ac := Curses.col(str(a["k"]))
		var k := t / 1.1
		for j in 3:
			var kk := clampf(k * 1.4 - j * 0.18, 0.0, 1.0)
			if kk <= 0.0: continue
			m.draw_arc(c, 20.0 + kk * 300.0, 0.0, TAU, 48, Color(ac.lerp(Color.WHITE, 0.2 * j), (1.0 - kk) * 0.8), 6.0 - j * 1.5)
		m._glow(c, 40.0 + k * 90.0, Color(ac, 0.7 * (1.0 - k)))
		for i in 12: # dark sparks flung out
			var ang := i * TAU / 12.0 + float(a["k"].hash() % 7)
			var d := 18.0 + k * 150.0 * (0.7 + 0.3 * sin(i * 3.1))
			m.draw_circle(c + Vector2.from_angle(ang) * d, 3.5 * (1.0 - k), Color(0.85, 0.55, 1.0, 1.0 - k))

## On screen (unzoomed): the purple flash, the glyph flying to its icon and the banner
func draw_screen(vs: Vector2) -> void:
	var now := _now()
	var w = m.world
	for a in _anims:
		var t := now - float(a["t0"])
		if t < 0.0: continue
		var k: String = a["k"]
		var ac := Curses.col(k)
		var vd := Curses.is_void(k)
		var wish := Curses.is_wish(k)
		if wish: _bleed(vs, t)
		elif t < 0.5: m.draw_rect(Rect2(Vector2.ZERO, vs), (Color(0.03, 0.0, 0.08, 0.5) if vd else Color(0.5, 0.03, 0.03, 0.25)) * Color(1, 1, 1, 1.0 - t / 0.5))
		var from: Vector2 = (m._cam_offset() + Vector2(a["at"]) * m.TILE + Vector2(0, -16)) * m.zoom
		var to: Vector2 = _slots.get(k, Vector2(vs.x * 0.5, 70))
		if t < FLY_AT: # the glyph rises out of the sigil, big
			var u := t / FLY_AT
			var p := from + Vector2(0, -40.0 * u)
			m._glow(p, 46.0, Color(ac, 0.6))
			glyph("skull" if vd else Curses.LIST[k][2], p, 12.0 + 12.0 * u, ac.lerp(Color.WHITE, 0.35))
		elif t < FLY_AT + FLY_T: # then flies into its icon
			var u := (t - FLY_AT) / FLY_T
			var e := 1.0 - pow(1.0 - u, 3.0)
			var p0 := from + Vector2(0, -40)
			var p := p0.lerp(to, e) + Vector2(0, -60.0 * sin(PI * e))
			m._glow(p, 40.0 - 20.0 * e, Color(ac, 0.55))
			glyph(Curses.LIST[k][2], p, lerpf(24.0, 9.5, e), ac.lerp(Color.WHITE, 0.35))
		elif t < FLY_AT + FLY_T + 0.5: # lands with a ring
			var u := (t - FLY_AT - FLY_T) / 0.5
			m.draw_arc(to, 14.0 + 26.0 * u, 0.0, TAU, 24, Color(0.9, 0.6, 1.0, 1.0 - u), 3.0)
		# the banner
		var ba := clampf(minf(t * 4.0, (BOUND_T - t) * 2.5), 0.0, 1.0)
		if ba > 0.0:
			var y := vs.y * 0.42
			m.draw_rect(Rect2(Vector2(0, y - 36), Vector2(vs.x, 70)), Color(0.06, 0.0, 0.1, 0.62 * ba))
			m.draw_rect(Rect2(Vector2(0, y - 36), Vector2(vs.x, 2)), Color(ac, 0.8 * ba))
			m.draw_rect(Rect2(Vector2(0, y + 32), Vector2(vs.x, 2)), Color(ac, 0.8 * ba))
			var tf: Font = m.title_font if m.title_font != null else ThemeDB.fallback_font
			var title := ("DARK WISH  " if wish else ("VOID CURSE BOUND  " if vd else "CURSE BOUND  ")) + short_name(k).to_upper()
			m.draw_string_outline(tf, Vector2(0, y), title, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 28, 6, Color(0, 0, 0, ba))
			m.draw_string(tf, Vector2(0, y), title, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 28, Color(ac.lerp(Color.WHITE, 0.45), ba))
			if wish:
				var cnt := int(w.hell_wish) if k == "deathwish" else int(w.void_wish)
				m._to(Vector2(0, y + 23), "%s now comes %d%% more often. Deathbound bosses until floor %d" % ["Hell" if k == "deathwish" else "The Void", roundi(cnt * Curses.WISH_STEP * 100.0), Curses.until(w)], 14, Color(1.0, 0.7, 0.66, ba), vs.x, 1)
			else:
				m._to(Vector2(0, y + 23), "%s until floor %d" % [str(Curses.LIST[k][1]), Curses.until(w)], 14, Color(1.0, 0.78, 0.78, ba), vs.x, 1)
	var lt := now - _lift_t
	if lt >= 0.0 and lt < 3.0:
		var la := clampf(minf(lt * 4.0, (3.0 - lt) * 2.0), 0.0, 1.0)
		var y := vs.y * 0.42
		m.draw_rect(Rect2(Vector2(0, y - 36), Vector2(vs.x, 70)), Color(0.08, 0.06, 0.0, 0.6 * la))
		m.draw_rect(Rect2(Vector2(0, y - 36), Vector2(vs.x, 2)), Color(m.UI_GOLD, 0.8 * la))
		m.draw_rect(Rect2(Vector2(0, y + 32), Vector2(vs.x, 2)), Color(m.UI_GOLD, 0.8 * la))
		var tf2: Font = m.title_font if m.title_font != null else ThemeDB.fallback_font
		m.draw_string_outline(tf2, Vector2(0, y), "THE CURSES LIFT", HORIZONTAL_ALIGNMENT_CENTER, vs.x, 28, 6, Color(0, 0, 0, la))
		m.draw_string(tf2, Vector2(0, y), "THE CURSES LIFT", HORIZONTAL_ALIGNMENT_CENTER, vs.x, 28, Color(1.0, 0.85, 0.4, la))
		m._to(Vector2(0, y + 23), ("Tribute paid for %d curse%s" % [_lift_n, "" if _lift_n == 1 else "s"]) if _lift_n > 0 else "The dark wishes fade. They pay no Tribute", 14, Color(1.0, 0.92, 0.7, la), vs.x, 1)

## A dark wish taken: the whole screen floods red, the edges stay bloody a moment, two heartbeats
func _bleed(vs: Vector2, t: float) -> void:
	if t > 1.6: return
	var a := 1.0 - t / 1.6
	m.draw_rect(Rect2(Vector2.ZERO, vs), Color(0.55, 0.0, 0.02, 0.55 * a * a))
	var beat := maxf(0.0, 1.0 - absf(t - 0.12) * 7.0) + maxf(0.0, 1.0 - absf(t - 0.5) * 7.0) * 0.7
	var edge := 0.5 * a + 0.35 * beat
	for i in 10: # a thick bloody frame that thins toward the middle
		var d := (i + 1) * minf(vs.x, vs.y) * 0.018
		var c := Color(0.35, 0.0, 0.0, edge * (1.0 - i / 10.0) * 0.32)
		m.draw_rect(Rect2(0, 0, vs.x, d), c); m.draw_rect(Rect2(0, vs.y - d, vs.x, d), c)
		m.draw_rect(Rect2(0, 0, d, vs.y), c); m.draw_rect(Rect2(vs.x - d, 0, d, vs.y), c)

# ---------- the party vote (multiplayer) ----------
## A sigil waits for the party: what it is, who asked, the votes, Yes and No for whoever has not voted.
## Then a moment of the result when the party said no (a yes plays the CURSE BOUND banner)
func draw_vote(vs: Vector2) -> void:
	var w = m.world
	var v: Dictionary = w.curse_vote if w.curse_vote is Dictionary else {}
	if v.is_empty():
		var vo: Dictionary = w.vote_out if w.vote_out is Dictionary else {}
		var age := float(w.time_s) - float(vo.get("t", -99.0))
		if vo.is_empty() or vo.get("ok", false) or age < 0.0 or age > 3.0 or not Curses.LIST.has(str(vo.get("k", ""))): return
		var la := clampf(minf(age * 4.0, (3.0 - age) * 2.0), 0.0, 1.0)
		var y0 := vs.y * 0.3
		m.draw_rect(Rect2(Vector2(0, y0 - 26), Vector2(vs.x, 50)), Color(0.04, 0.04, 0.06, 0.6 * la))
		m._to(Vector2(0, y0), "THE PARTY REFUSED %s" % short_name(str(vo["k"])).to_upper(), 22, Color(0.75, 0.9, 1.0, la), vs.x, 1)
		m._to(Vector2(0, y0 + 18), "%d yes, %d no" % [int(vo.get("y", 0)), int(vo.get("n", 0))], 13, Color(0.8, 0.8, 0.85, la), vs.x, 1)
		return
	var k := str(v.get("k", ""))
	if not Curses.LIST.has(k): return
	var col := Curses.col(k)
	var me: String = m.net.my_pid
	var yes: Array = v.get("yes", []); var no: Array = v.get("no", [])
	var voted: bool = me in yes or me in no
	var pw := minf(560.0, vs.x - 40.0)
	var lines: Array = [[str(Curses.LIST[k][1]), m.UI_RED]]
	if Curses.is_wish(k): lines.append([Curses.WISH_NOTE, m.UI_DIM]); lines.append(wish_lines(k, 1)[1])
	var lh := float(m.fs(13) + 4)
	var nls: Array = []
	var th := 0.0
	for l in lines:
		var nl := clampi(ceili(m.tw(str(l[0]), 13) / (pw - 40.0)), 1, 3)
		nls.append(nl); th += nl * lh
	var ph := 80.0 + th + 76.0
	var r := Rect2(vs.x * 0.5 - pw * 0.5, vs.y * 0.18, pw, ph)
	var pulse := 0.5 + 0.5 * sin(_now() * 4.0)
	m._glow(r.get_center(), pw * 0.55, Color(col, 0.12 + 0.06 * pulse))
	m._box(r, Color(0.04, 0.02, 0.06, 0.94), col, 8, 2)
	glyph(str(Curses.LIST[k][2]), r.position + Vector2(36, 38), 16.0, col.lerp(Color.WHITE, 0.3))
	var tf: Font = m.title_font if m.title_font != null else ThemeDB.fallback_font
	m.draw_string(tf, r.position + Vector2(66, 34), "BIND %s?" % short_name(k).to_upper(), HORIZONTAL_ALIGNMENT_LEFT, pw - 80, 22, col.lerp(Color.WHITE, 0.35))
	m._t(r.position + Vector2(66, 56), "%s wants it. Yes must outnumber no" % str(v.get("nm", "A hero")), 13, m.UI_DIM, pw - 80)
	var ly := r.position.y + 86
	for i in lines.size():
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(r.position.x + 20, ly), str(lines[i][0]), HORIZONTAL_ALIGNMENT_LEFT, pw - 40, m.fs(13), 3, lines[i][1])
		ly += int(nls[i]) * lh
	var left := maxf(0.0, float(v.get("end", 0.0)) - float(w.time_s))
	var bar := Rect2(r.position.x + 20, r.end.y - 62, pw - 40, 5)
	m.draw_rect(bar, Color(1, 1, 1, 0.1))
	m.draw_rect(Rect2(bar.position, Vector2(bar.size.x * left / Curses.VOTE_T, bar.size.y)), Color(col, 0.8))
	m._t(Vector2(r.position.x + 20, r.end.y - 68), "Yes %d   No %d   of %d heroes" % [yes.size(), no.size(), w.players.size()], 13, m.UI_TEXT, 300)
	m._t(Vector2(r.end.x - 120, r.end.y - 68), "%d s" % ceili(left), 13, m.UI_DIM, 100, 2)
	if voted:
		m._t(Vector2(r.position.x, r.end.y - 22), "You voted %s. Waiting for the party" % ("yes" if me in yes else "no"), 14, m.UI_DIM, pw, 1)
	else:
		var bw := (pw - 60) * 0.5
		m._btn_text(Rect2(r.position.x + 20, r.end.y - 48, bw, 34), "Y", "Yes, bind it", func(): m.net.send_inv("vote", 1), false, m.UI_RED)
		m._btn_text(Rect2(r.position.x + 40 + bw, r.end.y - 48, bw, 34), "N", "No", func(): m.net.send_inv("vote", 0), false, m.UI_GREEN)
