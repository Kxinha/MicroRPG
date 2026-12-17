class_name Net
extends Node

signal state_updated
## A client session ended by itself (host left, refused or unreachable).
signal session_ended(reason: String)
## This PC's hero earned Soul Embers (eternal.gd keeps them)
signal embers_won(n: int, why: String, kind: String)
## Guest: the host listed this player's saved heroes (net.offers), time to continue one or make a new one
signal heroes_offered
const Eternal := preload("res://eternal.gd")

const DEFAULT_PORT := 7777
const SYNC_INTERVAL := 0.05 # 20 Hz
const BIG_SNAPSHOT := 4000 ## bytes: above this the host sends 10 snapshots a second
# ENet drops a peer after about 5 s without answers. A VPN like ZeroTier or Radmin
# changing its route goes quiet for longer than that, so the link now waits 15 to 45 s.
const PEER_TIMEOUT_LIMIT := 32
const PEER_TIMEOUT_MIN := 15000
const PEER_TIMEOUT_MAX := 45000
const REJOIN_FOR := 60.0 ## seconds a guest that lost the host keeps trying to get back in
const STALE_MS := 400 ## host: a guest silent this long stops walking and swinging
const LAG_MS := 2000 ## host: a guest silent this long shows as waiting

var world: World
var is_host := true
var active := false
var paused := false
var my_pid := "1"
var active_slot := 1
var _last_floor := 1
var _sync_acc := 0.0
var _sync_every := SYNC_INTERVAL ## a big snapshot (a Horde fight) goes 10 times a second so a slow upload keeps up
var my_ranks := {} ## the Eternal Talents of this PC, set by main.gd before a run starts
# Guest side
var reconnecting := false ## the host went quiet for too long: trying to get back in
var rejoin_left := 0.0
var rejoin_tries := 0
var last_rx := 0 ## msec when the host last sent the game
var _live_rx := 0 ## msec of the last light snapshot, for the glide time
var _rejoin_wait := 0.0
var _join_ip := "127.0.0.1"
var _join_port := DEFAULT_PORT
var _live := false ## this guest got the map at least once
var _synced := false ## the host sent the map on this link, so it takes our packets now
var _sent_in := 0 ## msec of the last input sent, a still guest sends a heartbeat
# Host side
var _last_in := {} ## pid -> msec of the last input from that guest
var _addr := {} ## pid -> address of that guest
var _greeted := {} ## peer ids that said hello: their side of the handshake is done, the light state may go
# Multiplayer saves. The host keeps the hero of every guest that played with it, by hero id (hid):
# roster[hid] = {owner, name, fl, p} for heroes not in play, _seat[pid] = {hid, owner} for those in play.
var roster := {}
var _seat := {}
var _who := {} ## pid -> {owner, name, ranks} told in the hello, before the guest picks a hero
var mp_slot := 0 ## multiplayer save slot of this host, 0 = none
var save_dir := "user://" ## tests point it somewhere else
const ROSTER_MAX := 40
const AUTOSAVE_S := 120.0
var _autosave_t := 0.0
# Guest side of the saves
var my_id := "" ## this PC's player id (main.gd keeps it in settings.cfg), how hosts recognise us
var my_hid := "" ## id of the hero we play on this host, a dropped link picks it again by itself
var offers: Array = [] ## [{hid, name, cls, lv, fl, gold}] heroes of ours the host has saved
var offers_in := false

func setup(w: World) -> void:
	world = w
	multiplayer.peer_connected.connect(_on_peer_connected)
	multiplayer.peer_disconnected.connect(_on_peer_disconnected)
	multiplayer.connected_to_server.connect(_on_connected)
	multiplayer.server_disconnected.connect(_on_server_gone)
	multiplayer.connection_failed.connect(_on_connect_failed)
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
	if b and b.from_source: return "5.2.0-beta"
	return str(b.version) if b else "dev"

const AUTH_HELLO := "MICRORPG "
const AUTH_OK := "OK"
const AUTH_VERSION := "VERSION "

# Client side: the server peer is authenticating, say which version we run.
func _on_authenticating(id: int) -> void:
	_long_timeout(id)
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
	active = false; paused = false; is_host = true; reconnecting = false; _live = false
	session_ended.emit(reason)

func _long_timeout(id: int) -> void:
	var ep := multiplayer.multiplayer_peer as ENetMultiplayerPeer
	if ep == null: return
	var pp := ep.get_peer(id)
	if pp: pp.set_timeout(PEER_TIMEOUT_LIMIT, PEER_TIMEOUT_MIN, PEER_TIMEOUT_MAX)

# The link to the host died. ENet only sends a goodbye when the host really closes the game, and
# that one comes while the host still talks. A dead network ends the link only after 15 s or more
# of silence: then keep the screen and try to get back in, the host keeps the hero.
func _on_server_gone() -> void:
	if is_host or not active: return
	if not _live or quiet_s() < 3.0:
		_drop("The host closed the game." if _live else "The host left the game.")
		return
	if not reconnecting:
		reconnecting = true; rejoin_left = REJOIN_FOR; rejoin_tries = 0; _rejoin_wait = 1.0

func _on_connect_failed() -> void:
	if reconnecting: _rejoin_wait = minf(_rejoin_wait, 1.0) # the host is not back yet, try again soon
	else: _drop("Could not connect to the host.")

# Runs outside SceneMultiplayer.poll(), so swapping the peer here is safe
func _rejoin_step(dt: float) -> void:
	rejoin_left -= dt
	if rejoin_left <= 0.0:
		_drop_now("Lost the connection to the host for a minute. Join again: the host keeps your hero while the game goes on.")
		return
	_rejoin_wait -= dt
	if _rejoin_wait > 0.0: return
	_rejoin_wait = 5.0
	rejoin_tries += 1
	var peer := ENetMultiplayerPeer.new()
	if peer.create_client(_join_ip, _join_port) == OK:
		multiplayer.multiplayer_peer = peer

## True when the host is connected and has let us in
func online() -> bool:
	return not is_host and not reconnecting and _synced and multiplayer.multiplayer_peer != null and 1 in multiplayer.get_peers()

## Seconds since the host last sent the game (guest), 0 on the host
func quiet_s() -> float:
	if is_host or not active or last_rx == 0: return 0.0
	return (Time.get_ticks_msec() - last_rx) / 1000.0

## Host: guests that went quiet, [[name, seconds]]
func lagging() -> Array:
	var out := []
	if not is_host or is_offline(): return out
	var now := Time.get_ticks_msec()
	for pid in _last_in.keys():
		if now - int(_last_in[pid]) > LAG_MS and world.players.has(pid):
			out.append([str(world.players[pid]["name"]), (now - int(_last_in[pid])) / 1000.0])
	return out


func is_offline() -> bool:
	return multiplayer.multiplayer_peer == null

var tick_us := 0; var tick_n := 0 # host world.tick cost, read by the bench
var no_save := false ## the built-in benchmark (bench.gd): no save slot, no ranking

## 5.25.0: a frame that ran late makes Godot run up to 8 world ticks in the next one to catch up. When one
## tick costs most of a frame by itself (a giant Horde on a slower PC) that never ends: 8 ticks a frame,
## a few frames a second, the host looks frozen and every friend with it. While ticks stay that heavy the
## catch up stops at 2 ticks a frame, so the fight runs a little slower instead of the screen stopping.
const STEP_CAP := 2
var tick_ms := 0.0 ## host: moving average of the world tick
func _step_cap(took_us: int) -> void:
	tick_ms = lerpf(tick_ms, took_us / 1000.0, 0.05)
	var budget := 1000.0 / Engine.physics_ticks_per_second
	var cap := Engine.max_physics_steps_per_frame
	if tick_ms > budget * 0.6: cap = STEP_CAP
	elif tick_ms < budget * 0.4: cap = 8
	if cap != Engine.max_physics_steps_per_frame: Engine.max_physics_steps_per_frame = cap

func _physics_process(dt: float) -> void:
	if not active or world == null: return
	if not is_host:
		if reconnecting: _rejoin_step(dt)
		elif online() and Time.get_ticks_msec() - _sent_in > 150: send_input(0.0, 0.0, false, false) # heartbeat
		return
	if paused and is_offline():
		return
	if not _last_in.is_empty():
		var now := Time.get_ticks_msec()
		for pid in _last_in.keys(): # its input stopped coming: the hero stands still instead of running into a wall
			if now - int(_last_in[pid]) > STALE_MS: world.set_input(pid, 0.0, 0.0, false, false)
	var t_tick := Time.get_ticks_usec()
	world.tick(dt)
	var took := Time.get_ticks_usec() - t_tick
	tick_us += took; tick_n += 1
	_step_cap(took)
	_hand_out_embers()
	if world.floor_num != _last_floor:
		_last_floor = world.floor_num
		submit_rank()
		if is_offline():
			if not no_save: SaveMgr.save_slot(active_slot, world, my_pid)
		elif mp_slot > 0: save_mp(); _autosave_t = 0.0 # friends' heroes too
	elif mp_slot > 0:
		_autosave_t += dt
		if _autosave_t >= AUTOSAVE_S: _autosave_t = 0.0; save_mp() # a long floor never risks more than 2 minutes (17 ms on floor 1501)
	state_updated.emit()
	if multiplayer.multiplayer_peer != null:
		_sync_acc += dt
		if _sync_acc >= _sync_every:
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

func start_solo(seed_val: int = 1337, cls: String = "Warrior", slot: int = 1, run_mode := "ENDLESS", daily_day := "", daily_ranked := false) -> void:
	multiplayer.multiplayer_peer = null
	is_host = true
	active = true
	paused = false
	my_pid = "1"
	active_slot = slot
	world.init_game(seed_val, run_mode)
	world.daily_day = daily_day
	world.daily_ranked = daily_ranked
	world.add_player(my_pid, clean_name(my_name, "Hero"), cls)
	world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), true)
	_last_floor = world.floor_num
	if not no_save: SaveMgr.save_slot(active_slot, world, my_pid)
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
		if world.mode != "DAILY": world.players[my_pid]["name"] = clean_name(my_name, str(world.players[my_pid]["name"]))
	active = true
	paused = false
	_last_floor = world.floor_num
	state_updated.emit()
	return true

func host(port: int = DEFAULT_PORT, seed_val: int = 1337, cls: String = "Warrior", run_mode := "ENDLESS", slot := 0) -> Error:
	var err := _listen(port)
	if err != OK: return err
	world.init_game(seed_val, run_mode)
	world.add_player(my_pid, clean_name(my_name, "Host"), cls)
	world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), true)
	_host_char(true)
	_last_floor = world.floor_num
	mp_slot = slot; roster.clear(); _autosave_t = 0.0
	if mp_slot > 0: save_mp()
	return OK

## Hosts a multiplayer save again: the world, the host's hero and every friend's hero waiting to be picked
func host_saved(slot: int, port: int = DEFAULT_PORT) -> Error:
	var data := SaveMgr.read_mp(slot, save_dir)
	if data.is_empty(): return ERR_FILE_NOT_FOUND
	var err := _listen(port)
	if err != OK: return err
	world.net_left = -1
	world.from_dict(data["world"])
	if world.players.has(my_pid):
		world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), false) # the tree as it is now
		world.players[my_pid]["name"] = clean_name(my_name, str(world.players[my_pid]["name"]))
	roster = data.get("roster", {}) if data.get("roster", {}) is Dictionary else {}
	_host_char(false)
	_last_floor = world.floor_num
	mp_slot = slot; _autosave_t = 0.0
	return OK

func _listen(port: int) -> Error:
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_server(port, 5) # 6 heroes: the host + 5 friends
	if err != OK: return err
	multiplayer.multiplayer_peer = peer
	is_host = true; active = true; paused = false; my_pid = "1"
	_sent_rev = -1
	_last_in.clear(); _addr.clear(); _greeted.clear(); _seat.clear(); _who.clear()
	return OK

## Host: writes the multiplayer save, with the friends in play as they are now
func save_mp() -> bool:
	if not is_host or mp_slot <= 0 or not world.players.has(my_pid): return false
	var all := roster.duplicate()
	for pid in _seat.keys():
		if world.players.has(pid): all[_seat[pid]["hid"]] = _entry(pid)
	return SaveMgr.save_mp(mp_slot, world, my_pid, all, save_dir)

func _entry(pid: String) -> Dictionary:
	var p: Dictionary = world.players[pid]
	return {"owner": str(_seat[pid]["owner"]), "name": str(p["name"]), "fl": world.floor_num, "p": p.duplicate(true)}

var join_class := ""
var my_char := {} ## multiplayer character of this PC (chars.gd): {cid, name, cls, p}. {} = the old way (pick on the host)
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

## cls "" lets the player choose a saved hero or a class after connecting (heroes_offered);
## a class picks a new hero of it at once (tests and scripts)
func join(ip: String = "127.0.0.1", port: int = DEFAULT_PORT, cls: String = "") -> Error:
	join_class = cls
	my_hid = ""; offers = []; offers_in = false
	if my_id == "": my_id = "%08x%08x" % [randi(), randi()]
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_client(ip, port)
	if err != OK: return err
	multiplayer.multiplayer_peer = peer
	is_host = false; active = true; paused = false
	_join_ip = ip; _join_port = port; _live = false; _synced = false; reconnecting = false
	last_rx = Time.get_ticks_msec()
	return OK

func stop_session() -> void:
	if active: submit_rank()
	if is_offline() and active and not no_save:
		SaveMgr.save_slot(active_slot, world, my_pid)
	elif active and is_host: save_mp()
	mp_slot = 0
	multiplayer.multiplayer_peer = null
	active = false; paused = false; is_host = true; reconnecting = false; _live = false
	tick_ms = 0.0; Engine.max_physics_steps_per_frame = 8

func send_input(dx: float, dy: float, atk: bool, use_pot: bool, dash: bool = false, skill: bool = false, aim := Vector2.ZERO, run := false) -> void:
	if not active or (paused and is_offline()): return
	if is_host:
		world.set_input(my_pid, dx, dy, atk, use_pot, dash, skill, aim, run)
	elif online():
		_sent_in = Time.get_ticks_msec()
		req_input.rpc_id(1, dx, dy, atk, use_pot, dash, skill, aim, run)

func send_buy(slot: int) -> void:
	if not active: return
	if is_host: world.buy_upgrade(my_pid, slot)
	elif online(): req_buy.rpc_id(1, slot)

func send_equip(idx: int) -> void:
	if not active: return
	if is_host: world.equip_inv_item(my_pid, idx)
	elif online(): req_equip.rpc_id(1, idx)

func send_sell_all() -> void:
	if not active: return
	if is_host: world.sell_all_inv(my_pid)
	elif online(): req_sell_all.rpc_id(1)

func submit_rank() -> int:
	if no_save or world == null or world.mode == "DAILY" or not world.players.has(my_pid): return -1
	return Ranking.submit(Ranking.entry_for(world, my_pid))

func send_inv(action: String, idx: int = -1) -> void:
	if not active: return
	if is_host: _apply_inv(my_pid, action, idx)
	elif online(): req_inv.rpc_id(1, action, idx)

func _apply_inv(pid: String, action: String, idx: int) -> void:
	match action:
		"sell": world.sell_inv_item(pid, idx)
		"junk": world.sell_junk(pid)
		"sort": world.sort_inv(pid)
		"ability": world.upgrade_ability(pid, idx)
		"slot": world.set_spell_slot(pid, idx) # 6.5.0 spell key * 64 + Magic.ORDER index
		"attr": world.spend_attr(pid, World.Attrs.from_code(idx)) # 6.4.0 attribute * 16 + sub skill
		"aug": world.pick_aug(pid, idx) # an Empower: ability * 10 + choice
		"upgrade": world.upgrade_item(pid, idx)
		"reforge": world.reforge_item(pid, idx)
		"lock": world.lock_item(pid, idx)
		"aeq": world.toggle_auto_equip(pid)
		"sfl", "swp": world.toggle_bag_rule(pid, action)
		"unequip": world.unequip_item(pid, idx)
		"ult": world.cast_ult(pid)
		"spell": world.cast_spell(pid, idx)
		"door": world.use_door(pid)
		"vote": world.Curses.vote(world, pid, idx == 1) # the party vote on a sigil
		"drill": world.drill_socket(pid, idx)
		_:
			if action.begins_with("gem_put:"): world.socket_gem(pid, idx, action.substr(8, 8))
			elif action.begins_with("gem_out:"): world.unsocket_gem(pid, idx, int(action.substr(8, 2)))
			elif action.begins_with("fuse:"): world.fuse_gems(pid, action.substr(5, 8))
			elif action == "asp_x": world.extract_aspect(pid, idx)
			elif action == "drop": World.Loot.gift_gear(world, pid, idx)
			elif action == "off": world.equip_off(pid, idx)
			elif action == "gold": World.Loot.gift_gold(world, pid, idx)
			elif action.begins_with("asp_i:"): world.imprint_aspect(pid, idx, action.substr(6, 16))
			elif action.begins_with("set_a:"): world.attune_set(pid, idx, action.substr(6, 16))
			elif action.begins_with("void:"): world.void_infuse(pid, idx, int(action.substr(5, 2)))

@rpc("any_peer", "reliable")
func req_inv(action: String, idx: int) -> void:
	if not is_host: return
	_apply_inv(str(multiplayer.get_remote_sender_id()), action, idx)

func send_callout(msg: String) -> void:
	if not active: return
	if is_host: _apply_callout(my_pid, msg)
	elif online(): req_callout.rpc_id(1, msg)

func send_ping(x: float, y: float, k: String) -> void:
	if not active: return
	if is_host: world.add_ping(my_pid, x, y, k)
	elif online(): req_ping.rpc_id(1, x, y, k)

@rpc("any_peer", "reliable")
func req_ping(x: float, y: float, k: String) -> void:
	if not is_host: return
	world.add_ping(str(multiplayer.get_remote_sender_id()), x, y, k.substr(0, 6))

func send_talent(branch: int) -> void:
	if not active: return
	if is_host: world.spend_talent(my_pid, branch)
	elif online(): req_talent.rpc_id(1, branch)

func _apply_callout(pid: String, msg: String) -> void:
	if not world.players.has(pid): return
	var p: Dictionary = world.players[pid]
	world.log_line = "[%s]: %s" % [p["name"], msg]
	world._spawn_float(p["x"], p["y"] - 0.5, msg, "ok")

@rpc("any_peer", "unreliable_ordered")
func req_input(dx: float, dy: float, atk: bool, use_pot: bool, dash: bool, skill: bool, aim: Vector2, run: bool) -> void:
	if not is_host: return
	var pid := str(multiplayer.get_remote_sender_id())
	if _last_in.has(pid): _last_in[pid] = Time.get_ticks_msec()
	if not aim.is_finite(): aim = Vector2.ZERO
	world.set_input(pid, dx, dy, atk, use_pot, dash, skill, aim.limit_length(40.0), run)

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

func _for_guest(state: Dictionary, id: int) -> PackedByteArray:
	var pid := str(id)
	var data := state.duplicate()
	var visible: Array = []
	for it in state["i"]:
		if not it.has("o") or str(it["o"]) == pid:
			visible.append(World.Loot.net_copy(it))
	data["i"] = visible
	var pets := {}
	for owner in state.get("pet", {}):
		var pet: Dictionary = state["pet"][owner].duplicate()
		var carried: Dictionary = pet.get("c", {})
		pet["c"] = World.Loot.net_copy(carried) if owner == pid and not carried.is_empty() else {}
		pets[owner] = pet
	data["pet"] = pets
	return _pack(data)

func _broadcast() -> void:
	var peers := multiplayer.get_peers()
	if _sent_rev != world.map_rev:
		_sent_rev = world.map_rev
		var full := world.to_dict()
		for id in peers: sync_full.rpc_id(id, _for_guest(full, id))
		world.tile_log.clear()
	elif not world.tile_log.is_empty():
		sync_tiles.rpc(world.tile_log)
		world.tile_log.clear()
	_sync_n += 1
	var state := world.to_net(_sync_n % 10 == 0)
	var shared: Array = []
	var private := {}
	for it in state["i"]:
		if not it.has("o"):
			shared.append(it)
			continue
		var owner := str(it["o"])
		if not private.has(owner): private[owner] = []
		private[owner].append(it)
	state["i"] = shared
	var pets := {}
	for owner in state["pet"]:
		var pet: Dictionary = state["pet"][owner]
		pets[owner] = {"x": pet["x"], "y": pet["y"], "c": {}}
	var all_pets: Dictionary = state["pet"]
	state["pet"] = pets
	var raw := _pack(state)
	_sync_every = SYNC_INTERVAL * 2.0 if raw.size() > BIG_SNAPSHOT else SYNC_INTERVAL
	for id in peers:
		if not _greeted.has(id): continue
		var pid := str(id)
		var carry: Dictionary = all_pets.get(pid, {}).get("c", {})
		var visible := _pack([private.get(pid, []), World.Loot.net_copy(carry) if not carry.is_empty() else {}])
		sync_state.rpc_id(id, raw, visible)

@rpc("authority", "reliable")
func sync_full(raw: PackedByteArray) -> void:
	var data = _unpack(raw)
	if typeof(data) != TYPE_DICTIONARY: return
	last_rx = Time.get_ticks_msec(); _live = true; _synced = true
	world.from_dict(data)
	_after_sync()

@rpc("authority", "reliable")
func sync_tiles(list: Array) -> void:
	last_rx = Time.get_ticks_msec()
	for t in list:
		if int(t[1]) < world.grid.size() and int(t[0]) < world.w: world._set_tile(int(t[0]), int(t[1]), str(t[2]))
	world.tile_log.clear()
	world._vis_key = ""

@rpc("authority", "unreliable_ordered")
func sync_state(raw: PackedByteArray, visible: PackedByteArray) -> void:
	var data = _unpack(raw)
	if typeof(data) != TYPE_DICTIONARY: return
	var own = _unpack(visible)
	if own is Array and own.size() == 2:
		data["i"].append_array(own[0])
		if data["pet"].has(my_pid): data["pet"][my_pid]["c"] = own[1]
	var now := Time.get_ticks_msec()
	if _live_rx > 0: world.glide_s = lerpf(world.glide_s, clampf((now - _live_rx) / 1000.0, 0.03, 0.15), 0.2)
	_live_rx = now
	last_rx = now
	world.apply_net(data)
	_after_sync()

func _after_sync() -> void:
	if world.floor_num != _last_floor:
		_last_floor = world.floor_num
		submit_rank()
	state_updated.emit()

func _on_peer_connected(id: int) -> void:
	if not is_host: return
	_long_timeout(id)
	var pid := str(id)
	var ep := multiplayer.multiplayer_peer as ENetMultiplayerPeer
	var pp := ep.get_peer(id) if ep else null
	_addr[pid] = pp.get_remote_address() if pp else ""
	_last_in[pid] = Time.get_ticks_msec()
	sync_full.rpc_id(id, _for_guest(world.to_dict(), id)) # the hero comes when the guest picks one (req_pick)

# A guest that drops leaves its hero in the roster: joining again offers it back, and the save keeps it
func _on_peer_disconnected(id: int) -> void:
	if not is_host: return
	var pid := str(id)
	_store(pid)
	_last_in.erase(pid); _addr.erase(pid); _greeted.erase(id); _who.erase(pid)
	if mp_slot > 0: save_mp()

func _store(pid: String) -> void:
	if _seat.has(pid) and world.players.has(pid):
		roster[_seat[pid]["hid"]] = _entry(pid) # "et" stays as applied: the next pick adds only what the tree gained
	_seat.erase(pid)
	world.remove_player(pid)
	while roster.size() > ROSTER_MAX: # the weakest forgotten hero goes first
		var low := ""
		for h in roster.keys():
			if low == "" or int(roster[h]["p"].get("lv", 1)) < int(roster[low]["p"].get("lv", 1)): low = h
		roster.erase(low)

func _on_connected() -> void:
	my_pid = str(multiplayer.get_unique_id())
	reconnecting = false; _synced = false
	last_rx = Time.get_ticks_msec()
	offers_in = false
	req_hello.rpc_id(1, my_ranks, my_name, my_id)

func _kick(id: int) -> void:
	# SceneMultiplayer's own disconnect: it also forgets the peer, so RPCs stop going to it
	if multiplayer.multiplayer_peer != null and id in multiplayer.get_peers(): (multiplayer as SceneMultiplayer).disconnect_peer(id)

# A saved hero belongs to the PC that made it, or to anyone with the same name (a friend on another PC)
func _mine(owner: String, name: String, who: Dictionary) -> bool:
	return owner == str(who["owner"]) or (str(who["name"]) != "" and name.to_lower() == str(who["name"]).to_lower())

# A hero still in play whose link went silent: its player came back before the host noticed it was gone
func _hung(pid: String, who: Dictionary) -> String:
	for oid in _seat.keys():
		if oid == pid or not world.players.has(oid): continue
		if _mine(str(_seat[oid]["owner"]), str(world.players[oid]["name"]), who) and Time.get_ticks_msec() - int(_last_in.get(oid, 0)) > 2500:
			return oid
	return ""

func _offers_for(pid: String) -> Array:
	var who: Dictionary = _who[pid]
	var out: Array = []
	for h in roster.keys():
		var e: Dictionary = roster[h]
		if _mine(str(e["owner"]), str(e["name"]), who): out.append(_card(h, e["p"]))
	var oid := _hung(pid, who)
	if oid != "": out.append(_card(_seat[oid]["hid"], world.players[oid]))
	out.sort_custom(func(a, b): return int(a["lv"]) > int(b["lv"]))
	return out.slice(0, 6)

func _card(hid: String, p: Dictionary) -> Dictionary:
	return {"hid": hid, "name": str(p.get("name", "?")), "cls": str(p.get("cls", "Warrior")), "lv": int(p.get("lv", 1)), "fl": int(p.get("best_fl", 1)), "gold": int(p.get("gold", 0))}

# The guest says who it is: its Eternal Talents, its hero name and this PC's player id
@rpc("any_peer", "reliable")
func req_hello(ranks: Dictionary = {}, pname: String = "", owner: String = "") -> void:
	if not is_host: return
	var id := multiplayer.get_remote_sender_id()
	var pid := str(id)
	_greeted[id] = true
	_who[pid] = {"owner": owner.substr(0, 32) if owner != "" else "ip:" + str(_addr.get(pid, "")), "name": clean_name(pname, ""), "ranks": ranks}
	offer_heroes.rpc_id(id, _offers_for(pid))

@rpc("authority", "reliable")
func offer_heroes(list: Array) -> void:
	offers = list; offers_in = true
	if my_hid != "": # back after a dropped link: the same hero, no questions
		for o in list:
			if str(o.get("hid", "")) == my_hid: pick(my_hid); return
	if join_class != "": pick_new(join_class); return
	if not my_char.is_empty():
		var snap: Dictionary = my_char.get("p", {}) if my_char.get("p") is Dictionary else {}
		req_char.rpc_id(1, str(my_char["cid"]), str(my_char["cls"]), str(my_char["name"]), _pack(snap))
	heroes_offered.emit()

## Guest: continue a saved hero (hid from offers)
func pick(hid: String) -> void:
	if not is_host and multiplayer.multiplayer_peer != null: req_pick.rpc_id(1, hid, "")

## Guest: a new hero of this class
func pick_new(cls: String) -> void:
	if not is_host and multiplayer.multiplayer_peer != null: req_pick.rpc_id(1, "", cls)

@rpc("authority", "reliable")
func you_are(hid: String) -> void:
	my_hid = hid

@rpc("any_peer", "reliable")
func req_pick(hid: String, cls: String) -> void:
	if not is_host: return
	var id := multiplayer.get_remote_sender_id()
	var pid := str(id)
	if world.players.has(pid) or not _who.has(pid): return # one hero per link, after the hello
	var who: Dictionary = _who[pid]
	if hid != "":
		var got := _claim(pid, hid, who)
		if not got.is_empty():
			_seat_hero(pid, got, who)
			_seat[pid] = {"hid": hid, "owner": str(who["owner"])}
			you_are.rpc_id(id, hid)
			return
		cls = str(cls if cls != "" else "Warrior") # that hero is gone: a new one rather than nothing
	if not World.CLASSES.has(cls): cls = "Warrior"
	var nhid := "%08x%04x" % [randi(), randi() & 0xffff]
	world.add_player(pid, clean_name(str(who["name"]), "P" + pid.substr(0, 3)), cls)
	world.set_eternal(world.players[pid], Eternal.bonuses_of(who["ranks"]), true) # clean() keeps only real nodes and ranks
	_seat[pid] = {"hid": nhid, "owner": str(who["owner"])}
	you_are.rpc_id(id, nhid)

# Takes a saved hero out of the roster, or from a hung link of the same player
func _claim(pid: String, hid: String, who: Dictionary) -> Dictionary:
	if roster.has(hid) and _mine(str(roster[hid]["owner"]), str(roster[hid]["name"]), who):
		var e: Dictionary = roster[hid]
		roster.erase(hid)
		return {"p": e["p"], "fl": int(e.get("fl", -1))}
	var oid := _hung(pid, who)
	if oid != "" and _seat[oid]["hid"] == hid:
		var p: Dictionary = world.players[oid]
		world.remove_player(oid); _seat.erase(oid); _last_in.erase(oid); _addr.erase(oid); _who.erase(oid); _greeted.erase(int(oid))
		_kick.call_deferred(int(oid))
		return {"p": p, "fl": world.floor_num}
	return {}

func _seat_hero(pid: String, got: Dictionary, who: Dictionary) -> void:
	var p: Dictionary = got["p"]
	world.add_player(pid, "?", str(p.get("cls", "Warrior"))) # only for a free spot next to the party
	var spot: Dictionary = world.players[pid]
	p["x"] = spot["x"]; p["y"] = spot["y"]
	p["ix"] = 0.0; p["iy"] = 0.0; p["atk_req"] = false; p["dash_req"] = false; p["skill_req"] = false
	p["invuln"] = 2.0
	if str(who["name"]) != "": p["name"] = str(who["name"])
	if int(got["fl"]) != world.floor_num and not bool(p.get("alive", true)): # a new floor raises the fallen, as for everyone
		p["alive"] = true; p["hp"] = maxi(1, int(p.get("max_hp", 10)) / 2)
	world.players[pid] = p
	world._migrate_loaded_state() # heroes from the save file come back with float numbers
	world.set_eternal(p, Eternal.bonuses_of(who["ranks"]), false) # the tree as it is now
	world.update_visibility()
	world.log_line = "%s is back" % p["name"]

# ---------- Characters (5.2.0): a hero that belongs to its player, not to a host ----------
const SNAP_SKIP := ["x", "y", "fx", "fy", "ix", "iy", "atk_req", "dash_req", "skill_req", "alive", "cid", "name", "cls", "doom_t", "chan_t"]

## A hero of class cls made from a saved character: what it earned stays, the rest is fresh
func hero_from(snap: Dictionary, cls: String, pname: String) -> Dictionary:
	world.add_player("__c", pname, cls)
	var p: Dictionary = world.players["__c"]
	world.players.erase("__c")
	for k in snap.keys():
		if str(k) in SNAP_SKIP or not p.has(k) and not str(k) in ["st", "gems", "tp", "ab", "aug", "boss_kills", "rg", "hpot", "hin", "aspb", "setb"]: continue
		if typeof(snap[k]) != typeof(p.get(k, snap[k])) and not (typeof(snap[k]) in [TYPE_INT, TYPE_FLOAT] and typeof(p.get(k)) in [TYPE_INT, TYPE_FLOAT]): continue
		p[k] = snap[k]
	World.Attrs.convert_old(world, p) # a character saved with the old talents (6.4.0)
	p["alive"] = true; p["hp"] = int(p["max_hp"]); p["invuln"] = 2.0
	return p

static func _better(a: Dictionary, b: Dictionary) -> bool: # a has played more than b
	return [int(a.get("lv", 1)), int(a.get("xp", 0))] > [int(b.get("lv", 1)), int(b.get("xp", 0))]

## The host plays its own character: a fresh game gets it, a saved game keeps whichever went further
func _host_char(fresh: bool) -> void:
	if my_char.is_empty() or not world.players.has(my_pid): return
	var snap: Dictionary = my_char.get("p", {}) if my_char.get("p") is Dictionary else {}
	var cur: Dictionary = world.players[my_pid]
	var same := str(cur.get("cid", "")) == str(my_char["cid"])
	if not snap.is_empty() and (fresh or not same or _better(snap, cur)):
		var p := hero_from(snap, str(my_char["cls"]), clean_name(str(my_char["name"]), "Host"))
		p["x"] = cur["x"]; p["y"] = cur["y"]
		world.players[my_pid] = p
		world._migrate_loaded_state()
		world.set_eternal(p, Eternal.bonuses_of(my_ranks), fresh)
	elif not same and snap.is_empty(): # a new character in an old save: a new hero of its class
		world.players.erase(my_pid)
		world.add_player(my_pid, clean_name(str(my_char["name"]), "Host"), str(my_char["cls"]))
		world.set_eternal(world.players[my_pid], Eternal.bonuses_of(my_ranks), true)
	world.players[my_pid]["cid"] = str(my_char["cid"])
	world.players[my_pid]["name"] = clean_name(str(my_char["name"]), "Host")
	world.update_visibility()

## Guest: this is my character. The host takes the copy that went further: its own saved one or ours.
@rpc("any_peer", "reliable")
func req_char(cid: String, cls: String, pname: String, snap_raw: PackedByteArray) -> void:
	if not is_host: return
	var id := multiplayer.get_remote_sender_id()
	var pid := str(id)
	if world.players.has(pid) or not _who.has(pid) or cid.length() > 32 or cid == "": return
	if not World.CLASSES.has(cls): cls = "Warrior"
	var who: Dictionary = _who[pid]
	who["name"] = clean_name(pname, "P" + pid.substr(0, 3))
	var snap = _unpack(snap_raw) if snap_raw.size() < 400000 else {}
	if not snap is Dictionary or str(snap.get("cls", cls)) != cls: snap = {}
	var got := _claim(pid, cid, who)
	if not got.is_empty() and str(got["p"].get("cls", "")) == cls and (snap.is_empty() or not _better(snap, got["p"])):
		_seat_hero(pid, got, who)
	elif not snap.is_empty():
		_seat_hero(pid, {"p": hero_from(snap, cls, who["name"]), "fl": world.floor_num}, who)
	else:
		world.add_player(pid, who["name"], cls)
		world.set_eternal(world.players[pid], Eternal.bonuses_of(who["ranks"]), true)
	world.players[pid]["cid"] = cid
	_seat[pid] = {"hid": cid, "owner": str(who["owner"])}
	you_are.rpc_id(id, cid)
