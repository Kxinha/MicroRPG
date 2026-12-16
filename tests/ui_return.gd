extends SceneTree
# 5.20.0 Return button: plays solo / joins a host (port 27851, never 7777), leaves to the menu,
# then E brings it back to the same save, or the same friend with the same hero, no questions.
# Run through tests/iso.sh (throwaway data, no window on the desktop).
var main: Node2D
var host: Net
var fails := 0

func _ok(c: bool, m: String) -> void:
	print("[PASS] " if c else "[FAIL] ", m)
	if not c: fails += 1

func _k(code: int) -> void:
	var e := InputEventKey.new(); e.keycode = code; e.pressed = true
	main._unhandled_key_input(e)

func _until(cond: Callable, secs := 8.0) -> bool:
	var t0 := Time.get_ticks_msec()
	while not cond.call():
		if Time.get_ticks_msec() - t0 > secs * 1000.0: return false
		await process_frame
	return true

func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)
	_run.call_deferred()

func _host() -> void:
	var holder := Node.new(); holder.name = "H"
	root.add_child(holder)
	set_multiplayer(SceneMultiplayer.new(), holder.get_path())
	var mid := Node.new(); mid.name = "Main"
	holder.add_child(mid)
	host = Net.new(); host.name = "Net"
	mid.add_child(host)
	host.setup(World.new())
	host.save_dir = "user://uiret_"; host.my_name = "Gabi"
	_ok(host.host(27851, 5, "Paladin", "ENDLESS", 1) == OK, "the host listens on 27851")

func _menu() -> void:
	main.net.stop_session(); main.screen = "MENU"; main._load_last()

func _run() -> void:
	await process_frame
	main.et.file = "user://eternal_uiret.json"
	_ok(not main._can_return(), "a fresh game has no Return button")
	# --- solo
	main.net.my_char = {}
	main.net.start_solo(777, "Rogue", 2, "ENDLESS")
	main._enter_play("test")
	main.world.floor_num = 7; main.world.gen_floor()
	SaveMgr.save_slot(2, main.world, main.net.my_pid)
	main._note_last()
	_ok(str(main.last_game.get("kind")) == "solo" and int(main.last_game.get("slot")) == 2, "solo play is remembered (%s)" % str(main.last_game))
	_menu()
	_ok(main._can_return(), "the menu offers Return")
	_k(KEY_E)
	_ok(main.screen == "PLAY" and main.net.is_offline() and main.net.active_slot == 2 and main.world.floor_num == 7, "E goes back to slot 2, floor 7 (%s, floor %d)" % [main.screen, main.world.floor_num])
	# --- a friend's game
	_menu()
	_host()
	main.chars.list = []; main.chars.user = "tester"
	var ana: String = main.chars.create("Ana", "Mage"); main.chars.auto = ana
	main._multi("JOIN")
	main.join_ip = "127.0.0.1:27851"
	_k(KEY_ENTER)
	_ok(await _until(func(): return main.screen == "PLAY" and main.world.players.has(main.net.my_pid) and main.net.my_hid != ""), "joined the friend as Ana")
	var hid: String = main.net.my_hid
	main._note_last()
	_ok(str(main.last_game.get("kind")) == "join" and str(main.last_game.get("hid")) == hid and str(main.last_game.get("ip")) == "127.0.0.1:27851", "the friend's game is remembered (%s)" % str(main.last_game))
	_menu()
	_ok(await _until(func(): return host.world.players.size() == 1 or host.roster.size() > 0, 5.0), "the host keeps Ana's hero after she left")
	main.chars.auto = "" # Return must not need the character screen
	_ok(main._can_return(), "the menu offers Return to the friend")
	_k(KEY_E)
	_ok(await _until(func(): return main.screen == "PLAY" and main.world.players.has(main.net.my_pid) and main.net.my_hid == hid, 10.0), "E reconnects and takes the same hero back (%s, hid %s)" % [main.screen, main.net.my_hid])
	var mages: int = host.world.players.values().filter(func(p): return p["cls"] == "Mage").size()
	_ok(mages == 1 and host.world.players.size() == 2, "no second copy of the hero on the host (%d players)" % host.world.players.size())
	# --- a hosted save that was cleared offers nothing
	main.last_game = {"kind": "host", "slot": 3, "ip": "", "hid": "", "cid": "", "label": ""}
	_ok(not main._can_return(), "an empty hosted slot shows no Return")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)
