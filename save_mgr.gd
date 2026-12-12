class_name SaveMgr
extends RefCounted

const MAX_SLOTS := 3
const DAILY_SLOT := 0

static func slot_path(slot: int, base_dir: String = "user://") -> String:
	if slot == DAILY_SLOT: return base_dir + "save_daily.json"
	return "%ssave_slot_%d.json" % [base_dir, clampi(slot, 1, MAX_SLOTS)]

static func save_slot(slot: int, world: World, my_pid: String = "1", base_dir: String = "user://") -> bool:
	var data := world.to_dict()
	var meta := {"slot": slot, "floor": world.floor_num, "biome": world.biome_name(), "lv": 1, "cls": "Warrior", "gold": 0, "mode": world.mode, "won": world.won, "goal": world.shown_goal(), "day": world.daily_day}
	if world.players.has(my_pid):
		var p: Dictionary = world.players[my_pid]
		meta["lv"] = p.get("lv", 1)
		meta["cls"] = p.get("cls", "Warrior")
		meta["gold"] = p.get("gold", 0)
	var payload := {"meta": meta, "world": data}
	var path := slot_path(slot, base_dir)
	var tmp := path + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		return false
	f.store_string(JSON.stringify(payload))
	f.close()
	return DirAccess.rename_absolute(tmp, path) == OK

static func load_slot(slot: int, world: World, base_dir: String = "user://") -> bool:
	var path := slot_path(slot, base_dir)
	if not FileAccess.file_exists(path):
		return false
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		return false
	var parsed = JSON.parse_string(f.get_as_text())
	f.close()
	if typeof(parsed) != TYPE_DICTIONARY or not parsed.has("world"):
		return false
	world.from_dict(parsed["world"])
	return true

static func get_slot_meta(slot: int, base_dir: String = "user://") -> Dictionary:
	var path := slot_path(slot, base_dir)
	if not FileAccess.file_exists(path):
		return {}
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		return {}
	var parsed = JSON.parse_string(f.get_as_text())
	f.close()
	if typeof(parsed) == TYPE_DICTIONARY and parsed.has("meta"):
		return parsed["meta"]
	return {}

static func delete_slot(slot: int, base_dir: String = "user://") -> void:
	var path := slot_path(slot, base_dir)
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))

# Multiplayer saves: the world, the host's hero and the roster of every friend's hero
# (roster[hid] = {owner, name, fl, p}). Kept apart from the solo slots.
static func mp_path(slot: int, base_dir: String = "user://") -> String:
	return "%ssave_mp_%d.json" % [base_dir, clampi(slot, 1, MAX_SLOTS)]

static func save_mp(slot: int, world: World, host_pid: String, roster: Dictionary, base_dir: String = "user://") -> bool:
	var data := world.to_dict()
	data["p"] = {host_pid: world.players[host_pid]} # guests live in the roster, not in the world
	var p: Dictionary = world.players[host_pid]
	var friends: Array = []
	for h in roster.keys():
		var q: Dictionary = roster[h]["p"]
		friends.append([str(q.get("name", "?")), str(q.get("cls", "Warrior")), int(q.get("lv", 1))])
	friends.sort_custom(func(a, b): return a[2] > b[2])
	var meta := {"slot": slot, "floor": world.floor_num, "biome": world.biome_name(), "lv": int(p.get("lv", 1)), "cls": str(p.get("cls", "Warrior")), "gold": int(p.get("gold", 0)), "name": str(p.get("name", "Host")), "mode": world.mode, "won": world.won, "goal": world.shown_goal(), "friends": friends}
	var tmp := mp_path(slot, base_dir) + ".tmp" # a crash while writing never eats the old save
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null: return false
	f.store_string(JSON.stringify({"meta": meta, "world": data, "roster": roster}))
	f.close()
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(tmp), ProjectSettings.globalize_path(mp_path(slot, base_dir))) == OK

## {meta, world, roster} or {} when the slot is empty or broken
static func read_mp(slot: int, base_dir: String = "user://") -> Dictionary:
	var path := mp_path(slot, base_dir)
	if not FileAccess.file_exists(path): return {}
	var parsed = JSON.parse_string(FileAccess.get_file_as_string(path))
	if typeof(parsed) != TYPE_DICTIONARY or typeof(parsed.get("world")) != TYPE_DICTIONARY: return {}
	if typeof(parsed.get("roster")) != TYPE_DICTIONARY: parsed["roster"] = {}
	for h in parsed["roster"].keys(): # a hand edited or broken hero is left out, not a crash
		var e = parsed["roster"][h]
		if typeof(e) != TYPE_DICTIONARY or typeof(e.get("p")) != TYPE_DICTIONARY: parsed["roster"].erase(h)
	return parsed

static func get_mp_meta(slot: int, base_dir: String = "user://") -> Dictionary:
	var d := read_mp(slot, base_dir)
	return d.get("meta", {}) if d.get("meta", {}) is Dictionary else {}

static func delete_mp(slot: int, base_dir: String = "user://") -> void:
	var path := mp_path(slot, base_dir)
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
