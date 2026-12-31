#!/usr/bin/env bash
# Downloads and compiles the eink-qemu emulator (X4 Pro machine only).
# Debian/Ubuntu packages needed first: build-essential pkg-config ninja-build
#   libglib2.0-dev libpixman-1-dev libpng-dev libgcrypt20-dev libslirp-dev
#   dosfstools mtools python3-venv
. "$(dirname "$0")/common.sh"
if [ ! -d "$EINK_QEMU/.git" ]; then
  mkdir -p "$BUILD"
  git init -q "$EINK_QEMU"
  git -C "$EINK_QEMU" remote add origin "$EINK_QEMU_REPO"
  git -C "$EINK_QEMU" fetch -q --depth 1 origin "$EINK_QEMU_COMMIT"
  git -C "$EINK_QEMU" checkout -q --detach FETCH_HEAD
fi
mkdir -p "$EINK_QEMU/build"
cd "$EINK_QEMU/build"
[ -f build.ninja ] || ../configure --target-list=xtensa-softmmu --enable-gcrypt --enable-slirp \
  --enable-png --enable-plugins --disable-sdl --disable-gnutls --disable-strip --disable-user \
  --disable-capstone --disable-vnc --disable-gtk --disable-docs
ninja qemu-system-xtensa
