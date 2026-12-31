"""Name server of the test network. It knows a few invented names, all with the
address of the test server, refuses the others, and never answers for one.

usage: dns.py ADDRESS
"""

import ipaddress
import socket
import struct
import sys

KNOWN = {"catalog.home.example", "sync.home.example", "catalog.office.example"}
SILENT = "silent.home.example"
HEADER_SIZE = 12
TYPE_A = 1
NO_SUCH_NAME = 3
LIFETIME = 60


def read_question(query):
    labels, at = [], HEADER_SIZE
    while query[at]:
        labels.append(query[at + 1 : at + 1 + query[at]].decode())
        at += 1 + query[at]
    return ".".join(labels).lower(), struct.unpack(">H", query[at + 1 : at + 3])[0], at + 5


def answer(query, address):
    name, kind, end = read_question(query)
    print(name, kind, flush=True)
    if name == SILENT:
        return None
    records = b""
    if name in KNOWN and kind == TYPE_A:
        records = struct.pack(">HHHIH", 0xC00C, TYPE_A, 1, LIFETIME, 4) + address
    flags = 0x8180 | (0 if name in KNOWN else NO_SUCH_NAME)
    return query[:2] + struct.pack(">HHHHH", flags, 1, bool(records), 0, 0) + query[HEADER_SIZE:end] + records


server_address = ipaddress.IPv4Address(sys.argv[1]).packed
server = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
server.bind(("127.0.0.1", 53))
while True:
    message, sender = server.recvfrom(512)
    try:
        reply = answer(message, server_address)
    except (IndexError, UnicodeDecodeError, struct.error):
        continue
    if reply:
        server.sendto(reply, sender)
