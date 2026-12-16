extends SceneTree
# 5.23.0 volume sliders (run through tests/iso.sh): drags the Music bar with real mouse events in
# Options, turns the wheel over Sounds, then shows the pause menu bars.
var main: Node2D
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
	_run.call_deferred()

func _wait(s: float) -> void:
	var t0 := Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < int(s * 1000.0): await process_frame

func _shot(n: String) -> void:
	await process_frame; await process_frame
	root.get_texture().get_image().save_png("/tmp/mrpg_vol_%s.png" % n)

func _btn(at: Vector2, pressed: bool, idx := MOUSE_BUTTON_LEFT) -> void:
	var e := InputEventMouseButton.new(); e.position = at; e.button_index = idx; e.pressed = pressed
	main._unhandled_input(e)

func _move(at: Vector2) -> void:
	var e := InputEventMouseMotion.new(); e.position = at; e.button_mask = MOUSE_BUTTON_MASK_LEFT
	main._unhandled_input(e)

func _run() -> void:
	await _wait(0.3)
	main.upd.state = Updater.State.CURRENT
	main.audio.music_vol = 60; main.audio.sound_vol = 80
	main.screen = "OPTIONS"; main.queue_redraw()
	await _wait(0.4)
	var mr: Rect2 = main._vol_tracks["music"]
	_btn(mr.position + Vector2(mr.size.x * 0.2, 8), true)
	_move(mr.position + Vector2(mr.size.x * 0.33, 8))
	_move(mr.position + Vector2(mr.size.x * 0.452, 8))
	root.get_viewport().warp_mouse(mr.position + Vector2(mr.size.x * 0.452, 8))
	main.queue_redraw(); await _wait(0.3); await _shot("1_drag")
	_btn(mr.position + Vector2(mr.size.x * 0.452, 8), false)
	print("VOL music after drag ", main.audio.music_vol, " dragging ", main._vol_drag)
	var sr: Rect2 = main._vol_tracks["sound"]
	for i in 3: _btn(sr.get_center(), true, MOUSE_BUTTON_WHEEL_DOWN)
	print("VOL sound after 3 wheel down ", main.audio.sound_vol)
	_btn(sr.position + Vector2(-2, 8), true); _btn(sr.position + Vector2(-2, 8), false)
	print("VOL sound at left end ", main.audio.sound_vol)
	await _wait(0.3); await _shot("2_options")
	main.net.start_solo(779, "Mage", 2, "ENDLESS"); main._enter_play("test")
	main.audio.sound_vol = 35
	main.pause_open = true; main.queue_redraw()
	await _wait(0.6)
	print("VOL pause tracks ", main._vol_tracks.keys())
	await _shot("3_pause")
	quit()
