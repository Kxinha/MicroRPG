extends SceneTree
# 6.8.0 Any PC: the first window fits the screen, AUTO graphics start Low on a software GPU, the
# staff's spells leave the bar on narrow screens, the globes never make a broken polygon, the HUD's
# words are drawn together, HTTPS works on a fresh Windows (shipped roots, one retry), and the
# built-in benchmark runs and saves nothing.
const Main := preload("res://main.gd")
const Hud := preload("res://hud.gd")
const Https := preload("res://https.gd")
const Bench := preload("res://bench.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	test_window()
	test_soft_gpu()
	test_staff_row()
	test_globe()
	test_text_queue()
	test_https()
	test_bench()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)

func test_window() -> void:
	# a 1080p screen with a panel: 85% of the height wins, 10:7, centered
	var r: Rect2i = Main.fit_window(Rect2i(0, 0, 1920, 1040))
	_assert(r.size == Vector2i(1262, 884) and r.position == Vector2i(329, 78), "1080p: a 1262x884 window in the middle (%s)" % r)
	# a 1024x600 netbook: smaller than the old fixed 800x560, so the window fits at all
	r = Main.fit_window(Rect2i(0, 0, 1024, 570))
	_assert(r.size.y <= 570 and r.size.x <= 1024 and r.size.y < 560, "netbook 1024x600: the window fits (%s)" % r)
	_assert(absf(float(r.size.x) / r.size.y - 800.0 / 560.0) < 0.01, "the window keeps the 10:7 shape")
	# a second monitor to the right
	r = Main.fit_window(Rect2i(1920, 0, 2560, 1400))
	_assert(Rect2i(1920, 0, 2560, 1400).encloses(r), "a window on the second monitor stays inside it")
	_assert(Main.fit_window(Rect2i(0, 0, 100, 100)).size == Vector2i.ZERO, "a broken screen size leaves the window alone")
	var screens := [Rect2i(0, 0, 1920, 1040)]
	_assert(Main.window_fits(Vector2i(1000, 700), Vector2i(100, 100), screens), "a saved window on the screen comes back")
	_assert(not Main.window_fits(Vector2i(1000, 700), Vector2i(2500, 100), screens), "a window saved on a monitor that is gone does not")
	_assert(not Main.window_fits(Vector2i(2400, 1300), Vector2i(0, 0), screens), "a window bigger than every screen does not")
	_assert(not Main.window_fits(Vector2i(100, 80), Vector2i(0, 0), screens), "a tiny broken size does not")

func test_soft_gpu() -> void:
	for n in ["Mesa llvmpipe (LLVM 15.0.7, 256 bits)", "Microsoft Microsoft Basic Render Driver", "Google Inc. Google SwiftShader", "Mesa softpipe", "Mesa Software Rasterizer"]:
		_assert(Main.soft_gpu(n), "software GPU: %s" % n)
	for n in ["NVIDIA Corporation NVIDIA GeForce GT 710", "Intel Intel(R) HD Graphics 4000", "AMD Radeon RX 580 Series (radeonsi, polaris10)", "Intel Mesa Intel(R) UHD Graphics 620 (KBL GT2)"]:
		_assert(not Main.soft_gpu(n), "real GPU: %s" % n)

func test_staff_row() -> void:
	_assert(not Hud.staff_raised(0, 800.0), "no staff: nothing moves")
	_assert(Hud.staff_raised(3, 800.0), "4:3, 5:4 and the 10:7 window (800 wide): the staff's spells go over the potion")
	_assert(Hud.staff_raised(3, 896.0), "16:10 (896 wide): raised too")
	_assert(not Hud.staff_raised(3, 996.0), "16:9 (996 wide): one row")
	_assert(not Hud.staff_raised(3, 1306.0), "21:9: one row")
	# the bar, both globes and the side buttons fit whenever the spells stay on it
	for n in [1, 2, 3]:
		for wd in [800.0, 896.0, 996.0, 1306.0]:
			var total: float = Hud.STEP * 7.0 + 12.0 + 46.0 * 2.0 + (0.0 if Hud.staff_raised(n, wd) else 12.0 + n * 46.0)
			var x: float = roundf(wd * 0.5 - total * 0.5)
			var right_globe: float = x + total + 52.0 + 42.0
			if right_globe > wd - 46.0: _assert(false, "%d spells at %d wide: the mana globe reaches %.0f, under the side buttons" % [n, int(wd), right_globe]); return
	_assert(true, "the mana globe is clear of the side buttons at every width")

func test_globe() -> void:
	var bad := 0; var tried := 0
	for i in range(6, 985): # every fill from 0.6% to 98.4%, a few moments of the waves, both globes
		var ratio := i / 1000.0
		var top := 42.0 * (1.0 - 2.0 * ratio)
		if sqrt(maxf(0.0, 42.0 * 42.0 - top * top)) <= 1.0: continue
		for t in [0.0, 0.37, 1.1, 2.9]:
			for seed_n in [0.0, 2.0]:
				tried += 1
				if Geometry2D.triangulate_polygon(Hud.globe_pts(42.0, ratio, t, seed_n)).is_empty(): bad += 1
	_assert(tried > 7000 and bad == 0, "the life and mana globes always make a valid polygon (%d of %d broken)" % [bad, tried])

func test_text_queue() -> void:
	var m: Node2D = load("res://main.tscn").instantiate()
	m._txt_defer = true
	m._t(Vector2(1, 2), "plain", 12)
	m._to(Vector2(3, 4), "outlined", 14, Color.RED, 50.0, 1)
	_assert(m._txt_q.size() == 2, "while the HUD draws, words wait in the queue")
	_assert(m._txt_q[0][6] == false and m._txt_q[1][6] == true, "the queue knows which words have an outline")
	_assert(m._txt_q[1][1] == "outlined" and m._txt_q[1][2] == 14 and m._txt_q[1][5] == 1, "text, size and alignment are kept")
	m._txt_defer = false; m._txt_q.clear()
	m.free()

func test_https() -> void:
	_assert(load(Https.CA_FILE) is X509Certificate, "the shipped root list loads")
	var pem := FileAccess.get_file_as_string(Https.CA_FILE)
	_assert(pem.count("-----BEGIN CERTIFICATE-----") >= 100, "it holds Mozilla's list (%d roots)" % pem.count("-----BEGIN CERTIFICATE-----"))
	for root_name in ["ISRG Root X1", "USERTrust RSA", "USERTrust ECC"]: # GitHub and GitLab
		_assert(root_name in pem, "the list has %s" % root_name)
	Https.shipped_needed = false
	var h := HTTPRequest.new()
	_assert(not Https.setup(h) and not bool(h.get_meta("shipped_roots")), "a request starts with the system's roots")
	_assert(not Https.retry(HTTPRequest.RESULT_CANT_CONNECT, h), "no retry when the internet is down")
	_assert(Https.retry(HTTPRequest.RESULT_TLS_HANDSHAKE_ERROR, h) and Https.shipped_needed, "a failed handshake asks for one retry")
	var h2 := HTTPRequest.new()
	_assert(Https.setup(h2), "after that every request uses the shipped roots")
	_assert(not Https.retry(HTTPRequest.RESULT_TLS_HANDSHAKE_ERROR, h2), "a retry that fails again is not repeated")
	h.free(); h2.free()
	Https.shipped_needed = false

## The benchmark in a child game, headless and quick, in its own user folder
func test_bench() -> void:
	_assert(not Bench.wanted(), "a normal start never runs the benchmark")
	var data := OS.get_environment("XDG_DATA_HOME")
	if data == "": data = "/tmp"
	var dir := data.path_join("bench-%d" % Time.get_ticks_usec())
	DirAccess.make_dir_recursive_absolute(dir)
	var out: Array = []
	var args := ["--headless", "--path", ProjectSettings.globalize_path("res://"), "--", "--bench", "--bench-quick", "--bench-quit"]
	OS.set_environment("XDG_DATA_HOME", dir)
	var code := OS.execute(OS.get_executable_path(), args, out, true)
	OS.set_environment("XDG_DATA_HOME", data)
	var text := "\n".join(out)
	_assert(code == 0, "the benchmark ends by itself (exit %d)" % code)
	var rows := 0
	for s in Bench.SCENES: if str(s[1]) in text: rows += 1
	_assert(rows == 4, "all 4 scenes are in the report (%d)" % rows)
	_assert(not "SCRIPT ERROR" in text, "no script errors while it plays")
	var ud := dir.path_join("godot/app_userdata/MicroRPG")
	_assert(FileAccess.file_exists(ud.path_join("bench.txt")), "the report is written to bench.txt")
	var saved: Array = []
	var d := DirAccess.open(ud)
	if d != null:
		for f in d.get_files():
			for real in ["save_slot_", "ranking_outbox", "last_session", "goals", "eternal", "daily", "codex", "characters", "achievements"]:
				if f.begins_with(real): saved.append(f)
	_assert(saved.is_empty(), "nothing of a real game is saved %s" % str(saved))
	if fails > 0: print(text.substr(0, 3000))
