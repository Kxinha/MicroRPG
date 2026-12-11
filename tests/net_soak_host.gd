extends SceneTree
# Host side of the bad network soak (tests/net_soak.sh): plays floors with a bot hero, changes
# floor every 15 s and prints when a guest drops and the ENet link stats.
# The guest "Friend" is raised to level 7 with 1234 gold once, so a rejoin can prove it kept its hero.
# SOAK_HOST_QUIT=20 closes the game at 20 s like the Quit button does.
var net: Net; var t := 0.0; var next_floor := 15.0; var rep := 0.0; var raised := false
var port := int(OS.get_environment("SOAK_PORT")) if OS.get_environment("SOAK_PORT") != "" else 27777
var length := float(OS.get_environment("SOAK_TIME")) if OS.get_environment("SOAK_TIME") != "" else 60.0
var quit_at := float(OS.get_environment("SOAK_HOST_QUIT")) if OS.get_environment("SOAK_HOST_QUIT") != "" else -1.0
func _process(dt: float) -> bool:
	if net == null:
		net = Net.new(); root.add_child(net); net.setup(World.new())
		net.host(port, 89560, "Cleric", "TRIAL", 1) # slot 1 in the throwaway folder: saves on every floor
		net.world.floor_num = 16; net.world.gen_floor()
		net.multiplayer.peer_disconnected.connect(func(id): print("HOST t=%.1f guest %d DROPPED, heroes kept for rejoin %d" % [t, id, net.roster.size()]))
		net.multiplayer.peer_connected.connect(func(id): print("HOST t=%.1f guest %d joined" % [t, id]))
		return false
	t += dt
	var w := net.world
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]; p["hp"] = p["max_hp"]; p["alive"] = true
		if not raised and pid != "1" and p["name"] == "Friend":
			raised = true; p["lv"] = 7; p["gold"] = 1234; print("HOST t=%.1f Friend raised to LV 7" % t)
	w.set_input("1", sin(t * 0.7), cos(t * 0.5), true, false, false, false, Vector2(1, 0))
	if t > next_floor:
		next_floor += 15.0; w.floor_num += 1; w.gen_floor()
	if quit_at > 0.0 and t > quit_at:
		print("HOST t=%.1f closes the game" % t); net.stop_session(); quit(0); return true
	rep += dt
	if rep >= 5.0:
		rep = 0.0
		var ep := net.multiplayer.multiplayer_peer as ENetMultiplayerPeer
		for id in net.multiplayer.get_peers():
			var pp := ep.get_peer(id)
			if pp == null: print("HOST t=%.0f peer %d is listed but has no link" % [t, id]); continue
			print("HOST t=%.0f rtt %d ms  loss %.1f%%  throttle %d" % [t, pp.get_statistic(ENetPacketPeer.PEER_ROUND_TRIP_TIME), pp.get_statistic(ENetPacketPeer.PEER_PACKET_LOSS) / 655.36, pp.get_statistic(ENetPacketPeer.PEER_PACKET_THROTTLE)])
		if not net.lagging().is_empty(): print("HOST t=%.0f waiting for %s" % [t, str(net.lagging())])
	if t > length:
		var who := PackedStringArray()
		for pid in w.players.keys(): who.append("%s %s LV %d" % [w.players[pid]["name"], w.players[pid]["cls"], int(w.players[pid]["lv"])])
		print("HOST END guests %d heroes %s" % [net.multiplayer.get_peers().size(), ", ".join(who)]); quit(0)
	return false
