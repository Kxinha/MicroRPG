extends SceneTree
# Host cost of a crowded multiplayer floor (the Horde x10 on a small floor, every monster awake):
# a party of heroes fights in the middle and casts everything they have, like a real fight.
# Prints the world tick (avg, p95, worst), its sections, and the snapshot the host builds for guests.
#   XDG_DATA_HOME=/tmp/mrpg-data godot --headless --path . --script res://tests/bench_crowd.gd
# FL=11 CURSES=horde HEROES=Mage,Rogue,Ranger,Summoner LV=20 SECS=30 SEED=7
func _env(k: String, d: String) -> String:
	var v := OS.get_environment(k)
	return v if v != "" else d

func _init() -> void:
	var fl := int(_env("FL", "11")); var lv := int(_env("LV", "20")); var secs := float(_env("SECS", "30"))
	var w := World.new(); w.init_game(int(_env("SEED", "7")))
	var heroes := _env("HEROES", "Mage,Rogue,Ranger,Summoner").split(",")
	for i in heroes.size(): w.add_player(str(i + 1), "H%d" % (i + 1), heroes[i])
	var cur := {}
	for c in _env("CURSES", "horde").split(",", false): cur[c] = 1
	w.curses = cur
	w.floor_num = fl; w.gen_floor()
	for pid in w.players:
		var p: Dictionary = w.players[pid]
		p["lv"] = lv; p["atk"] = int(p["atk"]) + lv * 2; p["max_hp"] = int(p["max_hp"]) + lv * 10; p["hp"] = p["max_hp"]
		if not w.uses_fury(p): p["max_mp"] = float(p["max_mp"]) + lv * 2
		p["ab"] = [2, 2, 2, 2, 2, 2, 2]
		w.dbg_god[pid] = true
	print("floor %d %dx%d, curses %s, heroes %s LV %d: %d monsters" % [fl, w.w, w.h, str(cur.keys()), ",".join(heroes), lv, w.enemies.size()])
	w.set("prof_on", true) # get/set: the same bench also runs on older builds without the section timer
	var prof: Dictionary = w.get("prof") if w.get("prof") is Dictionary else {}
	# A guest PC on the same floor: it gets the snapshots the way Net.sync_state does (shared part plus
	# the private drops of hero "2"), and moves its monsters between them at 144 frames a second
	var g := World.new(); g.from_dict(w.to_dict())
	var g_unpack := 0.0; var g_apply := 0.0; var g_glide := 0.0; var g_worst := 0.0; var g_n := 0; var g_frames := 0
	var dt := 1.0 / 60.0
	var ticks: Array = []
	var sums := {"it": 0, "e": 0, "fl": 0, "pr": 0, "tot": 0, "sl": 0, "awake": 0}
	var net_ms := 0.0; var pack_ms := 0.0; var pack_b := 0; var raw_b := 0; var nn := 0
	var n := int(secs / dt)
	for f in n:
		var t := f * dt
		for pid in w.players:
			var p: Dictionary = w.players[pid]
			if not p["alive"]: p["alive"] = true; p["hp"] = p["max_hp"]
			if not w.uses_fury(p): p["mp"] = p["max_mp"]
			else: p["mp"] = 100.0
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
		var before := prof.duplicate()
		var t0 := Time.get_ticks_usec()
		w.tick(dt)
		var took := Time.get_ticks_usec() - t0
		ticks.append(took)
		if took > 30000 and OS.get_environment("SPIKES") == "1":
			var parts := []
			for k in prof: parts.append("%s %.1f" % [k, (int(prof[k]) - int(before.get(k, 0))) / 1000.0])
			print("  spike t=%.2f s %.1f ms, alive %d items %d floats %d totems %d: %s" % [t, took / 1000.0, w.enemies.size(), w.items.size(), w.floats.size(), w.totems.size(), ", ".join(parts)])
		sums["it"] += w.items.size(); sums["e"] += w.enemies.size(); sums["fl"] += w.floats.size(); sums["pr"] += w.projectiles.size()
		sums["tot"] += w.totems.size(); sums["sl"] += w.slashes.size()
		for e in w.enemies: if not e.get("zz", false): sums["awake"] += 1
		if f % 6 == 0: # 10 snapshots a second, like a big fight
			var a := Time.get_ticks_usec()
			var sn := w.to_net(f % 60 == 0)
			var b := Time.get_ticks_usec()
			var mine: Array = []; var shared: Array = []
			for it in sn["i"]:
				if not it.has("o"): shared.append(it)
				elif str(it["o"]) == "2": mine.append(it)
			var whole := sn.duplicate(); whole["i"] = shared
			var raw := var_to_bytes(whole)
			var pk := raw.compress(FileAccess.COMPRESSION_DEFLATE)
			var own := var_to_bytes([mine, {}]).compress(FileAccess.COMPRESSION_DEFLATE)
			var c := Time.get_ticks_usec()
			var gd: Dictionary = bytes_to_var(pk.decompress_dynamic(4 * 1024 * 1024, FileAccess.COMPRESSION_DEFLATE))
			var go: Array = bytes_to_var(own.decompress_dynamic(4 * 1024 * 1024, FileAccess.COMPRESSION_DEFLATE))
			gd["i"].append_array(go[0])
			var d1 := Time.get_ticks_usec()
			g.apply_net(gd)
			var d2 := Time.get_ticks_usec()
			for k in 14: g.glide(1.0 / 144.0); g.tick_floats(1.0 / 144.0)
			var d3 := Time.get_ticks_usec()
			g_unpack += (d1 - c) / 1000.0; g_apply += (d2 - d1) / 1000.0; g_glide += (d3 - d2) / 1000.0; g_n += 1; g_frames += 14
			g_worst = maxf(g_worst, (d2 - c) / 1000.0)
			if f % 600 == 300:
				var line := "  snapshot parts at %.0f s:" % t
				for k in sn.keys():
					var v = sn[k]
					var sz := var_to_bytes(v).size()
					if sz > 2000: line += " %s=%dB%s" % [k, sz, ("(%d)" % v.size()) if (v is Array or v is Dictionary) else ""]
				print(line)
			net_ms += (b - a) / 1000.0; pack_ms += (c - b) / 1000.0; pack_b += pk.size(); raw_b += raw.size(); nn += 1
	var s := ticks.duplicate(); s.sort()
	var tot := 0
	for x in ticks: tot += x
	print("tick avg %.2f ms  p50 %.2f  p95 %.2f  p99 %.2f  worst %.2f  (60 ticks/s => %.0f%% of one core)" % [tot / 1000.0 / n, s[n / 2] / 1000.0, s[int(n * 0.95)] / 1000.0, s[int(n * 0.99)] / 1000.0, s[n - 1] / 1000.0, tot / 1000.0 / n * 6.0])
	print("avg items on the floor %.0f" % (float(sums["it"]) / n))
	print("avg alive %.0f (awake %.0f), floats %.0f, projectiles %.0f, ground/totems %.0f, slashes %.0f" % [float(sums["e"]) / n, float(sums["awake"]) / n, float(sums["fl"]) / n, float(sums["pr"]) / n, float(sums["tot"]) / n, float(sums["sl"]) / n])
	print("snapshot (10 a second): to_net %.2f ms, var_to_bytes+deflate %.2f ms, %d B packed (%d B raw)" % [net_ms / nn, pack_ms / nn, pack_b / nn, raw_b / nn])
	print("guest: unpack %.2f ms + apply %.2f ms per snapshot (worst %.2f), glide %.3f ms per frame" % [g_unpack / g_n, g_apply / g_n, g_worst, g_glide / maxi(1, g_frames)])
	var ks: Array = prof.keys(); ks.sort_custom(func(a, b): return prof[a] > prof[b])
	for k in ks: print("  %-14s %.3f ms per tick" % [k, prof[k] / 1000.0 / n])
	quit()
