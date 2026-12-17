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
const Pylons := preload("res://pylons.gd")
const Pacts := preload("res://pacts.gd")
const Curses := preload("res://curses.gd")
const Bounties := preload("res://bounties.gd")
const Aspects := preload("res://aspects.gd")
const Catalog := preload("res://catalog.gd")
const Eternal := preload("res://eternal.gd")
const Hud := preload("res://hud.gd")
const HudFx := preload("res://hud_fx.gd")
const Bag := preload("res://bag.gd")
const Skills := preload("res://skills.gd")
const Controls := preload("res://controls.gd")
var ctl: Controls # every game key, Options > Controls
var hud: Hud      # globes, action bar, buffs
var fx: HudFx     # the rules of the floor as icons, the curse animations
var fx_row_h := 0.0
var bag: Bag      # inventory and forge
var skills: Skills # abilities and talents (T)
var click_skill := false # a click on the action bar asks for the class skill, the dash or a potion
var click_dash := false
var click_pot := false
var et: Eternal # Eternal Talents and the Soul Embers of this PC
const Achievements := preload("res://achievements.gd")
const Goals := preload("res://goals.gd")
var ach: Achievements
var goals: Goals
const Chars := preload("res://chars.gd")
var chars: Chars # the user name and the multiplayer characters of this PC
var _char_t := 0.0
const Daily := preload("res://daily.gd")
var daily := Daily.new() # today's Daily Challenge on this PC: tries, ranked run
const Online := preload("res://online.gd")
const Bench := preload("res://bench.gd")
var bench = null # the built-in benchmark while it runs or shows its table (-- --bench)
var online: Online # online ranking, scores only
var rank_tab := 0 # 0 this PC, 1 online deepest, 2 today's Daily
var debug_on := OS.get_environment("MICRORPG_DEBUG") == "1" or "--debug" in OS.get_cmdline_user_args() # cheats for testing, solo only, no ranking or achievements
var _deep_sent := 0 # best deep score sent in this run
var _deep_run := -1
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
var pet_on := true # Options: draw the pet (it still fetches loot when hidden)
var inv_open := false
var map_open := false
var talent_open := false
var victory_hidden := false # ESC on the victory card lets the hero walk the last floor
var vsync_on := false
var shake_t := 0.0
var particles: Array = [] # [{x,y,vx,vy,col,t,sz}]
var _last_hp := -1
var _last_lv := -1
var status_msg := ""
var _pot_was_down := false
var _dash_was_down := false
var _dash_hold := 0.0 # seconds the Dash key is held: past Stamina.RUN_HOLD the hero runs
var _skill_was_down := false

func _ready() -> void:
	ctl = Controls.new(self) # before the settings are read
	_gfx_setup()
	cat = Catalog.new(self)
	et = Eternal.new(self)
	ach = Achievements.new(self)
	goals = Goals.new(self)
	chars = Chars.new(self)
	_load_last()
	hud = Hud.new(self); fx = HudFx.new(self); bag = Bag.new(self); skills = Skills.new(self)
	_load_ui_font()
	_load_title_font()
	OS.low_processor_usage_mode = true # only draws when something changed: weak PCs stay cool
	texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST # crisp minimap
	_apply_vsync()
	net.name = "Net" # fixed name: RPC paths must match on host and client
	add_child(net)
	add_child(ai_bridge)
	net.setup(world)
	net.state_updated.connect(func(): _want_draw = true)
	net.session_ended.connect(_on_session_ended)
	net.heroes_offered.connect(_on_heroes_offered)
	net.embers_won.connect(func(n: int, why: String, kind: String):
		if not debug_on and bench == null: et.add(n, why, kind)
		queue_redraw())
	ai_bridge.start(world, net)
	add_child(upd)
	upd.changed.connect(queue_redraw)
	online = Online.new(); online.name = "Online"; add_child(online)
	var cli := OS.get_cmdline_user_args()
	if "--update" in cli or "--check-update" in cli: upd.changed.connect(_cli_update.bind("--update" in cli))
	upd.check()
	add_child(audio)
	if not ("--update" in cli or "--check-update" in cli): audio.setup(self)
	if DisplayServer.get_name() != "headless": DisplayServer.window_set_title("MicroRPG " + _version_text())
	if Bench.wanted(): bench = Bench.new(self)
	if chars.user == "" and bench == null and not "--update" in cli and not "--check-update" in cli and OS.get_environment("MICRORPG_NO_WELCOME") == "":
		chars.new_name = Chars.clean_user(hero_name); chars.note = ""; screen = "WELCOME"
	queue_redraw()

func _version_text() -> String:
	var b := get_node_or_null("/root/Boot")
	if b == null: return "dev"
	return "v%s%s" % [net.game_version(), " (source)" if b.from_source else ""]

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
	store_char()
	join_error = reason
	screen = "JOIN"; pause_open = false; inv_open = false; map_open = false; talent_open = false
	queue_redraw()

func _apply_vsync() -> void:
	_apply_fps_cap()
	if DisplayServer.get_name() == "headless": return
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if vsync_on else DisplayServer.VSYNC_DISABLED)

## The screen is drawn once per rendered frame. A redraw asked from a physics tick used to run
## right after that tick, so a slow frame (up to 8 ticks) drew everything up to 8 times.
var _want_draw := false
func _process(dt: float) -> void:
	if bench != null:
		if bench.idx < 0 and Time.get_ticks_msec() > 1500: bench.start()
		bench.frame()
		if not bench.done: queue_redraw()
	if not net.is_host and screen == "PLAY" and world != null:
		if world.glide(dt): _want_draw = true
		if world.tick_floats(dt): _want_draw = true
	if _want_draw and not has_meta("nodraw"):
		_want_draw = false
		queue_redraw()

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
	if debug_on and screen == "MENU" and OS.get_environment("MICRORPG_DEBUG_VOID") == "1" and not has_meta("dbg_void_done"):
		# MICRORPG_DEBUG_VOID=1: skip the menu, a new solo run straight on floor 81 of the Void
		set_meta("dbg_void_done", true)
		var dc := OS.get_environment("MICRORPG_DEBUG_CLASS")
		net.start_solo(randi() % 100000, dc if dc != "" else "Paladin", 3)
		world.dbg_void(81); screen = "PLAY"
	# Return to a friend's game: the host handed our hero back by itself, so step in
	if screen == "HEROES" and net.active and not net.is_host and net.my_hid != "" and world.players.has(net.my_pid):
		_enter_play("Client -> %s (back)" % join_ip)
	if screen != "PLAY" or (pause_open and net.is_offline()):
		return
	if bench != null and not bench.done: # the benchmark plays: nothing is recorded, a bot has the keys
		_check_enemy_deaths(); bench.drive(dt); _want_draw = true; return
	_gfx_watch(dt)
	cat.watch(dt, world, net.my_pid)
	if not debug_on: ach.check(dt); goals.check(dt)
	_char_t += dt
	_last_t += dt
	if _last_t > 3.0: _last_t = 0.0; _note_last()
	if _char_t > 10.0: _char_t = 0.0; store_char()
	if debug_on: _debug_watch()
	else: _rank_watch()
	_check_enemy_deaths()
	if inv_open or map_open or talent_open:
		net.send_input(0.0, 0.0, false, false, false, false)
		_want_draw = true; return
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
	var dx := float(ctl.held("right")) - float(ctl.held("left"))
	var dy := float(ctl.held("down")) - float(ctl.held("up"))
	var atk := ctl.held("attack") or (Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) and not _over_ui())
	var pot_down := ctl.held("potion")
	var use_pot := (pot_down and not _pot_was_down) or click_pot
	_pot_was_down = pot_down
	var dash_down := ctl.held("dash")
	var use_dash := (dash_down and not _dash_was_down) or click_dash
	_dash_was_down = dash_down
	_dash_hold = _dash_hold + dt if dash_down else 0.0
	var run := _dash_hold >= World.Stamina.RUN_HOLD # 6.2.0: tap Dash to dash, keep holding to run
	var skill_down := ctl.held("skill") or Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)
	# A key that both opens doors and casts (a hand edited file) only opens the door next to one
	if ctl.code("door") == ctl.code("skill") and ctl.held("skill") and world.players.has(net.my_pid) and world.can_interact(world.players[net.my_pid]): skill_down = false
	var use_skill := (skill_down and not _skill_was_down) or click_skill
	click_pot = false; click_dash = false; click_skill = false
	_skill_was_down = skill_down
	var aim := _mouse_aim(dt)
	if aim != Vector2.ZERO and world.players.has(net.my_pid): # a guest sees its own hero turn at once
		world.players[net.my_pid]["fx"] = aim.normalized().x
		world.players[net.my_pid]["fy"] = aim.normalized().y
	net.send_input(dx, dy, atk, use_pot, use_dash, use_skill, aim, run)
	_want_draw = true

# Where the mouse points, in tiles from the hero. The hero always fights that way, wherever it walks.
# Zero when the player has only used the keyboard for a while.
var _mouse_t := 0.0       # seconds the mouse still rules after it last moved
var _target := -1         # id of the enemy under the cursor
func _mouse_aim(dt: float) -> Vector2:
	if Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) or Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT): _mouse_t = 20.0
	elif ctl.held("attack"): _mouse_t -= dt * 8.0 # attacking with the keyboard, the mouse is resting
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
	if what == NOTIFICATION_WM_CLOSE_REQUEST and net.active: _rank_watch(); store_char(); net.stop_session()

func _exit_tree() -> void:
	if not _cursors.is_empty(): Input.set_custom_mouse_cursor(null); _cursors.clear()
	if _window_managed: _remember_window(); _save_settings()

func _unhandled_input(ev: InputEvent) -> void:
	if screen == "ETERNAL" and not ev is InputEventKey:
		et.input(ev); queue_redraw(); return
	if _vol_input(ev): return
	if ev is InputEventMouseMotion:
		if ev.relative.length_squared() > 1.0: _mouse_t = 20.0
		_hover_at(ev.position)
	elif ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT: _click(ev.position)
	elif ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_MIDDLE and screen == "PLAY" and (map_open or not _overlay_open()): _ping_here()
	elif ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_RIGHT and screen == "PLAY" and inv_open: bag.right_click(ev.position); queue_redraw()
	elif ev is InputEventMouseButton and ev.pressed and screen == "ACHIEVE" and ev.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		ach.scroll += -46.0 if ev.button_index == MOUSE_BUTTON_WHEEL_UP else 46.0; queue_redraw()
	elif ev is InputEventMouseButton and ev.pressed and screen == "PLAY" and ev.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		zoom = clampf(zoom + (0.05 if ev.button_index == MOUSE_BUTTON_WHEEL_UP else -0.05), 0.65, 1.0)
		_save_settings(); queue_redraw()

func _unhandled_key_input(ev: InputEvent) -> void:
	if ev is InputEventKey and ev.keycode == KEY_NONE: ev.keycode = ev.physical_keycode
	if not ev.pressed or ev.echo: return
	if bench != null and bench.done and ev.keycode in [KEY_ESCAPE, KEY_ENTER, KEY_SPACE]:
		bench = null; OS.low_processor_usage_mode = true; _apply_vsync(); queue_redraw(); return
	if debug_on and screen == "PLAY" and ev.keycode in [KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11]:
		_debug_key(ev.keycode); queue_redraw(); return
	if ev.keycode == KEY_F11 or (ev.alt_pressed and ev.keycode in [KEY_ENTER, KEY_KP_ENTER]):
		_set_fullscreen(not fullscreen); queue_redraw(); return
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
		match ev.keycode:
			KEY_ESCAPE, KEY_ENTER, KEY_SPACE, KEY_R: screen = "MENU"
			KEY_1, KEY_2, KEY_3: _rank_tab(ev.keycode - KEY_1)
			KEY_TAB, KEY_RIGHT, KEY_D: _rank_tab((rank_tab + 1) % 3)
			KEY_LEFT, KEY_A: _rank_tab((rank_tab + 2) % 3)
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
			KEY_E: _return_last()
			KEY_T: _exec_menu(2)
			KEY_C: _exec_menu(3)
			KEY_A: _exec_menu(4)
			KEY_R: _exec_menu(5)
			KEY_O: _exec_menu(6)
			KEY_H: _exec_menu(7)
			KEY_Q: _exec_menu(8)
			_:
				if ev.keycode >= KEY_1 and ev.keycode < KEY_1 + MENU_N: _exec_menu(ev.keycode - KEY_1)
		queue_redraw(); return

	if screen == "ETERNAL":
		if not et.key(ev.keycode): screen = "MENU"
		queue_redraw(); return

	if screen in ["WELCOME", "CHARS", "CHARNEW"]:
		chars.key(ev); queue_redraw(); return

	if screen == "ACHIEVE":
		match ev.keycode:
			KEY_ESCAPE, KEY_A, KEY_ENTER, KEY_BACKSPACE: screen = "MENU"
			KEY_UP, KEY_W: ach.scroll -= 46.0
			KEY_DOWN, KEY_S: ach.scroll += 46.0
			KEY_PAGEUP: ach.scroll -= 400.0
			KEY_PAGEDOWN: ach.scroll += 400.0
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
			KEY_N, KEY_TAB: chars.open_pick("")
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

	if screen == "CONTROLS":
		if not ctl.key(ev.keycode): screen = "OPTIONS"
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
			KEY_4: _pick_daily()
		queue_redraw(); return

	if screen == "CLASS":
		match ev.keycode:
			KEY_ESCAPE:
				if pending_mode == "SOLO" and run_mode == "DAILY": screen = "SLOTS"
				elif pending_mode != "JOIN": screen = "MODE"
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
	var act := ctl.action_of(ev.keycode)
	if act == "" and ev.keycode in [KEY_Y, KEY_N] and not pause_open and not inv_open and world.curse_vote is Dictionary and not world.curse_vote.is_empty():
		var vt: Dictionary = world.curse_vote
		if not (net.my_pid in vt.get("yes", []) or net.my_pid in vt.get("no", [])):
			net.send_inv("vote", 1 if ev.keycode == KEY_Y else 0); queue_redraw(); return
	if act == "skills" and not pause_open and not inv_open and not map_open:
		if talent_open: talent_open = false
		else: open_skills()
		queue_redraw(); return

	if talent_open:
		if not skills.key(ev.keycode, act): talent_open = false
		queue_redraw(); return

	if act == "map" and not pause_open and not inv_open:
		map_open = not map_open
		queue_redraw(); return

	if act == "inventory" and not pause_open:
		if inv_open: inv_open = false
		else: open_bag()
		queue_redraw(); return

	if inv_open:
		if not bag.key(ev.keycode, ev.shift_pressed): inv_open = false
		queue_redraw(); return

	if ev.keycode == KEY_ESCAPE:
		if map_open:
			map_open = false
			queue_redraw(); return
		pause_open = not pause_open
		net.paused = pause_open and net.is_offline()
		queue_redraw(); return

	if act == "help":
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

	if act == "door" and world.players.has(net.my_pid) and world.can_interact(world.players[net.my_pid]):
		net.send_inv("door"); return
	if ev.ctrl_pressed:
		var ai: int = Controls.SLOTS.find(act)
		if ai >= 0: net.send_inv("ability", ai); queue_redraw(); return
	match act:
		"catalog": cat.open("PLAY"); queue_redraw(); return
		"ult": net.send_inv("ult"); return
		"call1": net.send_callout("Follow me"); return
		"call2":
			net.send_callout("Need healing")
			if world.players.has(net.my_pid): net.send_ping(float(world.players[net.my_pid]["x"]), float(world.players[net.my_pid]["y"]), "help")
			return
		"ping": _ping_here(); return
		"call3":
			net.send_callout("Boss here")
			_ping_here("foe")
			return
	var si := ["spell1", "spell2", "spell3", "spell4", "spell5"].find(act)
	var sti := ["staff1", "staff2", "staff3"].find(act) # 6.5.0 the 3 spells of the held staff
	if not world.is_safe and sti >= 0:
		net.send_inv("spell", 5 + sti); return
	if not world.is_safe and si >= 0:
		net.send_inv("spell", si); return
	if world.is_safe:
		if si >= 0: net.send_buy(si + 1)
		elif ev.keycode == KEY_6: net.send_buy(6) # bigger bag
		elif ev.keycode == KEY_7: net.send_buy(7) # ascend
	queue_redraw()

const MENU_N := 9

# 5.20.0 Return: the menu button that goes straight back to the last game, solo slot, hosted
# multiplayer save or the friend's game (connects and takes the same hero again)
const LAST_FILE := "user://last_session.cfg"
var last_game := {} ## {kind: solo|host|join, slot, ip, hid, cid, label}
var _last_key := ""
var _last_t := 2.5
func _load_last() -> void:
	last_game = {}
	var cf := ConfigFile.new()
	if cf.load(LAST_FILE) != OK: return
	for k in ["kind", "slot", "ip", "hid", "cid", "label"]: last_game[k] = cf.get_value("last", k, "")
	if not ["solo", "host", "join"].has(str(last_game["kind"])): last_game = {}

## Remembers where we play right now. Cheap: writes only when something changed
func _note_last() -> void:
	if not net.active or screen != "PLAY": return
	var g := {"kind": "", "slot": 0, "ip": "", "hid": "", "cid": str(net.my_char.get("cid", "")), "label": ""}
	var me: Dictionary = world.players.get(net.my_pid, {})
	var who := ("%s LV %d, floor %d" % [me.get("cls", ""), int(me.get("lv", 1)), world.floor_num]) if not me.is_empty() else "floor %d" % world.floor_num
	if net.is_offline():
		if world.mode == "DAILY": return # the Daily has its own button
		g["kind"] = "solo"; g["slot"] = net.active_slot; g["label"] = "Slot %d, %s" % [net.active_slot, who]
	elif net.is_host:
		if net.mp_slot <= 0: return
		g["kind"] = "host"; g["slot"] = net.mp_slot; g["label"] = "Host slot %d, %s" % [net.mp_slot, who]
	else:
		if net.my_hid == "" and me.is_empty(): return
		g["kind"] = "join"; g["ip"] = join_ip; g["hid"] = net.my_hid; g["label"] = "%s, %s" % [join_ip, who]
	var key := str(g)
	if key == _last_key: return
	_last_key = key; last_game = g
	var cf := ConfigFile.new()
	for k in g: cf.set_value("last", k, g[k])
	cf.save(LAST_FILE)

func _can_return() -> bool:
	if last_game.is_empty() or upd.blocks_play(): return false
	match str(last_game["kind"]):
		"solo":
			var m := SaveMgr.get_slot_meta(int(last_game["slot"]))
			return not m.is_empty() and not m.get("won", false)
		"host":
			var m := SaveMgr.get_mp_meta(int(last_game["slot"]))
			return not m.is_empty() and not m.get("won", false)
		"join": return str(last_game["ip"]) != ""
	return false

func _return_last() -> void:
	if not _can_return(): return
	inv_open = false; map_open = false; talent_open = false; _last_hp = -1; _last_lv = -1; shake_t = 0.0; fx.reset()
	victory_hidden = false
	var cid := str(last_game.get("cid", ""))
	match str(last_game["kind"]):
		"solo":
			pending_mode = "SOLO"; selected_slot = int(last_game["slot"])
			if not _resume_solo(selected_slot, "Back on Slot %d" % selected_slot): screen = "SLOTS"
		"host":
			pending_mode = "HOST"
			if cid != "" and not chars.get_char(cid).is_empty(): char_picked_quiet(cid)
			_read_mp_metas()
			_pick_mp_slot(int(last_game["slot"]))
			if screen != "PLAY": screen = "MPSLOTS"
		"join":
			if cid != "" and not chars.get_char(cid).is_empty(): char_picked_quiet(cid)
			join_ip = str(last_game["ip"])
			_join_go()
			if join_error != "": screen = "JOIN"; return
			net.my_hid = str(last_game.get("hid", "")) # the host gives this same hero back at once

## Same as picking a character on the CHARS screen, without opening any screen
func char_picked_quiet(cid: String) -> void:
	var c := chars.get_char(cid)
	if c.is_empty(): return
	net.my_char = c; net.my_name = str(c["name"]); selected_class = str(c["cls"])
const OPT_N := 7
func _exec_menu(idx: int) -> void:
	if idx <= 1 and upd.blocks_play(): return # no runs while an update is pending
	menu_idx = idx
	match idx:
		0: pending_mode = "SOLO"; screen = "SLOTS"
		1: screen = "MULTI"
		2: et.open(); screen = "ETERNAL"
		3: cat.open("MENU")
		4: ach.scroll = 0.0; screen = "ACHIEVE"
		5: _open_rank()
		6: opt_idx = 0; screen = "OPTIONS"
		7: help_return = "MENU"; screen = "HELP"
		8: get_tree().quit()

func _end_name_edit() -> void:
	name_edit = false
	hero_name = Net.clean_name(hero_name, "")
	net.my_name = hero_name
	_save_settings()

func _multi(kind: String) -> void:
	if name_edit: _end_name_edit()
	if chars.find(chars.auto) >= 0 and kind != "": char_picked(chars.auto, kind); return
	chars.open_pick(kind)

## A character was picked on the CHARS screen (or by "Always use this one"): it plays the next game
func char_picked(cid: String, kind: String) -> void:
	var c := chars.get_char(cid)
	if c.is_empty(): return
	net.my_char = c
	net.my_name = str(c["name"])
	selected_class = str(c["cls"])
	if kind == "":
		if chars.auto != "" and chars.auto != cid: chars.auto = cid; chars.save()
		screen = "MULTI"
		return
	_multi_go(kind)

func _multi_go(kind: String) -> void:
	pending_mode = kind
	if kind == "HOST":
		mp_error = ""; _read_mp_metas(); screen = "MPSLOTS"; return
	screen = "JOIN"; join_error = ""
	if FileAccess.file_exists("user://last_ip.txt"):
		join_ip = FileAccess.get_file_as_string("user://last_ip.txt").strip_edges()

func _pick_mode(m: String) -> void:
	run_mode = m
	if pending_mode == "HOST" and not net.my_char.is_empty(): _start_with_class(str(net.my_char["cls"])); return
	screen = "CLASS"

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
	_last_hp = -1; _last_lv = -1; shake_t = 0.0; victory_hidden = false; fx.reset()
	status_msg = msg

# The host told which heroes of ours it keeps: none means a new hero, else the list to pick from
func _on_heroes_offered() -> void:
	pause_open = false; inv_open = false; map_open = false; talent_open = false
	pending_mode = "JOIN"
	if not net.my_char.is_empty(): # our character was sent to the host
		_enter_play("Client -> %s (%s %s)" % [join_ip, net.my_char["name"], net.my_char["cls"]]); queue_redraw(); return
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
		2: ctl.sel = 0; ctl.waiting = false; ctl.note = ""; screen = "CONTROLS"
		3: _set_volume("music")
		4: _set_volume("sound")
		5: _set_fullscreen(not fullscreen)
		6: screen = "MENU"

func _close_catalog() -> void:
	screen = help_return
	if screen == "PLAY": net.paused = pause_open and net.is_offline()

func _set_volume(which: String, dir := 0) -> void:
	audio.change(which, dir); _save_settings()

# ---------- 5.23.0 volume sliders: click or drag the bar, or turn the wheel over it, 5% a step ----------
var _vol_tracks := {} ## "music" / "sound" -> the bar drawn this frame
var _vol_drag := ""   ## the bar the mouse holds

func _vol_input(ev: InputEvent) -> bool:
	if ev is InputEventMouseButton and ev.button_index == MOUSE_BUTTON_LEFT:
		if ev.pressed:
			for k in _vol_tracks.keys():
				if (_vol_tracks[k] as Rect2).grow_individual(8, 10, 8, 10).has_point(ev.position):
					_vol_drag = k; _vol_at(k, ev.position.x); return true
		elif _vol_drag != "":
			if _vol_drag == "sound": audio.play("hit") # hear the new loudness
			_vol_drag = ""; _save_settings(); queue_redraw(); return true
	elif ev is InputEventMouseMotion and _vol_drag != "":
		if ev.button_mask & MOUSE_BUTTON_MASK_LEFT: _vol_at(_vol_drag, ev.position.x)
		else: _vol_drag = ""; _save_settings()
		return true
	elif ev is InputEventMouseButton and ev.pressed and ev.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		for k in _vol_tracks.keys():
			if (_vol_tracks[k] as Rect2).grow_individual(8, 10, 8, 10).has_point(ev.position):
				var v: int = audio.music_vol if k == "music" else audio.sound_vol
				audio.set_vol(k, v + (5 if ev.button_index == MOUSE_BUTTON_WHEEL_UP else -5))
				if k == "sound": audio.play("hit")
				_save_settings(); queue_redraw(); return true
	return false

func _vol_at(k: String, x: float) -> void:
	var r: Rect2 = _vol_tracks[k]
	audio.set_vol(k, int(round(clampf((x - r.position.x) / r.size.x, 0.0, 1.0) * 100.0)))
	queue_redraw()

## A volume bar inside a menu row: track, fill, notches every 25%, a knob and the value
func _vol_slider(r: Rect2, k: String) -> void:
	_vol_tracks[k] = r
	var v: int = audio.music_vol if k == "music" else audio.sound_vol
	var f := v / 100.0
	var hot := _vol_drag == k or r.grow_individual(8, 10, 8, 10).has_point(get_local_mouse_position())
	var mid := r.position.y + r.size.y * 0.5
	var tr := Rect2(r.position.x, mid - 3, r.size.x, 6)
	_box(tr, Color(0.02, 0.02, 0.03, 0.95), Color(0.3, 0.26, 0.2), 3, 1)
	if f > 0.0: _box(Rect2(tr.position, Vector2(tr.size.x * f, tr.size.y)), UI_GOLD if hot else UI_BLUE, Color(0, 0, 0, 0), 3)
	for q in [0.25, 0.5, 0.75]:
		draw_rect(Rect2(tr.position.x + tr.size.x * q - 0.5, mid - 6, 1, 12), Color(1, 1, 1, 0.18))
	var kc := Vector2(tr.position.x + tr.size.x * f, mid)
	draw_circle(kc + Vector2(0, 1.5), 8.0 if hot else 7.0, Color(0, 0, 0, 0.6))
	draw_circle(kc, 8.0 if hot else 7.0, Color(1, 0.9, 0.6) if hot else Color(0.85, 0.85, 0.9))
	draw_circle(kc, 3.0, UI_GOLD if hot else UI_BLUE)

func _vol_row(r: Rect2, k: String) -> void:
	var v: int = audio.music_vol if k == "music" else audio.sound_vol
	_vol_slider(Rect2(r.position.x + r.size.x * 0.38, r.position.y + r.size.y * 0.5 - 8, r.size.x * 0.44, 16), k)
	_t(Vector2(r.position.x, r.position.y + r.size.y * 0.5 + 5), _vol_name(v), 12, UI_TEXT if v > 0 else UI_RED, r.size.x - 12, 2)

func _vol_name(v: int) -> String:
	return "%d%%" % v if v > 0 else "OFF"

func _pick_slot(slot: int) -> void:
	selected_slot = slot
	var meta := SaveMgr.get_slot_meta(slot)
	if not meta.is_empty() and not meta.get("won", false): # a cleared run starts a new one in its slot
		if _resume_solo(slot, "Loaded Slot %d" % slot): return
	screen = "MODE"

func _resume_solo(slot: int, message: String) -> bool:
	net.my_char = {}; net.my_name = hero_name
	net.my_ranks = et.ranks.duplicate()
	if not net.load_solo(slot): return false
	if world.players.has(net.my_pid): selected_class = str(world.players[net.my_pid]["cls"])
	if world.mode == "DAILY": daily.load_day(world.daily_day)
	_enter_play(message)
	return true

const DAILY_TALENT_COST := 25

func _pick_daily() -> void:
	if et.spent() < DAILY_TALENT_COST: return
	var today := World.daily_date()
	var meta := SaveMgr.get_slot_meta(SaveMgr.DAILY_SLOT)
	if meta.get("day", "") == today and not meta.get("won", false):
		if _resume_solo(SaveMgr.DAILY_SLOT, "Daily Challenge"): return
	_pick_mode("DAILY")

func _start_with_class(cls: String) -> void:
	selected_class = cls
	inv_open = false; map_open = false; talent_open = false; _last_hp = -1; _last_lv = -1; shake_t = 0.0; fx.reset()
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
		net.my_char = {}; net.my_name = hero_name
		if run_mode == "DAILY":
			_begin_daily(cls)
			_enter_play("Daily Challenge")
		else:
			net.start_solo(randi() % 99999, cls, selected_slot, run_mode)
			_enter_play("Slot %d (%s)" % [selected_slot, cls])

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

var _prof_on := OS.get_environment("MICRORPG_PROF") == "1"
var _prof := {}; var _prof_t := 0
func _pt(n: String) -> void:
	if not _prof_on: return
	var now := Time.get_ticks_usec(); _prof[n] = int(_prof.get(n, 0)) + now - _prof_t; _prof_t = now

func _draw() -> void:
	_icard = {}
	_txt_defer = false; _txt_q.clear() # a HUD that broke off last frame never hides the menus' words
	_draw_frame()
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
	if screen == "PLAY" and net.active and not net.is_offline(): _draw_net_note(get_viewport_rect().size)
	if not (screen == "PLAY" and world.won and not victory_hidden): # the victory card already shows the prize
		et.draw_toast(get_viewport_rect().size) # a Soul Ember shows up on any screen
		ach.draw_toast(get_viewport_rect().size)
	if screen == "PLAY" and not _overlay_open(): hud._draw_tip(get_viewport_rect().size)
	if bench != null: bench.draw()

func _draw_frame() -> void:
	_update_cursor()
	var vs := get_viewport_rect().size
	var font := ThemeDB.fallback_font
	_btns.clear(); _vol_tracks.clear()
	# Hiding and showing the ground again every frame made Godot redraw the whole map each frame
	if screen != "PLAY" and _ground.visible: _ground.visible = false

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
	if screen == "CONTROLS": ctl.draw(vs); return
	if screen == "ETERNAL": et.draw(vs); return
	if screen == "CLASS": _draw_class_select(vs, font); return
	if screen == "HELP": _draw_help(vs, font); return
	if screen == "RANK": _draw_rank(vs, font); return
	if screen == "CATALOG": cat.draw(vs); return
	if screen == "ACHIEVE": ach.draw(vs); return
	if screen == "WELCOME": chars.draw_welcome(vs); return
	if screen == "CHARS": chars.draw_pick(vs); return
	if screen == "CHARNEW": chars.draw_new(vs); return
	if screen == "JOIN": _draw_join(vs, font); return
	if screen == "MPSLOTS": _draw_mp_slots(vs); return
	if screen == "HEROES": _draw_heroes(vs); return
	_prof_t = Time.get_ticks_usec(); if _prof_on: _prof["main_n"] = int(_prof.get("main_n", 0)) + 1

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

	_pt("ground_anim")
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
			draw_string_outline(font, ac + Vector2(-140, -26), "TRIAL OF %d WAVES, stand here" % world.trial_waves(), HORIZONTAL_ALIGNMENT_CENTER, 280, 18, 4, Color.BLACK)
			draw_string(font, ac + Vector2(-140, -26), "TRIAL OF %d WAVES, stand here" % world.trial_waves(), HORIZONTAL_ALIGNMENT_CENTER, 280, 18, Color(0.9, 0.75, 1.0))

	_pt("zones_portals")
	# Blood and slime left by the dead
	for d in decals:
		if world.is_tile_visible(int(d[0]), int(d[1])): _sprite(d[2], off + Vector2(d[0], d[1]) * TILE, 34.0, false, Color(1, 1, 1, 0.8))

	# Items (visible only)
	for it in world.items:
		if not world.is_tile_visible(int(it["x"]), int(it["y"])): continue
		if it.has("o") and str(it["o"]) != net.my_pid: continue
		var c := off + Vector2(it["x"] * TILE, it["y"] * TILE)
		if it.has("gf"): _draw_gift_mark(it, c)
		if it["k"] in ["G", "M"]:
			_draw_loot(it, c, font)
			continue
		if it["k"] == "P":
			_draw_ghost_merchant(c, font)
			continue
		if it["k"] == "Y":
			var pc: Color = Pylons.COL.get(str(it.get("pk", "")), Color.WHITE)
			var pulse := 18.0 + sin(world.time_s * 3.5 + float(it["x"])) * 4.0
			_glow(c, pulse * 1.8, Color(pc, 0.55))
			_sprite("shrine", c - Vector2(0, 6), 40.0, false, pc.lerp(Color.WHITE, 0.35))
			_to(c + Vector2(-70, -30), str(Pylons.NAME.get(str(it.get("pk", "")), "Pylon")), 12, pc.lerp(Color.WHITE, 0.3), 140, 1)
			continue
		if it["k"] == "A":
			_draw_pact_altar(it, c, font)
			continue
		if it["k"] == "K":
			_draw_sigil(it, c, font)
			continue
		if it["k"] == "J":
			_draw_gambler(it, c, font)
			continue
		if it["k"] == "H":
			_draw_merc_post(it, c, font)
			continue
		if it["k"] == "PT":
			_draw_pet_perch(it, c, font)
			continue
		if it["k"] == "MK":
			_draw_market(it, c)
			continue
		if it["k"] == "SC": # 6.5.0 a spell scroll on the floor
			_draw_scroll(it, c, font)
			continue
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

	_draw_pets(off)
	_draw_pings(off, font)

	_pt("decals_items_pets")
	# Projectiles & Slashes. 6.8.0: in two layers, first everything on the dot texture (glows, the Void
	# slivers), then the sprites, so a volley is two draw calls instead of two or three per shot.
	var shots: Array = [] # [centre, sprite name, size]
	for pr in world.projectiles:
		if not world.is_tile_visible(int(pr["x"]), int(pr["y"])): continue
		var pc := off + Vector2(pr["x"] * TILE, pr["y"] * TILE)
		var dir8 := posmod(int(round((atan2(float(pr["vy"]), float(pr["vx"])) + PI * 0.5) / (PI * 0.25))), 8)
		var pcol := str(pr.get("col", "")); var pwt := str(pr.get("wt", ""))
		var anim := int(world.time_s * 12.0 + float(pr.get("n", 0)))
		var pname := "flame%d" % (anim % 3)
		if pwt in ["Bow", "Longbow"]: pname = "arrow%d" % dir8
		elif pwt in ["Crossbow", "Dagger", "Spear", "Throwing"]: pname = "bolt%d" % dir8
		elif pcol == "holy" or pwt == "Hammer": pname = "spirit%d" % (anim % 3)
		elif pcol == "ice": pname = "ice%d" % dir8
		elif pcol in ["heal", "spirit"]: pname = "spirit%d" % (anim % 3)
		elif pcol == "arc": pname = "arc%d" % (anim % 6)
		if pcol == "void": # a sliver of the Void: dark violet core, starlight rim
			_glow(pc, 18.0, Color(0.55, 1.0, 0.92, 0.45))
			_circ(pc, 8.0, Color(0.6, 1.0, 0.95, 0.95)); _circ(pc, 6.0, Color(0.12, 0.02, 0.2))
			continue
		if gfx_high() and not pname.begins_with("arrow") and not pname.begins_with("bolt"):
			_glow(pc, 16.0, Color(0.5, 1.0, 0.6, 0.35) if pcol in ["heal", "spirit"] else (Color(0.8, 0.4, 1.0, 0.35) if pcol == "arc" else Color(1.0, 0.5, 0.2, 0.35)))
		shots.append([pc, pname, 30.0 if pr.get("crit", false) else 26.0])
	for sh in shots: _sprite(sh[1], sh[0], sh[2])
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

	_pt("proj_slash")
	# Enemies (visible only + charge telegraph!)
	var dark_now := (world.dark or world.mutator == "Darkness") and not world.is_safe
	var me_at := Vector2(w_center()); var me_rad := 8.0; var dark_fires: Array = []
	if dark_now:
		dark_fires = _dark_fires()
		if world.players.has(net.my_pid): me_rad = float(world.sight(world.players[net.my_pid]))
	# only what is on screen, and in a big crowd no per-monster sway
	var scr := Rect2(-off - Vector2(80, 80), get_viewport_rect().size / zoom + Vector2(160, 160))
	var crowd := 0
	# 6.8.0: Godot draws neighbouring pieces that share a texture in one call. Drawn monster by monster
	# (shadow, sprite, life bar) the texture changed three times per monster: 500 to 800 draw calls in a
	# crowd, too many for old integrated GPUs and software renderers. Now the monsters go in layers.
	var vis_e: Array = [] # [e, c, sz, is_b, rk, ph, mod, eyes, stun, eflip, calm]
	for e in world.enemies:
		if not world.is_tile_visible(int(e["x"]), int(e["y"])): continue
		if e.get("stk", false) and World.Muts.hidden(e, me_at.x, me_at.y): continue # Hunted: seen only up close
		var c := off + Vector2(e["x"] * TILE, e["y"] * TILE)
		if not scr.has_point(c - off): continue
		crowd += 1
		var is_b: bool = (e["k"] == "B")
		var sz := (72.0 if int(e.get("bk", 0)) in [World.ARCHDEMON, World.VOID_LORD] else 46.0) if is_b else (30.0 if e["k"] in ["O", "T", "X", "D", "N", "Y"] else (22.0 if e.get("minion", false) and e["k"] == "S" else 26.0))
		if Deep.DEFS.has(e["k"]) or World.VoidR.DEFS.has(e["k"]): sz = float(World.enemy_def(e["k"])["px"]) * (0.75 if e.get("minion", false) else 1.0)
		elif int(e.get("bk", 0)) >= Deep.FIRST_ELDER: sz = 64.0
		var rk := int(e.get("rk", 0))
		if rk > 0: sz *= 1.0 + 0.08 * rk
		# Simple animation: idle bob, hit squash, chase wobble (all math, no textures)
		var ph := float(e["id"]) * 1.7
		var bob := sin(world.time_s * (7.0 if e.get("state", "") == "CHASE" else 3.0) + ph) * (2.0 if e.get("state", "") == "CHASE" else 1.0)
		if float(e.get("flash", 0.0)) > 0.0: sz *= 1.15
		c.y += bob
		var ecol := Color.WHITE if float(e.get("flash", 0.0)) > 0.0 else (
			Color(0.95, 0.78, 0.15) if e["k"] == "Q" else (Color(1.0, 0.5, 0.1) if e["k"] == "E" else (Color(0.3, 0.85, 0.75, 0.85) if e["k"] == "J" else (Color(0.62, 0.66, 0.75) if e["k"] == "N" else (Color(1.0, 0.2, 0.2) if is_b and e.get("enr", false) else (
			Color(0.75, 0.15, 0.45) if is_b else (
			Color(0.45, 0.75, 0.95, 0.72) if e["k"] in ["R", "X"] else (
			Color(0.55, 0.58, 0.62) if e["k"] == "T" else (
			Color(0.72, 0.12, 0.22) if e["k"] in ["V", "D"] else (
			Color(0.65, 0.25, 0.85) if e["k"] in ["W", "H", "L", "Z"] else (
			Color(0.9, 0.55, 0.2) if e["k"] == "A" else Color(0.85, 0.28, 0.3))))))))))))
		_seen_enemies[int(e["id"])] = [float(e["x"]), float(e["y"]), ecol, str(e["k"])]
		var mod := Color.WHITE
		if float(e.get("flash", 0.0)) > 0.0: mod = Color(3, 3, 3)
		if float(e.get("fuse", 0.0)) > 0.0 and int(world.time_s * 12.0) % 2 == 0: mod = Color(3, 2, 2)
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
		var eflip := world.players.has(net.my_pid) and float(world.players[net.my_pid]["x"]) > float(e["x"])
		vis_e.append([e, c, sz, is_b, rk, ph, mod, eyes, stun, eflip, crowd > 60])
	# Layer 1, the dot texture under the monsters: shadows and glows
	for v in vis_e:
		var e: Dictionary = v[0]; var c: Vector2 = v[1]; var sz: float = v[2]
		if e["k"] == "Q": _glow(c, 26.0 + sin(world.time_s * 8.0) * 3.0, Color(1.0, 0.85, 0.2, 0.6))
		_shadow(c + Vector2(0, sz * 0.42), sz * 0.42)
		if int(e.get("bk", -1)) == World.ARCHDEMON: _glow(c, sz * (1.15 + sin(world.time_s * 4.0) * 0.08), Color(1.0, 0.4, 0.05, 0.6))
		elif int(e.get("bk", -1)) == World.VOID_LORD: _glow(c, sz * (1.2 + sin(world.time_s * 2.5) * 0.12), Color(0.55, 0.2, 1.0, 0.65))
		if int(v[4]) > 0: _glow(c, sz * 1.05, Deep.RANK_COL[int(v[4]) - 1])
		if str(e.get("affix", "")) != "": _glow(c, sz * 0.95, Color(1.0, 0.8, 0.2, 0.55))
	# Layer 2, lines and rings under the monsters
	for v in vis_e:
		var e: Dictionary = v[0]; var c: Vector2 = v[1]; var sz: float = v[2]
		if float(e.get("tele_t", 0.0)) > 0.0:
			draw_line(c, c + Vector2(e["chg_dx"], e["chg_dy"]) * 70.0, Color(1.0, 0.2, 0.2, 0.85), 3.0)
		if int(e["id"]) == _target: # the one under the cursor
			draw_set_transform((c + Vector2(0, sz * 0.42)) * zoom, 0.0, Vector2(1.0, 0.45) * zoom)
			draw_arc(Vector2.ZERO, sz * 0.62, 0.0, TAU, 28, Color(1.0, 0.3, 0.2, 0.9), 3.0)
			draw_set_transform(Vector2.ZERO, 0.0, Vector2(zoom, zoom))
		if float(e.get("fuse", 0.0)) > 0.0 and int(world.time_s * 12.0) % 2 == 0:
			draw_arc(c, 1.8 * TILE, 0.0, TAU, 28, Color(1.0, 0.3, 0.1, 0.7), 2.0)
		if e.get("wanted", false): # the bounty target: a red ring and a mark over its head
			draw_arc(c, sz * 0.85, 0.0, TAU, 32, Color(1.0, 0.25, 0.2, 0.9), 3.0)
		if int(e.get("nem", 0)) > 0: # the nemesis: a double red ring and its name over its head
			var nc := World.Nemesis.COL
			draw_arc(c, sz * (0.9 + sin(world.time_s * 4.0) * 0.05), 0.0, TAU, 32, Color(nc, 0.95), 3.0)
			draw_arc(c, sz * 1.05, 0.0, TAU, 32, Color(nc, 0.5), 2.0)
		if int(e.get("shd", 0)) > 0: draw_arc(c, sz * 0.7, 0.0, TAU, 32, Color(0.6, 0.9, 1.0, 0.95), 3.5)
	# Layer 3, the actors texture: the monsters themselves and the flames on burning ones
	for v in vis_e:
		var e: Dictionary = v[0]; var c: Vector2 = v[1]; var sz: float = v[2]; var ph: float = v[5]
		var mod: Color = v[6]; var stun: bool = v[8]; var eflip: bool = v[9]
		var spx := sz * 1.6
		if v[10] and float(e.get("chg_t", 0.0)) <= 0.0 and float(e.get("tele_t", 0.0)) <= 0.0:
			_sprite(_monster_sprite(e), c, spx, eflip, mod)
		elif e["k"] in ["S", "J"]:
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
		if float(e.get("burn_t", 0.0)) > 0.0:
			_sprite("flame%d" % (int(world.time_s * 10.0 + ph) % 3), c + Vector2(sz * 0.3, -sz * 0.3), 18.0, false, Color(1, 1, 1, 0.85))
	# Layer 4, the dot texture over them: eyes in the dark, dazed stars, life bars
	for v in vis_e:
		var e: Dictionary = v[0]; var c: Vector2 = v[1]; var sz: float = v[2]
		if v[7]:
			var eye := c + Vector2(0, -sz * 0.2)
			for ex in [-3.5, 3.5]:
				_circ(eye + Vector2(ex, 0), 3.0, Color(1.0, 0.1, 0.05, 0.25)); _circ(eye + Vector2(ex, 0), 1.6, Color(1.0, 0.35, 0.2, 1.0))
		if v[8] and not e.get("ice", false): # little stars over a dazed head
			for k in 3:
				var sa := world.time_s * 5.0 + k * TAU / 3.0
				_circ(c + Vector2(cos(sa) * 10.0, -sz * 0.75 + sin(sa) * 3.0), 2.5, Color(1.0, 0.95, 0.4))
		_draw_hp(c - Vector2(sz * 0.5, sz * 0.5 + 9), sz, float(e["hp"]) / maxf(1.0, float(e["max_hp"])))
	# Layer 5, lines over them: the Necromancer's scythe, the boss pulse
	for v in vis_e:
		var e: Dictionary = v[0]; var c: Vector2 = v[1]; var sz: float = v[2]
		if e["k"] == "N":
			var fdir := Vector2(float(e.get("face_x", 1.0)), float(e.get("face_y", 0.0)))
			var sc := c + fdir * sz * 0.6
			var sp := Vector2(-fdir.y, fdir.x) * sz * 0.5
			draw_line(sc - sp, sc + sp, Color(0, 0, 0, 0.6), 5.0)
			draw_line(sc - sp, sc + sp, Color(0.85, 0.75, 0.3, 0.8), 2.5)
		if v[3]:
			var bpulse := sz * 0.9 + sin(world.time_s * 5.0) * 3.0
			draw_arc(c, bpulse, 0.0, TAU, 24, Color(0.95, 0.25, 0.65, 0.55), 2.0)
	# Layer 6, words over the heads
	for v in vis_e:
		var e: Dictionary = v[0]; var c: Vector2 = v[1]; var sz: float = v[2]; var is_b: bool = v[3]
		if int(e["id"]) == _target:
			if not is_b: _to(c + Vector2(-90, -sz * 0.5 - 14), str(e["name"]), 13, Color(1.0, 0.82, 0.72), 180, 1)
			var ft := World.Foes.of(e) # 6.6.0 its damage type, and what it fears
			_to(c + Vector2(-110, -sz * 0.5 - (30 if not is_b else 14)), _type_words(e), 11, World.Foes.COL.get(ft, UI_TEXT), 220, 1)
		if e.get("wanted", false): _to(c + Vector2(-40, -sz * 0.5 - 30), "WANTED", 11, Color(1.0, 0.45, 0.35), 80, 1)
		if int(e.get("nem", 0)) > 0: _to(c + Vector2(-90, -sz * 0.5 - 30), "NEMESIS LV %d" % int(e["nem"]), 11, World.Nemesis.COL.lerp(Color.WHITE, 0.3), 180, 1)

	_pt("enemies")
	if World.Muts.has(world, "Collapse") and not world.is_safe: # Collapse: the edge of the floor that still holds
		var cr := World.Muts.radius(world)
		if cr < float(world.mut_x.get("r0", 0.0)):
			var cc := off + world.stairs * TILE
			var pulse := 0.55 + 0.3 * sin(world.time_s * 5.0)
			draw_arc(cc, cr * TILE + 10.0, 0.0, TAU, 96, Color(1.0, 0.25, 0.1, pulse * 0.35), 20.0)
			draw_arc(cc, cr * TILE, 0.0, TAU, 96, Color(1.0, 0.4, 0.15, pulse), 4.0)
	# Crush: a beam to the victim, red for the soft ones and blue when a tank holds it
	for e in world.enemies:
		if e["k"] != "B" or float(e.get("cr_t", 0.0)) <= 0.0 or not world.players.has(str(e.get("cr_id", ""))): continue
		var cv: Dictionary = world.players[str(e["cr_id"])]
		var cb := off + Vector2(cv["x"], cv["y"]) * TILE
		var held := world.is_tank(cv)
		var ccol := Color(0.4, 0.75, 1.0) if held else Color(1.0, 0.25, 0.2)
		draw_line(off + Vector2(e["x"], e["y"]) * TILE, cb, Color(ccol, 0.55), 9.0 - 2.5 * float(e["cr_t"]))
		draw_arc(cb, 18.0 + 26.0 * float(e["cr_t"]) / World.CRUSH_T, 0.0, TAU, 24, ccol, 3.0)
		_to(cb + Vector2(-70, -46), "Tank holds" if held else "Crush", 18, ccol, 140, 1)

	# Spirit Totems (Shaman): pole + pulsing ring showing heal range
	for t in world.totems:
		var tc := off + Vector2(t["x"] * TILE, t["y"] * TILE)
		var fade := clampf(float(t["t"]) / 1.5, 0.3, 1.0)
		if t.get("kind", "") == "skel":
			# Summoner skeleton: a green eyed ally that hops while moving and lunges on a hit
			var hop := absf(sin(world.time_s * 9.0 + float(t["x"]) * 2.0 + float(t["y"]) * 2.0)) * 2.0 + (4.0 if float(t.get("hit_t", 0.0)) > 0.0 else 0.0)
			var mk := str(t.get("mk", "skel"))
			var msz: float = {"golem": 50.0, "demon": 88.0, "wolf": 34.0, "fgolem": 50.0, "igolem": 50.0, "plague": 44.0, "dead": 42.0, "seraph": 44.0, "imp": 36.0, "sprite": 36.0}.get(mk, 36.0)
			if mk == "demon" and t.get("merc", false): msz = 54.0 # the hired imp stays small
			var mspr: String = {"archer": "A0", "golem": "m_golem", "demon": "m_demon", "wolf": "m_wolf", "fgolem": "T0", "igolem": "T0", "sprite": "e0", "plague": "c0", "dead": "m0", "imp": "E0", "seraph": "n0"}.get(mk, "skel")
			if mk == "demon": _glow(tc, msz * 0.65 + sin(world.time_s * 5.0) * 5.0, Color(1.0, 0.4, 0.1, 0.4 * fade))
			_shadow(tc + Vector2(0, msz * 0.3), msz * 0.25)
			var mtint := Color(0.85, 1.0, 0.88, fade) if mk in ["skel", "archer", "golem"] else Color(1, 1, 1, fade)
			var sch_c: Variant = {"fgolem": Color(1.0, 0.55, 0.3), "igolem": Color(0.6, 0.85, 1.0), "plague": Color(0.6, 1.0, 0.5), "dead": Color(0.75, 1.0, 0.85), "seraph": Color(1.0, 0.95, 0.75)}.get(mk, null)
			if sch_c != null: # 6.5.0 school summons wear their school
				mtint = Color(sch_c, fade)
				_glow(tc, msz * 0.55, Color(sch_c, 0.35 * fade))
			if t.get("merc", false): # a mercenary: warm gold, with its name
				mtint = Color(World.Mercs.COL, fade)
				_to(tc + Vector2(-60, -msz * 0.62), str(World.Mercs.KINDS.get(str(t.get("mn", "")), ["Mercenary"])[0]), 10, World.Mercs.COL, 120, 1)
			_sprite(mspr, tc - Vector2(0, 3.0 + hop), msz, false, mtint)
			if t.has("mhp"): # Summoner minions: life, not time
				_rect(Rect2(tc + Vector2(-13, msz * 0.42 - 1), Vector2(26, 4)), Color(0, 0, 0, 0.7))
				_rect(Rect2(tc + Vector2(-12, msz * 0.42), Vector2(24.0 * clampf(float(t["hp"]) / maxf(1.0, float(t["mhp"])), 0.0, 1.0), 2)), Color(0.35, 1.0, 0.55) if float(t["hp"]) > float(t["mhp"]) * 0.35 else Color(1.0, 0.35, 0.3))
			else: _rect(Rect2(tc + Vector2(-9, msz * 0.42), Vector2(18.0 * clampf(float(t["t"]) / float(t.get("life", World.SKEL_LIFE)), 0.0, 1.0), 2)), Color(0.35, 1.0, 0.55))
			continue
		match str(t.get("kind", "")):
			"holy":
				var hr := float(t.get("r", 3.5)) * TILE
				_circ(tc, hr, Color(1.0, 0.85, 0.4, 0.08 * fade))
				_glow(tc, hr * 0.7, Color(1.0, 0.85, 0.4, 0.25 * fade))
				for k in 6: _sprite("spirit%d" % (k % 3), tc + Vector2.from_angle(world.time_s * 0.8 + k * TAU / 6.0) * hr * 0.85, 16.0, false, Color(1, 0.95, 0.7, 0.6 * fade))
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
				draw_arc(tc, float(t.get("r", 1.9)) * TILE, 0.0, TAU, 28, Color(1.0, 0.9, 0.7, 0.35), 2.0)
				continue
			"frost":
				var fr := float(t.get("r", 3.2)) * TILE
				_circ(tc, fr, Color(0.55, 0.8, 1.0, 0.14 * fade))
				draw_arc(tc, fr, 0.0, TAU, 40, Color(0.7, 0.9, 1.0, 0.55 * fade), 2.0)
				for k in 5:
					var fa := world.time_s * 1.5 + k * 1.3
					_sprite("ice%d" % (k % 8), tc + Vector2(cos(fa * 1.7), sin(fa)) * fr * 0.7, 22.0, false, Color(1, 1, 1, 0.6 * fade))
				continue
			"stormt":
				_shadow(tc + Vector2(0, 12), 10.0)
				_glow(tc - Vector2(0, 8), 26.0 + sin(world.time_s * 9.0) * 4.0, Color(0.6, 0.5, 1.0, 0.45 * fade))
				_sprite("totem", tc - Vector2(0, 4), 42.0, false, Color(0.8, 0.8, 1.0, fade))
				draw_arc(tc, float(t.get("r", 5.0)) * TILE, 0.0, TAU, 48, Color(0.6, 0.5, 1.0, 0.3 * fade), 1.5)
				continue
			"fire": # burning ground: Flame Wave, Meteor craters, Explosive Arrow
				var gr := float(t.get("r", 1.0)) * TILE
				var gf := clampf(float(t["t"]) / 1.0, 0.0, 1.0)
				_circ(tc, gr, Color(0.9, 0.25, 0.05, 0.22 * gf))
				_glow(tc, gr * 0.9, Color(1.0, 0.45, 0.1, 0.35 * gf))
				draw_arc(tc, gr, 0.0, TAU, 32, Color(1.0, 0.5, 0.15, 0.6 * gf), 2.0)
				var nf := clampi(int(gr / 14.0), 2, 7)
				for k in nf:
					var fa := k * TAU / nf + float(t["x"]) * 3.1
					var fr := gr * (0.25 + 0.55 * fmod(k * 0.618 + float(t["y"]), 1.0))
					_sprite("flame%d" % ((k + int(world.time_s * 8.0)) % 3), tc + Vector2(cos(fa), sin(fa)) * fr - Vector2(0, 6), 26.0 + 6.0 * sin(world.time_s * 9.0 + k), false, Color(1, 1, 1, 0.9 * gf))
				continue
			"toxic": # Smoke Bomb's poison cloud
				var cr2 := float(t.get("r", 2.4)) * TILE
				var cf := clampf(float(t["t"]) / 1.0, 0.0, 1.0)
				_circ(tc, cr2, Color(0.35, 0.75, 0.15, 0.2 * cf))
				for k in 5:
					var ca := world.time_s * 0.6 + k * TAU / 5.0
					_circ(tc + Vector2(cos(ca), sin(ca * 1.3)) * cr2 * 0.5, cr2 * 0.45, Color(0.45, 0.85, 0.2, 0.12 * cf))
				draw_arc(tc, cr2, 0.0, TAU, 36, Color(0.55, 1.0, 0.3, 0.45 * cf), 2.0)
				continue
			"bones": # Bone Shield: bones spin around the Summoner
				var br := float(t.get("r", 1.9)) * TILE
				for k in 4:
					var ba2 := world.time_s * 6.0 + k * TAU / 4.0
					_sprite("d_bone", tc + Vector2(cos(ba2), sin(ba2)) * br * 0.8, 24.0, false, Color(0.95, 0.95, 0.85, 0.9))
				draw_arc(tc, br, 0.0, TAU, 28, Color(0.9, 0.95, 1.0, 0.3), 1.5)
				continue
			"rain":
				draw_arc(tc, float(t.get("r", 1.9)) * TILE, 0.0, TAU, 32, Color(1.0, 0.8, 0.4, 0.5 * fade), 2.0)
				_circ(tc, float(t.get("r", 1.9)) * TILE, Color(0.9, 0.6, 0.3, 0.10))
				continue
		var sr := float(t.get("r", World.TOTEM_R)) * TILE
		_circ(tc, sr, Color(0.4, 1.0, 0.7, 0.06 * fade))
		draw_arc(tc, sr, 0.0, TAU, 40, Color(0.4, 1.0, 0.7, 0.35 * fade), 2.0)
		_shadow(tc + Vector2(0, 12), 10.0)
		_glow(tc - Vector2(0, 6), 22.0 + sin(world.time_s * 6.0) * 3.0, Color(0.4, 1.0, 0.75, 0.4 * fade))
		_sprite("totem", tc - Vector2(0, 4), 38.0, false, Color(1, 1, 1, fade))

	_pt("crush_totems")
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
		# Names stay hidden so they do not cover the fight: hover a hero, or hold the info key, to read it
		if ctl.held("info") or (get_local_mouse_position() / zoom).distance_to(c) < 30.0:
			var tag := "%s  %d" % [str(p["name"]).substr(0, Net.NAME_MAX), int(p["lv"])]
			_to(c + Vector2(-90, -38 - (12.0 if world.ev(p, "crown") > 0.0 else 0.0)), tag, 16, Color(1.0, 0.9, 0.55) if is_me else CLS_COL.get(str(p["cls"]), UI_TEXT).lightened(0.25), 180, 1)

	# The Reaper is seen even through walls and fog
	if world.reaper.get("on", false):
		var gp := off + Vector2(world.reaper["x"], world.reaper["y"]) * TILE + Vector2(0, sin(world.time_s * 2.5) * 4.0)
		_glow(gp, 60.0, Color(0.6, 0.0, 0.1, 0.55))
		_sprite("reaper", gp, 64.0, world.players.has(net.my_pid) and float(world.players[net.my_pid]["x"]) > float(world.reaper["x"]))

	fx.watch()
	fx.draw_world(off)
	_pt("players_reaper")
	# Floating damage numbers & particles
	for pt in particles:
		var pc := off + Vector2(pt["x"] * TILE, pt["y"] * TILE)
		var pcol: Color = pt["col"]; pcol.a = clampf(pt["t"] * 2.5, 0.0, 0.9)
		_circ(pc, float(pt["sz"]), pcol)
	# 6.8.0: outline and fill of a number sit on different font textures, so drawn number by number
	# each one cost two draw calls (160 numbers: 320). Now all outlines, then all fills, size by size.
	var fls: Array = [] # [centre, text, size, colour]
	for fl in world.floats:
		var c := off + Vector2(fl["x"] * TILE, fl["y"] * TILE)
		if c.x < -120.0 or c.y < -30.0 or c.x > vs.x + 20.0 or c.y > vs.y + 30.0: continue # off screen
		var col := Color(1.0, 0.9, 0.25) if fl["col"] == "crit" else (Color(0.35, 0.95, 0.55) if fl["col"] == "ok" else (Color(1.0, 0.35, 0.35) if fl["col"] == "err" else (Color(1.0, 0.85, 0.3) if fl["col"] == "gold" else Color.WHITE)))
		fls.append([c, str(fl["txt"]), 19 + (4 if float(fl["t"]) > 0.68 else 0), col])
	for fsz in [19, 23]:
		for f in fls: if f[2] == fsz: draw_string_outline(font, f[0], f[1], HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, 4, Color(0, 0, 0, 0.8))
	for fsz in [19, 23]:
		for f in fls: if f[2] == fsz: draw_string(font, f[0], f[1], HORIZONTAL_ALIGNMENT_LEFT, -1, fsz, f[3])

	_pt("floats")
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
	vs = screen_size
	if gfx_high(): draw_texture_rect(_vignette, Rect2(Vector2(-vs.x * 0.1, -vs.y * 0.1), vs * 1.2), false)
	_pt("vignette")
	if not Curses.no_map(world): _draw_minimap(vs) # Gloom takes the map
	_pt("minimap")
	_draw_boss_bar(vs, font)
	_draw_floor_banner(vs, font)
	_draw_enemy_radar(vs, font)

	_pt("bars_radar")
	_txt_defer = true
	_draw_hud(vs)
	_txt_flush()
	fx.draw_screen(vs)
	fx.draw_vote(vs)
	_pt("hud")
	if debug_on and status_msg.begins_with("DEBUG"):
		var dw := ThemeDB.fallback_font.get_string_size(status_msg, HORIZONTAL_ALIGNMENT_LEFT, -1, 15).x + 24.0
		_box(Rect2(vs.x * 0.5 - dw * 0.5, vs.y - 168, dw, 24), Color(0.12, 0.02, 0.03, 0.85), UI_RED, 6)
		_t(Vector2(vs.x * 0.5 - dw * 0.5, vs.y - 151), status_msg, 13, Color(1.0, 0.55, 0.5), dw, 1)

	cat.draw_card(vs)
	if talent_open and world.players.has(net.my_pid): skills.draw(vs, world.players[net.my_pid])
	if map_open and not Curses.no_map(world): _draw_big_map(vs, font)
	if inv_open and world.players.has(net.my_pid): bag.draw(vs)
	if (ctl.held("info") or force_tab) and not (inv_open or talent_open or pause_open): _draw_tab_panel(vs, font)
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
			"*": col = Color(0.75, 0.95, 1.0)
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
		if it["k"] == "Y" and world.is_tile_explored(int(it["x"]), int(it["y"])): marks.append([Vector2(it["x"], it["y"]), 2.0, Pylons.COL.get(str(it.get("pk", "")), Color.WHITE)])
		elif it["k"] == "B" and world.is_tile_explored(int(it["x"]), int(it["y"])): marks.append([Vector2(it["x"], it["y"]), 2.2, UI_VIOLET])
		elif it["k"] == "A" and world.is_tile_explored(int(it["x"]), int(it["y"])): marks.append([Vector2(it["x"], it["y"]), 2.2, Pacts.COL])
	for e in world.enemies: # the nemesis is always on the map
		if int(e.get("nem", 0)) > 0: marks.append([Vector2(e["x"], e["y"]), 2.6, World.Nemesis.COL])
	if Bounties.active(world) and Bounties.kind(world) == "wanted": # the bounty target is always on the map
		for e in world.enemies:
			if e.get("wanted", false): marks.append([Vector2(e["x"], e["y"]), 2.4, Color(1.0, 0.25, 0.2)])
	for po in world.portals:
		if world.is_tile_explored(int(po[0]), int(po[1])): marks.append([Vector2(po[0], po[1]), 2.0, [Color(0.3, 0.8, 1.0), Color(1.0, 0.6, 0.2), Color(0.85, 0.4, 1.0)][int(po[2]) % 3]])
	if world.reaper.get("on", false): marks.append([Vector2(world.reaper["x"], world.reaper["y"]), 3.0, Color.BLACK]); marks.append([Vector2(world.reaper["x"], world.reaper["y"]), 1.8, Color(1, 0, 0)])
	for ru in world.runes:
		if world.is_tile_explored(int(ru["x"]), int(ru["y"])): marks.append([Vector2(ru["x"], ru["y"]), 2.2, Color(0.35, 1.0, 0.85) if int(ru["st"]) == 2 else Color(0.5, 0.7, 1.0)])
	if not world.trial.is_empty() and world.is_tile_explored(int(world.trial["x"]), int(world.trial["y"])):
		marks.append([Vector2(world.trial["x"], world.trial["y"]), 2.0, Color(0.78, 0.5, 1.0)])
	var radar := _radar_on() # once, not once per monster (it counts the floor)
	for e in world.enemies:
		if e.get("stk", false) and World.Muts.hidden(e, w_center().x, w_center().y): continue # Hunted
		if radar or world.is_tile_visible(int(e["x"]), int(e["y"])): marks.append([Vector2(e["x"], e["y"]), 1.6, Color(0.95, 0.25, 0.3)])
	for it in world.items:
		if it["k"] in ["G", "M"] and str(it.get("o", "")) == net.my_pid and world.is_tile_explored(int(it["x"]), int(it["y"])): marks.append([Vector2(it["x"], it["y"]), 1.5, Color(0.8, 0.55, 1.0)])
	if world.event.get("k", "") == "merchant" and world.is_tile_explored(int(world.event["x"]), int(world.event["y"])): marks.append([Vector2(world.event["x"], world.event["y"]), 2.4, Color(0.6, 0.95, 1.0)])
	for g in world.pings:
		var pulse := 2.4 + sin(world.time_s * 8.0) * 0.8
		marks.append([Vector2(g["x"], g["y"]), pulse + 1.0, Color.BLACK]); marks.append([Vector2(g["x"], g["y"]), pulse, PING_COL.get(str(g["k"]), Color.WHITE)])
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

func _big_map_rect(vs: Vector2) -> Rect2:
	var scale := minf((vs.x - 120.0) / world.w, (vs.y - 140.0) / world.h)
	var size := Vector2(world.w, world.h) * scale
	return Rect2((vs - size) * 0.5, size)

func _draw_big_map(vs: Vector2, font: Font) -> void:
	var bounds := _big_map_rect(vs)
	var ox := bounds.position.x; var oy := bounds.position.y
	var mw := bounds.size.x; var mh := bounds.size.y
	var s := mw / world.w
	draw_rect(Rect2(Vector2(ox - 12, oy - 30), Vector2(mw + 24, mh + 44)), Color(0.03, 0.04, 0.07, 0.94))
	draw_rect(Rect2(Vector2(ox - 12, oy - 30), Vector2(mw + 24, mh + 44)), Color(0.3, 0.45, 0.65), false, 2.0)
	draw_string(font, Vector2(ox, oy - 10), "FLOOR %d  |  %s to close  |  %s or middle mouse to ping" % [world.floor_num, ctl.name("map"), ctl.name("ping")], HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color(0.4, 0.82, 1.0))
	_update_map_tex()
	draw_texture_rect(_map_tex, bounds, false)
	_draw_map_marks(Vector2(ox, oy), Rect2(0, 0, world.w, world.h), s, clampf(s * 0.35, 1.0, 2.2))

func _rarity_col(r: String) -> Color:
	match r:
		"Uncommon": return Color(0.35, 0.90, 0.45)
		"Rare": return Color(0.35, 0.65, 1.0)
		"Epic": return Color(0.75, 0.40, 1.0)
		"Legendary": return Color(1.0, 0.65, 0.15)
		"Mythic": return Color(1.0, 0.25, 0.45)
		"Ancient": return Color(1.0, 0.92, 0.35)
		"Void": return Color(0.55, 1.0, 0.92) # starlight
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
var _auto_gpu := ""     # the GPU that AUTO already found too slow on this PC (settings.cfg video/auto_low_gpu)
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
		_auto_gpu = str(cf.get_value("video", "auto_low_gpu", ""))
		zoom = clampf(float(cf.get_value("video", "zoom", 0.7)), 0.65, 1.0)
		vsync_on = bool(cf.get_value("video", "vsync", false))
		fullscreen = bool(cf.get_value("video", "fullscreen", false))
		_win_saved = {"size": cf.get_value("window", "size", Vector2i.ZERO), "pos": cf.get_value("window", "pos", Vector2i.ZERO), "max": cf.get_value("window", "max", false)}
		ctl.load_from(cf)
		audio.music_vol = clampi(int(cf.get_value("audio", "music", 60)), 0, 100)
		audio.sound_vol = clampi(int(cf.get_value("audio", "sound", 80)), 0, 100)
		hero_name = Net.clean_name(str(cf.get_value("player", "name", "")), "")
		player_id = str(cf.get_value("player", "id", "")).substr(0, 32)
	net.my_name = hero_name
	if player_id == "":
		player_id = "%08x%08x" % [randi(), randi()]
		_save_settings()
	net.my_id = player_id
	_gfx_low = _starts_low()
	_apply_gfx()
	_window_setup()

## VSync off means no cap at all on High. VSync on follows the screen. Low keeps 30 for weak PCs.
func _apply_fps_cap() -> void:
	if not gfx_high(): Engine.max_fps = 30
	elif vsync_on: Engine.max_fps = _screen_hz()
	else: Engine.max_fps = 0

## Refresh rate of the screen the window is on, 60 to 240. Unknown (some Wayland setups) counts as 144.
func _screen_hz() -> int:
	var hz := DisplayServer.screen_get_refresh_rate(DisplayServer.window_get_current_screen())
	if hz <= 0.0: hz = 144.0
	return clampi(int(round(hz)), 60, 240)

func _apply_gfx() -> void:
	var hi := gfx_high()
	_apply_fps_cap()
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
	cf.set_value("video", "fullscreen", fullscreen)
	if _auto_gpu != "": cf.set_value("video", "auto_low_gpu", _auto_gpu)
	if not _win_saved.is_empty() and _win_saved.get("size", Vector2i.ZERO) != Vector2i.ZERO:
		cf.set_value("window", "size", _win_saved["size"]); cf.set_value("window", "pos", _win_saved["pos"]); cf.set_value("window", "max", _win_saved["max"])
	ctl.save_to(cf)
	cf.set_value("audio", "music", audio.music_vol); cf.set_value("audio", "sound", audio.sound_vol)
	cf.set_value("player", "name", hero_name); cf.set_value("player", "id", player_id)
	cf.save("user://settings.cfg")

# ---------- The window: a size that suits the screen, full screen on F11 / Alt+Enter ----------
var fullscreen := false
var _win_saved := {}         # last windowed size, position and maximized flag (settings.cfg [window])
var _window_managed := false # false in tests and when the command line sets the window

## The project opens 800x560, tiny on a big monitor and too tall for a 1024x600 netbook. The first
## start picks the biggest 10:7 window that fits 85% of the screen, later starts bring back the last
## one (if it is still on a screen), and full screen comes back too.
func _window_setup() -> void:
	if DisplayServer.get_name() == "headless": return
	if "--script" in OS.get_cmdline_args() or OS.get_environment("MICRORPG_KEEP_WINDOW") == "1": return
	# The engine eats --resolution, --fullscreen and --maximized, so their mark is a window that
	# is no longer the project's plain 800x560: then the command line chose it, leave it alone
	var w := get_window()
	if w.mode != Window.MODE_WINDOWED or w.size != Vector2i(800, 560): return
	_window_managed = true
	if not _restore_window(): _default_window()
	if fullscreen: get_window().mode = Window.MODE_FULLSCREEN

func _default_window() -> void:
	var r := fit_window(DisplayServer.screen_get_usable_rect(DisplayServer.window_get_current_screen()))
	if r.size == Vector2i.ZERO: return
	DisplayServer.window_set_size(r.size)
	DisplayServer.window_set_position(r.position)

## The biggest 10:7 window inside 85% of a screen's free area, centered (empty on a broken screen size)
static func fit_window(area: Rect2i) -> Rect2i:
	if area.size.x < 200 or area.size.y < 200: return Rect2i()
	var k := minf(area.size.x * 0.85 / 800.0, area.size.y * 0.85 / 560.0)
	var sz := Vector2i(int(800 * k), int(560 * k))
	return Rect2i(area.position + (area.size - sz) / 2, sz)

## A saved window comes back only if its title bar is still on a screen that holds it (monitors
## change, laptops undock)
static func window_fits(sz: Vector2i, pos: Vector2i, areas: Array) -> bool:
	if sz.x < 320 or sz.y < 224: return false
	for area in areas:
		if area.has_point(pos + Vector2i(mini(sz.x, 120), 8)) and sz.x <= area.size.x and sz.y <= area.size.y: return true
	return false

func _restore_window() -> bool:
	var sz: Variant = _win_saved.get("size", Vector2i.ZERO)
	var pos: Variant = _win_saved.get("pos", Vector2i.ZERO)
	if not (sz is Vector2i and pos is Vector2i): return false
	var areas: Array = []
	for i in DisplayServer.get_screen_count(): areas.append(DisplayServer.screen_get_usable_rect(i))
	if not window_fits(sz, pos, areas): return false
	DisplayServer.window_set_size(sz)
	DisplayServer.window_set_position(pos)
	if bool(_win_saved.get("max", false)): get_window().mode = Window.MODE_MAXIMIZED
	return true

## Keeps the windowed size and place (not the full screen one) for the next start
func _remember_window() -> void:
	if not _window_managed: return
	var w := get_window()
	if w.mode == Window.MODE_WINDOWED:
		_win_saved = {"size": w.size, "pos": w.position, "max": false}
	elif w.mode == Window.MODE_MAXIMIZED and not _win_saved.is_empty():
		_win_saved["max"] = true

func _set_fullscreen(on: bool) -> void:
	if DisplayServer.get_name() == "headless": return
	var w := get_window()
	if on and not fullscreen: _remember_window()
	fullscreen = on
	if on: w.mode = Window.MODE_FULLSCREEN
	else:
		w.mode = Window.MODE_WINDOWED
		if not _restore_window() and _window_managed: _default_window()
	_save_settings()

func _cycle_gfx() -> void:
	gfx_mode = (gfx_mode + 1) % 3
	_gfx_low = _starts_low(); _slow_t = 0.0
	_apply_gfx(); _save_settings()

## Name of the GPU the game draws with ("" without a screen)
static func gpu_id() -> String:
	if DisplayServer.get_name() == "headless": return ""
	return (RenderingServer.get_video_adapter_vendor() + " " + RenderingServer.get_video_adapter_name()).strip_edges()

## AUTO starts on Low without a real GPU (Windows' Basic Render Driver, Mesa llvmpipe, SwiftShader:
## the processor paints every pixel) and on a GPU that already ran too slow on this PC, so a weak
## PC does not stutter through the first seconds of every session.
func _starts_low() -> bool:
	var gpu := gpu_id()
	if gpu == "": return false
	return gpu == _auto_gpu or soft_gpu(gpu)

## A "GPU" that is really the processor painting
static func soft_gpu(name: String) -> bool:
	var n := name.to_lower()
	for soft in ["llvmpipe", "softpipe", "swiftshader", "basic render", "swrast", "software rasterizer"]:
		if soft in n: return true
	return false

# Auto: six seconds in a row under 40 FPS during play turn the low graphics on (and stay on for this GPU)
func _gfx_watch(dt: float) -> void:
	if gfx_mode != 0 or _gfx_low or not get_window().has_focus(): return
	_slow_t = _slow_t + dt if Engine.get_frames_per_second() < 40.0 else 0.0
	if _slow_t > 6.0:
		_gfx_low = true
		_auto_gpu = gpu_id()
		world.log_line = "Low graphics on for this PC"
		_apply_gfx(); _save_settings()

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
	elif off.has("wt") and str(off.get("slot", "")) == "weapon": out.append("~%s_%d" % [Items.kind_of(off), Items.tier_of(off)]) # 6.3.0 a weapon in the off hand: the same picture, mirrored
	else: out.append("off_" + cls)
	return out

func _draw_doll(cls: String, gear: Dictionary, c: Vector2, px: float, flip := false, mod := Color.WHITE) -> void:
	var layers := _doll(cls, gear)
	var o := px / 26.0 # a dark outline around the whole hero, then the layers
	var oc := Color(0.05, 0.03, 0.07, 0.85 * mod.a)
	for d in [Vector2(o, 0), Vector2(-o, 0), Vector2(0, o), Vector2(0, -o)]:
		for n in layers:
			if n.begins_with("~"): _sprite(n.substr(1), c + d, px, not flip, Color(0, 0, 0, oc.a))
			else: _sprite(n, c + d, px, flip, Color(0, 0, 0, oc.a))
	for n in layers:
		if n.begins_with("~"): _sprite(n.substr(1), c, px, not flip, mod)
		else: _sprite(n, c, px, flip, mod)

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
	["d_bone", "d_moss2"], ["d_mold2", "d_mold3", "d_moss1"], ["d_bone", "blood3"], ["d_bone", "blood1", "d_mold4"], ["blood4", "blood5", "d_mold1", "goo1"], ["d_bone", "blood0", "blood6"], ["d_bone", "blood2", "blood5", "d_bone"], ["d_bone", "d_mold4", "d_bone", "blood6"]]

func _cell(col: int, row: int) -> Rect2:
	return Rect2(col * 34 + 1, row * 34 + 1, 32, 32)

func _draw_ground() -> void:
	var gt0 := Time.get_ticks_usec()
	_draw_ground_real()
	if _prof_on: _prof["ground_redraw"] = int(_prof.get("ground_redraw", 0)) + Time.get_ticks_usec() - gt0; _prof["ground_n"] = int(_prof.get("ground_n", 0)) + 1

func _draw_ground_real() -> void:
	_ground_anim.clear()
	if world.grid.is_empty(): return
	var c := _ground; var font := ThemeDB.fallback_font
	var hi := gfx_high()
	var row_n := World.BIOMES.size() if world.is_safe else world.biome_idx()
	var special := World.BIOMES.size() + 1
	var tint: Color = [Color.WHITE, Color(1.12, 0.86, 0.94), Color(0.84, 1.1, 0.92), Color(1.14, 1.04, 0.78), Color(0.86, 0.94, 1.2)][(world.realm_tier() - 1) % 5]
	var liq: Array = LIQUIDS[world.liquid()]
	var dark := world.dark or world.mutator == "Darkness"
	var vd_stars := world.biome_idx() == World.VOID and gfx_high()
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
	var shades: Array = [] # [rect, src, col, transpose] on the _dot texture, drawn after all tiles: one batch, not one per tile
	var torches: Array = []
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
					shades.append([Rect2(pos + Vector2(0, TILE - 12.0), Vector2(TILE, 12)), Rect2(8, 8, 40, 40), Color(0, 0, 0, 0.5), false])
					shades.append([Rect2(pos + Vector2(0, TILE - 13.0), Vector2(TILE, 1.5)), Rect2(8, 8, 40, 40), Color(lc.r, lc.g, lc.b, 0.22), false])
					# Torches hang on the walls of the lit floors
					if not dark and not world.is_safe and hs % 9 == 0 and ch == "#" and world.is_tile_explored(x, y + 1):
						torches.append([rc, Color.WHITE if vis else Color(0.6, 0.6, 0.6)])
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
				shades.append([Rect2(pos, Vector2(TILE, 16)), Rect2(192, 0, 64, 64), ao, false])
			if x > 0 and row[x - 1] in ["#", "%"]:
				shades.append([Rect2(pos, Vector2(12, TILE)), Rect2(192, 0, 64, 64), Color(0, 0, 0, 0.4), true])
			if x + 1 < row.length() and row[x + 1] in ["#", "%"]:
				shades.append([Rect2(pos + Vector2(TILE, 0), Vector2(-12, TILE)), Rect2(192, 0, 64, 64), Color(0, 0, 0, 0.4), true])
			# Bones, mould and moss lie around, the kind follows the biome
			if ch == "." and hi and hs % 100 < 7 and not world.is_safe:
				over.append(["decal", pos, hs, lc])
			match ch:
				">":
					if world.stairs_unlocked(): _ground_anim.append([mid, 34.0, 3.0, Color(1.0, 0.85, 0.3, 0.3), true])
					over.append([">", pos])
				"^":
					if vis: over.append([ch, pos])
				"M", "&", "~", "b", "B", "*": over.append([ch, pos])
				_: pass
			if ch == "B": _ground_anim.append([mid, 120.0, 7.0, Color(1.0, 0.55, 0.18, 0.30), true])
			elif ch == "*": # a fallen star of the Void: cold light that breathes
				_ground_anim.append([mid, 150.0, 2.2 + float(hs % 5) * 0.3, Color(0.55, 0.85, 1.0, 0.30), true])
				_ground_anim.append([mid, 46.0, 6.0, Color(0.95, 0.98, 1.0, 0.55), true])
			elif vd_stars and vis and ch == "." and hs % 4 == 0 and _fire_at(at) > 0.4:
				# stardust twinkles on the floor around the stars
				_ground_anim.append([pos + Vector2(float(hs % 28) + 2.0, float((hs >> 5) % 28) + 2.0), 1.2 + float(hs % 3) * 0.5, 4.0 + float(hs % 7), Color(0.8, 0.95, 1.0, 0.85)])
			elif ch == "&": _ground_anim.append([mid, 30.0, 4.5, Color(0.25, 0.9, 0.95, 0.35), true])
			elif ch == "~": _ground_anim.append([mid, 30.0, 3.8, Color(0.3, 0.55, 1.0, 0.4), true])
	for sd in shades: c.draw_texture_rect_region(_dot, sd[0], sd[1], sd[2], sd[3])
	for tc in torches: c.draw_texture_rect_region(TILES, tc[0], _cell(9, special), tc[1])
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
				if not world.stairs_unlocked(): c.draw_string(font, pos + Vector2(12, 26), "X", HORIZONTAL_ALIGNMENT_LEFT, -1, 20, Color(1.0, 0.45, 0.4))
			"M": _sprite("merchant", mid - Vector2(0, 3), 38.0, false, Color.WHITE, c)
			"^": _sprite("spikes", mid, 36.0, false, Color.WHITE, c)
			"&": _sprite("shrine", mid - Vector2(0, 4), 38.0, false, Color.WHITE, c)
			"~": _sprite("spring", mid - Vector2(0, 2), 38.0, false, Color.WHITE, c)
			"b": _sprite("brazier", mid, 34.0, false, Color(0.75, 0.75, 0.8), c)
			"*":
				var pts := PackedVector2Array()
				for k in 8: pts.append(mid + Vector2.from_angle(k * TAU / 8.0 - PI * 0.5) * (14.0 if k % 2 == 0 else 4.0))
				c.draw_colored_polygon(pts, Color(0.75, 0.92, 1.0, 0.95))
				c.draw_circle(mid, 4.0, Color.WHITE)
			_: _sprite("fire%d" % (int(pos.x / TILE + pos.y / TILE) % 3), mid - Vector2(0, 4), 36.0, false, Color.WHITE, c)
	if not hi: # no moving lights on the low graphics: the same ones, still
		for an in _ground_anim:
			if an.size() > 4: c.draw_texture_rect_region(_dot, Rect2(an[0] - Vector2(an[1], an[1]), Vector2(an[1], an[1]) * 2.0), Rect2(128, 0, 64, 64), an[3])


# How much light reaches a spot of a dark floor, 0 to 1: the hero's torch and the lit braziers
func _dark_near(at: Vector2, me: Vector2, rad: float, _fires: Array = []) -> float:
	var near := pow(clampf(1.0 - at.distance_to(me) / (rad + 0.6), 0.0, 1.0), 1.3)
	return maxf(near, _fire_at(at))

## Light of the lit braziers and the stars, one value per tile. Rebuilt only when a light or the map
## changes: before, every tile on screen and every enemy measured the distance to every light
## each frame, and a starlit arena of the Void has dozens of them.
var _fl_key := []
var _fl := PackedFloat32Array()
func _fire_at(at: Vector2) -> float:
	var key := [world.map_rev, world.floor_num, world._lit.size(), world.w]
	if key != _fl_key:
		_fl_key = key
		_fl = PackedFloat32Array(); _fl.resize(world.w * world.grid.size())
		var rr := World.BRAZIER_RAD + 1.5; var reach := int(ceil(rr * 1.1))
		for q in world._lit:
			var f := Vector2(q.x + 0.5, q.y + 0.5)
			for y in range(maxi(0, q.y - reach), mini(world.grid.size(), q.y + reach + 1)):
				for x in range(maxi(0, q.x - reach), mini(world.w, q.x + reach + 1)):
					var v := clampf(1.1 - Vector2(x + 0.5, y + 0.5).distance_to(f) / rr, 0.0, 1.0)
					var i := y * world.w + x
					if v > _fl[i]: _fl[i] = v
	var ix := int(at.x); var iy := int(at.y)
	if ix < 0 or iy < 0 or ix >= world.w or iy >= world.grid.size(): return 0.0
	return _fl[iy * world.w + ix]

func _dark_fires() -> Array:
	var out: Array = []
	for q in world._lit: out.append(Vector2(q.x + 0.5, q.y + 0.5))
	return out

func w_center() -> Vector2:
	if not world.players.has(net.my_pid): return Vector2(10, 7)
	return Vector2(floor(world.players[net.my_pid]["x"]) + 0.5, floor(world.players[net.my_pid]["y"]) + 0.5)

# ---------- UI kit: cheap boxes, bars and buttons shared by every screen ----------
const UI_BG := Color(0.06, 0.055, 0.07, 0.96)
const UI_CARD := Color(0.11, 0.10, 0.13, 0.96)
const UI_HOVER := Color(0.20, 0.16, 0.12, 0.98)
const UI_LINE := Color(0.32, 0.27, 0.20)
const UI_TEXT := Color(0.95, 0.93, 0.88)
const UI_DIM := Color(0.68, 0.64, 0.57)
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

const ALIGN := [HORIZONTAL_ALIGNMENT_LEFT, HORIZONTAL_ALIGNMENT_CENTER, HORIZONTAL_ALIGNMENT_RIGHT]
## 6.8.0 while the HUD draws, its words wait here and go out together after it: one batch per text size
## instead of a new one at every word between the boxes and icons (about 100 fewer draw calls a frame)
var _txt_q: Array = []
var _txt_defer := false

# Text at baseline p. al: 0 left, 1 center, 2 right (inside width w)
func _t(p: Vector2, s: String, size := 13, col := UI_TEXT, w := -1.0, al := 0) -> void:
	if _txt_defer:
		_txt_q.append([p, s, size, col, w, al, false]); return
	draw_string(ThemeDB.fallback_font, p, s, ALIGN[al], w, fs(size), col)

func _to(p: Vector2, s: String, size := 13, col := UI_TEXT, w := -1.0, al := 0) -> void:
	if _txt_defer:
		_txt_q.append([p, s, size, col, w, al, true]); return
	draw_string_outline(ThemeDB.fallback_font, p, s, ALIGN[al], w, fs(size), 4, Color(0, 0, 0, 0.85 * col.a))
	_t(p, s, size, col, w, al)

## Draws the words the HUD left waiting: every outline first, then the letters, each size together
func _txt_flush() -> void:
	_txt_defer = false
	if _txt_q.is_empty(): return
	var font := ThemeDB.fallback_font
	var sizes: Array = []
	for q in _txt_q: if not q[2] in sizes: sizes.append(q[2])
	sizes.sort()
	for k in sizes:
		for q in _txt_q:
			if q[6] and q[2] == k: draw_string_outline(font, q[0], q[1], ALIGN[q[5]], q[4], fs(k), 4, Color(0, 0, 0, 0.85 * q[3].a))
	for k in sizes:
		for q in _txt_q:
			if q[2] == k: draw_string(font, q[0], q[1], ALIGN[q[5]], q[4], fs(k), q[3])
	_txt_q.clear()

## The UI font (Source Sans 3) is drawn a little larger than the sizes the layout was made with
static func fs(size: int) -> int:
	return size + 2 if size >= 11 else size + 3

## Width of a text in the UI font at a layout size
func tw(s: String, size: int) -> float:
	return ThemeDB.fallback_font.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs(size)).x

func _bar(r: Rect2, ratio: float, col: Color, label := "") -> void:
	draw_rect(r, Color(0, 0, 0, 0.65))
	var f := Rect2(r.position + Vector2(1, 1), Vector2((r.size.x - 2.0) * clampf(ratio, 0.0, 1.0), r.size.y - 2.0))
	draw_rect(f, col)
	if r.size.y >= 8.0: draw_rect(Rect2(f.position, Vector2(f.size.x, f.size.y * 0.4)), Color(1, 1, 1, 0.18))
	if label != "": _to(Vector2(r.position.x, r.position.y + r.size.y * 0.5 + 4.0), label, 11, UI_TEXT, r.size.x, 1)

func _btn(r: Rect2, act: Callable, sel := false, accent := UI_BLUE) -> bool:
	_btns.append([r, act])
	var hov := r.has_point(get_local_mouse_position())
	var on := hov or sel
	_grad(r, UI_HOVER.lerp(accent, 0.12) if on else UI_CARD.lightened(0.04), UI_HOVER.darkened(0.5) if on else UI_CARD.darkened(0.45))
	_box(r, Color(0, 0, 0, 0), accent if on else UI_LINE, 5, 2 if on else 1)
	draw_rect(Rect2(r.position + Vector2(3, 1), Vector2(r.size.x - 6, 1)), Color(1, 1, 1, 0.12 if on else 0.05))
	if sel: draw_rect(Rect2(r.position + Vector2(2, 4), Vector2(3, r.size.y - 8)), accent)
	return hov

## A vertical gradient
func _grad(r: Rect2, top: Color, bottom: Color) -> void:
	draw_polygon(PackedVector2Array([r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]), PackedColorArray([top, top, bottom, bottom]))

## A dark sunken area inside a panel
func _inset(r: Rect2) -> void:
	_box(r, Color(0.03, 0.028, 0.035, 0.75), Color(0.22, 0.18, 0.13), 6, 1)
	draw_rect(Rect2(r.position + Vector2(2, 1), Vector2(r.size.x - 4, 2)), Color(0, 0, 0, 0.5))

## A thin golden line with a diamond in the middle
func _rule(p: Vector2, w: float) -> void:
	draw_line(p, p + Vector2(w, 0), Color(0.55, 0.42, 0.2, 0.7), 1.0)
	_diamond(p + Vector2(w * 0.5, 0), 3.5, UI_GOLD)

func _diamond(c: Vector2, s: float, col: Color) -> void:
	draw_colored_polygon(PackedVector2Array([c + Vector2(0, -s), c + Vector2(s, 0), c + Vector2(0, s), c + Vector2(-s, 0)]), col)

## A framed box: dark gradient, double golden border, diamonds on the corners
func _frame(r: Rect2, accent := UI_GOLD) -> void:
	_box(r.grow(3), Color(0, 0, 0, 0.55), Color(0, 0, 0, 0), 9)
	_grad(r, Color(0.10, 0.09, 0.11, 0.98), Color(0.035, 0.03, 0.04, 0.98))
	_box(r, Color(0, 0, 0, 0), Color(0.62, 0.48, 0.24), 4, 2)
	_box(r.grow(-4), Color(0, 0, 0, 0), Color(accent, 0.22), 3, 1)
	for c in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
		_diamond(c, 6.0, Color(0.1, 0.08, 0.06)); _diamond(c, 4.0, accent)

var title_font: Font
## Every text of the game uses Source Sans 3 (OFL, fonts/OFL-SourceSans3.txt), semibold; the engine's own font stays as a fallback for rare glyphs
func _load_ui_font() -> void:
	if not ResourceLoader.exists("res://fonts/SourceSans3.ttf"): return
	var ff: Variant = load("res://fonts/SourceSans3.ttf")
	if not ff is FontFile or ThemeDB.fallback_font is FontVariation: return
	var fv := FontVariation.new()
	fv.base_font = ff
	fv.variation_opentype = {TextServerManager.get_primary_interface().name_to_tag("wght"): 600}
	fv.fallbacks = [ThemeDB.fallback_font]
	ThemeDB.fallback_font = fv

func _load_title_font() -> void:
	title_font = ThemeDB.fallback_font
	var ff: Variant = load("res://fonts/Cinzel.ttf") if ResourceLoader.exists("res://fonts/Cinzel.ttf") else null
	if ff is FontFile:
		var fv := FontVariation.new()
		fv.base_font = ff
		fv.variation_opentype = {TextServerManager.get_primary_interface().name_to_tag("wght"): 700}
		fv.fallbacks = [ThemeDB.fallback_font]
		title_font = fv

## Text in the title font (Cinzel), with a dark outline
func _title(p: Vector2, s: String, size := 20, col := UI_GOLD, w := -1.0, al := 0) -> void:
	var a: HorizontalAlignment = [HORIZONTAL_ALIGNMENT_LEFT, HORIZONTAL_ALIGNMENT_CENTER, HORIZONTAL_ALIGNMENT_RIGHT][al]
	draw_string_outline(title_font, p, s, a, w, size, 5, Color(0, 0, 0, 0.8 * col.a))
	draw_string(title_font, p, s, a, w, size, col)

## The mouse is over something clickable (it does not attack then)
func _over_ui() -> bool:
	var mp := get_local_mouse_position()
	for b in _btns:
		if b[0].has_point(mp): return true
	return false

func open_bag() -> void:
	if screen != "PLAY" or pause_open: return
	map_open = false; talent_open = false; inv_open = true; bag.sel = 0
	queue_redraw()

func open_skills() -> void:
	if screen != "PLAY" or pause_open or not world.players.has(net.my_pid): return
	map_open = false; inv_open = false; talent_open = true
	skills.open(world.players[net.my_pid])
	queue_redraw()

func open_pause() -> void:
	pause_open = true; net.paused = net.is_offline()
	queue_redraw()

func _btn_text(r: Rect2, key: String, label: String, act: Callable, sel := false, accent := UI_BLUE, extra := "") -> void:
	_btn(r, act, sel, accent)
	var my := r.position.y + r.size.y * 0.5 + 5.0
	var kw := 0.0
	if key != "": kw = _key(Vector2(r.position.x + 10, r.position.y + r.size.y * 0.5 - 9), key)
	_t(Vector2(r.position.x + (maxf(52.0, kw + 20.0) if key != "" else 14.0), my), label, 15, UI_TEXT)
	if extra != "": _t(Vector2(r.position.x, my), extra, 12, UI_DIM, r.size.x - 14, 2)

# A little keyboard key, wide enough for its name ("ENTER" was cut to "ENTE"). Returns its width.
func _key(p: Vector2, k: String, w := 32.0) -> float:
	w = maxf(w, ceilf(tw(k, 11)) + 8.0)
	_box(Rect2(p + Vector2(0, 2), Vector2(w, 18)), Color(0, 0, 0, 0.7), Color(0, 0, 0, 0), 4)
	_box(Rect2(p, Vector2(w, 18)), Color(0.07, 0.06, 0.07, 0.98), Color(0.5, 0.4, 0.22), 4)
	_t(p + Vector2(0, 13), k, 11, UI_GOLD, w, 1)
	return w

func _panel(r: Rect2, title: String, accent := UI_BLUE, dim := 0.0) -> void:
	if dim > 0.0: draw_rect(get_viewport_rect(), Color(0, 0, 0, dim))
	_frame(r, accent)
	_grad(Rect2(r.position + Vector2(2, 2), Vector2(r.size.x - 4, 40)), Color(accent, 0.14), Color(accent, 0.0))
	_title(r.position + Vector2(22, 33), title, 20, accent)
	var tw := title_font.get_string_size(title, HORIZONTAL_ALIGNMENT_LEFT, -1, 20).x
	_diamond(r.position + Vector2(30 + tw, 25), 3.0, Color(accent, 0.7))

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

## 18000 -> "18,000 gold"
func _price(n: int) -> String:
	var t := str(absi(n)); var out := ""
	while t.length() > 3:
		out = "," + t.right(3) + out; t = t.left(t.length() - 3)
	return ("-" if n < 0 else "") + t + out + " gold"

func _short(n: int) -> String:
	if n >= 1000000: return "%.1fM" % (n / 1000000.0)
	if n >= 10000: return "%.1fk" % (n / 1000.0)
	return str(n)

func _hp_col(r: float) -> Color:
	return Color(0.22, 0.75, 0.36) if r > 0.5 else (Color(0.90, 0.62, 0.15) if r > 0.25 else Color(0.90, 0.22, 0.24))

# ---------- HUD ----------
var force_tab := false
## What the door key does at the spot the hero stands on (an altar, a sigil, the Gambler, a post), set
## while the world draws and shown once by the HUD as one tidy card over the shop: {title, col, lines, key}
var _icard := {}

func _draw_icard(vs: Vector2) -> void:
	if _icard.is_empty(): return
	var lines: Array = _icard.get("lines", [])
	var font := ThemeDB.fallback_font
	var bw := font.get_string_size(str(_icard["title"]), HORIZONTAL_ALIGNMENT_LEFT, -1, 16).x
	for l in lines: bw = maxf(bw, font.get_string_size(str(l[0]), HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x)
	var kt := str(_icard.get("key", ""))
	bw = maxf(bw, font.get_string_size(kt, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x + 40.0)
	bw = minf(vs.x - 40.0, bw + 28.0)
	var bh := 32.0 + lines.size() * 19.0 + (26.0 if kt != "" else 0.0)
	var r := Rect2(vs.x * 0.5 - bw * 0.5, vs.y - (SHOP_Y + 8.0 if world.is_safe else 150.0) - bh, bw, bh)
	var col: Color = _icard.get("col", UI_GOLD)
	_box(r, Color(0.03, 0.03, 0.05, 0.93), col, 8, 2)
	_t(r.position + Vector2(0, 21), str(_icard["title"]), 14, col, bw, 1)
	for i in lines.size():
		_t(r.position + Vector2(0, 42 + i * 19), str(lines[i][0]), 12, lines[i][1], bw, 1)
	if kt != "":
		var ky := r.position.y + 34.0 + lines.size() * 19.0
		var kw := font.get_string_size(kt, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x
		var kx := vs.x * 0.5 - (kw + 38.0) * 0.5
		_key(Vector2(kx, ky), ctl.name("door"), 30.0)
		_t(Vector2(kx + 38.0, ky + 14.0), kt, 12, UI_TEXT)
func _overlay_open() -> bool:
	return pause_open or inv_open or map_open or talent_open or ctl.held("info")

const LOG_T := 5.0 ## seconds a log line stays on screen
var _log_seen := ""
var _log_at := 0.0
func _draw_hud(vs: Vector2) -> void:
	if not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	hud._tip = {}
	hud.card(me)
	_draw_party()
	_draw_objective(vs, me)
	if _overlay_open() or not me["alive"]: return
	if world.is_safe: _draw_shop(vs, me)
	_draw_icard(vs)
	# Door prompt over the hero
	if me["alive"]:
		var dq := world.door_near(me)
		if dq.x >= 0:
			var txt := "%s  %s door" % [ctl.name("door"), "Open" if world._tile(dq.x, dq.y) == "+" else "Close"]
			var bw := ThemeDB.fallback_font.get_string_size(txt, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x + 18.0
			var bp := Vector2(vs.x * 0.5 - bw * 0.5, vs.y * 0.5 - 52)
			_box(Rect2(bp, Vector2(bw, 20)), Color(0.04, 0.05, 0.08, 0.85), UI_GOLD, 8)
			_t(bp + Vector2(0, 15), txt, 12, UI_GOLD, bw, 1)
	if world.log_line != _log_seen:
		_log_seen = world.log_line; _log_at = Time.get_ticks_msec() / 1000.0
	var log_a := clampf((LOG_T - (Time.get_ticks_msec() / 1000.0 - _log_at)) * 1.5, 0.0, 1.0)
	if world.log_line != "" and log_a > 0.0 and _icard.is_empty():
		_to(Vector2(10, vs.y - (SHOP_Y + 12.0 if world.is_safe else 186.0)), world.log_line, 13, Color(0.92, 0.90, 0.84, 0.95 * log_a), vs.x - 20, 1)
	if upd.state == Updater.State.NEEDED:
		_to(Vector2(10, 18), "MicroRPG %s is out. It installs from the main menu." % upd.new_version(), 12, UI_GOLD, vs.x - 20, 1)
	hud.draw(vs, me)

# Allies at a glance: the healer's most important window
func _draw_party() -> void:
	var y := 64.0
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
			_bar(Rect2(18, y + 18, 142, 11), r, UI_VIOLET if doomed else _hp_col(r), "Doomed  %s" % _short(int(p["hp"])) if doomed else _short(int(p["hp"])))
		else:
			_bar(Rect2(18, y + 18, 142, 11), float(p.get("rev_t", 0.0)) / 2.5, UI_GREEN, "Down, stand close to revive")
		y += 38.0

func _compass(d: Vector2) -> String:
	return ("S" if d.y > 1.5 else ("N" if d.y < -1.5 else "")) + ("E" if d.x > 1.5 else ("W" if d.x < -1.5 else ""))

func _draw_objective(vs: Vector2, me: Dictionary) -> void:
	var x0 := 212.0
	var wd := minf(vs.x - 12.0 - minf(world.w, 60) * 3.0 - 10.0 - x0, 420.0)
	_box(Rect2(x0, 8, wd, 44), Color(0.04, 0.05, 0.08, 0.80), UI_LINE, 8)
	var goal := world.shown_goal()
	var title := ("FLOOR %d OF %d   %s" % [world.floor_num, goal, world.biome_name()]) if goal > 0 else ("FLOOR %d   %s" % [world.floor_num, world.biome_name()])
	if world.mode == "DAILY": title = ("DAILY RANKED   " if world.daily_ranked and not daily.dead else "DAILY PRACTICE   ") + title
	_t(Vector2(x0 + 8, 25), title, 13, UI_TEXT, wd - 16, 1)
	fx_row_h = fx.draw_row(x0, 56.0, maxf(wd, vs.x - x0 - 330.0), me)
	if world.is_safe and not world.won: # the run goals, read in every sanctuary under the minimap
		goals.draw_box(Vector2(vs.x - 312.0, 30.0 + minf(world.h, 42) * 3.0))
	var obj := ""; var col := UI_DIM
	if world.won:
		obj = "%s cleared" % World.MODES[world.mode]["name"]; col = UI_GOLD
	elif world.is_safe:
		obj = "Rest and prepare. The stairs are open"; col = UI_GREEN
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

const SHOP_Y := 168.0 ## the sanctuary shop strip sits this far over the bottom edge
func _draw_shop(vs: Vector2, me: Dictionary) -> void:
	var goods := [["Weapon", "+2 Attack"], ["Vitality", "+6 Life"], ["Armor", "+1 Defense"], ["Boots", "Sight" if world.spd_full(me) else "Speed and sight"], ["Potion", "+1 Potion"], ["Bag", "%d slots" % World.bag_cap(me) if World.bag_cap(me) >= World.BAG_MAX else "%d to %d slots" % [World.bag_cap(me), World.bag_cap(me) + World.BAG_STEP]]]
	var cnt := 7 if world.floor_num >= 100 and world.mode == "ENDLESS" else 6
	if cnt == 7: goods.append(["Ascend", ""])
	var cw := minf(132.0, (vs.x - 100.0) / cnt) # clear of the I T M ESC buttons on the right
	var x := vs.x * 0.5 - cnt * cw * 0.5 + 3.0; var y := vs.y - SHOP_Y
	for i in cnt: # one slim strip of six: key, name and price on top, the gain under it
		var r := Rect2(x + i * cw, y, cw - 6.0, 40)
		var cost := world.shop_cost(net.my_pid, i + 1) if i < 6 else 0
		var can := int(me["gold"]) >= cost
		_btn(r, net.send_buy.bind(i + 1), false, UI_GOLD)
		_key(r.position + Vector2(5, 4), str(i + 1), 18)
		_t(r.position + Vector2(28, 17), goods[i][0], 12, UI_TEXT)
		_t(r.position + Vector2(0, 17), "MAX" if cost >= 999999 else ("%sG" % _short(cost) if i < 6 else ""), 11, UI_DIM if cost >= 999999 else (UI_GOLD if can else UI_RED), r.size.x - 6, 2)
		_t(r.position + Vector2(8, 34), goods[i][1] if i < 6 else "Start over, +15% forever", 10, UI_GREEN, r.size.x - 12)

# ---------- Screens ----------
func _menu_back(vs: Vector2) -> void:
	# A dungeon wall of real tiles, two braziers and a dark edge (static: about 200 small draws)
	var ts := 48.0
	for j in int(vs.y / ts) + 1:
		for i in int(vs.x / ts) + 1:
			var hs := (i * 73 + j * 151) % 23
			var k := 0.30 + float(hs % 5) * 0.02
			draw_texture_rect_region(TILES, Rect2(i * ts, j * ts, ts, ts), _cell(6 + (hs % 3 if hs < 20 else 3), 0), Color(k, k * 0.95, k * 1.05))
	_grad(Rect2(0, vs.y * 0.62, vs.x, vs.y * 0.38), Color(0, 0, 0, 0), Color(0, 0, 0, 0.75))
	_grad(Rect2(0, 0, vs.x, vs.y * 0.25), Color(0, 0, 0, 0.6), Color(0, 0, 0, 0))
	for x in [vs.x * 0.52, vs.x - 46.0]:
		var c := Vector2(x, vs.y * 0.3)
		_glow(c, 150.0, Color(1.0, 0.55, 0.2, 0.22))
		_glow(c, 60.0, Color(1.0, 0.7, 0.3, 0.35))
		_sprite("fire0", c - Vector2(0, 8), 40.0)
		draw_rect(Rect2(c + Vector2(-10, 12), Vector2(20, 6)), Color(0.25, 0.2, 0.15))
		draw_rect(Rect2(c + Vector2(-3, 18), Vector2(6, 26)), Color(0.18, 0.14, 0.1))

func _draw_menu(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var pw := 340.0
	var r := Rect2(22, 18, pw, vs.y - 36)
	_frame(r, UI_GOLD)
	var x := r.position.x
	_glow(Vector2(x + pw * 0.5, r.position.y + 52), 120.0, Color(1.0, 0.6, 0.2, 0.12))
	_title(Vector2(x, r.position.y + 62), "MICRO RPG", 42, UI_GOLD, pw, 1)
	_rule(Vector2(x + 40, r.position.y + 78), pw - 80)
	_t(Vector2(x, r.position.y + 98), "A dungeon with no bottom. How deep can you go?", 12, UI_DIM, pw, 1)
	var emb := "%d Soul Ember%s" % [et.embers, "" if et.embers == 1 else "s"]
	var opts := [["Singleplayer", "Trial, Hard, Endless", "1"], ["Multiplayer", "host or join by IP", "2"], ["Eternal Talents", emb, "T"], ["Item Catalog", "%d of %d found" % [cat.found.size(), cat.total()], "C"], ["Achievements", "%d of %d" % [ach.got.size(), Achievements.LIST.size()], "A"], ["Ranking", "this PC, online, daily", "R"], ["Options", "video, sound, keys", "O"], ["Help", "controls", "H"], ["Quit", "close the game", "Q"]]
	var top := r.position.y + 112.0
	if _can_return():
		var rh := 46.0
		_btn_text(Rect2(x + 18, top, pw - 36, rh), "E", "Return", _return_last, false, UI_GREEN, str(last_game.get("label", "")))
		top += rh + 10.0
	var step := minf(50.0, (r.end.y - 30.0 - top - 16.0) / opts.size())
	for i in opts.size():
		var col := UI_RED if i == 8 else (Color(1.0, 0.62, 0.25) if i == 2 else UI_GOLD)
		var by := top + i * step + (8.0 if i >= 2 else 0.0) + (8.0 if i == 8 else 0.0)
		_btn_text(Rect2(x + 18, by, pw - 36, step - 6.0), opts[i][2], opts[i][0], _menu_click.bind(i), i == menu_idx, col, opts[i][1])
		if i == 2 and et.embers > 0: et.ember_icon(Vector2(x + 190, by + (step - 6.0) * 0.5), 6.0)
	_t(Vector2(x, r.end.y - 12), "Mouse, arrows + Enter or the keys", 11, UI_DIM, pw, 1)
	# The eight heroes, waiting by the fire
	var cx := (r.end.x + vs.x) * 0.5; var fy := vs.y * 0.70
	var span := minf(vs.x - r.end.x - 60.0, 560.0)
	_glow(Vector2(cx, fy), span * 0.55, Color(1.0, 0.6, 0.25, 0.18))
	var order := [6, 2, 4, 0, 3, 1, 5, 7]
	for k in CLASS_LIST.size():
		var cname: String = CLASS_LIST[order[k]]
		var t := (k - 3.5) / 3.5
		var p := Vector2(cx + t * span * 0.46, fy - (1.0 - t * t) * 34.0)
		var sz := 64.0 + (1.0 - absf(t)) * 18.0
		_shadow(p + Vector2(0, sz * 0.42), sz * 0.3)
		_draw_doll(cname, world._default_gear(cname), p, sz, t > 0.0)
		_to(Vector2(p.x - 50, p.y + sz * 0.5 + 16), cname, 11, Color(CLS_COL[cname], 0.85), 100, 1)
	_title(Vector2(r.end.x, vs.y * 0.18), "Eight heroes. One endless dungeon.", 18, Color(1.0, 0.9, 0.7, 0.85), vs.x - r.end.x, 1)
	var vline := _version_text()
	if upd.state == Updater.State.CURRENT and upd.note == "": vline += ", up to date"
	_to(Vector2(0, vs.y - 10), vline, 11, UI_DIM, vs.x - 10, 2)
	if upd.note != "": _to(Vector2(r.end.x + 14, vs.y - 10), upd.note, 11, UI_GOLD, vs.x - r.end.x - 160)
	elif audio.status != "": _to(Vector2(r.end.x + 14, vs.y - 10), audio.status, 11, UI_DIM, vs.x - r.end.x - 160); queue_redraw()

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
			draw_multiline_string(font, Vector2(x, ny), upd.error, HORIZONTAL_ALIGNMENT_LEFT, w, 15, 4, UI_RED)
		else:
			var notes: Variant = upd.manifest.get("notes", [])
			if notes is Array:
				for i in mini(notes.size(), 4):
					draw_multiline_string(font, Vector2(x, ny), "* " + str(notes[i]), HORIZONTAL_ALIGNMENT_LEFT, w, 15, 2, UI_TEXT)
					ny += 20.0 * mini(2, 1 + int(font.get_string_size(str(notes[i]), HORIZONTAL_ALIGNMENT_LEFT, -1, 15).x / w))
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
	# The character that plays: picked each time, or always the same one
	_t(Vector2(x, y + 62), "CHARACTER OF %s" % chars.user.to_upper(), 11, UI_DIM)
	_t(Vector2(x, y + 62), "N or click to change", 11, UI_DIM, w, 2)
	var nb := Rect2(x, y + 68, w, 38)
	_btn(nb, chars.open_pick.bind(""), false, UI_GOLD)
	var ac := chars.get_char(chars.auto) if chars.auto != "" else net.my_char
	if ac.is_empty(): _t(nb.position + Vector2(12, 25), "You choose one when you host or join (up to 6)", 14, UI_DIM)
	else:
		_t(nb.position + Vector2(12, 25), str(ac["name"]), 17, CLS_COL.get(str(ac["cls"]), UI_GOLD))
		_t(nb.position + Vector2(0, 25), "%s LV %d%s" % [ac["cls"], int(ac.get("lv", 1)), ", always" if chars.auto == str(ac["cid"]) else ""], 12, UI_DIM, nb.size.x - 12, 2)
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
	"HARD": ["Floors 1 to 100", "Half of the deep stretches turn into Hell, from floor 51 on. From floor 81 the even worse Void may open (1%). Brutal demons, the richest loot.", "Clear it: 3 Soul Embers", "Recommended: do not go alone"],
	"ENDLESS": ["No last floor", "The dungeon never ends. Hell (3%) can open past floor 50, the Void (1%) past floor 80. From floor 100 you may ascend and start over stronger.", "Climb the ranking forever", "Recommended: do not go alone"],
}
func _draw_mode(vs: Vector2) -> void:
	_menu_back(vs)
	var solo := pending_mode == "SOLO"
	var r := Rect2(vs * 0.5 - Vector2(380, 230), Vector2(760, 460))
	_panel(r, "CHOOSE THE MODE" + ("" if solo else "  (you host)"))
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
		draw_multiline_string(ThemeDB.fallback_font, b.position + Vector2(16, 116), info[1], HORIZONTAL_ALIGNMENT_LEFT, cw - 32, 15, 7, UI_TEXT)
		_box(Rect2(b.position + Vector2(14, 246), Vector2(cw - 28, 30)), Color(0.12, 0.07, 0.03, 0.8), Color(1.0, 0.62, 0.25), 6)
		if k != "ENDLESS": et.ember_icon(b.position + Vector2(30, 261), 6.0)
		_t(b.position + Vector2(14, 266), info[2], 13, Color(1.0, 0.78, 0.4), cw - 28, 1)
		if info[3] != "":
			_t(b.position + Vector2(0, 302), info[3], 12, UI_GOLD, cw, 1)
			_t(b.position + Vector2(0, 320), "Bring a tank and a healer", 11, UI_DIM, cw, 1)
		else:
			_t(b.position + Vector2(0, 310), "Good for a first run", 12, UI_GREEN, cw, 1)
	_t(Vector2(r.position.x, r.end.y - 40), "Bosses on floors ending in 9 may drop a Soul Ember (1%, very rare)", 12, Color(1.0, 0.72, 0.3), 760, 1)
	_t(Vector2(r.position.x, r.end.y - 16), "Keys 1 to 3 or click   |   ESC back", 12, UI_DIM, 760, 1)

const DAILY_COL := Color(1.0, 0.32, 0.38)
func _draw_daily_card(b: Rect2, mp: Vector2) -> void:
	var today := World.daily_date()
	var spent := et.spent()
	_btn(b, _pick_daily, b.has_point(mp), DAILY_COL)
	_key(b.position + Vector2(12, 12), "4")
	_title(b.position + Vector2(50, 26), "DAILY CHALLENGE", 19, DAILY_COL)
	_t(b.position + Vector2(50, 47), "%s UTC  |  30 floors  |  2 Embers for clearing" % today, 12, UI_TEXT)
	_t(b.position + Vector2(50, 66), "%.1fx enemy life, %.1fx attack, %d%% potion healing" % [World.DAILY_HP, World.DAILY_ATK, int(World.DAILY_POT * 100)], 12, UI_DIM)
	var status := daily.status_text(today) if spent >= DAILY_TALENT_COST else "Spend %d Soul Embers on Eternal Talents (%d/%d)" % [DAILY_TALENT_COST, spent, DAILY_TALENT_COST]
	_t(b.position + Vector2(50, 86), status, 12, UI_GOLD)

func _draw_options(vs: Vector2) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(210, 224), Vector2(420, 448))
	_panel(r, "OPTIONS")
	var opts := [["VSync", "ON" if vsync_on else "OFF"], ["Graphics", _gfx_name()], ["Controls", "change every key"], ["Music", _vol_name(audio.music_vol)], ["Sounds", _vol_name(audio.sound_vol)], ["Window", "FULL SCREEN" if fullscreen else "WINDOW"], ["Back", ""]]
	for i in opts.size():
		var cb := func(): opt_idx = i; _option(i)
		var br := Rect2(r.position.x + 30, r.position.y + 56 + i * 48 + (12 if i == 6 else 0), 360, 40)
		_btn_text(br, "ESC" if i == 6 else str(i + 1), opts[i][0], cb, i == opt_idx, UI_RED if i == 6 else UI_BLUE, "" if i in [3, 4] else opts[i][1])
		if i in [3, 4]: _vol_row(br, "music" if i == 3 else "sound")
	_t(Vector2(r.position.x, r.end.y - 16), "Drag the bars or turn the wheel over them, 5% a step   |   F11 full screen", 12, UI_DIM, 420, 1)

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
	var title: String = {"HARD": "HARD CONQUERED", "DAILY": "DAILY COMPLETE"}.get(world.mode, "TRIAL COMPLETE")
	_t(Vector2(x, y + 50), title, 32, gold, 500, 1)
	_t(Vector2(x, y + 82), "Run complete", 18, UI_GREEN, 500, 1)
	var line := "Floors 1 to %d, all of them" % world.floor_num
	if world.is_hell(51): line = "Floors 1 to %d, through the fire of Hell" % world.floor_num
	if world.is_void(51): line = "Floors 1 to %d, and you came back from the Void" % world.floor_num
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
	var r := Rect2(vs * 0.5 - Vector2(230, 210), Vector2(460, 420))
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
	_draw_daily_card(Rect2(r.position + Vector2(20, 272), Vector2(420, 96)), get_local_mouse_position())
	_t(Vector2(r.position.x, r.end.y - 18), "An empty slot asks for the mode   |   Shift + 1, 2, 3 deletes   |   ESC back", 12, UI_DIM, 460, 1)

# Host: 3 multiplayer saves, each keeps the world, the host's hero and every friend's hero
func _draw_mp_slots(vs: Vector2) -> void:
	_menu_back(vs)
	if mp_metas.size() < SaveMgr.MAX_SLOTS: _read_mp_metas()
	var r := Rect2(vs * 0.5 - Vector2(290, 206), Vector2(580, 412))
	_panel(r, "HOST A GAME", UI_GREEN)
	_t(Vector2(r.position.x, r.position.y + 32), "Multiplayer saves", 12, UI_DIM, r.size.x - 24, 2)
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
	var special := "Warrior, Rogue and Ranger burn FURY: it fills by hitting, stays until spent, and their spells hit 2.6 times as hard"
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
	var k := ctl.name
	var keys := [[k.call("up") + k.call("left") + k.call("down") + k.call("right") if (k.call("up") + k.call("left") + k.call("down") + k.call("right")).length() == 4 else "MOVE", "Move"], ["CLICK", "Attack where the mouse points"], [k.call("skill"), "Class skill (or right click)"], [k.call("spell1") + " to " + k.call("spell5") if k.call("spell1") == "1" and k.call("spell5") == "5" else "SPELLS", "Spells. A staff adds " + k.call("staff1") + ", " + k.call("staff2") + ", " + k.call("staff3")], [k.call("ult"), "Ultimate, when full"], [k.call("door"), "Open or close a door"], [k.call("dash"), "Tap to dash (crosses lava), hold to run"], ["WHEEL", "Zoom in or out"], [k.call("potion"), "Drink potion"], [k.call("skills"), "Abilities and attributes"], [k.call("inventory"), "Inventory and forge"], [k.call("map"), "Map"], [k.call("catalog"), "Item catalog"], [k.call("info"), "Stats and party"], ["OPTIONS", "Change every key in Options, Controls"], ["CTRL+KEY", "Raise that ability a rank"]]
	for i in keys.size():
		var p := r.position + Vector2(28 + (i % 2) * 310, 58 + int(i / 2) * 25)
		_key(p, keys[i][0], 56)
		_t(p + Vector2(68, 14), keys[i][1], 13)
	var y := r.position.y + 270
	for l in [["Trial ends at floor 50, Hard at 100, Endless never. Cleared runs pay Soul Embers.", Color(1.0, 0.72, 0.3)], ["Kill enough enemies to open the stairs. The deeper the floor, the bigger the map.", UI_TEXT], ["Cracked walls hide vaults. Pylons buff the party. Bounties pay a cache. Run goals pay Soul Embers.", UI_TEXT], ["Bosses on x5 and x9, affixed from 30. Sanctuaries: shop, Gambler, every sigil, solo mercenaries.", UI_GREEN], ["Below floor 25, wake the runes and slay their wardens to open the stairs.", UI_BLUE], ["Violet altars start trials. Red altars offer a pact: harder floor, bigger loot.", UI_VIOLET], ["Stand 2.5 s by a fallen ally to raise them. Elites that fell you return as a Nemesis.", UI_GREEN], ["Below floor 30 the Reaper comes for the slow. Below 40, portals link far rooms.", UI_VIOLET], ["In the deep, potions and life steal fade. Bring a tank and a healer.", UI_RED], ["Deep bosses: tanks block the CRUSH beam, healers cure DOOM, all share the gold circle.", UI_RED], ["Gear is rare. Forge to +10. Aspects on Legendary+. Sets: attune Epic+ at the forge (G).", UI_GOLD], ["Games save on every new floor. Credits: AUDIO_CREDITS.md, font Cinzel (OFL)", UI_DIM]]:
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
				if SaveMgr.save_slot(net.active_slot, world, net.my_pid):
					status_msg = "Saved Daily Challenge" if world.mode == "DAILY" else "Saved to slot %d" % net.active_slot
				else: status_msg = "Save failed"
			elif net.is_host and net.mp_slot > 0 and net.save_mp():
				status_msg = "Saved to slot %d" % net.mp_slot
		"restart":
			if net.is_offline():
				pause_open = false
				_retry()
				status_msg = "Daily practice" if world.mode == "DAILY" else "Slot %d (New Run)" % net.active_slot
		"menu":
			_rank_watch()
			upd.check_if_stale()
			store_char()
			net.stop_session(); screen = "MENU"; pause_open = false; inv_open = false; map_open = false; talent_open = false; _last_hp = -1; _last_lv = -1; shake_t = 0.0; fx.reset()
		"quit": # solo runs are saved by stop_session, then the window closes
			_rank_watch(); store_char(); net.stop_session(); get_tree().quit()

func _draw_pause(vs: Vector2, _font: Font) -> void:
	var opts := [["ESC", "Resume", "resume", ""], ["H", "Help", "help", ""], ["C", "Item catalog", "catalog", "%d of %d" % [cat.found.size(), cat.total()]], ["V", "VSync", "vsync", "ON" if vsync_on else "OFF"], ["G", "Graphics", "gfx", _gfx_name()], ["N", "Music", "music", _vol_name(audio.music_vol)], ["B", "Sounds", "sound", _vol_name(audio.sound_vol)]]
	var mp_save := net.is_host and not net.is_offline() and net.mp_slot > 0
	if net.is_offline():
		var slot := "Daily Challenge" if world.mode == "DAILY" else "slot %d" % net.active_slot
		opts.append(["S", "Save", "save", status_msg if status_msg.begins_with("Save") else slot])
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
		var br := Rect2(r.position.x + 20, r.position.y + 48 + i * step, 300, step - 5.0)
		var vk := str(opts[i][2])
		_btn_text(br, opts[i][0], opts[i][1], _pause_act.bind(vk), false, UI_RED if vk in ["menu", "restart", "quit"] else UI_BLUE, "" if vk in ["music", "sound"] else opts[i][3])
		if vk in ["music", "sound"]: _vol_row(br, vk)

func _retry() -> void:
	if not net.is_offline(): return
	net.my_ranks = et.ranks.duplicate()
	var m := world.mode if world.mode in World.MODES else run_mode
	victory_hidden = false
	if m == "DAILY":
		_rank_watch()
		daily.forfeit(world)
		_begin_daily(selected_class)
	else: net.start_solo(randi() % 99999, selected_class, net.active_slot, m)

func _draw_dead(vs: Vector2, _font: Font) -> void:
	var me: Dictionary = world.players[net.my_pid]
	draw_rect(Rect2(Vector2.ZERO, vs), Color(0.12, 0.02, 0.03, 0.55))
	var r := Rect2(vs * 0.5 - Vector2(190, 115), Vector2(380, 230))
	_box(r, UI_BG, UI_RED, 10, 2)
	var x := r.position.x; var y := r.position.y
	_t(Vector2(x, y + 46), "YOU FELL", 30, UI_RED, 380, 1)
	_t(Vector2(x, y + 76), "Floor %d, %s" % [world.floor_num, world.biome_name()], 15, UI_TEXT, 380, 1)
	_t(Vector2(x, y + 98), "%s LV %d   |   best floor %d" % [me["cls"], int(me["lv"]), int(me.get("best_fl", world.floor_num))], 13, UI_DIM, 380, 1)
	if world.mode == "DAILY": _t(Vector2(x, y + 122), "Daily: ranked on floor %d. Again is practice" % daily.best if world.daily_ranked else "Daily practice run", 13, DAILY_COL, 380, 1)
	elif dead_rank > 0: _t(Vector2(x, y + 122), "Rank %d of the Top 10" % dead_rank, 14, UI_GOLD, 380, 1)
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

## 6.6.0 a monster's damage type and what hurts it more or less, like "Fire hits, weak to Ice"
func _type_words(e: Dictionary) -> String:
	var F = World.Foes
	var t: String = F.of(e)
	var out := "%s hits" % F.NAME[t]
	var wk: Array = F.WEAK.get(t, []).map(func(k): return F.NAME[k])
	if not wk.is_empty(): out += ", weak to " + " and ".join(PackedStringArray(wk))
	return out

## 6.6.0 what physical or magic blows lose: the armor's resistance with Resilience on top
func _res_total(me: Dictionary, magic: bool) -> int:
	var g: Array = World.Foes.gear_res(me)
	var keep: float = (1.0 - float(g[1 if magic else 0]) / 100.0) * World.Attrs.cut(me, "rmag" if magic else "rphys")
	return int(round((1.0 - keep) * 100.0))

func _draw_tab_panel(vs: Vector2, _font: Font) -> void:
	var r := Rect2(vs.x * 0.5 - 300, 84, 600, 196 + world.players.size() * 30)
	_panel(r, "FLOOR %d   %s" % [world.floor_num, world.biome_name()])
	_t(r.position + Vector2(0, 32), "%d FPS" % Engine.get_frames_per_second(), 12, UI_DIM, 522, 2)
	var x := r.position.x + 20; var y := r.position.y + 62
	_t(Vector2(x, y), "Map %d x %d    Enemies left %d    Sanctuary on floor %d    Next trophy floor %s" % [world.w, world.h, world.enemies_left(), (int(world.floor_num / 10) + 1) * 10, _next_trophy()], 12, UI_DIM)
	if world.players.has(net.my_pid):
		var me: Dictionary = world.players[net.my_pid]
		var tiles := [["ATTACK", _short(int(me["atk"]))], ["DEFENSE", _short(int(me["def"]))], ["SPEED", "%.1f" % me["spd"]], ["CRIT", "%d%%" % int(float(me["crit"]) * 100)], ["PHYS RES", "%d%%" % _res_total(me, false)], ["MAGIC RES", "%d%%" % _res_total(me, true)], ["XP", "%d%%" % int(100.0 * float(me["xp"]) / maxf(1.0, world.xp_for_next(me["lv"])))], ["TROPHY", str(me.get("ms", []).size())]]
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

func _draw_join(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(250, 200), Vector2(500, 400))
	_panel(r, "JOIN A GAME")
	var x := r.position.x + 24; var w := r.size.x - 48; var y := r.position.y
	_t(Vector2(x, y + 64), "Joining as", 12, UI_DIM)
	_t(Vector2(x + 74, y + 64), Net.clean_name(hero_name, "Hero"), 14, Color(1.0, 0.9, 0.55))
	_t(Vector2(x, y + 64), "Change it in Multiplayer", 11, UI_DIM, w, 2)
	_t(Vector2(x, y + 92), "HOST ADDRESS", 11, UI_DIM)
	var b := Rect2(x, y + 100, w - 116, 40)
	_box(b, Color(0.03, 0.04, 0.07), UI_BLUE, 6, 2)
	if join_ip == "": _t(b.position + Vector2(12, 26), "26.12.34.56" + ("_" if int(Time.get_ticks_msec() / 500) % 2 == 0 else ""), 17, Color(UI_DIM, 0.5))
	else: _t(b.position + Vector2(12, 26), join_ip + ("_" if int(Time.get_ticks_msec() / 500) % 2 == 0 else ""), 17)
	_btn_text(Rect2(x + w - 108, y + 100, 108, 40), "^V", "Paste", _paste_ip, false, UI_GOLD)
	_t(Vector2(x, y + 158), "IP or IP:port.  Ctrl+V pastes, Delete clears", 11, UI_DIM)
	_btn_text(Rect2(x, y + 170, w, 42), "ENT", "Join", _join_go, false, UI_GREEN, "continue your hero or make one")
	if join_error != "": draw_multiline_string(ThemeDB.fallback_font, Vector2(x, y + 234), join_error, HORIZONTAL_ALIGNMENT_LEFT, w, 15, 2, UI_RED)
	var ib := Rect2(x, y + 266, w, 78)
	_box(ib, Color(0.12, 0.08, 0.03, 0.85), UI_GOLD, 6)
	_t(ib.position + Vector2(12, 20), "LOCAL NETWORK ONLY", 13, UI_GOLD)
	_t(ib.position + Vector2(12, 41), "Same house, or a virtual LAN like Radmin VPN or ZeroTier.", 12, UI_TEXT, w - 24)
	_t(ib.position + Vector2(12, 61), "The host needs UDP port 7777 open in the firewall.", 12, Color(1.0, 0.72, 0.45), w - 24)
	_t(Vector2(x, r.end.y - 16), "ESC back", 12, UI_DIM, w, 2)
	queue_redraw() # the cursor blinks

func _draw_rank(vs: Vector2, _font: Font) -> void:
	_menu_back(vs)
	var r := Rect2(vs * 0.5 - Vector2(340, 270), Vector2(680, 540))
	_panel(r, "RANKING", UI_GOLD)
	var tabs := ["This PC", "Online deepest", "Today's Daily"]
	for i in 3:
		var tb := Rect2(r.position.x + 24 + i * 212, r.position.y + 50, 204, 32)
		_btn_text(tb, str(i + 1), tabs[i], _rank_tab.bind(i), i == rank_tab, DAILY_COL if i == 2 else (UI_GOLD if i == 0 else UI_BLUE))
	if rank_tab == 0: _draw_rank_local(r)
	else: _draw_rank_online(r)

func _draw_rank_local(r: Rect2) -> void:
	var x := r.position.x + 34; var y := r.position.y + 106
	var xs := [8, 44, 140, 240, 320, 376, 440, 510]
	var heads := ["", "NAME", "CLASS", "FLOOR", "LV", "KILLS", "BOSSES", "DATE"]
	for c in heads.size(): _t(Vector2(x + xs[c], y), heads[c], 11, UI_DIM)
	if rank_cache.is_empty():
		_t(Vector2(r.position.x, y + 120), "No runs yet. Go down and come back with a story.", 14, UI_DIM, r.size.x, 1)
	for i in rank_cache.size():
		var e: Dictionary = rank_cache[i]
		var by := y + 10 + i * 34
		_box(Rect2(x, by, 612, 30), UI_CARD, UI_GOLD if i == 0 else UI_LINE, 5)
		var fl_txt := ("A%d " % int(e.get("asc", 0)) if int(e.get("asc", 0)) > 0 else "") + str(int(e.get("floor", 1)))
		var cols := [str(i + 1), str(e.get("name", "?")).substr(0, 11), str(e.get("cls", "")), fl_txt, str(int(e.get("lv", 1))), str(int(e.get("kills", 0))), str(int(e.get("bosses", 0))), str(e.get("date", ""))]
		for c in cols.size():
			_t(Vector2(x + xs[c], by + 20), cols[c], 13, UI_GOLD if i == 0 or c == 3 else (CLS_COL.get(cols[2], UI_TEXT) if c == 2 else UI_TEXT))
	_t(Vector2(r.position.x, r.end.y - 14), "Each ascension is worth 100 floors   |   1 2 3 or Tab switch   |   ESC back", 12, UI_DIM, r.size.x, 1)

static func _clock(t: int) -> String:
	return "%d:%02d:%02d" % [t / 3600, (t / 60) % 60, t % 60] if t >= 3600 else "%d:%02d" % [t / 60, t % 60]

func _draw_rank_online(r: Rect2) -> void:
	var board := _rank_board(rank_tab)
	var x := r.position.x + 34; var y := r.position.y + 106
	var d: Dictionary = online.boards.get(board, {})
	var foot := "Shown as %s on this PC   |   1 2 3 or Tab switch   |   ESC back" % (chars.user if chars.user != "" else "?")
	if rank_tab == 2: foot = "Board of %s UTC, only the first run of the day counts   |   ESC back" % World.daily_date()
	_t(Vector2(r.position.x, r.end.y - 14), foot, 12, UI_DIM, r.size.x, 1)
	if d.is_empty():
		var msg := "Asking the server..." if online.loading == board else (online.error if online.error != "" else "Nothing yet")
		_t(Vector2(r.position.x, y + 150), msg, 15, UI_DIM, r.size.x, 1)
		return
	var xs := [8, 50, 190, 330, 430, 500, 556]
	var heads := ["", "PLAYER", "HERO", "CLASS", "FLOOR", "LV", "TIME" if rank_tab == 2 else "DEPTH"]
	for c in heads.size(): _t(Vector2(x + xs[c], y), heads[c], 11, UI_DIM)
	var top: Array = d["top"]
	if top.is_empty(): _t(Vector2(r.position.x, y + 150), "No runs yet" if rank_tab == 1 else "No runs today yet", 15, UI_GOLD, r.size.x, 1)
	for i in mini(top.size(), 11):
		var e: Dictionary = top[i]
		var by := y + 10 + i * 32
		var me := i + 1 == int(d.get("me", 0))
		_box(Rect2(x, by, 612, 28), UI_CARD, UI_GOLD if i == 0 else (UI_GREEN if me else UI_LINE), 5)
		var sc := int(e.get("score", 0))
		var cols := [str(i + 1), str(e.get("user", "?")).substr(0, 16), str(e.get("name", "?")).substr(0, 14), str(e.get("cls", "")), str(int(e.get("floor", 1))), str(int(e.get("lv", 1))),
			_clock(int(e.get("t", 0))) if rank_tab == 2 else str(sc)]
		for c in cols.size():
			_t(Vector2(x + xs[c], by + 19), cols[c], 13, UI_GOLD if i == 0 or c == 4 else (CLS_COL.get(cols[3], UI_TEXT) if c == 3 else UI_TEXT))
	var mine := int(d.get("me", 0))
	_t(Vector2(r.position.x, r.end.y - 40), ("You are number %d of %d" % [mine, int(d.get("players", 0))]) if mine > 0 else "%d players on this board" % int(d.get("players", 0)), 13, UI_GREEN if mine > 0 else UI_DIM, r.size.x, 1)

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
		draw_string_outline(font, edge - dir * 18.0 + Vector2(-8, 5), "%dm" % int(d.length()), HORIZONTAL_ALIGNMENT_LEFT, -1, 14, 3, Color.BLACK)
		draw_string(font, edge - dir * 18.0 + Vector2(-8, 5), "%dm" % int(d.length()), HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(0.75, 1.0, 0.9))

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
	var sub := "Boss floor" if is_boss else ("Sanctuary. Life and mana restored" if world.is_safe else "")
	var tcol := Color(1.0, 0.35, 0.4, a) if is_boss else Color(0.9, 0.95, 1.0, a)
	if world.floor_num in [31, 51, 101]:
		sub = "The deep weakens potions and life steal. Bring a tank and a healer"
	if world.dark: sub = "Dark floor. Light the braziers"
	if world.floor_num > 1 and world.floor_num % 10 == 1:
		sub = "A new region. Its monsters are tougher" if sub == "" else sub
		tcol = Color(1.0, 0.85, 0.4, a)
	if world.is_hell(world.floor_num): # the bad luck of the deep
		var last := world.is_hell_end(world.floor_num)
		sub = "The Archdemon Malgoroth waits for you" if last else ("You fell into Hell. Brutal demons, the best loot there is" if world.floor_num % 10 == 1 else "Brutal demons, the best loot there is")
		tcol = Color(1.0, 0.28, 0.12, a)
	if world.is_void(world.floor_num): # even worse luck
		var vend := world.is_void_end(world.floor_num)
		sub = "Nhal'Zeth the Unmaker waits in the dark" if vend else ("The Void. Stay near a lit brazier or the dark eats you" if world.floor_num % 10 == 1 else "Stay in the light. Potions are weak, nothing heals you here")
		tcol = Color(0.7, 0.4, 1.0, a)
	if world.mutator != "" and not world.is_hell_end(world.floor_num) and not world.is_void_end(world.floor_num):
		sub = "%s. %s" % [world.mutator, world.mutator_text()]
		tcol = Color(1.0, 0.75, 0.3, a)
	if world.mode == "TRIAL" and world.floor_num == 50 and world.goal_floor() > 50:
		sub = "This is not the end. The gate of Hell opened below you"; tcol = Color(1.0, 0.28, 0.12, a)
		if world.is_void(51): sub = "This is not the end. The Void opened below you"; tcol = Color(0.7, 0.4, 1.0, a)
	if world.won: sub = "%s complete" % World.MODES[world.mode]["name"]; tcol = Color(1.0, 0.85, 0.35, a)
	var curse := ""
	if Curses.heat(world) > 0 and not world.is_safe:
		var cn: Array = []
		for ck in Curses.KEYS:
			if Curses.has(world, ck): cn.append(HudFx.short_name(ck))
		curse = "Cursed by " + (", ".join(cn.slice(0, cn.size() - 1)) + " and " + cn[-1] if cn.size() > 1 else cn[0])
	var y := vs.y * 0.32
	draw_rect(Rect2(Vector2(0, y - 34), Vector2(vs.x, (62 if sub != "" else 44) + (22 if curse != "" else 0))), Color(0, 0, 0, 0.55 * a))
	draw_string_outline(font, Vector2(0, y), title, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 26, 5, Color(0, 0, 0, a))
	draw_string(font, Vector2(0, y), title, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 26, tcol)
	if sub != "":
		draw_string(font, Vector2(0, y + 22), sub, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 16, Color(1.0, 0.88, 0.6, a))
	if curse != "":
		draw_string(font, Vector2(0, y + (44 if sub != "" else 22)), curse, HORIZONTAL_ALIGNMENT_CENTER, vs.x, 16, Color(0.85, 0.6, 1.0, a))

func _draw_boss_bar(vs: Vector2, font: Font) -> void:
	var row := 0
	for e in world.enemies:
		if e["k"] != "B": continue
		if not world.is_tile_explored(int(e["x"]), int(e["y"])): continue
		var bw := vs.x - 216.0 - 210.0
		var pos := Vector2(216.0, (56.0 + fx_row_h + 8.0 if fx_row_h > 0.0 else 62.0) + row * 34)
		row += 1
		var ratio := clampf(float(e["hp"]) / maxf(1.0, float(e["max_hp"])), 0.0, 1.0)
		draw_rect(Rect2(pos - Vector2(2, 2), Vector2(bw + 4, 16)), Color(0, 0, 0, 0.8))
		draw_rect(Rect2(pos, Vector2(bw, 12)), Color(0.25, 0.05, 0.08))
		draw_rect(Rect2(pos, Vector2(bw * ratio, 12)), Color(1.0, 0.2, 0.2) if e.get("enr", false) else Color(0.8, 0.2, 0.55))
		draw_line(pos + Vector2(bw * 0.5, 0), pos + Vector2(bw * 0.5, 12), Color(1, 1, 1, 0.5), 1.0)
		draw_string(font, pos + Vector2(4, 28), "%s%s  %s/%s   %s" % [e["name"], "  Enraged" if e.get("enr", false) else "", _short(int(e["hp"])), _short(int(e["max_hp"])), _type_words(e)], HORIZONTAL_ALIGNMENT_LEFT, -1, 15, Color(1.0, 0.85, 0.85))
		var btag := World.Elites.boss_tag(e)
		if btag != "": draw_string(font, pos + Vector2(4, 28), btag.to_upper(), HORIZONTAL_ALIGNMENT_RIGHT, bw - 8, 14, Color(1.0, 0.8, 0.25))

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

# ---------- 5.2.0: loot on the floor, the pet, the Ghost Merchant, party pings ----------
const Gems := preload("res://gems.gd")
const Events := preload("res://events.gd")
func _draw_loot(it: Dictionary, c: Vector2, font: Font) -> void:
	var bob := sin(world.time_s * 3.0 + float(it["x"]) * 2.0) * 2.0
	if it["k"] == "VE": # an Essence of a Void lord: a starlit orb
		var li := int(it.get("e", 0))
		_glow(c, 22.0 + sin(world.time_s * 5.0) * 3.0, Color(ESS_COL[li % ESS_COL.size()], 0.55))
		draw_rect(Rect2(c.x - 1.5, c.y - 54.0, 3.0, 54.0), Color(ESS_COL[li % ESS_COL.size()], 0.35))
		essence_icon(c - Vector2(13, 15 - bob), 26.0, li)
		var me0: Dictionary = world.players.get(net.my_pid, {})
		if not me0.is_empty() and Vector2(me0["x"], me0["y"]).distance_to(Vector2(it["x"], it["y"])) < 4.5:
			var en := str(World.VoidR.LORDS[li]["ess"])
			draw_string_outline(font, c + Vector2(-90, -22), en, HORIZONTAL_ALIGNMENT_CENTER, 180, 14, 4, Color.BLACK)
			draw_string(font, c + Vector2(-90, -22), en, HORIZONTAL_ALIGNMENT_CENTER, 180, 14, ESS_COL[li % ESS_COL.size()])
		return
	if it["k"] == "M":
		var gc := str(it.get("g", ""))
		_glow(c, 18.0, Color(Gems.col(gc), 0.45))
		_sprite(Gems.sprite(gc), c + Vector2(0, bob - 2), 26.0)
		return
	var ti := int(it.get("ti", 0))
	var col := _rarity_col(str(World.RARITIES[clampi(ti, 0, World.RARITIES.size() - 1)]))
	if it.has("st"): col = World.Sets.COL
	if ti >= 2: # a beam of light shows rare loot from afar
		var bh := 30.0 + ti * 12.0
		draw_rect(Rect2(c.x - 2.5, c.y - bh, 5.0, bh), Color(col, 0.20 + 0.05 * ti))
		draw_rect(Rect2(c.x - 1.0, c.y - bh, 2.0, bh), Color(col.lightened(0.4), 0.45))
	_glow(c, 16.0 + ti * 2.0, Color(col, 0.40))
	cat.icon(c - Vector2(13, 15 - bob), 26.0, str(it.get("ik", "Sword")), ti)
	var me: Dictionary = world.players.get(net.my_pid, {})
	# 5.22.0: under the mouse, a green arrow when this piece beats the weakest piece of the bag
	if not me.is_empty() and (get_local_mouse_position() / zoom - (c + Vector2(0, -2))).length() < 18.0:
		var sc := float(it["sc"]) if it.has("sc") else (world.item_score(it["it"]) if it.has("it") else -1.0)
		if world.beats_worst(me, str(it.get("ik", "")), sc): _better_arrow(c + Vector2(0, -44 + bob * 0.5))
	if not me.is_empty() and Vector2(me["x"], me["y"]).distance_to(Vector2(it["x"], it["y"])) < 4.5:
		var nm := str(it.get("nm", ""))
		draw_string_outline(font, c + Vector2(-90, -22), nm, HORIZONTAL_ALIGNMENT_CENTER, 180, 14, 4, Color.BLACK)
		draw_string(font, c + Vector2(-90, -22), nm, HORIZONTAL_ALIGNMENT_CENTER, 180, 14, col)

## 6.2.0 a gift on the floor: a soft green ring and who left it (with the amount for gold)
func _draw_gift_mark(it: Dictionary, c: Vector2) -> void:
	var gc: Color = World.Loot.GIFT_COL
	draw_arc(c + Vector2(0, 6), 15.0 + sin(world.time_s * 4.0) * 1.5, 0.0, TAU, 28, Color(gc, 0.7), 2.0)
	var me: Dictionary = world.players.get(net.my_pid, {})
	if me.is_empty() or Vector2(me["x"], me["y"]).distance_to(Vector2(it["x"], it["y"])) > 4.5: return
	var t := ("%sG " % _short(int(it.get("v", 0))) if it["k"] == "$" else "") + "from " + str(it.get("gn", "a friend"))
	_to(c + Vector2(-90, 30), t, 12, gc, 180, 1)

## A green arrow up: better than the weakest piece in the bag
func _better_arrow(at: Vector2) -> void:
	var tri := PackedVector2Array([at + Vector2(0, -11), at + Vector2(10, 1), at + Vector2(-10, 1)])
	var stem := Rect2(at + Vector2(-4, 0), Vector2(8, 9))
	draw_colored_polygon(PackedVector2Array([at + Vector2(0, -14), at + Vector2(13, 2.5), at + Vector2(6, 2.5), at + Vector2(6, 11), at + Vector2(-6, 11), at + Vector2(-6, 2.5), at + Vector2(-13, 2.5)]), Color(0, 0, 0, 0.85))
	draw_colored_polygon(tri, UI_GREEN)
	draw_rect(stem, UI_GREEN)
	draw_rect(Rect2(at + Vector2(-1.5, -6), Vector2(3, 12)), Color(1, 1, 1, 0.35))

## The six Essences of the Void lords (voidrealm.gd LORDS order), their colour and icon
const ESS_COL := [Color(0.75, 0.75, 0.85), Color(0.75, 0.35, 1.0), Color(1.0, 0.55, 0.75), Color(1.0, 0.9, 0.45), Color(0.95, 0.95, 1.0), Color(0.45, 1.0, 0.9)]
func essence_icon(p: Vector2, px: float, li: int, on: CanvasItem = null) -> void:
	(on if on else self).draw_texture_rect_region(Catalog.ICONS, Rect2(p, Vector2(px, px)), Rect2(clampi(li, 0, 5) * 34 + 1, Items.ESSENCE_ROW * 34 + 1, 32, 32))

## A curse sigil in a sanctuary; next to it, the curse, what it pays and the key that binds it.
## The Void sigils are dark with a skull over the circle, the Red ones bleed
func _draw_sigil(it: Dictionary, c: Vector2, font: Font) -> void:
	var k := str(it.get("ck", ""))
	if not Curses.LIST.has(k): return
	if Curses.is_wish(k): _draw_wish(it, c, k); return
	var t := world.time_s; var sd := float(it["x"])
	var vd := Curses.is_void(k)
	var col := Curses.col(k)
	var fill := Color(Curses.VOID_DARK, 0.85) if vd else Color(0.35, 0.02, 0.02, 0.4)
	var mote := Color(0.7, 0.45, 1.0) if vd else Color(1.0, 0.45, 0.35)
	# a rune circle on the ground, turning, and a second one against it
	var ring := PackedVector2Array()
	for i in 33: ring.append(c + Vector2(cos(i * TAU / 32.0) * 30.0, sin(i * TAU / 32.0) * 12.0 + 14.0))
	if vd: _glow(c + Vector2(0, 14), 46.0, Color(0.0, 0.0, 0.0, 0.7)) # the Void swallows the light around it
	draw_colored_polygon(ring, fill)
	draw_polyline(ring, Color(col, 0.85), 2.0)
	for i in 6:
		var a := t * (0.6 if vd else 0.9) + i * TAU / 6.0
		var rp := c + Vector2(cos(a) * 30.0, sin(a) * 12.0 + 14.0)
		draw_colored_polygon(PackedVector2Array([rp + Vector2(0, -4), rp + Vector2(3, 0), rp + Vector2(0, 4), rp + Vector2(-3, 0)]), Color(mote, 0.9))
	for i in 4:
		var a := -t * 1.4 + i * TAU / 4.0
		draw_arc(c + Vector2(0, 14), 18.0, a, a + 0.9, 6, Color(col.lerp(Color.WHITE, 0.3), 0.6), 1.5)
	# motes rising out of it (the Void ones fall in)
	for i in 6:
		var ph := fmod(t * 0.55 + i / 6.0 + sd * 0.13, 1.0)
		var y := (-40.0 + ph * 52.0) if vd else (12.0 - ph * 52.0)
		var a2 := ph if vd else 1.0 - ph
		_circ(c + Vector2(sin(i * 2.3 + t * 1.3) * 16.0 * (1.0 - ph * 0.6 if vd else 1.0), y), 2.4 * a2 + 0.6, Color(mote, 0.9 * a2))
	# over the circle: a skull for the Void, the glyph of the curse for the Red ones
	var gp := c + Vector2(0, -16.0 + sin(t * 2.2 + sd) * 4.0)
	if vd:
		_glow(gp, 36.0 + sin(t * 3.0 + sd) * 5.0, Color(col, 0.5))
		_glow(gp, 20.0, Color(0, 0, 0, 0.6))
		fx.glyph("skull", gp, 15.0, Color(0.88, 0.8, 1.0))
		fx.glyph(str(Curses.LIST[k][2]), gp + Vector2(16, 12), 6.0, col.lerp(Color.WHITE, 0.3))
	else:
		_glow(gp, 34.0 + sin(t * 3.0 + sd) * 5.0, Color(col, 0.55))
		fx.glyph(str(Curses.LIST[k][2]), gp, 14.0, col.lerp(Color.WHITE, 0.4))
	_to(c + Vector2(-80, 40), HudFx.short_name(k), 15, col.lerp(Color.WHITE, 0.45), 160, 1)
	var me: Dictionary = world.players.get(net.my_pid, {})
	if me.is_empty() or Curses.near(world, me) != it or not world.curse_vote.is_empty(): return # the vote panel tells it
	var n := Curses.heat(world) + 1
	var lines: Array = [[str(Curses.LIST[k][1]), UI_RED], ["Holds until floor %d, the next sanctuary" % Curses.until(world), UI_DIM],
		["Curses stack: with %d held every monster has +%d%% life and +%d%% damage" % [n, int(n * Curses.HEAT_HP * 100), int(n * Curses.HEAT_ATK * 100)], UI_RED],
		["Each curse: +%d%% gold and XP, +%d%% drops" % [int(Curses.GOLD_PER * 100), int(Curses.DROP_PER * 100)], UI_GOLD],
		["Tribute on floor %d, per curse %d boss pieces and %s" % [Curses.until(world), Curses.TRIBUTE_PIECES, _price(300 + Curses.until(world) * 90)], UI_GOLD]]
	if k == "horde": lines.append(["Each monster pays a third, there are ten times as many", UI_DIM])
	var em := Curses.embers_for(n)
	if em > Curses.embers_for(n - 1): lines.append(["Curse number %d: %d Soul Ember%s on the Tribute" % [n, em, "" if em == 1 else "s"], UI_VIOLET])
	if world.players.size() > 1: lines.append(["The party votes first, yes must outnumber no", UI_VIOLET])
	_icard = {"title": str(Curses.LIST[k][0]).to_upper(), "col": col.lerp(Color.WHITE, 0.3), "lines": lines, "key": "Bind"}

## 5.21.0 the dark wishes at the bottom of the sanctuary: Death Wish a pit of living flesh with a horned
## skull over it, Lifeless Void a hole that swallows the light around it
func _draw_wish(it: Dictionary, c: Vector2, k: String) -> void:
	var t := world.time_s; var sd := float(it["x"])
	var hell := k == "deathwish"
	var col := Curses.col(k)
	var pit := PackedVector2Array()
	for i in 33:
		var a := i * TAU / 32.0
		var wob := (1.0 + 0.06 * sin(a * 5.0 + t * 2.6)) if hell else 1.0
		pit.append(c + Vector2(cos(a) * 32.0 * wob, sin(a) * 13.0 * wob + 14.0))
	_glow(c + Vector2(0, 14), 58.0 + sin(t * 2.0 + sd) * 6.0, Color(col, 0.28) if hell else Color(0, 0, 0, 0.8))
	draw_colored_polygon(pit, Color(0.3, 0.02, 0.02, 0.95) if hell else Color(0.0, 0.0, 0.0, 0.97))
	draw_polyline(pit, Color(col, 0.9), 2.5)
	if hell: # flesh that breathes, and blood that wells up
		for i in 7:
			var a := i * TAU / 7.0 + sd
			var lp := c + Vector2(cos(a) * 18.0, sin(a) * 6.0 + 14.0)
			_circ(lp, 4.0 + 2.0 * sin(t * 3.0 + i * 1.7), Color(0.62, 0.08, 0.1, 0.9))
			_circ(lp + Vector2(-1, -1), 1.6, Color(1.0, 0.5, 0.45, 0.6))
		for i in 6: # embers
			var ph := fmod(t * 0.6 + i / 6.0 + sd * 0.11, 1.0)
			_circ(c + Vector2(sin(i * 2.1 + t) * 22.0, 10.0 - ph * 60.0), 2.6 * (1.0 - ph) + 0.6, Color(1.0, 0.45 + 0.3 * ph, 0.1, 1.0 - ph))
	else: # arcs spiralling in, motes falling into nothing
		for i in 4:
			var a := t * 1.8 + i * TAU / 4.0
			draw_arc(c + Vector2(0, 14), 24.0 - fmod(t * 6.0 + i * 5.0, 16.0), a, a + 1.6, 8, Color(col, 0.7), 2.0)
		for i in 8:
			var ph := fmod(t * 0.45 + i / 8.0 + sd * 0.07, 1.0)
			var a := i * TAU / 8.0 + t * 0.6
			_circ(c + Vector2(cos(a) * 46.0 * (1.0 - ph), sin(a) * 20.0 * (1.0 - ph) + 14.0), 2.4 * (1.0 - ph) + 0.5, Color(col.lerp(Color.WHITE, 0.3), 1.0 - ph))
	var gp := c + Vector2(0, -20.0 + sin(t * 1.8 + sd) * 4.0)
	_glow(gp, 40.0 + sin(t * 3.4 + sd) * 6.0, Color(col, 0.55))
	_glow(gp, 18.0, Color(0, 0, 0, 0.55))
	fx.glyph(str(Curses.LIST[k][2]), gp, 16.0, col.lerp(Color.WHITE, 0.35))
	_to(c + Vector2(-80, 44), HudFx.short_name(k), 15, col.lerp(Color.WHITE, 0.45), 160, 1)
	var cnt := int(world.hell_wish) if hell else int(world.void_wish)
	if cnt > 0: _to(c + Vector2(-80, 60), "taken %d" % cnt, 11, Color(col.lerp(Color.WHITE, 0.4), 0.8), 160, 1)
	var me: Dictionary = world.players.get(net.my_pid, {})
	if me.is_empty() or Curses.near(world, me) != it or not world.curse_vote.is_empty(): return
	var lines: Array = [[str(Curses.LIST[k][1]), UI_RED], [Curses.WISH_NOTE, UI_DIM], ["Holds until floor %d, the next sanctuary" % Curses.until(world), UI_DIM]]
	lines.append_array(fx.wish_lines(k, 1))
	lines.append(["Every sanctuary of Hard and Endless offers it again, and it stacks", UI_DIM])
	if world.players.size() > 1: lines.append(["The party votes first, yes must outnumber no", UI_VIOLET])
	_icard = {"title": str(Curses.LIST[k][0]).to_upper(), "col": col.lerp(Color.WHITE, 0.3), "lines": lines, "key": "Bind"}

## The perch of the Bat Familiar: bought once, it follows the hero for the rest of the run
func _draw_pet_perch(it: Dictionary, c: Vector2, font: Font) -> void:
	var L = World.Loot
	var t := world.time_s
	draw_line(c + Vector2(-16, 6), c + Vector2(16, 6), Color(0.45, 0.32, 0.18), 4.0)
	draw_line(c + Vector2(0, 6), c + Vector2(0, 20), Color(0.35, 0.24, 0.14), 4.0)
	_shadow(c + Vector2(0, 20), 12.0)
	var me: Dictionary = world.players.get(net.my_pid, {})
	var owned: bool = not me.is_empty() and L.has_pet(me)
	var bp := c + Vector2(0, -6.0 + sin(t * 2.0) * 2.0)
	_glow(bp, 24.0, Color(L.PET_COL, 0.3))
	_sprite("pet_bat", bp, 30.0 * (1.0 + sin(t * 14.0) * 0.05), false, Color(1, 1, 1, 0.45 if owned else 1.0))
	_to(c + Vector2(-80, 38), "Bat Familiar", 15, L.PET_COL, 160, 1)
	if me.is_empty() or L.near_perch(world, me) != it: return
	var cost: int = L.pet_cost(world)
	if owned:
		_icard = {"title": "BAT FAMILIAR", "col": L.PET_COL, "lines": [["Already at your side", UI_GREEN]], "key": ""}
		return
	_icard = {"title": "BAT FAMILIAR", "col": L.PET_COL, "lines": [
		[_price(cost), UI_GOLD if int(me["gold"]) >= cost else UI_RED],
		["Picks up gold, gems and gear for you", UI_TEXT],
		["Saves the best pieces left behind on a floor", UI_TEXT],
		["Yours for the rest of the run", UI_GREEN]], "key": "Buy"}

## A mercenary post: the fighter waiting to be hired; next to it, the price
func _draw_merc_post(it: Dictionary, c: Vector2, font: Font) -> void:
	var M = World.Mercs
	var k := str(it.get("mk", "guard"))
	if not M.KINDS.has(k): return
	var d: Array = M.KINDS[k]
	var spr: String = {"archer": "A0", "golem": "m_golem", "demon": "m_demon"}.get(str(d[1]), "skel")
	_glow(c, 26.0 + sin(world.time_s * 3.0 + float(it["x"])) * 3.0, Color(M.COL, 0.3))
	_shadow(c + Vector2(0, 14), 12.0)
	_sprite(spr, c - Vector2(0, 4), 44.0 if k != "archer" else 36.0, false, Color(M.COL, 0.85))
	_to(c + Vector2(-80, 26), str(d[0]), 15, M.COL, 160, 1)
	var me: Dictionary = world.players.get(net.my_pid, {})
	if me.is_empty() or M.near(world, me) != it: return
	var cost: int = M.cost(world)
	var has: bool = not M.of(world, net.my_pid).is_empty()
	var lines: Array = [[_price(cost), UI_GOLD if int(me["gold"]) >= cost else UI_RED], [str(d[4]), UI_TEXT],
		["Fights at your side until floor %d" % M.until_of(world.floor_num), UI_GREEN]]
	if has: lines.append(["Your current mercenary leaves", UI_DIM])
	_icard = {"title": str(d[0]).to_upper(), "col": M.COL, "lines": lines, "key": "Hire"}

## A pedestal of the Market (6.1.0): the piece floats over it with its price; next to it, all about it
## 6.5.0 a spell scroll on the floor: the spell's icon over a glow of its school, its name when near
func _draw_scroll(it: Dictionary, c: Vector2, font: Font) -> void:
	var Mg = World.Magic
	var id := str(it.get("sp", ""))
	var col: Color = Mg.SCHOOL_COL.get(Mg.school_of(id), Mg.SCROLL_COL)
	var bob := sin(world.time_s * 3.0 + float(it["x"]) * 2.0) * 2.0
	var me: Dictionary = world.players.get(net.my_pid, {})
	var mine: bool = not me.is_empty() and Mg.knows(me, id)
	draw_rect(Rect2(c.x - 2.0, c.y - 46.0, 4.0, 46.0), Color(col, 0.12 if mine else 0.3))
	_glow(c - Vector2(0, 4), 20.0, Color(col, 0.25 if mine else 0.55))
	_box(Rect2(c - Vector2(13, 17 - bob), Vector2(26, 26)), Color(0.93, 0.85, 0.62, 0.9), Color(0.45, 0.3, 0.12), 3, 2)
	_sprite(Mg.icon_of(id), c - Vector2(0, 4 - bob), 22.0, false, Color(1, 1, 1, 0.6 if mine else 1.0))
	if not me.is_empty() and Vector2(me["x"], me["y"]).distance_to(Vector2(it["x"], it["y"])) < 4.5:
		var nm := Mg.name_of(id) + (" (known)" if mine else " Scroll")
		draw_string_outline(font, c + Vector2(-90, -24), nm, HORIZONTAL_ALIGNMENT_CENTER, 180, 14, 4, Color.BLACK)
		draw_string(font, c + Vector2(-90, -24), nm, HORIZONTAL_ALIGNMENT_CENTER, 180, 14, col)

func _draw_market(it: Dictionary, c: Vector2) -> void:
	var M = World.Market
	if it.has("sp"): _draw_market_scroll(it, c); return
	var ti := int(it.get("ti", 1)); var kind := str(it.get("ik", "ring"))
	var col := _rarity_col(str(World.RARITIES[clampi(ti, 0, World.RARITIES.size() - 1)]))
	var mine: bool = M.owns(it, net.my_pid)
	_shadow(c + Vector2(0, 12), 11.0)
	_sprite("brazier", c + Vector2(0, 4), 34.0, false, Color(0.85, 0.85, 0.95) if not mine else Color(0.5, 0.5, 0.55))
	var bob := sin(world.time_s * 2.5 + float(it["x"]) * 1.7) * 2.0
	_glow(c - Vector2(0, 14), 15.0 + ti * 1.5, Color(col, 0.18 if mine else 0.42))
	cat.icon(c - Vector2(13, 28 - bob), 26.0, kind, ti)
	var me: Dictionary = world.players.get(net.my_pid, {})
	var pr := int(it.get("pr", 0))
	var rich: bool = not me.is_empty() and int(me["gold"]) >= pr
	_to(c + Vector2(-40, 26), "OWNED" if mine else _short(pr) + "G", 12, UI_GREEN if mine else (UI_GOLD if rich else Color(UI_RED, 0.85)), 80, 1)
	if me.is_empty() or M.near(world, me) != it: return
	var full: Dictionary = it.get("it", {})
	var lines: Array = [["%s %s  +%d %s" % [World.RARITIES[ti], Items.kind_name(kind), int(full.get("v", 0)), "damage" if Items.slot_of(kind) == "weapon" else str(Items.STAT.get(kind, ""))], col]]
	if World.WEAPONS.has(kind):
		var dtt: String = World.Arms.text(kind)
		lines.append([("Ranged" if World.WEAPONS[kind]["ranged"] else "Melee") + (", two hands" if kind in World.Arms.TWO_HANDED else "") + ("" if dtt == "" else ", " + dtt), UI_TEXT])
	elif World.Arms.weight_of(kind) >= 0: lines.append([World.Arms.WEIGHT_TEXT[World.Arms.weight_of(kind)], Color(0.6, 0.85, 1.0)])
	if World.Foes.res_text(full) != "": lines.append([World.Foes.res_text(full), Color(0.8, 0.78, 1.0)])
	var pw := Items.power_text(kind, ti)
	if pw != "": lines.append([str(Items.POWERS[kind][0]) + ": " + pw, UI_GOLD])
	if full.has("set"): lines.append([World.Sets.name_of(str(full["set"])) + " set piece", World.Sets.COL])
	var worn: Dictionary = me["gear"].get(Items.slot_of(kind), {})
	if float(it.get("sc", 0.0)) > world.item_score(worn) + 0.01: lines.append(["Better than what you wear", UI_GREEN])
	if mine: lines.append(["You bought your copy", UI_DIM])
	else:
		lines.append([_price(pr), UI_GOLD if rich else UI_RED])
		lines.append(["Every hero buys their own copy", UI_DIM])
	_icard = {"title": str(it.get("nm", "?")).to_upper(), "col": col, "lines": lines, "key": "" if mine else "Buy"}

## 6.5.0 a scroll pedestal of the Market: the spell's icon, the price, its card when near
func _draw_market_scroll(it: Dictionary, c: Vector2) -> void:
	var M = World.Market; var Mg = World.Magic
	var id := str(it["sp"])
	var col: Color = Mg.SCHOOL_COL.get(Mg.school_of(id), Mg.SCROLL_COL)
	var me: Dictionary = world.players.get(net.my_pid, {})
	var mine: bool = M.owns(it, net.my_pid) or (not me.is_empty() and Mg.knows(me, id))
	_shadow(c + Vector2(0, 12), 11.0)
	_sprite("brazier", c + Vector2(0, 4), 34.0, false, Color(0.85, 0.85, 0.95) if not mine else Color(0.5, 0.5, 0.55))
	var bob := sin(world.time_s * 2.5 + float(it["x"]) * 1.7) * 2.0
	_glow(c - Vector2(0, 14), 18.0, Color(col, 0.18 if mine else 0.45))
	_box(Rect2(c - Vector2(13, 28 - bob), Vector2(26, 26)), Color(0.93, 0.85, 0.62, 0.9), Color(0.45, 0.3, 0.12), 3, 2)
	_sprite(Mg.icon_of(id), c - Vector2(0, 15 - bob), 22.0)
	var pr := int(it.get("pr", 0))
	var rich: bool = not me.is_empty() and int(me["gold"]) >= pr
	_to(c + Vector2(-40, 26), "KNOWN" if mine else _short(pr) + "G", 12, UI_GREEN if mine else (UI_GOLD if rich else Color(UI_RED, 0.85)), 80, 1)
	if me.is_empty() or M.near(world, me) != it: return
	var lines: Array = [[Mg.words_of(id) + ".", UI_TEXT], [Mg.info(world, me, id), col], ["Reading it teaches the spell for good. Put it on a spell key in the Spellbook (%s)" % ctl.name("skills"), UI_DIM]]
	if mine: lines.append(["You know this spell", UI_GREEN])
	else: lines.append([_price(pr), UI_GOLD if rich else UI_RED])
	_icard = {"title": (Mg.name_of(id) + " scroll").to_upper(), "col": col, "lines": lines, "key": "" if mine else "Buy"}

## The Gambler's golden idol; next to it, the price of the next wager
func _draw_gambler(it: Dictionary, c: Vector2, font: Font) -> void:
	var G = World.Gamble
	var pulse := 15.0 + sin(world.time_s * 4.0 + float(it["x"])) * 4.0
	_glow(c, pulse * 1.8, Color(G.COL, 0.5))
	draw_texture_rect_region(Catalog.ICONS, Rect2(c - Vector2(18, 24), Vector2(36, 36)), Rect2(69, Items.MISC_ROW * 34 + 1, 32, 32), G.COL.lerp(Color.WHITE, 0.3))
	_to(c + Vector2(-80, 26), "The Gambler", 15, G.COL, 160, 1)
	var me: Dictionary = world.players.get(net.my_pid, {})
	if me.is_empty() or G.near(world, me) != it: return
	var cost: int = G.cost(world, net.my_pid)
	_icard = {"title": "THE GAMBLER", "col": G.COL, "lines": [
		[_price(cost), UI_GOLD if int(me["gold"]) >= cost else UI_RED],
		["A random piece, Uncommon or better", UI_TEXT],
		["Known sets may return on Epic or better", UI_TEXT],
		["Every wager here costs more than the last", UI_DIM]],
		"key": "Wager"}

## A dark altar; next to it, the cost and the gain of its pact and the key that takes it
func _draw_pact_altar(it: Dictionary, c: Vector2, font: Font) -> void:
	var k := str(it.get("pk", "blood"))
	var pulse := 16.0 + sin(world.time_s * 2.5 + float(it["x"])) * 5.0
	_glow(c, pulse * 1.9, Color(Pacts.COL, 0.6))
	_sprite("shrine", c - Vector2(0, 6), 40.0, false, Color(0.75, 0.2, 0.3))
	_to(c + Vector2(-80, 26), str(Pacts.NAME.get(k, "Altar")), 15, Color(1.0, 0.45, 0.5), 160, 1)
	var me: Dictionary = world.players.get(net.my_pid, {})
	if me.is_empty() or Pacts.near(world, me).is_empty(): return
	var free := Pacts.active(world) == ""
	_icard = {"title": str(Pacts.NAME.get(k, "Altar")).to_upper(), "col": Color(1.0, 0.45, 0.5), "lines": [
		[HudFx._cap(str(Pacts.COST.get(k, ""))), UI_RED], [HudFx._cap(str(Pacts.GAIN.get(k, ""))), UI_GOLD], ["For the whole party, this floor only", UI_DIM]] + ([] if free else [["One pact per floor", UI_DIM]]),
		"key": "Take the pact" if free else ""}

func _draw_ghost_merchant(c: Vector2, font: Font) -> void:
	var a := 0.55 + sin(world.time_s * 2.0) * 0.15
	_glow(c, 30.0, Color(0.55, 0.85, 1.0, 0.35))
	_sprite("merchant", c - Vector2(0, 6 + sin(world.time_s * 1.5) * 3.0), 40.0, false, Color(0.7, 0.95, 1.0, a))
	var o: Dictionary = world.event.get("offers", {}).get(net.my_pid, {})
	var txt := "GHOST MERCHANT"
	var col := Color(0.7, 0.95, 1.0)
	if not o.is_empty():
		if o.get("sold", false): txt = "Sold. Farewell..."
		else:
			txt = "%s  %sG  [%s]" % [o["nm"], _short(int(o["price"])), ctl.name("door")]
			col = _rarity_col(str(o["r"]))
	draw_string_outline(font, c + Vector2(-150, -34), txt, HORIZONTAL_ALIGNMENT_CENTER, 300, 15, 4, Color.BLACK)
	draw_string(font, c + Vector2(-150, -34), txt, HORIZONTAL_ALIGNMENT_CENTER, 300, 15, col)

func _draw_pets(off: Vector2) -> void:
	if not pet_on: return
	for pid in world.pets.keys():
		var pet: Dictionary = world.pets[pid]
		if not world.is_tile_visible(int(pet["x"]), int(pet["y"])) and pid != net.my_pid: continue
		var c := off + Vector2(float(pet["x"]), float(pet["y"])) * TILE
		var flap := 1.0 + sin(world.time_s * 18.0 + pid.hash() % 7) * 0.06
		var carry: Dictionary = pet.get("c", {})
		_shadow(c + Vector2(0, 16), 10.0)
		var hero: Dictionary = world.players.get(pid, {})
		var flip: bool = not hero.is_empty() and float(hero["x"]) < float(pet["x"])
		_sprite("pet_bat", c, 26.0 * flap, flip)
		if not carry.is_empty():
			if carry.get("k", "") == "M": _sprite(Gems.sprite(str(carry.get("g", ""))), c + Vector2(0, 12), 14.0)
			elif carry.get("k", "") == "VE": essence_icon(c + Vector2(-7, 6), 14.0, int(carry.get("e", 0)))
			elif carry.get("k", "") == "$":
				draw_texture_rect_region(Catalog.ICONS, Rect2(c + Vector2(-7, 6), Vector2(14, 14)), Rect2(35, Items.MISC_ROW * 34 + 1, 32, 32))
			else: cat.icon(c + Vector2(-7, 6), 14.0, str(carry.get("ik", "Sword")), int(carry.get("ti", 0)))

const PING_COL := {"go": Color(1.0, 0.85, 0.3), "foe": Color(1.0, 0.35, 0.3), "help": Color(0.4, 1.0, 0.55), "loot": Color(0.7, 0.5, 1.0)}
const PING_TXT := {"go": "GO HERE", "foe": "ATTACK", "help": "HELP ME", "loot": "LOOT"}
func _draw_pings(off: Vector2, font: Font) -> void:
	var vs := get_viewport_rect().size
	for g in world.pings:
		var c := off + Vector2(float(g["x"]), float(g["y"])) * TILE
		var col: Color = PING_COL.get(str(g["k"]), Color.WHITE)
		var age := 6.0 - float(g["t"])
		var fade := clampf(float(g["t"]) / 1.5, 0.0, 1.0)
		for i in 2:
			var ph := fmod(age * 1.2 + i * 0.5, 1.0)
			draw_arc(c, 10.0 + ph * 26.0, 0, TAU, 32, Color(col, (1.0 - ph) * 0.8 * fade), 3.0)
		_diamond(c - Vector2(0, 26 + sin(age * 6.0) * 3.0), 8.0, Color(col, fade))
		var txt := "%s  %s" % [PING_TXT.get(str(g["k"]), ""), str(g.get("nm", ""))]
		draw_string_outline(font, c + Vector2(-100, -40), txt, HORIZONTAL_ALIGNMENT_CENTER, 200, 15, 4, Color(0, 0, 0, fade))
		draw_string(font, c + Vector2(-100, -40), txt, HORIZONTAL_ALIGNMENT_CENTER, 200, 15, Color(col, fade))
		# off screen: an arrow at the edge points to it
		var view := Rect2(Vector2(40, 40), vs - Vector2(80, 80))
		if not view.has_point(c):
			var mid := vs * 0.5
			var d := (c - mid).normalized()
			var t := minf(absf((view.size.x * 0.5) / d.x) if absf(d.x) > 0.001 else INF, absf((view.size.y * 0.5) / d.y) if absf(d.y) > 0.001 else INF)
			var at := mid + d * t
			var n := d.orthogonal()
			draw_colored_polygon(PackedVector2Array([at + d * 14.0, at - d * 6.0 + n * 9.0, at - d * 6.0 - n * 9.0]), Color(col, fade))

## Middle mouse or the ping key: a mark where the mouse points. On an enemy it says ATTACK.
func _ping_here(kind := "") -> void:
	if not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	var vs := get_viewport_rect().size
	var mouse := get_local_mouse_position()
	var wp := Vector2(me["x"], me["y"]) + (mouse - vs * 0.5) / (zoom * TILE)
	if map_open:
		var bounds := _big_map_rect(vs)
		if not bounds.has_point(mouse): return
		wp = (mouse - bounds.position) * world.w / bounds.size.x
	var k := kind
	if k == "":
		k = "go"
		for e in world.enemies:
			if world.is_tile_visible(int(e["x"]), int(e["y"])) and Vector2(e["x"], e["y"]).distance_to(wp) < 1.2: k = "foe"; break
		if k == "go":
			for it in world.items:
				if str(it.get("o", net.my_pid)) == net.my_pid and it["k"] in ["G", "M", "C"] and Vector2(it["x"], it["y"]).distance_to(wp) < 0.8: k = "loot"; break
	net.send_ping(wp.x, wp.y, k)

func _near_merchant() -> bool:
	if world.event.get("k", "") != "merchant" or not world.players.has(net.my_pid): return false
	var me: Dictionary = world.players[net.my_pid]
	return Vector2(me["x"], me["y"]).distance_to(Vector2(float(world.event["x"]), float(world.event["y"]))) <= 1.8

func _open_rank() -> void:
	rank_cache = Ranking.load_top(); screen = "RANK"
	_rank_tab(rank_tab)

func _rank_board(tab: int) -> String:
	return "deep" if tab == 1 else "daily-" + World.daily_date()

func _rank_tab(t: int) -> void:
	rank_tab = clampi(t, 0, 2)
	if rank_tab > 0: online.fetch(_rank_board(rank_tab), player_id)

## A Daily run starts on today's map: the first one of the day is the ranked one
func _begin_daily(cls: String) -> void:
	var today := World.daily_date()
	var ranked := daily.begin(today, cls)
	net.my_name = chars.user
	net.start_solo(World.daily_seed(today), cls, SaveMgr.DAILY_SLOT, "DAILY", today, ranked)
	world.log_line = "Daily Challenge %s, %s" % [today, "ranked, one life" if world.daily_ranked else "practice"]

## Sends the hero's best to the online ranking when it gets better. Cheap: two int checks a frame.
func _rank_watch() -> void:
	if debug_on: return
	if not net.active or not world.players.has(net.my_pid): return
	var me: Dictionary = world.players[net.my_pid]
	if world.mode == "DAILY":
		if net.is_offline() and daily.track(world, me):
			online.submit("daily-" + world.daily_day, player_id, chars.user, str(me["name"]), str(me["cls"]), daily.best, daily.best, daily.best_t, int(me["lv"]))
			if daily.dead: SaveMgr.save_slot(net.active_slot, world, net.my_pid)
		return
	if chars.user == "": return
	if _deep_run != world.map_seed: _deep_run = world.map_seed; _deep_sent = 0
	var sc := Online.deep_score(world.floor_num, int(me.get("asc", 0)))
	if sc > _deep_sent and sc >= 5:
		_deep_sent = sc
		online.submit("deep", player_id, chars.user, str(me["name"]), str(me["cls"]), world.floor_num, sc, world.time_s, int(me["lv"]))

## Debug mode: F6 infinite life, F7 enemies ignore you, F8 next floor. F6 and F7 start on.
## Only in solo, so a friend's game is never touched.
func _debug_key(k: int) -> void:
	if not net.is_offline() or not world.players.has(net.my_pid): return
	var pid := net.my_pid
	match k:
		KEY_F6:
			if world.dbg_god.has(pid): world.dbg_god.erase(pid)
			else: world.dbg_god[pid] = true
		KEY_F7:
			if world.dbg_hide.has(pid): world.dbg_hide.erase(pid)
			else: world.dbg_hide[pid] = true
			for e in world.enemies: e["hunt"] = ""; e["hunt_t"] = 0.0; e["state"] = "PATROL"
		KEY_F8:
			world.dbg_next_floor()
		KEY_F9:
			world.dbg_to_boss(pid)
		KEY_F10:
			world.dbg_void(81 if world.floor_num < 81 or not world.is_void(world.floor_num) else int(world.floor_num / 10) * 10 + 11)
		KEY_F11:
			if world.dbg_power.has(pid): world.dbg_power.erase(pid)
			else: world.dbg_power[pid] = true
	_debug_note()

func _debug_note() -> void:
	status_msg = "DEBUG   F6 life %s   F7 no aggro %s   F8 next floor (now %d)   F9 to boss   F10 Void 81   F11 dmg x1000 %s" % ["ON" if world.dbg_god.has(net.my_pid) else "off", "ON" if world.dbg_hide.has(net.my_pid) else "off", world.floor_num, "ON" if world.dbg_power.has(net.my_pid) else "off"]

func _debug_watch() -> void:
	if not net.is_offline() or not world.players.has(net.my_pid): return
	if not bool(world.get_meta("dbg_set", false)): # a new run or a loaded save starts with both on
		world.set_meta("dbg_set", true)
		world.dbg_god[net.my_pid] = true; world.dbg_hide[net.my_pid] = true
	if world.dbg_god.has(net.my_pid):
		var me: Dictionary = world.players[net.my_pid]
		me["hp"] = int(me["max_hp"]); me["alive"] = true
	_debug_note()

## The multiplayer character keeps the hero as it is now: level, gear, bag, gold
func store_char() -> void:
	if net.my_char.is_empty() or not net.active or net.is_offline() or not world.players.has(net.my_pid): return
	var p: Dictionary = world.players[net.my_pid]
	if not p.has("gear") or not p.has("inv"): return
	chars.store(str(net.my_char["cid"]), p)
	net.my_char = chars.get_char(str(net.my_char["cid"]))
