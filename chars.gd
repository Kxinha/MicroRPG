extends RefCounted
# The player of this PC and the characters for multiplayer, like an MMO: a user name asked once
# (the online ranking shows it), and up to six characters, each with its own name and class,
# that keep their level, gear and bag from game to game, on any host.
# Kept in user://characters.json. Singleplayer does not use them, it keeps its own save slots.
const FILE := "user://characters.json"
const MAX := 6
const USER_MAX := 16
const CLASS_LIST := ["Warrior", "Rogue", "Mage", "Paladin", "Ranger", "Shaman", "Summoner", "Cleric"]

var m: Node2D
var path := FILE
var user := ""      ## the player's name, asked the first time the game opens
var list: Array = [] ## [{cid, name, cls, made, lv, fl, p}]
var auto := ""      ## cid picked with "Always use this one", "" asks every time
# screens
var sel := 0
var then := ""      ## what comes after picking: "HOST" or "JOIN"
var new_name := ""
var new_cls := "Warrior"
var editing := false
var note := ""
var confirm_del := false

func _init(main: Node2D, p := FILE) -> void:
	m = main; path = p
	load_file()

func load_file() -> void:
	user = ""; list = []; auto = ""
	if not FileAccess.file_exists(path): return
	var d = JSON.parse_string(FileAccess.get_file_as_string(path))
	if not d is Dictionary: return
	user = clean_user(str(d.get("user", "")))
	for c in d.get("list", []):
		if c is Dictionary and str(c.get("cid", "")) != "" and str(c.get("cls", "")) in CLASS_LIST:
			if not c.get("p") is Dictionary: c["p"] = {}
			list.append(c)
		if list.size() >= MAX: break
	auto = str(d.get("auto", ""))
	if find(auto) < 0: auto = ""

func save() -> void:
	var tmp := path + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null: return
	f.store_string(JSON.stringify({"user": user, "list": list, "auto": auto}))
	f.close()
	DirAccess.rename_absolute(ProjectSettings.globalize_path(tmp), ProjectSettings.globalize_path(path))

static func clean_user(s: String) -> String:
	var out := ""
	for ch in s.strip_edges():
		var c := ch.unicode_at(0)
		if (c >= 48 and c <= 57) or (c >= 65 and c <= 90) or (c >= 97 and c <= 122) or ch in ["_", "-", "."] or (c >= 0xC0 and c <= 0x24F): out += ch
		if out.length() >= USER_MAX: break
	return out

func find(cid: String) -> int:
	for i in list.size():
		if str(list[i]["cid"]) == cid: return i
	return -1

func get_char(cid: String) -> Dictionary:
	var i := find(cid)
	return list[i] if i >= 0 else {}

## A new character, "" when the name is taken or the list is full
func create(cname: String, cls: String) -> String:
	cname = Net.clean_name(cname, "")
	if cname.length() < 2: note = "The name needs at least 2 letters"; return ""
	if list.size() >= MAX: note = "Six characters at most. Delete one first"; return ""
	if not cls in CLASS_LIST: return ""
	for c in list:
		if str(c["name"]).to_lower() == cname.to_lower(): note = "You already have %s" % cname; return ""
	var cid := "%08x%08x" % [randi(), randi()]
	list.append({"cid": cid, "name": cname, "cls": cls, "made": Time.get_date_string_from_system(), "lv": 1, "fl": 1, "p": {}})
	save()
	return cid

func delete(cid: String) -> void:
	var i := find(cid)
	if i < 0: return
	list.remove_at(i)
	if auto == cid: auto = ""
	sel = clampi(sel, 0, maxi(0, list.size() - 1))
	save()

## Keeps the hero as it is now in play (host or guest), so the next game goes on from here
func store(cid: String, p: Dictionary) -> void:
	var i := find(cid)
	if i < 0 or p.is_empty() or str(p.get("cls", "")) != str(list[i]["cls"]): return
	var snap := p.duplicate(true)
	for k in ["x", "y", "ix", "iy", "atk_req", "dash_req", "skill_req", "aim_x", "aim_y"]: snap.erase(k)
	list[i]["p"] = snap
	list[i]["lv"] = int(p.get("lv", 1))
	list[i]["fl"] = maxi(int(list[i].get("fl", 1)), int(p.get("best_fl", 1)))
	save()

# ---------- screens: WELCOME (user name), CHARS (pick), CHARNEW (make one) ----------
func open_pick(next: String) -> void:
	then = next; note = ""; confirm_del = false
	sel = maxi(0, find(auto)) if auto != "" else 0
	m.screen = "CHARS" if not list.is_empty() else "CHARNEW"
	if list.is_empty(): _new()

func _new() -> void:
	new_name = ""; new_cls = "Warrior"; editing = true; note = ""
	m.screen = "CHARNEW"

func _play(i: int) -> void:
	if i < 0 or i >= list.size(): return
	m.char_picked(str(list[i]["cid"]), then)

func _card_click(i: int) -> void:
	if sel == i: _play(i)
	else: sel = i

func _ask_delete() -> void:
	if not list.is_empty(): confirm_del = true

func _toggle_auto(i: int) -> void:
	if i < 0 or i >= list.size(): return
	var cid := str(list[i]["cid"])
	auto = "" if auto == cid else cid
	save()

func _make() -> void:
	var cid := create(new_name, new_cls)
	if cid == "": return
	editing = false
	sel = find(cid)
	m.screen = "CHARS"

func _welcome_ok() -> void:
	var u := clean_user(new_name)
	if u.length() < 3: note = "At least 3 letters or digits"; return
	user = u; save(); editing = false; note = ""
	m.screen = "MENU"

func key(ev: InputEventKey) -> void:
	var k := ev.keycode
	match m.screen:
		"WELCOME":
			if k in [KEY_ENTER, KEY_KP_ENTER]: _welcome_ok()
			elif k == KEY_BACKSPACE: new_name = new_name.substr(0, maxi(0, new_name.length() - 1))
			elif k == KEY_V and ev.ctrl_pressed: new_name = clean_user(new_name + DisplayServer.clipboard_get())
			elif ev.unicode >= 32: new_name = clean_user(new_name + char(ev.unicode))
		"CHARNEW":
			if k == KEY_ESCAPE: editing = false; m.screen = "CHARS" if not list.is_empty() else "MULTI"
			elif k in [KEY_ENTER, KEY_KP_ENTER]: _make()
			elif k == KEY_BACKSPACE: new_name = new_name.substr(0, maxi(0, new_name.length() - 1))
			elif k == KEY_TAB or k == KEY_RIGHT: new_cls = CLASS_LIST[(CLASS_LIST.find(new_cls) + 1) % CLASS_LIST.size()]
			elif k == KEY_LEFT: new_cls = CLASS_LIST[posmod(CLASS_LIST.find(new_cls) - 1, CLASS_LIST.size())]
			elif ev.unicode >= 32 and new_name.length() < Net.NAME_MAX: new_name += char(ev.unicode)
		"CHARS":
			if confirm_del:
				if k in [KEY_Y, KEY_ENTER]: delete(str(list[sel]["cid"]))
				confirm_del = false
				if list.is_empty(): _new()
				return
			match k:
				KEY_ESCAPE: m.screen = "MULTI"
				KEY_UP, KEY_W, KEY_LEFT, KEY_A: sel = posmod(sel - 1, maxi(1, list.size()))
				KEY_DOWN, KEY_S, KEY_RIGHT, KEY_D: sel = posmod(sel + 1, maxi(1, list.size()))
				KEY_ENTER, KEY_KP_ENTER, KEY_SPACE: _play(sel)
				KEY_N:
					if list.size() < MAX: _new()
				KEY_DELETE, KEY_X: _ask_delete()
				KEY_F: _toggle_auto(sel)

func draw_welcome(vs: Vector2) -> void:
	m._menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(250, 150), Vector2(500, 300))
	m._panel(r, "WELCOME TO MICRO RPG", m.UI_GOLD)
	var x := r.position.x + 28; var w := r.size.x - 56
	m._t(Vector2(x, r.position.y + 70), "What is your name, adventurer?", 16, m.UI_TEXT)
	m._t(Vector2(x, r.position.y + 92), "It shows in the online ranking. Asked only this once.", 12, m.UI_DIM)
	var nb := Rect2(x, r.position.y + 108, w, 44)
	m._box(nb, Color(0.03, 0.04, 0.07), m.UI_GOLD, 6, 2)
	var blink := "_" if int(Time.get_ticks_msec() / 500) % 2 == 0 else ""
	m._t(nb.position + Vector2(14, 29), new_name + blink, 20, Color(1.0, 0.9, 0.55))
	m._t(nb.position + Vector2(0, 29), "%d/%d" % [new_name.length(), USER_MAX], 11, m.UI_DIM, nb.size.x - 12, 2)
	m._t(Vector2(x, r.position.y + 176), note if note != "" else "Letters, digits, _ - and . (3 to 16)", 12, m.UI_RED if note != "" else m.UI_DIM)
	m._btn_text(Rect2(x, r.end.y - 70, w, 42), "ENTER", "Start", _welcome_ok, false, m.UI_GREEN)
	m.queue_redraw()

func draw_pick(vs: Vector2) -> void:
	m._menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(400, 280), Vector2(800, 560))
	m._panel(r, "CHOOSE YOUR CHARACTER", m.UI_GOLD)
	var prompt: String = {"HOST": "Choose who will host", "JOIN": "Choose who will join"}.get(then, "Manage your multiplayer characters")
	m._t(Vector2(r.position.x, r.position.y + 58), prompt, 13, m.UI_DIM, r.size.x, 1)
	for i in MAX:
		var b := Rect2(r.position + Vector2(20 + (i % 3) * 256.0, 74 + int(i / 3) * 196.0), Vector2(248, 186))
		if i >= list.size():
			if i == list.size():
				m._btn(b, _new, false, m.UI_GREEN)
				m._title(Vector2(b.position.x, b.get_center().y - 4), "+", 40, m.UI_GREEN, b.size.x, 1)
				m._t(Vector2(b.position.x, b.get_center().y + 26), "New character  (N)", 13, m.UI_GREEN, b.size.x, 1)
			else:
				m._box(b, Color(0.05, 0.05, 0.06, 0.6), Color(0.18, 0.16, 0.13), 6)
			continue
		var c: Dictionary = list[i]
		var cls := str(c["cls"]); var col: Color = m.CLS_COL.get(cls, m.UI_BLUE)
		m._btn(b, _card_click.bind(i), i == sel, col)
		var gear: Dictionary = c["p"].get("gear", {}) if c["p"].get("gear") is Dictionary else m.world._default_gear(cls)
		m._glow(b.position + Vector2(62, 84), 54.0, Color(col, 0.25))
		m._shadow(b.position + Vector2(62, 118), 26.0)
		m._draw_doll(cls, gear, b.position + Vector2(62, 84), 76.0)
		m._title(b.position + Vector2(118, 40), str(c["name"]), 16, col, b.size.x - 124)
		m._t(b.position + Vector2(118, 62), cls, 12, m.UI_DIM)
		m._t(b.position + Vector2(118, 86), "Level %d" % int(c.get("lv", 1)), 14, m.UI_TEXT)
		m._t(b.position + Vector2(118, 106), "Best floor %d" % int(c.get("fl", 1)), 12, m.UI_DIM)
		m._t(b.position + Vector2(118, 124), "%sG" % m._short(int(c["p"].get("gold", 0))), 12, m.UI_GOLD)
		var ab := Rect2(b.position + Vector2(10, b.size.y - 38), Vector2(b.size.x - 20, 28))
		var on := auto == str(c["cid"])
		m._btns.append([ab, _toggle_auto.bind(i)])
		m._box(ab, Color(0.10, 0.20, 0.10) if on else Color(0.06, 0.06, 0.07), m.UI_GREEN if on else m.UI_LINE, 4)
		m._box(Rect2(ab.position + Vector2(8, 7), Vector2(14, 14)), m.UI_GREEN if on else Color(0, 0, 0, 0), m.UI_GREEN if on else m.UI_DIM, 3)
		m._t(ab.position + Vector2(30, 19), "Always use this one (F)", 11, m.UI_GREEN if on else m.UI_DIM)
	var y := r.end.y - 48
	if confirm_del and sel < list.size():
		m._t(Vector2(r.position.x, y - 8), "Delete %s for good? Y or Enter deletes, any other key keeps it" % list[sel]["name"], 13, m.UI_RED, r.size.x, 1)
	elif note != "": m._t(Vector2(r.position.x, y - 8), note, 12, m.UI_RED, r.size.x, 1)
	m._btn_text(Rect2(r.position.x + 20, y, 240, 34), "ENTER", "Play", _play.bind(sel), false, m.UI_GREEN)
	m._btn_text(Rect2(r.position.x + 280, y, 240, 34), "DEL", "Delete", _ask_delete, false, m.UI_RED)
	m._btn_text(Rect2(r.position.x + 540, y, 240, 34), "ESC", "Back", func(): m.screen = "MULTI", false, m.UI_BLUE)

func draw_new(vs: Vector2) -> void:
	m._menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(400, 260), Vector2(800, 520))
	m._panel(r, "NEW CHARACTER", m.UI_GREEN)
	var x := r.position.x + 24
	for i in CLASS_LIST.size():
		var cls: String = CLASS_LIST[i]
		var col: Color = m.CLS_COL.get(cls, m.UI_BLUE)
		var b := Rect2(r.position + Vector2(20 + (i % 4) * 190.0, 56 + int(i / 4) * 150.0), Vector2(182, 142))
		m._btn(b, func(): new_cls = cls, new_cls == cls, col)
		m._glow(b.position + Vector2(91, 60), 44.0, Color(col, 0.22 if new_cls == cls else 0.08))
		m._draw_doll(cls, m.world._default_gear(cls), b.position + Vector2(91, 60), 72.0)
		m._title(Vector2(b.position.x, b.end.y - 26), cls, 14, col, b.size.x, 1)
		m._t(Vector2(b.position.x, b.end.y - 9), str(World.ROLES.get(cls, "DAMAGE")), 10, m.UI_DIM, b.size.x, 1)
	var ny := r.position.y + 370
	m._t(Vector2(x, ny), "NAME", 11, m.UI_DIM)
	var nb := Rect2(x, ny + 6, r.size.x - 48, 40)
	m._box(nb, Color(0.03, 0.04, 0.07), m.UI_GOLD, 6, 2)
	var blink := "_" if int(Time.get_ticks_msec() / 500) % 2 == 0 else ""
	m._t(nb.position + Vector2(12, 27), new_name + blink, 18, Color(1.0, 0.9, 0.55))
	m._t(nb.position + Vector2(0, 27), "%d/%d" % [new_name.length(), Net.NAME_MAX], 11, m.UI_DIM, nb.size.x - 12, 2)
	m._t(Vector2(r.position.x, ny + 66), note if note != "" else "Click a class or Tab, type a name, Enter creates", 12, m.UI_RED if note != "" else m.UI_DIM, r.size.x, 1)
	m._btn_text(Rect2(r.position.x + 20, r.end.y - 48, 370, 34), "ENTER", "Create %s" % new_cls, _make, false, m.UI_GREEN)
	m._btn_text(Rect2(r.position.x + 410, r.end.y - 48, 370, 34), "ESC", "Back", func(): editing = false; m.screen = "CHARS" if not list.is_empty() else "MULTI", false, m.UI_RED)
	m.queue_redraw()
