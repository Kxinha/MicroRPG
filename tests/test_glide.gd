extends SceneTree
# Guest glide: a snapshot moves the drawn spot over GLIDE_S, a far jump snaps
func _init() -> void:
	var w := World.new()
	w.players = {"1": {"x": 10.0, "y": 10.0}}
	w.enemies = [{"id": 5, "x": 3.0, "y": 3.0}]
	w._glide_from(w.players, {"1": {"x": 10.5, "y": 10.0}})
	var np := {"1": {"x": 10.5, "y": 10.0}}
	w._glide_from(w.players, np); w.players = np
	var e2 := {"id": 5, "x": 3.0, "y": 3.5}; w._glide_one(w.enemies[0], e2); w.enemies = [e2]
	var ok := true
	ok = ok and is_equal_approx(float(w.players["1"]["x"]), 10.0)
	w.glide(0.025)
	ok = ok and is_equal_approx(float(w.players["1"]["x"]), 10.25) and is_equal_approx(float(w.enemies[0]["y"]), 3.25)
	w.glide(0.05)
	ok = ok and is_equal_approx(float(w.players["1"]["x"]), 10.5) and not w.players["1"].has("tx")
	ok = ok and not w.glide(0.016)
	var far := {"1": {"x": 30.0, "y": 10.0}}; w._glide_from(w.players, far)
	ok = ok and is_equal_approx(float(far["1"]["x"]), 30.0)
	print("GLIDE ", "OK" if ok else "FAIL")
	quit(0 if ok else 1)
