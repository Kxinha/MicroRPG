extends SceneTree
## Updater and Boot unit tests (no network). Run with user data in a temp dir:
##   XDG_DATA_HOME=/tmp/mrpg-data godot --headless --path . --script res://tests/test_updater.gd

const BootScript := preload("res://boot.gd")
var fails := 0

func _assert(cond: bool, msg: String) -> void:
	print("[PASS] " if cond else "[FAIL] ", msg)
	if not cond: fails += 1

func _init() -> void:
	print("=== MicroRPG updater tests ===")
	test_compare()
	test_manifest_validation()
	test_asset_names_match_release_script()
	test_install_kind()
	test_sha256_and_state()
	test_committed_manifest()
	test_blocks_play()
	test_same_script_mode()
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails else 0)

func test_compare() -> void:
	_assert(BootScript.compare("4.1.0", "4.0.9") == 1, "4.1.0 > 4.0.9")
	_assert(BootScript.compare("4.10.0", "4.9.9") == 1, "4.10.0 > 4.9.9 (numbers, not text)")
	_assert(BootScript.compare("4.1", "4.1.0") == 0, "4.1 == 4.1.0")
	_assert(BootScript.compare("v4.2.0", "4.2.0") == 0, "leading v ignored")
	_assert(BootScript.compare("4.1.0", "4.1.1") == -1, "4.1.0 < 4.1.1")

func _sample() -> Dictionary:
	var sha := "a".repeat(64)
	return {"version": "4.1.1", "min_build": 1.0, "notes": ["x"],
		"pack": {"file": "MicroRPG-4.1.1.zip", "sha256": sha, "size": 100.0},
		"release": {"version": "4.1.0", "assets": {"MicroRPG-4.1.0-x86_64.AppImage": sha}}}

func test_manifest_validation() -> void:
	_assert(Updater.valid_manifest(_sample()), "a well formed manifest is accepted")
	var m := _sample(); m["pack"]["file"] = "../../evil.zip"
	_assert(not Updater.valid_manifest(m), "pack file with ../ is refused")
	m = _sample(); m["pack"]["file"] = "dir/x.zip"
	_assert(not Updater.valid_manifest(m), "pack file with a folder is refused")
	m = _sample(); m["pack"]["sha256"] = "1234"
	_assert(not Updater.valid_manifest(m), "short sha256 is refused")
	m = _sample(); m["version"] = "4.1.1-beta"
	_assert(not Updater.valid_manifest(m), "non numeric version is refused")
	m = _sample(); m["release"]["assets"] = {"a/b.deb": "a".repeat(64)}
	_assert(not Updater.valid_manifest(m), "release asset with a folder is refused")
	m = _sample(); m.erase("min_build")
	_assert(not Updater.valid_manifest(m), "missing min_build is refused")
	_assert(not Updater.valid_manifest([1, 2]), "a JSON array is refused")

func test_asset_names_match_release_script() -> void:
	var script := FileAccess.get_file_as_string("res://tools/release.sh")
	for k in ["appimage", "arch", "deb", "rpm", "windows", "windows32", "portable"]:
		var n := Updater.asset_name(k, "9.9.9")
		var pattern := n.replace("9.9.9", "$version").replace("${version}", "$version")
		var found := script.find(pattern) >= 0 or script.find(n.replace("9.9.9", "${version}")) >= 0
		_assert(found, "release.sh builds %s (%s)" % [n, k])

func test_install_kind() -> void:
	OS.set_environment("APPIMAGE", "/tmp/fake.AppImage")
	_assert(Updater.install_kind() == "appimage", "APPIMAGE set -> appimage")
	OS.unset_environment("APPIMAGE")
	_assert(Updater.install_kind() == "portable", "plain executable -> portable")

func test_sha256_and_state() -> void:
	var f := FileAccess.open("user://sha_test.txt", FileAccess.WRITE)
	f.store_string("abc"); f.close()
	_assert(BootScript.sha256_file("user://sha_test.txt") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256 of abc")
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://sha_test.txt"))
	_assert(OS.get_user_data_dir().begins_with("/tmp/"), "tests run with user data in /tmp (XDG_DATA_HOME)")
	if not OS.get_user_data_dir().begins_with("/tmp/"): return
	var st := {"version": "4.1.1", "file": "MicroRPG-4.1.1.zip", "sha256": "a".repeat(64), "tries": 0}
	_assert(BootScript.write_state(st), "state.json written")
	_assert(BootScript.read_state().get("version") == "4.1.1", "state.json read back")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(BootScript.STATE_FILE))
	_assert(BootScript.read_state().is_empty(), "no state.json -> empty state")

# update/manifest.json in the repo is what every player downloads: it must pass
# the game's own validation and name a pack that exists with that sha256.
func test_committed_manifest() -> void:
	var path := "res://update/manifest.json"
	if not FileAccess.file_exists(path):
		print("[SKIP] no update/manifest.json yet")
		return
	var m: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	_assert(Updater.valid_manifest(m), "update/manifest.json passes the game's validation")
	if not Updater.valid_manifest(m): return
	var pack := "res://update/" + str(m["pack"]["file"])
	_assert(FileAccess.file_exists(pack), "the pack it names exists")
	_assert(BootScript.sha256_file(pack) == str(m["pack"]["sha256"]), "the pack sha256 matches")
	for k in ["appimage", "arch", "deb", "rpm", "windows", "windows32", "portable"]:
		# The 32 bit Windows zip exists from build 2 (5.4.1) on.
		if k == "windows32" and int(m["release"].get("build", 1)) < 2: continue
		var n := Updater.asset_name(k, str(m["release"]["version"]))
		_assert(m["release"]["assets"].has(n), "release lists " + n)

func test_blocks_play() -> void:
	var u := Updater.new()
	var S := Updater.State
	var blocking := {S.OFF: false, S.CURRENT: false, S.OFFLINE: false, S.CHECKING: true, S.NEEDED: true,
		S.DOWNLOADING: true, S.INSTALLING: true, S.RESTARTING: true, S.FAILED: true}
	for s in blocking:
		u.state = s
		_assert(u.blocks_play() == blocking[s], "state %s blocks play: %s" % [S.keys()[s], blocking[s]])
	u.free()

# A pack only replaces scripts stored the same way as in the executable
# (see export_presets.cfg), so every preset must use one script_export_mode.
func test_same_script_mode() -> void:
	var cfg := ConfigFile.new()
	_assert(cfg.load("res://export_presets.cfg") == OK, "export_presets.cfg loads")
	var modes := {}
	for sec in cfg.get_sections():
		if cfg.has_section_key(sec, "script_export_mode"):
			modes[cfg.get_value(sec, "name", sec)] = cfg.get_value(sec, "script_export_mode")
	_assert(modes.size() == 4, "4 presets declare script_export_mode (%s)" % [modes])
	_assert(modes.values().all(func(v): return v == modes.values()[0]), "all presets use the same script_export_mode")
