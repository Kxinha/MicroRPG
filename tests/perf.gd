extends SceneTree
# Frame cost on a crowded deep floor. Run under xvfb (software GPU = worst case).
var main: Node2D
var f := 0
var t0 := 0
var cpu := 0.0
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
func _process(_d: float) -> bool:
	f += 1
	if f == 5:
		main.net.start_solo(4242, "Warrior", 3); main.screen = "PLAY"
		main.gfx_mode = 2; main._apply_gfx(); Engine.max_fps = 0; root.size = Vector2i(1600,1120)
		var w: World = main.world
		w.floor_num = 151; w.gen_floor(); w.explored.fill(1)
		for i in 5: w.add_player("x%d" % i, "Ally%d" % i, main.CLASS_LIST[i])
		for i in 25: w._spawn_minion("G", w.players["1"]["x"], w.players["1"]["y"])
	if f > 5:
		for p in main.world.players.values(): p["hp"] = p["max_hp"]; p["invuln"] = 1.0
		main.queue_redraw()
	if f == 60: t0 = Time.get_ticks_usec()
	if f == 360:
		root.get_texture().get_image().save_png("/tmp/m_high.png")
		print("FRAME ms %.2f  process %.2f  physics %.2f  drawcalls %d  prims %d" % [(Time.get_ticks_usec() - t0) / 300000.0, Performance.get_monitor(Performance.TIME_PROCESS) * 1000, Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS) * 1000, Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME), Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)])
		var t := Time.get_ticks_usec()
		for i in 1: main.world.tick(0.016)
		print("tick us ", Time.get_ticks_usec() - t)
		quit()
	return false
