extends SceneTree
# Guest side of the bad network soak: walks and attacks like a player, prints when the host goes
# quiet, when it reconnects and which hero it has after that.
var net: Net; var t := 0.0; var dropped := false; var was_rec := false; var quiet := false; var rejoins := 0; var back_t := -1.0
var port := int(OS.get_environment("SOAK_PORT")) if OS.get_environment("SOAK_PORT") != "" else 27778
var length := float(OS.get_environment("SOAK_TIME")) if OS.get_environment("SOAK_TIME") != "" else 60.0
var delay := float(OS.get_environment("SOAK_DELAY")) if OS.get_environment("SOAK_DELAY") != "" else 0.0 # a second copy joins later
var cls := OS.get_environment("SOAK_CLASS") if OS.get_environment("SOAK_CLASS") != "" else "Warrior" # "continue" takes the first saved hero
func _process(dt: float) -> bool:
	if net == null:
		delay -= dt
		if delay > 0.0: return false
		net = Net.new(); root.add_child(net); net.setup(World.new())
		net.my_name = "Friend"
		net.session_ended.connect(func(r): dropped = true; print("CLIENT t=%.1f SESSION ENDED: %s" % [t, r]))
		if cls == "continue":
			net.heroes_offered.connect(func():
				print("CLIENT t=%.1f offered %s" % [t, str(net.offers.map(func(o): return "%s %s LV %d" % [o["name"], o["cls"], int(o["lv"])]))])
				if net.offers.is_empty(): net.pick_new("Warrior")
				else: net.pick(str(net.offers[0]["hid"])))
		net.join("127.0.0.1", port, "" if cls == "continue" else cls)
		return false
	t += dt
	if not dropped: net.send_input(sin(t), cos(t * 1.3), true, false, false, false, Vector2(1, 0))
	if net.quiet_s() > 1.5 and not quiet and not net.reconnecting: quiet = true; print("CLIENT t=%.1f host quiet" % t)
	if net.quiet_s() < 0.5 and quiet: quiet = false; print("CLIENT t=%.1f host back after the hiccup" % t)
	if net.reconnecting and not was_rec: was_rec = true; print("CLIENT t=%.1f link lost, reconnecting" % t)
	if was_rec and not net.reconnecting and net.active and net.world.players.has(net.my_pid):
		was_rec = false; back_t = t + 1.0 # the host gives the old hero back right after the hello
	if back_t > 0.0 and t > back_t and net.world.players.has(net.my_pid):
		back_t = -1.0; rejoins += 1
		var p: Dictionary = net.world.players[net.my_pid]
		print("CLIENT t=%.1f BACK in as %s LV %d gold %d after %d tries" % [t, p["name"], int(p["lv"]), int(p["gold"]), net.rejoin_tries])
	if t > length:
		var me: Dictionary = net.world.players.get(net.my_pid, {})
		print("CLIENT END %s floor %d rejoins %d hero %s %s LV %d" % ["DROPPED" if dropped else "still connected", net.world.floor_num, rejoins, me.get("name", "?"), me.get("cls", "?"), int(me.get("lv", 0))]); quit(0)
	return false
