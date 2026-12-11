extends SceneTree
# Two-process LAN check: host waits for a client, prints the client's class.
var net: Net; var t := 0.0
func _init() -> void:
	pass
func _process(dt: float) -> bool:
	if net == null:
		net = Net.new(); root.add_child(net); net.setup(World.new())
		net.host(17777, 1, "Warrior", "HARD")
		return false
	t += dt
	for pid in net.world.players.keys():
		if pid != "1" and net.world.players[pid]["cls"] == "Mage":
			var d := Vector2(net.world.players[pid]["x"] - net.world.players["1"]["x"], net.world.players[pid]["y"] - net.world.players["1"]["y"]).length()
			var et: Dictionary = net.world.players[pid].get("et", {})
			if float(et.get("hp", 0.0)) <= 0.0: print("HOST_FAIL the Eternal Talents of the client did not arrive %s" % str(et)); quit(1); return false
			var nm := str(net.world.players[pid]["name"])
			if nm != "Ana Lúcia the " .strip_edges(): print("HOST_FAIL the name did not arrive clean: '%s'" % nm); quit(1); return false
			print("HOST_OK client %s is Mage, dist to host %.1f, its tree gives %s" % [nm, d, str(et)]); quit(0)
	if t > 8.0: print("HOST_TIMEOUT"); quit(1)
	return false
