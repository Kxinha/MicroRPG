extends SceneTree
# Two-process LAN check: host waits for a client, prints the client's class.
var net: Net; var t := 0.0
func _init() -> void:
	pass
func _process(dt: float) -> bool:
	if net == null:
		net = Net.new(); root.add_child(net); net.setup(World.new())
		net.host(17777, 1, "Warrior")
		return false
	t += dt
	for pid in net.world.players.keys():
		if pid != "1" and net.world.players[pid]["cls"] == "Mage":
			var d := Vector2(net.world.players[pid]["x"] - net.world.players["1"]["x"], net.world.players[pid]["y"] - net.world.players["1"]["y"]).length()
			print("HOST_OK client is Mage, dist to host %.1f" % d); quit(0)
	if t > 8.0: print("HOST_TIMEOUT"); quit(1)
	return false
