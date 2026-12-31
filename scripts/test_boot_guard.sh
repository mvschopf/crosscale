#!/usr/bin/env bash
# Shows in the emulator what the boot guard does with firmwares that fail while
# starting, and that normal use does not trigger it.
# usage: scripts/test_boot_guard.sh [ORIGINAL_BUILD]
# ORIGINAL_BUILD is a build of CrossPoint without our patches, the firmware to
# return to. Without it, our own build takes its place.
. "$(dirname "$0")/common.sh"
OURS=$CROSSPOINT/.pio/build/x4pro-tailscale
PREVIOUS=${1:-$OURS}
OUT=$BUILD/boot_guard
STEPS=$ROOT/tests/emulator
RETURNS='returning to the firmware in app0'
export EINK_QEMU_BIN=$EINK_QEMU/build
[ -d "$OURS" ] || fail "run scripts/build.sh first"
rm -rf "$OUT"
mkdir -p "$OUT"

emulate() {  # name, firmware, steps file, file for the card
  "$EINK_QEMU/eink-qemu/cli" run "$2" --machine x4pro --sleep off --no-crash-check --put "$4" \
    --out "$OUT/$1" --script "$STEPS/$3.steps" >"$OUT/$1.log" 2>&1
}

broken() {  # name, function, crash|hang
  python3 "$ROOT/scripts/break_firmware.py" "$OURS" "$2" "$3" "$OUT/$1.bin"
}

expect() {  # what, name, pattern in the log, number of times
  local found
  found=$(grep -acE "$3" "$OUT/$2/log.txt" || true)
  if [ "$found" = "$4" ]; then echo "ok   $1"; else echo "FAIL $1: $found times, not $4 (see $OUT/$2)"; failed=1; fi
}

# A flash image: a broken firmware in app0 and the given file in app1.
flash_image() {  # output, app0, app1
  python3 - "$OURS" "$@" <<'PY'
import sys
from pathlib import Path
build, output, app0, app1 = sys.argv[1:]
flash = bytearray(b"\xff" * 0x1000000)
for address, file in ((0, f"{build}/bootloader.bin"), (0x8000, f"{build}/partitions.bin"), (0x10000, app0), (0x650000, app1)):
    data = Path(file).read_bytes()
    flash[address : address + len(data)] = data
Path(output).write_bytes(flash)
PY
}

failed=0
broken setup_crash _Z5setupv crash
broken loop_crash _Z4loopv crash
broken setup_hang _Z5setupv hang
broken core_crash app_main crash
for name in setup_crash loop_crash setup_hang core_crash; do
  mkdir "$OUT/$name.card"
  mv "$OUT/$name.bin" "$OUT/$name.card/broken.bin"
  emulate "$name" "$PREVIOUS" boot_guard_return "$OUT/$name.card/broken.bin" || { echo "FAIL $name (see $OUT/$name.log)"; failed=1; }
done
expect "a crash in setup() returns" setup_crash "$RETURNS" 1
expect "after three crashes" setup_crash "Guru Meditation" 3
expect "a crash in loop() returns" loop_crash "$RETURNS" 1
expect "a setup() that never ends returns" setup_hang "$RETURNS" 1
expect "after three times the limit" setup_hang "setup\(\) did not finish" 3
expect "a crash before the guard is left to the bootloader" core_crash "$RETURNS" 0

setup_crash=$OUT/setup_crash.card/broken.bin
cp "$PREVIOUS/firmware.bin" "$OUT/damaged.bin"
printf 'x' | dd of="$OUT/damaged.bin" bs=1 seek=3000000 conv=notrunc 2>/dev/null
: >"$OUT/empty.bin"
for name in damaged empty; do
  flash_image "$OUT/$name.img" "$setup_crash" "$OUT/$name.bin"
  emulate "$name" "$OUT/$name.img" boot_guard_stay "$OUT/empty.bin" || true
  expect "never starts a firmware that is $name" "$name" "returning to the firmware" 0
  grep -aq "no other intact firmware" "$OUT/$name/log.txt" || { echo "FAIL $name: not checked"; failed=1; }
done

emulate normal_use "$PREVIOUS" boot_guard_normal_use "$OURS/firmware.bin" || { echo "FAIL normal_use (see $OUT/normal_use.log)"; failed=1; }
expect "Reset, switching off and waking up do not trigger it" normal_use "GUARD" 0
exit "$failed"
