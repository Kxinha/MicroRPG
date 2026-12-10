extends Node
## Boot: the first autoload, it runs before any other game script.
##
## MicroRPG updates in two ways (see docs/UPDATES.md):
##   * code updates: a small zip pack with the newest scripts, downloaded by
##     Updater into user://updates/ and mounted here over the code that is
##     built into the executable;
##   * builds: a new executable (a full release), only needed when the engine,
##     project.godot or this file change.
##
## This file is FROZEN per build. The copy inside the executable is the one that
## runs, because it mounts the pack, so edits here only reach players through a
## full release. Keep it small, keep it boring.

## Build number of the executable. tools/release.sh bumps it for releases that
## need a new executable; code updates never touch it.
const BUILD := 1
## Version of the game code built into the executable (tools/release.sh sets it).
const BASE_VERSION := "4.1.1"

const UPDATES_DIR := "user://updates/"
const STATE_FILE := "user://updates/state.json"
## A pack that crashes before the main menu this many times in a row is dropped.
const MAX_TRIES := 2

## Build of the running executable (BUILD as a property, for other scripts).
var build := BUILD
## Version of the code running now (the pack's or BASE_VERSION).
var version := BASE_VERSION
## Version of the mounted pack, "" when the built-in code runs.
var pack_version := ""
## Set when a broken pack was skipped at this start; the menu shows it.
var dropped := ""
## True for source runs (editor or `godot --path .`): no pack is ever mounted.
var from_source := false

func _init() -> void:
	from_source = OS.has_feature("editor")
	if from_source:
		# Source runs show the version the repo is at (the last published one).
		if FileAccess.file_exists("res://update/manifest.json"):
			var m: Variant = JSON.parse_string(FileAccess.get_file_as_string("res://update/manifest.json"))
			if m is Dictionary and m.get("version") is String:
				version = m["version"]
		return
	_remove_old_executable()
	var st := read_state()
	var pv := str(st.get("version", ""))
	if pv == "":
		return
	var file := UPDATES_DIR + str(st.get("file", ""))
	if compare(pv, BASE_VERSION) <= 0 or int(st.get("min_build", 1)) > BUILD:
		# The executable is already this new (a build update happened) or the
		# pack needs a newer executable: run the built-in code.
		return
	if int(st.get("tries", 0)) >= MAX_TRIES:
		dropped = "Update %s did not start, running %s." % [pv, BASE_VERSION]
		st["bad"] = pv
		st["version"] = ""
		write_state(st)
		return
	if not FileAccess.file_exists(file) or sha256_file(file) != str(st.get("sha256", "")):
		dropped = "Update %s is damaged, it will be downloaded again." % pv
		st["version"] = ""
		write_state(st)
		return
	st["tries"] = int(st.get("tries", 0)) + 1
	write_state(st)
	if ProjectSettings.load_resource_pack(ProjectSettings.globalize_path(file), true):
		version = pv
		pack_version = pv

func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	if "--version" in args:
		print("MicroRPG %s (build %d%s)" % [version, BUILD, ", update pack" if pack_version != "" else ""])
		get_tree().quit()

## Called by the main menu once it is on screen: the mounted pack works.
func started_ok() -> void:
	if pack_version == "":
		return
	var st := read_state()
	if int(st.get("tries", 0)) != 0:
		st["tries"] = 0
		write_state(st)

static func read_state() -> Dictionary:
	if not FileAccess.file_exists(STATE_FILE):
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(STATE_FILE))
	return parsed if parsed is Dictionary else {}

static func write_state(st: Dictionary) -> bool:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(UPDATES_DIR))
	var tmp := STATE_FILE + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		return false
	f.store_string(JSON.stringify(st, "  "))
	f.close()
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(tmp), ProjectSettings.globalize_path(STATE_FILE)) == OK

## -1, 0 or 1 for dotted versions ("4.10.0" > "4.9.2"). A leading "v" is ignored.
static func compare(a: String, b: String) -> int:
	var pa := a.trim_prefix("v").split(".")
	var pb := b.trim_prefix("v").split(".")
	for i in maxi(pa.size(), pb.size()):
		var x := int(pa[i]) if i < pa.size() else 0
		var y := int(pb[i]) if i < pb.size() else 0
		if x != y:
			return 1 if x > y else -1
	return 0

static func sha256_file(path: String) -> String:
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		return ""
	var ctx := HashingContext.new()
	ctx.start(HashingContext.HASH_SHA256)
	while not f.eof_reached():
		ctx.update(f.get_buffer(1 << 16))
	f.close()
	return ctx.finish().hex_encode()

## A build update renames the running executable to "<name>.old" (Windows and
## portable Linux copies); it can be deleted once the new one runs.
func _remove_old_executable() -> void:
	var old := OS.get_executable_path() + ".old"
	if FileAccess.file_exists(old):
		DirAccess.remove_absolute(old)
