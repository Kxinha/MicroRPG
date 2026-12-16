extends SceneTree
# The whole game (drawing too) on a crowded floor: tests/bench_crowd.gd's party fights the Horde while
# the screen follows the first hero. Prints frame times, the world tick and main.gd's draw sections.
# Run only through tests/iso.sh (no window on the desktop):
#   tests/iso.sh MICRORPG_PROF=1 FL=45 CURSES=horde -- --path . --rendering-driver opengl3 --script res://tests/bench_crowd_draw.gd
var main: Node2D
func _env(k: String, d: String) -> String:
	var v := OS.get_environment(k)
	return v if v != "" else d

func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _drive(w: World, t: float, f: int) -> void:
	for pid in w.players:
		var p: Dictionary = w.players[pid]
		if not p["alive"]: p["alive"] = true; p["hp"] = p["max_hp"]
		p["mp"] = p["max_mp"] if not w.uses_fury(p) else 100.0
		if pid == main.net.my_pid and _env("BOTS_ONLY", "") == "1": continue
		var best: Dictionary = {}; var bd := 1e9
		for e in w.enemies:
			var d := absf(e["x"] - p["x"]) + absf(e["y"] - p["y"])
			if d < bd: bd = d; best = e
		var aim := Vector2(1, 0); var mv := Vector2(sin(t * 0.7 + int(pid)), cos(t * 0.5 + int(pid))) * 0.6
		if not best.is_empty():
			aim = Vector2(best["x"] - p["x"], best["y"] - p["y"])
			mv = aim.normalized() * (1.0 if aim.length() > 3.0 else -0.4)
		w.set_input(pid, mv.x, mv.y, true, false, f % 90 == int(pid) * 7, f % 120 == int(pid) * 11, aim)
		for i in range(4, -1, -1):
			if World.Spells.known(p, i): w.cast_spell(pid, i)
		w.cast_ult(pid)

func _run() -> void:
	for i in 4: await process_frame
	main.upd.state = Updater.State.CURRENT; main.screen = "MENU"
	main.et.file = "user://eternal_bench.json"
	main.gfx_mode = 1; main._gfx_low = false; main.vsync_on = false; main._apply_gfx()
	var heroes := _env("HEROES", "Mage,Rogue,Ranger,Summoner").split(",")
	main.net.start_solo(int(_env("SEED", "7")), heroes[0], 3, "ENDLESS"); main._enter_play("bench")
	var w: World = main.world
	for i in range(1, heroes.size()): w.add_player(str(i + 1), "H%d" % (i + 1), heroes[i])
	var cur := {}
	for c in _env("CURSES", "horde").split(",", false): cur[c] = 1
	w.curses = cur; w.floor_num = int(_env("FL", "45")); w.gen_floor()
	var lv := int(_env("LV", "20"))
	for pid in w.players:
		var p: Dictionary = w.players[pid]
		p["lv"] = lv; p["atk"] = int(p["atk"]) + lv * 2; p["max_hp"] = int(p["max_hp"]) + lv * 10; p["hp"] = p["max_hp"]
		if not w.uses_fury(p): p["max_mp"] = float(p["max_mp"]) + lv * 2
		p["ab"] = [2, 2, 2, 2, 2, 2, 2]
		w.dbg_god[pid] = true
	print("BENCH floor %d %dx%d, %d monsters, curses %s, fps cap %d" % [w.floor_num, w.w, w.h, w.enemies.size(), str(cur.keys()), Engine.max_fps])
	var times: Array = []
	var t0 := Time.get_ticks_usec(); var last := t0
	var secs := float(_env("SECS", "20"))
	var f := 0
	main._prof.clear(); main.net.tick_us = 0; main.net.tick_n = 0
	var on_screen := 0
	while Time.get_ticks_usec() - t0 < secs * 1e6:
		_drive(w, (Time.get_ticks_usec() - t0) / 1e6, f); f += 1
		await process_frame
		var now := Time.get_ticks_usec(); times.append((now - last) / 1000.0); last = now
		var me: Dictionary = w.players[main.net.my_pid]
		for en in w.enemies:
			if absf(en["x"] - me["x"]) < 12 and absf(en["y"] - me["y"]) < 8: on_screen += 1
	var tot := (Time.get_ticks_usec() - t0) / 1000.0
	var s := times.duplicate(); s.sort(); var n := s.size()
	var slow := 0
	for x in times: if x > 50.0: slow += 1
	print("BENCH frames %d avg %.2f ms (%.0f fps) p50 %.1f p95 %.1f p99 %.1f worst %.1f, over 50 ms %d, world tick %.2f ms x %d, monsters on screen %.0f, alive %d, floats %d, items %d" % [n, tot / n, 1000.0 * n / tot, s[n / 2], s[int(n * 0.95)], s[int(n * 0.99)], s[n - 1], slow, main.net.tick_us / maxf(1.0, main.net.tick_n) / 1000.0, main.net.tick_n, float(on_screen) / n, w.enemies.size(), w.floats.size(), w.items.size()])
	var mn := float(maxi(1, int(main._prof.get("main_n", 1))))
	var ks: Array = main._prof.keys(); ks.sort_custom(func(a, b): return main._prof[a] > main._prof[b])
	for k in ks:
		if str(k).ends_with("_n"): continue
		print("  %-18s %.3f ms per draw" % [k, main._prof[k] / mn / 1000.0])
	if _env("SHOT", "") != "": root.get_texture().get_image().save_png(_env("SHOT", ""))
	quit(0)
