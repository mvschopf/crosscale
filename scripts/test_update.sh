#!/usr/bin/env bash
# "Check for Updates" in the emulator, against a server on this computer that answers
# like GitHub. The test build trusts only an invented certificate authority, which
# scripts/test_network.sh makes; run "scripts/test_network.sh start" once before.
# usage: scripts/test_update.sh [scenario...]   (default: all, one after the other)
. "$(dirname "$0")/common.sh"
RELEASE=$CROSSPOINT/.pio/build/x4pro-tailscale
TEST=$CROSSPOINT/.pio/build/x4pro-tailscale-test
CERTS=$BUILD/net/state/relay
OUT=$BUILD/update
PORT=8088
SCENARIOS=(no_release no_file same wrong_authority wrong_name http cut wrong_model install crash)
RETURNS='returning to the firmware in app0'
export EINK_QEMU_BIN=$EINK_QEMU/build
server=
trap '[ -z "$server" ] || kill "$server" 2>/dev/null || true' EXIT

invent_certificate() {  # name, subject, alternative name, openssl options...
  local name=$1 subject=$2 alternative=$3
  shift 3
  openssl req -newkey rsa:2048 -nodes -subj "$subject" -keyout "$OUT/$name.key" -out "$OUT/$name.csr" 2>/dev/null
  openssl x509 -req -in "$OUT/$name.csr" -days 2 -extfile <(echo "subjectAltName=$alternative") \
    -out "$OUT/$name.crt" "$@" 2>/dev/null
}

serve() {  # mode, certificate without extension, argument
  [ -z "$server" ] || { kill "$server" 2>/dev/null; wait "$server" 2>/dev/null || true; }
  python3 "$ROOT/tests/network/release.py" "$PORT" "$2.crt" "$2.key" "$1" "${3:-}" 2>"$OUT/$name.server" &
  server=$!
  sleep 1
  kill -0 "$server" || fail "the server did not start: see $OUT/$name.server"
}

emulate() {  # steps
  "$EINK_QEMU/eink-qemu/cli" run "$TEST" --machine x4pro --wifi --sleep on --no-crash-check \
    --put "$OUT/card/.crosspoint" --out "$OUT/$name" --script "$ROOT/tests/emulator/$1.steps" >"$OUT/$name.log" 2>&1
}

logged() { grep -aqE "$1" "$OUT/$name/log.txt"; }
asked() { grep -q "$1" "$OUT/$name.server"; }

run_scenario() {
  local good=$CERTS/10.0.2.2
  case $name in
    no_release) serve no_release "$good" && emulate update_check && asked latest ;;
    no_file) serve no_file "$good" "$TEST/firmware.bin" && emulate update_check && logged 'No crosscale-9.9.9-x4pro.bin asset' ;;
    same) serve same "$good" "$PROJECT_VERSION" && emulate update_check && asked latest ;;
    wrong_authority) serve offer "$OUT/wrong_authority" "$TEST/firmware.bin" && emulate update_check &&
      logged 'No verified connection' && ! asked latest ;;
    wrong_name) serve offer "$OUT/wrong_name" "$TEST/firmware.bin" && emulate update_check &&
      logged 'No verified connection' && ! asked latest ;;
    http) serve http "$good" "$TEST/firmware.bin" && emulate update_failed && logged 'Redirect refused' && ! asked /file ;;
    cut) serve cut "$good" "$TEST/firmware.bin" && emulate update_failed && logged 'install failed \(download\)' && asked /file ;;
    wrong_model) serve offer "$good" "$OUT/wrong_model.bin" && emulate update_failed && logged 'wrong board: image=x4prx' ;;
    install)  # Offers the release build. It does not reserve memory, which tells the two apart.
      serve offer "$good" "$RELEASE/firmware.bin" && emulate update_install && ! logged 'GUARD|Guru Meditation' &&
        [ "$(grep -ac ESP-ROM "$OUT/$name/log.txt")" = 2 ] && [ "$(grep -ac 'TEST] Reserved' "$OUT/$name/log.txt")" = 1 ]
      ;;
    crash) serve offer "$good" "$OUT/crash.bin" && emulate update_install && logged "$RETURNS" &&
      [ "$(grep -ac 'Guru Meditation' "$OUT/$name/log.txt")" = 3 ] ;;
    *) fail "unknown scenario $name" ;;
  esac
}

[ -d "$RELEASE" ] && [ -d "$TEST" ] || fail "run scripts/build.sh and scripts/build.sh x4pro-tailscale-test first"
[ -f "$CERTS/ca.key" ] || fail "run scripts/test_network.sh start first"
[ $# -gt 0 ] || set -- "${SCENARIOS[@]}"
mkdir -p "$OUT/card/.crosspoint"
cp "$ROOT/tests/emulator/wifi.json" "$OUT/card/.crosspoint/"
openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj "/O=Test/CN=Unknown authority" \
  -keyout "$OUT/unknown.key" -out "$OUT/unknown.pem" 2>/dev/null
invent_certificate wrong_authority /CN=10.0.2.2 IP:10.0.2.2 -CA "$OUT/unknown.pem" -CAkey "$OUT/unknown.key"
invent_certificate wrong_name /CN=other.example DNS:other.example -CA "$CERTS/ca.pem" -CAkey "$CERTS/ca.key"
python3 "$ROOT/scripts/break_firmware.py" "$TEST" _Z5setupv crash "$OUT/crash.bin"
sed 's/CROSSPOINT-BOARD-V1:x4pro;/CROSSPOINT-BOARD-V1:x4prx;/' "$TEST/firmware.bin" >"$OUT/wrong_model.bin"
failed=0
for name in "$@"; do
  rm -rf "${OUT:?}/$name"
  if run_scenario; then echo "ok   $name"; else echo "FAIL $name (see $OUT/$name)"; failed=1; fi
done
exit "$failed"
