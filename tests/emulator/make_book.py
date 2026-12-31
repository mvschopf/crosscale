"""Writes a small EPUB with several chapters. usage: make_book.py FILE"""

import sys
import zipfile

CHAPTERS = 8
PARAGRAPHS = 40
CONTAINER = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>"""


def package():
    items = "".join(
        f'<item id="c{n}" href="c{n}.xhtml" media-type="application/xhtml+xml"/>' for n in range(1, CHAPTERS + 1)
    )
    spine = "".join(f'<itemref idref="c{n}"/>' for n in range(1, CHAPTERS + 1))
    return f"""<?xml version="1.0"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="id">urn:test:sync</dc:identifier>
<dc:title>Sync test</dc:title><dc:creator>Example Author</dc:creator><dc:language>en</dc:language></metadata>
<manifest>{items}</manifest><spine>{spine}</spine></package>"""


def chapter(number):
    text = "The quick brown fox jumps over the lazy dog and keeps walking along the river. " * 3
    body = "".join(f"<p>Chapter {number}, paragraph {n}. {text}</p>" for n in range(1, PARAGRAPHS + 1))
    return f"""<html xmlns="http://www.w3.org/1999/xhtml"><head><title>Chapter {number}</title></head>
<body><h1>Chapter {number}</h1>{body}</body></html>"""


with zipfile.ZipFile(sys.argv[1], "w") as book:
    book.writestr("mimetype", "application/epub+zip")
    book.writestr("META-INF/container.xml", CONTAINER)
    book.writestr("book.opf", package())
    for index in range(1, CHAPTERS + 1):
        book.writestr(f"c{index}.xhtml", chapter(index))
