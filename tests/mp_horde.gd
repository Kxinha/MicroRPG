extends SceneTree
# Multiplayer cost on a Horde floor (about 900 monsters): host tick, snapshot build, size, guest apply.
func _init() -> void:
	var net := Net.new()
	var w := World.new(); w.init_game(4242, "ENDLESS"); w.add_player("1", "Host", "Cleric"); w.add_player("2", "Friend", "Warrior")
	w.curses = {"horde": 1}
	w.floor_num = int(OS.get_environment("HF")) if OS.get_environment("HF") != "" else 95
	w.gen_floor()
	w.dbg_god = {"1": true, "2": true}
	var g := World.new(); g.from_dict(net._unpack(net._pack(w.to_dict())))
	print("floor %d  monsters %d  full map %d B" % [w.floor_num, w.enemies.size(), net._pack(w.to_dict()).size()])
	var bad := 0; var shown := 0
	var tick := 0; var build := 0; var pack := 0; var unpack := 0; var apply := 0; var sz := 0; var mx := 0; var near := 0; var n := 0
	for i in 120:
		if i % 30 == 0 and not w.enemies.is_empty(): # both heroes walk into a crowd
			var e: Dictionary = w.enemies[(i * 7919) % w.enemies.size()]
			for pid in w.players.keys():
				w.players[pid]["x"] = e["x"] + 1.0 + int(pid); w.players[pid]["y"] = e["y"]
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]; p["hp"] = p["max_hp"]; p["alive"] = true
			w.set_input(pid, sin(i * 0.1 + int(pid)), cos(i * 0.07), true, false, false, false, Vector2(1, 0))
		var t := Time.get_ticks_usec()
		w.tick(1.0 / 60.0); w.tick(1.0 / 60.0); w.tick(1.0 / 60.0)
		tick += Time.get_ticks_usec() - t
		t = Time.get_ticks_usec(); var st := w.to_net(i % 10 == 0); build += Time.get_ticks_usec() - t
		near += st["e"].size()
		t = Time.get_ticks_usec(); var raw := net._pack(st); pack += Time.get_ticks_usec() - t
		sz += raw.size(); mx = maxi(mx, raw.size())
		t = Time.get_ticks_usec(); var d = net._unpack(raw); unpack += Time.get_ticks_usec() - t
		t = Time.get_ticks_usec(); g.apply_net(d); apply += Time.get_ticks_usec() - t
		n += 1
		var by := {}
		for e in w.enemies: by[e["id"]] = e
		for ge in g.enemies:
			var he: Dictionary = by.get(ge["id"], {})
			if he.is_empty(): continue
			for k in ["k", "name", "affix", "max_hp", "hp", "state", "bk", "rk", "enr"]:
				if he.get(k, World.NET_DEF.get(k)) != ge.get(k): bad += 1; if bad < 4: print("MISMATCH id %s %s host %s guest %s" % [ge["id"], k, he.get(k), ge.get(k)])
			if absf(float(he["x"]) - float(ge["x"])) > 0.011 and not ge.has("tx"): bad += 1
		shown += g.enemies.size()
	print("monsters left %d, sent per snapshot %d" % [w.enemies.size(), near / n])
	print("host: 3 ticks %.2f ms (one 60 Hz tick %.2f ms)  build %.2f ms  pack %.2f ms" % [tick / n / 1000.0, tick / n / 3000.0, build / n / 1000.0, pack / n / 1000.0])
	print("snapshot avg %d B max %d B => %.0f KB/s, UDP packets of 1400 B each: %d" % [sz / n, mx, sz / n * 20.0 / 1024.0, ceili(float(sz / n) / 1400.0)])
	print("guest: unpack %.2f ms  apply %.2f ms per snapshot" % [unpack / n / 1000.0, apply / n / 1000.0])
	print("guest check: %d monsters compared, mismatches %d" % [shown, bad])
	net.free()
	quit(1 if bad > 0 else 0)
