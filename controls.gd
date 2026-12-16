extends RefCounted
# Every key of the game can be changed in Options > Controls. Kept in settings.cfg [keys].
# The mouse always attacks (left) and casts the class skill (right). Menu keys inside screens stay fixed.
const ACTIONS := [
	["up", "Move up", KEY_W], ["down", "Move down", KEY_S], ["left", "Move left", KEY_A], ["right", "Move right", KEY_D],
	["attack", "Attack", KEY_SPACE], ["skill", "Class skill", KEY_E], ["dash", "Dash", KEY_SHIFT], ["potion", "Potion", KEY_Q],
	["ult", "Ultimate", KEY_F], ["spell1", "Spell 1", KEY_1], ["spell2", "Spell 2", KEY_2], ["spell3", "Spell 3", KEY_3],
	["spell4", "Spell 4", KEY_4], ["spell5", "Spell 5", KEY_5], ["door", "Open door", KEY_R], ["inventory", "Inventory", KEY_I],
	["skills", "Abilities", KEY_T], ["map", "Map", KEY_M], ["catalog", "Item catalog", KEY_C], ["info", "Stats (hold)", KEY_TAB],
	["help", "Help", KEY_H], ["call1", "Shout Follow me", KEY_F5], ["call2", "Shout Need Heal", KEY_F6], ["call3", "Shout Boss here", KEY_F7], ["ping", "Ping the map (or middle mouse)", KEY_G],
	["staff1", "Staff spell 1", KEY_6], ["staff2", "Staff spell 2", KEY_7], ["staff3", "Staff spell 3", KEY_8],
]
## The ability slots of the action bar: class skill, spells 1 to 5, ultimate
const SLOTS := ["skill", "spell1", "spell2", "spell3", "spell4", "spell5", "ult"]
const FIXED := [KEY_ESCAPE, KEY_ENTER, KEY_KP_ENTER] # never bound: they open the menu and confirm
var m: Node2D
var keys := {}
var sel := 0
var waiting := false
var note := ""

func _init(main: Node2D) -> void:
	m = main
	reset()

func reset() -> void:
	for a in ACTIONS: keys[a[0]] = a[2]

func code(id: String) -> int:
	return int(keys.get(id, KEY_NONE))

## Short name for key caps
func name(id: String) -> String:
	return key_text(code(id))

static func key_text(k: int) -> String:
	match k:
		KEY_SPACE: return "SPACE"
		KEY_SHIFT: return "SHIFT"
		KEY_CTRL: return "CTRL"
		KEY_ALT: return "ALT"
		KEY_TAB: return "TAB"
		KEY_BACKSPACE: return "BKSP"
		KEY_CAPSLOCK: return "CAPS"
		KEY_UP: return "UP"
		KEY_DOWN: return "DOWN"
		KEY_LEFT: return "LEFT"
		KEY_RIGHT: return "RIGHT"
		KEY_NONE: return "-"
	return OS.get_keycode_string(k).to_upper()

## The action of a key press, "" if none
func action_of(k: int) -> String:
	for a in ACTIONS:
		if code(a[0]) == k: return a[0]
	return ""

func held(id: String) -> bool:
	var k := code(id)
	return k != KEY_NONE and (Input.is_key_pressed(k) or Input.is_physical_key_pressed(k))

func load_from(cf: ConfigFile) -> void:
	reset()
	if cf.has_section_key("input", "door"): keys["door"] = int(cf.get_value("input", "door", KEY_R)) # 4.x setting
	for a in ACTIONS:
		var k := int(cf.get_value("keys", a[0], keys[a[0]]))
		if k > 0 and not k in FIXED: keys[a[0]] = k
	# Two actions on one key (a hand edited file): the later one goes back to its default when free
	var seen := {}
	for a in ACTIONS:
		if seen.has(code(a[0])): keys[a[0]] = a[2] if action_of(a[2]) == "" else KEY_NONE
		seen[code(a[0])] = true

func save_to(cf: ConfigFile) -> void:
	for a in ACTIONS: cf.set_value("keys", a[0], code(a[0]))

## Gives the key to an action. An action that had it gets the old key back (swap)
func bind(id: String, k: int) -> void:
	if k in FIXED: note = "%s is kept for menus" % key_text(k); return
	var other := action_of(k)
	if other != "" and other != id:
		keys[other] = code(id)
		note = "%s took %s, %s now uses %s" % [_label(id), key_text(k), _label(other), key_text(code(other))]
	else: note = "%s uses %s" % [_label(id), key_text(k)]
	keys[id] = k
	m._save_settings()

func _label(id: String) -> String:
	for a in ACTIONS:
		if a[0] == id: return a[1]
	return id

# ---------- the screen ----------
func key(k: int) -> bool: # false goes back to Options
	if waiting:
		waiting = false
		if k == KEY_ESCAPE: note = ""; return true
		bind(ACTIONS[sel][0], k)
		return true
	match k:
		KEY_ESCAPE: note = ""; return false
		KEY_UP: sel = posmod(sel - 1, ACTIONS.size())
		KEY_DOWN: sel = posmod(sel + 1, ACTIONS.size())
		KEY_LEFT, KEY_RIGHT: sel = (sel + int((ACTIONS.size() + 1) / 2)) % ACTIONS.size()
		KEY_ENTER, KEY_KP_ENTER: waiting = true; note = ""
		KEY_BACKSPACE: reset(); m._save_settings(); note = "Default keys back"
	return true

func _pick(i: int) -> void:
	sel = i; waiting = true; note = ""

func draw(vs: Vector2) -> void:
	m._menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(330, 290), Vector2(660, 580))
	m._panel(r, "CONTROLS")
	var half := int((ACTIONS.size() + 1) / 2)
	var step := 32.0 if half <= 13 else 30.0 # 6.5.0 the staff keys made the rows longer
	for i in ACTIONS.size():
		var b := Rect2(r.position.x + 18 + int(i / half) * 316.0, r.position.y + 48 + (i % half) * step, 308, step - 3.0)
		var on: bool = i == sel and waiting
		m._btn(b, _pick.bind(i), i == sel, m.UI_GOLD)
		m._t(b.position + Vector2(12, 20), ACTIONS[i][1], 13, m.UI_TEXT)
		var kt := "press a key" if on else name(ACTIONS[i][0])
		var kw := maxf(46.0, 16.0 + kt.length() * 8.0)
		var kr := Rect2(b.end.x - kw - 8, b.position.y + (b.size.y - 21.0) * 0.5, kw, 21)
		m._box(kr, Color(0.35, 0.22, 0.04) if on else Color(0.07, 0.06, 0.07), m.UI_GOLD if on or i == sel else Color(0.5, 0.4, 0.22), 4)
		m._t(kr.position + Vector2(0, 15), kt, 11, Color.WHITE if on else m.UI_GOLD, kw, 1)
	var y := r.position.y + 48 + half * step + 6
	m._t(Vector2(r.position.x, y + 14), note if note != "" else "Left click attacks and right click casts the class skill too", 12, m.UI_GREEN if note != "" else m.UI_DIM, r.size.x, 1)
	m._btn_text(Rect2(r.position.x + 18, r.end.y - 60, 308, 36), "BKSP", "Default keys", func(): reset(); m._save_settings(); note = "Default keys back", false, m.UI_GOLD)
	m._btn_text(Rect2(r.position.x + 334, r.end.y - 60, 308, 36), "ESC", "Back", func(): waiting = false; m.screen = "OPTIONS", false, m.UI_RED)
	m._t(Vector2(r.position.x, r.end.y - 10), "Click a row or Enter, then press the new key. ESC cancels", 11, m.UI_DIM, r.size.x, 1)
