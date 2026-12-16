extends SceneTree
# Picture of the main menu with the Return button (run through tests/iso.sh)
var main: Node2D; var f := 0
func _init() -> void:
	main = load("res://main.tscn").instantiate(); root.add_child(main)
func _process(_d: float) -> bool:
	f += 1
	if f == 3:
		main.net.start_solo(777, "Rogue", 2, "ENDLESS"); main.world.floor_num = 34
		SaveMgr.save_slot(2, main.world, main.net.my_pid); main.net.stop_session()
		main.last_game = {"kind": "solo", "slot": 2, "ip": "", "hid": "", "cid": "", "label": "Slot 2, Rogue LV 41, floor 34"}
		main.screen = "MENU"; main.queue_redraw()
	if f == 12:
		root.get_texture().get_image().save_png("/tmp/mrpg_return.png"); return true
	return false
