extends SceneTree
# Guest for tests/mp_horde.sh: counts how many snapshots arrive per second and the longest gap.
var net: Net; var t := 0.0; var last := -1.0; var gap := 0.0; var got := 0; var rep := 0.0; var gaps := 0
var port := int(OS.get_environment("SOAK_PORT"))
var length := float(OS.get_environment("SOAK_TIME"))
func _process(dt: float) -> bool:
	if net == null:
		net = Net.new(); root.add_child(net); net.setup(World.new()); net.my_name = "Friend"
		net.state_updated.connect(func():
			var now := Time.get_ticks_msec() / 1000.0
			if last > 0.0:
				gap = maxf(gap, now - last)
				if now - last > 0.15: gaps += 1
			last = now; got += 1)
		net.join("127.0.0.1", port, "Warrior")
		return false
	t += dt
	net.send_input(sin(t), cos(t * 1.3), true, false, false, false, Vector2(1, 0))
	rep += dt
	if rep >= 5.0:
		print("CLIENT t=%.0f snapshots %.1f/s (host sends 20)  longest gap %d ms  gaps over 150 ms %d  monsters seen %d" % [t, got / rep, int(gap * 1000), gaps, net.world.enemies.size()])
		rep = 0.0; got = 0; gap = 0.0; gaps = 0
	if t > length: quit(0); return true
	return false
