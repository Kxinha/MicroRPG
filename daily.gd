extends RefCounted
## Daily Challenge on this PC: one map a day (UTC) for every player, solo.
## Only the first try of the day is ranked. A death ends that ranked try for good, even if a save is loaded again.

const FILE := "user://daily.json"

var date := ""      ## the day these numbers belong to
var tries := 0      ## runs started today
var best := 0       ## best floor of the ranked try
var best_t := 0.0   ## seconds it took to get there
var dead := false   ## the ranked try is over
var won := false    ## floor 30 was reached in the ranked try
var cls := ""       ## class of the ranked try
var file := FILE

func load_day(today: String) -> void:
	date = today; tries = 0; best = 0; best_t = 0.0; dead = false; won = false; cls = ""
	if not FileAccess.file_exists(file): return
	var d = JSON.parse_string(FileAccess.get_file_as_string(file))
	if not d is Dictionary or str(d.get("date", "")) != today: return
	tries = int(d.get("tries", 0)); best = int(d.get("best", 0)); best_t = float(d.get("best_t", 0.0))
	dead = bool(d.get("dead", false)); won = bool(d.get("won", false)); cls = str(d.get("cls", ""))

func save() -> bool:
	var tmp := file + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null: return false
	f.store_string(JSON.stringify({"date": date, "tries": tries, "best": best, "best_t": best_t, "dead": dead, "won": won, "cls": cls}))
	f.close()
	return DirAccess.rename_absolute(tmp, file) == OK

## A new run of today starts. True when it is the ranked one (the first)
func begin(today: String, hero_cls: String) -> bool:
	load_day(today)
	tries += 1
	var ranked := tries == 1
	if ranked: cls = hero_cls
	return save() and ranked

## True while the run in the world still counts for today's ranking
func ranked(w) -> bool:
	if w == null or w.mode != "DAILY" or w.daily_day == "": return false
	if date != w.daily_day: load_day(w.daily_day)
	return tries >= 1 and not dead and not won and bool(w.daily_ranked)

## Called every frame of a Daily run. Gives true when there is something new for the online board
func track(w, p: Dictionary) -> bool:
	if not ranked(w): return false
	var changed := false
	if w.floor_num > best:
		best = w.floor_num; best_t = w.time_s; changed = true
	if not p.get("alive", true):
		dead = true; changed = true
	if w.won:
		won = true; changed = true
	if changed: save()
	return changed

func forfeit(w) -> void:
	if ranked(w):
		dead = true
		save()

func status_text(today: String) -> String:
	if date != today: load_day(today)
	if tries == 0: return "Not tried yet today: your first run is the ranked one"
	if won: return "Beaten today on floor 30. Further runs are practice"
	if dead: return "Ranked run over on floor %d. Runs now are practice" % best
	return "Ranked run on floor %d, still alive" % best
