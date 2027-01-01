#!/usr/bin/env bash
# Connection tests in the emulator, against the private tailnet that
# scripts/test_network.sh runs on this computer. Each scenario is a list of
# steps in tests/emulator/ with its own memory card and flash image.
# usage: scripts/test_connection.sh [scenario...]   (default: all but the slow
#        ones, three at a time; "slow" stands for those, up to an hour each)
. "$(dirname "$0")/common.sh"
RELEASE=$CROSSPOINT/.pio/build/x4pro-tailscale
TEST=$CROSSPOINT/.pio/build/x4pro-tailscale-test
OUT=$BUILD/connection
SCENARIOS=(off sign_in sign_in_pt bad_key rejected_key connect cycles catalog catalog_https catalog_large
  catalog_name catalog_split catalog_silent catalog_blocked catalog_blocked_pt catalog_outside region rejected_key_pt
  check check_name check_refused check_no_answer check_no_name check_no_server check_refused_pt expired_sign_in transfer
  sync_blocked sync_blocked_pt sync_name   sync_login sync sync_pull sync_sleep sync_wake sync_bluetooth cancel no_internet wifi_loss)
SLOW_SCENARIOS=(many_cycles long_session)
PARALLEL=${PARALLEL:-3}
TRANSFER_PORT=8089  # Where the "transfer" scenario reaches the reader's own web server

export EINK_QEMU_BIN=$EINK_QEMU/build
use_sync_server() {  # card directory, URL
  printf '{"cfgVersion":3,"username":"reader","password":"example-password","serverUrl":"%s","serverType":0,"syncBehavior":1,"syncOnSleep":true}' \
    "$2" >"$1/.crosspoint/koreader.json"
}

make_card() {  # directory, scenario
  local card=$1 server
  mkdir -p "$card/.crosspoint"
  cp "$ROOT/tests/emulator/wifi.json" "$card/.crosspoint/"
  case $2 in
    off | sign_in* | sync_blocked* | catalog_blocked* | catalog_outside) ;;
    bad_key) echo "this is not a key" >"$card/tailscale-key.txt" ;;
    rejected_key*) printf 'hskey-auth-%012d-%064d\n' 0 0 >"$card/tailscale-key.txt" ;;
    *) "$ROOT/scripts/test_network.sh" key >"$card/tailscale-key.txt" ;;
  esac
  [[ $2 != *_pt ]] || echo '{"language":"PT"}' >"$card/.crosspoint/settings.json"
  [ "$2" != transfer ] || echo '{"pluginsEnabled":1}' >"$card/.crosspoint/settings.json"
  # A remote that never answers is enough to keep the Bluetooth radio busy.
  [ "$2" != sync_bluetooth ] ||
    echo '{"blePageTurnerEnabled":1,"blePeerAddr":"00:00:5e:00:53:01","blePeerName":"Example"}' \
      >"$card/.crosspoint/settings.json"
  # Otherwise the reader sleeps, and disconnects, after 10 minutes without use.
  [ "$2" != long_session ] || echo '{"sleepTimeoutMinutes":31}' >"$card/.crosspoint/settings.json"
  server=$("$ROOT/scripts/test_network.sh" address)
  case $2 in
    sync*)
      # One book per scenario, because the server knows a book by its file name.
      python3 "$ROOT/tests/emulator/make_book.py" "$card/$2.epub"
      [ "$2" != sync_name ] || server=sync.home.example
      use_sync_server "$card" "http://$server:8087"
      return 0
      ;;
    check) use_sync_server "$card" "http://$server:8087" ;;
    check_name) use_sync_server "$card" https://catalog.home.example:8086 ;;
    check_refused*) use_sync_server "$card" "http://$server:9" ;;
    check_no_answer) use_sync_server "$card" http://100.64.255.254:8087 ;;  # Nobody has this address
    check_no_name) use_sync_server "$card" http://unknown.home.example ;;
  esac
  case $2 in
    off | catalog_outside) server=http://10.0.2.2:8085/ ;;
    catalog | catalog_blocked*) server=http://$server:8085/ ;;
    catalog_large) server=http://$server:8085/large ;;
    catalog_https) server=https://$server:8086/ ;;
    # By name: from the name server for everything, from the one for a domain, and without an answer
    catalog_name) server=https://catalog.home.example:8086/ ;;
    catalog_split) server=http://catalog.office.example:8085/ ;;
    catalog_silent) server=http://silent.home.example:8085/ ;;
    *) return 0 ;;
  esac
  printf '{"servers":[{"name":"Tailnet","url":"%s"}]}' "$server" >"$card/.crosspoint/opds.json"
}

document_id() { printf %s "$1.epub" | md5sum | cut -d' ' -f1; }  # As CrossPoint's "Filename" matching

# The position another device left on the sync server: the middle of the book.
put_progress() {  # scenario
  "$ROOT/scripts/test_network.sh" sync-api /syncs/progress -X PUT -H "Content-Type: application/json" -d "{
    \"document\": \"$(document_id "$1")\", \"progress\": \"/body/DocFragment[5]/body/p[10]/text().0\",
    \"percentage\": 0.53, \"device\": \"Example phone\", \"device_id\": \"example\"}" >/dev/null
}

uploaded_progress() {  # scenario: fails unless the reader's own position is on the server
  "$ROOT/scripts/test_network.sh" sync-api "/syncs/progress/$(document_id "$1")" |
    python3 -c 'import json,sys; p = json.load(sys.stdin); sys.exit(p.get("device") != "CrossPoint" or p["percentage"] <= 0)'
}

# Asks the reader's web page for what a stranger on the same Wi-Fi could ask for.
reader_page() { curl -sS -m 30 --noproxy 127.0.0.1 "$@"; }
relay_status() {  # URL: what the reader's plugin function gets from it, or nothing
  reader_page -D - -o /dev/null -H 'Content-Type: application/json' -d "{\"plugin\":\"example\",\"url\":\"$1\"}" \
    "http://127.0.0.1:$TRANSFER_PORT/api/relay" | tr -d '\r' | sed -n 's/^X-Relay-Status: //p'
}
send_file() {  # file, folder: fails unless the reader keeps it
  reader_page -f -o /dev/null -F "file=@$1" "http://127.0.0.1:$TRANSFER_PORT/upload?path=$2&overwrite=1" 2>/dev/null
}
play_stranger() {  # output directory
  local files=$1/stranger address
  until reader_page -f -o /dev/null "http://127.0.0.1:$TRANSFER_PORT/api/status" 2>/dev/null; do sleep 1; done
  mkdir -p "$files"
  for name in book.txt settings.json tailscale-key.txt; do echo '{}' >"$files/$name"; done
  address=$("$ROOT/scripts/test_network.sh" address)
  [ "$(relay_status http://10.0.2.2:8085/)" = 200 ] || { echo "the function under test does not work"; return 1; }
  [ -z "$(relay_status "http://$address:8085/")" ] || { echo "a stranger reached the tailnet"; return 1; }
  send_file "$files/book.txt" / || { echo "a file did not arrive"; return 1; }
  ! send_file "$files/settings.json" /.crosspoint || { echo "a stranger changed the settings"; return 1; }
  ! send_file "$files/tailscale-key.txt" / || { echo "a stranger replaced the key file"; return 1; }
}

# Reads the code on the screen and approves the reader, as its owner would do with a phone.
approve_sign_in() {  # output directory, python
  local picture=$1/shots/sign-in.png
  until [ -s "$picture" ]; do sleep 1; done
  sleep 1  # The picture may still be on its way to the disk
  "$ROOT/scripts/test_network.sh" approve "$("$2" "$ROOT/tests/emulator/read_qr.py" "$picture")"
}

expire_and_approve() {  # output directory, python
  until grep -qs '\[TS\] Stopped, error=0' "$1/log.txt"; do sleep 1; done
  "$ROOT/scripts/test_network.sh" expire
  approve_sign_in "$@"
}

run_scenario() {
  local name=$1 firmware=$TEST put=() item steps
  local helper= network=()
  steps=${name%_https}
  [ "$name" = check_no_name ] || steps=${steps%_name}
  [ "$name" != check_no_server ] || steps=check_no_name
  steps=${steps%_split}
  steps=${steps%_pt}
  steps=${steps%_bluetooth}
  case $name in off | bad_key) firmware=$RELEASE ;; esac
  rm -rf "${OUT:?}/$name" "$OUT/$name.card"
  make_card "$OUT/$name.card" "$name"
  [ "$name" != sync_pull ] || put_progress "$name"
  for item in "$OUT/$name.card/.crosspoint" "$OUT/$name.card"/*.{txt,epub}; do
    [ -e "$item" ] && put+=(--put "$item")
  done
  case $name in
    sign_in*) approve_sign_in "$OUT/$name" "$VENV/bin/python" & helper=$! ;;
    transfer)
      network=("X4NET=-nic user,model=esp32_wifi,hostfwd=tcp:127.0.0.1:$TRANSFER_PORT-:80")
      play_stranger "$OUT/$name" & helper=$!
      ;;
    expired_sign_in) expire_and_approve "$OUT/$name" "$VENV/bin/python" & helper=$! ;;
  esac
  if env "${network[@]}" "$EINK_QEMU/eink-qemu/cli" run "$firmware" --machine x4pro --wifi --sleep on "${put[@]}" \
    --out "$OUT/$name" --script "$ROOT/tests/emulator/$steps.steps" >"$OUT/$name.log" 2>&1 &&
    { [ "$name" != transfer ] || wait "$helper"; } &&
    { [ "$name" != region ] || "$ROOT/scripts/test_network.sh" relays | grep -qw test5; } &&
    { [[ ! $name =~ ^sync(_name|_sleep|_wake|_bluetooth)?$ ]] || uploaded_progress "$name"; }; then
    echo "ok   $name"
  else
    [ -z "$helper" ] || kill "$helper" 2>/dev/null || true
    echo "FAIL $name (see $OUT/$name)"
    return 1
  fi
}

[ -d "$RELEASE" ] && [ -d "$TEST" ] || fail "run scripts/build.sh and scripts/build.sh x4pro-tailscale-test first"
mkdir -p "$OUT"
[ $# -gt 0 ] || set -- "${SCENARIOS[@]}"
[ "$1" != slow ] || set -- "${SLOW_SCENARIOS[@]}"
failed=0
together=()
for name in "$@"; do
  # Alone, because it ends the registration of the reader that registered last
  if [[ $name = expired* ]]; then run_scenario "$name" || failed=1; else together+=("$name"); fi
done
set -- "${together[@]}"
while [ $# -gt 0 ]; do
  jobs=()
  for name in "${@:1:PARALLEL}"; do
    run_scenario "$name" &
    jobs+=($!)
  done
  shift "${#jobs[@]}"
  for job in "${jobs[@]}"; do wait "$job" || failed=1; done
done
exit "$failed"
