extends Node
## Online ranking client. Only scores travel, the game itself stays on LAN.
## Very light: one small POST when a run gets better (new floor, death, win) and one GET when the ranking opens.
## Cloudflare setup is documented in server/README.md.

const URL := "" ## public ranking endpoint, or MICRORPG_RANK_URL for a beta server
const TIMEOUT := 8.0
const OUTBOX := "user://ranking_outbox.json"
const Https := preload("res://https.gd") # shipped root list for a fresh Windows

var base := ""
var _send: HTTPRequest
var _get: HTTPRequest
var _retry: Timer
var _queue := {}          ## board -> best score waiting for acknowledgement
var _sending := {}
var boards := {}          ## board -> {"top": [...], "players": n, "me": n, "at": msec}
var loading := ""         ## board being fetched
var error := ""
var sent := 0             ## posts done this session (tests)
var _last_pid := ""

func _ready() -> void:
	base = OS.get_environment("MICRORPG_RANK_URL")
	if base == "": base = URL
	base = base.trim_suffix("/")
	_send = HTTPRequest.new(); _send.timeout = TIMEOUT; add_child(_send)
	_get = HTTPRequest.new(); _get.timeout = TIMEOUT; _get.body_size_limit = 65536; add_child(_get)
	_retry = Timer.new(); _retry.one_shot = true; _retry.wait_time = 45.0; add_child(_retry)
	_send.request_completed.connect(_on_sent)
	_get.request_completed.connect(_on_top)
	_retry.timeout.connect(_pump)
	if enabled() and FileAccess.file_exists(OUTBOX):
		var saved = JSON.parse_string(FileAccess.get_file_as_string(OUTBOX))
		if saved is Dictionary and saved.get("url") == base and saved.get("scores") is Dictionary:
			_queue = saved["scores"]
	_pump()

func enabled() -> bool:
	return base != ""

static func deep_score(floor_n: int, asc: int) -> int:
	return asc * 100 + floor_n

## Keep the best unsent score for each board, even if the game closes before it is sent.
func submit(board: String, pid: String, user: String, hero: String, cls: String, floor_n: int, score: int, t: float, lv: int) -> void:
	if not enabled() or user.length() < 3 or pid.length() != 16: return
	var old: Dictionary = _queue.get(board, {})
	if not old.is_empty() and (int(old["score"]) > score or (int(old["score"]) == score and int(old["t"]) <= int(t))): return
	_queue[board] = {"board": board, "pid": pid, "user": user, "name": hero.substr(0, 14), "cls": cls,
		"floor": floor_n, "score": score, "t": int(t), "lv": lv}
	_save_queue()
	_pump()

func _save_queue() -> void:
	var tmp := OUTBOX + ".tmp"
	var file := FileAccess.open(tmp, FileAccess.WRITE)
	if file == null: return
	file.store_string(JSON.stringify({"url": base, "scores": _queue}))
	file.close()
	DirAccess.rename_absolute(tmp, OUTBOX)

func _pump() -> void:
	if not enabled() or not _sending.is_empty() or _queue.is_empty() or not _retry.is_stopped(): return
	_sending = _queue.values()[0]
	Https.setup(_send)
	if _send.request(base + "/submit", ["Content-Type: application/json"], HTTPClient.METHOD_POST, JSON.stringify(_sending)) != OK:
		_sending = {}
		_retry.start()

func _on_sent(result: int, code: int, _h: PackedStringArray, _b: PackedByteArray) -> void:
	var board: String = _sending["board"]
	if Https.retry(result, _send): _sending = {}; _pump(); return # again with the shipped roots
	var accepted := result == HTTPRequest.RESULT_SUCCESS and code == 200
	var rejected := result == HTTPRequest.RESULT_SUCCESS and code >= 400 and code < 500 and code != 408 and code != 429
	if accepted:
		sent += 1
		if boards.has(board): boards[board]["at"] = -20000
	if accepted or rejected:
		if _queue.get(board) == _sending:
			_queue.erase(board)
			_save_queue()
	else: _retry.start()
	_sending = {}
	_pump()

## Asks the server for a board, unless it came less than 20 s ago
func fetch(board: String, pid: String) -> void:
	if not enabled(): error = "The online ranking is not set up in this build"; return
	var b: Dictionary = boards.get(board, {})
	if not b.is_empty() and Time.get_ticks_msec() - int(b.get("at", 0)) < 20000: return
	if loading == board: return
	_last_pid = pid
	if loading != "": _get.cancel_request()
	loading = board; error = ""
	Https.setup(_get)
	if _get.request(base + "/top?board=%s&pid=%s" % [board.uri_encode(), pid.uri_encode()]) != OK:
		loading = ""; error = "Could not reach the online ranking"

func _on_top(result: int, code: int, _h: PackedStringArray, body: PackedByteArray) -> void:
	var board := loading
	loading = ""
	if Https.retry(result, _get): fetch(board, _last_pid); return # again with the shipped roots
	if result != HTTPRequest.RESULT_SUCCESS or code != 200:
		error = "Could not reach the online ranking"
		get_parent().queue_redraw()
		return
	var d = JSON.parse_string(body.get_string_from_utf8())
	if not d is Dictionary or not d.get("top", null) is Array:
		error = "The online ranking sent something odd"
		get_parent().queue_redraw()
		return
	d["at"] = Time.get_ticks_msec()
	boards[board] = d
	get_parent().queue_redraw()
