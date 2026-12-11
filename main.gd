extends Node2D

const TILE := 36.0
const CLASS_LIST := ["Warrior", "Rogue", "Mage", "Paladin", "Ranger", "Shaman", "Summoner", "Cleric"]
const TILES := preload("res://tiles.png") # tools/build_tiles.py: a row per biome, then the special tiles
const LIQUIDS := {"ACID": [4, Color(0.4, 1.0, 0.3)], "TAR": [5, Color(0.75, 0.6, 0.35)], "FROST": [6, Color(0.5, 0.85, 1.0)], "LAVA": [7, Color(1.0, 0.55, 0.15)], "VOID": [8, Color(0.6, 0.35, 1.0)]}
var zoom := 0.7 # how big the dungeon is drawn, mouse wheel

var world := World.new()
var net := Net.new()
var ai_bridge := AIBridge.new()
var upd := Updater.new()   # update check; while blocks_play() the menu only offers Update/Quit
const GameAudio := preload("res://game_audio.gd")
var audio := GameAudio.new() # music and sounds
const Items := preload("res://items.gd")
const Catalog := preload("res://catalog.gd")
const Eternal := preload("res://eternal.gd")
var et: Eternal # Eternal Talents and the Soul Embers of this PC
const ACTORS_PNG := preload("res://actors.png") # tools/build_actors.py: heroes, monsters, props, effects (64 px HD)
var ACTORS := _smooth(ACTORS_PNG)

## The HD sprites are drawn smooth while the rest of the screen stays crisp
static func _smooth(tex: Texture2D) -> CanvasTexture:
	var ct := CanvasTexture.new()
	ct.diffuse_texture = tex
	ct.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	return ct
const Actors := preload("res://actors.gd")
const Spells := preload("res://spells.gd")
const Deep := preload("res://deep.gd")
const BODY_CELL := {"armor": "armor_", "Leather": "leather_", "Robe": "robe_"}
const HEAD_CELL := {"Helm": "helm_", "Hood": "hood_", "Hat": "hat_"}
var _var_n := {} # monster letter -> how many looks it has
var decals: Array = [] # [x, y, sprite] blood left on the floor
var cat: Catalog # item catalog and the gear found so far
var join_error := ""       # why the last join failed or ended
var _boot_ok := false      # Boot.started_ok() sent once the menu is on screen
var _recheck_t := 0.0

var screen := "MENU" # MENU | SLOTS | MODE | MULTI | MPSLOTS | OPTIONS | ETERNAL | CLASS | JOIN | HEROES | PLAY | HELP | RANK | CATALOG
var inv_sel := 0
var rank_cache: Array = []
var dead_rank := -1
var _seen_enemies := {} # id -> [x, y, color] for death puffs
var help_return := "MENU"
var menu_idx := 0
var selected_slot := 1
var selected_class := "Warrior"
var pending_mode := "SOLO" # SOLO | HOST | JOIN
var run_mode := "TRIAL"    # TRIAL | HARD | ENDLESS (World.MODES)
var opt_idx := 0
var hero_name := ""        # typed in Multiplayer, kept in settings.cfg, every new run uses it
var name_edit := false     # the name box has the keyboard
var _copied_t := 0         # when an address was copied, for the "Copied" mark
var _copied_ip := ""
var join_ip := "127.0.0.1"
var player_id := ""      # random id of this PC in settings.cfg: hosts know our saved heroes by it
var mp_metas: Array = [] # the 3 multiplayer saves, read when the screen opens
var mp_pick := 0         # multiplayer slot the new hosted game goes to
var mp_error := ""
var pause_open := false
var inv_open := false
var map_open := false
var talent_open := false
var victory_hidden := false # ESC on the victory card lets the hero walk the last floor
var vsync_on := false
const DOOR_KEYS := [KEY_R, KEY_E, KEY_C, KEY_X, KEY_Z, KEY_V]
var door_key: int = KEY_R
var shake_t := 0.0
var particles: Array = [] # [{x,y,vx,vy,col,t,sz}]
var _last_hp := -1
var _last_lv := -1
var status_msg := ""
var _pot_was_down := false
var _dash_was_down := false
var _skill_was_down := false

func _ready() -> void:
	_gfx_setup()
	cat = Catalog.new(self)
	et = Eternal.new(self)
	OS.low_processor_usage_mode = true # only draws when something changed: weak PCs stay cool
	texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST # crisp minimap
	_apply_vsync()
	net.name = "Net" # fixed name: RPC paths must match on host and client
	add_child(net)
	add_child(ai_bridge)
	net.setup(world)
	net.state_updated.connect(queue_redraw)
	net.session_ended.connect(_on_session_ended)
	net.heroes_offered.connect(_on_heroes_offered)
	net.embers_won.connect(func(n: int, why: String, kind: String): et.add(n, why, kind); queue_redraw())
	ai_bridge.start(world, net)
	add_child(upd)
	upd.changed.connect(queue_redraw)
	var cli := OS.get_cmdline_user_args()
	if "--update" in cli or "--check-update" in cli: upd.changed.connect(_cli_update.bind("--update" in cli))
	upd.check()
	add_child(audio)
	if not ("--update" in cli or "--check-update" in cli): audio.setup(self)
	if DisplayServer.get_name() != "headless": DisplayServer.window_set_title("MicroRPG " + _version_text())
	queue_redraw()

func _version_text() -> String:
	var b := get_node_or_null("/root/Boot")
	if b == null: return "dev"
	return "v%s%s" % [b.version, " (source)" if b.from_source else ""]

# Command line: `MicroRPG -- --check-update` prints the state and exits
# (0 up to date, 10 update pending, 2 offline, 1 failed); `-- --update` also
# installs a pending update and restarts with the same arguments.
var _cli_state := -1
func _cli_update(install: bool) -> void:
	if upd.state == _cli_state: return
	_cli_state = upd.state
	var S := Updater.State
	match upd.state:
		S.OFF: print("update: checks are off in source runs"); get_tree().quit(0)
		S.CURRENT: print("update: up to date (%s)%s" % [upd.current_version(), (" " + upd.note) if upd.note != "" else ""]); get_tree().quit(0)
		S.OFFLINE: print("update: " + upd.note); get_tree().quit(2)
		S.FAILED: print("update: failed: " + upd.error); get_tree().quit(1)
		S.NEEDED:
			print("update: %s %s pending (running %s)" % [upd.kind, upd.new_version(), upd.current_version()])
			if install: upd.install()
			else: get_tree().quit(10)
		S.DOWNLOADING: print("update: downloading from " + upd.from_name)
		S.INSTALLING: print("update: installing")
		S.RESTARTING: print("update: installed, restarting")

func _on_session_ended(reason: String) -> void:
	join_error = reason
	screen = "JOIN"; pause_open = false; inv_open = false; map_open = false; talent_open = false
	queue_redraw()

func _apply_vsync() -> void:
	if DisplayServer.get_name() == "headless": return
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if vsync_on else DisplayServer.VSYNC_DISABLED)

func _physics_process(dt: float) -> void:
	shake_t = maxf(0.0, shake_t - dt)
	for i in range(particles.size() - 1, -1, -1):
		var pt: Dictionary = particles[i]
		pt["x"] += pt["vx"] * dt; pt["y"] += pt["vy"] * dt; pt["t"] -= dt
		if pt["t"] <= 0.0: particles.remove_at(i)
	_recheck_t += dt
	if _recheck_t > Updater.RECHECK_SECONDS:
		_recheck_t = 0.0
		upd.check(true)
	if screen != "PLAY" or (pause_open and net.is_offline()):
		return
	_gfx_watch(dt)
	cat.watch(dt, world, net.my_pid)
	_check_enemy_deaths()
	if inv_open or map_open or talent_open:
		net.send_input(0.0, 0.0, false, false, false, false)
		queue_redraw(); return
	if world.players.has(net.my_pid):
		var me: Dictionary = world.players[net.my_pid]
		var hp_now: int = int(me["hp"])
		if _last_hp != -1 and hp_now < _last_hp:
			shake_t = 0.14
			_spawn_burst(float(me["x"]), float(me["y"]), Color(1.0, 0.3, 0.3), 8)
		var lv_now: int = int(me["lv"])
		if _last_lv != -1 and lv_now > _last_lv:
			_spawn_burst(float(me["x"]), float(me["y"]), Color(1.0, 0.88, 0.25), 16)
		_last_lv = lv_now
		if float(me.get("dash_t", 0.0)) > 0.0:
			_spawn_burst(float(me["x"]), float(me["y"]), Color(0.5, 0.88, 1.0), 2)
		_last_hp = hp_now
	var dx := float(_kp(KEY_D) or _kp(KEY_RIGHT)) - float(_kp(KEY_A) or _kp(KEY_LEFT))
	var dy := float(_kp(KEY_S) or _kp(KEY_DOWN)) - float(_kp(KEY_W) or _kp(KEY_UP))
	var atk := _kp(KEY_SPACE) or _kp(KEY_J) or Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)
	var pot_down := _kp(KEY_U) or _kp(KEY_Q)
	var use_pot := pot_down and not _pot_was_down
	_pot_was_down = pot_down
	var dash_down := _kp(KEY_SHIFT) or _kp(KEY_K)
	var use_dash := dash_down and not _dash_was_down
	_dash_was_down = dash_down
	var skill_down := _kp(KEY_E) or _kp(KEY_L) or Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)
	# When E opens doors, E next to a door does not also cast the skill
	if door_key == KEY_E and _kp(KEY_E) and world.players.has(net.my_pid) and world.door_near(world.players[net.my_pid]).x >= 0: skill_down = false
	var use_skill := skill_down and not _skill_was_down
	_skill_was_down = skill_down
	var aim := _mouse_aim(dt)
	if aim != Vector2.ZERO and world.players.has(net.my_pid): # a guest sees its own hero turn at once
		world.players[net.my_pid]["fx"] = aim.normalized().x
		world.players[net.my_pid]["fy"] = aim.normalized().y
	net.send_input(dx, dy, atk, use_pot, use_dash, use_skill, aim)
	queue_redraw()

# Where the mouse points, in tiles from the hero. The hero always fights that way, wherever it walks.
# Zero when the player has only used the keyboard for a while.
var _mouse_t := 0.0       # seconds the mouse still rules after it last moved
var _target := -1         # id of the enemy under the cursor
func _mouse_aim(dt: float) -> Vector2:
	if Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) or Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT): _mouse_t = 20.0
	elif _kp(KEY_SPACE) or _kp(KEY_J): _mouse_t -= dt * 8.0 # attacking with the keyboard, the mouse is resting
	_mouse_t = maxf(0.0, _mouse_t - dt)
	_target = -1
	if _mouse_t <= 0.0 or not world.players.has(net.my_pid): return Vector2.ZERO
	var me: Dictionary = world.players[net.my_pid]
	var at := Vector2(me["x"], me["y"]) + (get_local_mouse_position() - get_viewport_rect().size * 0.5) / (zoom * TILE)
	var bd := 0.75 # a cursor close enough to an enemy aims at its heart
	for e in world.enemies:
		var r := bd + (0.6 if e["k"] == "B" else 0.0)
		var d := at.distance_to(Vector2(e["x"], e["y"]))
		if d < r and world.is_tile_visible(int(e["x"]), int(e["y"])): bd = minf(bd, d); _target = int(e["id"])
	for e in world.enemies:
		if int(e["id"]) == _target: at = Vector2(e["x"], e["y"])
	var v := at - Vector2(me["x"], me["y"])
	return v if v.length() > 0.12 else Vector2.ZERO

# A crosshair made of pixels, drawn by the system so it never lags. Red over an enemy.
var _cursors := []
var _cursor_now := -1
func _update_cursor() -> void:
	if DisplayServer.get_name() == "headless": return
	var want := 0
	if screen == "PLAY" and not (inv_open or map_open or talent_open or pause_open): want = 2 if _target >= 0 else 1
	if want == _cursor_now: return
	_cursor_now = want
	if _cursors.is_empty():
		for col in [Color(1.0, 0.95, 0.8), Color(1.0, 0.25, 0.2)]:
			var im := Image.create_empty(32, 32, false, Image.FORMAT_RGBA8)
			for pass_n in 2: # a black edge, then the colour
				for y in 32: for x in 32:
					var v := Vector2(absf(x - 15.5), absf(y - 15.5))
					var g := 1.2 if pass_n == 0 else 0.0
					var tick := (minf(v.x, v.y) <= 1.0 + g and maxf(v.x, v.y) >= 6.0 - g and maxf(v.x, v.y) <= 13.0 + g)
					if tick or v.length() <= 1.4 + g: im.set_pixel(x, y, Color(0, 0, 0, 0.8) if pass_n == 0 else col)
			_cursors.append(ImageTexture.create_from_image(im))
	Input.set_custom_mouse_cursor(null if want == 0 else _cursors[want - 1], Input.CURSOR_ARROW, Vector2(16, 16) if want > 0 else Vector2.ZERO)

# The window's X saves like Quit does: solo slot, or the hosted game with the friends' heroes
func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and net.active: net.stop_session()

func _exit_tree() -> void:
	if not _cursors.is_empty(): Input.set_custom_mouse_cursor(null); _cursors.clear()

func _unhandled_input(ev: InputEvent) -> void:
	if screen == "ETERNAL" and not ev is InputEventKey:
		et.input(ev); queue_redraw(); return
	if ev is InputEventMouseMotion:
		if ev.relative.length_squared() > 1.0: _mouse_t = 20.0
		_hover_at(ev.position)
	elif ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT: _click(ev.position)
	elif ev is InputEventMouseButton and ev.pressed and screen == "PLAY" and ev.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		zoom = clampf(zoom + (0.05 if ev.button_index == MOUSE_BUTTON_WHEEL_UP else -0.05), 0.65, 1.0)
		_save_settings(); queue_redraw()

func _unhandled_key_input(ev: InputEvent) -> void:
	if ev is InputEventKey and ev.keycode == KEY_NONE: ev.keycode = ev.physical_keycode
	if not ev.pressed or ev.echo: return
	if screen == "HELP":
		if ev.keycode in [KEY_ESCAPE, KEY_H, KEY_ENTER, KEY_SPACE]:
			screen = help_return
			if screen == "PLAY": net.paused = pause_open and net.is_offline()
			queue_redraw()
		return

	if screen == "CATALOG":
		if not cat.key(ev.keycode): _close_catalog()
		queue_redraw(); return

	if screen == "JOIN":
		match ev.keycode:
			KEY_ESCAPE: screen = "MULTI"
			KEY_ENTER, KEY_KP_ENTER: _join_go()
			KEY_BACKSPACE: join_ip = "" if ev.ctrl_pressed else join_ip.substr(0, maxi(0, join_ip.length() - 1))
			KEY_DELETE: join_ip = ""
			_:
				if ev.ctrl_pressed and ev.keycode == KEY_V: _paste_ip()
				elif not ev.ctrl_pressed:
					var ch := char(ev.unicode) if ev.unicode > 0 else ""
					if ch != "" and join_ip.length() < 40 and (ch.is_valid_int() or ch in [".", "-", ":"] or ch.is_valid_identifier()):
						join_ip += ch
		queue_redraw(); return

	if screen == "RANK":
		if ev.keycode in [KEY_ESCAPE, KEY_ENTER, KEY_SPACE, KEY_R]:
			screen = "MENU"
		queue_redraw(); return

	if screen == "MENU" and upd.blocks_play():
		match ev.keycode:
			KEY_U, KEY_ENTER, KEY_KP_ENTER, KEY_SPACE: upd.install()
			KEY_Q, KEY_ESCAPE:
				if upd.state != Updater.State.INSTALLING: get_tree().quit()
		queue_redraw(); return

	if screen == "MENU":
		match ev.keycode:
			KEY_UP, KEY_W: menu_idx = posmod(menu_idx - 1, MENU_N)
			KEY_DOWN, KEY_S: menu_idx = posmod(menu_idx + 1, MENU_N)
			KEY_ENTER, KEY_KP_ENTER, KEY_SPACE: _exec_menu(menu_idx)
			KEY_ESCAPE: menu_idx = MENU_N - 1 # lands on Quit, Enter closes the game
			KEY_T: _exec_menu(2)
			KEY_C: _exec_menu(3)
			KEY_R: _exec_menu(4)
			KEY_O: _exec_menu(5)
			KEY_H: _exec_menu(6)
			KEY_Q: _exec_menu(7)
			_:
				if ev.keycode >= KEY_1 and ev.keycode < KEY_1 + MENU_N: _exec_menu(ev.keycode - KEY_1)
		queue_redraw(); return

	if screen == "ETERNAL":
		if not et.key(ev.keycode): screen = "MENU"
		queue_redraw(); return

	if screen == "MULTI":
		if name_edit:
			match ev.keycode:
				KEY_ENTER, KEY_KP_ENTER, KEY_TAB, KEY_ESCAPE: _end_name_edit()
				KEY_BACKSPACE:
					hero_name = "" if ev.ctrl_pressed else hero_name.substr(0, maxi(0, hero_name.length() - 1))
				_:
					if ev.ctrl_pressed and ev.keycode == KEY_V: hero_name = Net.clean_name(hero_name + DisplayServer.clipboard_get(), "")
					elif not ev.ctrl_pressed and hero_name.length() < Net.NAME_MAX:
						var c: int = ev.unicode
						var ok := (c > 32 and c < 127) or (c >= 0xC0 and c <= 0x24F) or (c == 32 and hero_name != "" and not hero_name.ends_with(" "))
						if ok: hero_name += char(c)
			queue_redraw(); return
		match ev.keycode:
			KEY_1, KEY_H: _multi("HOST")
			KEY_2, KEY_J: _multi("JOIN")
			KEY_N, KEY_TAB: name_edit = true
			KEY_C: _copy_ip(_my_addresses()[0][0] if not _my_addresses().is_empty() else "")
			KEY_3, KEY_ESCAPE: screen = "MENU"
		queue_redraw(); return

	if screen == "MODE":
		match ev.keycode:
			KEY_1: _pick_mode("TRIAL")
			KEY_2: _pick_mode("HARD")
			KEY_3: _pick_mode("ENDLESS")
			KEY_ESCAPE: screen = "SLOTS" if pending_mode == "SOLO" else "MPSLOTS"
		queue_redraw(); return

	if screen == "MPSLOTS":
		match ev.keycode:
			KEY_ESCAPE: screen = "MULTI"
			KEY_1, KEY_2, KEY_3:
				var s: int = ev.keycode - KEY_1 + 1
				if _kp(KEY_SHIFT): SaveMgr.delete_mp(s); _read_mp_metas()
				else: _pick_mp_slot(s)
		queue_redraw(); return

	if screen == "HEROES":
		match ev.keycode:
			KEY_ESCAPE: _heroes_back()
			KEY_N:
				if net.offers_in: _heroes_new()
			_:
				var i: int = ev.keycode - KEY_1
				if i >= 0 and i < net.offers.size(): _continue_hero(i)
		queue_redraw(); return

	if screen == "OPTIONS":
		match ev.keycode:
			KEY_UP, KEY_W: opt_idx = posmod(opt_idx - 1, OPT_N)
			KEY_DOWN, KEY_S: opt_idx = posmod(opt_idx + 1, OPT_N)
			KEY_ENTER, KEY_KP_ENTER, KEY_SPACE: _option(opt_idx)
			KEY_ESCAPE: screen = "MENU"
			KEY_LEFT, KEY_A, KEY_RIGHT, KEY_D:
				if opt_idx in [3, 4]: _set_volume("music" if opt_idx == 3 else "sound", -1 if ev.keycode in [KEY_LEFT, KEY_A] else 1)
			_:
				if ev.keycode >= KEY_1 and ev.keycode < KEY_1 + OPT_N: opt_idx = ev.keycode - KEY_1; _option(opt_idx)
		queue_redraw(); return

	if screen == "SLOTS":
		var sh := _kp(KEY_SHIFT)
		match ev.keycode:
			KEY_ESCAPE: screen = "MENU"
			KEY_1:
				if sh: SaveMgr.delete_slot(1)
				else: _pick_slot(1)
			KEY_2:
				if sh: SaveMgr.delete_slot(2)
				else: _pick_slot(2)
			KEY_3:
				if sh: SaveMgr.delete_slot(3)
				else: _pick_slot(3)
		queue_redraw(); return

	if screen == "CLASS":
		match ev.keycode:
			KEY_ESCAPE:
				if pending_mode != "JOIN": screen = "MODE"
				elif net.active and not net.offers.is_empty(): screen = "HEROES"
				else: net.stop_session(); screen = "JOIN"
			KEY_1: _start_with_class(CLASS_LIST[0])
			KEY_2: _start_with_class(CLASS_LIST[1])
			KEY_3: _start_with_class(CLASS_LIST[2])
			KEY_4: _start_with_class(CLASS_LIST[3])
			KEY_5: _start_with_class(CLASS_LIST[4])
			KEY_6: _start_with_class(CLASS_LIST[5])
			KEY_7: _start_with_class(CLASS_LIST[6])
			KEY_8: _start_with_class(CLASS_LIST[7])
		queue_redraw(); return

	# In-game
	if world.won and not pause_open and not inv_open and not map_open and not talent_open and not victory_hidden:
		match ev.keycode:
			KEY_T: _victory_act("talents"); return
			KEY_M: _victory_act("menu"); return
			KEY_Q: _victory_act("quit"); return
			KEY_ESCAPE, KEY_ENTER, KEY_SPACE: _victory_act("stay"); return
	if ev.keycode == KEY_T and not pause_open and not inv_open and not map_open:
		talent_open = not talent_open
		queue_redraw(); return

	if talent_open:
		if ev.keycode == KEY_ESCAPE: talent_open = false
		elif ev.keycode in [KEY_1, KEY_2, KEY_3, KEY_4]:
			net.send_talent(ev.keycode - KEY_1 + 1)
		queue_redraw(); return

	if ev.keycode == KEY_M and not pause_open and not inv_open:
		map_open = not map_open
		queue_redraw(); return

	if ev.keycode == KEY_I and not pause_open:
		inv_open = not inv_open
		inv_sel = 0
		queue_redraw(); return

	if inv_open:
		var n := 0
		if world.players.has(net.my_pid): n = world.players[net.my_pid]["inv"].size()
		match ev.keycode:
			KEY_ESCAPE: inv_open = false
			KEY_UP, KEY_W: inv_sel = posmod(inv_sel - 1, maxi(1, n))
			KEY_DOWN, KEY_S: inv_sel = posmod(inv_sel + 1, maxi(1, n))
			KEY_LEFT, KEY_A: inv_sel = posmod(inv_sel - 10, maxi(1, n))
			KEY_RIGHT, KEY_D: inv_sel = posmod(inv_sel + 10, maxi(1, n))
			KEY_ENTER, KEY_E, KEY_SPACE:
				if n > 0: net.send_equip(inv_sel)
			KEY_X:
				if _kp(KEY_SHIFT): net.send_sell_all()
				elif n > 0: net.send_inv("sell", inv_sel); inv_sel = clampi(inv_sel, 0, maxi(0, n - 2))
			KEY_J: net.send_inv("junk"); inv_sel = 0
			KEY_O: net.send_inv("sort"); inv_sel = 0
			KEY_C: _inv_do("catalog")
			_:
				if ev.keycode >= KEY_1 and ev.keycode <= KEY_9:
					net.send_equip(ev.keycode - KEY_1)
		queue_redraw(); return

	if ev.keycode == KEY_ESCAPE:
		if map_open:
			map_open = false
			queue_redraw(); return
		pause_open = not pause_open
		net.paused = pause_open and net.is_offline()
		queue_redraw(); return

	if ev.keycode == KEY_H:
		help_return = "PLAY"; screen = "HELP"; net.paused = net.is_offline()
		queue_redraw(); return

	if pause_open:
		match ev.keycode:
			KEY_C: _pause_act("catalog")
			KEY_V: _pause_act("vsync")
			KEY_G: _pause_act("gfx")
			KEY_N: _pause_act("music")
			KEY_B: _pause_act("sound")
			KEY_S: _pause_act("save")
			KEY_R: _pause_act("restart")
			KEY_M: _pause_act("menu")
			KEY_Q: _pause_act("quit")
		queue_redraw(); return

	if world.players.has(net.my_pid) and not world.players[net.my_pid]["alive"]:
		if ev.keycode == KEY_R and net.is_offline(): _retry()
		elif ev.keycode == KEY_M: _pause_act("menu")
		elif ev.keycode == KEY_Q: _pause_act("quit")
		queue_redraw(); return

	if ev.keycode == door_key and world.players.has(net.my_pid) and world.door_near(world.players[net.my_pid]).x >= 0:
		net.send_inv("door"); return
	if ev.keycode == KEY_C: cat.open("PLAY"); queue_redraw(); return
	if ev.keycode == KEY_F: net.send_inv("ult"); return
	if ev.keycode == KEY_F5: net.send_callout("Follow me!"); return
	if ev.keycode == KEY_F6: net.send_callout("Need Heal!"); return
	if ev.keycode == KEY_F7: net.send_callout("Boss here!"); return

	if not world.is_safe and ev.keycode in [KEY_1, KEY_2, KEY_3, KEY_4, KEY_5]:
		net.send_inv("spell", ev.keycode - KEY_1); return
	if world.is_safe:
		match ev.keycode:
			KEY_1: net.send_buy(1)
			KEY_2: net.send_buy(2)
			KEY_3: net.send_buy(3)
			KEY_4: net.send_buy(4)
			KEY_5: net.send_buy(5)
			KEY_6: net.send_buy(6)
	queue_redraw()

const MENU_N := 8
const OPT_N := 6
func _exec_menu(idx: int) -> void:
	if idx <= 1 and upd.blocks_play(): return # no runs while an update is pending
	menu_idx = idx
	match idx:
		0: pending_mode = "SOLO"; screen = "SLOTS"
		1: screen = "MULTI"
		2: et.open(); screen = "ETERNAL"
		3: cat.open("MENU")
		4: rank_cache = Ranking.load_top(); screen = "RANK"
		5: opt_idx = 0; screen = "OPTIONS"
		6: help_return = "MENU"; screen = "HELP"
		7: get_tree().quit()

func _end_name_edit() -> void:
	name_edit = false
	hero_name = Net.clean_name(hero_name, "")
	net.my_name = hero_name
	_save_settings()

func _multi(kind: String) -> void:
	if name_edit: _end_name_edit()
	pending_mode = kind
	if kind == "HOST":
		mp_error = ""; _read_mp_metas(); screen = "MPSLOTS"; return
	screen = "JOIN"; join_error = ""
	if FileAccess.file_exists("user://last_ip.txt"):
		join_ip = FileAccess.get_file_as_string("user://last_ip.txt").strip_edges()

func _pick_mode(m: String) -> void:
	run_mode = m; screen = "CLASS"

func _read_mp_metas() -> void:
	mp_metas = []
	for s in range(1, SaveMgr.MAX_SLOTS + 1): mp_metas.append(SaveMgr.get_mp_meta(s))

# A saved multiplayer game opens at once with its friends' heroes; an empty or cleared one asks for the mode
func _pick_mp_slot(slot: int) -> void:
	mp_pick = slot; mp_error = ""
	var meta: Dictionary = mp_metas[slot - 1] if slot <= mp_metas.size() else {}
	if meta.is_empty() or meta.get("won", false):
		screen = "MODE"; return
	net.my_ranks = et.ranks.duplicate()
	var err := net.host_saved(slot)
	if err != OK:
		mp_error = _host_error(err); return
	if world.players.has(net.my_pid): selected_class = str(world.players[net.my_pid]["cls"])
	_enter_play("Host :%d | Slot %d | AI :7778" % [Net.DEFAULT_PORT, slot])

func _host_error(err: Error) -> String:
	if err == ERR_FILE_NOT_FOUND: return "That save could not be read."
	return "Could not open UDP port %d. Another game may be hosting on this PC already." % Net.DEFAULT_PORT

func _enter_play(msg: String) -> void:
	screen = "PLAY"; pause_open = false; inv_open = false; map_open = false; talent_open = false
	_last_hp = -1; _last_lv = -1; shake_t = 0.0; victory_hidden = false
	status_msg = msg

# The host told which heroes of ours it keeps: none means a new hero, else the list to pick from
func _on_heroes_offered() -> void:
	pause_open = false; inv_open = false; map_open = false; talent_open = false
	pending_mode = "JOIN"
	screen = "CLASS" if net.offers.is_empty() else "HEROES"
	queue_redraw()

func _continue_hero(i: int) -> void:
	var o: Dictionary = net.offers[i]
	net.pick(str(o["hid"]))
	selected_class = str(o["cls"])
	_enter_play("Client -> %s (%s LV %d)" % [join_ip, o["cls"], int(o["lv"])])

func _option(i: int) -> void:
	match i:
		0: vsync_on = not vsync_on; _apply_vsync(); _save_settings()
		1: _cycle_gfx()
		2:
			door_key = DOOR_KEYS[(DOOR_KEYS.find(door_key) + 1) % DOOR_KEYS.size()]
			_save_settings()
		3: _set_volume("music")
		4: _set_volume("sound")
		5: screen = "MENU"

func _close_catalog() -> void:
	screen = help_return
	if screen == "PLAY": net.paused = pause_open and net.is_offline()

func _set_volume(which: String, dir := 0) -> void:
	audio.change(which, dir); _save_settings()

func _vol_name(v: int) -> String:
	return "%d%%" % v if v > 0 else "OFF"

func _pick_slot(slot: int) -> void:
	selected_slot = slot
	var meta := SaveMgr.get_slot_meta(slot)
	if not meta.is_empty() and not meta.get("won", false): # a cleared run starts a new one in its slot
		net.my_ranks = et.ranks.duplicate()
		if net.load_solo(slot):
			if world.players.has(net.my_pid): selected_class = str(world.players[net.my_pid]["cls"]) # retry keeps the class
			screen = "PLAY"; pause_open = false; inv_open = false; map_open = false; talent_open = false; _last_hp = -1; _last_lv = -1; shake_t = 0.0
			status_msg = "Loaded Slot %d" % slot
			victory_hidden = false
			return
	screen = "MODE"

func _start_with_class(cls: String) -> void:
	selected_class = cls
	inv_open = false; map_open = false; talent_open = false; _last_hp = -1; _last_lv = -1; shake_t = 0.0
	victory_hidden = false
	net.my_ranks = et.ranks.duplicate() # the host adds our Eternal Talents to the hero
	if pending_mode == "JOIN": # already connected: the host makes the new hero
		if not net.active: screen = "JOIN"; return
		net.pick_new(cls)
		_enter_play("Client -> %s (%s)" % [join_ip, cls])
		return
	if pending_mode == "HOST":
		var err := net.host(Net.DEFAULT_PORT, randi() % 99999, cls, run_mode, mp_pick)
		if err == OK:
			screen = "PLAY"; pause_open = false; status_msg = "Host :%d | Slot %d | AI :7778" % [Net.DEFAULT_PORT, mp_pick]
		else:
			mp_error = _host_error(err); _read_mp_metas(); screen = "MPSLOTS"
	else:
		net.start_solo(randi() % 99999, cls, selected_slot, run_mode)
		screen = "PLAY"; pause_open = false; status_msg = "Slot %d (%s)" % [selected_slot, cls]

# A shaky link shows up here instead of ending the game: the guest waits or reconnects, the host sees who is quiet
func _draw_net_note(vs: Vector2) -> void:
	var r := Rect2(vs.x * 0.5 - 200, 96, 400, 64)
	if net.reconnecting:
		_box(r, Color(0.10, 0.04, 0.05, 0.92), UI_RED, 8, 2)
		_t(Vector2(r.position.x, r.position.y + 24), "LOST THE HOST, RECONNECTING  (try %d)" % net.rejoin_tries, 15, UI_RED, r.size.x, 1)
		_t(Vector2(r.position.x, r.position.y + 46), "Your hero waits on the host. Gives up in %d s, ESC to leave" % ceili(net.rejoin_left), 12, UI_DIM, r.size.x, 1)
	elif not net.is_host and not world.players.has(net.my_pid):
		var rj := Rect2(vs.x * 0.5 - 150, 96, 300, 34)
		_box(rj, Color(0.04, 0.08, 0.06, 0.92), UI_GREEN, 8, 2)
		_t(Vector2(rj.position.x, rj.position.y + 22), "Joining the party" + ".".repeat(1 + int(Time.get_ticks_msec() / 400) % 3), 14, UI_GREEN, rj.size.x, 1)
		queue_redraw()
	elif not net.is_host and net.quiet_s() > 1.5:
		_box(r, Color(0.10, 0.08, 0.03, 0.92), UI_GOLD, 8, 2)
		_t(Vector2(r.position.x, r.position.y + 24), "WAITING FOR THE HOST  %d s" % int(net.quiet_s()), 15, UI_GOLD, r.size.x, 1)
		_t(Vector2(r.position.x, r.position.y + 46), "The connection went quiet. Hold on, it comes back by itself", 12, UI_DIM, r.size.x, 1)
	elif net.is_host:
		var lag := net.lagging()
		if lag.is_empty(): return
		var names := PackedStringArray()
		for l in lag: names.append("%s %d s" % [l[0], int(l[1])])
		var rr := Rect2(vs.x * 0.5 - 200, 96, 400, 26)
		_box(rr, Color(0.10, 0.08, 0.03, 0.88), UI_GOLD, 8)
		_t(Vector2(rr.position.x, rr.position.y + 18), "Waiting for the connection of " + ", ".join(names), 12, UI_GOLD, rr.size.x, 1)

func _cam_offset() -> Vector2:
	var vs := get_viewport_rect().size / zoom
	var jitter := Vector2(randf_range(-5.0, 5.0), randf_range(-5.0, 5.0)) if shake_t > 0.0 else Vector2.ZERO
	if world.players.has(net.my_pid):
		var p: Dictionary = world.players[net.my_pid]
		return vs * 0.5 - Vector2(p["x"] * TILE, p["y"] * TILE) + jitter
	return Vector2(40, 44) + jitter

func _draw() -> void:
	_draw_frame()
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
	if screen == "PLAY" and net.active and not net.is_offline(): _draw_net_note(get_viewport_rect().size)
	if not (screen == "PLAY" and world.won and not victory_hidden): # the victory card already shows the prize
		et.draw_toast(get_viewport_rect().size) # a Soul Ember shows up on any screen

func _draw_frame() -> void:
	_update_cursor()
	var vs := get_viewport_rect().size
	var font := ThemeDB.fallback_font
	_btns.clear()
	_ground.visible = false

	if screen == "MENU":
		if upd.blocks_play(): _draw_update(vs)
		else: _draw_menu(vs, font)
		if not _boot_ok:
			_boot_ok = true
			var b := get_node_or_null("/root/Boot")
			if b: b.started_ok()
		return
	if screen == "SLOTS": _draw_slots(vs, font); return
	if screen == "MULTI": _draw_multi(vs); return
	if screen == "MODE": _draw_mode(vs); return
	if screen == "OPTIONS": _draw_options(vs); return
	if screen == "ETERNAL": et.draw(vs); return
	if screen == "CLASS": _draw_class_select(vs, font); return
	if screen == "HELP": _draw_help(vs, font); return
	if screen == "RANK": _draw_rank(vs, font); return
	if screen == "CATALOG": cat.draw(vs); return
	if screen == "JOIN": _draw_join(vs, font); return
	if screen == "MPSLOTS": _draw_mp_slots(vs); return
	if screen == "HEROES": _draw_heroes(vs); return

	var off := _cam_offset()
	var px_me := 0.0; var py_me := 0.0; var vis_rad := 5.0
	if world.players.has(net.my_pid):
		px_me = float(world.players[net.my_pid]["x"]); py_me = float(world.players[net.my_pid]["y"])
		vis_rad = float(world.players[net.my_pid]["vis"])

	# The ground is its own layer, redrawn only when the fog, a tile or the view really changes
	var screen_size := vs
	vs /= zoom
	draw_set_transform(Vector2.ZERO, 0.0, Vector2(zoom, zoom)) # the world, the screens on top of it are drawn at full size
	_ground.position = off * zoom; _ground.scale = Vector2(zoom, zoom); _ground.visible = true
	var gkey := [world.vis_rev, world.map_rev, world.map_seed, world.floor_num, world.stairs_unlocked(), int(floor(px_me)), int(floor(py_me)), int(vis_rad), vs, gfx_high()]
	if gkey != _ground_key:
		_ground_key = gkey
		_ground.queue_redraw()
	if gfx_high():
		for an in _ground_anim:
			if an.size() > 4: _glow(off + an[0], an[1] + sin(world.time_s * an[2] + an[0].x) * 4.0, an[3])
			else: _circ(off + an[0], an[1] + sin(world.time_s * an[2] + an[0].x) * 1.6, an[3])

	# Boss ground attacks: the circle fills up and hits when it is full
	for z in world.zones:
		if not world.is_tile_explored(int(z["x"]), int(z["y"])): continue
		var zc := off + Vector2(z["x"], z["y"]) * TILE
		var zr := float(z["rad"]) * TILE
		var zf := clampf(1.0 - float(z["t"]) / maxf(0.01, float(z["max"])), 0.0, 1.0)
		if z.get("soak", false):
			_circ(zc, zr, Color(1.0, 0.82, 0.3, 0.22))
			draw_arc(zc, zr, 0.0, TAU, 28, UI_GOLD, 3.0)
			draw_arc(zc, zr * (1.0 - zf), 0.0, TAU, 24, Color(1, 1, 1, 0.8), 2.0)
			_to(zc + Vector2(-70, -zr - 6.0), "SHARE THE BURDEN", 17, UI_GOLD, 140, 1)
			continue
		var zcol := Color(0.4, 0.8, 1.0) if z.get("slow", false) else Color(1.0, 0.25, 0.15)
		_circ(zc, zr, Color(zcol, 0.16))
		_circ(zc, zr * zf, Color(zcol, 0.32))
		draw_arc(zc, zr, 0.0, TAU, 28, Color(zcol, 0.95), 2.0)

	# Trial Altar: violet stone with a charging ring, red while its waves are on
	for po in world.portals:
		if not world.is_tile_explored(int(po[0]), int(po[1])): continue
		var pp := off + Vector2(po[0], po[1]) * TILE
		if pp.x < -40.0 or pp.y < -40.0 or pp.x > vs.x + 40.0 or pp.y > vs.y + 40.0: continue
		var pcol2: Color = [Color(0.3, 0.8, 1.0), Color(1.0, 0.6, 0.2), Color(0.85, 0.4, 1.0)][int(po[2]) % 3]
		_glow(pp, 30.0, Color(pcol2, 0.45))
		_sprite("portal", pp, 36.0, false, pcol2.lightened(0.35))
		for k in 2: draw_arc(pp, 10.0 + k * 5.0, world.time_s * (3.0 - k) + k, world.time_s * (3.0 - k) + k + 3.0, 10, pcol2, 2.0)
	for ru in world.runes:
		if not world.is_tile_explored(int(ru["x"]), int(ru["y"])): continue
		var rc := off + Vector2(ru["x"], ru["y"]) * TILE
		if rc.x < -60.0 or rc.y < -60.0 or rc.x > vs.x + 60.0 or rc.y > vs.y + 60.0: continue
		var rst := int(ru["st"])
		var rcol: Color = [Color(0.45, 0.62, 0.85), Color(1.0, 0.3, 0.3), Color(0.35, 1.0, 0.85)][rst]
		_glow(rc, 26.0, Color(rcol, 0.35 if rst == 0 else 0.6))
		_sprite("rune", rc - Vector2(0, 6), 40.0, false, rcol.lightened(0.4))
		draw_arc(rc + Vector2(0, 10), 15.0, 0.0, TAU, 16, Color(rcol, 0.7), 2.0)
		if rst == 0:
			if float(ru["chg"]) > 0.0: draw_arc(rc, 21.0, -PI * 0.5, -PI * 0.5 + TAU * float(ru["chg"]) / World.RUNE_CHARGE, 20, UI_GOLD, 3.0)
			elif world.is_tile_visible(int(ru["x"]), int(ru["y"])): _to(rc + Vector2(-80, -24), "Stand here to wake", 15, rcol, 160, 1)
	if not world.trial.is_empty() and world.is_tile_explored(int(world.trial["x"]), int(world.trial["y"])):
		var ac := off + Vector2(world.trial["x"], world.trial["y"]) * TILE
		var acol := Color(1.0, 0.3, 0.3) if world.trial_active() else Color(0.78, 0.5, 1.0)
		var ap := sin(world.time_s * 4.0) * 2.0
		_glow(ac, 30.0 + ap, Color(acol, 0.5))
		_sprite("trial", ac - Vector2(0, 5), 40.0, false, acol.lightened(0.5))
		if not world.trial_active() and world.is_tile_visible(int(world.trial["x"]), int(world.trial["y"])):
			var chg := float(world.trial["chg"]) / World.TRIAL_CHARGE
			if chg > 0.0:
				draw_arc(ac, 22.0, -PI * 0.5, -PI * 0.5 + TAU * chg, 24, Color(1.0, 0.9, 0.4), 4.0)
			draw_string_outline(font, ac + Vector2(-140, -26), "TRIAL OF %d WAVES, stand here" % world.trial_waves(), HORIZONTAL_ALIGNMENT_CENTER, 280, 16, 4, Color.BLACK)
			draw_string(font, ac + Vector2(-140, -26), "TRIAL OF %d WAVES, stand here" % world.trial_waves(), HORIZONTAL_ALIGNMENT_CENTER, 280, 16, Color(0.9, 0.75, 1.0))

	# Blood and slime left by the dead
	for d in decals:
		if world.is_tile_visible(int(d[0]), int(d[1])): _sprite(d[2], off + Vector2(d[0], d[1]) * TILE, 34.0, false, Color(1, 1, 1, 0.8))

	# Items (visible only)
	for it in world.items:
		if not world.is_tile_visible(int(it["x"]), int(it["y"])): continue
		var c := off + Vector2(it["x"] * TILE, it["y"] * TILE)
		if it["k"] == "C":
			var glow := 12.0 + sin(world.time_s * 5.0) * 2.0
			var mim: bool = it.get("mim", false)
			if not mim: _circ(c, glow, Color(1.0, 0.85, 0.2, 0.18))
			elif fmod(world.time_s + it["x"], 4.0) < 0.25: c.x += 2.0 # a nervous little twitch
			draw_texture_rect_region(Catalog.ICONS, Rect2(c - Vector2(15, 18), Vector2(32, 32)), Rect2(69, Items.MISC_ROW * 34 + 1, 32, 32))
		else:
			if it["k"] == "B":
				var pulse := 16.0 + sin(world.time_s * 3.0) * 3.0
				_glow(c, pulse * 1.6, Color(0.85, 0.65, 1.0, 0.5))
				_sprite("bless", c - Vector2(0, 4), 34.0)
				continue
			draw_texture_rect_region(Catalog.ICONS, Rect2(c - Vector2(14, 14), Vector2(28, 28)), Rect2(1 if it["k"] == "!" else 35, Items.MISC_ROW * 34 + 1, 32, 32))

	# Projectiles & Slashes
	for pr in world.projectiles:
		if not world.is_tile_visible(int(pr["x"]), int(pr["y"])): continue
		var pc := off + Vector2(pr["x"] * TILE, pr["y"] * TILE)
		var dir8 := posmod(int(round((atan2(float(pr["vy"]), float(pr["vx"])) + PI * 0.5) / (PI * 0.25))), 8)
		var pcol := str(pr.get("col", "")); var pwt := str(pr.get("wt", ""))
		var anim := int(world.time_s * 12.0 + float(pr.get("n", 0)))
		var pname := "flame%d" % (anim % 3)
		if pwt in ["Bow", "Longbow"]: pname = "arrow%d" % dir8
		elif pwt in ["Crossbow", "Dagger", "Spear"]: pname = "bolt%d" % dir8
		elif pcol == "holy" or pwt == "Hammer": pname = "spirit%d" % (anim % 3)
		elif pcol == "ice": pname = "ice%d" % dir8
		elif pcol in ["heal", "spirit"]: pname = "spirit%d" % (anim % 3)
		elif pcol == "arc": pname = "arc%d" % (anim % 6)
		if gfx_high() and not pname.begins_with("arrow") and not pname.begins_with("bolt"):
			_glow(pc, 16.0, Color(0.5, 1.0, 0.6, 0.35) if pcol in ["heal", "spirit"] else (Color(0.8, 0.4, 1.0, 0.35) if pcol == "arc" else Color(1.0, 0.5, 0.2, 0.35)))
		_sprite(pname, pc, 30.0 if pr.get("crit", false) else 26.0)
	for sl in world.slashes:
		var scol := Color(1.0, 0.78, 0.25, clampf(sl["t"] * 5.0, 0.1, 0.75)) if sl.get("crit", false) else Color(1.0, 0.95, 0.75, clampf(sl["t"] * 5.0, 0.1, 0.6))
		if sl.get("ice", false): scol = Color(0.55, 0.85, 1.0, clampf(sl["t"] * 4.0, 0.1, 0.6))
		elif sl.get("heal", false): scol = Color(0.45, 1.0, 0.6, clampf(sl["t"] * 4.0, 0.1, 0.5))
		elif sl.get("fire", false): scol = Color(1.0, 0.45, 0.12, clampf(sl["t"] * 3.0, 0.1, 0.7))
		var srad := float(sl.get("rad", 0.6)) * TILE * 0.55
		var sc := off + Vector2(sl["x"] * TILE, sl["y"] * TILE)
		if sl.has("ox"): # a weapon: a blade of light sweeps from the hero to where it was aimed
			var so := Vector2(sl["ox"], sl["oy"]); var sv := Vector2(sl["x"], sl["y"]) - so
			var sp2: Dictionary = world.players.get(str(sl.get("pid", "")), {})
			if not sp2.is_empty(): so = Vector2(sp2["x"], sp2["y"]) # it stays with a hero who keeps walking
			_draw_swing(off + so * TILE, off + (so + sv) * TILE, sl)
			continue
		if sl.has("bx"): # lightning and drained souls: a jagged line from where it came
			var a := off + Vector2(float(sl["bx"]), float(sl["by"])) * TILE
			var pts := PackedVector2Array([a])
			var nrm := (sc - a).orthogonal().normalized()
			for k in range(1, 6): pts.append(a.lerp(sc, k / 6.0) + nrm * randf_range(-7.0, 7.0))
			pts.append(sc)
			var lc := Color(0.75, 0.6, 1.0, clampf(sl["t"] * 4.0, 0.2, 1.0))
			draw_polyline(pts, Color(lc, lc.a * 0.4), 6.0); draw_polyline(pts, lc, 2.0)
		if sl.get("ice", false) or sl.get("heal", false) or float(sl.get("rad", 0.0)) >= 2.0:
			draw_arc(sc, srad * 1.3, 0.0, TAU, 32, Color(scol, minf(1.0, scol.a * 1.6)), 3.0)
		_circ(sc, srad * (1.3 if sl.get("crit", false) else 1.0), scol)
		if sl.get("fire", false): # meteor, explosions, demon fire: flames across the blast
			for k in 6:
				var fa := float(k) * TAU / 6.0 + float(sl["x"]) * 3.0
				_sprite("flame%d" % ((k + int(world.time_s * 10.0)) % 3), sc + Vector2(cos(fa), sin(fa)) * srad * 0.7, 26.0, false, Color(1, 1, 1, clampf(sl["t"] * 3.0, 0.0, 1.0)))

	# Enemies (visible only + charge telegraph!)
	var dark_now := (world.dark or world.mutator == "Darkness") and not world.is_safe
	var me_at := Vector2(w_center()); var me_rad := 8.0; var dark_fires: Array = []
	if dark_now:
		dark_fires = _dark_fires()
		if world.players.has(net.my_pid): me_rad = float(world.sight(world.players[net.my_pid]))
	for e in world.enemies:
		if not world.is_tile_visible(int(e["x"]), int(e["y"])): continue
		var c := off + Vector2(e["x"] * TILE, e["y"] * TILE)
		var is_b: bool = (e["k"] == "B")
		var sz := (72.0 if int(e.get("bk", 0)) == World.ARCHDEMON else 46.0) if is_b else (30.0 if e["k"] in ["O", "T", "X", "D", "N", "Y"] else (22.0 if e.get("minion", false) and e["k"] == "S" else 26.0))
		if Deep.DEFS.has(e["k"]): sz = float(Deep.DEFS[e["k"]]["px"]) * (0.75 if e.get("minion", false) else 1.0)
		elif int(e.get("bk", 0)) >= Deep.FIRST_ELDER: sz = 64.0
		var rk := int(e.get("rk", 0))
		if rk > 0: sz *= 1.0 + 0.08 * rk
		# Simple animation: idle bob, hit squash, chase wobble (all math, no textures)
		var ph := float(e["id"]) * 1.7
		var bob := sin(world.time_s * (7.0 if e.get("state", "") == "CHASE" else 3.0) + ph) * (2.0 if e.get("state", "") == "CHASE" else 1.0)
		if float(e.get("flash", 0.0)) > 0.0: sz *= 1.15
		c.y += bob
		if float(e.get("tele_t", 0.0)) > 0.0:
			draw_line(c, c + Vector2(e["chg_dx"], e["chg_dy"]) * 70.0, Color(1.0, 0.2, 0.2, 0.85), 3.0)
		if e["k"] == "Q":
			_glow(c, 26.0 + sin(world.time_s * 8.0) * 3.0, Color(1.0, 0.85, 0.2, 0.6))
		var ecol := Color.WHITE if float(e.get("flash", 0.0)) > 0.0 else (
			Color(0.95, 0.78, 0.15) if e["k"] == "Q" else (Color(1.0, 0.5, 0.1) if e["k"] == "E" else (Color(0.3, 0.85, 0.75, 0.85) if e["k"] == "J" else (Color(0.62, 0.66, 0.75) if e["k"] == "N" else (Color(1.0, 0.2, 0.2) if is_b and e.get("enr", false) else (
			Color(0.75, 0.15, 0.45) if is_b else (
			Color(0.45, 0.75, 0.95, 0.72) if e["k"] in ["R", "X"] else (
			Color(0.55, 0.58, 0.62) if e["k"] == "T" else (
			Color(0.72, 0.12, 0.22) if e["k"] in ["V", "D"] else (
			Color(0.65, 0.25, 0.85) if e["k"] in ["W", "H", "L", "Z"] else (
			Color(0.9, 0.55, 0.2) if e["k"] == "A" else Color(0.85, 0.28, 0.3))))))))))))
		_shadow(c + Vector2(0, sz * 0.42), sz * 0.42)
		if int(e["id"]) == _target: # the one under the cursor
			draw_set_transform((c + Vector2(0, sz * 0.42)) * zoom, 0.0, Vector2(1.0, 0.45) * zoom)
			draw_arc(Vector2.ZERO, sz * 0.62, 0.0, TAU, 28, Color(1.0, 0.3, 0.2, 0.9), 3.0)
			draw_set_transform(Vector2.ZERO, 0.0, Vector2(zoom, zoom))
			if not is_b: _to(c + Vector2(-90, -sz * 0.5 - 14), str(e["name"]), 13, Color(1.0, 0.82, 0.72), 180, 1)
		_seen_enemies[int(e["id"])] = [float(e["x"]), float(e["y"]), ecol, str(e["k"])]
		var mod := Color.WHITE
		if float(e.get("flash", 0.0)) > 0.0: mod = Color(3, 3, 3)
		if float(e.get("fuse", 0.0)) > 0.0 and int(world.time_s * 12.0) % 2 == 0:
			mod = Color(3, 2, 2)
			draw_arc(c, 1.8 * TILE, 0.0, TAU, 28, Color(1.0, 0.3, 0.1, 0.7), 2.0)
		if int(e.get("bk", -1)) == World.ARCHDEMON: _glow(c, sz * (1.15 + sin(world.time_s * 4.0) * 0.08), Color(1.0, 0.4, 0.05, 0.6))
		if rk > 0: _glow(c, sz * 1.05, Deep.RANK_COL[rk - 1])
		if str(e.get("affix", "")) != "": _glow(c, sz * 0.95, Color(1.0, 0.8, 0.2, 0.55))
		var eyes := false
		if dark_now:
			var lv := _dark_near(Vector2(e["x"], e["y"]), me_at, me_rad, dark_fires)
			if lv < 0.55: # a shape in the dark, only its eyes shine
				var sh := 0.15 + lv * 1.5
				mod = Color(mod.r * sh, mod.g * sh, mod.b * sh, mod.a)
				eyes = true
		var stun := float(e.get("stun_t", 0.0)) > 0.0
		if stun and e.get("ice", false): mod = Color(0.55, 0.85, 1.5)
		elif float(e.get("psn_t", 0.0)) > 0.0: mod = mod * Color(0.7, 1.25, 0.6)
		var spx := sz * 1.6
		var eflip := world.players.has(net.my_pid) and float(world.players[net.my_pid]["x"]) > float(e["x"])
		if e["k"] in ["S", "J"]:
			var sq := 1.0 + sin(world.time_s * 6.0 + ph) * 0.08
			draw_set_transform(c * zoom, 0.0, Vector2(1.0 / sq, sq) * zoom)
			_sprite(_monster_sprite(e), Vector2.ZERO, spx, eflip, mod)
			draw_set_transform(Vector2.ZERO, 0.0, Vector2(zoom, zoom))
		else:
			# it sways as it walks and leans into a charge or a blow
			var busy: bool = e.get("state", "") == "CHASE" and not stun
			var tilt := sin(world.time_s * 9.0 + ph) * 0.07 if busy else 0.0
			if float(e.get("chg_t", 0.0)) > 0.0 or float(e.get("tele_t", 0.0)) > 0.0: tilt = 0.22 if eflip else -0.22
			var br := 1.0 + sin(world.time_s * (9.0 if busy else 2.6) + ph * 2.0) * (0.04 if busy else 0.025)
			draw_set_transform(c * zoom, tilt, Vector2(2.0 - br, br) * zoom)
			_sprite(_monster_sprite(e), Vector2.ZERO, spx, eflip, mod)
			draw_set_transform(Vector2.ZERO, 0.0, Vector2(zoom, zoom))
		if eyes:
			var eye := c + Vector2(0, -sz * 0.2)
			for ex in [-3.5, 3.5]:
				_circ(eye + Vector2(ex, 0), 3.0, Color(1.0, 0.1, 0.05, 0.25)); _circ(eye + Vector2(ex, 0), 1.6, Color(1.0, 0.35, 0.2, 1.0))
		if e["k"] == "N":
			var fdir := Vector2(float(e.get("face_x", 1.0)), float(e.get("face_y", 0.0)))
			var sc := c + fdir * sz * 0.6
			var sp := Vector2(-fdir.y, fdir.x) * sz * 0.5
			draw_line(sc - sp, sc + sp, Color(0, 0, 0, 0.6), 5.0)
			draw_line(sc - sp, sc + sp, Color(0.85, 0.75, 0.3, 0.8), 2.5)
		if is_b:
			var bpulse := sz * 0.9 + sin(world.time_s * 5.0) * 3.0
			draw_arc(c, bpulse, 0.0, TAU, 24, Color(0.95, 0.25, 0.65, 0.55), 2.0)
		if stun and not e.get("ice", false): # little stars over a dazed head
			for k in 3:
				var sa := world.time_s * 5.0 + k * TAU / 3.0
				_circ(c + Vector2(cos(sa) * 10.0, -sz * 0.75 + sin(sa) * 3.0), 2.5, Color(1.0, 0.95, 0.4))
		if float(e.get("burn_t", 0.0)) > 0.0:
			_sprite("flame%d" % (int(world.time_s * 10.0 + ph) % 3), c + Vector2(sz * 0.3, -sz * 0.3), 18.0, false, Color(1, 1, 1, 0.85))
		_draw_hp(c - Vector2(sz * 0.5, sz * 0.5 + 9), sz, float(e["hp"]) / maxf(1.0, float(e["max_hp"])))



	# Crush: a beam to the victim, red for the soft ones and blue when a tank holds it
	for e in world.enemies:
		if e["k"] != "B" or float(e.get("cr_t", 0.0)) <= 0.0 or not world.players.has(str(e.get("cr_id", ""))): continue
		var cv: Dictionary = world.players[str(e["cr_id"])]
		var cb := off + Vector2(cv["x"], cv["y"]) * TILE
		var held := world.is_tank(cv)
		var ccol := Color(0.4, 0.75, 1.0) if held else Color(1.0, 0.25, 0.2)
		draw_line(off + Vector2(e["x"], e["y"]) * TILE, cb, Color(ccol, 0.55), 9.0 - 2.5 * float(e["cr_t"]))
		draw_arc(cb, 18.0 + 26.0 * float(e["cr_t"]) / World.CRUSH_T, 0.0, TAU, 24, ccol, 3.0)
		_to(cb + Vector2(-70, -46), "TANK HOLDS" if held else "CRUSH!", 18, ccol, 140, 1)

	# Spirit Totems (Shaman): pole + pulsing ring showing heal range
	for t in world.totems:
		var tc := off + Vector2(t["x"] * TILE, t["y"] * TILE)
		var fade := clampf(float(t["t"]) / 1.5, 0.3, 1.0)
		if t.get("kind", "") == "skel":
			# Summoner skeleton: a green eyed ally that hops while moving and lunges on a hit
			var hop := absf(sin(world.time_s * 9.0 + float(t["x"]) * 2.0 + float(t["y"]) * 2.0)) * 2.0 + (4.0 if float(t.get("hit_t", 0.0)) > 0.0 else 0.0)
			var mk := str(t.get("mk", "skel"))
			var msz: float = {"golem": 50.0, "demon": 54.0, "wolf": 34.0}.get(mk, 36.0)
			var mspr: String = {"archer": "A0", "golem": "m_golem", "demon": "m_demon", "wolf": "m_wolf"}.get(mk, "skel")
			if mk == "demon": _glow(tc, 34.0 + sin(world.time_s * 5.0) * 4.0, Color(1.0, 0.4, 0.1, 0.35 * fade))
			_shadow(tc + Vector2(0, msz * 0.3), msz * 0.25)
			_sprite(mspr, tc - Vector2(0, 3.0 + hop), msz, false, Color(0.85, 1.0, 0.88, fade) if mk in ["skel", "archer", "golem"] else Color(1, 1, 1, fade))
			_rect(Rect2(tc + Vector2(-9, msz * 0.42), Vector2(18.0 * clampf(float(t["t"]) / float(t.get("life", World.SKEL_LIFE)), 0.0, 1.0), 2)), Color(0.35, 1.0, 0.55))
			continue
		match str(t.get("kind", "")):
			"holy":
				var hr := 2.4 * TILE
				_glow(tc, hr * 1.1, Color(1.0, 0.85, 0.4, 0.35 * fade))
				draw_arc(tc, hr, 0.0, TAU, 40, Color(1.0, 0.88, 0.45, 0.7 * fade), 2.5)
				draw_arc(tc, hr * 0.6, world.time_s, world.time_s + TAU * 0.8, 30, Color(1.0, 0.95, 0.7, 0.5 * fade), 1.5)
				continue
			"trap":
				if t["pid"] == net.my_pid or world.is_tile_visible(int(t["x"]), int(t["y"])):
					_sprite("spikes", tc, 26.0, false, Color(0.9, 0.95, 0.7, 0.85))
					draw_arc(tc, 0.8 * TILE, 0.0, TAU, 20, Color(0.6, 0.9, 0.4, 0.4), 1.5)
				continue
			"storm":
				for k in 3:
					var ba := world.time_s * 14.0 + k * TAU / 3.0
					_sprite("Sword_1", tc + Vector2(cos(ba), sin(ba)) * 1.4 * TILE, 30.0, false, Color(1, 1, 1, 0.85))
				draw_arc(tc, 1.8 * TILE, 0.0, TAU, 28, Color(1.0, 0.9, 0.7, 0.35), 2.0)
				continue
			"frost":
				_circ(tc, 3.2 * TILE, Color(0.55, 0.8, 1.0, 0.14 * fade))
				draw_arc(tc, 3.2 * TILE, 0.0, TAU, 40, Color(0.7, 0.9, 1.0, 0.55 * fade), 2.0)
				for k in 5:
					var fa := world.time_s * 1.5 + k * 1.3
					_sprite("ice%d" % (k % 8), tc + Vector2(cos(fa * 1.7), sin(fa)) * 2.2 * TILE, 22.0, false, Color(1, 1, 1, 0.6 * fade))
				continue
			"stormt":
				_shadow(tc + Vector2(0, 12), 10.0)
				_glow(tc - Vector2(0, 8), 26.0 + sin(world.time_s * 9.0) * 4.0, Color(0.6, 0.5, 1.0, 0.45 * fade))
				_sprite("totem", tc - Vector2(0, 4), 42.0, false, Color(0.8, 0.8, 1.0, fade))
				draw_arc(tc, 6.0 * TILE, 0.0, TAU, 48, Color(0.6, 0.5, 1.0, 0.15 * fade), 1.5)
				continue
			"rain":
				draw_arc(tc, 1.9 * TILE, 0.0, TAU, 32, Color(1.0, 0.8, 0.4, 0.5 * fade), 2.0)
				_circ(tc, 1.9 * TILE, Color(0.9, 0.6, 0.3, 0.10))
				continue
		draw_arc(tc, 2.0 * TILE, 0.0, TAU, 32, Color(0.4, 1.0, 0.7, 0.18 * fade), 2.0)
		_shadow(tc + Vector2(0, 12), 10.0)
		_glow(tc - Vector2(0, 6), 22.0 + sin(world.time_s * 6.0) * 3.0, Color(0.4, 1.0, 0.75, 0.4 * fade))
		_sprite("totem", tc - Vector2(0, 4), 38.0, false, Color(1, 1, 1, fade))

	# Players
	for pid in world.players.keys():
		var p: Dictionary = world.players[pid]
		if not p["alive"]:
			# Downed hero: grey marker + revive ring so allies know where to stand
			var dc := off + Vector2(p["x"] * TILE, p["y"] * TILE)
			_sprite("grave", dc - Vector2(0, 6), 36.0)
			var rv := clampf(float(p.get("rev_t", 0.0)) / 2.5, 0.0, 1.0)
			draw_arc(dc, 1.3 * TILE, 0.0, TAU, 28, Color(0.4, 0.95, 0.55, 0.35), 1.5)
			if rv > 0.0: draw_arc(dc, 16.0, -PI * 0.5, -PI * 0.5 + TAU * rv, 24, Color(0.4, 0.95, 0.55), 3.0)
			continue
		var c := off + Vector2(p["x"] * TILE, p["y"] * TILE)
		var is_me: bool = (str(pid) == net.my_pid)
		var mod := Color(3, 3, 3) if float(p.get("flash", 0.0)) > 0.0 else (Color(0.7, 1.2, 1.5) if float(p.get("dash_t", 0.0)) > 0.0 else Color.WHITE)
		_shadow(c + Vector2(0, 11), 11.0)
		var moving := absf(float(p.get("ix", 0.0))) + absf(float(p.get("iy", 0.0))) > 0.1
		if moving: c.y += -absf(sin(world.time_s * 11.0)) * 3.0
		var wcd := float(World.WEAPONS[world.weapon_type(p)]["cd"])
		if float(p.get("cd", 0.0)) > wcd - 0.12: c += Vector2(p["fx"], p["fy"]) * 5.0 # attack lunge
		if world.fury_full(p): # burning with fury
			_glow(c, 34.0 + sin(world.time_s * 10.0) * 4.0, Color(1.0, 0.35, 0.05, 0.6))
			for k in 3: _sprite("flame%d" % ((k + int(world.time_s * 10.0)) % 3), c + Vector2(k * 13.0 - 13.0, 8.0 - absf(sin(world.time_s * 5.0 + k)) * 5.0), 22.0, k == 1, Color(1, 1, 1, 0.75))
		if float(p.get("rage_t", 0.0)) > 0.0: _glow(c, 30.0, Color(1.0, 0.25, 0.15, 0.5))
		if float(p.get("hide_t", 0.0)) > 0.0: mod.a = 0.3 if is_me else 0.12
		_draw_doll(str(p["cls"]), p["gear"], c - Vector2(0, 6), 42.0, float(p["fx"]) > 0.05, mod)
		if int(p.get("bone", 0)) > 0:
			for k in 6:
				var ba := world.time_s * 2.5 + k * TAU / 6.0
				_sprite("skel", c + Vector2(cos(ba), sin(ba) * 0.6) * 22.0, 14.0, false, Color(1, 1, 1, 0.8))
		if float(p.get("angel_t", 0.0)) > 0.0:
			draw_arc(c - Vector2(0, 30), 9.0, PI, TAU, 12, Color(1.0, 0.9, 0.4, 0.9), 2.5)
		if world.ev(p, "crown") > 0.0: # The Eternal, top of the Eternal Talents: a small gold crown
			var cc := c - Vector2(0, 40 + sin(world.time_s * 2.0) * 1.5)
			draw_colored_polygon(PackedVector2Array([cc + Vector2(-8, 4), cc + Vector2(-8, -3), cc + Vector2(-4, 0), cc + Vector2(0, -6), cc + Vector2(4, 0), cc + Vector2(8, -3), cc + Vector2(8, 4)]), Color(1.0, 0.8, 0.25))
			draw_polyline(PackedVector2Array([cc + Vector2(-8, 4), cc + Vector2(-8, -3), cc + Vector2(-4, 0), cc + Vector2(0, -6), cc + Vector2(4, 0), cc + Vector2(8, -3), cc + Vector2(8, 4), cc + Vector2(-8, 4)]), Color(0.45, 0.25, 0.0), 1.2)
		if float(p.get("guard_t", 0.0)) > 0.0:
			draw_arc(c, 22.0, 0.0, TAU, 20, Color(1.0, 0.85, 0.35, 0.75), 3.0)
		if float(p.get("chan_t", 0.0)) > 0.0: # channeling a strong spell: a glow that grows and a cast bar
			var cr := 1.0 - float(p["chan_t"]) / maxf(0.05, float(p.get("chan_max", 1.0)))
			_glow(c, 20.0 + 24.0 * cr, Color(0.7, 0.5, 1.0, 0.55))
			draw_arc(c, 26.0 - 8.0 * cr, world.time_s * 6.0, world.time_s * 6.0 + TAU * 0.7, 18, Color(0.8, 0.65, 1.0, 0.9), 2.5)
			_rect(Rect2(c + Vector2(-20, 22), Vector2(40, 5)), Color(0, 0, 0, 0.7))
			_rect(Rect2(c + Vector2(-20, 22), Vector2(40.0 * cr, 5)), Color(0.75, 0.55, 1.0))
		if int(p.get("venom", 0)) > 0: _circ(c + Vector2(p["fx"], p["fy"]) * 16.0, 4.0, Color(0.4, 1.0, 0.3, 0.8))
		if float(p.get("doom_t", 0.0)) > 0.0:
			draw_arc(c, 19.0, 0.0, TAU * clampf(float(p["doom_t"]) / World.DOOM_T, 0.05, 1.0), 20, UI_VIOLET, 4.0)
			_to(c + Vector2(-40, -36), "HEAL ME", 15, UI_VIOLET, 80, 1)
		if float(p.get("invuln", 0.0)) > 0.35: # a real shield, not the blink after a blow
			draw_arc(c, 16.0, 0.0, TAU, 16, Color(0.45, 0.92, 1.0, 0.8), 2.0)
		_draw_hp(c - Vector2(12, 30), 24.0, float(p["hp"]) / maxf(1.0, float(p["max_hp"])))
		var tag := "%s  %d" % [str(p["name"]).substr(0, Net.NAME_MAX), int(p["lv"])]
		_to(c + Vector2(-90, -38 - (12.0 if world.ev(p, "crown") > 0.0 else 0.0)), tag, 16, Color(1.0, 0.9, 0.55) if is_me else CLS_COL.get(str(p["cls"]), UI_TEXT).lightened(0.25), 180, 1)

	# The Reaper is seen even through walls and fog
	if world.reaper.get("on", false):
		var gp := off + Vector2(world.reaper["x"], world.reaper["y"]) * TILE + Vector2(0, sin(world.time_s * 2.5) * 4.0)
		_glow(gp, 60.0, Color(0.6, 0.0, 0.1, 0.55))
		_sprite("reaper", gp, 64.0, world.players.has(net.my_pid) and float(world.players[net.my_pid]["x"]) > float(world.reaper["x"]))

	# Floating damage numbers & particles
	for pt in particles:
		var pc := off + Vector2(pt["x"] * TILE, pt["y"] * TILE)
		var pcol: Color = pt["col"]; pcol.a = clampf(pt["t"] * 2.5, 0.0, 0.9)
		_circ(pc, float(pt["sz"]), pcol)
	for fl in world.floats:
		var c := off + Vector2(fl["x"] * TILE, fl["y"] * TILE)
		var col := Color(1.0, 0.9, 0.25) if fl["col"] == "crit" else (Color(0.35, 0.95, 0.55) if fl["col"] == "ok" else (Color(1.0, 0.35, 0.35) if fl["col"] == "err" else (Color(1.0, 0.85, 0.3) if fl["col"] == "gold" else Color.WHITE)))
		var fsz := 18 + (4 if float(fl["t"]) > 0.68 else 0)
		draw_string_outline(font, c, str(fl["txt"]), HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, 4, Color(0, 0, 0, 0.8))
		draw_string(font, c, str(fl["txt"]), HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, col)

	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
	vs = screen_size
	if gfx_high(): draw_texture_rect(_vignette, Rect2(Vector2(-vs.x * 0.1, -vs.y * 0.1), vs * 1.2), false)
	_draw_minimap(vs)
	_draw_boss_bar(vs, font)
	_draw_floor_banner(vs, font)
	_draw_enemy_radar(vs, font)

	_draw_hud(vs)

	cat.draw_card(vs)
	if talent_open: _draw_talents(vs, font)
	if map_open: _draw_big_map(vs, font)
	if inv_open: _draw_inventory(vs, font)
	if _kp(KEY_TAB) or force_tab: _draw_tab_panel(vs, font)
	if world.players.has(net.my_pid) and not world.players[net.my_pid]["alive"]:
		if dead_rank == -1: dead_rank = net.submit_rank()
		_draw_dead(vs, font)
	else:
		dead_rank = -1
		if world.won and not victory_hidden and not pause_open: _draw_victory(vs)
	if pause_open and not (world.players.has(net.my_pid) and not world.players[net.my_pid]["alive"]): _draw_pause(vs, font)

# The map is one small image, repainted only around the heroes: cheap even on giant floors
var _map_img: Image
var _map_tex: ImageTexture
var _map_key := ""
var _map_t := 0.0
func _map_px(x: int, y: int) -> void:
	var col := Color(0, 0, 0, 0)
	if world.is_tile_explored(x, y):
		match world.grid[y][x]:
			"#", "%": pass
			"+": col = Color(0.6, 0.38, 0.18)
			"&": col = Color(0.25, 0.9, 0.95)
			"=": col = Color(LIQUIDS[world.liquid()][1]).darkened(0.35)
			"b": col = Color(0.75, 0.5, 0.2)
			"B": col = Color(1.0, 0.75, 0.25)
			_: col = Color(0.30, 0.37, 0.48) if world.is_tile_visible(x, y) else Color(0.16, 0.19, 0.26)
	_map_img.set_pixel(x, y, col)

var _map_vis := -1
func _update_map_tex() -> void:
	var key := "%d/%d/%d/%d" % [world.map_rev, world.w, world.h, world.map_seed]
	var now := Time.get_ticks_msec() / 1000.0
	if key != _map_key or _map_img == null:
		_map_key = key; _map_t = now
		_map_img = Image.create(world.w, world.h, false, Image.FORMAT_RGBA8)
		for y in world.h:
			for x in world.w: _map_px(x, y)
		_map_tex = ImageTexture.create_from_image(_map_img)
	elif now - _map_t > 0.2 and _map_vis != world.vis_rev:
		_map_t = now; _map_vis = world.vis_rev
		for pid in world.players.keys():
			var cx := int(world.players[pid]["x"]); var cy := int(world.players[pid]["y"])
			for y in range(maxi(0, cy - 16), mini(world.h, cy + 17)):
				for x in range(maxi(0, cx - 16), mini(world.w, cx + 17)): _map_px(x, y)
		_map_tex.update(_map_img)

# Markers shared by the minimap and the big map. view = part of the map shown, in tiles
func _draw_map_marks(o: Vector2, view: Rect2, s: float, m: float) -> void:
	var marks: Array = []
	if world.is_tile_explored(int(world.stairs.x), int(world.stairs.y)):
		marks.append([world.stairs, 2.2, Color(0.95, 0.8, 0.25) if world.stairs_unlocked() else Color(0.6, 0.6, 0.65)])
	for it in world.items:
		if it["k"] == "C" and world.is_tile_explored(int(it["x"]), int(it["y"])): marks.append([Vector2(it["x"], it["y"]), 1.6, Color(1.0, 0.85, 0.2)])
		elif it["k"] == "B" and world.is_tile_explored(int(it["x"]), int(it["y"])): marks.append([Vector2(it["x"], it["y"]), 2.2, UI_VIOLET])
	for po in world.portals:
		if world.is_tile_explored(int(po[0]), int(po[1])): marks.append([Vector2(po[0], po[1]), 2.0, [Color(0.3, 0.8, 1.0), Color(1.0, 0.6, 0.2), Color(0.85, 0.4, 1.0)][int(po[2]) % 3]])
	if world.reaper.get("on", false): marks.append([Vector2(world.reaper["x"], world.reaper["y"]), 3.0, Color.BLACK]); marks.append([Vector2(world.reaper["x"], world.reaper["y"]), 1.8, Color(1, 0, 0)])
	for ru in world.runes:
		if world.is_tile_explored(int(ru["x"]), int(ru["y"])): marks.append([Vector2(ru["x"], ru["y"]), 2.2, Color(0.35, 1.0, 0.85) if int(ru["st"]) == 2 else Color(0.5, 0.7, 1.0)])
	if not world.trial.is_empty() and world.is_tile_explored(int(world.trial["x"]), int(world.trial["y"])):
		marks.append([Vector2(world.trial["x"], world.trial["y"]), 2.0, Color(0.78, 0.5, 1.0)])
	for e in world.enemies:
		if world.is_tile_visible(int(e["x"]), int(e["y"])) or _radar_on(): marks.append([Vector2(e["x"], e["y"]), 1.6, Color(0.95, 0.25, 0.3)])
	for pid in world.players.keys():
		var p: Dictionary = world.players[pid]
		marks.append([Vector2(p["x"], p["y"]), 2.2, Color(0.3, 0.75, 1.0) if pid == net.my_pid else (Color(0.35, 1.0, 0.55) if p["alive"] else Color(0.6, 0.6, 0.6))])
	for k in marks:
		if not view.has_point(k[0]): continue
		var c: Vector2 = o + (k[0] - view.position) * s
		var hs: float = k[1] * m
		draw_rect(Rect2(c - Vector2(hs, hs), Vector2(hs, hs) * 2.0), k[2])

func _draw_minimap(vs: Vector2) -> void:
	_update_map_tex()
	var s := 3.0
	var view := Rect2(0, 0, minf(world.w, 60), minf(world.h, 42))
	if world.players.has(net.my_pid):
		var me: Dictionary = world.players[net.my_pid]
		view.position = Vector2(clampf(floorf(me["x"] - view.size.x * 0.5), 0, world.w - view.size.x), clampf(floorf(me["y"] - view.size.y * 0.5), 0, world.h - view.size.y))
	var sz := view.size * s
	var o := Vector2(vs.x - sz.x - 12, 12)
	draw_rect(Rect2(o - Vector2(4, 4), sz + Vector2(8, 8)), Color(0.03, 0.04, 0.07, 0.85))
	draw_texture_rect_region(_map_tex, Rect2(o, sz), view)
	_draw_map_marks(o, view, s, 1.0)

func _draw_big_map(vs: Vector2, font: Font) -> void:
	var s := minf((vs.x - 120.0) / maxf(1.0, float(world.w)), (vs.y - 140.0) / maxf(1.0, float(world.h)))
	var mw := world.w * s; var mh := world.h * s
	var ox := (vs.x - mw) * 0.5; var oy := (vs.y - mh) * 0.5
	draw_rect(Rect2(Vector2(ox - 12, oy - 30), Vector2(mw + 24, mh + 44)), Color(0.03, 0.04, 0.07, 0.94))
	draw_rect(Rect2(Vector2(ox - 12, oy - 30), Vector2(mw + 24, mh + 44)), Color(0.3, 0.45, 0.65), false, 2.0)
	draw_string(font, Vector2(ox, oy - 10), "FLOOR %d MAP (%s) - Press M to close" % [world.floor_num, world.biome_name()], HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(0.4, 0.82, 1.0))
	_update_map_tex()
	draw_texture_rect(_map_tex, Rect2(Vector2(ox, oy), Vector2(mw, mh)), false)
	_draw_map_marks(Vector2(ox, oy), Rect2(0, 0, world.w, world.h), s, clampf(s * 0.35, 1.0, 2.2))

func _rarity_col(r: String) -> Color:
	match r:
		"Uncommon": return Color(0.35, 0.90, 0.45)
		"Rare": return Color(0.35, 0.65, 1.0)
		"Epic": return Color(0.75, 0.40, 1.0)
		"Legendary": return Color(1.0, 0.65, 0.15)
		"Mythic": return Color(1.0, 0.25, 0.45)
		"Ancient": return Color(1.0, 0.92, 0.35)
	return Color(0.82, 0.84, 0.88)

func _mods_text(it: Dictionary) -> String:
	var parts: Array = []
	var mods = it.get("mods", {})
	if typeof(mods) != TYPE_DICTIONARY: return ""
	var labels := {"crit": "+%d%% Crit", "ls": "+%d%% Lifesteal", "gold": "+%d%% Gold", "xp": "+%d%% XP", "spd": "+%d%% Speed", "thorns": "Thorns %d"}
	for k in mods.keys():
		parts.append(str(labels.get(k, k + " %d")) % int(mods[k]))
	return ", ".join(parts)

func _item_line(it: Dictionary) -> String:
	var wt := (" " + str(it["wt"])) if it.has("wt") and not str(it["name"]).contains(str(it["wt"])) else ""
	return "%s%s +%d" % [it.get("name", "?"), wt, int(it.get("v", 0))]

# ---------- Graphics level: 0 auto, 1 high, 2 low ----------
var gfx_mode := 0
var _gfx_low := false   # what auto decided
var _slow_t := 0.0
var _ground: Node2D
var _ground_key: Array = []
var _ground_anim: Array = [] # [map pos, radius, speed, color] of the living tiles on screen
var _vignette: ImageTexture
var _dot: ImageTexture  # left half solid, right half a circle: shapes sharing it are drawn in one go

func gfx_high() -> bool:
	return gfx_mode == 1 or (gfx_mode == 0 and not _gfx_low)

func _gfx_name() -> String:
	return ["AUTO (%s)" % ("HIGH" if gfx_high() else "LOW"), "HIGH", "LOW"][gfx_mode]

func _gfx_setup() -> void:
	RenderingServer.set_default_clear_color(Color(0.03, 0.04, 0.06))
	var img := Image.create(256, 64, false, Image.FORMAT_RGBA8)
	for y in 64:
		for x in 128:
			var inside := x < 62 or Vector2(x - 95.5, y - 31.5).length() <= 31.5
			img.set_pixel(x, y, Color.WHITE if inside and x != 62 and x != 63 else Color(1, 1, 1, 0))
	for y in 64:
		for x in 64:
			var g := clampf(1.0 - Vector2(x - 31.5, y - 31.5).length() / 31.0, 0.0, 1.0)
			img.set_pixel(128 + x, y, Color(1, 1, 1, g * g * (3.0 - 2.0 * g)))
			var f := 1.0 - y / 63.0 # 192..256: a fade from the top, for the shade at the foot of walls
			img.set_pixel(192 + x, y, Color(1, 1, 1, f * f))
	_dot = ImageTexture.create_from_image(img)
	var vg := Image.create(128, 128, false, Image.FORMAT_RGBA8) # the dark edges of the screen
	for y in 128:
		for x in 128:
			var d := Vector2((x - 63.5) / 63.5, (y - 63.5) / 63.5).length()
			var v := clampf((d - 0.55) / 0.75, 0.0, 1.0)
			vg.set_pixel(x, y, Color(0, 0, 0, v * v * 0.85))
	_vignette = ImageTexture.create_from_image(vg)
	_ground = Node2D.new(); _ground.show_behind_parent = true; _ground.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR; _ground.visible = false
	add_child(_ground)
	_ground.draw.connect(_draw_ground)
	var cf := ConfigFile.new()
	if cf.load("user://settings.cfg") == OK:
		gfx_mode = clampi(int(cf.get_value("video", "gfx", 0)), 0, 2)
		zoom = clampf(float(cf.get_value("video", "zoom", 0.7)), 0.65, 1.0)
		vsync_on = bool(cf.get_value("video", "vsync", false))
		var dk := int(cf.get_value("input", "door", KEY_R))
		if dk in DOOR_KEYS: door_key = dk
		audio.music_vol = clampi(int(cf.get_value("audio", "music", 60)), 0, 100)
		audio.sound_vol = clampi(int(cf.get_value("audio", "sound", 80)), 0, 100)
		hero_name = Net.clean_name(str(cf.get_value("player", "name", "")), "")
		player_id = str(cf.get_value("player", "id", "")).substr(0, 32)
	net.my_name = hero_name
	if player_id == "":
		player_id = "%08x%08x" % [randi(), randi()]
		_save_settings()
	net.my_id = player_id
	_apply_gfx()

func _apply_gfx() -> void:
	var hi := gfx_high()
	Engine.max_fps = 60 if hi else 30
	Engine.physics_ticks_per_second = 60 if hi else 30
	if not hi: particles.clear()
	# Low paints 800x560 and lets the screen enlarge it: the weakest GPUs fill far fewer pixels
	get_window().content_scale_mode = Window.CONTENT_SCALE_MODE_CANVAS_ITEMS if hi else Window.CONTENT_SCALE_MODE_VIEWPORT
	# Any screen shape is filled: 16:9 or 21:9 shows more of the dungeon to the sides instead of black bars
	get_window().content_scale_aspect = Window.CONTENT_SCALE_ASPECT_EXPAND
	_ground_key = []
	queue_redraw()

func _save_settings() -> void:
	var cf := ConfigFile.new()
	cf.set_value("video", "gfx", gfx_mode); cf.set_value("video", "vsync", vsync_on); cf.set_value("video", "zoom", zoom)
	cf.set_value("input", "door", door_key)
	cf.set_value("audio", "music", audio.music_vol); cf.set_value("audio", "sound", audio.sound_vol)
	cf.set_value("player", "name", hero_name); cf.set_value("player", "id", player_id)
	cf.save("user://settings.cfg")

func _cycle_gfx() -> void:
	gfx_mode = (gfx_mode + 1) % 3
	_gfx_low = false; _slow_t = 0.0
	_apply_gfx(); _save_settings()

# Auto: six seconds in a row under 40 FPS during play turn the low graphics on
func _gfx_watch(dt: float) -> void:
	if gfx_mode != 0 or _gfx_low or not get_window().has_focus(): return
	_slow_t = _slow_t + dt if Engine.get_frames_per_second() < 40.0 else 0.0
	if _slow_t > 6.0:
		_gfx_low = true
		world.log_line = "Slow PC found: low graphics on"
		_apply_gfx()

func _sp_rect(name: String) -> Rect2:
	var i: int = Actors.CELL.get(name, 0)
	return Rect2(i % Actors.COLS * (Actors.PX + 2) + 1, int(i / Actors.COLS) * (Actors.PX + 2) + 1, Actors.PX, Actors.PX)

# One sprite of actors.png centred on c. A flipped one looks the other way.
func _sprite(name: String, c: Vector2, px: float, flip := false, mod := Color.WHITE, on: CanvasItem = null) -> void:
	if not Actors.CELL.has(name): return
	var r := Rect2(c - Vector2(px, px) * 0.5, Vector2(px, px))
	if flip: r.size.x = -px # Godot flips a negative width in place
	(on if on else self).draw_texture_rect_region(ACTORS, r, _sp_rect(name), mod)

func _shadow(c: Vector2, w: float) -> void:
	draw_texture_rect_region(_dot, Rect2(c - Vector2(w, w * 0.32), Vector2(w * 2.0, w * 0.64)), Rect2(64, 0, 64, 64), Color(0, 0, 0, 0.38))

func _monster_sprite(e: Dictionary) -> String:
	if e.get("mim", false): return "mimic"
	var k := str(e["k"])
	if k == "B": return "B%d" % clampi(int(e.get("bk", 0)), 0, World.BOSS_KINDS.size() - 1)
	if _var_n.is_empty():
		for n in Actors.CELL.keys():
			if n.length() == 2 and n[1].is_valid_int(): _var_n[n[0]] = maxi(int(_var_n.get(n[0], 0)), int(n[1]) + 1)
	return k + str(int(e["id"]) % maxi(1, int(_var_n.get(k, 1))))

# A hero is a paper doll: the class look, then what it wears, so new gear shows on the body
func _doll(cls: String, gear: Dictionary) -> Array:
	var out := []
	var g := func(s: String) -> Dictionary: return gear.get(s, {})
	var back: Dictionary = g.call("back")
	if int(back.get("v", 0)) > 0: out.append("Cloak_%d" % Items.tier_of(back))
	else: out.append("cape_" + cls)
	out.append("base_" + cls)
	out.append("legs_" + cls)
	var feet: Dictionary = g.call("feet")
	if int(feet.get("v", 0)) > 0: out.append("boots_%d" % Items.tier_of(feet))
	var arm: Dictionary = g.call("armor")
	if int(arm.get("v", 0)) > 0 and BODY_CELL.has(Items.kind_of(arm)): out.append(BODY_CELL[Items.kind_of(arm)] + str(Items.tier_of(arm)))
	else: out.append("body_start_%d" % maxi(0, CLASS_LIST.find(cls)))
	var hd: Dictionary = g.call("head")
	if int(hd.get("v", 0)) > 0 and HEAD_CELL.has(Items.kind_of(hd)): out.append(HEAD_CELL[Items.kind_of(hd)] + str(Items.tier_of(hd)))
	else: out.append("head_" + cls)
	var wp: Dictionary = g.call("weapon")
	if not wp.is_empty(): out.append("%s_%d" % [Items.kind_of(wp), Items.tier_of(wp)])
	var off: Dictionary = g.call("off")
	if int(off.get("v", 0)) > 0 and Items.kind_of(off) in ["Shield", "Buckler"]: out.append("%s_%d" % [Items.kind_of(off), Items.tier_of(off)])
	else: out.append("off_" + cls)
	return out

func _draw_doll(cls: String, gear: Dictionary, c: Vector2, px: float, flip := false, mod := Color.WHITE) -> void:
	var layers := _doll(cls, gear)
	var o := px / 26.0 # a dark outline around the whole hero, then the layers
	var oc := Color(0.05, 0.03, 0.07, 0.85 * mod.a)
	for d in [Vector2(o, 0), Vector2(-o, 0), Vector2(0, o), Vector2(0, -o)]:
		for n in layers: _sprite(n, c + d, px, flip, Color(0, 0, 0, oc.a))
	for n in layers: _sprite(n, c, px, flip, mod)

func _draw_swing(o: Vector2, tip: Vector2, sl: Dictionary) -> void:
	var t := clampf(1.0 - float(sl["t"]) / 0.15, 0.0, 1.0) # 0 as it starts, 1 as it ends
	var dir := (tip - o).angle()
	var crit: bool = sl.get("crit", false)
	var col := Color(1.0, 0.72, 0.25) if crit else Color(1.0, 0.97, 0.88)
	var far := o.distance_to(tip) + float(sl.get("rad", 1.0)) * TILE * 0.7
	if str(sl.get("wt", "")) == "Spear": # a thrust
		var v := Vector2.from_angle(dir); var n := v.orthogonal() * 5.0
		var head := o + v * far * (0.6 + 0.4 * t)
		draw_colored_polygon(PackedVector2Array([o + v * 10.0, head - v * 14.0 + n, head, head - v * 14.0 - n]), Color(col, 0.75 * (1.0 - t * 0.6)))
		return
	var half := 1.15 if float(sl.get("rad", 1.0)) >= 1.2 else 0.9
	var side := 1.0 if int(sl.get("n", 0)) % 2 == 0 else -1.0 # one swing to the left, the next to the right
	var lead := dir + side * half * (2.0 * minf(1.0, t * 1.5) - 1.0)
	var tail := dir - side * half
	var outer := PackedVector2Array(); var inner := PackedVector2Array()
	for k in 11: # thin at the tail, thick at the edge of the blade
		var f := k / 10.0
		var a := Vector2.from_angle(lerpf(tail, lead, f))
		outer.append(o + a * far); inner.append(o + a * (far - (3.0 + far * 0.42 * f)))
	inner.reverse(); outer.append_array(inner)
	var fade := 1.0 - t * 0.7
	if absf(lead - tail) > 0.15:
		draw_colored_polygon(outer, Color(col, (0.55 if crit else 0.42) * fade))
		var edge := outer.slice(0, 11)
		draw_polyline(edge, Color(1, 1, 1, 0.9 * fade), 3.0 if crit else 2.0)

func _circ(c: Vector2, rad: float, col: Color) -> void:
	draw_texture_rect_region(_dot, Rect2(c - Vector2(rad, rad), Vector2(rad, rad) * 2.0), Rect2(64, 0, 64, 64), col)

func _glow(c: Vector2, rad: float, col: Color) -> void:
	draw_texture_rect_region(_dot, Rect2(c - Vector2(rad, rad), Vector2(rad, rad) * 2.0), Rect2(128, 0, 64, 64), col)

func _rect(rc: Rect2, col: Color) -> void:
	draw_texture_rect_region(_dot, rc, Rect2(8, 8, 40, 40), col)

## What lies on the floor of each biome (order of World.BIOMES)
const DECALS := [["d_bone", "blood0", "d_moss1"], ["d_moss1", "d_moss2", "d_bone"], ["d_moss3", "d_moss4", "d_mold1"], ["d_bone", "d_bone", "blood2"],
	["d_bone", "d_moss2"], ["d_mold2", "d_mold3", "d_moss1"], ["d_bone", "blood3"], ["d_bone", "blood1", "d_mold4"], ["blood4", "blood5", "d_mold1", "goo1"], ["d_bone", "blood0", "blood6"], ["d_bone", "blood2", "blood5", "d_bone"]]

func _cell(col: int, row: int) -> Rect2:
	return Rect2(col * 34 + 1, row * 34 + 1, 32, 32)

func _draw_ground() -> void:
	_ground_anim.clear()
	if world.grid.is_empty(): return
	var c := _ground; var font := ThemeDB.fallback_font
	var hi := gfx_high()
	var row_n := World.BIOMES.size() if world.is_safe else world.biome_idx()
	var special := World.BIOMES.size() + 1
	var tint: Color = [Color.WHITE, Color(1.12, 0.86, 0.94), Color(0.84, 1.1, 0.92), Color(1.14, 1.04, 0.78), Color(0.86, 0.94, 1.2)][(world.realm_tier() - 1) % 5]
	var liq: Array = LIQUIDS[world.liquid()]
	var dark := world.dark or world.mutator == "Darkness"
	var px_me := w_center().x; var py_me := w_center().y; var rad := 8.0
	if world.players.has(net.my_pid): rad = float(world.sight(world.players[net.my_pid]))
	# Only the tiles on screen are visited, so the map size costs nothing
	var half := get_viewport_rect().size * 0.5 / (TILE * zoom)
	var tx0 := maxi(0, int(px_me - half.x) - 2); var tx1 := mini(world.w, int(px_me + half.x) + 3)
	var ty0 := maxi(0, int(py_me - half.y) - 2); var ty1 := mini(world.grid.size(), int(py_me + half.y) + 3)
	var fires: Array = []
	if dark:
		for q in world._lit:
			if q.x > tx0 - 7 and q.x < tx1 + 7 and q.y > ty0 - 7 and q.y < ty1 + 7: fires.append(Vector2(q.x + 0.5, q.y + 0.5))
	var over: Array = [] # text and shapes, drawn after the tiles so those share one batch
	for y in range(ty0, ty1):
		var row := world.grid[y]
		for x in range(tx0, tx1):
			if not world.is_tile_explored(x, y): continue
			var pos := Vector2(x * TILE, y * TILE); var mid := pos + Vector2(TILE, TILE) * 0.5
			var at := Vector2(x + 0.5, y + 0.5)
			var vis := world.is_tile_visible(x, y)
			var light := 0.6
			var warm := 0.0
			if dark:
				light = 0.05 # remembered but unseen: almost black
				if vis:
					var near := _dark_near(at, Vector2(px_me, py_me), rad, fires)
					light = 0.07 + near * 1.5; warm = near * 0.3
			elif vis: light = clampf(1.75 - at.distance_to(Vector2(px_me, py_me)) / (rad + 1.0) * 0.5, 1.2, 1.7)
			var lc := Color(light * (1.0 + warm * 0.5), light, light * (1.0 - warm)) * tint; lc.a = 1.0
			var ch := row[x]
			var hs := x * 374761393 + y * 668265263
			hs = ((hs ^ (hs >> 13)) * 1274126177) & 0x7fffffff
			hs = (hs ^ (hs >> 16)) & 0xffffff
			var rc := Rect2(pos, Vector2(TILE, TILE))
			if ch == "#" or ch == "%":
				c.draw_texture_rect_region(TILES, rc, _cell(6 + (hs % 3 if hs % 19 < 17 else 3), row_n), Color(lc.r * 0.8, lc.g * 0.8, lc.b * 0.8))
				var front := y + 1 < world.grid.size() and not world.grid[y + 1][x] in ["#", "%"]
				if front: # the face of the wall: darker, with a lit edge on top, so walls stand up from the floor
					c.draw_texture_rect_region(_dot, Rect2(pos + Vector2(0, TILE - 12.0), Vector2(TILE, 12)), Rect2(8, 8, 40, 40), Color(0, 0, 0, 0.5))
					c.draw_texture_rect_region(_dot, Rect2(pos + Vector2(0, TILE - 13.0), Vector2(TILE, 1.5)), Rect2(8, 8, 40, 40), Color(lc.r, lc.g, lc.b, 0.22))
					# Torches hang on the walls of the lit floors
					if not dark and not world.is_safe and hs % 9 == 0 and ch == "#" and world.is_tile_explored(x, y + 1):
						c.draw_texture_rect_region(TILES, rc, _cell(9, special), Color.WHITE if vis else Color(0.6, 0.6, 0.6))
						_ground_anim.append([mid + Vector2(0, 6), 62.0, 9.0, Color(1.0, 0.6, 0.2, 0.26 if vis else 0.1), true])
				if ch == "%" and vis: over.append(["crack", pos])
				continue
			var fc := lc
			var cell := _cell(hs % 3 if hs % 17 < 14 else 3 + hs % 3, row_n)
			if ch == "=":
				cell = _cell(liq[0], special)
				if vis and hs % 3 == 0: _ground_anim.append([mid, 30.0, 2.0, Color(liq[1], 0.22), true])
				elif vis: _ground_anim.append([pos + Vector2(TILE * 0.3, TILE * 0.6), 2.5, 3.0, Color(liq[1], 0.5)])
			c.draw_texture_rect_region(TILES, rc, cell, fc)
			if ch == "+" : c.draw_texture_rect_region(TILES, rc, _cell(0, special), lc)
			elif ch == "/": c.draw_texture_rect_region(TILES, rc, _cell(1, special), lc)
			elif ch == ">": c.draw_texture_rect_region(TILES, rc, _cell(2 if world.stairs_unlocked() else 3, special), Color(1.2, 1.0, 0.45) * maxf(light, 0.7) if world.stairs_unlocked() else lc)
			# The walls around throw a soft shade on the floor
			var ao := Color(0, 0, 0, 0.55)
			if y > 0 and world.grid[y - 1][x] in ["#", "%"]:
				c.draw_texture_rect_region(_dot, Rect2(pos, Vector2(TILE, 16)), Rect2(192, 0, 64, 64), ao)
			if x > 0 and row[x - 1] in ["#", "%"]:
				c.draw_texture_rect_region(_dot, Rect2(pos, Vector2(12, TILE)), Rect2(192, 0, 64, 64), Color(0, 0, 0, 0.4), true)
			if x + 1 < row.length() and row[x + 1] in ["#", "%"]:
				c.draw_texture_rect_region(_dot, Rect2(pos + Vector2(TILE, 0), Vector2(-12, TILE)), Rect2(192, 0, 64, 64), Color(0, 0, 0, 0.4), true)
			# Bones, mould and moss lie around, the kind follows the biome
			if ch == "." and hi and hs % 100 < 7 and not world.is_safe:
				over.append(["decal", pos, hs, lc])
			match ch:
				">":
					if world.stairs_unlocked(): _ground_anim.append([mid, 34.0, 3.0, Color(1.0, 0.85, 0.3, 0.3), true])
					over.append([">", pos])
				"^":
					if vis: over.append([ch, pos])
				"M", "&", "~", "b", "B": over.append([ch, pos])
				_: pass
			if ch == "B": _ground_anim.append([mid, 120.0, 7.0, Color(1.0, 0.55, 0.18, 0.30), true])
			elif ch == "&": _ground_anim.append([mid, 30.0, 4.5, Color(0.25, 0.9, 0.95, 0.35), true])
			elif ch == "~": _ground_anim.append([mid, 30.0, 3.8, Color(0.3, 0.55, 1.0, 0.4), true])
	for o in over:
		var pos: Vector2 = o[1]; var mid := pos + Vector2(TILE, TILE) * 0.5
		match o[0]:
			"decal":
				var hs2: int = o[2]
				var dl: Array = DECALS[row_n % DECALS.size()]
				var dn: String = dl[(hs2 >> 8) % dl.size()]
				var dc: Color = o[3]
				if dn.begins_with("d_mold"): dc = Color(maxf(0.6, dc.r), maxf(0.6, dc.g), maxf(0.6, dc.b)) # it glows a little
				_sprite(dn, mid + Vector2(float((hs2 >> 4) % 9) - 4.0, float((hs2 >> 12) % 9) - 4.0), 30.0, (hs2 & 1) == 1, dc, c)
			"crack": # a hint for the attentive player
				var ck := Color(0, 0, 0, 0.75)
				c.draw_polyline(PackedVector2Array([pos + Vector2(9, 3), pos + Vector2(16, 11), pos + Vector2(12, 18), pos + Vector2(21, 30)]), ck, 3.0)
				c.draw_line(pos + Vector2(16, 11), pos + Vector2(27, 8), ck, 2.0)
			">":
				if not world.stairs_unlocked(): c.draw_string(font, pos + Vector2(12, 26), "X", HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Color(1.0, 0.45, 0.4))
			"M": _sprite("merchant", mid - Vector2(0, 3), 38.0, false, Color.WHITE, c)
			"^": _sprite("spikes", mid, 36.0, false, Color.WHITE, c)
			"&": _sprite("shrine", mid - Vector2(0, 4), 38.0, false, Color.WHITE, c)
			"~": _sprite("spring", mid - Vector2(0, 2), 38.0, false, Color.WHITE, c)
			"b": _sprite("brazier", mid, 34.0, false, Color(0.75, 0.75, 0.8), c)
			_: _sprite("fire%d" % (int(pos.x / TILE + pos.y / TILE) % 3), mid - Vector2(0, 4), 36.0, false, Color.WHITE, c)
	if not hi: # no moving lights on the low graphics: the same ones, still
		for an in _ground_anim:
			if an.size() > 4: c.draw_texture_rect_region(_dot, Rect2(an[0] - Vector2(an[1], an[1]), Vector2(an[1], an[1]) * 2.0), Rect2(128, 0, 64, 64), an[3])


# How much light reaches a spot of a dark floor, 0 to 1: the hero's torch and the lit braziers
func _dark_near(at: Vector2, me: Vector2, rad: float, fires: Array) -> float:
	var near := pow(clampf(1.0 - at.distance_to(me) / (rad + 0.6), 0.0, 1.0), 1.3)
	for q in fires: near = maxf(near, clampf(1.1 - at.distance_to(q) / (World.BRAZIER_RAD + 1.5), 0.0, 1.0))
	return near

func _dark_fires() -> Array:
	var out: Array = []
	for q in world._lit: out.append(Vector2(q.x + 0.5, q.y + 0.5))
	return out

func w_center() -> Vector2:
	if not world.players.has(net.my_pid): return Vector2(10, 7)
	return Vector2(floor(world.players[net.my_pid]["x"]) + 0.5, floor(world.players[net.my_pid]["y"]) + 0.5)

# ---------- UI kit: cheap boxes, bars and buttons shared by every screen ----------
const UI_BG := Color(0.055, 0.07, 0.11, 0.95)
const UI_CARD := Color(0.10, 0.125, 0.18, 0.96)
const UI_HOVER := Color(0.16, 0.22, 0.33, 0.98)
const UI_LINE := Color(0.24, 0.31, 0.44)
const UI_TEXT := Color(0.93, 0.95, 0.98)
const UI_DIM := Color(0.62, 0.69, 0.80)
const UI_BLUE := Color(0.40, 0.78, 1.0)
const UI_GOLD := Color(1.0, 0.82, 0.32)
const UI_GREEN := Color(0.40, 0.92, 0.55)
const UI_RED := Color(1.0, 0.40, 0.42)
const UI_VIOLET := Color(0.68, 0.45, 1.0)
const CLS_COL := {
	"Warrior": Color(0.90, 0.42, 0.32), "Rogue": Color(0.72, 0.80, 0.40), "Mage": Color(0.45, 0.58, 1.0), "Paladin": Color(1.0, 0.82, 0.40),
	"Ranger": Color(0.40, 0.82, 0.45), "Shaman": Color(0.30, 0.82, 0.80), "Summoner": Color(0.72, 0.48, 0.95), "Cleric": Color(0.96, 0.94, 0.80)
}
var _btns: Array = []   # [Rect2, Callable] of the last drawn frame: click areas always match the drawing
var _hover := -1
var _boxes := {}        # StyleBoxFlat cache

func _box(r: Rect2, bg: Color, line := Color(0, 0, 0, 0), rad := 6, bw := 1) -> void:
	var key := hash([bg, line, rad, bw])
	if not _boxes.has(key):
		if _boxes.size() > 80: _boxes.clear()
		var sb := StyleBoxFlat.new()
		sb.bg_color = bg; sb.set_corner_radius_all(rad); sb.corner_detail = 3; sb.anti_aliasing = false
		if line.a > 0.0:
			sb.border_color = line; sb.set_border_width_all(bw)
		_boxes[key] = sb
	draw_style_box(_boxes[key], r)

# Text at baseline p. al: 0 left, 1 center, 2 right (inside width w)
func _t(p: Vector2, s: String, size := 13, col := UI_TEXT, w := -1.0, al := 0) -> void:
	draw_string(ThemeDB.fallback_font, p, s, [HORIZONTAL_ALIGNMENT_LEFT, HORIZONTAL_ALIGNMENT_CENTER, HORIZONTAL_ALIGNMENT_RIGHT][al], w, size, col)

func _to(p: Vector2, s: String, size := 13, col := UI_TEXT, w := -1.0, al := 0) -> void:
	draw_string_outline(ThemeDB.fallback_font, p, s, [HORIZONTAL_ALIGNMENT_LEFT, HORIZONTAL_ALIGNMENT_CENTER, HORIZONTAL_ALIGNMENT_RIGHT][al], w, size, 4, Color(0, 0, 0, 0.85 * col.a))
	_t(p, s, size, col, w, al)

func _bar(r: Rect2, ratio: float, col: Color, label := "") -> void:
	draw_rect(r, Color(0, 0, 0, 0.65))
	var f := Rect2(r.position + Vector2(1, 1), Vector2((r.size.x - 2.0) * clampf(ratio, 0.0, 1.0), r.size.y - 2.0))
	draw_rect(f, col)
	if r.size.y >= 8.0: draw_rect(Rect2(f.position, Vector2(f.size.x, f.size.y * 0.4)), Color(1, 1, 1, 0.18))
	if label != "": _to(Vector2(r.position.x, r.position.y + r.size.y * 0.5 + 4.0), label, 11, UI_TEXT, r.size.x, 1)

func _btn(r: Rect2, act: Callable, sel := false, accent := UI_BLUE) -> bool:
	_btns.append([r, act])
	var hov := r.has_point(get_local_mouse_position())
	_box(r, UI_HOVER if hov or sel else UI_CARD, accent if hov or sel else UI_LINE, 6, 2 if hov or sel else 1)
	return hov

func _btn_text(r: Rect2, key: String, label: String, act: Callable, sel := false, accent := UI_BLUE, extra := "") -> void:
	_btn(r, act, sel, accent)
	var my := r.position.y + r.size.y * 0.5 + 5.0
	if key != "": _key(Vector2(r.position.x + 10, r.position.y + r.size.y * 0.5 - 9), key)
	_t(Vector2(r.position.x + (52 if key != "" else 14), my), label, 15, UI_TEXT)
	if extra != "": _t(Vector2(r.position.x, my), extra, 12, UI_DIM, r.size.x - 14, 2)

# A little keyboard key
func _key(p: Vector2, k: String, w := 32.0) -> void:
	_box(Rect2(p, Vector2(w, 18)), Color(0.03, 0.04, 0.07, 0.95), UI_LINE, 4)
	_t(p + Vector2(0, 13), k, 11, UI_GOLD, w, 1)

func _panel(r: Rect2, title: String, accent := UI_BLUE, dim := 0.0) -> void:
	if dim > 0.0: draw_rect(get_viewport_rect(), Color(0, 0, 0, dim))
	_box(r, UI_BG, UI_LINE, 10, 2)
	_box(Rect2(r.position + Vector2(16, 14), Vector2(4, 22)), accent, Color(0, 0, 0, 0), 2)
	_t(r.position + Vector2(28, 32), title, 19, accent)

func _click(mp: Vector2) -> bool:
	for i in range(_btns.size() - 1, -1, -1):
		if _btns[i][0].has_point(mp):
			_btns[i][1].call(); queue_redraw()
			return true
	return false

func _hover_at(mp: Vector2) -> void:
	var h := -1
	for i in _btns.size():
		if _btns[i][0].has_point(mp): h = i
	if h != _hover:
		_hover = h; queue_redraw()

func _role_col(cls: String) -> Color:
	match World.ROLES.get(cls, "DAMAGE"):
		"TANK": return Color(0.45, 0.7, 1.0)
		"HEALER", "SUPPORT": return UI_GREEN
	return UI_RED

func _short(n: int) -> String:
	if n >= 1000000: return "%.1fM" % (n / 1000000.0)
	if n >= 10000: return "%.1fk" % (n / 1000.0)
	return str(n)

func _hp_col(r: float) -> Color:
	return Color(0.22, 0.75, 0.36) if r > 0.5 else (Color(0.90, 0.62, 0.15) if r > 0.25 else Color(0.90, 0.22, 0.24))

# ---------- HUD ----------
var force_tab := false
func _overlay_open() -> bool:
	return pause_open or inv_open or map_open or talent_open or _kp(KEY_TAB)

func _draw_hud(vs: Vector2) -> void:
	if not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	_draw_hero_card(me)
	_draw_party()
	_draw_objective(vs, me)
	if _overlay_open() or not me["alive"]: return
	if world.is_safe: _draw_shop(vs, me)
	_draw_action_bar(vs, me)
	# Door prompt over the hero
	if me["alive"]:
		var dq := world.door_near(me)
		if dq.x >= 0:
			var txt := "%s  %s door" % [OS.get_keycode_string(door_key), "Open" if world._tile(dq.x, dq.y) == "+" else "Close"]
			var bw := ThemeDB.fallback_font.get_string_size(txt, HORIZONTAL_ALIGNMENT_LEFT, -1, 12).x + 18.0
			var bp := Vector2(vs.x * 0.5 - bw * 0.5, vs.y * 0.5 - 52)
			_box(Rect2(bp, Vector2(bw, 20)), Color(0.04, 0.05, 0.08, 0.85), UI_GOLD, 8)
			_t(bp + Vector2(0, 15), txt, 12, UI_GOLD, bw, 1)
	if world.log_line != "":
		_to(Vector2(10, vs.y - (164 if world.is_safe else 66)), world.log_line, 13, Color(0.86, 0.90, 0.96, 0.95), vs.x - 20, 1)
	if upd.state == Updater.State.NEEDED:
		_to(Vector2(10, 18), "MicroRPG %s is out. It installs from the main menu." % upd.new_version(), 12, UI_GOLD, vs.x - 20, 1)

func _draw_hero_card(me: Dictionary) -> void:
	var col: Color = CLS_COL.get(me["cls"], UI_BLUE)
	_box(Rect2(8, 8, 250, 74), Color(0.04, 0.05, 0.08, 0.82), UI_LINE, 8)
	_box(Rect2(14, 14, 34, 34), col.darkened(0.45), col, 6, 2)
	_draw_doll(str(me["cls"]), me["gear"], Vector2(31, 30), 34.0)
	_t(Vector2(14, 64), "LV", 9, UI_DIM, 34, 1)
	_t(Vector2(14, 76), str(int(me["lv"])), 13, UI_GOLD, 34, 1)
	var hp_r := float(me["hp"]) / maxf(1.0, float(me["max_hp"]))
	var hc := _hp_col(hp_r)
	if hp_r <= 0.25: hc = hc.lightened(0.25 + sin(world.time_s * 8.0) * 0.25)
	_bar(Rect2(54, 14, 198, 18), hp_r, hc, "%s / %s" % [_short(int(me["hp"])), _short(int(me["max_hp"]))])
	if world.uses_fury(me):
		var fc := Color(0.85, 0.16, 0.10).lerp(Color(1.0, 0.55, 0.10), float(me["mp"]) / World.FURY_MAX)
		if world.fury_full(me): fc = fc.lightened(0.2 + sin(world.time_s * 10.0) * 0.2)
		_bar(Rect2(54, 35, 198, 13), float(me["mp"]) / World.FURY_MAX, fc, "FURY  %d" % int(me["mp"]) if not world.fury_full(me) else "FURY FULL")
	else: _bar(Rect2(54, 35, 198, 13), float(me["mp"]) / maxf(1.0, float(me["max_mp"])), Color(0.22, 0.48, 0.95), "%d / %d" % [int(me["mp"]), int(me["max_mp"])])
	_bar(Rect2(54, 51, 198, 5), float(me["xp"]) / maxf(1.0, float(world.xp_for_next(me["lv"]))), UI_GOLD)
	_t(Vector2(54, 74), "ATK %s   DEF %s" % [_short(int(me["atk"])), _short(int(me["def"]))], 12, UI_DIM)
	_t(Vector2(54, 74), "%s G" % _short(int(me["gold"])), 12, UI_GOLD, 196, 2)
	# Status badges
	var x := 8.0
	for b in [["POISON", float(me.get("poison_t", 0.0)) > 0.0, Color(0.45, 0.85, 0.30)], ["DOOMED", float(me.get("doom_t", 0.0)) > 0.0, UI_VIOLET], ["SLOW", float(me.get("slow_t", 0.0)) > 0.0, Color(0.45, 0.70, 1.0)], ["COMBO x%d" % int(me.get("combo", 0)), int(me.get("combo", 0)) >= 2, Color(1.0, 0.62, 0.25)], ["T  %d TALENTS" % int(me.get("tp", 0)), int(me.get("tp", 0)) > 0, UI_GOLD]]:
		if not b[1]: continue
		var bw := 16.0 + str(b[0]).length() * 7.0
		_box(Rect2(x, 86, bw, 18), Color(0.04, 0.05, 0.08, 0.85), b[2], 8)
		_t(Vector2(x, 99), b[0], 10, b[2], bw, 1)
		x += bw + 4.0

# Allies at a glance: the healer's most important window
func _draw_party() -> void:
	var y := 110.0
	# Deep floors: warn when the living party has no tank or no healer
	if world.floor_num >= 100 and not world.is_safe:
		var has := {}
		for pid in world.players.keys():
			var q: Dictionary = world.players[pid]
			if q["alive"]: has[str(World.ROLES.get(q["cls"], "DAMAGE"))] = true
		var cx := 8.0
		for need in [["TANK", "NO TANK"], ["HEALER", "NO HEALER"]]:
			if has.has(need[0]) or (need[0] == "HEALER" and has.has("SUPPORT")): continue
			_box(Rect2(cx, 87, 76, 17), Color(0.15, 0.0, 0.02, 0.85), UI_RED, 8)
			_t(Vector2(cx, 100), need[1], 10, UI_RED, 76, 1)
			cx += 82.0
	for pid in world.players.keys():
		if str(pid) == net.my_pid: continue
		var p: Dictionary = world.players[pid]
		var alive: bool = p["alive"]
		var r := float(p["hp"]) / maxf(1.0, float(p["max_hp"]))
		var doomed: bool = alive and float(p.get("doom_t", 0.0)) > 0.0
		var warn: bool = not alive or r <= 0.35
		_box(Rect2(8, y, 158, 34), Color(0.04, 0.05, 0.08, 0.80), UI_VIOLET if doomed else (UI_RED if warn else UI_LINE), 6, 2 if doomed else 1)
		draw_rect(Rect2(8, y + 4, 4, 26), CLS_COL.get(p["cls"], UI_BLUE))

		_t(Vector2(18, y + 14), "%s  %d" % [str(p["name"]).substr(0, 9), int(p["lv"])], 11, UI_TEXT if alive else UI_DIM)
		_t(Vector2(18, y + 14), str(World.ROLES.get(p["cls"], "DAMAGE")), 9, _role_col(p["cls"]), 142, 2)
		if alive:
			_bar(Rect2(18, y + 18, 142, 11), r, UI_VIOLET if doomed else _hp_col(r), "HEAL!  %s" % _short(int(p["hp"])) if doomed else _short(int(p["hp"])))
		else:
			_bar(Rect2(18, y + 18, 142, 11), float(p.get("rev_t", 0.0)) / 2.5, UI_GREEN, "DOWN! stand close")
		y += 38.0

func _compass(d: Vector2) -> String:
	return ("S" if d.y > 1.5 else ("N" if d.y < -1.5 else "")) + ("E" if d.x > 1.5 else ("W" if d.x < -1.5 else ""))

const MUT_SHORT := {"Darkness": "less sight", "Swarm": "many weak foes", "Gold Rush": "2x gold", "Frenzy": "fast foes", "Cursed": "no regen, more loot", "Brittle": "potions heal half", "Ironhide": "foes +50% HP"}
func _draw_objective(vs: Vector2, me: Dictionary) -> void:
	var x0 := 264.0
	var wd := minf(vs.x - 12.0 - minf(world.w, 60) * 3.0 - 10.0 - x0, 420.0)
	_box(Rect2(x0, 8, wd, 44), Color(0.04, 0.05, 0.08, 0.80), UI_LINE, 8)
	var goal := world.shown_goal()
	var title := ("FLOOR %d OF %d   %s" % [world.floor_num, goal, world.biome_name()]) if goal > 0 else ("FLOOR %d   %s" % [world.floor_num, world.biome_name()])
	_t(Vector2(x0 + 8, 25), title, 13, UI_TEXT, wd - 16, 1)
	var mw := 0.0
	if world.mutator != "":
		var mt: String = world.mutator.to_upper() + "  " + str(MUT_SHORT.get(world.mutator, ""))
		mw = ThemeDB.fallback_font.get_string_size(mt, HORIZONTAL_ALIGNMENT_LEFT, -1, 10).x + 16.0
		_box(Rect2(x0, 56, mw, 17), Color(0.04, 0.05, 0.08, 0.85), Color(1.0, 0.65, 0.3), 8)
		_t(Vector2(x0, 69), mt, 10, Color(1.0, 0.65, 0.3), mw, 1)
	# Hint that this floor hides a party shrine behind a cracked wall
	for it in world.items:
		if it["k"] == "B":
			var sx := x0 + (mw + 6.0 if mw > 0.0 else 0.0)
			_box(Rect2(sx, 56, 112, 17), Color(0.06, 0.03, 0.12, 0.85), UI_VIOLET, 8)
			_t(Vector2(sx, 69), "SHRINE HIDDEN", 10, UI_VIOLET, 112, 1)
			break
	if not world.reaper.is_empty() and float(world.reaper["left"]) < 90.0:
		var rt := "THE REAPER HUNTS YOU" if world.reaper["on"] else "REAPER IN %d s" % int(world.reaper["left"])
		_box(Rect2(x0 + wd - 170, 56, 170, 17), Color(0.15, 0.0, 0.02, 0.9), UI_RED, 8)
		_t(Vector2(x0 + wd - 170, 69), rt, 11, UI_RED, 170, 1)
	var obj := ""; var col := UI_DIM
	if world.won:
		obj = "%s cleared! Be happy" % World.MODES[world.mode]["name"]; col = UI_GOLD
	elif world.is_safe:
		obj = "Sanctuary"; col = UI_GREEN
	elif world.trial_active():
		obj = "Trial wave %d/%d, %d left" % [world.trial["wave"], world.trial_waves(), int(world.trial.get("left", 0))]; col = UI_VIOLET
	elif world.stairs_unlocked():
		obj = "Stairs open"; col = UI_GREEN
	elif world.boss_alive() and world.enemies_left() <= 1:
		obj = "Defeat the boss"; col = UI_RED
	else:
		obj = "Defeat %d more" % world.enemies_left()
	var left := world.runes_left()
	if left > 0 and not world.trial_active() and world.enemies_left() > 0:
		obj += ", %d/%d runes" % [world.runes.size() - left, world.runes.size()]
	elif left > 0 and not world.trial_active():
		# Nothing else to do: point at the closest rune still dark
		var bd := Vector2.ZERO; var bl := INF
		for ru in world.runes:
			var rd := Vector2(ru["x"] - float(me["x"]), ru["y"] - float(me["y"]))
			if int(ru["st"]) < 2 and rd.length() < bl: bl = rd.length(); bd = rd
		obj = "Light the runes %d/%d   %s %dm" % [world.runes.size() - left, world.runes.size(), _compass(bd), int(bl)]; col = UI_BLUE
	if left == 0 and not world.won and world.is_tile_explored(int(world.stairs.x), int(world.stairs.y)):
		var dir := _compass(Vector2(world.stairs.x - float(me["x"]), world.stairs.y - float(me["y"])))
		obj += "   Exit " + (dir if dir != "" else "here")
	_t(Vector2(x0 + 8, 44), obj, 13, col, wd - 16, 1)

# One ability slot: icon, key and a shade that shrinks with the cooldown
func _slot(p: Vector2, key: String, kind: String, col: Color, ratio: float, ok: bool, note := "") -> void:
	var r := Rect2(p, Vector2(46, 46))
	var ready := ok and ratio <= 0.0
	_box(r, Color(0.05, 0.06, 0.10, 0.88), col if ready else UI_LINE, 8, 2 if ready else 1)
	var c := p + Vector2(23, 22); var ic := col if ready else Color(0.45, 0.48, 0.55)
	match kind:
		"skill":
			for i in 4:
				var a := Vector2.from_angle(i * PI / 4.0)
				draw_line(c - a * (11.0 if i % 2 == 0 else 7.0), c + a * (11.0 if i % 2 == 0 else 7.0), ic, 2.5)
		"dash":
			for dx in [-8.0, 2.0]:
				draw_polyline(PackedVector2Array([c + Vector2(dx, -8), c + Vector2(dx + 7, 0), c + Vector2(dx, 8)]), ic, 3.0)
		"pot":
			draw_circle(c + Vector2(0, 4), 9.0, ic)
			draw_rect(Rect2(c + Vector2(-3, -12), Vector2(6, 9)), ic.lightened(0.3))
		"ult":
			draw_colored_polygon(PackedVector2Array([c + Vector2(0, -13), c + Vector2(10, 0), c + Vector2(0, 13), c + Vector2(-10, 0)]), ic)
		"bag":
			draw_rect(Rect2(c + Vector2(-9, -4), Vector2(18, 14)), ic)
			draw_arc(c + Vector2(0, -4), 6.0, PI, TAU, 8, ic, 2.0)
		"map":
			draw_rect(Rect2(c + Vector2(-10, -8), Vector2(20, 16)), ic, false, 2.0)
			draw_line(c + Vector2(-3, -8), c + Vector2(-3, 8), ic, 1.5); draw_line(c + Vector2(4, -8), c + Vector2(4, 8), ic, 1.5)
	if ratio > 0.0:
		var h := 44.0 * clampf(ratio, 0.0, 1.0)
		draw_rect(Rect2(p + Vector2(1, 1 + 44.0 - h), Vector2(44, h)), Color(0, 0, 0, 0.6))
	if note != "": _to(p + Vector2(0, 14), note, 11, UI_TEXT, 43, 2)
	_to(p + Vector2(0, 43), key, 10, UI_GOLD, 46, 1)

# A spell of keys 1 to 5: its icon, the mana it costs, a lock until its level
func _spell_slot(p: Vector2, i: int, me: Dictionary) -> void:
	var sp: Array = Spells.of(str(me["cls"]))[i]
	var known := Spells.known(me, i)
	var cost := Spells.cost(world, me, i)
	var cd := float(Spells.cds(me)[i]) if me.get("sp_cd", null) is Array else 0.0
	var ready := known and cd <= 0.0 and float(me["mp"]) >= cost
	var r := Rect2(p, Vector2(46, 46))
	_box(r, Color(0.05, 0.06, 0.10, 0.88), (Color(1.0, 0.45, 0.2) if world.uses_fury(me) else UI_VIOLET) if ready else UI_LINE, 8, 2 if ready else 1)
	_sprite(str(sp[3]), p + Vector2(23, 21), 34.0, false, Color.WHITE if known else Color(0.25, 0.25, 0.3))
	if not known:
		_to(p + Vector2(0, 14), "LV%d" % Spells.LEVELS[i], 12, UI_DIM, 46, 1)
	else:
		if cd > 0.0:
			var h := 44.0 * clampf(cd / Spells.cooldown(world, me, i), 0.0, 1.0)
			draw_rect(Rect2(p + Vector2(1, 1 + 44.0 - h), Vector2(44, h)), Color(0, 0, 0, 0.6))
		_to(p + Vector2(0, 14), "%d" % ceili(cost), 11, UI_TEXT if float(me["mp"]) >= cost else UI_RED, 43, 2)
	_to(p + Vector2(0, 43), str(i + 1), 10, UI_GOLD, 46, 1)
	if r.has_point(get_local_mouse_position()):
		var tip := "%s  %s" % [sp[0], sp[4]] if known else "%s  learned at level %d" % [sp[0], Spells.LEVELS[i]]
		var tw := 12.0 + tip.length() * 6.6
		_box(Rect2(p + Vector2(23 - tw * 0.5, -30), Vector2(tw, 24)), UI_BG, UI_VIOLET, 6, 1)
		_to(p + Vector2(23 - tw * 0.5, -13), tip, 12, UI_TEXT, tw, 1)

func _draw_action_bar(vs: Vector2, me: Dictionary) -> void:
	var y := vs.y - 54.0; var x := vs.x * 0.5 - 331.0
	var cost := ceili(world.skill_cost(me))
	_slot(Vector2(x, y), "E", "skill", Color(1.0, 0.45, 0.2) if world.uses_fury(me) else UI_BLUE, float(me.get("skill_cd", 0.0)) / 2.8, float(me["mp"]) >= cost, "%d" % cost)
	for i in Spells.N: _spell_slot(Vector2(x + 51 + i * 51, y), i, me)
	x += 51.0 * Spells.N
	_slot(Vector2(x + 51, y), "SHIFT", "dash", Color(0.55, 0.9, 1.0), float(me.get("dash_cd", 0.0)) / 1.4, true)
	_slot(Vector2(x + 102, y), "Q", "pot", Color(0.95, 0.30, 0.40), 0.0, int(me["pot"]) > 0, "x%d" % int(me["pot"]))
	var ur := clampf(float(me.get("ult", 0)) / float(World.ULT_MAX), 0.0, 1.0)
	_slot(Vector2(x + 153, y), "F", "ult", UI_GOLD if ur >= 1.0 else UI_VIOLET, 1.0 - ur, true, "" if ur >= 1.0 else "%d%%" % int(ur * 100.0))
	if ur >= 1.0:
		draw_arc(Vector2(x + 176, y + 23), 25.0 + sin(world.time_s * 6.0) * 2.0, 0.0, TAU, 20, Color(1.0, 0.82, 0.32, 0.7), 2.0)
	_slot(Vector2(x + 205, y), "I", "bag", Color(0.80, 0.65, 0.45), 0.0, true, "%d" % me["inv"].size())
	_slot(Vector2(x + 256, y), "M", "map", Color(0.65, 0.80, 0.65), 0.0, true)
	_to(Vector2(vs.x - 170, vs.y - 12), "TAB info   H help   ESC menu", 11, UI_DIM, 160, 2)

func _draw_shop(vs: Vector2, me: Dictionary) -> void:
	var goods := [["Weapon", "+2 attack"], ["Vitality", "+6 life"], ["Armor", "+1 defense"], ["Boots", "sight" if world.spd_full(me) else "speed, sight"], ["Potion", "+1 potion"]]
	var cnt := 6 if world.floor_num >= 100 and world.mode == "ENDLESS" else 5
	if cnt == 6: goods.append(["ASCEND", "start over"])
	var cw := 116.0
	var x := vs.x * 0.5 - cnt * cw * 0.5 + 3.0; var y := vs.y - 150.0
	for i in cnt:
		var r := Rect2(x + i * cw, y, cw - 6.0, 82)
		var cost := world.shop_cost(net.my_pid, i + 1) if i < 5 else 0
		var can := int(me["gold"]) >= cost
		_btn(r, net.send_buy.bind(i + 1), false, UI_GOLD)
		_key(r.position + Vector2(8, 8), str(i + 1), 20)
		_t(r.position + Vector2(34, 22), goods[i][0], 13, UI_TEXT)
		_t(r.position + Vector2(10, 48), goods[i][1], 12, UI_GREEN)
		_t(r.position + Vector2(10, 70), "MAX" if cost >= 999999 else ("%s G" % _short(cost) if i < 5 else "forever +15%"), 13, UI_DIM if cost >= 999999 else (UI_GOLD if can else UI_RED))

# ---------- Screens ----------
func _menu_back(vs: Vector2) -> void:
	# A quiet dungeon wall behind the menus (static, about 60 rects)
	var bw := 80.0
	for j in int(vs.y / 48.0) + 1:
		for i in range(-1, int(vs.x / bw) + 1):
			var k := float((i * 7 + j * 13) % 5) * 0.005
			draw_rect(Rect2(i * bw + (40.0 if j % 2 == 0 else 0.0), j * 48.0, bw - 2.0, 46.0), Color(0.045 + k, 0.055 + k, 0.08 + k))

func _draw_menu(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(210, 262), Vector2(420, 524))
	_box(r, UI_BG, UI_LINE, 10, 2)
	var x := r.position.x
	_t(Vector2(x, r.position.y + 54), "MICRO RPG", 40, UI_BLUE, 420, 1)
	_t(Vector2(x, r.position.y + 78), "A dungeon with no bottom. How deep can you go?", 13, UI_DIM, 420, 1)
	var emb := "%d Soul Ember%s" % [et.embers, "" if et.embers == 1 else "s"]
	var opts := [["Singleplayer", "Trial, Hard, Endless", "1"], ["Multiplayer", "host or join by IP", "2"], ["Eternal Talents", emb, "T"], ["Item Catalog", "%d of %d found" % [cat.found.size(), cat.total()], "C"], ["Ranking", "top 10", "R"], ["Options", "video, sound, keys", "O"], ["Help", "controls", "H"], ["Quit", "close the game", "Q"]]
	for i in opts.size():
		var col := UI_RED if i == 7 else (Color(1.0, 0.62, 0.25) if i == 2 else UI_BLUE)
		_btn_text(Rect2(x + 30, r.position.y + 98 + i * 49 + (10 if i >= 2 else 0) + (10 if i == 7 else 0), 360, 42), opts[i][2], opts[i][0], _menu_click.bind(i), i == menu_idx, col, opts[i][1])
	if et.embers > 0: et.ember_icon(Vector2(x + 236, r.position.y + 98 + 2 * 49 + 10 + 21), 7.0)
	_t(Vector2(x, r.end.y - 18), "Mouse, arrows + Enter or the keys   |   ESC goes to Quit", 11, UI_DIM, 420, 1)
	var vline := _version_text()
	if upd.state == Updater.State.CURRENT and upd.note == "": vline += ", up to date"
	_t(Vector2(0, vs.y - 10), vline, 11, UI_DIM, vs.x - 10, 2)
	if upd.note != "": _t(Vector2(10, vs.y - 10), upd.note, 11, UI_GOLD, vs.x - 160)
	elif audio.status != "": _t(Vector2(10, vs.y - 10), audio.status, 11, UI_DIM, vs.x - 160); queue_redraw()

func _menu_click(i: int) -> void:
	menu_idx = i; _exec_menu(i)

static func _size_text(n: int) -> String:
	if n >= 1048576: return "%.1f MB" % (n / 1048576.0)
	return "%d KB" % maxi(1, int(ceil(n / 1024.0)))

# Shown instead of the main menu while Updater.blocks_play(): no run can start
# until the update is installed. Keys: U / Enter update, Q / ESC quit.
func _draw_update(vs: Vector2) -> void:
	_menu_back(vs)
	var S := Updater.State
	var r := Rect2(vs * 0.5 - Vector2(240, 180), Vector2(480, 360))
	var title := "UPDATE REQUIRED"
	if upd.state == S.CHECKING: title = "CHECKING FOR UPDATES"
	elif upd.state == S.FAILED: title = "UPDATE FAILED"
	_panel(r, title, UI_RED if upd.state == S.FAILED else UI_GOLD)
	var x := r.position.x + 28; var w := r.size.x - 56; var y := r.position.y + 72
	var font := ThemeDB.fallback_font
	if upd.state == S.CHECKING:
		_t(Vector2(x, y + 10), "Asking GitHub and GitLab for the newest version.", 14, UI_TEXT, w)
		_t(Vector2(x, y + 34), "This takes a second.", 13, UI_DIM, w)
		_btn_text(Rect2(x, r.end.y - 62, w, 40), "Q", "Quit", get_tree().quit, false, UI_RED)
	elif upd.state in [S.NEEDED, S.FAILED]:
		_t(Vector2(x, y), "MicroRPG %s is out. You have %s." % [upd.new_version(), upd.current_version()], 16, UI_TEXT, w)
		_t(Vector2(x, y + 22), "Update to keep playing and to join friends.", 13, UI_DIM, w)
		var what := "Small code update" if upd.kind == "pack" else "New game build"
		var size := upd.download_size()
		_t(Vector2(x, y + 44), what + (", " + _size_text(size) if size > 0 else ""), 13, UI_BLUE, w)
		var ny := y + 74.0
		if upd.state == S.FAILED:
			draw_multiline_string(font, Vector2(x, ny), upd.error, HORIZONTAL_ALIGNMENT_LEFT, w, 13, 4, UI_RED)
		else:
			var notes: Variant = upd.manifest.get("notes", [])
			if notes is Array:
				for i in mini(notes.size(), 4):
					draw_multiline_string(font, Vector2(x, ny), "* " + str(notes[i]), HORIZONTAL_ALIGNMENT_LEFT, w, 13, 2, UI_TEXT)
					ny += 20.0 * mini(2, 1 + int(font.get_string_size(str(notes[i]), HORIZONTAL_ALIGNMENT_LEFT, -1, 13).x / w))
		var bw := (w - 12.0) * 0.5
		_btn_text(Rect2(x, r.end.y - 62, bw, 40), "U", "Try again" if upd.state == S.FAILED else "Update now", upd.install, true, UI_GREEN)
		_btn_text(Rect2(x + bw + 12, r.end.y - 62, bw, 40), "Q", "Quit", get_tree().quit, false, UI_RED)
	elif upd.state == S.DOWNLOADING:
		_t(Vector2(x, y + 10), "Downloading MicroRPG %s from %s" % [upd.new_version(), upd.from_name], 14, UI_TEXT, w)
		var ratio := float(upd.done_bytes) / float(upd.total_bytes) if upd.total_bytes > 0 else 0.0
		var lbl := _size_text(upd.done_bytes) + (" of " + _size_text(upd.total_bytes) if upd.total_bytes > 0 else "")
		_bar(Rect2(x, y + 34, w, 20), ratio, UI_GREEN, lbl)
		_t(Vector2(x, y + 82), "The file is checked (SHA-256) before it is used.", 12, UI_DIM, w)
	elif upd.state == S.INSTALLING:
		_t(Vector2(x, y + 10), "Installing the new build.", 15, UI_TEXT, w)
		_t(Vector2(x, y + 34), "Type your password in the system prompt.", 13, UI_GOLD, w)
	elif upd.state == S.RESTARTING:
		_t(Vector2(x, y + 10), "Update installed. Restarting MicroRPG.", 15, UI_GREEN, w)
	_t(Vector2(0, vs.y - 10), _version_text(), 11, UI_DIM, vs.x - 10, 2)

func _draw_multi(vs: Vector2) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(260, 262), Vector2(520, 524))
	_panel(r, "MULTIPLAYER")
	var x := r.position.x + 24; var w := r.size.x - 48; var y := r.position.y
	# The name the others see over your hero
	_t(Vector2(x, y + 62), "YOUR HERO'S NAME", 11, UI_DIM)
	_t(Vector2(x, y + 62), "Enter saves" if name_edit else "N or click to change", 11, UI_GOLD if name_edit else UI_DIM, w, 2)
	var nb := Rect2(x, y + 68, w, 38)
	_btn(nb, func(): name_edit = true, name_edit, UI_GOLD)
	_box(nb.grow(-2), Color(0.03, 0.04, 0.07), UI_GOLD if name_edit else UI_LINE, 6, 2 if name_edit else 1)
	var blink := "_" if name_edit and int(Time.get_ticks_msec() / 500) % 2 == 0 else ""
	if hero_name == "" and not name_edit: _t(nb.position + Vector2(12, 25), "Hero (click to give your hero a name)", 15, UI_DIM)
	else: _t(nb.position + Vector2(12, 25), hero_name + blink, 17, Color(1.0, 0.9, 0.55))
	_t(nb.position + Vector2(0, 25), "%d/%d" % [hero_name.length(), Net.NAME_MAX], 11, UI_DIM, nb.size.x - 12, 2)
	if name_edit: queue_redraw()
	_btn_text(Rect2(x, y + 116, w, 46), "1", "Host a game", _multi.bind("HOST"), false, UI_GREEN, "up to 6 heroes, you pick the mode")
	_btn_text(Rect2(x, y + 170, w, 46), "2", "Join by IP", _multi.bind("JOIN"), false, UI_BLUE, "type or paste the address")
	# Where it works
	var ib := Rect2(x, y + 228, w, 78)
	_box(ib, Color(0.12, 0.08, 0.03, 0.85), UI_GOLD, 6)
	_t(ib.position + Vector2(12, 20), "LOCAL NETWORK ONLY", 13, UI_GOLD)
	_t(ib.position + Vector2(12, 41), "Works in the same house or on a virtual LAN like Radmin VPN or ZeroTier.", 12, UI_TEXT, w - 24)
	_t(ib.position + Vector2(12, 61), "The host needs UDP port 7777 open in the firewall.", 12, Color(1.0, 0.72, 0.45), w - 24)
	# The addresses of this PC, to send to friends
	_t(Vector2(x, y + 328), "YOUR ADDRESS FOR FRIENDS (when you host)", 11, UI_DIM)
	var adr := _my_addresses()
	if adr.is_empty(): _t(Vector2(x, y + 354), "No network found on this PC", 13, UI_RED)
	for i in adr.size():
		var ay := y + 336 + i * 36
		_box(Rect2(x, ay, w - 104, 30), UI_CARD, UI_LINE, 5)
		_t(Vector2(x + 10, ay + 20), str(adr[i][0]), 15, UI_TEXT)
		_t(Vector2(x + 10, ay + 20), str(adr[i][1]), 11, UI_BLUE, w - 124, 2)
		var copied: bool = _copied_ip == adr[i][0] and Time.get_ticks_msec() - _copied_t < 1500
		_btn_text(Rect2(x + w - 96, ay, 96, 30), "C" if i == 0 else "", "Copied" if copied else "Copy", _copy_ip.bind(str(adr[i][0])), copied, UI_GREEN)
		if copied: queue_redraw()
	_btn_text(Rect2(x, r.end.y - 62, w, 36), "ESC", "Back", func(): _end_name_edit(); screen = "MENU", false, UI_RED)
	_t(Vector2(r.position.x, r.end.y - 10), "Each hero brings their own Eternal Talents", 11, UI_DIM, r.size.x, 1)

var _addr_cache: Array = []
var _addr_t := -99999
## IPv4 addresses of this PC a friend can reach, VPNs first: [[ip, label], ...] (3 at most)
func _my_addresses() -> Array:
	if Time.get_ticks_msec() - _addr_t < 5000: return _addr_cache
	_addr_t = Time.get_ticks_msec()
	var out: Array = []
	for itf in IP.get_local_interfaces():
		var nm := (str(itf.get("name", "")) + " " + str(itf.get("friendly", ""))).to_lower()
		if nm.begins_with("lo") or nm.contains("loopback") or nm.contains("docker") or nm.contains("veth") or nm.contains("virbr") or nm.contains("podman") or nm.begins_with("br-"): continue
		for a in itf.get("addresses", []):
			var ip := str(a)
			if ip.contains(":") or ip.begins_with("127.") or ip.begins_with("169.254."): continue
			var lbl := "LAN"
			if nm.begins_with("zt") or nm.contains("zerotier"): lbl = "ZeroTier"
			elif nm.contains("radmin") or ip.begins_with("26."): lbl = "Radmin VPN"
			elif nm.contains("hamachi") or nm.begins_with("ham"): lbl = "Hamachi"
			elif nm.contains("tailscale"): lbl = "Tailscale"
			out.append([ip, lbl])
	out.sort_custom(func(a, b): return a[1] != "LAN" and b[1] == "LAN")
	_addr_cache = out.slice(0, 3)
	return _addr_cache

func _copy_ip(ip: String) -> void:
	if ip == "": return
	DisplayServer.clipboard_set(ip)
	_copied_ip = ip; _copied_t = Time.get_ticks_msec()
	queue_redraw()

## Ctrl+V or the Paste button: takes the first address in the clipboard, without spaces, links or ports words
func _paste_ip() -> void:
	var out := clean_addr(DisplayServer.clipboard_get())
	if out == "": join_error = "The clipboard has no address. Copy the host's IP first"
	else: join_ip = out.substr(0, 40); join_error = ""
	queue_redraw()

static func clean_addr(text: String) -> String:
	var s := text.strip_edges()
	for pre in ["https://", "http://", "udp://", "enet://"]: s = s.trim_prefix(pre)
	s = s.split("\n")[0].strip_edges().split(" ")[0].split("/")[0]
	var out := ""
	for ch in s:
		if ch.is_valid_int() or ch in [".", "-", ":"] or ch.is_valid_identifier(): out += ch
	return out.substr(0, 40)

# Connects first: the host then lists the heroes it saved for us (HEROES) or we pick a class for a new one
func _join_go() -> void:
	join_ip = join_ip.strip_edges()
	if join_ip == "": join_error = "Type or paste the host's address first"; return
	var f := FileAccess.open("user://last_ip.txt", FileAccess.WRITE)
	if f: f.store_string(join_ip); f.close()
	var ip := join_ip
	var port := Net.DEFAULT_PORT
	if ip.count(":") == 1 and ip.get_slice(":", 1).is_valid_int(): # "26.1.2.3:7777"
		port = clampi(int(ip.get_slice(":", 1)), 1, 65535); ip = ip.get_slice(":", 0)
	if name_edit: _end_name_edit()
	net.my_ranks = et.ranks.duplicate() # the host adds our Eternal Talents to the hero
	net.my_id = player_id
	if net.join(ip, port, "") != OK:
		join_error = "Could not connect to %s" % ip; return
	join_error = ""; pending_mode = "JOIN"; screen = "HEROES"

const MODE_INFO := {
	"TRIAL": ["Floors 1 to 50", "Reach floor 50 and the run is won. Rarely (3%) Hell opens past 50 and you must cross floors 51 to 59 to finish.", "Clear it: 1 Soul Ember", ""],
	"HARD": ["Floors 1 to 100", "Half of the deep stretches turn into Hell, from floor 51 on. Bosses of the abyss, brutal demons, the richest loot.", "Clear it: 3 Soul Embers", "Recommended: do not go alone"],
	"ENDLESS": ["No last floor", "The dungeon never ends. Hell can open deep down (3%). From floor 100 you may ascend and start over stronger.", "Climb the ranking forever", "Recommended: do not go alone"],
}
func _draw_mode(vs: Vector2) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(380, 230), Vector2(760, 460))
	_panel(r, "CHOOSE THE MODE" + ("" if pending_mode == "SOLO" else "  (you host)"))
	var keys := ["TRIAL", "HARD", "ENDLESS"]
	var cols := [UI_GREEN, UI_RED, UI_VIOLET]
	var cw := 234.0
	var mp := get_local_mouse_position()
	for i in 3:
		var k: String = keys[i]
		var info: Array = MODE_INFO[k]
		var b := Rect2(r.position.x + 20 + i * (cw + 9), r.position.y + 52, cw, 334)
		var col: Color = cols[i]
		var hot := b.has_point(mp)
		_btn(b, _pick_mode.bind(k), hot, col)
		_key(b.position + Vector2(12, 12), str(i + 1))
		_t(b.position + Vector2(0, 50), World.MODES[k]["name"].to_upper(), 26, col, cw, 1)
		_t(b.position + Vector2(0, 74), info[0], 14, UI_TEXT, cw, 1)
		draw_line(b.position + Vector2(24, 90), b.position + Vector2(cw - 24, 90), col.darkened(0.4), 1.0)
		draw_multiline_string(ThemeDB.fallback_font, b.position + Vector2(16, 116), info[1], HORIZONTAL_ALIGNMENT_LEFT, cw - 32, 13, 7, UI_TEXT)
		_box(Rect2(b.position + Vector2(14, 246), Vector2(cw - 28, 30)), Color(0.12, 0.07, 0.03, 0.8), Color(1.0, 0.62, 0.25), 6)
		if k != "ENDLESS": et.ember_icon(b.position + Vector2(30, 261), 6.0)
		_t(b.position + Vector2(14, 266), info[2], 13, Color(1.0, 0.78, 0.4), cw - 28, 1)
		if info[3] != "":
			_t(b.position + Vector2(0, 302), info[3], 12, UI_GOLD, cw, 1)
			_t(b.position + Vector2(0, 320), "bring a tank and a healer", 11, UI_DIM, cw, 1)
		else:
			_t(b.position + Vector2(0, 310), "good for a first run", 12, UI_GREEN, cw, 1)
	_t(Vector2(r.position.x, r.end.y - 40), "Bosses on floors ending in 9 may drop a Soul Ember (1%, very rare)", 12, Color(1.0, 0.72, 0.3), 760, 1)
	_t(Vector2(r.position.x, r.end.y - 16), "Keys 1 to 3 or click   |   ESC back", 12, UI_DIM, 760, 1)

func _draw_options(vs: Vector2) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(210, 200), Vector2(420, 400))
	_panel(r, "OPTIONS")
	var opts := [["VSync", "ON" if vsync_on else "OFF"], ["Graphics", _gfx_name()], ["Door key", OS.get_keycode_string(door_key)], ["Music", _vol_name(audio.music_vol)], ["Sounds", _vol_name(audio.sound_vol)], ["Back", ""]]
	for i in opts.size():
		var cb := func(): opt_idx = i; _option(i)
		_btn_text(Rect2(r.position.x + 30, r.position.y + 56 + i * 48 + (12 if i == 5 else 0), 360, 40), "ESC" if i == 5 else str(i + 1), opts[i][0], cb, i == opt_idx, UI_RED if i == 5 else UI_BLUE, opts[i][1])
	_t(Vector2(r.position.x, r.end.y - 16), "Enter changes, left and right set the volume", 12, UI_DIM, 420, 1)

func _victory_act(a: String) -> void:
	match a:
		"talents": _pause_act("menu"); et.open()
		"menu": _pause_act("menu")
		"quit": _pause_act("quit")
		"stay": victory_hidden = true
	queue_redraw()

func _draw_victory(vs: Vector2) -> void:
	et.toast = {} # the card shows the prize, no second notice behind it
	draw_rect(Rect2(Vector2.ZERO, vs), Color(0.02, 0.03, 0.06, 0.6))
	var t := Time.get_ticks_msec() / 1000.0
	var r := Rect2(vs * 0.5 - Vector2(250, 190), Vector2(500, 380))
	var gold := Color(1.0, 0.82, 0.35)
	_glow(r.get_center(), 260.0, Color(1.0, 0.7, 0.25, 0.10 + sin(t * 2.0) * 0.03))
	_box(r, UI_BG, gold, 12, 3)
	var x := r.position.x; var y := r.position.y
	var hard := world.mode == "HARD"
	_t(Vector2(x, y + 50), "HARD CONQUERED" if hard else "TRIAL COMPLETE", 32, gold, 500, 1)
	_t(Vector2(x, y + 82), "You did it. Be happy!", 18, UI_GREEN, 500, 1)
	var line := "Floors 1 to %d, all of them" % world.floor_num
	if world.is_hell(51): line = "Floors 1 to %d, through the fire of Hell" % world.floor_num
	_t(Vector2(x, y + 110), line, 14, UI_TEXT, 500, 1)
	if world.players.has(net.my_pid):
		var me: Dictionary = world.players[net.my_pid]
		_t(Vector2(x, y + 134), "%s LV %d   |   %s kills   |   %d bosses   |   %s G" % [me["cls"], int(me["lv"]), _short(int(me.get("kills", 0))), int(me.get("boss_kills", 0)), _short(int(me["gold"]))], 13, UI_DIM, 500, 1)
	var pay: int = World.MODE_PAY.get(world.mode, 0)
	var pr := Rect2(x + 60, y + 158, 380, 64)
	_box(pr, Color(0.14, 0.07, 0.02, 0.9), Color(1.0, 0.62, 0.25), 8, 2)
	et.ember_icon(pr.position + Vector2(36, 32), 14.0 + sin(t * 4.0) * 1.5)
	_t(pr.position + Vector2(66, 28), "+%d SOUL EMBER%s" % [pay, "S" if pay > 1 else ""], 20, Color(1.0, 0.72, 0.3))
	_t(pr.position + Vector2(66, 50), "You have %d now. Spend them in Eternal Talents" % et.embers, 11, Color(1.0, 0.9, 0.75), 306)
	_btn_text(Rect2(x + 24, y + 238, 452, 38), "T", "Eternal Talents", _victory_act.bind("talents"), true, Color(1.0, 0.62, 0.25))
	_btn_text(Rect2(x + 24, y + 284, 222, 38), "M", "Main menu", _victory_act.bind("menu"), false, UI_BLUE)
	_btn_text(Rect2(x + 254, y + 284, 222, 38), "Q", "Quit game", _victory_act.bind("quit"), false, UI_RED)
	_t(Vector2(x, r.end.y - 18), "ESC stays to look around   |   the save keeps this victory", 11, UI_DIM, 500, 1)
	queue_redraw()

func _draw_slots(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(230, 160), Vector2(460, 320))
	_panel(r, "CHOOSE A SAVE")
	for s in range(1, 4):
		var meta := SaveMgr.get_slot_meta(s)
		var b := Rect2(r.position.x + 20, r.position.y + 52 + (s - 1) * 72, 420, 64)
		_btn(b, _pick_slot.bind(s))
		_key(b.position + Vector2(12, 23), str(s))
		if meta.is_empty():
			_t(b.position + Vector2(58, 37), "New adventure", 16, UI_DIM)
		else:
			_t(b.position + Vector2(58, 28), "%s   LV %d" % [meta["cls"], int(meta["lv"])], 16, CLS_COL.get(meta["cls"], UI_TEXT))
			var mname: String = World.MODES.get(meta.get("mode", "ENDLESS"), World.MODES["ENDLESS"])["name"]
			if meta.get("won", false):
				_t(b.position + Vector2(58, 49), "%s CLEARED, floor %d   (pick it for a new run)" % [mname, int(meta["floor"])], 13, UI_GOLD)
			else:
				var goal := int(meta.get("goal", 0))
				_t(b.position + Vector2(58, 49), "%s, floor %d%s, %s" % [mname, int(meta["floor"]), (" of %d" % goal) if goal > 0 else "", meta["biome"]], 13, UI_TEXT)
			_t(b.position + Vector2(0, 28), "%s G" % _short(int(meta["gold"])), 14, UI_GOLD, 404, 2)
	_t(Vector2(r.position.x, r.end.y - 18), "An empty slot asks for the mode   |   Shift + 1, 2, 3 deletes   |   ESC back", 12, UI_DIM, 460, 1)

# Host: 3 multiplayer saves, each keeps the world, the host's hero and every friend's hero
func _draw_mp_slots(vs: Vector2) -> void:
	_menu_back(vs)
	if mp_metas.size() < SaveMgr.MAX_SLOTS: _read_mp_metas()
	var r := Rect2(vs * 0.5 - Vector2(290, 206), Vector2(580, 412))
	_panel(r, "HOST A GAME", UI_GREEN)
	_t(Vector2(r.position.x, r.position.y + 32), "multiplayer saves", 12, UI_DIM, r.size.x - 24, 2)
	for s in range(1, SaveMgr.MAX_SLOTS + 1):
		var meta: Dictionary = mp_metas[s - 1]
		var b := Rect2(r.position.x + 20, r.position.y + 52 + (s - 1) * 100, 540, 92)
		_btn(b, _pick_mp_slot.bind(s), false, UI_GREEN)
		_key(b.position + Vector2(12, 37), str(s))
		var x := b.position.x + 58
		if meta.is_empty():
			_t(Vector2(x, b.position.y + 40), "New game with friends", 16, UI_DIM)
			_t(Vector2(x, b.position.y + 62), "Pick the mode. Every friend who joins is saved here too", 12, UI_DIM)
			continue
		var cls := str(meta.get("cls", "Warrior"))
		_t(Vector2(x, b.position.y + 26), "%s   %s LV %d" % [meta.get("name", "Host"), cls, int(meta.get("lv", 1))], 16, CLS_COL.get(cls, UI_TEXT))
		_t(b.position + Vector2(0, 26), "%s G" % _short(int(meta.get("gold", 0))), 14, UI_GOLD, b.size.x - 16, 2)
		var mname: String = World.MODES.get(meta.get("mode", "ENDLESS"), World.MODES["ENDLESS"])["name"]
		if meta.get("won", false):
			_t(Vector2(x, b.position.y + 48), "%s CLEARED, floor %d   (pick it for a new game)" % [mname, int(meta.get("floor", 1))], 13, UI_GOLD)
		else:
			var goal := int(meta.get("goal", 0))
			_t(Vector2(x, b.position.y + 48), "%s, floor %d%s, %s" % [mname, int(meta.get("floor", 1)), (" of %d" % goal) if goal > 0 else "", meta.get("biome", "")], 13, UI_TEXT)
		var fr: Array = meta.get("friends", []) if meta.get("friends", []) is Array else []
		if fr.is_empty():
			_t(Vector2(x, b.position.y + 72), "No friends saved yet", 12, UI_DIM)
			continue
		var names := PackedStringArray()
		for f in fr.slice(0, 3): names.append("%s %s %d" % [f[0], f[1], int(f[2])])
		var more := (",  +%d more" % (fr.size() - 3)) if fr.size() > 3 else ""
		_t(Vector2(x, b.position.y + 72), "Friends   " + ",  ".join(names) + more, 12, UI_GREEN)
	if mp_error != "": _t(Vector2(r.position.x, r.end.y - 40), mp_error, 13, UI_RED, r.size.x, 1)
	_t(Vector2(r.position.x, r.end.y - 16), "A saved game opens with its friends' heroes   |   Shift + 1, 2, 3 deletes   |   ESC back", 12, UI_DIM, r.size.x, 1)

# Guest: the heroes this host kept for us, or a new one
func _draw_heroes(vs: Vector2) -> void:
	_menu_back(vs)
	var n := net.offers.size() if net.offers_in else 0
	var h := 206.0 + n * 58.0 if net.offers_in else 200.0
	var r := Rect2(vs * 0.5 - Vector2(280, h * 0.5), Vector2(560, h))
	_panel(r, "JOIN A GAME", UI_GREEN)
	var x := r.position.x + 24; var w := r.size.x - 48; var y := r.position.y
	if not net.offers_in:
		var dots := ".".repeat(1 + int(Time.get_ticks_msec() / 400) % 3)
		_t(Vector2(x, y + 84), "Connecting to %s%s" % [join_ip, dots], 16, UI_TEXT, w, 1)
		_t(Vector2(x, y + 110), "Then you continue a hero this host saved, or make a new one", 12, UI_DIM, w, 1)
		_btn_text(Rect2(x, r.end.y - 56, w, 36), "ESC", "Cancel", _heroes_back, false, UI_RED)
		queue_redraw(); return
	_t(Vector2(x, y + 64), "This host saved %d hero%s of yours. Continue or start from zero." % [n, "" if n == 1 else "es"], 13, UI_TEXT, w)
	for i in n:
		var o: Dictionary = net.offers[i]
		var cls := str(o.get("cls", "Warrior"))
		var col: Color = CLS_COL.get(cls, UI_TEXT)
		var b := Rect2(x, y + 76 + i * 58, w, 52)
		_btn(b, _continue_hero.bind(i), false, col)
		_key(b.position + Vector2(10, 17), str(i + 1))
		_draw_doll(cls, world._default_gear(cls), b.position + Vector2(66, 26), 34.0)
		_t(b.position + Vector2(94, 23), "%s   %s LV %d" % [o.get("name", "?"), cls, int(o.get("lv", 1))], 16, col)
		_t(b.position + Vector2(94, 42), "Best floor %d" % int(o.get("fl", 1)), 12, UI_DIM)
		_t(b.position + Vector2(0, 23), "%s G" % _short(int(o.get("gold", 0))), 14, UI_GOLD, w - 14, 2)
		_t(b.position + Vector2(0, 42), "Continue", 12, UI_GREEN, w - 14, 2)
	_btn_text(Rect2(x, y + 84 + n * 58, w, 42), "N", "New hero", _heroes_new, false, UI_BLUE, "from zero, the saved ones stay")
	_btn_text(Rect2(x, r.end.y - 52, w, 36), "ESC", "Leave", _heroes_back, false, UI_RED)

func _heroes_new() -> void:
	pending_mode = "JOIN"; screen = "CLASS"

func _heroes_back() -> void:
	net.stop_session(); screen = "JOIN"

func _draw_class_select(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(386, 276), Vector2(772, 552))
	_panel(r, "CHOOSE YOUR CLASS")
	for i in CLASS_LIST.size():
		var cname: String = CLASS_LIST[i]
		var c: Dictionary = World.CLASSES[cname]
		var b := Rect2(r.position.x + 16 + (i % 2) * 374, r.position.y + 48 + int(i / 2) * 113, 366, 106)
		var col: Color = CLS_COL[cname]
		_btn(b, _start_with_class.bind(cname), false, col)
		_box(Rect2(b.position + Vector2(10, 10), Vector2(44, 44)), col.darkened(0.45), col, 8, 2)
		_draw_doll(cname, world._default_gear(cname), b.position + Vector2(32, 31), 44.0)
		_key(b.position + Vector2(16, 70), str(i + 1))
		_t(b.position + Vector2(66, 27), cname, 17, col)
		_t(b.position + Vector2(0, 26), "%s, %s" % [World.ROLES.get(cname, "DAMAGE"), "ranged" if c["ranged"] else "melee"], 11, _role_col(cname), 354, 2)
		_t(b.position + Vector2(66, 47), "E  %s" % c["skill"], 12, UI_BLUE)
		_t(b.position + Vector2(206, 47), "F  %s" % World.ULTS[cname], 12, UI_GOLD)
		var st := [["Life", c["hp"] / 24.0, Color(0.25, 0.75, 0.38)], ["Fury", 1.0, Color(1.0, 0.40, 0.12)] if cname in World.FURY else ["Mana", c["mp"] / 26.0, Color(0.25, 0.50, 0.95)], ["Attack", c["atk"] / 4.0, Color(0.92, 0.40, 0.35)], ["Defense", c["def"] / 2.0, Color(0.62, 0.66, 0.75)], ["Speed", (c["spd"] - 3.0) / 1.3, Color(0.45, 0.85, 0.90)], ["Crit", c["crit"] / 0.28, UI_GOLD]]
		for k in st.size():
			var sp := b.position + Vector2(66 + (k % 2) * 146, 58 + int(k / 2) * 15)
			_t(sp + Vector2(0, 9), st[k][0], 10, UI_DIM)
			_bar(Rect2(sp + Vector2(46, 2), Vector2(86, 7)), st[k][1], st[k][2])
	var foot := "Click or keys 1 to 8   |   ESC back   |   deep floors want a tank and a healer"
	var fcol := UI_DIM
	var special := "Warrior, Rogue and Ranger burn FURY: it fills only by hitting, and their spells hit 2.6 times as hard"
	for i in CLASS_LIST.size(): # hovering a class shows its spells of keys 1 to 5
		var hb := Rect2(r.position.x + 16 + (i % 2) * 374, r.position.y + 48 + int(i / 2) * 113, 366, 106)
		if hb.has_point(get_local_mouse_position()):
			var sl: Array = Spells.of(CLASS_LIST[i])
			var parts: Array = []
			for k in Spells.N: parts.append("%s %d" % [sl[k][0], Spells.LEVELS[k]])
			foot = "Spells by level   " + ",  ".join(parts)
			fcol = UI_BLUE
			special = "%s   %s" % World.PASSIVES[CLASS_LIST[i]]
	_t(Vector2(r.position.x, r.end.y - 32), special, 12, UI_GOLD, 772, 1)
	_t(Vector2(r.position.x, r.end.y - 13), foot, 12, fcol, 772, 1)

func _draw_help(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(330, 272), Vector2(660, 544))
	_panel(r, "HELP")
	var keys := [["WASD", "Move"], ["CLICK", "Attack where the mouse points"], ["E", "Class skill (or right click)"], ["1 to 5", "Spells, learned at levels 3, 6, 10, 16, 24"], ["F", "Ultimate, when full"], ["DOOR", "Open or close a door (R, set in menu)"], ["SHIFT", "Dash, also crosses lava"], ["WHEEL", "Zoom in or out"], ["Q", "Drink potion"], ["T", "Talents"], ["I", "Inventory"], ["M", "Map"], ["C", "Item catalog"], ["TAB", "Stats and party"], ["F5-F7", "Call your party"]]
	for i in keys.size():
		var p := r.position + Vector2(28 + (i % 2) * 310, 60 + int(i / 2) * 28)
		_key(p, keys[i][0], 56)
		_t(p + Vector2(68, 14), keys[i][1], 13)
	var y := r.position.y + 270
	for l in [["Trial ends at floor 50, Hard at 100, Endless never. Cleared runs pay Soul Embers.", Color(1.0, 0.72, 0.3)], ["Kill enough enemies to open the stairs. The deeper the floor, the bigger the map.", UI_TEXT], ["Floors get larger forever. Cracked walls hide vaults, hit them.", UI_TEXT], ["A boss waits on floors that end in 5 or 9. Every 10 there is a sanctuary with a shop.", UI_GREEN], ["Below floor 25, wake the runes and slay their wardens to open the stairs.", UI_BLUE], ["Violet altars start a trial: the deeper, the more waves and prizes.", UI_VIOLET], ["A fallen ally rises if you stand next to them for 2.5 seconds.", UI_GREEN], ["Below floor 30 the Reaper comes for the slow. Below 40, portals link far rooms.", UI_VIOLET], ["In the deep, potions and life steal fade. Bring a tank and a healer.", UI_RED], ["Deep bosses: tanks block the CRUSH beam, healers cure DOOM, all share the gold circle.", UI_RED], ["Gear is rare. From Legendary up it has a power, see the item catalog.", UI_GOLD], ["Solo and hosted games (friends' heroes too) save on every new floor. Credits: AUDIO_CREDITS.md", UI_DIM]]:
		_t(Vector2(r.position.x + 28, y), l[0], 13, l[1]); y += 21
	_t(Vector2(r.position.x, r.end.y - 16), "ESC, H or Enter to go back", 12, UI_DIM, 660, 1)

func _pause_act(a: String) -> void:
	match a:
		"resume": pause_open = false; net.paused = false
		"help": help_return = "PLAY"; screen = "HELP"; net.paused = net.is_offline()
		"catalog": cat.open("PLAY")
		"vsync": vsync_on = not vsync_on; _apply_vsync(); _save_settings()
		"gfx": _cycle_gfx()
		"music", "sound": _set_volume(a)
		"save":
			if net.is_offline():
				SaveMgr.save_slot(net.active_slot, world, net.my_pid)
				status_msg = "Saved Slot %d!" % net.active_slot
			elif net.is_host and net.mp_slot > 0 and net.save_mp():
				status_msg = "Saved Slot %d!" % net.mp_slot
		"restart":
			if net.is_offline():
				pause_open = false
				_retry()
				status_msg = "Slot %d (New Run)" % net.active_slot
		"menu":
			upd.check_if_stale()
			net.stop_session(); screen = "MENU"; pause_open = false; inv_open = false; map_open = false; talent_open = false; _last_hp = -1; _last_lv = -1; shake_t = 0.0
		"quit": # solo runs are saved by stop_session, then the window closes
			net.stop_session(); get_tree().quit()

func _draw_pause(vs: Vector2, _font: Font) -> void:
	var opts := [["ESC", "Resume", "resume", ""], ["H", "Help", "help", ""], ["C", "Item catalog", "catalog", "%d of %d" % [cat.found.size(), cat.total()]], ["V", "VSync", "vsync", "ON" if vsync_on else "OFF"], ["G", "Graphics", "gfx", _gfx_name()], ["N", "Music", "music", _vol_name(audio.music_vol)], ["B", "Sounds", "sound", _vol_name(audio.sound_vol)]]
	var mp_save := net.is_host and not net.is_offline() and net.mp_slot > 0
	if net.is_offline():
		opts.append(["S", "Save", "save", status_msg if status_msg.begins_with("Saved") else "slot %d" % net.active_slot])
		opts.append(["R", "New run", "restart", "same class"])
	elif mp_save:
		opts.append(["S", "Save", "save", status_msg if status_msg.begins_with("Saved") else "you and the friends"])
	opts.append(["M", "Main menu", "menu", "saves first" if mp_save else ""])
	opts.append(["Q", "Quit game", "quit", "saves first" if net.is_offline() or mp_save else ""])
	var step := minf(46.0, (vs.y - 90.0) / opts.size())
	var h := 64.0 + opts.size() * step
	var r := Rect2(vs * 0.5 - Vector2(170, h * 0.5), Vector2(340, h))
	_panel(r, "PAUSED" if net.is_offline() else "MENU (the game goes on)", UI_GOLD, 0.6)
	for i in opts.size():
		_btn_text(Rect2(r.position.x + 20, r.position.y + 48 + i * step, 300, step - 5.0), opts[i][0], opts[i][1], _pause_act.bind(opts[i][2]), false, UI_RED if opts[i][2] in ["menu", "restart", "quit"] else UI_BLUE, opts[i][3])

func _retry() -> void:
	if not net.is_offline(): return
	net.my_ranks = et.ranks.duplicate()
	var m := world.mode if world.mode in World.MODES else run_mode
	victory_hidden = false
	net.start_solo(randi() % 99999, selected_class, net.active_slot, m)

func _draw_dead(vs: Vector2, _font: Font) -> void:
	var me: Dictionary = world.players[net.my_pid]
	draw_rect(Rect2(Vector2.ZERO, vs), Color(0.12, 0.02, 0.03, 0.55))
	var r := Rect2(vs * 0.5 - Vector2(190, 115), Vector2(380, 230))
	_box(r, UI_BG, UI_RED, 10, 2)
	var x := r.position.x; var y := r.position.y
	_t(Vector2(x, y + 46), "YOU FELL", 30, UI_RED, 380, 1)
	_t(Vector2(x, y + 76), "Floor %d, %s" % [world.floor_num, world.biome_name()], 15, UI_TEXT, 380, 1)
	_t(Vector2(x, y + 98), "%s LV %d   |   best floor %d" % [me["cls"], int(me["lv"]), int(me.get("best_fl", world.floor_num))], 13, UI_DIM, 380, 1)
	if dead_rank > 0: _t(Vector2(x, y + 122), "Number %d of the Top 10!" % dead_rank, 14, UI_GOLD, 380, 1)
	if net.is_offline():
		_btn_text(Rect2(x + 20, y + 172, 110, 40), "R", "Again", _retry, false, UI_GREEN)
		_btn_text(Rect2(x + 135, y + 172, 110, 40), "M", "Menu", _pause_act.bind("menu"), false, UI_BLUE)
		_btn_text(Rect2(x + 250, y + 172, 110, 40), "Q", "Quit", _pause_act.bind("quit"), false, UI_RED)
	else:
		_bar(Rect2(x + 40, y + 160, 300, 14), float(me.get("rev_t", 0.0)) / 2.5, UI_GREEN)
		_t(Vector2(x, y + 196), "An ally next to you for 2.5 s brings you back", 13, UI_GOLD, 380, 1)

func _next_trophy() -> String:
	for m in World.MILESTONES:
		if m > world.floor_num: return str(m)
	return "none"

func _draw_tab_panel(vs: Vector2, _font: Font) -> void:
	var r := Rect2(vs.x * 0.5 - 300, 84, 600, 196 + world.players.size() * 30)
	_panel(r, "FLOOR %d   %s" % [world.floor_num, world.biome_name()])
	_t(r.position + Vector2(0, 32), "%d FPS" % Engine.get_frames_per_second(), 12, UI_DIM, 522, 2)
	var x := r.position.x + 20; var y := r.position.y + 62
	_t(Vector2(x, y), "Map %d x %d    Enemies left %d    Sanctuary on floor %d    Next trophy floor %s" % [world.w, world.h, world.enemies_left(), (int(world.floor_num / 10) + 1) * 10, _next_trophy()], 12, UI_DIM)
	if world.players.has(net.my_pid):
		var me: Dictionary = world.players[net.my_pid]
		var tiles := [["ATTACK", _short(int(me["atk"]))], ["DEFENSE", _short(int(me["def"]))], ["SPEED", "%.1f" % me["spd"]], ["CRIT", "%d%%" % int(float(me["crit"]) * 100)], ["SIGHT", str(int(me["vis"]))], ["XP", "%d%%" % int(100.0 * float(me["xp"]) / maxf(1.0, world.xp_for_next(me["lv"])))], ["RELICS", str(int(me.get("relics", 0)))], ["TROPHY", str(me.get("ms", []).size())]]
		for i in tiles.size():
			var b := Rect2(x + i * 72, y + 12, 66, 44)
			_box(b, UI_CARD, UI_LINE)
			_t(b.position + Vector2(0, 16), tiles[i][0], 10, UI_DIM, 66, 1)
			_t(b.position + Vector2(0, 36), tiles[i][1], 16, UI_TEXT, 66, 1)
	y += 82
	_t(Vector2(x, y), "PARTY", 13, UI_BLUE); y += 8
	for pid in world.players.keys():
		var p: Dictionary = world.players[pid]
		_t(Vector2(x, y + 17), str(p["name"]).substr(0, 12), 13, CLS_COL.get(p["cls"], UI_TEXT) if p["alive"] else UI_DIM)
		_t(Vector2(x + 110, y + 17), "%s LV %d" % [p["cls"], int(p["lv"])], 12)
		_t(Vector2(x + 230, y + 17), World.ROLES.get(p["cls"], "DAMAGE"), 11, _role_col(p["cls"]))
		_bar(Rect2(x + 310, y + 5, 130, 14), float(p["hp"]) / maxf(1.0, float(p["max_hp"])), _hp_col(float(p["hp"]) / maxf(1.0, float(p["max_hp"]))), "%s" % _short(int(p["hp"])) if p["alive"] else "DOWN")
		_t(Vector2(x, y + 17), "%s G" % _short(int(p["gold"])), 12, UI_GOLD, 500, 2)
		y += 30

func _draw_talents(vs: Vector2, _font: Font) -> void:
	if not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	var pts := int(me.get("tp", 0))
	var r := Rect2(vs * 0.5 - Vector2(240, 180), Vector2(480, 360))
	_panel(r, "TALENTS", UI_GOLD, 0.45)
	_t(r.position + Vector2(0, 32), "%d to spend" % pts, 15, UI_GOLD if pts > 0 else UI_DIM, 460, 2)
	var rows := [["Might", "t_might", "+1 attack and +2% crit", UI_RED], ["Fortitude", "t_fort", "+5 life and +1 defense", UI_GREEN], ["Arcana", "t_arc", "+3 mana or fury gain, +5% life steal every 5", UI_BLUE], ["Scouting", "t_scout", "+speed, +5% XP and gold, +sight every 5", UI_GOLD]]
	for i in 4:
		var b := Rect2(r.position.x + 20, r.position.y + 52 + i * 66, 440, 58)
		var n := int(me.get(rows[i][1], 0))
		_btn(b, net.send_talent.bind(i + 1), false, rows[i][3])
		_key(b.position + Vector2(12, 20), str(i + 1))
		_t(b.position + Vector2(58, 24), rows[i][0], 16, rows[i][3])
		_t(b.position + Vector2(58, 42), rows[i][2], 12, UI_DIM)
		_t(b.position + Vector2(0, 28), str(n), 18, UI_TEXT, 426, 2)
		for k in 5: draw_rect(Rect2(b.position + Vector2(338 + k * 18, 40), Vector2(14, 6)), rows[i][3] if k < (n % 5 if n % 5 != 0 or n == 0 else 5) else Color(0, 0, 0, 0.5))
	_t(Vector2(r.position.x, r.end.y - 16), "Click or keys 1 to 4   |   T or ESC closes", 12, UI_DIM, 480, 1)

func _inv_click(i: int) -> void:
	if inv_sel == i: net.send_equip(i)
	else: inv_sel = i

func _inv_do(a: String) -> void:
	match a:
		"catalog":
			if world.players.has(net.my_pid):
				var inv: Array = world.players[net.my_pid]["inv"]
				var it: Dictionary = inv[inv_sel] if inv_sel < inv.size() else world.players[net.my_pid]["gear"]["weapon"]
				cat.page = 0; cat.sel = Vector2i(Items.tier_of(it), maxi(0, Items.KINDS.find(Items.kind_of(it))))
			cat.open("PLAY")
		"equip": net.send_equip(inv_sel)
		"sell": net.send_inv("sell", inv_sel)
		"junk", "sort": net.send_inv(a); inv_sel = 0

func _draw_inventory(vs: Vector2, _font: Font) -> void:
	if not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	var r := Rect2(vs * 0.5 - Vector2(380, 272), Vector2(760, 544))
	_panel(r, "INVENTORY   %d / %d" % [me["inv"].size(), World.BAG_SIZE], UI_BLUE, 0.45)
	_t(r.position + Vector2(0, 32), "%s G" % _short(int(me["gold"])), 16, UI_GOLD, 740, 2)
	var x := r.position.x + 20; var y := r.position.y + 48
	var g: Dictionary = me["gear"]
	var si := 0
	for sk in Items.SLOTS:
		var gi: Dictionary = g.get(sk, {}); var col := _rarity_col(str(gi.get("r", "Common")))
		var empty := int(gi.get("v", 0)) == 0 and str(gi.get("name", "Empty")) == "Empty"
		var b := Rect2(x + (si % 4) * 181, y + int(si / 4) * 58, 175, 53)
		_box(b, UI_CARD if not empty else Color(0.05, 0.06, 0.09, 0.9), col if not empty else UI_LINE, 6, 2 if not empty else 1)
		if not empty: cat.item_icon(b.position + Vector2(5, 15), 34, gi)
		_t(b.position + Vector2(44, 14), str(Items.SLOT_NAME[sk]).to_upper(), 9, UI_DIM)
		if not empty: _t(b.position + Vector2(0, 14), str(gi["r"]), 9, col, 168, 2)
		_t(b.position + Vector2(44, 32), "Empty" if empty else _item_line(gi), 12, UI_DIM if empty else col, 128)
		_t(b.position + Vector2(44, 46), _mods_text(gi), 9, UI_DIM, 128)
		si += 1
	y += 120
	var inv: Array = me["inv"]
	inv_sel = clampi(inv_sel, 0, maxi(0, inv.size() - 1))
	for i in maxi(inv.size(), World.BAG_SIZE):
		var b := Rect2(x + (364.0 if i >= 10 else 0.0), y + (i % 10) * 25, 356, 23)
		if i >= inv.size():
			_box(b, Color(0.04, 0.05, 0.08, 0.7), Color(0, 0, 0, 0), 4)
			continue
		var it: Dictionary = inv[i]; var col := _rarity_col(str(it["r"]))
		_btn(b, _inv_click.bind(i), i == inv_sel, col)
		draw_rect(Rect2(b.position + Vector2(2, 4), Vector2(4, 16)), col)
		if i < 9: _t(b.position + Vector2(8, 16), str(i + 1), 10, UI_DIM, 14, 1)
		cat.item_icon(b.position + Vector2(24, 0), 24, it)
		_t(b.position + Vector2(52, 17), _item_line(it), 13, col, 236)
		var delta := world.item_score(it) - world.item_score(g.get(it["slot"], {}))
		var tp := b.position + Vector2(340, 12)
		if delta > 0.01: draw_colored_polygon(PackedVector2Array([tp + Vector2(-5, 4), tp + Vector2(5, 4), tp + Vector2(0, -5)]), UI_GREEN)
		elif delta < -0.01: draw_colored_polygon(PackedVector2Array([tp + Vector2(-5, -4), tp + Vector2(5, -4), tp + Vector2(0, 5)]), UI_RED)
		var usable := Items.can_use(Items.kind_of(it), str(me["cls"]))
		_t(b.position + Vector2(0, 16), str(Items.SLOT_NAME.get(it["slot"], it["slot"])) if usable else "not your class", 10, UI_DIM if usable else UI_RED, 326, 2)
	if inv.is_empty():
		_t(Vector2(x, y + 130), "Your bag is empty. Gear is rare. Bosses always drop some.", 14, UI_DIM, 720, 1)
	var dy := r.end.y - 122
	draw_line(Vector2(x, dy), Vector2(r.end.x - 20, dy), UI_LINE, 1.0)
	if not inv.is_empty():
		var sel: Dictionary = inv[inv_sel]; var cur: Dictionary = g.get(sel["slot"], {})
		_t(Vector2(x, dy + 20), "%s   %s" % [_item_line(sel), str(sel["r"])], 15, _rarity_col(str(sel["r"])))
		var info := _mods_text(sel)
		var sk := Items.kind_of(sel)
		if not Items.can_use(sk, str(me["cls"])): info = "Only %s can use it" % Items.users_text(sk)
		elif not sel.has("wt") and Items.STAT.has(sk): info = str(Items.STAT_TEXT[Items.STAT[sk]]).trim_suffix(".") + ((", " + info) if info != "" else "")
		elif sel.has("wt"):
			var wd: Dictionary = World.WEAPONS[sel["wt"]]
			info = "%s %s, damage x%.2f, every %.2f s%s" % [sel["wt"], "ranged" if wd["ranged"] else "melee", wd["mult"], wd["cd"], (", " + info) if info != "" else ""]
		_t(Vector2(x, dy + 39), info if info != "" else "No bonus stats", 12, UI_TEXT, 720)
		var pw := Items.power_text(Items.kind_of(sel), Items.tier_of(sel))
		if pw != "": _t(Vector2(x, dy + 20), "%s. %s" % [Items.POWERS[Items.kind_of(sel)][0], pw], 12, UI_GOLD, 720, 2)
		_t(Vector2(x, dy + 57), "Now using %s   %s" % ["nothing" if cur.is_empty() or str(cur.get("name", "")) == "Empty" else _item_line(cur), _mods_text(cur)], 12, UI_DIM, 720)
	var bts := [["E", "Equip", "equip"], ["X", "Sell %dG" % (world.sell_value(inv[inv_sel]) if not inv.is_empty() else 0), "sell"], ["J", "Sell junk", "junk"], ["O", "Sort", "sort"], ["C", "Catalog", "catalog"]]
	for i in bts.size():
		_btn_text(Rect2(x + i * 145, dy + 68, 139, 34), bts[i][0], bts[i][1], _inv_do.bind(bts[i][2]))
	_t(Vector2(x, dy + 115), "Shift+X sells all", 11, UI_DIM, 720, 2)

func _draw_join(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(250, 200), Vector2(500, 400))
	_panel(r, "JOIN A GAME")
	var x := r.position.x + 24; var w := r.size.x - 48; var y := r.position.y
	_t(Vector2(x, y + 64), "Joining as", 12, UI_DIM)
	_t(Vector2(x + 74, y + 64), Net.clean_name(hero_name, "Hero"), 14, Color(1.0, 0.9, 0.55))
	_t(Vector2(x, y + 64), "change it in Multiplayer", 11, UI_DIM, w, 2)
	_t(Vector2(x, y + 92), "HOST ADDRESS", 11, UI_DIM)
	var b := Rect2(x, y + 100, w - 116, 40)
	_box(b, Color(0.03, 0.04, 0.07), UI_BLUE, 6, 2)
	if join_ip == "": _t(b.position + Vector2(12, 26), "26.12.34.56" + ("_" if int(Time.get_ticks_msec() / 500) % 2 == 0 else ""), 17, Color(UI_DIM, 0.5))
	else: _t(b.position + Vector2(12, 26), join_ip + ("_" if int(Time.get_ticks_msec() / 500) % 2 == 0 else ""), 17)
	_btn_text(Rect2(x + w - 108, y + 100, 108, 40), "^V", "Paste", _paste_ip, false, UI_GOLD)
	_t(Vector2(x, y + 158), "IP or IP:port.  Ctrl+V pastes, Delete clears", 11, UI_DIM)
	_btn_text(Rect2(x, y + 170, w, 42), "ENT", "Join", _join_go, false, UI_GREEN, "continue your hero or make one")
	if join_error != "": draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 234), join_error, HORIZONTAL_ALIGNMENT_LEFT, w, 13, 2, UI_RED)
	var ib := Rect2(x, y + 266, w, 78)
	_box(ib, Color(0.12, 0.08, 0.03, 0.85), UI_GOLD, 6)
	_t(ib.position + Vector2(12, 20), "LOCAL NETWORK ONLY", 13, UI_GOLD)
	_t(ib.position + Vector2(12, 41), "Same house, or a virtual LAN like Radmin VPN or ZeroTier.", 12, UI_TEXT, w - 24)
	_t(ib.position + Vector2(12, 61), "The host needs UDP port 7777 open in the firewall.", 12, Color(1.0, 0.72, 0.45), w - 24)
	_t(Vector2(x, r.end.y - 16), "ESC back", 12, UI_DIM, w, 2)
	queue_redraw() # the cursor blinks

func _draw_rank(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(320, 225), Vector2(640, 450))
	_panel(r, "DEEPEST RUNS", UI_GOLD)
	var x := r.position.x + 24; var y := r.position.y + 66
	var xs := [8, 44, 140, 240, 320, 376, 440, 510]
	var heads := ["", "NAME", "CLASS", "FLOOR", "LV", "KILLS", "BOSSES", "DATE"]
	for c in heads.size(): _t(Vector2(x + xs[c], y), heads[c], 11, UI_DIM)
	if rank_cache.is_empty():
		_t(Vector2(r.position.x, y + 120), "No runs yet. Go down and come back with a story.", 14, UI_DIM, 640, 1)
	for i in rank_cache.size():
		var e: Dictionary = rank_cache[i]
		var by := y + 10 + i * 32
		_box(Rect2(x, by, 592, 28), UI_CARD, UI_GOLD if i == 0 else UI_LINE, 5)
		var fl_txt := ("A%d " % int(e.get("asc", 0)) if int(e.get("asc", 0)) > 0 else "") + str(int(e.get("floor", 1)))
		var cols := [str(i + 1), str(e.get("name", "?")).substr(0, 11), str(e.get("cls", "")), fl_txt, str(int(e.get("lv", 1))), str(int(e.get("kills", 0))), str(int(e.get("bosses", 0))), str(e.get("date", ""))]
		for c in cols.size():
			_t(Vector2(x + xs[c], by + 19), cols[c], 13, UI_GOLD if i == 0 or c == 3 else (CLS_COL.get(cols[2], UI_TEXT) if c == 2 else UI_TEXT))
	_t(Vector2(r.position.x, r.end.y - 14), "Each ascension is worth 100 floors   |   ESC back", 12, UI_DIM, 640, 1)

# Hunter's Eye amulets (items.gd) point to the last enemies of the floor. Nothing else does.
func _radar_n() -> int:
	if world.is_safe or world.enemies.is_empty() or not world.players.has(net.my_pid): return 0
	var n := world.gpow(world.players[net.my_pid], "Amulet")
	var left := world.enemies_left()
	return n if world.enemies.size() <= n or (left > 0 and left <= n) else 0

func _radar_on() -> bool:
	return _radar_n() > 0

func _draw_enemy_radar(vs: Vector2, font: Font) -> void:
	if not _radar_on() or not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	var center := vs * 0.5
	var hidden: Array = world.enemies.filter(func(e): return not world.is_tile_visible(int(e["x"]), int(e["y"])))
	hidden.sort_custom(func(a, b): return Vector2(a["x"] - me["x"], a["y"] - me["y"]).length_squared() < Vector2(b["x"] - me["x"], b["y"] - me["y"]).length_squared())
	for e in hidden.slice(0, _radar_n()):
		var d := Vector2(e["x"] - me["x"], e["y"] - me["y"])
		var dir := d.normalized()
		var edge := center + dir * minf(vs.x * 0.5 - 30.0, vs.y * 0.5 - 60.0)
		var pulse := 0.6 + sin(world.time_s * 5.0) * 0.4
		var tip := edge + dir * 12.0
		var side := Vector2(-dir.y, dir.x) * 8.0
		draw_colored_polygon(PackedVector2Array([tip + dir * 2.0, edge - side * 1.3, edge + side * 1.3]), Color(0, 0, 0, 0.8))
		draw_colored_polygon(PackedVector2Array([tip, edge - side, edge + side]), Color(0.45, 1.0, 0.85, pulse))
		draw_string_outline(font, edge - dir * 18.0 + Vector2(-8, 5), "%dm" % int(d.length()), HORIZONTAL_ALIGNMENT_LEFT, -1, 12, 3, Color.BLACK)
		draw_string(font, edge - dir * 18.0 + Vector2(-8, 5), "%dm" % int(d.length()), HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(0.75, 1.0, 0.9))

var _banner_floor := -1
var _banner_start := 0.0
func _draw_floor_banner(vs: Vector2, font: Font) -> void:
	var now := Time.get_ticks_msec() / 1000.0
	if world.floor_num != _banner_floor:
		_banner_floor = world.floor_num; _banner_start = now
	var age := now - _banner_start
	if age > 3.2: return
	var a := clampf(minf(age * 4.0, (3.2 - age) * 2.0), 0.0, 1.0)
	var is_boss := world.is_boss_floor(world.floor_num) and not world.is_safe
	var title := "FLOOR %d  |  %s" % [world.floor_num, world.biome_name()]
	if world.layout != "": title += "  |  " + world.layout
	var sub := "BOSS FLOOR" if is_boss else ("Safe Zone: shop & full restore" if world.is_safe else "")
	var tcol := Color(1.0, 0.35, 0.4, a) if is_boss else Color(0.9, 0.95, 1.0, a)
	if world.floor_num in [31, 51, 101]:
		sub = "The deep weakens potions and life steal. A tank and a healer will save you!"
	if world.dark: sub = "It is dark in here. Find the braziers and light them"
	if world.floor_num > 1 and world.floor_num % 10 == 1:
		sub = "You reached a new place, its natives are tougher" if sub == "" else sub
		tcol = Color(1.0, 0.85, 0.4, a)
	if world.is_hell(world.floor_num): # the bad luck of the deep
		var last := world.is_hell_end(world.floor_num)
		sub = "The Archdemon Malgoroth waits for you" if last else ("You fell into Hell. Brutal demons, the best loot there is" if world.floor_num % 10 == 1 else "Brutal demons, the best loot there is")
		tcol = Color(1.0, 0.28, 0.12, a)
	if world.mutator != "" and not world.is_hell_end(world.floor_num):
		sub = "%s: %s" % [world.mutator.to_upper(), World.MUTATORS[world.mutator]]
		tcol = Color(1.0, 0.75, 0.3, a)
	if world.mode == "TRIAL" and world.floor_num == 50 and world.goal_floor() > 50:
		sub = "This is not the end. The gate of Hell opened below you"; tcol = Color(1.0, 0.28, 0.12, a)
	if world.won: sub = "%s complete. Be happy!" % World.MODES[world.mode]["name"]; tcol = Color(1.0, 0.85, 0.35, a)
	var y := vs.y * 0.32
	draw_rect(Rect2(Vector2(0, y - 34), Vector2(vs.x, 62 if sub != "" else 44)), Color(0, 0, 0, 0.55 * a))
	draw_string_outline(font, Vector2(0, y), title, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 24, 5, Color(0, 0, 0, a))
	draw_string(font, Vector2(0, y), title, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 24, tcol)
	if sub != "":
		draw_string(font, Vector2(0, y + 22), sub, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 14, Color(1.0, 0.88, 0.6, a))

func _draw_boss_bar(vs: Vector2, font: Font) -> void:
	var row := 0
	for e in world.enemies:
		if e["k"] != "B": continue
		if not world.is_tile_explored(int(e["x"]), int(e["y"])): continue
		var bw := vs.x - 268.0 - 210.0
		var pos := Vector2(268.0, (80 if world.mutator != "" or float(world.reaper.get("left", 999.0)) < 90.0 else 62) + row * 34)
		row += 1
		var ratio := clampf(float(e["hp"]) / maxf(1.0, float(e["max_hp"])), 0.0, 1.0)
		draw_rect(Rect2(pos - Vector2(2, 2), Vector2(bw + 4, 16)), Color(0, 0, 0, 0.8))
		draw_rect(Rect2(pos, Vector2(bw, 12)), Color(0.25, 0.05, 0.08))
		draw_rect(Rect2(pos, Vector2(bw * ratio, 12)), Color(1.0, 0.2, 0.2) if e.get("enr", false) else Color(0.8, 0.2, 0.55))
		draw_line(pos + Vector2(bw * 0.5, 0), pos + Vector2(bw * 0.5, 12), Color(1, 1, 1, 0.5), 1.0)
		draw_string(font, pos + Vector2(4, 28), "%s%s  %s/%s" % [e["name"], "  (ENRAGED)" if e.get("enr", false) else "", _short(int(e["hp"])), _short(int(e["max_hp"]))], HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color(1.0, 0.85, 0.85))

var _puff_floor := -1
func _check_enemy_deaths() -> void:
	if world.floor_num != _puff_floor:
		_puff_floor = world.floor_num; _seen_enemies.clear(); decals.clear()
	var alive := {}
	for e in world.enemies: alive[int(e["id"])] = true
	for id in _seen_enemies.keys():
		if not alive.has(id):
			var d: Array = _seen_enemies[id]
			if world.is_tile_visible(int(d[0]), int(d[1])):
				_spawn_burst(d[0], d[1], d[2], 14)
				_spawn_burst(d[0], d[1], Color(1, 1, 1), 4)
				var goo: bool = d.size() > 3 and d[3] in ["S", "J", "E", "R", "T", "X"]
				if decals.size() > 90: decals.pop_front()
				decals.append([d[0], d[1], ("goo%d" % randi_range(0, 3)) if goo else ("blood%d" % randi_range(0, 6))])
			_seen_enemies.erase(id)

func _spawn_burst(x: float, y: float, col: Color, count: int) -> void:
	if not gfx_high(): return
	for _i in count:
		var a := randf() * TAU
		var s := randf_range(0.8, 2.8)
		particles.append({"x": x, "y": y, "vx": cos(a) * s, "vy": sin(a) * s, "col": col, "t": randf_range(0.18, 0.42), "sz": randf_range(2.0, 4.0)})

func _draw_hp(pos: Vector2, w: float, ratio: float) -> void:
	_rect(Rect2(pos, Vector2(w, 4)), Color(0.2, 0.05, 0.05))
	_rect(Rect2(pos, Vector2(w * clampf(ratio, 0.0, 1.0), 4)), Color(0.25, 0.9, 0.4))

# Remote desktop tools and other keyboard layouts may send only the key label or only the
# physical key: accept either one
func _kp(k: Key) -> bool:
	return Input.is_key_pressed(k) or Input.is_physical_key_pressed(k)
