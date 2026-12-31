"""Answers like GitHub's releases page for scripts/test_update.sh, with one invented release.

usage: release.py PORT CERTIFICATE KEY MODE [FIRMWARE]
MODE: offer      release 9.9.9 with files for several models; the file comes after a redirect
      same       the release has the version given in FIRMWARE
      no_release 404, as for a repository without releases
      no_file    a release without a file for the X4 Pro
      http       the redirect leaves HTTPS
      cut        the connection ends in the middle of the file
"""

import http.server
import json
import ssl
import sys
from pathlib import Path

port, certificate, key, mode = sys.argv[1:5]
argument = sys.argv[5] if len(sys.argv) > 5 else ""
VERSION = argument if mode == "same" else "9.9.9"
ORIGIN = f"https://10.0.2.2:{port}"
MODELS = ["x3-x4", "sticky"] if mode == "no_file" else ["x3-x4", "x4pro", "sticky"]
FIRMWARE = Path(argument).read_bytes() if argument and mode != "same" else b""


def release():
    assets = []
    for model in MODELS:
        name = f"crosscale-{VERSION}-{model}.bin"
        address = f"{ORIGIN}/releases/download/{VERSION}/{name}"
        assets.append({"id": 1, "name": name, "uploader": {"login": "example"}, "size": len(FIRMWARE),
                       "browser_download_url": address})
    # GitHub's order: the tag comes before the files.
    return json.dumps({"url": f"{ORIGIN}/releases/1", "tag_name": VERSION, "name": "Example", "assets": assets,
                       "body": "Notes. " * 500}).encode()


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"  # Connections stay open, as on GitHub

    def do_GET(self):
        print(f"asked for {self.path[:80]} by {self.headers['User-Agent']}", file=sys.stderr, flush=True)
        if self.path == "/releases/latest" and mode != "no_release":
            self.answer_in_pieces(release())
        elif self.path.endswith("-x4pro.bin"):
            # GitHub redirects to a signed address of about 1 KB on another server.
            origin = ORIGIN.replace("https", "http") if mode == "http" else ORIGIN
            self.answer(302, b"", ("Location", f"{origin}/file?signature={'0' * 900}"))
        elif self.path.startswith("/file"):
            self.answer(200, FIRMWARE)
        else:
            self.answer(404, b'{"message": "Not Found"}')

    def answer(self, status, body, *headers):
        self.send_response(status)
        for name, value in (("Content-Length", str(len(body))), *headers):
            self.send_header(name, value)
        self.end_headers()
        cut = mode == "cut" and self.path.startswith("/file")
        self.wfile.write(body[: len(body) // 2] if cut else body)
        self.close_connection = cut

    # GitHub does not announce the length of this answer.
    def answer_in_pieces(self, body):
        self.send_response(200)
        self.send_header("Transfer-Encoding", "chunked")
        self.end_headers()
        for start in range(0, len(body), 1000):
            piece = body[start : start + 1000]
            self.wfile.write(b"%x\r\n%s\r\n" % (len(piece), piece))
        self.wfile.write(b"0\r\n\r\n")

    def log_message(self, *_):
        pass


server = http.server.ThreadingHTTPServer(("127.0.0.1", int(port)), Handler)
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain(certificate, key)
server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
server.serve_forever()
