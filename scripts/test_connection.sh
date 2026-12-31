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
SCENARIOS=(off no_key bad_key rejected_key connect cycles catalog catalog_https catalog_large
  catalog_name catalog_split catalog_silent region rejected_key_pt
  sync_login sync sync_pull sync_sleep sync_wake sync_bluetooth cancel no_internet wifi_loss)
SLOW_SCENARIOS=(many_cycles long_session)
PARALLEL=${PARALLEL:-3}

export EINK_QEMU_BIN=$EINK_QEMU/build
make_card() {  # directory, scenario
  local card=$1 server
  mkdir -p "$card/.crosspoint"
  cp "$ROOT/tests/emulator/wifi.json" "$card/.crosspoint/"
  case $2 in
    off | no_key) ;;
    bad_key) echo "this is not a key" >"$card/tailscale-key.txt" ;;
    rejected_key*) printf 'hskey-auth-%012d-%064d\n' 0 0 >"$card/tailscale-key.txt" ;;
    *) "$ROOT/scripts/test_network.sh" key >"$card/tailscale-key.txt" ;;
  esac
  [ "$2" != rejected_key_pt ] || echo '{"language":"PT"}' >"$card/.crosspoint/settings.json"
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
      printf '{"cfgVersion":3,"username":"reader","password":"example-password","serverUrl":"http://%s:8087","serverType":0,"syncBehavior":1,"syncOnSleep":true}' \
        "$server" >"$card/.crosspoint/koreader.json"
      return 0
      ;;
    off) server=http://10.0.2.2:8085/ ;;
    catalog) server=http://$server:8085/ ;;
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

run_scenario() {
  local name=$1 firmware=$TEST put=() item steps
  steps=${name%_https}
  steps=${steps%_name}
  steps=${steps%_split}
  steps=${steps%_pt}
  steps=${steps%_bluetooth}
  case $name in off | no_key | bad_key) firmware=$RELEASE ;; esac
  rm -rf "${OUT:?}/$name" "$OUT/$name.card"
  make_card "$OUT/$name.card" "$name"
  [ "$name" != sync_pull ] || put_progress "$name"
  for item in "$OUT/$name.card/.crosspoint" "$OUT/$name.card"/*.{txt,epub}; do
    [ -e "$item" ] && put+=(--put "$item")
  done
  if "$EINK_QEMU/eink-qemu/cli" run "$firmware" --machine x4pro --wifi --sleep on "${put[@]}" \
    --out "$OUT/$name" --script "$ROOT/tests/emulator/$steps.steps" >"$OUT/$name.log" 2>&1 &&
    { [ "$name" != region ] || "$ROOT/scripts/test_network.sh" relays | grep -qw test5; } &&
    { [[ ! $name =~ ^sync(_sleep|_wake|_bluetooth)?$ ]] || uploaded_progress "$name"; }; then
    echo "ok   $name"
  else
    echo "FAIL $name (see $OUT/$name)"
    return 1
  fi
}

[ -d "$RELEASE" ] && [ -d "$TEST" ] || fail "run scripts/build.sh and scripts/build.sh x4pro-tailscale-test first"
mkdir -p "$OUT"
[ $# -gt 0 ] || set -- "${SCENARIOS[@]}"
[ "$1" != slow ] || set -- "${SLOW_SCENARIOS[@]}"
failed=0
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
