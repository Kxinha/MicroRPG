extends SceneTree
# 5.20.1: damage numbers travel once (while new, near a hero) and the guest animates them itself;
# hero and projectile numbers are rounded to 1/128 so the snapshot compresses.
var fails := 0
func _ok(c: bool, m: String) -> void:
	print("[PASS] " if c else "[FAIL] ", m)
	if not c: fails += 1

func _init() -> void:
	var h := World.new()
	h.players = {"1": {"x": 10.0, "y": 10.0, "alive": true}}
	h._spawn_float(11.0, 10.0, "123", "crit")
	h._spawn_float(90.0, 90.0, "far", "")
	h.tag_fx()
	var sent: Array = h._net_floats()
	_ok(sent.size() == 1 and str(sent[0][3]) == "123", "only the number near a hero goes (%d)" % sent.size())
	var g := World.new()
	g._net_floats_in(sent); g._net_floats_in(sent)
	_ok(g.floats.size() == 1 and str(g.floats[0]["col"]) == "crit", "the guest keeps it once even when it comes twice")
	var y0 := float(g.floats[0]["y"])
	_ok(g.tick_floats(0.1) and float(g.floats[0]["y"]) < y0, "the guest makes it rise")
	h.tick_floats(0.35)
	_ok(h._net_floats().is_empty(), "an old number is not sent again")
	g.tick_floats(1.0)
	_ok(g.floats.is_empty() and not g.tick_floats(0.1), "the guest lets it fade")
	var q := h._net_q({"x": 23.5452460173687, "t": 0.48333333, "k": "a", "n": 3})
	_ok(absf(float(q["x"]) - 23.545) < 0.004 and float(q["x"]) * 128.0 == roundf(float(q["x"]) * 128.0) and q["k"] == "a" and q["n"] is int, "floats are rounded to 1/128, the rest untouched")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)
