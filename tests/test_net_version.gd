extends SceneTree
## Version handshake over real ENet on localhost: same version joins, another
## version is refused with a message on both ends. Run:
##   XDG_DATA_HOME=/tmp/mrpg-data godot --headless --path . --script res://tests/test_net_version.gd

var fails := 0
var host: Net
var client: Net
var phase := 0
var t := 0.0
var ended := ""
var joined := false

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _make(name: String) -> Net:
	var holder := Node.new()
	holder.name = name
	root.add_child(holder)
	# each side gets its own SceneMultiplayer, like two separate games
	set_multiplayer(SceneMultiplayer.new(), holder.get_path())
	var n := Net.new()
	n.name = "Net"
	holder.add_child(n)
	n.setup(World.new())
	return n

func _start(client_version: String, port: int) -> void:
	host = _make("H%d" % port)
	client = _make("C%d" % port)
	host.version_override = "4.1.1"
	client.version_override = client_version
	ended = ""; joined = false; t = 0.0
	client.session_ended.connect(func(r: String) -> void: ended = r)
	client.multiplayer.connected_to_server.connect(func() -> void: joined = true)
	_assert(host.host(port, 7, "Warrior") == OK, "host listens on %d" % port)
	_assert(client.join("127.0.0.1", port, "Mage") == OK, "client connects to %d" % port)

func _init() -> void:
	print("=== MicroRPG version handshake test ===")

func _process(dt: float) -> bool:
	t += dt
	match phase:
		0:
			_start("4.1.1", 27781); phase = 1
		1:
			if joined and host.world.players.size() >= 2 or t > 6.0:
				_assert(joined, "same version: client joined")
				_assert(host.world.players.size() == 2, "same version: host has 2 heroes")
				host.stop_session(); client.stop_session()
				_start("4.1.0", 27782); phase = 2
		2:
			if ended != "" or t > 8.0:
				_assert(not joined, "other version: client never joined")
				_assert(ended.contains("4.1.1") and ended.contains("4.1.0"), "other version: message names both versions (%s)" % ended)
				_assert(host.world.players.size() == 1, "other version: host still alone")
				host.stop_session()
				print("=== RESULT: %d failures ===" % fails)
				quit(1 if fails else 0)
				phase = 3
	return false
