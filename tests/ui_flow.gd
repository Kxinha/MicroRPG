extends SceneTree
# Walks the menus with real key events: Singleplayer, modes, Multiplayer, Eternal Talents, Options, Quit.
# Run with XDG_DATA_HOME on a throwaway folder: it starts a solo run in slot 3.
var main: Node2D
var frame := 0
var fails := 0
func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)

func _k(code: int, shift := false) -> void:
	var e := InputEventKey.new(); e.keycode = code; e.pressed = true; e.shift_pressed = shift
	main._unhandled_key_input(e)

func _ok(c: bool, m: String) -> void:
	print("[PASS] " if c else "[FAIL] ", m)
	if not c: fails += 1

func _type(ch: String) -> void:
	var e := InputEventKey.new(); e.pressed = true; e.unicode = ch.unicode_at(0)
	e.keycode = OS.find_keycode_from_string(ch.to_upper()) if ch != " " else KEY_SPACE
	if ch == ".": e.keycode = KEY_PERIOD
	if ch == ":": e.keycode = KEY_COLON
	main._unhandled_key_input(e)

func _process(_dt: float) -> bool:
	frame += 1
	if frame != 3: return false
	main.et.file = "user://eternal_flow.json"
	SaveMgr.delete_slot(3)
	_ok(main.screen == "WELCOME", "a fresh profile asks for a player name")
	main.chars.new_name = ""
	for ch in "João": _type(ch)
	_k(KEY_ENTER)
	main.chars.load_file()
	_ok(main.screen == "MENU" and main.chars.user == "João", "the player name is saved with its accents")
	_k(KEY_1); _ok(main.screen == "SLOTS", "1 opens the save slots")
	_k(KEY_3); _ok(main.screen == "MODE", "an empty slot asks for the mode")
	_k(KEY_ESCAPE); _ok(main.screen == "SLOTS", "ESC goes back to the slots")
	_k(KEY_3); _k(KEY_2); _ok(main.screen == "CLASS" and main.run_mode == "HARD", "2 picks Hard")
	_k(KEY_ESCAPE); _ok(main.screen == "MODE", "ESC on the classes goes back to the modes")
	_k(KEY_1); _k(KEY_4); _ok(main.screen == "PLAY" and main.world.mode == "TRIAL" and main.world.players["1"]["cls"] == "Paladin", "a Trial run starts (%s)" % main.world.mode)
	# The inventory and its forge, the abilities screen (5.0.0)
	var me: Dictionary = main.world.players["1"]
	me["gold"] = 100000; me["lv"] = 12; me["inv"].append({"name": "Test Ring", "slot": "ring", "r": "Rare", "v": 10, "mods": {"crit": 3}})
	_k(KEY_I); _ok(main.inv_open and main.bag.sel == 0, "I opens the inventory")
	_k(KEY_U); _ok(int(me["inv"][0].get("up", 0)) == 1 and int(me["inv"][0]["v"]) > 10, "U upgrades the piece (%s)" % str(me["inv"][0]))
	_k(KEY_L); _ok(me["inv"][0].get("lk", false), "L locks it")
	_k(KEY_X); _ok(me["inv"].size() == 1, "a locked piece is not sold")
	_k(KEY_LEFT); _ok(main.bag.sel >= 100, "left from the bag walks to the worn pieces (%d)" % main.bag.sel)
	_k(KEY_ESCAPE); _ok(not main.inv_open, "ESC closes the inventory")
	_k(KEY_T); _ok(main.talent_open and main.skills.tab == 1, "T opens the abilities")
	_k(KEY_E); _ok(main.world.ab_up(me, 0) == 1, "E raises the class skill")
	_k(KEY_TAB); _ok(main.skills.tab == 0, "TAB shows the talents")
	_k(KEY_ESCAPE); _ok(not main.talent_open, "ESC closes it")
	var ce := InputEventKey.new(); ce.keycode = KEY_1; ce.pressed = true; ce.ctrl_pressed = true
	main._unhandled_key_input(ce); _ok(main.world.ab_up(me, 1) == 1, "Ctrl+1 raises the first spell")
	# Every key can be changed (5.1.0)
	main.ctl.bind("skill", KEY_G); _ok(main.ctl.code("skill") == KEY_G, "the class skill moves to G")
	main.ctl.bind("skill", KEY_I); _ok(main.ctl.code("skill") == KEY_I and main.ctl.code("inventory") == KEY_G, "taking the inventory key swaps them")
	_k(KEY_G); _ok(main.inv_open, "the inventory opens on its new key"); _k(KEY_ESCAPE)
	main.ctl.bind("spell1", KEY_Z); _k(KEY_T); _k(KEY_Z); _ok(main.world.ab_up(me, 1) == 2, "a moved spell key raises that spell"); _k(KEY_ESCAPE)
	main.ctl.bind("skill", KEY_ESCAPE); _ok(main.ctl.code("skill") == KEY_I, "ESC can not be taken")
	var cf3 := ConfigFile.new(); cf3.load("user://settings.cfg")
	_ok(int(cf3.get_value("keys", "inventory", 0)) == KEY_G, "the keys are kept in the settings")
	main.ctl.reset(); main._save_settings(); _ok(main.ctl.code("skill") == KEY_E, "default keys come back")
	_k(KEY_ESCAPE); _ok(main.pause_open, "ESC pauses")
	_k(KEY_M); _ok(main.screen == "MENU", "M goes to the main menu and saves")
	var meta := SaveMgr.get_slot_meta(3)
	_ok(meta.get("mode", "") == "TRIAL" and int(meta.get("goal", 0)) == 50, "the save knows its mode %s" % str(meta))
	_k(KEY_1); _k(KEY_3); _ok(main.screen == "PLAY" and main.world.mode == "TRIAL", "the save loads straight into its run")
	main.world.players["1"]["gold"] = 999
	main._notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
	_ok(not main.net.active and int(SaveMgr.get_slot_meta(3).get("gold", 0)) == 999, "closing the window saves first")
	main._pause_act("menu")
	_k(KEY_1); _k(KEY_4)
	_ok(main.screen == "SLOTS", "the Daily requires investment in Eternal Talents")
	main.et.ranks = {"root": 1, "0a": 3, "0b": 3, "0cL": 3, "0cR": 2}
	_k(KEY_4)
	_ok(main.screen == "CLASS" and main.run_mode == "DAILY", "25 invested Embers unlock the Daily")
	_k(KEY_4)
	var today := World.daily_date()
	_ok(main.screen == "PLAY" and main.world.daily_ranked and main.world.map_seed == World.daily_seed(today), "the first attempt starts ranked on the UTC seed")
	_ok(main.net.active_slot == SaveMgr.DAILY_SLOT and SaveMgr.get_slot_meta(3) == meta.merged({"gold": 999.0}, true), "the Daily has its own save and leaves the solo slot intact")
	_ok(World.DAILY_MUTATORS.has(main.world.mutator), "the Daily applies a hostile mutator from floor one")
	main._pause_act("menu")
	_k(KEY_1); _k(KEY_4)
	_ok(main.screen == "PLAY" and main.world.daily_ranked, "continuing keeps the ranked attempt")
	main.world.players["1"]["alive"] = false
	main._rank_watch()
	main.daily.load_day(today)
	_ok(main.daily.dead and main.daily.tries == 1, "death closes the ranked attempt on disk")
	_k(KEY_R)
	_ok(not main.world.daily_ranked and main.world.map_seed == World.daily_seed(today), "retry plays the same seed in practice")
	main._pause_act("menu")
	_k(KEY_2); _ok(main.screen == "MULTI", "2 opens Multiplayer")
	_k(KEY_N); _ok(main.screen == "CHARNEW", "N with no characters opens New character")
	for ch in "Zé da Silva 1234567": _type(ch)
	_k(KEY_TAB); _k(KEY_TAB)
	_ok(main.chars.new_name == "Zé da Silva 12" and main.chars.new_cls == "Mage", "the name is typed, 14 letters at most, Tab picks the class (%s %s)" % [main.chars.new_name, main.chars.new_cls])
	_k(KEY_ENTER); _ok(main.screen == "CHARS" and main.chars.list.size() == 1, "Enter makes the character")
	_k(KEY_N); _k(KEY_ESCAPE); _ok(main.screen == "CHARS", "ESC on New character goes back to the list")
	_k(KEY_F); _ok(main.chars.auto == str(main.chars.list[0]["cid"]), "F marks Always use this one")
	var cj := FileAccess.get_file_as_string("user://characters.json")
	_ok(cj.find("Zé da Silva 12") >= 0 and cj.find(main.chars.auto) >= 0, "the characters are kept on disk")
	for i in range(2, 7): main.chars.create("Test %d" % i, "Warrior")
	_ok(main.chars.list.size() == 6 and main.chars.create("Seventh", "Rogue") == "", "the roster stops at six characters")
	_k(KEY_ESCAPE); _ok(main.screen == "MULTI", "ESC on the characters goes back to Multiplayer")
	_ok(main.clean_addr("  https://26.10.20.30:7777/ \n other") == "26.10.20.30:7777", "a pasted link becomes an address")
	_ok(main.clean_addr("my ip is") == "my", "only the first word is taken")
	_k(KEY_2); _ok(main.screen == "JOIN" and main.net.my_name == "Zé da Silva 12" and main.selected_class == "Mage", "Join by IP with the always used character")
	main.join_ip = ""; _k(KEY_ENTER); _ok(main.screen == "JOIN" and main.join_error != "", "an empty address does not go on")
	for ch in "192.168.0.9:7777": _type(ch)
	_ok(main.join_ip == "192.168.0.9:7777", "the address takes a port (%s)" % main.join_ip)
	_k(KEY_DELETE); _ok(main.join_ip == "", "Delete clears it")
	_k(KEY_ESCAPE); _ok(main.screen == "MULTI", "ESC back to Multiplayer")
	_k(KEY_1); _ok(main.screen == "MPSLOTS" and main.pending_mode == "HOST", "Host shows the multiplayer saves")
	_ok(main.mp_metas.size() == 3, "the 3 multiplayer saves are read once")
	_k(KEY_2); _ok(main.screen == "MODE" and main.mp_pick == 2, "an empty multiplayer save asks for the mode")
	_k(KEY_ESCAPE); _ok(main.screen == "MPSLOTS", "ESC on the modes goes back to the multiplayer saves")
	_k(KEY_ESCAPE); _ok(main.screen == "MULTI", "ESC back to Multiplayer")
	var cf2 := ConfigFile.new(); cf2.load("user://settings.cfg")
	_ok(main.player_id.length() == 16 and cf2.get_value("player", "id", "") == main.player_id and main.net.my_id == main.player_id, "this PC has a player id in the settings (%s)" % main.player_id)
	_ok(main.get_window().content_scale_aspect == Window.CONTENT_SCALE_ASPECT_EXPAND, "the picture fills any screen shape")
	_k(KEY_ESCAPE); _ok(main.screen == "MENU", "ESC back to the menu")
	_k(KEY_T); _ok(main.screen == "ETERNAL", "T opens the Eternal Talents")
	main.et.embers = 2; main.et.ranks = {}
	main.et.sel = "root"; _k(KEY_ENTER); _ok(main.et.rank("root") == 1 and main.et.embers == 1, "Enter learns the root")
	_k(KEY_ESCAPE); _ok(main.screen == "MENU", "ESC leaves the tree")
	_k(KEY_O); _ok(main.screen == "OPTIONS", "O opens the options")
	_k(KEY_3); _ok(main.screen == "CONTROLS", "3 opens the controls")
	_k(KEY_DOWN); _k(KEY_ENTER); _ok(main.ctl.waiting, "Enter waits for a key")
	_k(KEY_P); _ok(main.ctl.code("down") == KEY_P, "the next key is bound (Move down on P)")
	_k(KEY_BACKSPACE); _ok(main.ctl.code("down") == KEY_S, "Backspace brings the default keys")
	_k(KEY_ESCAPE); _ok(main.screen == "OPTIONS", "ESC back to the options")
	var v: bool = main.vsync_on
	_k(KEY_1); _ok(main.vsync_on != v, "1 toggles VSync"); _k(KEY_1)
	_k(KEY_ESCAPE); _ok(main.screen == "MENU", "ESC leaves the options")
	_k(KEY_ESCAPE); _ok(main.menu_idx == 8, "ESC on the menu lands on Quit")
	SaveMgr.delete_slot(3)
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://eternal_flow.json"))
	print("=== UI FLOW: %d failures ===" % fails)
	_k(KEY_ENTER) # Quit closes the game
	return false
