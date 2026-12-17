# certs/cacert.crt

Mozilla's list of trusted root certificates, as published by the curl project:

- source: https://curl.se/ca/cacert.pem (Certificate data from Mozilla as of 2026-12-03)
- sha256: e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12, checked against https://curl.se/ca/cacert.pem.sha256 on 2026-12-16

`https.gd` uses it when the system's own root list fails a TLS handshake. A freshly installed
Windows has only about 17 roots and fetches the others only when Windows itself needs them, so
GitHub and GitLab fail there with "TLS handshake error -9984" and the game could neither update
nor download its music.

To refresh it: download both files again, run `sha256sum -c cacert.pem.sha256`, copy
cacert.pem over certs/cacert.crt and update the two lines above.
