extends SceneTree
# Guest frame cost on a crowded Horde floor: the full game (drawing) joins tests/mp_guest_draw.sh's
# headless host and records frame times and the MICRORPG_PROF sections. GUEST_MODE=solo runs the
# same floor as a host instead, to compare. Run only through tests/iso.sh (no window on the desktop).
var main: Node2D
var times: Array = []
var hitch := 0

func _until(cond: Callable, secs := 10.0) -> bool:
	var t0 := Time.get_ticks_msec()
	while not cond.call():
		if Time.get_ticks_msec() - t0 > secs * 1000.0: return false
		await process_frame
	return true

func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _run() -> void:
	for i in 4: await process_frame
	main.upd.state = Updater.State.CURRENT; main.screen = "MENU"
	main.et.file = "user://eternal_gd.json"
	main.gfx_mode = 1; main._gfx_low = false; main.vsync_on = false; main._apply_gfx()
	if OS.get_environment("GUEST_MODE") == "solo":
		main.net.start_solo(4242, "Mage", 3, "ENDLESS"); main._enter_play("test")
		var w: World = main.world; w.curses = {"horde": 1}; w.floor_num = int(OS.get_environment("HF")); w.gen_floor()
		w.dbg_god["1"] = true
	else:
		main.chars.list = []; main.chars.user = "tester"
		var c: String = main.chars.create("Ana", "Mage"); main.chars.auto = c
		main._multi("JOIN"); main.join_ip = "127.0.0.1:" + OS.get_environment("SOAK_PORT")
		var e := InputEventKey.new(); e.keycode = KEY_ENTER; e.pressed = true; main._unhandled_key_input(e)
		if not await _until(func(): return main.screen == "PLAY" and main.world.players.has(main.net.my_pid)):
			print("GUEST could not join (%s)" % main.screen); quit(1); return
	print("GUEST in play, fps cap %d vsync %s" % [Engine.max_fps, DisplayServer.window_get_vsync_mode()])
	for i in 120: await process_frame
	main._prof.clear()
	var fd0 := Engine.get_frames_drawn(); var t0 := Time.get_ticks_usec(); var last := t0
	var secs := float(OS.get_environment("SOAK_TIME")) - 6.0
	var ne := 0; var nn := 0
	while Time.get_ticks_usec() - t0 < secs * 1e6:
		await process_frame
		var now := Time.get_ticks_usec(); var ms := (now - last) / 1000.0; last = now
		times.append(ms); if ms > 50.0: hitch += 1
		if main.world.players.has(main.net.my_pid):
			var p: Dictionary = main.world.players[main.net.my_pid]
			for en in main.world.enemies:
				if absf(en["x"] - p["x"]) < 12 and absf(en["y"] - p["y"]) < 8: ne += 1
			nn += 1
	var tot := (Time.get_ticks_usec() - t0) / 1000.0
	var s := times.duplicate(); s.sort()
	var n := s.size()
	print("GUEST %s frames %d drawn %d avg %.2f ms p50 %.1f p95 %.1f p99 %.1f worst %.1f, over 50 ms %d, monsters on screen %.0f" % [OS.get_environment("GUEST_MODE"), n, Engine.get_frames_drawn() - fd0, tot / n, s[n / 2], s[int(n * 0.95)], s[int(n * 0.99)], s[n - 1], hitch, float(ne) / maxi(1, nn)])
	var mn := float(maxi(1, int(main._prof.get("main_n", 1))))
	var ks: Array = main._prof.keys(); ks.sort_custom(func(a, b): return main._prof[a] > main._prof[b])
	for k in ks:
		if str(k).ends_with("_n"): print("  %s %d" % [k, main._prof[k]])
		else: print("  %-18s %.3f ms per draw, %.0f ms total" % [k, main._prof[k] / mn / 1000.0, main._prof[k] / 1000.0])
	main.net.stop_session(); quit(0)
