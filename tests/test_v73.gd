extends SceneTree
# 5.23.0 mouse volume sliders: 5% steps for the bar, the wheel and left/right; the key still jumps 20.
const GameAudio := preload("res://game_audio.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	var a = GameAudio.new()
	a.set_vol("music", 47); _assert(a.music_vol == 45, "the bar snaps to 5%% steps (47 to %d)" % a.music_vol)
	a.set_vol("music", 48); _assert(a.music_vol == 50, "48 snaps to 50")
	a.set_vol("sound", 130); _assert(a.sound_vol == 100, "never above 100")
	a.set_vol("sound", -9); _assert(a.sound_vol == 0, "never below 0, 0 is OFF")
	a.set_vol("music", 60)
	a.change("music", 1); _assert(a.music_vol == 65, "right adds 5")
	a.change("music", -1); a.change("music", -1); _assert(a.music_vol == 55, "left takes 5")
	a.set_vol("music", 95); a.change("music"); _assert(a.music_vol == 100, "the key jumps 20 but stops at 100")
	a.change("music"); _assert(a.music_vol == 0, "and after 100 wraps to OFF")
	if a is Node: a.free()
	var src := FileAccess.get_file_as_string("res://main.gd")
	_assert(src.contains("func _vol_slider(") and src.contains("if _vol_input(ev): return"), "the sliders take the mouse first")
	_assert(src.count("_vol_row(br,") == 2, "both the Options screen and the pause menu have the bars")
	_assert(src.contains("MOUSE_BUTTON_WHEEL_UP else -5"), "the wheel over a bar moves 5%")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)
