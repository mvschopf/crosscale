#!/usr/bin/env bash
# Boots an app .bin in the X4 Pro emulator, saves screenshots and the serial log,
# and fails if the firmware crashes or restarts, or the screen stays blank.
# usage: scripts/emulate.sh [app.bin] [output directory]
. "$(dirname "$0")/common.sh"
app=${1:-$CROSSPOINT/.pio/build/x4pro-tailscale/firmware.bin}
out=${2:-$BUILD/emulator}
tools=$EINK_QEMU/eink-qemu
[ -x "$EINK_QEMU/build/qemu-system-xtensa" ] || fail "run scripts/setup_emulator.sh first"
[ -f "$app" ] || fail "no firmware at $app"
mkdir -p "$out"
rm -f "$out"/*

python3 "$tools/mkflash.py" --machine x4pro "$app" "$out/flash.bin"
python3 "$tools/mksd.py" "$out/sd.img"
X4MACHINE=x4pro python3 "$tools/drive.py" "$out/flash.bin" "$out/sd.img" "$out/serial.log" \
  wait:25 "shot:$out/boot.png" press:down wait:3 "shot:$out/after-key.png"

python3 "$ROOT/scripts/check_boot.py" "$out/serial.log" "$out/boot.png" "$out/after-key.png"
