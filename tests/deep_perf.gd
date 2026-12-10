extends SceneTree
# Measures map gen, tick cost and net snapshot size on very deep floors with 6 heroes
func _init() -> void:
	var w := World.new(); w.init_game(7)
	for i in 6: w.add_player(str(i+1), "P%d" % i, ["Warrior","Cleric","Mage","Rogue","Shaman","Warrior"][i])
	for f in [101, 301, 1001, 2001]:
		w.floor_num = f
		var t0 := Time.get_ticks_usec(); w.gen_floor(); var g := Time.get_ticks_usec() - t0
		t0 = Time.get_ticks_usec()
		for k in 60: w.tick(1.0/30.0)
		var tk := (Time.get_ticks_usec() - t0) / 60
		var t1 := Time.get_ticks_usec(); var full := var_to_bytes(w.to_dict()).compress(FileAccess.COMPRESSION_DEFLATE); var ft := Time.get_ticks_usec() - t1
		print("FULL %d B %d ms" % [full.size(), ft/1000])
		print("F%d map %dx%d enemies %d gen %d ms tick %d us net %d B" % [f, w.w, w.h, w.enemies.size(), g/1000, tk, var_to_bytes(w.to_net(false)).compress(FileAccess.COMPRESSION_DEFLATE).size()])
	quit()
