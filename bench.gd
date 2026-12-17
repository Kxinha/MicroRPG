extends RefCounted
## Built-in benchmark (preloaded by main.gd, no class_name). The same on every PC:
##   Windows: MicroRPG.exe -- --bench          Linux: ./MicroRPG.x86_64 -- --bench
## Four fixed scenes (same seed everywhere), each measured for MEASURE seconds after WARM
## seconds of warm up. The heroes never die and a small bot walks them into the fight.
## Nothing is saved: no save slot, ranking, catalog, achievements, embers or "Return".
## The frames are not capped while it runs, so the numbers show what the PC can do.
## The table is shown on screen, printed and written to user://bench.txt.
## "-- --bench --bench-quit" closes the game at the end (automatic test runs).
## "--bench-quick" measures 1 s per scene instead (the test suite, the numbers mean little).

const WARM := 3.0
const MEASURE := 12.0
const SCENES := [
	["early", "Floor 7, a small fight"],
	["crowd", "Floor 45, 4 heroes and 120 monsters"],
	["horde", "Floor 33 with the Horde curse"],
	["void", "The Void, floor 89, a lord and his court"],
]
const OUT := "user://bench.txt"

var m: Node2D               # main.gd
var idx := -1               # scene running, -1 before the first
var t := 0.0                # seconds in this scene
var frames := PackedFloat32Array()
var _last_us := 0
var _tick_us0 := 0
var _tick_n0 := 0
var rows: Array = []        # [name, avg fps, 1% low fps, worst ms, tick ms, monsters, draw calls]
var prof_lines: Array = []  # MICRORPG_PROF=1: drawing time per part, one line per scene
var done := false
var quit_at_end := false
var system := ""
var _bot_t := 0.0
var warm := WARM
var measure := MEASURE

func _init(main: Node2D) -> void:
	m = main
	quit_at_end = "--bench-quit" in OS.get_cmdline_user_args()
	if "--bench-quick" in OS.get_cmdline_user_args():
		warm = 0.3; measure = 1.0

static func wanted() -> bool:
	return "--bench" in OS.get_cmdline_user_args()

func start() -> void:
	system = system_line()
	OS.low_processor_usage_mode = false # a frame every time the PC can make one
	Engine.max_fps = 0
	if DisplayServer.get_name() != "headless": DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	m.net.no_save = true
	_next()

static func system_line() -> String:
	var gpu: String = m_gpu()
	return "%s %s | %s, %d threads | %s | %s | window %s" % [OS.get_name(), OS.get_version(), OS.get_processor_name().strip_edges(), OS.get_processor_count(),
		gpu if gpu != "" else "no GPU (headless)", RenderingServer.get_video_adapter_api_version(),
		str(DisplayServer.window_get_size()) if DisplayServer.get_name() != "headless" else "-"]

static func m_gpu() -> String:
	if DisplayServer.get_name() == "headless": return ""
	return (RenderingServer.get_video_adapter_vendor() + " " + RenderingServer.get_video_adapter_name()).strip_edges()

func _next() -> void:
	idx += 1
	t = 0.0
	frames.clear()
	if idx >= SCENES.size():
		_finish()
		return
	_setup(str(SCENES[idx][0]))
	_last_us = Time.get_ticks_usec()

func _setup(key: String) -> void:
	var net: Node = m.net
	net.start_solo(4242, "Mage" if key == "void" else "Warrior", 1)
	var w: World = m.world
	m.screen = "PLAY"; m.pause_open = false; m.inv_open = false; m.map_open = false; m.talent_open = false
	match key:
		"early":
			w.floor_num = 7; w.gen_floor()
		"crowd":
			w.floor_num = 45; w.gen_floor()
			var cls := ["Mage", "Cleric", "Ranger"]
			for i in 3: w.add_player("b%d" % i, "Bot %d" % (i + 1), cls[i])
			var p: Dictionary = w.players["1"]
			var kind := str(w.enemies[0]["k"]) if not w.enemies.is_empty() else "G"
			var placed := 0
			for i in 600:
				if placed >= 120: break
				var a := i * 2.399963 # golden angle: an even ring of rings
				var r := 3.0 + (i % 9) * 1.1
				var x: float = p["x"] + cos(a) * r; var y: float = p["y"] + sin(a) * r
				if w._can_stand(x, y): w._spawn_minion(kind, x, y); placed += 1
		"horde":
			w.curses = {"horde": 1}; w.floor_num = 33; w.gen_floor()
		"void":
			w.dbg_void(89); w.dbg_to_boss("1")
	for pid in w.players: w.dbg_god[pid] = true
	w.refresh_visibility()
	_tick_us0 = net.tick_us; _tick_n0 = net.tick_n

## main._process calls this every rendered frame
func frame() -> void:
	if done or idx < 0: return
	var now := Time.get_ticks_usec()
	var ms := (now - _last_us) / 1000.0
	_last_us = now
	var was := t
	t += ms / 1000.0
	if was < warm and t >= warm:
		_tick_us0 = m.net.tick_us; _tick_n0 = m.net.tick_n
		m._prof.clear()
	elif t > warm: frames.append(ms)
	if t >= warm + measure: _end_scene()

## main._physics_process calls this instead of reading the keyboard: every hero fights the nearest monster
func drive(dt: float) -> void:
	if done or idx < 0: return
	var w: World = m.world
	_bot_t += dt
	for pid in w.players:
		var p: Dictionary = w.players[pid]
		p["hp"] = p["max_hp"]
		var best := 999999.0; var at := Vector2.ZERO
		var me := Vector2(p["x"], p["y"])
		for e in w.enemies:
			var d := me.distance_squared_to(Vector2(e["x"], e["y"]))
			if d < best: best = d; at = Vector2(e["x"], e["y"])
		var v := at - me
		var walk := v.normalized() if best < 400.0 and v.length() > 1.1 else Vector2.ZERO
		var skill := fmod(_bot_t + pid.hash() % 7, 4.0) < dt * 1.5
		w.set_input(pid, walk.x, walk.y, best < 400.0, false, false, skill, v if best < 400.0 else Vector2.ZERO)

func _end_scene() -> void:
	var w: World = m.world
	var s := frames.duplicate()
	s.sort()
	var tot := 0.0
	for x in s: tot += x
	var n := maxi(1, s.size())
	var avg_ms := tot / n
	var low_ms: float = s[mini(s.size() - 1, int(s.size() * 0.99))] if s.size() > 0 else 0.0
	var worst: float = s[s.size() - 1] if s.size() > 0 else 0.0
	var ticks: int = m.net.tick_n - _tick_n0
	var tick_ms: float = (m.net.tick_us - _tick_us0) / 1000.0 / maxi(1, ticks)
	rows.append([str(SCENES[idx][1]), 1000.0 / maxf(0.001, avg_ms), 1000.0 / maxf(0.001, low_ms), worst, tick_ms, w.enemies.size(),
		int(Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME))])
	if m._prof_on: # MICRORPG_PROF=1: where the drawing script spends its time, ms per frame
		var nd: int = maxi(1, int(m._prof.get("main_n", 1)))
		var parts := []
		for k in m._prof:
			if not str(k).ends_with("_n"): parts.append([k, float(m._prof[k]) / 1000.0 / nd])
		parts.sort_custom(func(a, b): return a[1] > b[1])
		var drawn := 0.0
		for q in parts: drawn += q[1]
		var line := "    draw %.2f ms:" % drawn
		for q in parts.slice(0, 7): line += " %s %.2f" % q
		prof_lines.append(line)
	m.net.stop_session()
	_next()

func _finish() -> void:
	done = true
	m.screen = "MENU"
	var txt := report()
	print(txt)
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	if f: f.store_string(txt + "\n"); f.close()
	if quit_at_end: m.get_tree().quit()

func report() -> String:
	var lines := ["MicroRPG %s benchmark (graphics %s)" % [m._version_text(), m._gfx_name()], system,
		"%-42s %8s %8s %9s %8s %6s %6s" % ["scene", "avg fps", "1% low", "worst ms", "tick ms", "foes", "draws"]]
	for i in rows.size():
		lines.append("%-42s %8.1f %8.1f %9.1f %8.2f %6d %6d" % rows[i])
		if i < prof_lines.size(): lines.append(prof_lines[i])
	return "\n".join(lines)

## A small card over the game while it runs, the full table at the end
func draw() -> void:
	var vs: Vector2 = m.get_viewport_rect().size
	if not done:
		var name := str(SCENES[clampi(idx, 0, SCENES.size() - 1)][1])
		var left := maxf(0.0, warm + measure - t)
		m._box(Rect2(Vector2(vs.x * 0.5 - 220, 56), Vector2(440, 46)), Color(0.04, 0.03, 0.05, 0.85), m.UI_GOLD, 6, 2)
		m._t(Vector2(vs.x * 0.5 - 220, 76), "BENCHMARK %d/%d  %s" % [idx + 1, SCENES.size(), name], 13, m.UI_GOLD, 440, 1)
		m._t(Vector2(vs.x * 0.5 - 220, 94), "%s %.0f s   |   %.0f fps now" % ["warming up" if t < warm else "measuring", left, Engine.get_frames_per_second()], 12, m.UI_TEXT, 440, 1)
		return
	var r := Rect2(vs * 0.5 - Vector2(380, 150), Vector2(760, 300))
	m._panel(r, "BENCHMARK", m.UI_GOLD, 0.7)
	var y := r.position.y + 62
	m._t(Vector2(r.position.x + 20, y), system, 11, m.UI_DIM, 720); y += 26
	m._t(Vector2(r.position.x + 20, y), "Scene", 12, m.UI_GOLD)
	var cols := [["avg fps", 430], ["1% low", 520], ["tick ms", 610], ["foes", 690]]
	for c in cols: m._t(Vector2(r.position.x + c[1], y), c[0], 12, m.UI_GOLD, 70, 2)
	for row in rows:
		y += 28
		m._t(Vector2(r.position.x + 20, y), row[0], 13, m.UI_TEXT, 400)
		var good: Color = m.UI_GREEN if float(row[2]) >= 55.0 else (m.UI_GOLD if float(row[2]) >= 28.0 else m.UI_RED)
		m._t(Vector2(r.position.x + 430, y), "%.0f" % row[1], 13, good, 70, 2)
		m._t(Vector2(r.position.x + 520, y), "%.0f" % row[2], 13, good, 70, 2)
		m._t(Vector2(r.position.x + 610, y), "%.2f" % row[4], 13, m.UI_TEXT, 70, 2)
		m._t(Vector2(r.position.x + 690, y), str(row[5]), 13, m.UI_TEXT, 70, 2)
	m._t(Vector2(r.position.x, r.end.y - 18), "Saved in %s   |   ESC to the menu" % ProjectSettings.globalize_path(OUT), 11, m.UI_DIM, 760, 1)
