extends SceneTree
# 5.24.0 DPS overhaul screens (run through tests/iso.sh): the Abilities screen with an Empower to pick,
# Meteor's burning crater, Flame Wave, the Smoke Bomb cloud and the big Summoner demon.
const Spells := preload("res://spells.gd")
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	main.queue_redraw(); await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg74_%s.png" % n)

## An open spot of the floor with room around it
func _open_spot(w) -> Vector2:
	for y in range(3, w.h - 3):
		for x in range(3, w.w - 8):
			var ok := true
			for dy in range(-2, 3):
				for dx in range(-2, 7):
					if not w._can_stand(x + dx + 0.5, y + dy + 0.5): ok = false; break
				if not ok: break
			if ok: return Vector2(x + 0.5, y + 0.5)
	return Vector2(w.players[main.net.my_pid]["x"], w.players[main.net.my_pid]["y"])

func _hero(cls: String) -> Dictionary:
	main.net.start_solo(7474, cls, 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.floor_num = 12; w.gen_floor()
	var p: Dictionary = w.players[main.net.my_pid]
	p["lv"] = 30; p["atk"] = 40; p["max_mp"] = 999.0; p["mp"] = 999.0; p["max_hp"] = 99999; p["hp"] = 99999
	var at := _open_spot(w)
	p["x"] = at.x; p["y"] = at.y; p["fx"] = 1.0; p["fy"] = 0.0
	w.enemies.clear()
	return p

func _foes(w, at: Vector2, n: int) -> void:
	for k in n:
		w._spawn_minion("O", at.x + 3.0 + (k % 3) * 0.9, at.y - 1.0 + int(k / 3) * 1.0)
		var e: Dictionary = w.enemies[-1]; e["x"] = at.x + 3.0 + (k % 3) * 0.9; e["y"] = at.y - 1.0 + int(k / 3) * 1.0
		e["hp"] = 999999; e["max_hp"] = 999999; e["atk"] = 0; e["spd"] = 0.0; e["ai"] = "tank"

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	# 1. Abilities screen: Meteor at rank 4 with a pick waiting, Chain Lightning with two Empowers
	var p := _hero("Mage")
	var w = main.world
	p["ab"] = [2, 0, 6, 3, 0, 0, 3]; p["aug"] = [[], [], ["quick", "fierce"], [], [], [], []]
	main.open_skills(); main.skills.tab = 1
	await _wait(0.5)
	var r := Rect2(main.get_viewport_rect().size * 0.5 - Vector2(360, 260), Vector2(720, 520))
	root.get_viewport().warp_mouse(r.position + Vector2(18 + 58 + 79 + 30, 50 + 3 * 56 + 38))
	await _wait(0.3); await _shot("1_empower")
	main.talent_open = false
	# 2. the action bar shows the violet star of the waiting Empower; Meteor crater + Flame Wave on a pack
	var at := Vector2(p["x"], p["y"])
	_foes(w, at, 6)
	p["aim_d"] = 4.0
	Spells._effect(w, main.net.my_pid, 3)
	p["fy"] = 0.6; p["fx"] = 0.8; p["aim_d"] = 4.5
	Spells._effect(w, main.net.my_pid, 1)
	p["fx"] = 1.0; p["fy"] = 0.0
	for k in 20: w.tick(0.05); p["x"] = at.x; p["y"] = at.y
	await _wait(0.4); await _shot("2_fire")
	# 3. Rogue Smoke Bomb cloud
	p = _hero("Rogue"); w = main.world; at = Vector2(p["x"], p["y"])
	_foes(w, at - Vector2(2.6, 0), 3)
	Spells._effect(w, main.net.my_pid, 1)
	for k in 12: w.tick(0.05); p["x"] = at.x; p["y"] = at.y
	await _wait(0.4); await _shot("3_cloud")
	# 4. Summoner: Bone Shield ring and the big demon roaring at a pack
	p = _hero("Summoner"); w = main.world; at = Vector2(p["x"], p["y"])
	p["max_hp"] = 400; p["hp"] = 400
	Spells._effect(w, main.net.my_pid, 4)
	Spells._effect(w, main.net.my_pid, 1)
	_foes(w, at, 5)
	for e in w.enemies: e["atk"] = 3; e["spd"] = 1.5; e["ai"] = "chase"
	for k in 30: w.tick(0.05); p["x"] = at.x; p["y"] = at.y; p["hp"] = 400
	var dm: Array = w.totems.filter(func(t): return str(t.get("mk", "")) == "demon")
	print("SHOT74 demon hp ", dm[0]["hp"] if not dm.is_empty() else -1, "/", dm[0]["mhp"] if not dm.is_empty() else -1, " roared ", w.enemies.filter(func(e): return float(e.get("dtn_t", 0.0)) > 0.0).size(), " of ", w.enemies.size())
	await _wait(0.4); await _shot("4_demon")
	quit()
