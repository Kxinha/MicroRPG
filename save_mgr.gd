class_name SaveMgr
extends RefCounted

const MAX_SLOTS := 3

static func slot_path(slot: int, base_dir: String = "user://") -> String:
	return "%ssave_slot_%d.json" % [base_dir, clampi(slot, 1, MAX_SLOTS)]

static func save_slot(slot: int, world: World, my_pid: String = "1", base_dir: String = "user://") -> bool:
	var data := world.to_dict()
	var meta := {"slot": slot, "floor": world.floor_num, "biome": world.biome_name(), "lv": 1, "cls": "Warrior", "gold": 0, "mode": world.mode, "won": world.won, "goal": world.shown_goal()}
	if world.players.has(my_pid):
		var p: Dictionary = world.players[my_pid]
		meta["lv"] = p.get("lv", 1)
		meta["cls"] = p.get("cls", "Warrior")
		meta["gold"] = p.get("gold", 0)
	var payload := {"meta": meta, "world": data}
	var f := FileAccess.open(slot_path(slot, base_dir), FileAccess.WRITE)
	if f == null:
		return false
	f.store_string(JSON.stringify(payload))
	f.close()
	return true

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
