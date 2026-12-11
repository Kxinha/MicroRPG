extends Node
## Music and sounds. Nothing in the simulation knows about this node: it watches
## the world, the same way on the host and on clients, and plays what it notices.
##
## The audio lives in one zip, downloaded once into user://audio/ and shared by
## every later version, so code updates stay tiny. New audio = run
## tools/build_audio.py with the next number and change PACK_N and PACK_SHA.
## (No class_name: packs mount after the engine has read its class list.)

const BootScript := preload("res://boot.gd")
const PACK_N := 2
const PACK_SHA := "80f630c3068e1ead4ede842308fec8cdfccad5f05abde6821c584b27b4848665"
const DIR := "user://audio/"
const RETRY := 60.0
const FADE := 2.0        ## seconds of crossfade between two tracks
const VOICES := 16
const HEAR := 9.0        ## tiles

## Themes: each place plays its tracks in turn.
## One line per biome, in the order of World.BIOMES.
const BIOMES := [
	["crypt", "crypt2"], ["goblin", "goblin2"], ["mire", "mire2"], ["tomb", "tomb2"], ["frozen", "frozen2"],
	["crystal", "crystal2"], ["obsidian", "obsidian2"], ["volcanic", "volcanic2"], ["flesh"], ["abyss"]
]
const LOOPS := ["boss", "boss2", "boss3", "reaper"] # cut to loop without a seam

## sound: [volume dB, shortest gap in seconds, pitch]
const MIX := {
	"swing": [-10, 0.06, 1.0], "swing_big": [-8, 0.1, 0.9], "slice": [-9, 0.1, 1.0], "bow": [-6, 0.06, 1.0],
	"cast": [-11, 0.1, 1.1], "bolt": [-10, 0.08, 1.0], "magic": [-8, 0.2, 1.0], "holy": [-7, 0.5, 1.0], "fire": [-8, 0.3, 1.0],
	"hit": [-5, 0.05, 1.0], "blade": [-8, 0.06, 1.0], "block": [-7, 0.1, 1.0], "hurt": [-3, 0.1, 0.85], "thud": [-5, 0.12, 0.8],
	"boom": [-2, 0.15, 0.8], "gong": [-3, 1.0, 0.7], "bell": [-9, 1.0, 0.6], "glass": [-9, 0.3, 0.9], "fall": [-2, 1.0, 0.8],
	"step": [-17, 0.12, 1.0], "step_snow": [-18, 0.12, 1.0], "dash": [-6, 0.1, 1.1], "door_open": [-6, 0.1, 1.0], "door_close": [-5, 0.1, 1.0],
	"rocks": [-4, 0.15, 0.9], "chest": [-5, 0.2, 1.0], "coin": [-14, 0.2, 1.0], "coins": [-7, 0.15, 1.0], "bottle": [-6, 0.1, 1.0],
	"drink": [-5, 0.1, 1.0], "loot": [-8, 0.2, 1.0], "armor": [-8, 0.2, 1.0], "draw": [-9, 0.2, 1.0], "ring": [-7, 0.2, 1.0],
	"rare": [-5, 0.6, 1.0], "levelup": [-4, 0.5, 1.0], "shrine": [-5, 0.4, 1.0], "page": [-9, 0.08, 1.0], "book": [-7, 0.08, 1.0],
	"book_close": [-7, 0.08, 1.0], "click": [-11, 0.05, 1.0], "tick": [-19, 0.04, 1.15],
	"slime": [-6, 0.08, 1.0], "goblin": [-8, 0.1, 1.0], "orc": [-7, 0.1, 1.0], "bones": [-6, 0.08, 1.0], "shade": [-8, 0.1, 1.0],
	"giant": [-5, 0.1, 1.0], "beast": [-7, 0.1, 1.0], "imp": [-8, 0.1, 1.1], "roar": [-1, 0.8, 0.85], "bite": [-5, 0.2, 1.0], "chain": [-9, 0.2, 1.0],
}
## Voice of each enemy kind
const CRY := {
	"S": "slime", "J": "slime", "G": "goblin", "Q": "goblin", "O": "orc", "A": "bones", "N": "orc", "W": "shade", "H": "shade", "R": "shade",
	"L": "shade", "K": "beast", "V": "beast", "T": "giant", "D": "roar", "X": "roar", "Z": "beast", "E": "imp", "B": "roar"
}

var main: Node           # main.gd: screens, menus
var world: World
var net: Net
var upd: Updater
var music_vol := 60
var sound_vol := 80
var status := ""         # one line for the menu while the audio downloads

var _zip := ""           # path of the audio pack, "" until it is here
var _sfx := {}           # sound -> [streams]
var _gap := {}           # sound -> time it may play again
var _last := {}          # sound -> last variant used
var _world_voices: Array[AudioStreamPlayer2D] = []
var _ui_voices: Array[AudioStreamPlayer] = []
var _now := 0.0
var _low: AudioEffectLowPassFilter

var _mus: Array[AudioStreamPlayer] = []
var _cur := 0            # which of the two music players is the loud one
var _theme := ""         # "menu", "b0".."b9", "safe", "boss", "boss2", "boss3", "reaper"
var _list: Array = []
var _idx := 0
var _want := ""          # track being loaded
var _track := ""
var _cache := {}         # track -> stream (the last few)
var _fanfare: AudioStreamPlayer
var _quiet := 0.0        # seconds the music stays down under the fanfare
var _check_t := 0.0

var _http: HTTPRequest
var _try := 0
var _retry_t := -1.0

# what the world looked like one tick ago
var _in_play := false
var _seen := {"floats": 0, "slashes": 0, "projectiles": 0}
var _floor := 0
var _me := {}
var _pid := ""
var _step := 0.0
var _foes := {}          # id -> [x, y, kind, state]
var _boss := false
var _open := false
var _reaper := false
var _ui := []
var _cry_t := 0.0

func setup(m: Node) -> void:
	main = m; world = m.world; net = m.net; upd = m.upd
	for b in ["Music", "Sounds"]:
		AudioServer.add_bus()
		var i := AudioServer.bus_count - 1
		AudioServer.set_bus_name(i, b); AudioServer.set_bus_send(i, "Master")
	_low = AudioEffectLowPassFilter.new(); _low.cutoff_hz = 20000.0
	AudioServer.add_bus_effect(AudioServer.get_bus_index("Music"), _low)
	# A touch of stone room glues the recordings together
	var rv := AudioEffectReverb.new()
	rv.room_size = 0.45; rv.damping = 0.65; rv.wet = 0.10; rv.dry = 1.0; rv.hipass = 0.25; rv.predelay_msec = 20.0
	AudioServer.add_bus_effect(AudioServer.get_bus_index("Sounds"), rv)
	# Peaks of a crowded fight never clip
	AudioServer.add_bus_effect(0, AudioEffectHardLimiter.new())
	apply_volume()
	for _i in VOICES:
		var v := AudioStreamPlayer2D.new()
		v.bus = "Sounds"; v.max_distance = HEAR * 36.0 * 1.4; v.attenuation = 1.3; v.panning_strength = 0.7
		add_child(v); _world_voices.append(v)
	for _i in 4:
		var u := AudioStreamPlayer.new(); u.bus = "Sounds"
		add_child(u); _ui_voices.append(u)
	for _i in 2:
		var p := AudioStreamPlayer.new(); p.bus = "Music"; p.volume_linear = 0.0
		add_child(p); _mus.append(p)
	_fanfare = AudioStreamPlayer.new(); _fanfare.bus = "Music"
	add_child(_fanfare)
	if DisplayServer.get_name() == "headless" and OS.get_environment("MICRORPG_AUDIO_TEST") == "": return
	_find_pack()

func apply_volume() -> void:
	_bus_volume("Music", music_vol); _bus_volume("Sounds", sound_vol)

func _bus_volume(bus: String, v: int) -> void:
	var i := AudioServer.get_bus_index(bus)
	if i < 0: return
	AudioServer.set_bus_volume_linear(i, pow(v / 100.0, 1.5))
	AudioServer.set_bus_mute(i, v <= 0)

## dir 0 = next step, wrapping after 100
func change(which: String, dir := 0) -> void:
	var v: int = music_vol if which == "music" else sound_vol
	v = (v + 20 if v < 100 else 0) if dir == 0 else clampi(v + dir * 20, 0, 100)
	if which == "music": music_vol = v
	else: sound_vol = v
	apply_volume()
	if which != "music": play("hit")
	if _zip == "" and _http == null: _retry_t = 0.0

# ---------------------------------------------------------------- the pack

func _file() -> String:
	return "audio-%d.zip" % PACK_N

func _find_pack() -> void:
	for p in ["res://update/" + _file(), DIR + _file()]:
		if FileAccess.file_exists(p):
			_pack_ready(p); return
	_download()

func _download() -> void:
	if music_vol + sound_vol == 0: return # muted copies save the traffic
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	_http = HTTPRequest.new()
	_http.download_file = DIR + _file() + ".part"
	_http.use_threads = true
	_http.timeout = 600.0
	add_child(_http)
	_http.request_completed.connect(_downloaded)
	var m := Updater.mirrors()
	var err := _http.request(str(m[_try % m.size()]["raw"]) + "update/" + _file(), upd._headers())
	if err != OK: _downloaded(HTTPRequest.RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray())

func _downloaded(result: int, code: int, _h: PackedStringArray, _b: PackedByteArray) -> void:
	_http.queue_free(); _http = null; status = ""
	var part := ProjectSettings.globalize_path(DIR + _file() + ".part")
	if result == HTTPRequest.RESULT_SUCCESS and code == 200 and BootScript.sha256_file(part) == PACK_SHA:
		for f in DirAccess.get_files_at(DIR): # older packs
			if f.ends_with(".zip"): DirAccess.remove_absolute(ProjectSettings.globalize_path(DIR + f))
		if DirAccess.rename_absolute(part, ProjectSettings.globalize_path(DIR + _file())) == OK:
			_pack_ready(DIR + _file()); return
	DirAccess.remove_absolute(part)
	_try += 1
	_retry_t = 2.0 if _try % Updater.mirrors().size() != 0 else RETRY

func _pack_ready(path: String) -> void:
	_zip = path
	WorkerThreadPool.add_task(_load_sounds.bind(path))

func _load_sounds(path: String) -> void:
	var z := ZIPReader.new()
	var got := {}
	if z.open(path) == OK:
		for f in z.get_files():
			if not f.begins_with("sfx/"): continue
			var s := AudioStreamOggVorbis.load_from_buffer(z.read_file(f))
			var n := f.get_file().get_slice(".", 0)
			if s:
				if not got.has(n): got[n] = []
				got[n].append(s)
		z.close()
	set_deferred("_sfx", got)

func _load_track(path: String, track: String) -> void:
	var z := ZIPReader.new()
	var s: AudioStreamOggVorbis = null
	if z.open(path) == OK:
		s = AudioStreamOggVorbis.load_from_buffer(z.read_file("music/%s.ogg" % track))
		z.close()
	if s: s.loop = track in LOOPS
	_track_loaded.call_deferred(track, s)

# ---------------------------------------------------------------- playing

func _pick(n: String) -> AudioStream:
	if not _sfx.has(n) or sound_vol <= 0 or _now < float(_gap.get(n, 0.0)): return null
	_gap[n] = _now + float(MIX[n][1])
	var l: Array = _sfx[n]
	var i := randi() % l.size()
	if l.size() > 1 and i == int(_last.get(n, -1)): i = (i + 1) % l.size() # never the same one twice
	_last[n] = i
	return l[i]

func _start(v: Node, n: String, s: AudioStream, db: float, pitch: float) -> void:
	v.stream = s
	v.volume_db = float(MIX[n][0]) + db + randf_range(-1.5, 1.0)
	v.pitch_scale = float(MIX[n][2]) * pitch * randf_range(0.94, 1.07)
	v.play()

## A sound of the interface or of the own hero
func play(n: String, db := 0.0, pitch := 1.0) -> void:
	var s := _pick(n)
	if s == null: return
	for v in _ui_voices:
		if not v.playing:
			_start(v, n, s, db, pitch); return
	_start(_ui_voices[randi() % _ui_voices.size()], n, s, db, pitch)

## A sound at a place of the dungeon
func at(n: String, x: float, y: float, db := 0.0, pitch := 1.0) -> void:
	var d := Vector2(x - float(_me.get("x", x)), y - float(_me.get("y", y)))
	if d.length() > HEAR * 1.4: return
	for v in _world_voices:
		if v.playing: continue
		var s := _pick(n)
		if s == null: return
		v.position = get_viewport().get_visible_rect().size * 0.5 + d * 36.0
		_start(v, n, s, db, pitch)
		return

# ---------------------------------------------------------------- music

func _wanted() -> String:
	if not _in_play: return "menu"
	if bool(world.reaper.get("on", false)): return "reaper"
	if _boss: return "boss" if world.floor_num < 25 else ("boss2" if world.floor_num < 50 else ["boss3", "boss", "boss2"][int(world.floor_num / 5) % 3])
	return "safe" if world.is_safe else "b%d" % world.biome_idx()

func _tracks(theme: String) -> Array:
	match theme:
		"menu": return ["menu", "menu2"]
		"safe": return ["sanctuary", "sanctuary2"]
	if theme.length() == 2 and theme[0] == "b": return BIOMES[int(theme[1])] # "b0".."b9"
	return [theme]

func _tick_music(dt: float) -> void:
	_quiet = maxf(0.0, _quiet - dt)
	for i in 2:
		var goal := (0.12 if _quiet > 0.0 else 1.0) if i == _cur else 0.0
		var p := _mus[i]
		p.volume_linear = move_toward(p.volume_linear, goal, dt / FADE)
		if i != _cur and p.playing and p.volume_linear <= 0.0: p.stop(); p.stream = null
	# Menus on top of the game and death muffle the music
	var muffled: bool = _in_play and (main.pause_open or main.inv_open or main.map_open or main.talent_open or not bool(_me.get("alive", true)))
	_low.cutoff_hz = lerpf(_low.cutoff_hz, 900.0 if muffled else 20000.0, minf(1.0, dt * 5.0))
	AudioServer.set_bus_effect_enabled(AudioServer.get_bus_index("Music"), 0, _low.cutoff_hz < 18000.0)
	_check_t -= dt
	if _check_t > 0.0 or _zip == "": return
	_check_t = 0.25
	var t := _wanted()
	if t != _theme:
		_theme = t; _list = _tracks(t); _idx = (world.floor_num if _in_play else 0) % _list.size()
		_ask(_list[_idx])
	elif _want == "" and not _list.is_empty():
		var p := _mus[_cur]
		var ending: bool = p.stream != null and not p.stream.loop and p.get_playback_position() > p.stream.get_length() - FADE - 0.4
		if _track != "" and (not p.playing or ending):
			_idx = (_idx + 1) % _list.size()
			_ask(_list[_idx], true)

func _ask(track: String, again := false) -> void:
	if track == _track and not again: _want = ""; return
	_want = track
	if _cache.has(track): _track_loaded(track, _cache[track])
	else: WorkerThreadPool.add_task(_load_track.bind(_zip, track))

func _track_loaded(track: String, s: AudioStreamOggVorbis) -> void:
	if s == null:
		if track == _want: _want = ""
		return
	if not _cache.has(track):
		_cache[track] = s
		if _cache.size() > 3: _cache.erase(_cache.keys()[0])
	if track != _want: return # the place changed meanwhile
	_want = ""; _track = track
	_cur = 1 - _cur
	var p := _mus[_cur]
	p.stream = s; p.volume_linear = 0.0; p.play()

func _victory() -> void:
	if _zip == "": return
	_quiet = 7.5
	if _fanfare.stream == null:
		var z := ZIPReader.new()
		if z.open(_zip) == OK:
			_fanfare.stream = AudioStreamOggVorbis.load_from_buffer(z.read_file("music/victory.ogg"))
			z.close()
	_fanfare.play()

# ---------------------------------------------------------------- watching

func _physics_process(dt: float) -> void:
	if main == null: return
	_now += dt
	if _retry_t >= 0.0:
		_retry_t -= dt
		if _retry_t < 0.0 and _zip == "" and _http == null: _download()
	if _http and _http.get_body_size() > 0:
		status = "Downloading music and sounds: %d%%" % int(100.0 * _http.get_downloaded_bytes() / _http.get_body_size())
	var playing: bool = main.screen == "PLAY" or (main.screen in ["HELP", "CATALOG"] and main.help_return == "PLAY")
	if playing and world.players.has(net.my_pid):
		_watch(dt)
	else:
		_in_play = false
	_watch_ui()
	_tick_music(dt)

func _watch_ui() -> void:
	var s := [main.screen, main.menu_idx, main.inv_open, main.map_open, main.talent_open, main.pause_open, main.inv_sel]
	if _ui.is_empty(): _ui = s; return
	if s == _ui: return
	if s[0] != _ui[0] or s[5] != _ui[5]: play("click")
	elif s[2] != _ui[2]: play("loot" if s[2] else "book_close")
	elif s[3] != _ui[3] or s[4] != _ui[4]: play("page" if s[3] or s[4] else "book_close")
	else: play("tick")
	_ui = s

# Things of a list that were not there the last time: World.tag_fx() numbers them
func _fresh(kind: String, list: Array) -> Array:
	var out := []
	var top: int = _seen[kind]
	for o in list:
		var n := int(o.get("n", 0))
		if n > int(_seen[kind]): out.append(o); top = maxi(top, n)
	_seen[kind] = top
	return out

func _watch(dt: float) -> void:
	if net.is_host: world.tag_fx()
	var me: Dictionary = world.players[net.my_pid]
	var fresh := not _in_play or _pid != net.my_pid or (world.floor_num < _floor)
	if fresh: # a run starts: what is already there makes no noise
		_in_play = true; _pid = net.my_pid
		for k in _seen: _seen[k] = 0
		_fresh("floats", world.floats); _fresh("slashes", world.slashes); _fresh("projectiles", world.projectiles)
		_floor = world.floor_num; _me = me.duplicate(); _foes.clear(); _boss = false; _open = world.stairs_unlocked()
		_reaper = bool(world.reaper.get("on", false))
		return
	if world.floor_num != _floor:
		_floor = world.floor_num; _foes.clear(); _boss = false; _open = world.stairs_unlocked(); _reaper = false
		play("door_open", 0.0, 0.8); play("rocks", -4.0, 0.8)
		_me = me.duplicate()
	_watch_hero(me)
	for f in _fresh("floats", world.floats): _on_text(str(f["txt"]), str(f["col"]), float(f["x"]), float(f["y"]))
	for s in _fresh("slashes", world.slashes): _on_slash(s)
	for p in _fresh("projectiles", world.projectiles): _on_shot(p)
	_watch_foes(dt)
	var open := world.stairs_unlocked()
	if open and not _open and not world.is_safe: play("door_close", 2.0, 0.65); play("chain")
	_open = open
	var rp := bool(world.reaper.get("on", false))
	if rp and not _reaper: play("bell", 4.0); play("gong", 0.0, 0.8)
	_reaper = rp

func _watch_hero(me: Dictionary) -> void:
	var old := _me
	_me = me.duplicate()
	var x := float(me["x"]); var y := float(me["y"])
	if bool(old.get("alive", true)) != bool(me["alive"]):
		if me["alive"]: play("holy")
		else: play("fall"); play("gong", -2.0, 0.75)
	if not me["alive"]: return
	var moved := Vector2(x - float(old["x"]), y - float(old["y"])).length()
	if moved < 1.5: _step += moved
	if _step > 1.15:
		_step = 0.0
		play("step_snow" if world.biome_idx() == 4 and not world.is_safe else "step")
	if float(me["dash_cd"]) > float(old["dash_cd"]) + 0.5: play("dash")
	if int(me["pot"]) < int(old["pot"]): play("drink")
	if int(me["lv"]) > int(old["lv"]): play("levelup")
	if float(me["skill_cd"]) > float(old["skill_cd"]) + 0.5: _on_skill(str(me["cls"]), x, y)
	if int(me.get("ult", 0)) == 0 and int(old.get("ult", 0)) >= World.ULT_MAX:
		play("gong", 0.0, 0.9); play("holy" if me["cls"] in ["Paladin", "Cleric"] else "boom")
	if int(me.get("ult", 0)) >= World.ULT_MAX and int(old.get("ult", 0)) < World.ULT_MAX: play("draw")
	if world.is_safe and int(me["gold"]) < int(old["gold"]): play("coins")
	elif int(me["gold"]) > int(old["gold"]): play("coins" if main.inv_open else "coin")
	for k in ["weapon", "armor", "head", "off", "ring", "neck", "back", "feet"]:
		if me["gear"].get(k, {}).get("name", "") != old["gear"].get(k, {}).get("name", ""):
			play({"weapon": "draw", "ring": "ring", "neck": "ring"}.get(k, "armor")); break

func _on_skill(cls: String, x: float, y: float) -> void:
	match cls:
		"Warrior": at("swing_big", x, y, 4.0, 0.8); at("slice", x, y)
		"Rogue": at("dash", x, y); at("slice", x, y, 2.0)
		"Mage": at("cast", x, y, 3.0, 0.9); at("magic", x, y)
		"Paladin", "Cleric": at("holy", x, y)
		"Ranger": at("bow", x, y, 2.0)
		"Summoner": at("magic", x, y, 0.0, 0.7)
		"Shaman": at("magic", x, y)

func _on_slash(s: Dictionary) -> void:
	var x := float(s["x"]); var y := float(s["y"])
	match str(s.get("wt", "")):
		"Sword", "Spear", "Scythe": at("swing", x, y)
		"Dagger", "Katana": at("swing", x, y, -2.0, 1.25)
		"Axe", "Hammer", "Greatsword", "Flail", "Club": at("swing_big", x, y)
		_:
			if float(s.get("rad", 0.0)) >= 3.0: at("boom", x, y)
			elif float(s.get("rad", 0.0)) >= 1.0: at("thud", x, y)

func _on_shot(p: Dictionary) -> void:
	var x := float(p["x"]); var y := float(p["y"])
	if not bool(p.get("from_player", false)):
		at("bolt", x, y, -3.0, 0.85)
		return
	match str(p.get("wt", "")):
		"Bow", "Longbow": at("bow", x, y)
		"Crossbow": at("bow", x, y, 1.0, 0.8)
		"Staff", "Wand", "Scepter": at("bolt" if p.get("col", "") == "heal" else "cast", x, y)
		_:
			if p.get("col", "") == "spirit": at("bolt", x, y, -4.0)

func _on_text(t: String, col: String, x: float, y: float) -> void:
	if t.begins_with("-"):
		if t.ends_with(world.liquid()): at("fire", x, y)
		elif t.ends_with("BRN") or t.ends_with("PSN"): pass
		elif col == "err": at("hurt", x, y)
		else: at("hit", x, y)
	elif t == "BRAZIER LIT": at("fire", x, y, 4.0)
	elif t.begins_with("CRIT"): at("hit", x, y, 3.0, 0.9); at("blade", x, y)
	elif t == "BLOCK": at("block", x, y)
	elif t.begins_with("CHEST"): at("chest", x, y); at("coins", x, y)
	elif t == "+1 POT": at("bottle", x, y)
	elif t.begins_with("LOOT"): at("loot", x, y)
	elif t.begins_with("*"): at("rare", x, y)
	elif t.begins_with("SHRINE") or t == "FULL MP!" or t.begins_with("DEPTH") or t == "RUNE LIT!" or t.begins_with("TRIAL WON"): at("shrine", x, y)
	elif t == "OPEN": at("door_open", x, y)
	elif t == "CLOSED": at("door_close", x, y)
	elif t == "SECRET FOUND!": at("rocks", x, y); at("rare", x, y)
	elif t == "WARP" or t == "BLINK" or t == "ESCAPED!": at("magic", x, y, 0.0, 1.15)
	elif t.begins_with("WAVE") or t == "THE WARDENS WAKE!": at("gong", x, y)
	elif t == "MIMIC!": at("bite", x, y); at("beast", x, y)
	elif t == "ENRAGED!": at("roar", x, y, 3.0)
	elif t == "RISE!": at("bones", x, y)
	elif t.begins_with("CLEAR"): at("bell", x, y, 0.0, 1.4)

func _watch_foes(dt: float) -> void:
	_cry_t -= dt
	var mx := float(_me["x"]); var my := float(_me["y"])
	var near := {}
	var boss := false
	for e in world.enemies:
		var x := float(e["x"]); var y := float(e["y"])
		var k := str(e["k"])
		if k == "B" and world.is_tile_explored(int(x), int(y)): boss = true
		if absf(x - mx) > 13.0 or absf(y - my) > 13.0: continue
		var id := int(e["id"])
		var st := str(e.get("state", ""))
		near[id] = [x, y, k, st]
		# Someone noticed you
		if st == "CHASE" and k != "B" and _cry_t <= 0.0 and _foes.has(id) and _foes[id][3] != "CHASE" and world.is_tile_visible(int(x), int(y)):
			_cry_t = 1.6
			at(CRY.get(k, "beast"), x, y, -5.0, 1.08)
	for id in _foes:
		if near.has(id): continue
		var d: Array = _foes[id]
		if absf(d[0] - mx) > 10.0 or absf(d[1] - my) > 10.0: continue # walked away, not dead
		at(CRY.get(d[2], "beast"), d[0], d[1], 0.0, 0.88)
		if d[2] == "E": at("boom", d[0], d[1], -4.0)
		elif d[2] == "T": at("rocks", d[0], d[1])
	_foes = near
	if boss and not _boss: play("roar", 2.0); play("gong")
	elif _boss and not boss and not world.boss_alive() and _me["alive"]: _victory()
	_boss = boss
