#!/usr/bin/env python3
"""Compares our build with a build of the original CrossPoint, object by object.

usage: scripts/compare_original.py ORIGINAL_BUILD OUR_BUILD
Both are PlatformIO build directories (.pio/build/<environment>). To make the
first, check out CrossPoint at the commit in versions.env without our patches
and run `pio run -e x4pro-gh_release` there."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

TOOLCHAIN = Path.home() / ".platformio/packages/toolchain-xtensa-esp-elf/bin"
APP_PARTITION_SIZE = 0x640000


def tool(name):
    return next(TOOLCHAIN.glob(f"xtensa-esp32s3-elf-{name}"))


def objects(build):
    # PlatformIO names library folders after a hash of their path
    return {re.sub(r"^lib[0-9a-f]{3}/", "", str(p.relative_to(build))): p for p in build.rglob("*.o")}


def content(path, *options):
    """The object without debug information, which holds the build's own paths."""
    with tempfile.NamedTemporaryFile() as out:
        subprocess.run([tool("objcopy"), "-g", "--remove-section=.comment", *options, path, out.name], check=True)
        return Path(out.name).read_bytes()


def instructions(path):
    """Machine code alone: no texts, such as the build's paths in assertion messages."""
    with tempfile.NamedTemporaryFile() as stripped:
        stripped.write(content(path))
        stripped.flush()
        shown = subprocess.run([tool("objdump"), "-d", "--no-addresses", stripped.name], capture_output=True, text=True)
    lines = shown.stdout.split("\n")[3:]
    # Lines without a mnemonic are offsets into the texts, which move with their lengths
    return [line for line in lines if not re.fullmatch(r"\s*[0-9a-f]{8}\s*", line)]


def main(original, ours):
    for name in ("bootloader.bin", "partitions.bin"):
        same = (original / name).read_bytes() == (ours / name).read_bytes()
        print(f"{name}: {'identical' if same else 'DIFFERENT'}")
        if not same:
            sys.exit("the boot chain must not change")
    sizes = [(b / "firmware.bin").stat().st_size for b in (original, ours)]
    print(f"firmware.bin: {sizes[0]} -> {sizes[1]} bytes, {APP_PARTITION_SIZE - sizes[1]} free in the app partition")

    before, after = objects(original), objects(ours)
    common = sorted(before.keys() & after.keys())
    differ = [name for name in common if content(before[name]) != content(after[name])]
    changed = [name for name in differ if instructions(before[name]) != instructions(after[name])]
    print(f"objects in both builds: {len(common)}")
    print(f"  identical: {len(common) - len(differ)}")
    print(f"  same instructions, other texts (build paths, dates): {len(differ) - len(changed)}")
    print(f"  other instructions: {changed}")
    print(f"  other texts: {[name for name in differ if name not in changed]}")
    print("only in the original:", sorted(before.keys() - after.keys()) or "nothing")
    added = {}
    for name in after.keys() - before.keys():
        added.setdefault(name.split("/")[0], []).append(name)
    print("only in ours:", {folder: len(names) for folder, names in sorted(added.items())})


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(Path(sys.argv[1]), Path(sys.argv[2]))
