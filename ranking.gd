class_name Ranking
extends RefCounted

# Local leaderboard: top runs by depth (ascensions * 100 + best floor), then level, then kills.
# One entry per run id, so a run only ever improves its own line.

const MAX_ENTRIES := 10

static func path(base_dir: String = "user://") -> String:
	return base_dir + "ranking.json"

static func score(e: Dictionary) -> int:
	return int(e.get("asc", 0)) * 100 + int(e.get("floor", 1))

static func load_top(base_dir: String = "user://") -> Array:
	var p := path(base_dir)
	if not FileAccess.file_exists(p): return []
	var f := FileAccess.open(p, FileAccess.READ)
	if f == null: return []
	var parsed = JSON.parse_string(f.get_as_text())
	f.close()
	return parsed if typeof(parsed) == TYPE_ARRAY else []

static func submit(entry: Dictionary, base_dir: String = "user://") -> int:
	var top := load_top(base_dir)
	var found := false
	for i in top.size():
		if str(top[i].get("run", "")) == str(entry.get("run", "")):
			found = true
			var old: Dictionary = top[i]
			if score(entry) >= score(old):
				entry["date"] = old.get("date", Time.get_date_string_from_system())
				top[i] = entry
			else:
				old["kills"] = maxi(int(old.get("kills", 0)), int(entry.get("kills", 0)))
				old["lv"] = maxi(int(old.get("lv", 1)), int(entry.get("lv", 1)))
			break
	if not found:
		entry["date"] = Time.get_date_string_from_system()
		top.append(entry)
	top.sort_custom(func(a, b):
		if score(a) != score(b): return score(a) > score(b)
		if int(a.get("lv", 0)) != int(b.get("lv", 0)): return int(a.get("lv", 0)) > int(b.get("lv", 0))
		return int(a.get("kills", 0)) > int(b.get("kills", 0)))
	if top.size() > MAX_ENTRIES: top.resize(MAX_ENTRIES)
	var f := FileAccess.open(path(base_dir), FileAccess.WRITE)
	if f != null:
		f.store_string(JSON.stringify(top))
		f.close()
	for i in top.size():
		if str(top[i].get("run", "")) == str(entry.get("run", "")): return i + 1
	return -1

static func entry_for(world: World, pid: String) -> Dictionary:
	if not world.players.has(pid): return {}
	var p: Dictionary = world.players[pid]
	return {
		"run": "%d_%s_%s" % [world.map_seed, pid, str(p.get("cls", ""))],
		"name": str(p.get("name", "Hero")), "cls": str(p.get("cls", "")),
		"floor": world.floor_num, "lv": int(p.get("lv", 1)),
		"kills": int(p.get("kills", 0)), "bosses": int(p.get("boss_kills", 0)), "asc": int(p.get("asc", 0)), "mode": world.mode, "won": world.won
	}

static func clear(base_dir: String = "user://") -> void:
	var p := path(base_dir)
	if FileAccess.file_exists(p):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(p))
