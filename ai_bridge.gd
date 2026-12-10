class_name AIBridge
extends Node

const AI_PORT := 7778
var server := TCPServer.new()
var clients: Array = [] # [{peer: StreamPeerTCP, pid: String, buf: String}]
var world: World
var net: Net
var _next_ai := 1

func start(w: World, n: Net, port: int = AI_PORT) -> Error:
	world = w
	net = n
	return server.listen(port, "127.0.0.1")

func _process(_delta: float) -> void:
	if not server.is_listening() or not net.is_host or not net.active or world.grid.is_empty():
		return
	while server.is_connection_available():
		var peer := server.take_connection()
		var pid := "ai_" + str(_next_ai)
		_next_ai += 1
		world.add_player(pid, pid.to_upper())
		clients.append({"peer": peer, "pid": pid, "buf": ""})
		_send(peer, world.to_ai_text(pid))

	for i in range(clients.size() - 1, -1, -1):
		var c: Dictionary = clients[i]
		var peer: StreamPeerTCP = c["peer"]
		peer.poll()
		if peer.get_status() != StreamPeerTCP.STATUS_CONNECTED:
			world.remove_player(c["pid"])
			clients.remove_at(i)
			continue
		var avail := peer.get_available_bytes()
		if avail > 0:
			c["buf"] += peer.get_utf8_string(avail)
			while c["buf"].find("\n") != -1:
				var idx: int = c["buf"].find("\n")
				var line: String = c["buf"].substr(0, idx).strip_edges().to_upper()
				c["buf"] = c["buf"].substr(idx + 1)
				if line != "" and line != "STATE":
					world.apply_ai_cmd(c["pid"], line)
				_send(peer, world.to_ai_text(c["pid"]))

func _send(peer: StreamPeerTCP, txt: String) -> void:
	peer.put_data((txt + "\n---\n").to_utf8_buffer())
