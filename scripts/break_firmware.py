#!/usr/bin/env python3
"""Makes a firmware that fails while starting, to test the boot guard in the emulator.

usage: scripts/break_firmware.py BUILD FUNCTION crash|hang OUTPUT
BUILD is a PlatformIO build directory. The first instruction of FUNCTION (its name
in the ELF file, such as _Z5setupv) becomes an invalid one or an endless loop, and
the image's checksum and hash are made right again. Never install the result."""
import hashlib
import struct
import subprocess
import sys
from pathlib import Path

TOOLCHAIN = Path.home() / ".platformio/packages/toolchain-xtensa-esp-elf/bin"
FAILURES = {"crash": bytes.fromhex("000000"), "hang": bytes.fromhex("06ffff")}  # ill; j to itself
ENTRY_SIZE = 3  # The function's own first instruction, "entry", stays
HEADER_SIZE = 24
SEGMENT_HEADER_SIZE = 8
CHECKSUM_SEED = 0xEF
HASH_SIZE = 32


def address_of(elf, function):
    nm = next(TOOLCHAIN.glob("xtensa-esp32s3-elf-nm"))
    for line in subprocess.check_output([nm, elf], text=True).splitlines():
        value, _, name = line.rpartition(" ")
        if name == function:
            return int(value.split()[0], 16)
    sys.exit(f"no function {function}")


def segments(image):
    position = HEADER_SIZE
    for _ in range(image[1]):
        address, size = struct.unpack_from("<II", image, position)
        position += SEGMENT_HEADER_SIZE
        yield address, position, size
        position += size


def main():
    build, function, failure, output = sys.argv[1:]
    image = bytearray(Path(build, "firmware.bin").read_bytes())
    target = address_of(Path(build, "firmware.elf"), function) + ENTRY_SIZE
    checksum, end = CHECKSUM_SEED, 0
    for address, position, size in segments(image):
        if address <= target < address + size:
            start = position + target - address
            image[start : start + len(FAILURES[failure])] = FAILURES[failure]
    for _, position, size in segments(image):
        for byte in image[position : position + size]:
            checksum ^= byte
        end = position + size
    end = (end + 16) // 16 * 16
    image[end - 1] = checksum
    image[end : end + HASH_SIZE] = hashlib.sha256(image[:end]).digest()
    Path(output).write_bytes(image)


main()
