"""Checks an emulator run. usage: check_boot.py serial.log screenshot.png..."""

import pathlib
import re
import struct
import sys
import zlib

CRASH = re.compile(r"Guru Meditation|abort\(\) was called|assert failed|Backtrace:|Rebooting\.\.\.|stack overflow", re.I)
ROM_START = re.compile(r"^ESP-ROM:", re.M)


def distinct_rows(png_path):
    """Number of different pixel rows: a blank screen has only one."""
    data = pathlib.Path(png_path).read_bytes()
    position, compressed, height = 8, b"", 0
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position : position + 8])
        body = data[position + 8 : position + 8 + length]
        if kind == b"IHDR":
            height = struct.unpack(">II", body[:8])[1]
        elif kind == b"IDAT":
            compressed += body
        position += length + 12
    pixels = zlib.decompress(compressed)
    stride = len(pixels) // height
    # The first byte of a row is its PNG filter, which can differ on equal rows.
    return len({pixels[y * stride + 1 : (y + 1) * stride] for y in range(height)})


def main():
    log = pathlib.Path(sys.argv[1]).read_text(errors="replace")
    problems = sorted({match.group(0) for match in CRASH.finditer(log)})
    if not log.strip():
        problems.append("empty serial log")
    if len(ROM_START.findall(log)) > 1:
        problems.append("the firmware restarted")
    problems += [f"blank screen: {path}" for path in sys.argv[2:] if distinct_rows(path) < 10]
    if problems:
        sys.exit("FAIL: " + "; ".join(problems))
    print("Emulator run: no crash or restart in the log, and the screen is drawn")


if __name__ == "__main__":
    main()
