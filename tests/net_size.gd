extends SceneTree
# Bytes the host sends per second on a floor: full map once per floor, light state 20 times a second.
func _init() -> void:
	var net := Net.new()
	for fl in [16, 45, 60, 100]:
		var w := World.new(); w.init_game(89560, "TRIAL"); w.add_player("1", "Host", "Cleric"); w.add_player("2", "Friend", "Warrior")
		w.floor_num = fl; w.gen_floor()
		var full := net._pack(w.to_dict()).size()
		var light := 0; var big := 0; var n := 0; var mx := 0
		for i in 200:
			for pid in w.players.keys():
				var p: Dictionary = w.players[pid]; p["hp"] = p["max_hp"]
				w.set_input(pid, sin(i * 0.1 + int(pid)), cos(i * 0.07), true, false, false, false, Vector2(1, 0))
			w.tick(1.0 / 60.0); w.tick(1.0 / 60.0); w.tick(1.0 / 60.0)
			var sz := net._pack(w.to_net(i % 10 == 0)).size()
			light += sz; n += 1; mx = maxi(mx, sz)
			if sz > 1300: big += 1
		print("F%d  full map %d B   state avg %d B, max %d B, over one UDP packet %d of %d   => %.1f KB/s per client" % [fl, full, light / n, mx, big, n, light / n * 20.0 / 1024.0])
	net.free()
	quit()
