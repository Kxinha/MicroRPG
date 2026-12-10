extends RefCounted
# The item catalog: which gear this player has ever found (user://codex.json), the screen that
# shows every item and how rare it is, and the card that pops up on a new find.
# The numbers come from items.gd, the same ones that roll the drops.

const Items := preload("res://items.gd")
const ICONS := preload("res://items.png") # tools/build_items.py: a row per kind, a column per rarity
const FILE := "user://codex.json"
const KIND_NAME := {"armor": "Armor", "ring": "Ring"}
const KIND_INFO := {
	"armor": "Its strength is added to your defense.",
	"ring": "Every point of strength is worth 1.5% crit."
}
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
		var key := [it["name"], it["r"], it["v"], it.get("mods", {})].hash()
		if _known.has(key): continue
		_known[key] = true
		var id := Items.id_of(it)
		var new := not found.has(id)
		if new: found[id] = world.floor_num; dirty = true
		if not first and (new or Items.tier_of(it) >= 3): _queue.append({"it": it.duplicate(), "new": new, "t": 4.0})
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
		KEY_TAB: page = 1 - page
		KEY_1: page = 0
		KEY_2: page = 1
		KEY_Q, KEY_MINUS: step_floor(-1)
		KEY_E, KEY_EQUAL: step_floor(1)
		KEY_LEFT, KEY_A: sel.x = posmod(sel.x - 1, 7)
		KEY_RIGHT, KEY_D: sel.x = posmod(sel.x + 1, 7)
		KEY_UP, KEY_W: sel.y = posmod(sel.y - 1, Items.KINDS.size())
		KEY_DOWN, KEY_S: sel.y = posmod(sel.y + 1, Items.KINDS.size())
	return true

func step_floor(d: int) -> void:
	var next := fl
	for x in MARKS:
		if d > 0 and x > fl: next = x; break
		if d < 0 and x < fl: next = x
	fl = next

func icon(p: Vector2, px: float, kind: String, tier: int, mod := Color.WHITE) -> void:
	m.draw_texture_rect_region(ICONS, Rect2(p, Vector2(px, px)), Rect2(tier * 34 + 1, Items.KINDS.find(kind) * 34 + 1, 32, 32), mod)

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
	m._t(r.position + Vector2(190, 31), "%d of %d found" % [found.size(), Items.KINDS.size() * 7], 13, m.UI_DIM)
	m._bar(Rect2(r.position + Vector2(292, 21), Vector2(110, 9)), found.size() / 70.0, m.UI_GOLD)
	m._btn_text(Rect2(r.end.x - 336, r.position.y + 10, 130, 30), "1", "Items", func(): page = 0, page == 0, m.UI_GOLD)
	m._btn_text(Rect2(r.end.x - 198, r.position.y + 10, 178, 30), "2", "Rarity guide", func(): page = 1, page == 1, m.UI_GOLD)
	if page == 0: _items(r)
	else: _guide(r)
	m._t(Vector2(r.position.x + 20, r.end.y - 12), "Arrows or mouse   |   ESC back", 11, m.UI_DIM)

func _floor_picker(p: Vector2) -> void:
	for i in 2:
		var b := Rect2(p + Vector2(i * 132, 0), Vector2(40, 22))
		m._btn(b, step_floor.bind(i * 2 - 1))
		m._t(b.position + Vector2(0, 16), "< Q" if i == 0 else "E >", 12, m.UI_GOLD, 40, 1)
	m._t(p + Vector2(40, 16), "on floor %d" % fl, 12, m.UI_TEXT, 92, 1)

func _items(r: Rect2) -> void:
	var o := r.position + Vector2(20, 72)
	for x in 7: m._t(o + Vector2(74.5 + x * 50, 0), Items.RARITIES[x], 9, col(x), 49, 1)
	for y in Items.KINDS.size():
		var kind: String = Items.KINDS[y]
		m._t(o + Vector2(0, 31 + y * 43), KIND_NAME.get(kind, kind), 13, m.UI_TEXT)
		for x in 7:
			var c := Rect2(o + Vector2(76 + x * 50, 8 + y * 43), Vector2(46, 39))
			var on := sel == Vector2i(x, y)
			var has := found.has("%s:%d" % [kind, x])
			m._btns.append([c, func(): sel = Vector2i(x, y)])
			m._box(c, col(x).darkened(0.72) if has else Color(0.05, 0.06, 0.09), Color.WHITE if on else (col(x) if has else col(x).darkened(0.6)), 5, 2 if on else 1)
			icon(c.position + Vector2(7, 3), 32, kind, x, Color.WHITE if has else Color(0, 0, 0, 0.75))
			if not has: m._t(c.position + Vector2(0, 25), "?", 14, col(x).darkened(0.25), 46, 1)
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
	m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x + 88, y + 18), nm, HORIZONTAL_ALIGNMENT_LEFT, wd - 88, 16, 2, c if has else m.UI_DIM)
	m._t(Vector2(x + 88, y + 56), "%s %s" % [Items.RARITIES[t], KIND_NAME.get(kind, kind)], 12, c)
	if has: m._t(Vector2(x + 88, y + 73), "First found on floor %d" % int(found[id]), 11, m.UI_DIM)
	y += 98
	var stat := ""
	if KIND_INFO.has(kind): stat = KIND_INFO[kind]
	else:
		var wd_: Dictionary = World.WEAPONS[kind]
		stat = "%s, damage x%.2f, every %.2f s" % ["Ranged" if wd_["ranged"] else "Melee", wd_["mult"], wd_["cd"]]
	m._t(Vector2(x, y), stat, 12, m.UI_TEXT, wd)
	m._t(Vector2(x, y + 19), "Strength +%d on floor %d" % [Items.base_value(fl, t), fl], 12, m.UI_TEXT)
	var mods := int(World.MOD_COUNT[Items.RARITIES[t]])
	m._t(Vector2(x, y + 38), "No bonus stats" if mods == 0 else "%d bonus stat%s" % [mods, "s" if mods > 1 else ""], 12, m.UI_GREEN if mods > 0 else m.UI_DIM)
	y += 50
	var pw := Items.power_text(kind, t)
	m._box(Rect2(x, y, wd, 62), c.darkened(0.82) if pw != "" else Color(0.05, 0.06, 0.09), Color(0, 0, 0, 0), 5)
	if pw != "":
		m._t(Vector2(x + 10, y + 19), "POWER  %s" % Items.POWERS[kind][0], 13, c)
		m.draw_multiline_string(ThemeDB.fallback_font, Vector2(x + 10, y + 37), pw, HORIZONTAL_ALIGNMENT_LEFT, wd - 20, 12, 2, m.UI_TEXT)
	else:
		m._t(Vector2(x + 10, y + 19), "No power", 13, m.UI_DIM)
		m._t(Vector2(x + 10, y + 37), "Powers begin at Legendary.", 12, m.UI_DIM)
	y += 84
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
	for t in 7:
		var b := Rect2(x, y + 6 + t * 24, wd, 22)
		m._box(b, m.UI_CARD, Color(0, 0, 0, 0), 4)
		m.draw_rect(Rect2(b.position + Vector2(0, 2), Vector2(4, 18)), col(t))
		var n := 0
		for kd in Items.KINDS: n += int(found.has("%s:%d" % [kd, t]))
		var mods := int(World.MOD_COUNT[Items.RARITIES[t]])
		var cells := [Items.RARITIES[t], "floor %d" % Items.FIRST_FLOOR[t], "x%.2f" % (1.0 + t * 0.65), str(mods) if mods > 0 else "none", "yes" if t >= Items.FIRST_POWER else "no", "%d of %d" % [n, Items.KINDS.size()]]
		for i in 6: m._t(b.position + Vector2(xs[i] + (12 if i == 0 else 0), 16), cells[i], 12, col(t) if i == 0 else (m.UI_DIM if cells[i] in ["none", "no"] else m.UI_TEXT))
	y += 206
	m._t(Vector2(x, y + 2), "HOW OFTEN IT DROPS", 12, m.UI_GOLD)
	m._t(Vector2(x + 150, y + 2), "Gear is rare. Deeper floors bring better odds.", 12, m.UI_DIM)
	_floor_picker(Vector2(r.end.x - 192, y - 14))
	y += 24
	for t in 7: m._t(Vector2(x + 176 + t * 79, y), Items.RARITIES[t], 10, col(t), 76, 1)
	var row := 0
	for s in Items.SOURCES:
		var b := Rect2(x, y + 6 + row * 25, wd, 23)
		m._box(b, m.UI_CARD, Color(0, 0, 0, 0), 4)
		m._t(b.position + Vector2(10, 16), Items.SOURCES[s]["name"], 12, m.UI_TEXT)
		for t in 7:
			var n := Items.one_in(s, fl, t)
			m._t(b.position + Vector2(176 + t * 79, 16), ratio(n) if n > 0.0 else "never", 11, col(t) if n > 0.0 else m.UI_LINE, 76, 1)
		row += 1

# The card of a find, over the action bar
func draw_card(vs: Vector2) -> void:
	if card.is_empty(): return
	var it: Dictionary = card["it"]; var t := Items.tier_of(it); var c := col(t)
	var a := clampf(minf((4.0 - card["t"]) * 5.0, card["t"] * 2.0), 0.0, 1.0)
	var r := Rect2(vs.x * 0.5 - 165, vs.y - 142 + (1.0 - a) * 12.0, 330, 62)
	m._box(r, Color(0.04, 0.05, 0.08, 0.94), c, 8, 2)
	m._box(Rect2(r.position + Vector2(8, 8), Vector2(46, 46)), c.darkened(0.75), c, 5)
	item_icon(r.position + Vector2(11, 11), 40, it)
	m._t(r.position + Vector2(66, 19), "NEW IN THE CATALOG" if card["new"] else "RARE FIND", 10, m.UI_GOLD if card["new"] else m.UI_DIM)
	m._t(r.position + Vector2(0, 19), Items.RARITIES[t], 11, c, 318, 2)
	m._t(r.position + Vector2(66, 38), m._item_line(it), 14, c, 256)
	var pw := Items.power_text(Items.kind_of(it), t)
	m._t(r.position + Vector2(66, 54), pw if pw != "" else (m._mods_text(it) if m._mods_text(it) != "" else "Press I to see your gear"), 11, m.UI_TEXT, 256)
