extends SceneTree
# Pictures of the 5.22.0 full bag rules (run through tests/iso.sh): the green arrow over better loot
# under the mouse, BAG FULL over the hero, the two switches in the inventory and their help.
var main: Node2D
const Loot := preload("res://loot.gd")
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_bag_%s.png" % n)
	print("SHOT ", n, " mouse ", main.get_local_mouse_position())

func _ring(w, v: int, nm: String, r := "Rare") -> Dictionary:
	var it: Dictionary = w.make_item("ring", 2, "Warrior")
	it["v"] = v; it["mods"] = {}; it.erase("set"); it.erase("so"); it["name"] = nm; it["r"] = r
	return it

func _screen(wpos: Vector2) -> Vector2:
	return (main._cam_offset() + wpos * main.TILE) * main.zoom

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.net.start_solo(778, "Warrior", 2, "ENDLESS"); main._enter_play("test")
	var w = main.world
	w.floor_num = 4; w.gen_floor()
	w.enemies.clear(); w.dbg_god["1"] = true
	var p: Dictionary = w.players["1"]
	p["inv"] = []
	for k in World.bag_cap(p): p["inv"].append(_ring(w, 20 + k * 9, "Ring of %d" % (k + 1), ["Common", "Uncommon", "Rare", "Epic"][k % 4]))
	p["inv"][3]["lk"] = true
	p["gear"]["ring"] = _ring(w, 1000, "Worn Ring", "Legendary")
	p["swp"] = true
	var spot := Vector2(p["x"], p["y"])
	var tgt := spot + Vector2(2, 0)
	for dx in [2, -2, 0]:
		for dy in [0, 1, -1, 2, -2]:
			if w._can_stand(spot.x + dx, spot.y + dy) and (dx != 0 or dy != 0): tgt = spot + Vector2(dx, dy); break
		if tgt != spot + Vector2(2, 0) or w._can_stand(tgt.x, tgt.y): break
	Loot.gear(w, "1", tgt, _ring(w, 140, "Mythic Band", "Mythic"), 5)
	w.items[-1]["x"] = tgt.x; w.items[-1]["y"] = tgt.y; w.items[-1]["t0"] = -9.0
	await _wait(1.5)
	root.get_viewport().warp_mouse(_screen(tgt + Vector2(0, -0.05)))
	await _wait(0.4); await _shot("1_arrow")
	p["swp"] = false
	Loot.gear(w, "1", spot, _ring(w, 5, "Plain Band", "Common"), 0)
	w.items[-1]["x"] = p["x"]; w.items[-1]["y"] = p["y"]
	await _wait(0.35); await _shot("2_full")
	p["swp"] = true
	main.inv_open = true
	var vs: Vector2 = main.get_viewport_rect().size
	var r0: Vector2 = (vs - Vector2(784, 546)) * 0.5
	root.get_viewport().warp_mouse(r0 + Vector2(256 + 7 + 137 + 60, 50 + 264 + 12))
	await _wait(0.4); await _shot("3_inv_swap")
	root.get_viewport().warp_mouse(r0 + Vector2(256 + 7 + 60, 50 + 264 + 12))
	await _wait(0.3); await _shot("4_inv_sell")
	quit()
