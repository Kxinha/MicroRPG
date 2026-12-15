extends SceneTree
# 5.15: cost of a Horde floor (ten times the monsters, capped) against the same floor without curses.
# Run through tests/iso.sh (software GPU = worst case). Prints world tick and frame times.
var main: Node2D
var f := 0
var phase := 0
var t0 := 0
var ticks: Array = []
var res := {}
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)

func _setup(cur: Dictionary) -> void:
	var w: World = main.world
	w.curses = cur
	w.floor_num = 95; w.gen_floor(); w.explored.fill(1)
	w.dbg_god = {"1": true}
	print("  %s: %d monsters" % ["horde" if cur.has("horde") else "plain", w.enemies.size()])
	ticks.clear()

func _process(_d: float) -> bool:
	f += 1
	if f == 5:
		main.net.start_solo(4242, "Warrior", 3); main.screen = "PLAY"
		main.gfx_mode = 2; main._apply_gfx(); Engine.max_fps = 0; root.size = Vector2i(1280, 720)
		main.net.paused = true
		_setup({})
	if f > 5:
		var w: World = main.world
		var p: Dictionary = w.players["1"]
		p["hp"] = p["max_hp"]
		if f % 40 == 0 and not w.enemies.is_empty(): # walk into a crowd
			var e: Dictionary = w.enemies[(f * 7919) % w.enemies.size()]
			p["x"] = e["x"] + 1.0; p["y"] = e["y"]
			w.refresh_visibility()
		var t := Time.get_ticks_usec()
		w.tick(0.016)
		ticks.append(Time.get_ticks_usec() - t)
		main.queue_redraw()
	if f % 50 == 0: print("  frame %d at %d ms" % [f, Time.get_ticks_msec()])
	if f == 60 or f == 460: t0 = Time.get_ticks_usec(); ticks.clear()
	if f == 360 or f == 760:
		var name := "plain" if f == 360 else "horde"
		var tot := 0
		for x in ticks: tot += x
		ticks.sort()
		res[name] = [(Time.get_ticks_usec() - t0) / 300000.0, tot / 1000.0 / ticks.size(), ticks[int(ticks.size() * 0.95)] / 1000.0, main.world.enemies.size()]
		print("%s: frame %.2f ms, tick avg %.2f ms, tick p95 %.2f ms, %d monsters alive" % ([name] + res[name]))
		if f == 360:
			_setup({"horde": 1, "chosen": 1, "fury": 1})
		else:
			root.get_texture().get_image().save_png("/tmp/mrpg67_horde.png")
			quit()
	return false
