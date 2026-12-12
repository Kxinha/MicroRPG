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
	main.chars.list = []; main.chars.user = "tester"
	var ana: String = main.chars.create("Ana", "Mage"); main.chars.auto = ana
	main._multi("JOIN")
	_ok(main.screen == "JOIN" and main.net.my_name == "Ana" and main.selected_class == "Mage", "Always use this one goes straight to the address")
	main.join_ip = "127.0.0.1:27821"
	_k(KEY_ENTER)
	_ok(main.screen == "HEROES" and main.net.active, "Enter connects and waits for the host")
	_ok(await _until(func(): return main.screen == "PLAY"), "the character goes in at once, no class screen")
	_ok(await _until(func(): return _guest_p().get("cls", "") == "Mage" and str(_guest_p().get("cid", "")) == ana and main.world.players.has(main.net.my_pid)), "the host has Ana's Mage and her screen shows it")
	var pos := Vector2(_guest_p()["x"], _guest_p()["y"]) + Vector2(2.0, 0.0)
	host.world.Loot.drop(host.world, main.net.my_pid, pos, {"k": "$", "v": 717})
	host.world.Loot.drop(host.world, host.my_pid, pos, {"k": "$", "v": 919})
	_ok(await _until(func(): return main.world.items.any(func(it): return it.get("v", 0) == 717)), "the LAN snapshot shows the guest's own gold")
	_ok(not main.world.items.any(func(it): return it.get("v", 0) == 919), "the host's gold stays out of the guest snapshot")
	_guest_p()["lv"] = 6; _guest_p()["gold"] = 321
	await _until(func(): return int(main.world.players.get(main.net.my_pid, {}).get("lv", 1)) == 6)
	_k(KEY_ESCAPE); _k(KEY_M)
	_ok(main.screen == "MENU" and not main.net.active, "M leaves the game")
	_ok(int(main.chars.get_char(ana).get("lv", 0)) == 6, "her character keeps LV 6 on this PC")
	_ok(await _until(func(): return host.roster.size() == 1), "the host keeps her hero")

	main._multi("JOIN")
	_ok(main.join_ip == "127.0.0.1:27821", "the last address is remembered")
	_k(KEY_ENTER)
	_ok(await _until(func(): return main.screen == "PLAY" and main.world.players.has(main.net.my_pid) and int(main.world.players[main.net.my_pid]["lv"]) == 6), "the second visit plays LV 6 again")
	_ok(await _until(func(): return int(_guest_p().get("gold", 0)) == 321 and host.roster.is_empty()), "with her gold, out of the roster")
	main._pause_act("menu")
	_ok(await _until(func(): return host.roster.size() == 1), "she leaves again")

	var bia: String = main.chars.create("Bia", "Rogue"); main.chars.auto = ""
	main._multi("JOIN")
	_ok(main.screen == "CHARS", "without Always use this one the characters are asked")
	_k(KEY_RIGHT); _k(KEY_ENTER)
	_ok(main.screen == "JOIN" and main.net.my_name == "Bia" and main.selected_class == "Rogue", "Enter picks Bia")
	_k(KEY_ENTER)
	_ok(await _until(func(): return main.screen == "PLAY" and str(_guest_p().get("cid", "")) == bia and _guest_p().get("cls", "") == "Rogue"), "Bia is a new Rogue on the host")
	main._pause_act("menu")
	_ok(await _until(func(): return host.multiplayer.get_peers().is_empty()), "the host lets the link go")

	host.save_mp()
	var meta := SaveMgr.get_mp_meta(1, "user://uijoin_")
	_ok(meta.get("friends", []).size() == 2, "the host's save lists Ana and Bia (%s)" % str(meta.get("friends", [])))
	host.stop_session()
	SaveMgr.delete_mp(1, "user://uijoin_")
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://eternal_uijoin.json"))
	print("=== UI JOIN: %d failures ===" % fails)
	quit(1 if fails else 0)
