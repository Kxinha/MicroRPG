class_name Net
extends Node

signal state_updated
## A client session ended by itself (host left, refused or unreachable).
signal session_ended(reason: String)
## This PC's hero earned Soul Embers (eternal.gd keeps them)
signal embers_won(n: int, why: String, kind: String)
const Eternal := preload("res://eternal.gd")

const DEFAULT_PORT := 7777
const SYNC_INTERVAL := 0.05 # 20 Hz

var world: World
var is_host := true
var active := false
var paused := false
var my_pid := "1"
var active_slot := 1
var _last_floor := 1
var _sync_acc := 0.0
var my_ranks := {} ## the Eternal Talents of this PC, set by main.gd before a run starts

func setup(w: World) -> void:
	world = w
	multiplayer.peer_connected.connect(_on_peer_connected)
	multiplayer.peer_disconnected.connect(_on_peer_disconnected)
	multiplayer.connected_to_server.connect(_on_connected)
	multiplayer.server_disconnected.connect(_drop.bind("The host left the game."))
	multiplayer.connection_failed.connect(_drop.bind("Could not connect to the host."))
	# Version handshake. It runs in SceneMultiplayer's authentication step, before
	# any RPC, because two different versions may not even agree on RPC ids.
	var sm := multiplayer as SceneMultiplayer
	if sm:
		sm.auth_callback = _on_auth
		sm.auth_timeout = 5.0
		sm.peer_authenticating.connect(_on_authenticating)
		sm.peer_authentication_failed.connect(_on_auth_failed)

## Tests set this to pretend to be another version.
var version_override := ""

## Version of the running game code (Boot autoload), "dev" in tests.
func game_version() -> String:
	if version_override != "": return version_override
	var b := get_node_or_null("/root/Boot")
	return str(b.version) if b else "dev"

const AUTH_HELLO := "MICRORPG "
const AUTH_OK := "OK"
const AUTH_VERSION := "VERSION "

# Client side: the server peer is authenticating, say which version we run.
func _on_authenticating(id: int) -> void:
	if not is_host:
		(multiplayer as SceneMultiplayer).send_auth(id, (AUTH_HELLO + game_version()).to_utf8_buffer())

func _on_auth(id: int, data: PackedByteArray) -> void:
	var sm := multiplayer as SceneMultiplayer
	var msg := data.get_string_from_utf8()
	if is_host:
		if msg == AUTH_HELLO + game_version():
			sm.send_auth(id, AUTH_OK.to_utf8_buffer())
			sm.complete_auth(id)
		else:
			# Tell the client which version we run, then let it go.
			sm.send_auth(id, (AUTH_VERSION + game_version()).to_utf8_buffer())
			get_tree().create_timer(1.0).timeout.connect(func() -> void:
				if multiplayer.multiplayer_peer != null and is_host: sm.disconnect_peer(id))
	elif msg == AUTH_OK:
		sm.complete_auth(id)
	elif msg.begins_with(AUTH_VERSION):
		_drop("The host runs MicroRPG %s and you run %s. Both need the same version: update from the main menu (the older one gets the update when it opens)." % [msg.trim_prefix(AUTH_VERSION), game_version()])

func _on_auth_failed(_id: int) -> void:
	if not is_host:
		_drop("The host did not answer the version check. It may run an older MicroRPG: update both games.")

# Ends a client session that the other side ended (or never started).
# Deferred: these callbacks run inside SceneMultiplayer.poll(), and dropping the
# peer there makes poll() use a freed peer (Godot 4.7 crashes).
func _drop(reason: String) -> void:
	_drop_now.call_deferred(reason)

func _drop_now(reason: String) -> void:
	if is_host or not active: return
	multiplayer.multiplayer_peer = null
	active = false; paused = false; is_host = true
	session_ended.emit(reason)

func is_offline() -> bool:
	return multiplayer.multiplayer_peer == null

func _physics_process(dt: float) -> void:
	if not active or world == null or not is_host:
		return
	if paused and is_offline():
		return
	world.tick(dt)
	_hand_out_embers()
	if world.floor_num != _last_floor:
		_last_floor = world.floor_num
		submit_rank()
		if is_offline():
			SaveMgr.save_slot(active_slot, world, my_pid)
	state_updated.emit()
	if multiplayer.multiplayer_peer != null:
		_sync_acc += dt
		if _sync_acc >= SYNC_INTERVAL:
			_sync_acc = 0.0
			_broadcast()

# Soul Embers go to the PC of the hero that earned them
func _hand_out_embers() -> void:
	for got in world.ember_out:
		var pid := str(got[0])
		if pid == my_pid: embers_won.emit(int(got[1]), str(got[2]), str(got[3]))
		elif multiplayer.multiplayer_peer != null and pid.is_valid_int() and int(pid) in multiplayer.get_peers():
			got_embers.rpc_id(int(pid), int(got[1]), str(got[2]), str(got[3]))
	world.ember_out.clear()

@rpc("authority", "reliable")
func got_embers(n: int, why: String, kind: String) -> void:
	embers_won.emit(clampi(n, 0, 3), why.substr(0, 80), kind)

func start_solo(seed_val: int = 1337, cls: String = "Warrior", slot: int = 1, run_mode := "ENDLESS") -> void:
	multiplayer.multiplayer_peer = null
	is_host = true
	active = true
	paused = false
	my_pid = "1"
	active_slot = slot
	world.init_game(seed_val, run_mode)
	world.add_player(my_pid, clean_name(my_name, "Hero"), cls)
	world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), true)
	_last_floor = world.floor_num
	SaveMgr.save_slot(active_slot, world, my_pid)
	state_updated.emit()

func load_solo(slot: int) -> bool:
	multiplayer.multiplayer_peer = null
	is_host = true
	my_pid = "1"
	active_slot = slot
	world.net_left = -1
	if not SaveMgr.load_slot(slot, world):
		return false
	if world.players.has(my_pid):
		world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), false) # the tree as it is now
		world.players[my_pid]["name"] = clean_name(my_name, str(world.players[my_pid]["name"]))
	active = true
	paused = false
	_last_floor = world.floor_num
	state_updated.emit()
	return true

func host(port: int = DEFAULT_PORT, seed_val: int = 1337, cls: String = "Warrior", run_mode := "ENDLESS") -> Error:
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_server(port, 5) # 6 heroes: the host + 5 friends
	if err != OK: return err
	multiplayer.multiplayer_peer = peer
	is_host = true; active = true; paused = false; my_pid = "1"
	world.init_game(seed_val, run_mode)
	world.add_player(my_pid, clean_name(my_name, "Host"), cls)
	world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), true)
	_last_floor = world.floor_num
	_sent_rev = -1
	return OK

var join_class := "Warrior"
var my_name := "" ## the hero name typed in Multiplayer (main.gd settings), "" keeps the default

const NAME_MAX := 14
## A name that every font and every screen can show: letters (accents too), digits, a few signs, 14 at most
static func clean_name(s: String, fallback: String) -> String:
	var out := ""
	for ch in s.strip_edges():
		var c := ch.unicode_at(0)
		if (c >= 32 and c < 127) or (c >= 0xC0 and c <= 0x24F): out += ch
		if out.length() >= NAME_MAX: break
	out = out.strip_edges()
	return out if out != "" else fallback

func join(ip: String = "127.0.0.1", port: int = DEFAULT_PORT, cls: String = "Warrior") -> Error:
	join_class = cls
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_client(ip, port)
	if err != OK: return err
	multiplayer.multiplayer_peer = peer
	is_host = false; active = true; paused = false
	return OK

func stop_session() -> void:
	if active: submit_rank()
	if is_offline() and active:
		SaveMgr.save_slot(active_slot, world, my_pid)
	multiplayer.multiplayer_peer = null
	active = false; paused = false; is_host = true

func send_input(dx: float, dy: float, atk: bool, use_pot: bool, dash: bool = false, skill: bool = false, aim := Vector2.ZERO) -> void:
	if not active or (paused and is_offline()): return
	if is_host:
		world.set_input(my_pid, dx, dy, atk, use_pot, dash, skill, aim)
	elif multiplayer.multiplayer_peer != null:
		req_input.rpc_id(1, dx, dy, atk, use_pot, dash, skill, aim)

func send_buy(slot: int) -> void:
	if not active: return
	if is_host: world.buy_upgrade(my_pid, slot)
	elif multiplayer.multiplayer_peer != null: req_buy.rpc_id(1, slot)

func send_equip(idx: int) -> void:
	if not active: return
	if is_host: world.equip_inv_item(my_pid, idx)
	elif multiplayer.multiplayer_peer != null: req_equip.rpc_id(1, idx)

func send_sell_all() -> void:
	if not active: return
	if is_host: world.sell_all_inv(my_pid)
	elif multiplayer.multiplayer_peer != null: req_sell_all.rpc_id(1)

func submit_rank() -> int:
	if world == null or not world.players.has(my_pid): return -1
	return Ranking.submit(Ranking.entry_for(world, my_pid))

func send_inv(action: String, idx: int = -1) -> void:
	if not active: return
	if is_host: _apply_inv(my_pid, action, idx)
	elif multiplayer.multiplayer_peer != null: req_inv.rpc_id(1, action, idx)

func _apply_inv(pid: String, action: String, idx: int) -> void:
	match action:
		"sell": world.sell_inv_item(pid, idx)
		"junk": world.sell_junk(pid)
		"sort": world.sort_inv(pid)
		"ult": world.cast_ult(pid)
		"spell": world.cast_spell(pid, idx)
		"door": world.use_door(pid)

@rpc("any_peer", "reliable")
func req_inv(action: String, idx: int) -> void:
	if not is_host: return
	_apply_inv(str(multiplayer.get_remote_sender_id()), action, idx)

func send_callout(msg: String) -> void:
	if not active: return
	if is_host: _apply_callout(my_pid, msg)
	elif multiplayer.multiplayer_peer != null: req_callout.rpc_id(1, msg)

func send_talent(branch: int) -> void:
	if not active: return
	if is_host: world.spend_talent(my_pid, branch)
	elif multiplayer.multiplayer_peer != null: req_talent.rpc_id(1, branch)

func _apply_callout(pid: String, msg: String) -> void:
	if not world.players.has(pid): return
	var p: Dictionary = world.players[pid]
	world.log_line = "[%s]: %s" % [p["name"], msg]
	world._spawn_float(p["x"], p["y"] - 0.5, msg, "ok")

@rpc("any_peer", "unreliable_ordered")
func req_input(dx: float, dy: float, atk: bool, use_pot: bool, dash: bool, skill: bool, aim: Vector2) -> void:
	if not is_host: return
	if not aim.is_finite(): aim = Vector2.ZERO
	world.set_input(str(multiplayer.get_remote_sender_id()), dx, dy, atk, use_pot, dash, skill, aim.limit_length(40.0))

@rpc("any_peer", "reliable")
func req_buy(slot: int) -> void:
	if not is_host: return
	world.buy_upgrade(str(multiplayer.get_remote_sender_id()), slot)

@rpc("any_peer", "reliable")
func req_equip(idx: int) -> void:
	if not is_host: return
	world.equip_inv_item(str(multiplayer.get_remote_sender_id()), idx)

@rpc("any_peer", "reliable")
func req_sell_all() -> void:
	if not is_host: return
	world.sell_all_inv(str(multiplayer.get_remote_sender_id()))

@rpc("any_peer", "reliable")
func req_callout(msg: String) -> void:
	if not is_host: return
	_apply_callout(str(multiplayer.get_remote_sender_id()), msg.substr(0, 24))

@rpc("any_peer", "reliable")
func req_talent(branch: int) -> void:
	if not is_host: return
	world.spend_talent(str(multiplayer.get_remote_sender_id()), branch)

# The map goes once per floor (reliable); 20 times a second only the nearby action goes out.
var _sent_rev := -1
var _sync_n := 0

func _pack(d: Variant) -> PackedByteArray:
	return var_to_bytes(d).compress(FileAccess.COMPRESSION_DEFLATE)

func _unpack(raw: PackedByteArray) -> Variant:
	return bytes_to_var(raw.decompress_dynamic(4 * 1024 * 1024, FileAccess.COMPRESSION_DEFLATE))

func _pack_full() -> PackedByteArray:
	return _pack(world.to_dict())

func _broadcast() -> void:
	if _sent_rev != world.map_rev:
		_sent_rev = world.map_rev
		sync_full.rpc(_pack_full())
		world.tile_log.clear()
	elif not world.tile_log.is_empty():
		sync_tiles.rpc(world.tile_log)
		world.tile_log.clear()
	_sync_n += 1
	sync_state.rpc(_pack(world.to_net(_sync_n % 10 == 0)))

@rpc("authority", "reliable")
func sync_full(raw: PackedByteArray) -> void:
	var data = _unpack(raw)
	if typeof(data) != TYPE_DICTIONARY: return
	world.from_dict(data)
	_after_sync()

@rpc("authority", "reliable")
func sync_tiles(list: Array) -> void:
	for t in list:
		if int(t[1]) < world.grid.size() and int(t[0]) < world.w: world._set_tile(int(t[0]), int(t[1]), str(t[2]))
	world.tile_log.clear()
	world._vis_key = ""

@rpc("authority", "unreliable_ordered")
func sync_state(raw: PackedByteArray) -> void:
	var data = _unpack(raw)
	if typeof(data) != TYPE_DICTIONARY: return
	world.apply_net(data)
	_after_sync()

func _after_sync() -> void:
	if world.floor_num != _last_floor:
		_last_floor = world.floor_num
		submit_rank()
	state_updated.emit()

func _on_peer_connected(id: int) -> void:
	if not is_host: return
	var pid := str(id)
	world.add_player(pid, "P" + pid.substr(0, 3), "Warrior")
	sync_full.rpc_id(id, _pack_full())

func _on_peer_disconnected(id: int) -> void:
	if not is_host: return
	world.remove_player(str(id))

func _on_connected() -> void:
	my_pid = str(multiplayer.get_unique_id())
	req_hello.rpc_id(1, join_class, my_ranks, my_name)

# Client tells the host which class it picked and its Eternal Talents; host swaps the fresh hero to that class
@rpc("any_peer", "reliable")
func req_hello(cls: String, ranks: Dictionary = {}, pname: String = "") -> void:
	if not is_host: return
	var pid := str(multiplayer.get_remote_sender_id())
	if not World.CLASSES.has(cls) or not world.players.has(pid): return
	if int(world.players[pid]["lv"]) > 1: return
	var name := clean_name(pname, str(world.players[pid]["name"]))
	world.remove_player(pid)
	world.add_player(pid, name, cls)
	world.set_eternal(world.players[pid], Eternal.bonuses_of(ranks), true) # clean() keeps only real nodes and ranks
