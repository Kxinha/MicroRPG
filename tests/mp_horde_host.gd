extends SceneTree
# Host for tests/mp_horde.sh: a Horde floor (about 900 monsters), the bot host walks into crowds.
var net: Net; var t := 0.0; var rep := 0.0; var hop := 0.0
var port := int(OS.get_environment("SOAK_PORT"))
var length := float(OS.get_environment("SOAK_TIME"))
func _process(dt: float) -> bool:
	if net == null:
		net = Net.new()
		if OS.get_environment("HOST_AS_MAIN") == "1": # the full game joins: same RPC path as main.tscn
			var m := Node.new(); m.name = "Main"; root.add_child(m); net.name = "Net"; m.add_child(net)
		else: root.add_child(net)
		net.setup(World.new())
		net.host(port, 4242, "Cleric", "ENDLESS", 0)
		var w0 := net.world
		w0.curses = {"horde": 1}; w0.floor_num = int(OS.get_environment("HF")); w0.gen_floor()
		print("HOST monsters %d" % w0.enemies.size())
		return false
	t += dt
	var w := net.world
	hop += dt
	for pid in w.players.keys():
		var p: Dictionary = w.players[pid]; p["hp"] = p["max_hp"]; p["alive"] = true
		if hop > 4.0 and not w.enemies.is_empty():
			var e: Dictionary = w.enemies[int(t * 7919) % w.enemies.size()]
			p["x"] = e["x"] + 1.0 + int(pid) % 3; p["y"] = e["y"]
	if hop > 4.0: hop = 0.0
	if OS.get_environment("HOST_FIGHT") == "1": # both heroes spam every spell, like a real fight
		for pid in w.players.keys():
			var p: Dictionary = w.players[pid]; p["mp"] = p.get("max_mp", 100)
			if p.has("spell_cd"): p["spell_cd"] = {}
			w.cast_spell(pid, int(t * 13.0) % 5)
			if pid != "1": w.set_input(pid, cos(t), sin(t * 0.8), true, false, false, true, Vector2(cos(t * 3), sin(t * 3)))
	w.set_input("1", sin(t * 0.7), cos(t * 0.5), true, false, false, false, Vector2(1, 0))
	rep += dt
	if rep >= 5.0:
		rep = 0.0
		var ep := net.multiplayer.multiplayer_peer as ENetMultiplayerPeer
		for id in net.multiplayer.get_peers():
			var pp := ep.get_peer(id)
			if pp: print("HOST t=%.0f rtt %d ms loss %.1f%% throttle %d monsters %d tick %.2f ms" % [t, pp.get_statistic(ENetPacketPeer.PEER_ROUND_TRIP_TIME), pp.get_statistic(ENetPacketPeer.PEER_PACKET_LOSS) / 655.36, pp.get_statistic(ENetPacketPeer.PEER_PACKET_THROTTLE), w.enemies.size(), net.tick_us / maxf(1.0, net.tick_n) / 1000.0])
		net.tick_us = 0; net.tick_n = 0
		var sn := w.to_net(false); var line := "HOST parts"
		for k in ["p", "e", "i", "pr", "sl", "flts", "zn", "tot", "pet", "run"]:
			line += " %s=%d/%dB" % [k, sn[k].size(), net._pack(sn[k]).size()]
		print(line + " all=%dB raw %dB" % [net._pack(sn).size(), var_to_bytes(sn).size()])
		if OS.get_environment("HOST_KEYS") == "1":
			var pd: Dictionary = sn["p"]["1"]; var rows := []
			for k in pd.keys(): rows.append([var_to_bytes(pd[k]).size(), k, str(pd[k]).left(60)])
			rows.sort(); rows.reverse(); print("HOST pkeys %d: %s" % [pd.size(), str(rows.slice(0, 14))])
			if not sn["pr"].is_empty(): print("HOST proj ", sn["pr"][0])
	if t > length: net.stop_session(); quit(0); return true
	return false
