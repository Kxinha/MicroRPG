extends SceneTree
# Renders the network notices (guest waiting, guest reconnecting, host waiting for a guest) to PNG.
# Run under xvfb-run with XDG_DATA_HOME pointing to a throwaway folder. Uses port 27799, never 7777.
var main: Node2D
var frame := 0
func _init() -> void:
	main = load("res://main.tscn").instantiate()
	root.add_child(main)

func _process(_dt: float) -> bool:
	frame += 1
	if main: main.queue_redraw()
	var net: Net = main.net if main else null
	match frame:
		5:
			main.et.file = "user://eternal_shot.json"
			net.my_name = "Ana"
			net.start_solo(777, "Ranger", 3, "TRIAL")
			main.world.floor_num = 16; main.world.gen_floor()
			main.screen = "PLAY"
			var peer := ENetMultiplayerPeer.new(); peer.create_server(27799, 2)
			net.multiplayer.multiplayer_peer = peer # not offline any more
			net.is_host = false; net._join_ip = "127.0.0.1"; net._join_port = 27799
			net._rejoin_wait = 999.0; net.last_rx = Time.get_ticks_msec() - 5200
		12: _save("net_wait"); net.reconnecting = true; net.rejoin_tries = 3; net.rejoin_left = 42.0
		18:
			_save("net_rejoin"); net.reconnecting = false; net.is_host = true
			main.world.add_player("2", "Bia", "Mage")
			net._last_in["2"] = Time.get_ticks_msec() - 6400
		24: _save("net_host"); main.queue_free(); main = null
		27: quit()
	return false

func _save(n: String) -> void:
	var img := root.get_texture().get_image()
	img.save_png("/tmp/mrpg-shots/%s.png" % n)
	print("saved ", n)
