"""A one-book OPDS catalog for connection tests, over HTTP and HTTPS, and a page
of 50 books with long descriptions at /large, like the ones BookOrbit sends.

usage: catalog.py HTTP_PORT HTTPS_PORT CERTIFICATE KEY
"""

import http.server
import io
import ssl
import sys
import threading
import zipfile

FEED = """<?xml version="1.0" encoding="utf-8"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <id>urn:test</id><title>Tailnet catalog</title><updated>2026-01-01T00:00:00Z</updated>
  <entry>
    <id>urn:test:1</id><title>Book over Tailscale</title><updated>2026-01-01T00:00:00Z</updated>
    <author><name>Example Author</name></author>
    <link rel="http://opds-spec.org/acquisition" type="application/epub+zip" href="/book.epub"/>
  </entry>
</feed>"""

LARGE_ENTRY = """<entry><title>Example book with a long title, volume {n}</title><id>urn:test:large:{n}</id>
<updated>2026-01-01T00:00:00Z</updated><author><name>Example Author {n}</name></author>
<content type="text">{description}</content>
<link rel="http://opds-spec.org/image" href="/large/{n}/cover?t={token}" type="image/jpeg"/>
<link rel="http://opds-spec.org/acquisition" type="application/epub+zip" href="/book.epub?id={n}&amp;t={token}{token}"/>
</entry>"""


def make_large_feed():
    description = "An invented description, long enough to fill the reader's memory. " * 40
    entries = [LARGE_ENTRY.format(n=n, description=description, token="0" * 64) for n in range(1, 51)]
    return FEED[: FEED.index("<entry>")].replace("Tailnet", "Large") + "".join(entries) + "</feed>"


LARGE_FEED = make_large_feed()


PADDING = bytes(range(256)) * 4096  # Makes the book about 1 MiB
CONTAINER = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>"""
PACKAGE = """<?xml version="1.0"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="id">urn:test:1</dc:identifier>
<dc:title>Book over Tailscale</dc:title><dc:creator>Example Author</dc:creator><dc:language>en</dc:language></metadata>
<manifest><item id="c" href="c.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="c"/></spine></package>"""
CHAPTER = """<html xmlns="http://www.w3.org/1999/xhtml"><head><title>Test</title></head>
<body><p>This book arrived over the tunnel.</p></body></html>"""


def make_book():
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as book:  # Stored, not compressed
        book.writestr("mimetype", "application/epub+zip")
        book.writestr("META-INF/container.xml", CONTAINER)
        book.writestr("book.opf", PACKAGE)
        book.writestr("c.xhtml", CHAPTER)
        book.writestr("padding.bin", PADDING)
    return data.getvalue()


BOOK = make_book()


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        is_book = self.path.startswith("/book.epub")
        feed = LARGE_FEED if self.path == "/large" else FEED
        body = BOOK if is_book else feed.encode()
        content_type = "application/epub+zip" if is_book else "application/atom+xml;profile=opds-catalog"
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)
        print(f"sent {self.path} {len(body)}", file=sys.stderr)


http_port, https_port, certificate, key = sys.argv[1:]
plain = http.server.ThreadingHTTPServer(("127.0.0.1", int(http_port)), Handler)
secure = http.server.ThreadingHTTPServer(("127.0.0.1", int(https_port)), Handler)
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain(certificate, key)
secure.socket = context.wrap_socket(secure.socket, server_side=True)
threading.Thread(target=plain.serve_forever, daemon=True).start()
secure.serve_forever()
