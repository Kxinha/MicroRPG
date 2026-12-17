class_name Updater
extends Node
## Finds and installs MicroRPG updates from GitHub and GitLab.
##
##   check()    reads update/manifest.json from both forges and keeps the newest.
##   install()  code update: downloads the pack zip named in the manifest, checks
##              its sha256, records it in user://updates/state.json and restarts
##              (Boot mounts the pack before the game loads).
##              build update (manifest.min_build > Boot.BUILD): downloads the
##              release file for this kind of install (AppImage, pacman, deb,
##              rpm, Windows zip, Linux zip), checks its sha256, installs it
##              (pkexec + the package manager for packages) and restarts.
##
## While an update is pending blocks_play() is true and the menu only offers
## "Update now" and "Quit". Full design: docs/UPDATES.md.

signal changed

## boot.gd as a script (static helpers and paths). The Boot autoload is the
## running instance of it; preload returns the same, already loaded script.
const BootScript := preload("res://boot.gd")
## HTTPS with the shipped root list when the system's fails (fresh Windows).
const Https := preload("res://https.gd")

enum State { OFF, CHECKING, CURRENT, OFFLINE, NEEDED, DOWNLOADING, INSTALLING, RESTARTING, FAILED }

const MIRRORS := [
	{"name": "GitHub", "raw": "https://raw.githubusercontent.com/Kxinha/MicroRPG/main/",
		"release": "https://github.com/Kxinha/MicroRPG/releases/download/v{v}/"},
	{"name": "GitLab", "raw": "https://gitlab.com/kxinha/MicroRPG/-/raw/main/",
		"release": "https://gitlab.com/kxinha/MicroRPG/-/releases/v{v}/downloads/"},
]
const MANIFEST := "update/manifest.json"
const CHECK_TIMEOUT := 10.0
## A download that receives nothing for this long moves on to the next forge.
const STALL_SECONDS := 30.0
## Seconds between silent checks while the game runs.
const RECHECK_SECONDS := 15.0 * 60.0

var state := State.OFF
var manifest := {}        ## newest manifest found by the last check
var source := -1          ## index in mirrors() of the forge that had it
var kind := ""            ## "pack" (code update) or "build" (new executable)
var error := ""           ## why the last download or install failed
var note := ""            ## one quiet line for the menu (offline, skipped update)
var from_name := ""       ## forge used by the running download
var done_bytes := 0
var total_bytes := 0
var last_check := -1.0    ## seconds (ticks) of the last finished check

var _results := {}        # mirror index -> manifest Dictionary or error String
var _reqs: Array[HTTPRequest] = []
var _dl: HTTPRequest
var _dl_urls: Array = []
var _dl_file := ""
var _dl_sha := ""
var _dl_done := Callable()
var _dl_seen := 0
var _dl_still := 0.0
var _proc := -1
var _proc_done := Callable()
# Taken at start: once a build update replaced the file, Linux reports the
# running one as "<path> (deleted)".
var _exe_path := OS.get_executable_path().trim_suffix(" (deleted)")

# ---------------------------------------------------------------- queries

static func mirrors() -> Array:
	var o := OS.get_environment("MICRORPG_UPDATE_URL")
	if o != "":
		o = o if o.ends_with("/") else o + "/"
		return [{"name": "test server", "raw": o, "release": o + "releases/v{v}/"}]
	return MIRRORS

func _boot() -> Node:
	return get_node_or_null("/root/Boot")

## Version of the code running now ("dev" without the Boot autoload).
func current_version() -> String:
	var b := _boot()
	return str(b.version) if b else "dev"

func current_build() -> int:
	var b := _boot()
	return int(b.build) if b else 0

## Source runs never check, unless MICRORPG_UPDATE_URL points at a test server.
func enabled() -> bool:
	var b := _boot()
	if b == null:
		return false
	return not b.from_source or OS.get_environment("MICRORPG_UPDATE_URL") != ""

## True while the player must not start or join a run.
func blocks_play() -> bool:
	return state in [State.CHECKING, State.NEEDED, State.DOWNLOADING, State.INSTALLING, State.RESTARTING, State.FAILED]

func new_version() -> String:
	if kind == "build":
		return str(manifest.get("release", {}).get("version", manifest.get("version", "")))
	return str(manifest.get("version", ""))

## Download size in bytes of the pending update (0 when unknown).
func download_size() -> int:
	if kind == "pack":
		return int(manifest.get("pack", {}).get("size", 0))
	var sizes: Dictionary = manifest.get("release", {}).get("sizes", {})
	return int(sizes.get(asset_name(install_kind(), new_version()), 0))

## How this copy of MicroRPG was installed, which decides how a build update installs.
static func install_kind() -> String:
	if OS.get_name() == "Windows":
		# 32 bit Windows (old PCs) gets its own executable from the release.
		return "windows32" if OS.has_feature("x86_32") else "windows"
	if OS.get_environment("APPIMAGE") != "":
		return "appimage"
	# Linux packages put a one word marker next to the executable (packaging/).
	var mark := OS.get_executable_path().get_base_dir().path_join("install-kind")
	if FileAccess.file_exists(mark):
		var k := FileAccess.get_file_as_string(mark).strip_edges()
		if k in ["arch", "deb", "rpm"]:
			return k
	return "portable"

## Release file for a kind of install. tools/release.sh creates the same names.
static func asset_name(k: String, v: String) -> String:
	match k:
		"appimage": return "MicroRPG-%s-x86_64.AppImage" % v
		"arch": return "microrpg-%s-1-x86_64.pkg.tar.zst" % v
		"deb": return "microrpg_%s-1_amd64.deb" % v
		"rpm": return "microrpg-%s-1.x86_64.rpm" % v
		"windows": return "MicroRPG-%s-windows-x86_64.zip" % v
		"windows32": return "MicroRPG-%s-windows-x86_32.zip" % v
	return "MicroRPG-%s-linux-x86_64.zip" % v

## A manifest is only trusted when every field has the expected shape.
static func valid_manifest(m: Variant) -> bool:
	if not (m is Dictionary) or not _is_version(m.get("version")):
		return false
	if not (m.get("min_build") is float or m.get("min_build") is int):
		return false
	var p: Variant = m.get("pack")
	if not (p is Dictionary) or not _safe_name(p.get("file")) or not _is_sha(p.get("sha256")):
		return false
	var r: Variant = m.get("release")
	if not (r is Dictionary) or not _is_version(r.get("version")) or not (r.get("assets") is Dictionary):
		return false
	for k in r["assets"]:
		if not _safe_name(k) or not _is_sha(r["assets"][k]):
			return false
	return true

static func _is_version(v: Variant) -> bool:
	if not (v is String) or v == "":
		return false
	for part in v.split("."):
		if not part.is_valid_int() or int(part) < 0:
			return false
	return true

static func _is_sha(v: Variant) -> bool:
	return v is String and v.length() == 64 and v.is_valid_hex_number()

static func _safe_name(v: Variant) -> bool:
	return v is String and v != "" and not ("/" in v or "\\" in v or ".." in v)

# ---------------------------------------------------------------- check

## Looks for updates. silent keeps the current state on screen until the answer
## arrives (used for re-checks while playing).
func check(silent := false) -> void:
	if not enabled():
		state = State.OFF
		changed.emit()
		return
	if not _reqs.is_empty() or state in [State.DOWNLOADING, State.INSTALLING, State.RESTARTING]:
		return
	if not silent:
		state = State.CHECKING
	_results.clear()
	for i in mirrors().size():
		_request_manifest(i)
	changed.emit()
	_check_finished()

func _request_manifest(i: int, shipped_roots := false) -> void:
	var r := HTTPRequest.new()
	r.timeout = CHECK_TIMEOUT
	add_child(r)
	_reqs.append(r)
	Https.setup(r, shipped_roots)
	r.request_completed.connect(_on_manifest.bind(i, r))
	# The query string asks the raw CDNs for a fresh copy.
	var url := "%s%s?t=%d" % [mirrors()[i]["raw"], MANIFEST, int(Time.get_unix_time_from_system())]
	var err := r.request(url, _headers())
	if err != OK:
		_results[i] = "request error %d" % err

func _headers() -> PackedStringArray:
	return PackedStringArray(["User-Agent: MicroRPG/%s" % current_version(), "Cache-Control: no-cache"])

func _on_manifest(result: int, code: int, _h: PackedStringArray, body: PackedByteArray, i: int, r: HTTPRequest = null) -> void:
	if Https.retry(result, r):
		_request_manifest(i, true) # this PC lacks the root: again with the shipped list
		return
	if result != HTTPRequest.RESULT_SUCCESS:
		_results[i] = _result_text(result)
	elif code != 200:
		_results[i] = "HTTP %d" % code
	else:
		var m: Variant = JSON.parse_string(body.get_string_from_utf8())
		_results[i] = m if valid_manifest(m) else "unreadable manifest"
	_check_finished()

func _check_finished() -> void:
	var ms := mirrors()
	if _results.size() < ms.size():
		return
	for r in _reqs:
		r.queue_free()
	_reqs.clear()
	last_check = Time.get_ticks_msec() / 1000.0
	var best := -1
	var errors := []
	for i in ms.size():
		var res: Variant = _results[i]
		if res is Dictionary:
			if best < 0 or BootScript.compare(str(res["version"]), str(_results[best]["version"])) > 0:
				best = i
		else:
			errors.append("%s: %s" % [ms[i]["name"], res])
	# Remember a verified requirement across restarts and stale/offline mirrors.
	var pending_path := BootScript.UPDATES_DIR + "pending.json"
	var cached: Variant = null
	if FileAccess.file_exists(pending_path):
		cached = JSON.parse_string(FileAccess.get_file_as_string(pending_path))
	var use_cache := valid_manifest(cached) and (best < 0 or BootScript.compare(str(cached["version"]), str(_results[best]["version"])) > 0)
	if use_cache and (BootScript.compare(str(cached["version"]), current_version()) > 0 or int(cached["min_build"]) > current_build()):
		manifest = cached
		source = 0
	elif best >= 0:
		manifest = _results[best]
		source = best
	else:
		state = State.OFFLINE
		note = "Could not check for updates (%s)." % ", ".join(errors)
		changed.emit()
		return
	note = ""
	var b := _boot()
	var running := current_version()
	if int(manifest["min_build"]) > current_build():
		kind = "build"
		state = State.NEEDED
		# The same release was installed a moment ago and this is still too old:
		# installing it again would loop, so say it instead.
		var tried: Dictionary = BootScript.read_state().get("build_try", {})
		if str(tried.get("release", "")) == new_version() and Time.get_unix_time_from_system() - float(tried.get("at", 0)) < 600.0:
			error = "Build %s was installed but this copy is still build %d. Install it by hand from the releases page." % [new_version(), current_build()]
			state = State.FAILED
	elif BootScript.compare(str(manifest["version"]), running) > 0:
		kind = "pack"
		state = State.NEEDED
		if str(BootScript.read_state().get("bad", "")) == str(manifest["version"]):
			error = "This update failed to start. Retry the installation or restart later to check for a newer version."
			state = State.FAILED
	else:
		state = State.CURRENT
	if blocks_play() and not use_cache:
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(BootScript.UPDATES_DIR))
		var pending := FileAccess.open(pending_path + ".tmp", FileAccess.WRITE)
		if pending:
			pending.store_string(JSON.stringify(manifest))
			pending.close()
			DirAccess.rename_absolute(pending_path + ".tmp", pending_path)
	elif state == State.CURRENT and FileAccess.file_exists(pending_path):
		DirAccess.remove_absolute(pending_path)
	if b and b.dropped != "" and note == "":
		note = b.dropped
	changed.emit()

## The menu calls this when it opens; checks again when the last answer is old.
func check_if_stale() -> void:
	if state in [State.CURRENT, State.OFFLINE] and Time.get_ticks_msec() / 1000.0 - last_check > RECHECK_SECONDS:
		check()

# ---------------------------------------------------------------- install

func install() -> void:
	if state != State.NEEDED and state != State.FAILED:
		return
	error = ""
	if kind == "pack":
		_install_pack()
	else:
		_install_build()

## Forge that answered the check first, then the others.
func _order() -> Array:
	var o := [maxi(source, 0)]
	for i in mirrors().size():
		if i not in o:
			o.append(i)
	return o

func _install_pack() -> void:
	var p: Dictionary = manifest["pack"]
	var urls := []
	for i in _order():
		urls.append(str(mirrors()[i]["raw"]) + "update/" + str(p["file"]))
	_download(urls, BootScript.UPDATES_DIR + str(p["file"]), str(p["sha256"]), int(p.get("size", 0)), _pack_ready)

func _pack_ready(path: String) -> void:
	var p: Dictionary = manifest["pack"]
	var st := {
		"version": str(manifest["version"]), "file": str(p["file"]), "sha256": str(p["sha256"]),
		"min_build": int(manifest["min_build"]), "tries": 0,
		"installed": Time.get_datetime_string_from_system(true),
	}
	if not BootScript.write_state(st):
		_fail("Could not write %s." % ProjectSettings.globalize_path(BootScript.STATE_FILE))
		return
	_remove_files_except(BootScript.UPDATES_DIR, ["state.json", path.get_file()], ".zip")
	restart()

func _install_build() -> void:
	var rel: Dictionary = manifest["release"]
	var v := str(rel["version"])
	var k := install_kind()
	var asset := asset_name(k, v)
	var sha := str(rel["assets"].get(asset, ""))
	if sha == "":
		_fail("Release %s has no file for this kind of install (%s)." % [v, k])
		return
	var urls := []
	for i in _order():
		urls.append(str(mirrors()[i]["release"]).replace("{v}", v) + asset)
	_download(urls, BootScript.UPDATES_DIR + asset, sha, download_size(), _build_ready.bind(k))

func _build_ready(path: String, k: String) -> void:
	_remove_files_except(BootScript.UPDATES_DIR, ["state.json", path.get_file()], "")
	var st := BootScript.read_state()
	st["build_try"] = {"release": new_version(), "at": Time.get_unix_time_from_system()}
	BootScript.write_state(st)
	var file := ProjectSettings.globalize_path(path)
	match k:
		"appimage":
			_swap_executable(file, OS.get_environment("APPIMAGE"))
		"windows", "windows32", "portable":
			var exe := _exe_path
			var inner := "MicroRPG.x86_64" if k == "portable" else "MicroRPG.exe"
			var data := _unzip_one(file, inner)
			if data.is_empty():
				_fail("%s is not inside %s." % [inner, path.get_file()])
				return
			var tmp := ProjectSettings.globalize_path(BootScript.UPDATES_DIR + inner)
			var f := FileAccess.open(tmp, FileAccess.WRITE)
			if f == null:
				_fail("Could not write %s." % tmp)
				return
			f.store_buffer(data)
			f.close()
			DirAccess.remove_absolute(file)
			_swap_executable(tmp, exe)
		"arch":
			_run_as_root(["pacman", "-U", "--noconfirm", file])
		"deb":
			if _which("apt-get") != "":
				_run_as_root(["apt-get", "install", "-y", "--allow-downgrades", file])
			else:
				_run_as_root(["dpkg", "-i", file])
		"rpm":
			if _which("dnf") != "":
				_run_as_root(["dnf", "install", "-y", file])
			elif _which("zypper") != "":
				_run_as_root(["zypper", "--non-interactive", "install", "--allow-unsigned-rpm", file])
			else:
				_run_as_root(["rpm", "-U", "--replacepkgs", file])

## Puts a new executable in place of the running one and restarts.
## Linux replaces the file in one rename (the running copy keeps its old inode);
## Windows can't overwrite a running .exe but can rename it, so the old one
## becomes "<name>.old" and Boot deletes it at the next start.
func _swap_executable(src: String, target: String) -> void:
	var tmp := target + ".new"
	if DirAccess.copy_absolute(src, tmp) != OK:
		DirAccess.remove_absolute(tmp)
		if OS.get_name() == "Windows":
			_fail("MicroRPG can't write to %s. Move the MicroRPG folder to Documents or the Desktop and press Update again." % target.get_base_dir())
		else:
			# A folder the user can't write (for example /opt): ask for root once.
			_run_as_root(["install", "-m", "755", src, target])
		return
	if OS.get_name() == "Windows":
		var old := target + ".old"
		DirAccess.remove_absolute(old)
		if DirAccess.rename_absolute(target, old) != OK or DirAccess.rename_absolute(tmp, target) != OK:
			_fail("Could not replace %s." % target)
			return
	else:
		FileAccess.set_unix_permissions(tmp, FileAccess.UNIX_READ_OWNER | FileAccess.UNIX_WRITE_OWNER | FileAccess.UNIX_EXECUTE_OWNER
			| FileAccess.UNIX_READ_GROUP | FileAccess.UNIX_EXECUTE_GROUP | FileAccess.UNIX_READ_OTHER | FileAccess.UNIX_EXECUTE_OTHER)
		if DirAccess.rename_absolute(tmp, target) != OK:
			DirAccess.remove_absolute(tmp)
			_fail("Could not replace %s." % target)
			return
	DirAccess.remove_absolute(src)
	restart()

static func _unzip_one(zip_path: String, inner: String) -> PackedByteArray:
	var z := ZIPReader.new()
	if z.open(zip_path) != OK:
		return PackedByteArray()
	var data := PackedByteArray()
	for f in z.get_files():
		if f.get_file() == inner:
			data = z.read_file(f)
			break
	z.close()
	return data

## Runs a package manager through pkexec (the desktop's password prompt) without
## freezing the game; _process waits for it.
func _run_as_root(args: Array) -> void:
	var pk := _which("pkexec")
	var prog := _which(str(args[0]))
	if prog != "":
		args[0] = prog
	if pk == "":
		_fail("pkexec is missing. Install the update in a terminal with: sudo %s" % " ".join(args))
		return
	state = State.INSTALLING
	changed.emit()
	_proc = OS.create_process(pk, PackedStringArray(args))
	if _proc <= 0:
		_proc = -1
		_fail("Could not start pkexec.")
		return
	_proc_done = func(code: int) -> void:
		if code == 0:
			restart()
		elif code == 126 or code == 127:
			_fail("The password prompt was cancelled (or no polkit agent is running). Press Update to try again.")
		else:
			_fail("The installer stopped with code %d. Command: sudo %s" % [code, " ".join(args)])

static func _which(name: String) -> String:
	for d in ["/usr/bin", "/bin", "/usr/sbin", "/sbin", "/usr/local/bin"]:
		if FileAccess.file_exists(d.path_join(name)):
			return d.path_join(name)
	return ""

## Starts the game again: same executable (the AppImage file itself, not its
## mount point), same arguments, same environment.
func restart() -> void:
	state = State.RESTARTING
	changed.emit()
	var exe := _exe_path
	if OS.get_environment("APPIMAGE") != "":
		exe = OS.get_environment("APPIMAGE")
	var args := OS.get_cmdline_args()
	# The engine keeps --headless for itself; a headless run (tests, servers) restarts headless.
	if DisplayServer.get_name() == "headless" and "--headless" not in args:
		args.insert(0, "--headless")
	var user := OS.get_cmdline_user_args()
	if not user.is_empty():
		args.append("--")
		args.append_array(user)
	if OS.create_process(exe, args) <= 0:
		_fail("Update installed, but MicroRPG could not start again. Open it yourself.")
		return
	get_tree().quit()

# ---------------------------------------------------------------- download

func _download(urls: Array, dest: String, sha: String, size: int, done: Callable) -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(dest.get_base_dir()))
	_dl_urls = urls.duplicate()
	_dl_file = dest
	_dl_sha = sha
	_dl_done = done
	total_bytes = size
	state = State.DOWNLOADING
	_next_url()

func _next_url() -> void:
	if _dl:
		_dl.queue_free()
		_dl = null
	if _dl_urls.is_empty():
		_fail(error if error != "" else "Download failed.")
		return
	var url: String = _dl_urls.pop_front()
	from_name = url.get_slice("/", 2)
	done_bytes = 0
	_dl_seen = 0
	_dl_still = 0.0
	_dl = HTTPRequest.new()
	_dl.use_threads = true
	_dl.download_chunk_size = 1 << 16
	_dl.download_file = ProjectSettings.globalize_path(_dl_file + ".part")
	add_child(_dl)
	Https.setup(_dl)
	_dl.request_completed.connect(_on_download.bind(url))
	changed.emit()
	var err := _dl.request(url, _headers())
	if err != OK:
		error = "%s: request error %d" % [from_name, err]
		_next_url()

func _on_download(result: int, code: int, _h: PackedStringArray, _b: PackedByteArray, url: String) -> void:
	var part := _dl_file + ".part"
	var host := url.get_slice("/", 2)
	if Https.retry(result, _dl):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(part))
		_dl_urls.push_front(url) # the same file again, now with the shipped root list
		_next_url()
		return
	if result == HTTPRequest.RESULT_SUCCESS and code == 200:
		if BootScript.sha256_file(part) == _dl_sha:
			DirAccess.remove_absolute(ProjectSettings.globalize_path(_dl_file))
			DirAccess.rename_absolute(ProjectSettings.globalize_path(part), ProjectSettings.globalize_path(_dl_file))
			_dl.queue_free()
			_dl = null
			_dl_done.call(_dl_file)
			return
		error = "%s sent a file with the wrong checksum." % host
	elif result == HTTPRequest.RESULT_SUCCESS:
		error = "%s answered HTTP %d." % [host, code]
	else:
		error = "%s: %s." % [host, _result_text(result)]
	DirAccess.remove_absolute(ProjectSettings.globalize_path(part))
	_next_url()

func _process(dt: float) -> void:
	if _dl and state == State.DOWNLOADING:
		var got := _dl.get_downloaded_bytes()
		if _dl.get_body_size() > 0:
			total_bytes = _dl.get_body_size()
		if got != _dl_seen:
			_dl_seen = got
			_dl_still = 0.0
			done_bytes = got
			changed.emit()
		else:
			_dl_still += dt
			if _dl_still > STALL_SECONDS:
				_dl.cancel_request()
				error = "%s stopped sending data." % from_name
				DirAccess.remove_absolute(ProjectSettings.globalize_path(_dl_file + ".part"))
				_next_url()
	if _proc > 0 and not OS.is_process_running(_proc):
		var code := OS.get_process_exit_code(_proc)
		_proc = -1
		_proc_done.call(code)

func _fail(msg: String) -> void:
	error = msg
	state = State.FAILED
	changed.emit()

static func _remove_files_except(dir: String, keep: Array, ext: String) -> void:
	var d := DirAccess.open(dir)
	if d == null:
		return
	for f in d.get_files():
		if f in keep or (ext != "" and not f.ends_with(ext)):
			continue
		d.remove(f)

static func _result_text(r: int) -> String:
	match r:
		HTTPRequest.RESULT_CANT_RESOLVE: return "no internet (DNS)"
		HTTPRequest.RESULT_CANT_CONNECT: return "can't connect"
		HTTPRequest.RESULT_CONNECTION_ERROR: return "connection lost"
		HTTPRequest.RESULT_TLS_HANDSHAKE_ERROR: return "TLS error"
		HTTPRequest.RESULT_TIMEOUT: return "timed out"
		HTTPRequest.RESULT_REDIRECT_LIMIT_REACHED: return "too many redirects"
		HTTPRequest.RESULT_DOWNLOAD_FILE_WRITE_ERROR: return "can't write the file"
		HTTPRequest.RESULT_BODY_SIZE_LIMIT_EXCEEDED: return "file too big"
	return "error %d" % r
