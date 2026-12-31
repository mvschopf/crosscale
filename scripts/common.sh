# Shared paths and versions. Sourced by the other scripts.
set -euo pipefail
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD=$ROOT/build
CROSSPOINT=$BUILD/crosspoint
MICROLINK=$BUILD/microlink
EINK_QEMU=$BUILD/eink-qemu
VENV=$BUILD/venv
# shellcheck source=../versions.env
. "$ROOT/versions.env"

step() { printf '\n== %s\n' "$*"; }
fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }

# Puts our files where the build of the originals expects them. The copies in
# build/ are replaced every time; edit only module/ and integration/.
install_integration() {
  cp "$ROOT/integration/platformio.local.ini" "$CROSSPOINT/"
  cp "$ROOT"/integration/microlink/* "$MICROLINK/components/microlink/"
  rm -rf "$CROSSPOINT/src/tailscale"
  cp -a "$ROOT/module/tailscale_ui" "$CROSSPOINT/src/tailscale"
  rm -rf "$CROSSPOINT/src/boot_guard"
  cp -a "$ROOT/module/boot_guard" "$CROSSPOINT/src/boot_guard"
  rm -rf "$CROSSPOINT/src/updates"
  cp -a "$ROOT/module/updates" "$CROSSPOINT/src/updates"
  rm -rf "$CROSSPOINT/src/branding"
  cp -a "$ROOT/module/branding" "$CROSSPOINT/src/branding"
  printf '#pragma once\n#define CROSSCALE_VERSION "%s"\n' "${CROSSCALE_VERSION:-$PROJECT_VERSION}" \
    >"$CROSSPOINT/src/updates/CrosscaleVersion.h"
}

# One normalized list of changed lines, to compare a checkout with our patches.
# File names are left out, because two patches may change the same file.
changed_lines() { grep -E '^[-+]' | grep -vE '^(---|\+\+\+) [ab]/' | sort || true; }
changes_in_patches() { cat "$ROOT"/patches/"$1"-*.patch 2>/dev/null | changed_lines; }
changes_in_checkout() { git -C "$2" diff | changed_lines; }
