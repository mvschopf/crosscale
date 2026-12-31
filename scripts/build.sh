#!/usr/bin/env bash
# Compiles CrossPoint with MicroLink for the X4 Pro.
# usage: scripts/build.sh [environment]   (default: x4pro-tailscale)
. "$(dirname "$0")/common.sh"
environment=${1:-x4pro-tailscale}
[ -d "$CROSSPOINT" ] || fail "run scripts/fetch.sh first"
install_integration

# The build tool does not notice changes in files added with -include, so their
# checksum becomes a flag. Without it, a changed setting could be left out.
settings=("$MICROLINK/components/microlink/microlink_config.h")
[ "$environment" != x4pro-tailscale-test ] || settings+=("$MICROLINK/components/microlink/microlink_test_server.h")
checksum=$(cat "${settings[@]}" | sha256sum | cut -c1-16)
sed -i "s/\"-include microlink_config.h\"/\"-DMICROLINK_CONFIG_CHECKSUM=$checksum\", &/" \
  "$MICROLINK/components/microlink/library.json"

log=$BUILD/$environment.log
cd "$CROSSPOINT"
if ! "$VENV/bin/pio" run -e "$environment" >"$log" 2>&1; then
  tail -40 "$log"
  fail "build of $environment (full log: $log)"
fi
grep -E '^(RAM|Flash):' "$log" | tail -2

warnings=$(grep -E '^(src/(tailscale|boot_guard)|.*/module/tailscale_link)/.*warning:' "$log" || true)
[ -z "$warnings" ] || fail "our code has warnings: $warnings"
