extends SceneTree
var net: Net; var t := 0.0
func _init() -> void:
	pass
func _process(dt: float) -> bool:
	if net == null:
		net = Net.new(); root.add_child(net); net.setup(World.new())
		net.my_ranks = {"root": 1, "1a": 2, "nope": 9} # a fake node must be dropped by the host
		net.my_name = "  Ana Lúcia the very long name"
		net.join("127.0.0.1", 17777, "Mage")
		return false
	t += dt
	if t > 6.0:
		print("CLIENT mode %s" % net.world.mode); quit(0)
	return false
