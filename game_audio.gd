extends Node
## Music and sounds. Nothing in the simulation knows about this node: it watches
## the world, the same way on the host and on clients, and plays what it notices.
##
## The audio lives in one zip, downloaded once into user://audio/ and shared by
## every later version, so code updates stay tiny. New audio = run
## tools/build_audio.py with the next number and change PACK_N and PACK_SHA.
## (No class_name: packs mount after the engine has read its class list.)

const BootScript := preload("res://boot.gd")
const Spells := preload("res://spells.gd")
const Https := preload("res://https.gd") # shipped root list for a fresh Windows
const PACK_N := 2
const PACK_SHA := "80f630c3068e1ead4ede842308fec8cdfccad5f05abde6821c584b27b4848665"
## The dungeon's own sounds: a second, small pack (tools/build_ambience.py)
const AMB_N := 2
const AMB_SHA := "3159137b030220c4be62ab1a98aefb1a89cf50b9e7f57778ee509949ca3bc864"
const DIR := "user://audio/"
const RETRY := 60.0
const FADE := 2.0        ## seconds of crossfade between two tracks
const VOICES := 16
const HEAR := 9.0        ## tiles

## Themes: each place plays its tracks in turn.
## One line per biome, in the order of World.BIOMES.
## Heavy, slow and dark: the d_ tracks come with the ambience pack.
const BIOMES := [
	["d_tombs", "d_drone"], ["d_wind", "d_echoes"], ["d_apparitions", "mire"], ["d_temple", "d_tombs"], ["d_wind", "frozen"],
	["d_echoes", "crystal"], ["d_drone", "obsidian"], ["d_waste", "volcanic"], ["d_apparitions", "flesh"], ["d_temple", "abyss"],
	["d_waste", "d_drone"], ["d_drone", "d_apparitions", "d_echoes"]
]
const LOOPS := ["boss", "boss2", "boss3", "reaper", "hellboss"] # these loop

## Ambience: the bed that never stops in each biome (order of World.BIOMES), and what is heard far away
const BEDS := ["crypt", "cave", "swamp", "tomb", "frozen", "drips", "obsidian", "lava", "belly", "abyss", "hell", "abyss"]
const NOISES := [
	["x_drip", "x_bone", "x_moan", "x_ghost", "x_gate", "x_spirit", "x_crow"], ["x_goblin", "x_goblin", "x_drip", "x_growl", "x_bone", "x_scream"],
	["x_bubble", "x_bubble", "x_moan", "x_drip", "x_crow", "x_spirit"], ["x_bone", "x_ghost", "x_gate", "x_moan", "x_laugh", "x_spirit"],
	["x_ghost", "x_bone", "x_growl", "x_drip", "x_spirit", "x_horror"], ["x_drip", "x_drip", "x_ghost", "x_gate", "x_spirit"],
	["x_ghost", "x_growl", "x_gate", "x_laugh", "x_bone", "x_horror", "x_scream"], ["x_growl", "x_bone", "x_fire", "x_dragon", "x_scream"],
	["x_drip", "x_moan", "x_growl", "x_bone", "x_laugh", "x_scream", "x_spirit"], ["x_ghost", "x_growl", "x_laugh", "x_moan", "x_dragon", "x_spirit", "x_horror"],
	["x_scream", "x_scream", "x_dragon", "x_laugh", "x_growl", "x_spirit", "x_horror", "x_fire"],
	["x_horror", "x_horror", "x_breath", "x_ghost", "x_spirit", "x_moan", "x_laugh"]
]
const MUSIC_REST := Vector2(80.0, 170.0) ## seconds of only ambience between two biome tracks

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
	"x_drip": [-3, 0.3, 1.0], "x_bone": [-4, 0.5, 0.9], "x_growl": [-5, 1.0, 0.9], "x_moan": [-6, 1.0, 0.9], "x_ghost": [-3, 1.0, 1.0],
	"x_laugh": [-8, 4.0, 0.9], "x_gate": [-4, 2.0, 0.9], "x_bubble": [-4, 0.5, 1.0], "x_goblin": [-5, 0.8, 1.0], "x_dragon": [0, 6.0, 0.8],
	"x_breath": [-7, 1.0, 1.0], "x_fire": [-6, 0.5, 1.0],
	"x_scream": [-9, 22.0, 0.9], "x_spirit": [-6, 6.0, 0.9], "x_horror": [-9, 60.0, 0.9], "x_crow": [-9, 40.0, 0.9],
}
## What every spell of keys 1 to 5 sounds like (recorded effects layered)
const SPELL_SFX := {
	"Shield Bash": ["block", "thud"], "War Cry": ["gong", "swing_big"], "Leap Slam": ["boom", "rocks"],
	"Poison Blade": ["draw", "bottle"], "Smoke Bomb": ["dash", "magic"], "Fan of Knives": ["blade", "swing"],
	"Frost Nova": ["glass", "magic"], "Flame Wave": ["fire", "magic"], "Chain Lightning": ["bolt", "magic"],
	"Judgment": ["holy", "thud"], "Consecrate": ["holy", "bell"], "Divine Shield": ["holy", "gong"],
	"Snare Trap": ["click", "chain"], "Piercing Shot": ["bow", "blade"], "Rain of Arrows": ["bow", "swing"],
	"Lightning Bolt": ["bolt", "cast"], "Healing Wave": ["holy", "drink"], "Earthquake": ["rocks", "boom"],
	"Raise Archer": ["bones", "bow"], "Bone Shield": ["bones", "armor"], "Soul Harvest": ["shade", "magic"],
	"Smite": ["holy", "bolt"], "Sanctuary": ["holy", "bell"], "Guardian Angel": ["rare", "holy"],
	"Bladestorm": ["swing_big", "blade"], "Avatar of War": ["gong", "roar"], "Shadow Dance": ["dash", "slice"], "Death Mark": ["slice", "gong"],
	"Meteor": ["boom", "fire"], "Blizzard": ["glass", "shade"], "Lay on Hands": ["holy", "shrine"], "Last Stand": ["gong", "holy"],
	"Explosive Arrow": ["bow", "fire"], "Call of the Wild": ["beast", "x_growl"], "Chain Heal": ["holy", "drink"], "Storm Totem": ["bolt", "rocks"],
	"Bone Golem": ["giant", "bones"], "Summon Demon": ["roar", "fire"], "Holy Nova": ["holy", "boom"], "Divine Hymn": ["holy", "bell"],
}
## Voice of each enemy kind
const CRY := {
	"S": "slime", "J": "slime", "G": "goblin", "Q": "goblin", "O": "orc", "A": "bones", "N": "orc", "W": "shade", "H": "shade", "R": "shade",
	"L": "shade", "K": "beast", "V": "beast", "T": "giant", "D": "roar", "X": "roar", "Z": "beast", "E": "imp", "B": "roar", "F": "beast", "U": "imp", "Y": "orc"
}

var main: Node           # main.gd: screens, menus
var world: World
var net: Net
var upd: Updater
var music_vol := 60
var sound_vol := 80
var status := ""         # one line for the menu while the audio downloads

var _zip := ""           # path of the audio pack, "" until it is here
var _amb_zip := ""       # path of the ambience pack
var _beds := {}          # bed name -> stream
var _bed_p: Array[AudioStreamPlayer] = [] # 0,1: the biome bed, 2,3: the dark layer (two each, to cross fade)
var _bed_on := ["", ""]  # what each layer plays
var _bed_cur := [0, 2]   # the loud player of each layer
var _noise_t := 8.0
var _lurk_t := 5.0
var _breath_t := 0.0
var _fire_t := 0.0
var _roar_t := 20.0
var _rest_t := 0.0       # music waits this long, the dungeon speaks meanwhile
var _last_biome := -1
var _sfx := {}           # sound -> [streams]
var _gap := {}           # sound -> time it may play again
var _last := {}          # sound -> last variant used
var _world_voices: Array[AudioStreamPlayer2D] = []
var _ui_voices: Array[AudioStreamPlayer] = []
var _now := 0.0
var _low: AudioEffectLowPassFilter

var _mus: Array[AudioStreamPlayer] = []
var _cur := 0            # which of the two music players is the loud one
var _theme := ""         # "menu", "b0".."b10", "safe", "boss", "boss2", "boss3", "reaper"
var _list: Array = []
var _idx := 0
var _want := ""          # track being loaded
var _track := ""
var _cache := {}         # track -> stream (the last few)
var _fanfare: AudioStreamPlayer
var _quiet := 0.0        # seconds the music stays down under the fanfare
var _check_t := 0.0

var _https := {}         # pack -> HTTPRequest while it downloads
var _tries := {"audio": 0, "amb": 0}
var _retries := {"audio": -1.0, "amb": -1.0}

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
	for b in ["Music", "Sounds", "Ambience"]:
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
	for _i in 4:
		var b := AudioStreamPlayer.new(); b.bus = "Ambience"; b.volume_linear = 0.0
		add_child(b); _bed_p.append(b)
	if DisplayServer.get_name() == "headless" and OS.get_environment("MICRORPG_AUDIO_TEST") == "": return
	_find_pack()

func apply_volume() -> void:
	_bus_volume("Music", music_vol); _bus_volume("Sounds", sound_vol); _bus_volume("Ambience", sound_vol)

func _bus_volume(bus: String, v: int) -> void:
	var i := AudioServer.get_bus_index(bus)
	if i < 0: return
	AudioServer.set_bus_volume_linear(i, pow(v / 100.0, 1.5))
	AudioServer.set_bus_mute(i, v <= 0)

## dir 0 = next big step (20), wrapping after 100. Left and right move 5 at a time (5.23.0)
func change(which: String, dir := 0) -> void:
	var v: int = music_vol if which == "music" else sound_vol
	v = (0 if v >= 100 else mini(100, v + 20)) if dir == 0 else clampi(v + dir * 5, 0, 100)
	set_vol(which, v)
	if which != "music": play("hit")

## The mouse slider sets a volume straight, in steps of 5
func set_vol(which: String, v: int) -> void:
	v = clampi(int(round(v / 5.0)) * 5, 0, 100)
	if which == "music": music_vol = v
	else: sound_vol = v
	apply_volume()
	for k in ["audio", "amb"]:
		if _path_of(k) == "" and not _https.has(k): _retries[k] = 0.0

# ---------------------------------------------------------------- the pack

func _file(which := "audio") -> String:
	return "audio-%d.zip" % PACK_N if which == "audio" else "ambience-%d.zip" % AMB_N

func _path_of(which: String) -> String:
	return _zip if which == "audio" else _amb_zip

func _find_pack() -> void:
	for which in ["audio", "amb"]:
		var found := false
		for p in ["res://update/" + _file(which), DIR + _file(which)]:
			if FileAccess.file_exists(p):
				_pack_ready(p, which); found = true; break
		if not found: _download(which)

func _download(which: String) -> void:
	if music_vol + sound_vol == 0 or _https.has(which): return # muted copies save the traffic
	if "--bench" in OS.get_cmdline_user_args(): return # 6.8.0 the benchmark measures the PC, not a 58 MB download
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	var h := HTTPRequest.new()
	h.download_file = DIR + _file(which) + ".part"
	h.use_threads = true
	h.timeout = 600.0
	add_child(h); _https[which] = h
	Https.setup(h)
	h.request_completed.connect(_downloaded.bind(which))
	var m := Updater.mirrors()
	var err := h.request(str(m[int(_tries[which]) % m.size()]["raw"]) + "update/" + _file(which), upd._headers())
	if err != OK: _downloaded(HTTPRequest.RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray(), which)

func _downloaded(result: int, code: int, _h: PackedStringArray, _b: PackedByteArray, which: String) -> void:
	var again := Https.retry(result, _https.get(which)) # this PC lacks the root: same forge, shipped list
	if _https.has(which): _https[which].queue_free(); _https.erase(which)
	status = ""
	var part := ProjectSettings.globalize_path(DIR + _file(which) + ".part")
	if result == HTTPRequest.RESULT_SUCCESS and code == 200 and BootScript.sha256_file(part) == (PACK_SHA if which == "audio" else AMB_SHA):
		var prefix := _file(which).get_slice("-", 0) + "-"
		for f in DirAccess.get_files_at(DIR): # older packs of the same kind
			if f.ends_with(".zip") and f.begins_with(prefix): DirAccess.remove_absolute(ProjectSettings.globalize_path(DIR + f))
		if DirAccess.rename_absolute(part, ProjectSettings.globalize_path(DIR + _file(which))) == OK:
			_pack_ready(DIR + _file(which), which); return
	DirAccess.remove_absolute(part)
	if again: _retries[which] = 0.2; return
	_tries[which] = int(_tries[which]) + 1
	_retries[which] = 2.0 if int(_tries[which]) % Updater.mirrors().size() != 0 else RETRY

func _pack_ready(path: String, which := "audio") -> void:
	if which == "audio": _zip = path
	else: _amb_zip = path
	WorkerThreadPool.add_task(_load_sounds.bind(path))

func _load_sounds(path: String) -> void:
	var z := ZIPReader.new()
	var got := {}
	var beds := {}
	if z.open(path) == OK:
		for f in z.get_files():
			var n := f.get_file().get_slice(".", 0)
			if f.begins_with("amb/"):
				var b := AudioStreamOggVorbis.load_from_buffer(z.read_file(f))
				if b: beds[n] = b
				continue
			if not f.begins_with("sfx/"): continue
			var s := AudioStreamOggVorbis.load_from_buffer(z.read_file(f))
			if s:
				if not got.has(n): got[n] = []
				got[n].append(s)
		z.close()
	_add_sounds.call_deferred(got, beds)

func _add_sounds(got: Dictionary, beds: Dictionary) -> void:
	for n in got: _sfx[n] = got[n]
	for n in beds: _beds[n] = beds[n]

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

## 5.21.0 a dark wish taken: a deep scream over a blow and a low gong, under two seconds. Played
## straight, the ambience gaps of the scream must not swallow it
func wish_scream(abyss: bool) -> void:
	if sound_vol <= 0: return
	var layers := [["x_scream", 9.0, 0.55 if abyss else 0.72], ["shade" if abyss else "roar", 0.0, 0.6], ["gong", -2.0, 0.42 if abyss else 0.55]]
	for i in layers.size():
		var n: String = layers[i][0]
		if not _sfx.has(n) or (_sfx[n] as Array).is_empty(): continue
		var l: Array = _sfx[n]
		var v: Node = _ui_voices[(i + 1) % _ui_voices.size()]
		for u in _ui_voices:
			if not u.playing: v = u; break
		_start(v, n, l[randi() % l.size()], float(layers[i][1]), float(layers[i][2]))
		var tw := create_tween() # cut short: a scare, never a long wail
		tw.tween_interval(1.25)
		tw.tween_property(v, "volume_db", -50.0, 0.45)
		tw.tween_callback(v.stop)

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
	if _boss and (world.is_hell_end(world.floor_num) or world.biome_idx() == World.VOID): return "hellboss"
	if _boss: return "boss" if world.floor_num < 25 else ("boss2" if world.floor_num < 50 else ["boss3", "boss", "boss2"][int(world.floor_num / 5) % 3])
	return "safe" if world.is_safe else "b%d" % world.biome_idx()

func _tracks(theme: String) -> Array:
	match theme:
		"menu": return ["menu", "menu2"]
		"safe": return ["sanctuary", "sanctuary2"]
	if _biome_of(theme) >= 0: return BIOMES[_biome_of(theme)]
	return [theme]

# "b0".."b10" -> the biome, anything else -> -1
func _biome_of(theme: String) -> int:
	return int(theme.substr(1)) if theme.begins_with("b") and theme.substr(1).is_valid_int() else -1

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
	var biome := _biome_of(t) >= 0
	if t != _theme:
		_theme = t; _list = _tracks(t); _idx = (world.floor_num if _in_play else 0) % _list.size()
		# A new place greets you with its theme; back in a known place, the dungeon speaks first
		if biome and _biome_of(t) == _last_biome:
			_rest_t = randf_range(MUSIC_REST.x * 0.4, MUSIC_REST.y * 0.6); _hush()
		else:
			_rest_t = 0.0; _ask(_list[_idx])
		if biome: _last_biome = _biome_of(t)
	elif _rest_t > 0.0:
		_rest_t -= 0.25
		if _rest_t <= 0.0 and not _list.is_empty():
			_idx = (_idx + 1) % _list.size(); _ask(_list[_idx], true)
	elif _want == "" and not _list.is_empty():
		var p := _mus[_cur]
		var ending: bool = p.stream != null and not p.stream.loop and p.get_playback_position() > p.stream.get_length() - FADE - 0.4
		if _track != "" and (not p.playing or ending):
			if biome:
				_rest_t = randf_range(MUSIC_REST.x, MUSIC_REST.y); _hush()
			else:
				_idx = (_idx + 1) % _list.size()
				_ask(_list[_idx], true)

# The music fades away and leaves the dungeon alone
func _hush() -> void:
	_want = ""; _track = ""
	if _mus[_cur].playing: _cur = 1 - _cur

func music_on() -> bool:
	return _track != "" and _mus[_cur].playing

# ---------------------------------------------------------------- ambience

func _bed_wanted() -> Array:
	if not _in_play or world.is_safe: return ["", ""]
	var dark: bool = world.dark or world.mutator == "Darkness"
	return [BEDS[clampi(world.biome_idx(), 0, BEDS.size() - 1)], "dark" if dark else ""]

func _tick_beds(dt: float) -> void:
	if _beds.is_empty(): return
	var want := _bed_wanted()
	var fight := _boss or bool(world.reaper.get("on", false))
	for l in 2:
		var a: int = _bed_cur[l]
		var b: int = a + 1 if a % 2 == 0 else a - 1
		var cur := _bed_p[a]
		if want[l] != _bed_on[l]:
			_bed_on[l] = want[l]
			if want[l] != "" and _beds.has(want[l]):
				var s: AudioStreamOggVorbis = _beds[want[l]]
				_bed_cur[l] = b; cur = _bed_p[b]
				cur.stream = s; cur.volume_linear = 0.0
				cur.play(randf() * maxf(0.0, s.get_length() - 6.0))
			else:
				_bed_cur[l] = b; cur = _bed_p[b]; cur.stop()
		elif want[l] != "" and cur.playing and cur.stream and cur.get_playback_position() > cur.stream.get_length() - 3.0:
			_bed_cur[l] = b # the end melts into a new start
			_bed_p[b].stream = cur.stream; _bed_p[b].volume_linear = 0.0; _bed_p[b].play()
		var goal := (1.0 if l == 0 else 0.7) * (0.55 if music_on() else 1.0) * (0.4 if fight else 1.0)
		for k in [l * 2, l * 2 + 1]:
			var p := _bed_p[k]
			var g := goal if k == int(_bed_cur[l]) and _bed_on[l] != "" else 0.0
			p.volume_linear = move_toward(p.volume_linear, g, dt / 3.0)
			if g == 0.0 and p.playing and p.volume_linear <= 0.0: p.stop()

## Far away things: a drip, a moan, bones. In the dark they come more often.
func _tick_noises(dt: float) -> void:
	if world.is_safe or not bool(_me.get("alive", true)): return
	var mx := float(_me["x"]); var my := float(_me["y"])
	var dark: bool = world.dark or world.mutator == "Darkness"
	_noise_t -= dt
	if _noise_t <= 0.0:
		var vd: bool = world.biome_idx() == World.VOID
		_noise_t = randf_range(6.0, 14.0) * (0.35 if vd else (0.6 if dark else 1.0))
		var pool: Array = NOISES[clampi(world.biome_idx(), 0, NOISES.size() - 1)]
		var n: String = pool[randi() % pool.size()]
		if n == "x_laugh" and world.floor_num < 20: n = "x_ghost"
		var a := Vector2.from_angle(randf() * TAU) * randf_range(5.0, 10.0)
		# the Void slows every far sound down: recorded voices turned low and wrong
		at(n, mx + a.x, my + a.y, randf_range(-5.0, 0.0), randf_range(0.6, 0.75) if vd else randf_range(0.85, 1.05))
	# Something you cannot see moves close by
	_lurk_t -= dt
	if _lurk_t <= 0.0:
		_lurk_t = randf_range(4.0, 9.0)
		var near: Array = []
		for e in world.enemies:
			var x := float(e["x"]); var y := float(e["y"])
			if absf(x - mx) < 11.0 and absf(y - my) < 11.0 and not world.is_tile_visible(int(x), int(y)) and str(e["k"]) != "B": near.append(e)
		if not near.is_empty():
			var e: Dictionary = near[randi() % near.size()]
			at(_cry(str(e["k"])), float(e["x"]), float(e["y"]), -3.0, 0.8)
	# A boss somewhere on this floor lets itself be heard
	if world.boss_alive() and not _boss:
		_roar_t -= dt
		if _roar_t <= 0.0:
			_roar_t = randf_range(25.0, 45.0)
			var a := Vector2.from_angle(randf() * TAU) * 9.0
			at("x_dragon", mx + a.x, my + a.y, -2.0, 0.75)
	# Scared breath when life runs low
	_breath_t -= dt
	if _breath_t <= 0.0 and float(_me["hp"]) < float(_me["max_hp"]) * 0.3:
		_breath_t = randf_range(2.6, 3.6)
		play("x_breath", -4.0 if dark else -8.0)
	# Lit braziers crackle
	_fire_t -= dt
	if _fire_t <= 0.0:
		_fire_t = 1.6
		for q in world._lit:
			if absf(q.x + 0.5 - mx) < 4.0 and absf(q.y + 0.5 - my) < 4.0:
				at("x_fire", q.x + 0.5, q.y + 0.5, 0.0, randf_range(0.9, 1.1)); break

func _ask(track: String, again := false) -> void:
	if track == _track and not again: _want = ""; return
	_want = track
	if _cache.has(track): _track_loaded(track, _cache[track])
	else: WorkerThreadPool.add_task(_load_track.bind(_amb_zip if track.begins_with("d_") or track == "hellboss" else _zip, track))

func _track_loaded(track: String, s: AudioStreamOggVorbis) -> void:
	if s == null:
		if track == _want: # its pack is still coming
			_want = ""; _hush(); _rest_t = 10.0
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
	for k in _retries:
		if float(_retries[k]) < 0.0: continue
		_retries[k] = float(_retries[k]) - dt
		if float(_retries[k]) < 0.0 and _path_of(k) == "" and not _https.has(k): _download(k)
	for k in _https:
		var h: HTTPRequest = _https[k]
		if h.get_body_size() > 0:
			status = "Downloading %s: %d%%" % ["music and sounds" if k == "audio" else "the sounds of the dungeon", int(100.0 * h.get_downloaded_bytes() / h.get_body_size())]
	var playing: bool = main.screen == "PLAY" or (main.screen in ["HELP", "CATALOG"] and main.help_return == "PLAY")
	if playing and world.players.has(net.my_pid):
		_watch(dt)
	else:
		_in_play = false
	_watch_ui()
	_tick_music(dt)
	_tick_beds(dt)

func _watch_ui() -> void:
	var s := [main.screen, main.menu_idx, main.inv_open, main.map_open, main.talent_open, main.pause_open, main.bag.sel, main.skills.tab]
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
	_tick_noises(dt)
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
	if int(me.get("spell_n", 0)) > int(old.get("spell_n", 0)):
		var sp: Array = SPELL_SFX.get(Spells.of(str(me["cls"]))[int(me.get("spell_last", 0))][0], ["magic"])
		for k in sp.size(): at(sp[k], x, y, 2.0 if k == 0 else 0.0, 1.0)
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
	elif t == "FURY FULL!": at("draw", x, y, 4.0, 0.8); at("swing_big", x, y)
	elif t == "BACKSTAB!": at("slice", x, y)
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

func _cry(k: String) -> String:
	if World.VoidR.DEFS.has(k): return str(World.VoidR.DEFS[k]["cry"])
	return str(World.Deep.DEFS[k]["cry"]) if World.Deep.DEFS.has(k) else str(CRY.get(k, "beast"))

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
			at(_cry(k), x, y, -5.0, 1.08)
	for id in _foes:
		if near.has(id): continue
		var d: Array = _foes[id]
		if absf(d[0] - mx) > 10.0 or absf(d[1] - my) > 10.0: continue # walked away, not dead
		at(_cry(str(d[2])), d[0], d[1], 0.0, 0.88)
		if d[2] == "E": at("boom", d[0], d[1], -4.0)
		elif d[2] == "T": at("rocks", d[0], d[1])
	_foes = near
	if boss and not _boss: play("roar", 2.0); play("gong")
	elif _boss and not boss and not world.boss_alive() and _me["alive"]: _victory()
	_boss = boss
