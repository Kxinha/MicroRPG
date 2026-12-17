extends RefCounted
## HTTPS that also works on a freshly installed Windows (preloaded, no class_name).
##
## Godot checks server certificates against the system's root list. A new Windows
## starts with about 17 roots and fetches the others only when Windows itself needs
## them, so GitHub (ISRG roots) and GitLab (USERTrust) failed there with "TLS
## handshake error -9984": no updates and no music. The game carries Mozilla's root
## list (certs/cacert.crt, see certs/README.md) and repeats a request that failed
## the handshake with that list. After one such failure every later request of the
## session uses the shipped list at once. The system list stays first, so a PC with
## its own extra roots (a school or office proxy) keeps working.

const CA_FILE := "res://certs/cacert.crt"

## Set after the first handshake that failed with the system's roots.
static var shipped_needed := false
static var _opts: TLSOptions

static func shipped_options() -> TLSOptions:
	if _opts == null:
		var ca: X509Certificate = null
		if ResourceLoader.exists(CA_FILE): ca = load(CA_FILE) as X509Certificate
		_opts = TLSOptions.client(ca)
	return _opts

## Prepares a new request. Returns true when it uses the shipped roots.
static func setup(h: HTTPRequest, shipped := false) -> bool:
	var use := shipped or shipped_needed
	if use: h.set_tls_options(shipped_options())
	h.set_meta("shipped_roots", use)
	return use

## True when a request that ended with this result should be sent again with the shipped roots.
static func retry(result: int, h: HTTPRequest) -> bool:
	if result != HTTPRequest.RESULT_TLS_HANDSHAKE_ERROR: return false
	if h != null and bool(h.get_meta("shipped_roots", false)): return false
	shipped_needed = true
	return true
