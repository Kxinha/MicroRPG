extends SceneTree
## Multiplayer saves over real ENet on localhost: the host keeps every friend's hero in its save,
## a friend who joins again continues it or makes a new one, a dropped link takes its hero back.
## Ports 27791 and 27792, files in user://nettest_save_mp_1.json (deleted at the end). Run:
##   XDG_DATA_HOME=/tmp/mrpg-data godot --headless --path . --script res://tests/test_net_save.gd

const DIR := "user://nettest_"
var fails := 0
var _n := 0

func _ok(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _make(nm: String, pname: String, id: String) -> Net:
	_n += 1
	var holder := Node.new()
	holder.name = "%s%d" % [nm, _n]
	root.add_child(holder)
	set_multiplayer(SceneMultiplayer.new(), holder.get_path()) # every side is its own game
	var n := Net.new()
	n.name = "Net"
	holder.add_child(n)
	n.setup(World.new())
	n.save_dir = DIR
	n.my_name = pname; n.my_id = id
	return n

func _until(cond: Callable, secs := 8.0) -> bool:
	var t0 := Time.get_ticks_msec()
	while not cond.call():
		if Time.get_ticks_msec() - t0 > secs * 1000.0: return false
		await process_frame
	return true

func _wait(secs: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < secs * 1000.0: await process_frame

# A guest joins with no class and answers the host's list itself
func _join(g: Net, port: int) -> bool:
	_ok(g.join("127.0.0.1", port, "") == OK, "%s connects to %d" % [g.my_name, port])
	return await _until(func(): return g.offers_in)

func _seated(h: Net, g: Net) -> bool:
	return await _until(func(): return h.world.players.has(g.my_pid) and g.my_hid != "" and g.world.players.has(g.my_pid))

func _init() -> void:
	print("=== MicroRPG multiplayer save test ===")
	_run.call_deferred()

func _run() -> void:
	SaveMgr.delete_mp(1, DIR)
	# 1. A new hosted game in slot 1, Ana joins and makes a Mage
	var h1 := _make("H", "Gabi", "id-host")
	_ok(h1.host(27791, 7, "Warrior", "ENDLESS", 1) == OK, "host listens on 27791 with slot 1")
	_ok(FileAccess.file_exists(SaveMgr.mp_path(1, DIR)), "a new hosted game is saved at once")
	var ana := _make("A", "Ana", "id-ana")
	var offered := [0]
	ana.heroes_offered.connect(func(): offered[0] += 1)
	_ok(await _join(ana, 27791), "Ana hears from the host")
	_ok(ana.offers.is_empty() and offered[0] == 1, "a first visit has no saved heroes (%d offers)" % ana.offers.size())
	_ok(not h1.world.players.has(ana.my_pid), "no hero before the guest picks one")
	ana.pick_new("Mage")
	_ok(await _seated(h1, ana), "Ana's new hero is in the game")
	var hp: Dictionary = h1.world.players[ana.my_pid]
	_ok(hp["cls"] == "Mage" and hp["name"] == "Ana" and int(hp["lv"]) == 1, "a Mage named Ana, LV 1")
	hp["lv"] = 9; hp["gold"] = 500; hp["best_fl"] = 12
	var hid := ana.my_hid
	ana.stop_session()
	_ok(await _until(func(): return h1.world.players.size() == 1), "the host sees Ana leave")
	_ok(h1.roster.has(hid) and int(h1.roster[hid]["p"]["lv"]) == 9, "her hero waits in the roster")
	var meta := SaveMgr.get_mp_meta(1, DIR)
	_ok(meta.get("friends", []).size() == 1 and meta["friends"][0][0] == "Ana" and int(meta["friends"][0][2]) == 9, "the save lists Ana LV 9 (%s)" % str(meta.get("friends")))
	h1.world.players["1"]["gold"] = 77
	h1.stop_session()
	_ok(int(SaveMgr.get_mp_meta(1, DIR).get("gold", 0)) == 77, "leaving saves the host's hero too")
	var data := SaveMgr.read_mp(1, DIR)
	_ok(data["world"]["p"].size() == 1 and data["world"]["p"].has("1"), "the world in the file has only the host")
	await _wait(0.3)

	# 2. The host opens the save again: Ana continues, Bia is new
	var h2 := _make("H", "Gabi", "id-host")
	_ok(h2.host_saved(1, 27792) == OK, "the saved game opens on 27792")
	_ok(h2.world.players.size() == 1 and int(h2.world.players["1"]["gold"]) == 77 and h2.mp_slot == 1, "the host's hero is back")
	_ok(h2.roster.size() == 1 and h2.roster.has(hid), "Ana's hero is in the roster again")
	var ana2 := _make("A", "Ana", "id-ana")
	_ok(await _join(ana2, 27792), "Ana joins the saved game")
	_ok(ana2.offers.size() == 1 and str(ana2.offers[0]["hid"]) == hid and int(ana2.offers[0]["lv"]) == 9 and str(ana2.offers[0]["cls"]) == "Mage" and int(ana2.offers[0]["fl"]) == 12, "she is offered her Mage LV 9 (%s)" % str(ana2.offers))
	ana2.pick(hid)
	_ok(await _seated(h2, ana2), "she continues it")
	var p2: Dictionary = h2.world.players[ana2.my_pid]
	_ok(int(p2["lv"]) == 9 and int(p2["gold"]) == 500 and ana2.my_hid == hid and h2.roster.is_empty(), "LV 9, 500 gold, out of the roster")
	_ok(await _until(func(): return int(ana2.world.players[ana2.my_pid].get("lv", 0)) == 9), "her own screen shows LV 9")
	var bia := _make("B", "Bia", "id-bia")
	_ok(await _join(bia, 27792), "Bia joins")
	_ok(bia.offers.is_empty(), "Bia gets no one else's hero")
	bia.pick_new("Cleric")
	_ok(await _seated(h2, bia), "Bia's Cleric is in")

	# 3. The same name on another PC finds the hero; a new hero keeps the old one saved
	ana2.stop_session()
	_ok(await _until(func(): return h2.roster.has(hid)), "Ana leaves, her Mage goes back to the roster")
	var ana_pc2 := _make("A", "ana", "id-other-pc")
	_ok(await _join(ana_pc2, 27792), "Ana joins from another PC")
	_ok(ana_pc2.offers.size() == 1 and str(ana_pc2.offers[0]["hid"]) == hid, "her name finds the Mage")
	ana_pc2.pick_new("Rogue")
	_ok(await _seated(h2, ana_pc2), "she makes a new Rogue instead")
	_ok(h2.world.players[ana_pc2.my_pid]["cls"] == "Rogue" and int(h2.world.players[ana_pc2.my_pid]["lv"]) == 1 and h2.roster.has(hid), "the Rogue is LV 1 and the Mage stays saved")

	# 4. A dropped link: the guest knows its hero (my_hid) and takes it without asking
	ana_pc2.stop_session()
	_ok(await _until(func(): return h2.roster.size() == 2), "the Rogue is saved too")
	var back := _make("A", "Ana", "id-ana")
	var asked := [0]
	back.heroes_offered.connect(func(): asked[0] += 1)
	back.join("127.0.0.1", 27792, "")
	back.my_hid = hid # what a reconnect keeps
	_ok(await _seated(h2, back), "a reconnect picks its hero by itself")
	_ok(asked[0] == 0 and int(h2.world.players[back.my_pid]["lv"]) == 9 and back.my_hid == hid, "no list, LV 9 again")

	# 5. The player comes back before the host noticed the old link died: the old hero moves over
	h2._last_in[back.my_pid] = Time.get_ticks_msec() - 5000 # the old link went silent
	var old_pid := back.my_pid
	back.set_physics_process(false) # it stays silent
	var again := _make("A", "Ana", "id-ana")
	_ok(await _join(again, 27792), "Ana joins again on a new link")
	var found := false
	for o in again.offers: found = found or str(o["hid"]) == hid
	_ok(found, "the hero still on the silent link is offered")
	again.pick(hid)
	_ok(await _seated(h2, again), "she takes it")
	_ok(not h2.world.players.has(old_pid) and int(h2.world.players[again.my_pid]["lv"]) == 9, "the silent link lost the hero, no copy")
	_ok(await _until(func(): return not (int(old_pid) in h2.multiplayer.get_peers())), "the silent link is closed")

	# 6. The save holds everyone; a broken file is not a crash
	SaveMgr.delete_mp(1, DIR)
	h2._autosave_t = Net.AUTOSAVE_S - 0.05
	_ok(await _until(func(): return FileAccess.file_exists(SaveMgr.mp_path(1, DIR)), 3.0), "the host saves by itself every 2 minutes")
	_ok(h2.save_mp(), "the host saves by hand")
	var d2 := SaveMgr.read_mp(1, DIR)
	var lv := {}
	for k in d2["roster"]: lv[str(d2["roster"][k]["p"]["cls"])] = int(d2["roster"][k]["p"]["lv"])
	_ok(lv.get("Mage", 0) == 9 and lv.has("Rogue") and lv.has("Cleric") and d2["roster"].size() == 3, "the file has the Mage LV 9, the Rogue and the Cleric (%s)" % str(lv))
	h2.stop_session(); bia.stop_session(); again.stop_session(); back.stop_session()
	var f := FileAccess.open(SaveMgr.mp_path(2, DIR), FileAccess.WRITE)
	f.store_string("{\"world\": {}, \"roster\": {\"x\": 5, \"y\": {\"p\": 3}}}"); f.close()
	var bad := SaveMgr.read_mp(2, DIR)
	_ok(bad.get("roster", {"z": 1}).is_empty(), "broken heroes in a file are left out")
	SaveMgr.delete_mp(1, DIR); SaveMgr.delete_mp(2, DIR)
	_ok(not FileAccess.file_exists(SaveMgr.mp_path(1, DIR)), "the test files are gone")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails else 0)
