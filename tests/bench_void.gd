extends SceneTree
## Frame time in the biggest Void arena (floor 89), on the real GPU:
##   XDG_DATA_HOME=/tmp/mrpg-data godot --path . --script res://tests/bench_void.gd
var main: Node2D; var f := 0; var t0 := 0; var proc := 0.0; var worst := 0.0; var last := 0
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
func _process(_d: float) -> bool:
	f += 1
	if f == 4: main.upd.state = Updater.State.CURRENT; main.screen = "MENU"
	if f == 8:
		main.net.start_solo(4242, "Paladin", 3); main.screen = "PLAY"
		var w: World = main.world; w.dbg_void(89)
		var p: Dictionary = w.players["1"]; p["max_hp"] = 99999999; p["hp"] = 99999999; p["lv"] = 60
		w.dbg_god["1"] = true
		w.dbg_to_boss("1")
		main.gfx_mode = 1; main._gfx_low = false; main._apply_gfx()
		Engine.max_fps = 0; DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	if f == 60:
		if OS.get_environment("BENCH_NODRAW") == "1": main.set_meta("nodraw", true)
		t0 = Time.get_ticks_usec(); last = t0; main._prof.clear(); main.net.tick_us = 0; main.net.tick_n = 0; set_meta("fd", Engine.get_frames_drawn()); set_meta("pf", Engine.get_physics_frames())
	if f > 60:
		if OS.get_environment("BENCH_MOVE") == "1": # walk back and forth, a new tile every few frames
			var p: Dictionary = main.world.players["1"]
			var nx: float = p["x"] + (0.12 if (f / 60) % 2 == 0 else -0.12)
			if main.world._can_stand(nx, p["y"]): p["x"] = nx
			main._want_draw = OS.get_environment("BENCH_NODRAW") != "1"
		var now := Time.get_ticks_usec(); worst = maxf(worst, (now - last) / 1000.0); last = now
		proc += Performance.get_monitor(Performance.TIME_PROCESS); set_meta("ph", float(get_meta("ph", 0.0)) + Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS))
	if f == 360:
		var ms := (Time.get_ticks_usec() - t0) / 300000.0
		print("frames drawn %d physics %d" % [Engine.get_frames_drawn() - int(get_meta("fd")), Engine.get_physics_frames() - int(get_meta("pf"))])
		print("BENCH frame %.2f ms (%.0f fps) worst %.1f ms, process %.2f ms, enemies %d, draw calls %d, objects %d" % [ms, 1000.0 / ms, worst, proc / 300.0 * 1000.0, main.world.enemies.size(), Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME), Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME)])
		print("map_rev %d vis_rev %d size %dx%d" % [main.world.map_rev, main.world.vis_rev, main.world.w, main.world.h]); var tn0 := Time.get_ticks_usec(); var pk: PackedByteArray = main.net._pack(main.world.to_net(true)); print("snapshot %d bytes, %d enemies in it, %.2f ms" % [pk.size(), main.world.to_net(false)["e"].size(), (Time.get_ticks_usec() - tn0) / 1000.0]); print("world.tick %.2f ms avg over %d ticks" % [main.net.tick_us / 1000.0 / maxi(1, main.net.tick_n), main.net.tick_n]); print("physics per frame %.2f ms" % (float(get_meta("ph", 0.0)) / 300.0 * 1000.0))
		var ks: Array = main._prof.keys(); ks.sort_custom(func(a, b): return main._prof[a] > main._prof[b])
		for k in ks: print("  %-18s %.2f ms" % [k, main._prof[k] / 300000.0] if not k.ends_with("_n") else "  %s %d" % [k, main._prof[k]])
		SaveMgr.delete_slot(3); quit()
	return false
