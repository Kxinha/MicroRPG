extends SceneTree
# The join screens with real key events against a host in the same process (port 27821, never 7777):
# a first visit makes a hero, the next one continues it from the list, New hero and ESC go back.
# Run with XDG_DATA_HOME on a throwaway folder; under xvfb-run with --rendering-driver opengl3 the screens are really drawn.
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
	var mid := Node.new(); mid.name = "Main" # same RPC path as the game's Main/Net
	holder.add_child(mid)
	host = Net.new(); host.name = "Net"
	mid.add_child(host)
	host.setup(World.new())
	host.save_dir = "user://uijoin_"; host.my_name = "Gabi"
	_ok(host.host(27821, 5, "Paladin", "ENDLESS", 1) == OK, "the host listens on 27821")

func _guest_p() -> Dictionary:
	return host.world.players.get(main.net.my_pid, {})

func _run() -> void:
	await process_frame
	main.et.file = "user://eternal_uijoin.json"
	_host()
	main.hero_name = "Ana"; main.net.my_name = "Ana"
	main._multi("JOIN")
	main.join_ip = "127.0.0.1:27821"
	_k(KEY_ENTER)
	_ok(main.screen == "HEROES" and main.net.active, "Enter connects and waits for the host's list")
	_ok(await _until(func(): return main.screen == "CLASS"), "a first visit goes to the classes")
	_k(KEY_3)
	_ok(main.screen == "PLAY", "3 makes a Mage and plays")
	_ok(await _until(func(): return _guest_p().get("cls", "") == "Mage" and main.world.players.has(main.net.my_pid)), "the host has Ana's Mage and her screen shows it")
	_guest_p()["lv"] = 6; _guest_p()["gold"] = 321
	_k(KEY_ESCAPE); _k(KEY_M)
	_ok(main.screen == "MENU" and not main.net.active, "M leaves the game")
	_ok(await _until(func(): return host.roster.size() == 1), "the host keeps her hero")

	main._multi("JOIN")
	_ok(main.join_ip == "127.0.0.1:27821", "the last address is remembered")
	_k(KEY_ENTER)
	_ok(await _until(func(): return main.screen == "HEROES" and main.net.offers_in), "the second visit shows the list")
	_ok(main.net.offers.size() == 1 and int(main.net.offers[0]["lv"]) == 6, "with her Mage LV 6")
	_k(KEY_N); _ok(main.screen == "CLASS", "N goes to the classes")
	_k(KEY_ESCAPE); _ok(main.screen == "HEROES", "ESC on the classes goes back to the list")
	_k(KEY_1); _ok(main.screen == "PLAY", "1 continues the Mage")
	_ok(await _until(func(): return main.world.players.has(main.net.my_pid) and int(main.world.players[main.net.my_pid]["lv"]) == 6), "she plays LV 6 again")
	_ok(int(_guest_p().get("gold", 0)) == 321 and host.roster.is_empty(), "with her gold, out of the roster")
	main._pause_act("menu")
	_ok(await _until(func(): return host.roster.size() == 1), "she leaves again")

	main._multi("JOIN"); _k(KEY_ENTER)
	_ok(await _until(func(): return main.screen == "HEROES" and main.net.offers_in), "third visit")
	_k(KEY_ESCAPE); _ok(main.screen == "JOIN" and not main.net.active, "ESC on the list leaves and goes back to the address")
	_ok(await _until(func(): return host.multiplayer.get_peers().is_empty()), "the host lets the link go")

	host.save_mp()
	var meta := SaveMgr.get_mp_meta(1, "user://uijoin_")
	_ok(meta.get("friends", []).size() == 1 and meta["friends"][0][0] == "Ana", "the host's save lists Ana")
	host.stop_session()
	SaveMgr.delete_mp(1, "user://uijoin_")
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://eternal_uijoin.json"))
	print("=== UI JOIN: %d failures ===" % fails)
	quit(1 if fails else 0)
