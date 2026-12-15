extends RefCounted
# The item catalog: which gear this player has ever found (user://codex.json), the screen that
# shows every item and how rare it is, and the card that pops up on a new find.
# The numbers come from items.gd, the same ones that roll the drops.

const Items := preload("res://items.gd")
const VoidR := preload("res://voidrealm.gd")
const NR := 8 ## rarity columns (Items.RARITIES)
const SHORT := ["Common", "Uncom.", "Rare", "Epic", "Legend.", "Mythic", "Ancient", "Void"]
const ICONS := preload("res://items.png") # tools/build_items.py: a row per kind, a column per rarity
const FILE := "user://codex.json"
const MARKS := [1, 3, 5, 10, 25, 45, 75, 100]

var m: Node2D # main.gd, which owns the drawing kit
var found := {} # "Sword:4" -> floor of the first one
var page := 0
var sel := Vector2i(0, 0) # rarity, kind
var fl := 1 # floor the odds are shown for
var card := {} # the find on screen: {it, new, t}
var _queue: Array = []
var _known := {} # gear already seen in this run
var _run := ""
var _scan := 0.0

func _init(main: Node2D) -> void:
	m = main
	var d = JSON.parse_string(FileAccess.get_file_as_string(FILE)) if FileAccess.file_exists(FILE) else null
	if typeof(d) == TYPE_DICTIONARY and typeof(d.get("found")) == TYPE_DICTIONARY:
		for id in d["found"]: found[str(id)] = int(d["found"][id])

func _save() -> void:
	var f := FileAccess.open(FILE, FileAccess.WRITE)
	if f: f.store_string(JSON.stringify({"found": found}))

# Looks at the gear of the hero a few times a second: works the same for the host and for guests
func watch(dt: float, world: World, pid: String) -> void:
	if not card.is_empty():
		card["t"] -= dt
		if card["t"] <= 0.0: card = {}
	elif not _queue.is_empty(): card = _queue.pop_front()
	_scan -= dt
	if _scan > 0.0 or not world.players.has(pid): return
	_scan = 0.3
	var run := "%d/%s" % [world.map_seed, pid]
	var first := run != _run # a loaded game is not a shower of finds
	if first: _run = run; _known.clear(); _queue.clear()
	var p: Dictionary = world.players[pid]
	var dirty := false
	var gear: Array = p.get("gear", {}).values() + Array(p.get("inv", []))
	for it in gear:
		if not Items.is_find(it): continue
		var key := [it["name"], it["r"], it.get("v0", it["v"])].hash()
		if _known.has(key): continue
		_known[key] = true
		var id := Items.id_of(it)
		var new := not found.has(id)
		if new: found[id] = world.floor_num; dirty = true
		if not first and (new or Items.tier_of(it) >= 3): _queue.append({"it": it.duplicate(), "new": new, "t": 4.0})
	# The things of the Void are remembered once seen (page 3)
	if world.biome_idx() == World.VOID:
		for e in world.enemies:
			var k := str(e["k"])
			var vk := ("B%d" % int(e.get("bk", -1))) if k == "B" else k
			if (k == "B" or VoidR.DEFS.has(k)) and not found.has("v:" + vk) and world.is_tile_visible(int(e["x"]), int(e["y"])):
				found["v:" + vk] = world.floor_num; dirty = true
	for i in VoidR.LORDS.size():
		if not found.has("ve:%d" % i) and p.get("ve") is Dictionary and int(p["ve"].get(str(i), 0)) > 0:
			found["ve:%d" % i] = world.floor_num; dirty = true
	if dirty: _save()

func open(back: String) -> void:
	m.help_return = back; m.screen = "CATALOG"
	fl = 1
	if back == "PLAY":
		fl = m.world.floor_num
		m.net.paused = m.net.is_offline()

func key(k: int) -> bool: # false closes it
	match k:
		KEY_ESCAPE, KEY_C: return false
		KEY_TAB: sel.y = int(Items.GROUPS[(Items.group_of(sel.y) + 1) % Items.GROUPS.size()][1])
		KEY_1: page = 0
		KEY_2: page = 1
		KEY_3: page = 2
		KEY_Q, KEY_MINUS: step_floor(-1)
		KEY_E, KEY_EQUAL: step_floor(1)
		KEY_LEFT, KEY_A: sel.x = posmod(sel.x - 1, NR)
		KEY_RIGHT, KEY_D: sel.x = posmod(sel.x + 1, NR)
		KEY_UP, KEY_W: sel.y = posmod(sel.y - 1, Items.KINDS.size())
		KEY_DOWN, KEY_S: sel.y = posmod(sel.y + 1, Items.KINDS.size())
	return true

func step_floor(d: int) -> void:
	var next := fl
	for x in MARKS:
		if d > 0 and x > fl: next = x; break
		if d < 0 and x < fl: next = x
	fl = next

func total() -> int:
	return Items.KINDS.size() * Items.RARITIES.size()

func icon(p: Vector2, px: float, kind: String, tier: int, mod := Color.WHITE) -> void:
	if not Items.ROW.has(kind): return
	m.draw_texture_rect_region(ICONS, Rect2(p, Vector2(px, px)), Rect2(tier * 34 + 1, int(Items.ROW[kind]) * 34 + 1, 32, 32), mod)

func _cls() -> String:
	return str(m.world.players[m.net.my_pid]["cls"]) if m.help_return == "PLAY" and m.world.players.has(m.net.my_pid) else ""

func item_icon(p: Vector2, px: float, it: Dictionary) -> void:
	icon(p, px, Items.kind_of(it), Items.tier_of(it))

func col(tier: int) -> Color:
	return m._rarity_col(Items.RARITIES[tier])

static func ratio(n: float) -> String:
	if n <= 0.0: return "never"
	if n < 1.02: return "always"
	if n < 10.0: return "1 in %.1f" % n
	return "1 in %s" % (("%.1fK" % (n / 1000.0)) if n >= 10000.0 else str(int(round(n))))

func draw(vs: Vector2) -> void:
	if m.help_return == "PLAY": m.draw_rect(Rect2(Vector2.ZERO, vs), Color(0.02, 0.02, 0.04))
	else: m._menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(385, 270), Vector2(770, 540))
	m._panel(r, "ITEM CATALOG", m.UI_GOLD)
	var nf := 0
	for id in found: nf += int(not str(id).begins_with("v"))
	m._t(r.position + Vector2(204, 31), "%d of %d found" % [nf, total()], 13, m.UI_DIM)
	m._bar(Rect2(r.position + Vector2(320, 22), Vector2(88, 8)), float(nf) / total(), m.UI_GOLD)
	m._btn_text(Rect2(r.end.x - 400, r.position.y + 10, 104, 30), "1", "Items", func(): page = 0, page == 0, m.UI_GOLD)
	m._btn_text(Rect2(r.end.x - 290, r.position.y + 10, 150, 30), "2", "Rarity guide", func(): page = 1, page == 1, m.UI_GOLD)
	m._btn_text(Rect2(r.end.x - 134, r.position.y + 10, 114, 30), "3", "The Void", func(): page = 2, page == 2, VOID_COL)
	if page == 0: _items(r)
	elif page == 1: _guide(r)
	else: _void_page(r)
	m._t(Vector2(r.position.x + 20, r.end.y - 12), "Arrows or mouse   |   TAB next group   |   ESC back", 11, m.UI_DIM)

func _floor_picker(p: Vector2) -> void:
	for i in 2:
		var b := Rect2(p + Vector2(i * 132, 0), Vector2(40, 22))
		m._btn(b, step_floor.bind(i * 2 - 1))
		m._t(b.position + Vector2(0, 16), "< Q" if i == 0 else "E >", 12, m.UI_GOLD, 40, 1)
	m._t(p + Vector2(40, 16), "on floor %d" % fl, 12, m.UI_TEXT, 92, 1)

func _items(r: Rect2) -> void:
	var g := Items.group_of(sel.y)
	for i in Items.GROUPS.size():
		var gr: Array = Items.GROUPS[i]
		var cb := Rect2(r.position + Vector2(20 + i * 107, 50), Vector2(103, 22))
		m._btns.append([cb, func(): sel.y = int(gr[1])])
		m._box(cb, m.UI_HOVER if i == g else m.UI_CARD, m.UI_GOLD if i == g else m.UI_LINE, 5)
		m._t(cb.position + Vector2(0, 15), str(gr[0]), 10, m.UI_GOLD if i == g else m.UI_DIM, 103, 1)
	var o := r.position + Vector2(20, 92)
	for x in NR: m._t(o + Vector2(74.5 + x * 44, 0), SHORT[x], 9, col(x), 44, 1)
	var cls := _cls()
	for y in range(int(Items.GROUPS[g][1]), int(Items.GROUPS[g][2])):
		var kind: String = Items.KINDS[y]
		var row := y - int(Items.GROUPS[g][1])
		var mine := cls == "" or Items.can_use(kind, cls)
		m._t(o + Vector2(0, 30 + row * 41), Items.kind_name(kind), 12, m.UI_TEXT if mine else m.UI_LINE, 74)
		for x in NR:
			var c := Rect2(o + Vector2(76 + x * 44, 7 + row * 41), Vector2(41, 38))
			var on := sel == Vector2i(x, y)
			var has := found.has("%s:%d" % [kind, x])
			m._btns.append([c, func(): sel = Vector2i(x, y)])
			m._box(c, col(x).darkened(0.72) if has else Color(0.05, 0.06, 0.09), Color.WHITE if on else (col(x) if has else col(x).darkened(0.6)), 5, 2 if on else 1)
			icon(c.position + Vector2(4.5, 3), 32, kind, x, Color.WHITE if has else Color(0, 0, 0, 0.75))
			if not has: m._t(c.position + Vector2(0, 25), "?", 14, col(x).darkened(0.25), 41, 1)
	_detail(Rect2(r.position + Vector2(462, 54), Vector2(288, 460)))

func _detail(d: Rect2) -> void:
	var kind: String = Items.KINDS[sel.y]; var t := sel.x; var c := col(t)
	var id := "%s:%d" % [kind, t]
	var has := found.has(id)
	m._box(d, m.UI_CARD, c, 8, 2)
	var x := d.position.x + 14; var y := d.position.y + 14; var wd := d.size.x - 28
	m._box(Rect2(x, y, 76, 76), c.darkened(0.78), c, 6, 2)
	icon(Vector2(x + 6, y + 6), 64, kind, t, Color.WHITE if has else Color(0, 0, 0, 0.8))
	if not has: m._t(Vector2(x, y + 49), "?", 32, c, 76, 1)
	var nm: String = Items.NAMES[kind][t] if has else "Not found yet"
	m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x + 88, y + 16), nm, HORIZONTAL_ALIGNMENT_LEFT, wd - 88, 18 if nm.length() <= 20 else 15, 2, c if has else m.UI_DIM)
	m._t(Vector2(x + 88, y + 56), "%s %s" % [Items.RARITIES[t], Items.kind_name(kind)], 12, c)
	if has: m._t(Vector2(x + 88, y + 73), "First found on floor %d" % int(found[id]), 11, m.UI_DIM)
	var cls := _cls()
	m._t(Vector2(x, y + 92), "Used by %s" % Items.users_text(kind), 11, m.UI_RED if cls != "" and not Items.can_use(kind, cls) else m.UI_BLUE, wd)
	y += 108
	var stat := ""
	if Items.STAT.has(kind): stat = Items.STAT_TEXT[Items.STAT[kind]]
	else:
		var wd_: Dictionary = World.WEAPONS[kind]
		stat = "%s, damage x%.2f, every %.2f s" % ["Ranged" if wd_["ranged"] else "Melee", wd_["mult"], wd_["cd"]]
	m._t(Vector2(x, y), stat, 12, m.UI_TEXT, wd)
	m._t(Vector2(x, y + 19), "Strength +%d on floor %d" % [maxi(1, int(round(Items.base_value(fl, t) * float(Items.SLOT_SCALE[Items.slot_of(kind)])))), fl], 12, m.UI_TEXT)
	var mods := int(World.MOD_COUNT[Items.RARITIES[t]])
	m._t(Vector2(x, y + 38), "No bonus stats" if mods == 0 else "%d bonus stat%s" % [mods, "s" if mods > 1 else ""], 12, m.UI_GREEN if mods > 0 else m.UI_DIM)
	y += 50
	var pw := Items.power_text(kind, t)
	m._box(Rect2(x, y, wd, 62), c.darkened(0.82) if pw != "" else Color(0.05, 0.06, 0.09), Color(0, 0, 0, 0), 5)
	if pw != "":
		m._t(Vector2(x + 10, y + 19), "POWER  %s" % Items.POWERS[kind][0], 13, c)
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x + 10, y + 37), pw, HORIZONTAL_ALIGNMENT_LEFT, wd - 20, 14, 2, m.UI_TEXT)
	else:
		m._t(Vector2(x + 10, y + 19), "No power", 13, m.UI_DIM)
		m._t(Vector2(x + 10, y + 37), "Its power begins at %s." % Items.RARITIES[mini(6, Items.first_power(kind))], 12, m.UI_DIM)
	y += 76
	if t >= Items.VOID_T:
		m._t(Vector2(x, y), "ONLY IN THE VOID", 11, c)
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 22), "Never drops by luck. Each Void lord gives every hero 1 in %d, Nhal'Zeth 1 in 2.5. Or the Void forge: an Ancient piece and %d Essences of one lord. The Essence adds a big bonus stat, every socket opens." % [int(round(1.0 / VoidR.VOID_ITEM)), VoidR.INFUSE], HORIZONTAL_ALIGNMENT_LEFT, wd, 14, 7, m.UI_TEXT)
		return
	m._t(Vector2(x, y), "ANY %s DROP" % Items.RARITIES[t].to_upper(), 11, c)
	_floor_picker(Vector2(x + (wd - 172) * 0.5, y + 10))
	y += 34
	if fl < int(Items.FIRST_FLOOR[t]):
		m._t(Vector2(x, y + 22), "Only from floor %d down" % Items.FIRST_FLOOR[t], 13, m.UI_RED)
	else:
		for s in ["enemy", "elite", "chest", "vault", "prize", "boss"]:
			y += 20
			var n := Items.one_in(s, fl, t)
			m._t(Vector2(x, y), Items.SOURCES[s]["name"], 12, m.UI_DIM)
			m._t(Vector2(x, y), ratio(n), 12, m.UI_DIM if n <= 0.0 else (m.UI_GREEN if n < 20.0 else (m.UI_GOLD if n < 500.0 else m.UI_RED)), wd, 2)

func _guide(r: Rect2) -> void:
	var x := r.position.x + 20; var y := r.position.y + 70; var wd := r.size.x - 40
	var xs := [0, 118, 250, 380, 520, 640]
	var heads := ["WHAT IT MEANS", "FOUND FROM", "STRENGTH", "BONUS STATS", "POWER", "YOU FOUND"]
	for i in 6: m._t(Vector2(x + xs[i], y), heads[i], 10, m.UI_DIM)
	for t in NR:
		var b := Rect2(x, y + 6 + t * 22, wd, 20)
		m._box(b, m.UI_CARD, Color(0, 0, 0, 0), 4)
		m.draw_rect(Rect2(b.position + Vector2(0, 2), Vector2(4, 18)), col(t))
		var n := 0
		for kd in Items.KINDS: n += int(found.has("%s:%d" % [kd, t]))
		var mods := int(World.MOD_COUNT[Items.RARITIES[t]])
		var cells := [Items.RARITIES[t], "the Void" if t >= Items.VOID_T else "floor %d" % Items.FIRST_FLOOR[t], "x%.2f" % (1.0 + t * 0.65), str(mods) if mods > 0 else "none", _powers_at(t), "%d of %d" % [n, Items.KINDS.size()]]
		for i in 6: m._t(b.position + Vector2(xs[i] + (12 if i == 0 else 0), 15), cells[i], 12, col(t) if i == 0 else (m.UI_DIM if cells[i] in ["none", "no"] else m.UI_TEXT))
	y += 190
	m._t(Vector2(x, y + 2), "HOW OFTEN IT DROPS", 12, m.UI_GOLD)
	m._t(Vector2(x + 150, y + 2), "Gear is rare. Deeper floors bring better odds.", 12, m.UI_DIM)
	_floor_picker(Vector2(r.end.x - 192, y - 14))
	y += 24
	for t in NR: m._t(Vector2(x + 166 + t * 70, y), Items.RARITIES[t], 10, col(t), 68, 1)
	var row := 0
	for s in Items.SOURCES:
		var b := Rect2(x, y + 6 + row * 25, wd, 23)
		m._box(b, m.UI_CARD, Color(0, 0, 0, 0), 4)
		m._t(b.position + Vector2(10, 16), Items.SOURCES[s]["name"], 12, m.UI_TEXT)
		for t in NR:
			var n := Items.one_in(s, fl, t)
			var txt := ratio(n) if n > 0.0 else ("lords" if t >= Items.VOID_T and s in ["boss", "ancient"] else "never")
			m._t(b.position + Vector2(166 + t * 70, 16), txt, 11, col(t) if n > 0.0 or txt == "lords" else m.UI_LINE, 68, 1)
		row += 1

const VOID_COL := Color(0.55, 1.0, 0.92)
## Page 3: the lords of the Void, their servants and Essences, and the things that crawl there.
## Unknown ones stay dark until seen.
func _void_page(r: Rect2) -> void:
	var x := r.position.x + 20; var y := r.position.y + 58; var wd := r.size.x - 40
	m._t(Vector2(x, y + 12), "1% of the stretches from floor 81 on. Pitch black, crowded, a lord on every floor in its own arena, the most on x5 and x9, the dark pulses away from the light.", 11, m.UI_DIM, wd)
	y += 24
	m._t(Vector2(x, y + 12), "LORD", 10, m.UI_DIM); m._t(Vector2(x + 300, y + 12), "SERVANT", 10, m.UI_DIM); m._t(Vector2(x + 520, y + 12), "ESSENCE (VOID FORGE)", 10, m.UI_DIM)
	for i in VoidR.LORDS.size():
		var L: Dictionary = VoidR.LORDS[i]
		var b := Rect2(x, y + 18 + i * 48, wd, 44)
		m._box(b, m.UI_CARD, Color(0, 0, 0, 0), 5)
		var bk := int(L["bk"]); var mk := str(L["minion"])
		var seen := found.has("v:B%d" % bk); var seen_m := found.has("v:" + mk); var seen_e := found.has("ve:%d" % i)
		m._sprite("B%d" % bk, b.position + Vector2(24, 22), 40.0, false, Color.WHITE if seen else Color(0, 0, 0, 0.85))
		m._t(b.position + Vector2(50, 19), str(World.BOSS_KINDS[bk]["name"]) if seen else "???", 13, VOID_COL if seen else m.UI_LINE, 240)
		m._t(b.position + Vector2(50, 36), str(L["lore"]) if seen else "Not met yet", 10, m.UI_DIM, 240)
		m._sprite(mk + "0", b.position + Vector2(318, 22), 34.0, false, Color.WHITE if seen_m else Color(0, 0, 0, 0.85))
		m._t(b.position + Vector2(340, 19), str(VoidR.DEFS[mk]["name"]) if seen_m else "???", 12, m.UI_TEXT if seen_m else m.UI_LINE, 170)
		m._t(b.position + Vector2(340, 36), "drops its lord's Essence", 10, m.UI_DIM, 170)
		m.essence_icon(b.position + Vector2(522, 8), 28.0, i)
		if not seen_e: m.draw_rect(Rect2(b.position + Vector2(522, 8), Vector2(28, 28)), Color(0, 0, 0, 0.8))
		m._t(b.position + Vector2(558, 19), str(L["ess"]) if seen_e else "???", 12, m.ESS_COL[i] if seen_e else m.UI_LINE, 170)
		m._t(b.position + Vector2(558, 36), "Void piece with +%s" % L["mod"], 10, m.UI_DIM, 170)
	y += 18 + VoidR.LORDS.size() * 48 + 6
	m._t(Vector2(x, y + 12), "THINGS OF THE VOID", 11, VOID_COL)
	var n := 0
	for k in ["b", "k", "s", "t", "u", "v", "w", "x"]:
		var seen := found.has("v:" + k)
		var c := Vector2(x + 30 + n * 90, y + 44)
		m._sprite(k + "0", c, 40.0, false, Color.WHITE if seen else Color(0, 0, 0, 0.85))
		m._t(c + Vector2(-45, 34), str(VoidR.DEFS[k]["name"]) if seen else "???", 10, m.UI_TEXT if seen else m.UI_LINE, 90, 1)
		n += 1

func _powers_at(t: int) -> String:
	var n := 0
	for k in Items.KINDS: n += int(Items.power(k, t) > 0)
	return "no" if n == 0 else ("all" if n == Items.KINDS.size() else "%d kinds" % n)

# The card of a find, over the action bar
func draw_card(vs: Vector2) -> void:
	if card.is_empty(): return
	var it: Dictionary = card["it"]; var t := Items.tier_of(it); var c := col(t)
	var a := clampf(minf((4.0 - card["t"]) * 5.0, card["t"] * 2.0), 0.0, 1.0)
	var r := Rect2(vs.x * 0.5 - 165, vs.y - 214 + (1.0 - a) * 12.0, 330, 62)
	m._box(r, Color(0.04, 0.05, 0.08, 0.94), c, 8, 2)
	m._box(Rect2(r.position + Vector2(8, 8), Vector2(46, 46)), c.darkened(0.75), c, 5)
	item_icon(r.position + Vector2(11, 11), 40, it)
	m._t(r.position + Vector2(66, 19), "NEW IN THE CATALOG" if card["new"] else "RARE FIND", 10, m.UI_GOLD if card["new"] else m.UI_DIM)
	m._t(r.position + Vector2(0, 19), Items.RARITIES[t], 11, c, 318, 2)
	m._t(r.position + Vector2(66, 38), m._item_line(it), 14, c, 256)
	var pw := Items.power_text(Items.kind_of(it), t)
	m._t(r.position + Vector2(66, 54), pw if pw != "" else (m._mods_text(it) if m._mods_text(it) != "" else "Press %s to see your gear" % m.ctl.name("inventory")), 11, m.UI_TEXT, 256)
