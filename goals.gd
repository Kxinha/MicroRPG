extends RefCounted
# Run Goals (5.14.0): every run rolls three goals from its seed, the same for the whole party. Each
# goal met pays this PC a Soul Ember, all three pay two more. Every goal ever met makes the next ones
# a little harder (rank), so there is always one more set to chase. Kept in user://goals.json
# ({seed, ids, need, done, total}); checked once a second against the hero being played, like the
# achievements, so guests earn them on their own PC too.
const FILE := "user://goals.json"
const COL := Color(0.55, 0.85, 1.0)
const BONUS := 2

## id: [text with %d, base need, extra need per rank (float), most]
const POOL := {
	"kills": ["Slay %d enemies", 400, 120.0, 20000],
	"boss": ["Slay %d bosses", 3, 0.8, 200],
	"bounty": ["Finish %d bounties", 3, 0.5, 100],
	"heat": ["Reach Heat %d", 3, 0.4, 27],
	"floor": ["Reach floor %d", 25, 6.0, 2000],
	"gamble": ["Wager %d times at the Gambler", 3, 0.5, 60],
	"nemesis": ["Slay %d nemeses", 1, 0.25, 20],
	"gems": ["Find %d gems", 4, 0.8, 150],
	"pylons": ["Use %d pylons", 3, 0.5, 80],
	"pacts": ["Seal %d pacts", 2, 0.4, 40],
	"level": ["Reach level %d", 25, 4.0, 2000],
}
const KEYS := ["kills", "boss", "bounty", "heat", "floor", "gamble", "nemesis", "gems", "pylons", "pacts", "level"]

var m
var path := FILE
var cur := {} ## {seed, ids, need, done}
var total := 0 ## goals met on this PC, ever
var _t := 0.0

func _init(main, p := FILE) -> void:
	m = main; path = p
	var d = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	if d is Dictionary:
		total = int(d.get("total", 0))
		if d.get("cur", null) is Dictionary: cur = d["cur"]

func save() -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f: f.store_string(JSON.stringify({"total": total, "cur": cur}))

static func rank_of(total_met: int) -> int:
	return int(total_met / 3)

static func need_of(id: String, rank: int) -> int:
	var d: Array = POOL[id]
	return mini(int(d[3]), int(d[1]) + int(floor(float(d[2]) * rank)))

## Three different goals for a run, from its seed and the rank of this PC
static func roll(seed_val: int, rank: int) -> Dictionary:
	var lr := RandomNumberGenerator.new()
	lr.seed = seed_val * 92821 + 17
	var pool := KEYS.duplicate()
	var ids := []
	for i in 3:
		var k: String = pool[lr.randi() % pool.size()]
		pool.erase(k); ids.append(k)
	return {"seed": seed_val, "ids": ids, "need": ids.map(func(k): return need_of(k, rank)), "done": [false, false, false]}

## How far the hero is on a goal
static func progress(id: String, w, p: Dictionary) -> int:
	match id:
		"kills": return int(p.get("kills", 0))
		"boss": return int(p.get("boss_kills", 0))
		"bounty": return w.stat(p, "bounties")
		"heat": return w.Curses.heat(w)
		"floor": return int(w.floor_num)
		"gamble": return w.stat(p, "gamble")
		"nemesis": return w.stat(p, "nemesis")
		"gems": return w.stat(p, "gems")
		"pylons": return w.stat(p, "pylons")
		"pacts": return w.stat(p, "pacts")
		"level": return int(p.get("lv", 1))
	return 0

static func text(id: String, need: int) -> String:
	return str(POOL[id][0]) % need

## The goals of the run being played, rolled when a new run shows up
func sync(seed_val: int) -> void:
	if int(cur.get("seed", -1)) == seed_val and cur.get("ids", []) is Array and cur["ids"].size() == 3: return
	cur = roll(seed_val, rank_of(total))
	save()

## Once a second while playing; returns the embers paid this time (for tests)
func check(dt: float) -> int:
	_t += dt
	if _t < 1.0: return 0
	_t = 0.0
	var w = m.world
	if not w.players.has(m.net.my_pid) or w.mode == "DAILY": return 0
	sync(int(w.map_seed))
	var p: Dictionary = w.players[m.net.my_pid]
	var paid := 0
	for i in 3:
		if cur["done"][i]: continue
		if progress(str(cur["ids"][i]), w, p) >= int(cur["need"][i]):
			cur["done"][i] = true
			total += 1; paid += 1
			m.et.add(1, "Run goal: " + text(str(cur["ids"][i]), int(cur["need"][i])), "goal")
	if paid > 0:
		if not false in cur["done"]:
			paid += BONUS
			m.et.add(BONUS, "All three run goals", "goal")
		save()
	return paid

## The goals in a small box (drawn in sanctuaries and on the pause screen)
func draw_box(pos: Vector2) -> void:
	var w = m.world
	if cur.is_empty() or w.mode == "DAILY" or not w.players.has(m.net.my_pid): return
	var p: Dictionary = w.players[m.net.my_pid]
	var r := Rect2(pos, Vector2(300, 82))
	m._box(r, Color(0.03, 0.05, 0.08, 0.88), COL, 8)
	m._t(r.position + Vector2(10, 16), "RUN GOALS  rank %d" % rank_of(total), 11, COL)
	m._t(r.position + Vector2(0, 16), "+1 Soul Ember each, +%d all  " % BONUS, 10, m.UI_DIM, r.size.x - 8, 2)
	for i in 3:
		var id := str(cur["ids"][i]); var need := int(cur["need"][i])
		var done: bool = cur["done"][i]
		var have := mini(need, progress(id, w, p))
		var line := ("✔ " if done else "") + text(id, need) + ("" if done else "  %d/%d" % [have, need])
		m._t(r.position + Vector2(12, 36 + i * 16), line, 11, m.UI_GREEN if done else m.UI_TEXT, r.size.x - 20)
