extends SceneTree
## Plays the real game without speakers and checks what the audio does. Run:
##   XDG_DATA_HOME=/tmp/mrpg-data MICRORPG_AUDIO_TEST=1 godot --headless --audio-driver Dummy --path . --script res://tests/audio_live.gd
## Writes /tmp/mrpg-audio.wav with everything that was heard.
var main: Node2D
var t := 0.0
var rec := AudioEffectRecord.new()
var heard := {}
var themes := {}
var beds := {}
var stage := 0
var fails := 0

func _init() -> void:
	AudioServer.add_bus_effect(0, rec)
	main = load("res://main.tscn").instantiate()
	root.add_child(main)

func _ok(c: bool, m: String) -> void:
	print(("[PASS] " if c else "[FAIL] ") + m)
	if not c: fails += 1

func _physics_process(dt: float) -> bool:
	t += dt
	var a = main.audio
	if t < 0.1: return false
	if a._track != "" and not themes.has(a._track): themes[a._track] = snappedf(t, 0.1)
	for n in a._last: heard[n] = true
	var w: World = main.world
	if stage == 0 and t > 0.2: rec.set_recording_active(true); stage = 1
	if stage == 1 and t > 6.0:
		_ok(a._sfx.size() == a.MIX.size(), "every sound is in the pack (%d of %d)" % [a._sfx.size(), a.MIX.size()])
		for n in a.MIX: if not a._sfx.has(n): _ok(false, "missing sound " + n)
		_ok(a._track == "menu" and a._mus[a._cur].playing, "the menu plays its theme")
		main.net.start_solo(4242, "Warrior", 3); main.screen = "PLAY"; stage = 2
	if stage >= 2:
		var p: Dictionary = w.players["1"]
		p["hp"] = p["max_hp"]; p["mp"] = p["max_mp"]; p["alive"] = true
		w.set_input("1", sin(t), cos(t * 0.7), true, false, int(t) % 5 == 0, int(t) % 4 == 0)
		# someone to fight
		if Engine.get_physics_frames() % 45 == 0 and w.enemies.size() < 400 and not w.is_safe:
			w._spawn_minion(["S", "G", "O", "A", "W", "E", "T"][randi() % 7], p["x"], p["y"])
	var plan := [[16, 1], [22, 18], [28, 40], [34, 57], [40, 75], [46, 95], [52, 79]]
	for i in plan.size():
		if stage == 2 + i and t > float(plan[i][0]):
			stage = 3 + i
			w.floor_num = plan[i][1]; w.gen_floor()
	if stage == 4 and t > 24.5 and not beds.has("ok"):
		beds["ok"] = true # floor 18, the Goblin Warren: its bed plays under everything
		_ok(a._bed_on[0] == "cave" and a._bed_p[a._bed_cur[0]].playing, "the biome bed plays (%s)" % a._bed_on[0])
		var dark_want: Array = a._bed_wanted()
		_ok((dark_want[1] == "dark") == (w.dark or w.mutator == "Darkness"), "dark floors add the dark layer")
		a._mus[a._cur].seek(maxf(0.0, a._mus[a._cur].stream.get_length() - 2.0)) # the biome track ends...
	if stage == 4 and not beds.has("rest") and t > 27.5:
		beds["rest"] = true
		_ok(a._rest_t > 60.0 and not a.music_on(), "after a biome track the music rests (%.0f s)" % a._rest_t)
	if stage == 9 and not beds.has("hell") and t > 52.1:
		beds["hell"] = true
		while not w.is_hell_end(79): w.map_seed += 1
		w.gen_floor(); w.explored.fill(1)
	if stage == 9 and t > 58.0:
		stage = 10; w.floor_num = 5; w.gen_floor(); w.explored.fill(1)
	if stage == 10 and t > 68.0:
		stage = 11
		_ok(a._theme == "boss", "a boss in sight changes the music (%s)" % a._theme)
		for e in w.enemies.duplicate():
			if e["k"] == "B": w.enemies.erase(e)
	if stage == 11 and t > 70.0:
		stage = 12
		_ok(a._fanfare.playing, "the fanfare plays when the boss falls")
		main.pause_open = true
	if stage == 12 and t > 74.0:
		stage = 13
		_ok(a._low.cutoff_hz < 2000.0, "pause muffles the music")
		rec.set_recording_active(false)
		var rr := rec.get_recording()
		if rr: rr.save_to_wav("/tmp/mrpg-audio.wav")
		for n in ["menu", "d_", "boss", "hellboss"]:
			_ok(themes.keys().any(func(k): return str(k).begins_with(n)), "theme " + n + " was heard")
		_ok(themes.keys().any(func(k): return str(k).begins_with("sanctuary")), "theme sanctuary was heard")
		for n in ["swing", "hit", "hurt", "step", "dash", "coin"]: _ok(heard.has(n), "sound " + n + " was heard")
		print("themes ", themes); print("sounds ", heard.keys())
		a.change("music", -1); _ok(a.music_vol == 40, "volume goes down")
		print("=== RESULT: %d failures ===" % fails)
		quit(fails)
	return false
