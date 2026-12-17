extends SceneTree
## Live check of https.gd (needs internet): a request whose trusted roots do not
## include the server's fails like on a fresh Windows, and the same request with
## the shipped Mozilla list (certs/cacert.crt) succeeds. Also checks that the
## list loads and that Https.retry() asks for exactly one retry.
##   godot --headless --path . --script res://tests/test_https.gd
const Https := preload("res://https.gd")
var fails := 0
var step := 0
var urls := ["https://raw.githubusercontent.com/Kxinha/MicroRPG/main/update/manifest.json",
	"https://gitlab.com/kxinha/MicroRPG/-/raw/main/update/manifest.json"]

func ok(c: bool, what: String) -> void:
	print("[PASS] " if c else "[FAIL] ", what)
	if not c: fails += 1

func _init() -> void:
	var ca = load(Https.CA_FILE)
	ok(ca is X509Certificate, "certs/cacert.crt loads as an X509Certificate")
	ok(Https.shipped_options() != null, "shipped TLS options build")
	ok(not Https.shipped_needed, "shipped list not used before any failure")
	ok(not Https.retry(HTTPRequest.RESULT_SUCCESS, null), "no retry after a success")
	_run.call_deferred()

func _get_url(url: String, opts: TLSOptions) -> Array:
	var h := HTTPRequest.new()
	h.timeout = 15.0
	root.add_child(h)
	if opts: h.set_tls_options(opts)
	h.request(url)
	var r: Array = await h.request_completed
	h.queue_free()
	return r

func _run() -> void:
	# A root list with only an unrelated CA = a PC that lacks GitHub's and GitLab's roots
	var wrong := X509Certificate.new()
	var pem := FileAccess.get_file_as_string(Https.CA_FILE)
	var first := pem.find("-----BEGIN CERTIFICATE-----")
	var end := pem.find("-----END CERTIFICATE-----", first) + 25
	wrong.load_from_string(pem.substr(first, end - first))
	for url in urls:
		var bad: Array = await _get_url(url, TLSOptions.client(wrong))
		ok(bad[0] == HTTPRequest.RESULT_TLS_HANDSHAKE_ERROR, "%s fails without its root (result %d)" % [url.get_slice("/", 2), bad[0]])
		var h := HTTPRequest.new()
		h.set_meta("shipped_roots", false)
		ok(Https.retry(bad[0], h), "a handshake error asks for a retry")
		h.set_meta("shipped_roots", true)
		ok(not Https.retry(bad[0], h), "never a second retry with the shipped list")
		h.free()
		var good: Array = await _get_url(url, Https.shipped_options())
		ok(good[0] == HTTPRequest.RESULT_SUCCESS and good[1] == 200, "%s works with the shipped list (result %d, HTTP %d)" % [url.get_slice("/", 2), good[0], good[1]])
	ok(Https.shipped_needed, "after a failure the session uses the shipped list")
	print("=== RESULT: %d failures ===" % fails)
	quit(1 if fails > 0 else 0)
