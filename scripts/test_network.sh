#!/usr/bin/env bash
# A private tailnet on this computer for connection tests: a Headscale control
# server, a relay, and one Tailscale client that serves a small book catalog and
# a CrossPoint Sync server.
# Only invented keys exist here. Needs root, because MicroLink's control
# connection always uses port 80.
# usage: scripts/test_network.sh start [relay]|key|address|relays|names|sync-api|expire|approve|status|stop
#   start relay: the client uses only the relay, as when no direct path exists
#   relays: the relay region of each reader, as the other devices see it
#   names: the names that readers asked the test network's name server for
#   expire: ends the registration of the reader that registered last
#   approve URL: lets in the reader that shows this address
#   sync-api PATH [curl options]: a request to the sync server as the test user
. "$(dirname "$0")/common.sh"
NET=$BUILD/net
STATE=$NET/state
SOCKET=$STATE/tailscaled.sock
CATALOG_PORT=8085
CATALOG_TLS_PORT=8086
SYNC_PORT=8087
RELAY_PORT=8443
SECOND_RELAY_PORT=8444   # Region 5, for the region choice
SYNC_USER=reader
SYNC_PASSWORD=example-password
EMULATED_HOST=10.0.2.2   # How the emulated reader sees this computer
hs() { "$NET/headscale" -c "$STATE/config.yaml" "$@"; }
ts() { "$NET/tailscale" --socket="$SOCKET" "$@"; }

new_key() {  # extra options...
  local user
  user=$(hs users list -o json | python3 -c 'import json,sys; print(json.load(sys.stdin)[0]["id"])')
  hs preauthkeys create --user "$user" --expiration 1h "$@" -o json |
    python3 -c 'import json,sys; print(json.load(sys.stdin)["key"])'
}

sync_key() { printf %s "$SYNC_PASSWORD" | md5sum | cut -d' ' -f1; }
sync_api() {  # path, curl options...
  local path=$1
  shift
  curl -fsS -H "x-auth-user: $SYNC_USER" -H "x-auth-key: $(sync_key)" "$@" "http://localhost:$SYNC_PORT$path"
}

stop() {
  local pid
  for pid in "$STATE"/*.pid; do
    [ -f "$pid" ] || continue
    kill "$(cat "$pid")" 2>/dev/null || true
    rm -f "$pid"
  done
}

background() {  # name, command...
  local name=$1
  shift
  nohup "$@" >"$STATE/$name.log" 2>&1 &
  echo $! >"$STATE/$name.pid"
}

# The relay's certificate comes from an invented authority that only the test
# build trusts, so certificate checks stay on. Kept between runs, because a new
# authority needs a new test build.
make_relay_certificate() {
  local certs=$STATE/relay
  mkdir -p "$certs"
  if [ ! -f "$certs/$EMULATED_HOST.crt" ]; then
    openssl req -x509 -newkey rsa:2048 -nodes -days 365 -subj "/O=Test/CN=Test relay authority" \
      -keyout "$certs/ca.key" -out "$certs/ca.pem" 2>/dev/null
    openssl req -newkey rsa:2048 -nodes -subj "/CN=$EMULATED_HOST" \
      -keyout "$certs/$EMULATED_HOST.key" -out "$certs/relay.csr" 2>/dev/null
    openssl x509 -req -in "$certs/relay.csr" -CA "$certs/ca.pem" -CAkey "$certs/ca.key" -days 365 \
      -extfile <(echo "subjectAltName=IP:$EMULATED_HOST") -out "$certs/$EMULATED_HOST.crt" 2>/dev/null
  fi
}

start() {
  [ -x "$NET/headscale" ] || fail "run scripts/setup_test_network.sh first"
  mkdir -p "$STATE"
  stop
  rm -f "$STATE"/db.sqlite* "$STATE"/tailscaled.state "$STATE"/sync.db*
  sed "s|@STATE@|$STATE|g" "$ROOT/tests/network/headscale.yaml" >"$STATE/config.yaml"
  cp "$ROOT/tests/network/derp.yaml" "$STATE/"
  make_relay_certificate
  background relay "$NET/derper" -a ":$RELAY_PORT" -hostname "$EMULATED_HOST" -certmode manual \
    -certdir "$STATE/relay" -c "$STATE/relay/derper.json" -http-port -1
  background relay5 "$NET/derper" -a ":$SECOND_RELAY_PORT" -hostname "$EMULATED_HOST" -certmode manual \
    -certdir "$STATE/relay" -c "$STATE/relay/derper5.json" -http-port -1 -stun=false
  background headscale "$NET/headscale" -c "$STATE/config.yaml" serve
  local i
  for i in $(seq 50); do curl -fsS "http://127.0.0.1/health" >/dev/null 2>&1 && break; sleep 0.2; done
  hs users create test >/dev/null

  local public_key
  public_key=$(curl -fsS "http://127.0.0.1/key?v=131" |
    python3 -c 'import json,sys; print(json.load(sys.stdin)["publicKey"].removeprefix("mkey:"))')
  "$VENV/bin/python" "$ROOT/tests/network/server_header.py" "$EMULATED_HOST" "$public_key" "$STATE/relay/ca.pem" \
    >"$STATE/microlink_test_server.h"
  # Copy only when it changes, to avoid needless compilation.
  cmp -s "$STATE/microlink_test_server.h" "$MICROLINK/components/microlink/microlink_test_server.h" ||
    cp "$STATE/microlink_test_server.h" "$MICROLINK/components/microlink/"

  # CrossPoint accepts any certificate for catalogs, so an invented one is enough.
  openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=catalog.test \
    -keyout "$STATE/catalog.key" -out "$STATE/catalog.crt" 2>/dev/null
  background catalog python3 "$ROOT/tests/network/catalog.py" "$CATALOG_PORT" "$CATALOG_TLS_PORT" \
    "$STATE/catalog.crt" "$STATE/catalog.key"
  background dns python3 "$ROOT/tests/network/dns.py" 100.64.0.1
  background sync env DATABASE_PATH="$STATE/sync.db" PORT="$SYNC_PORT" METADATA_API=false \
    node "$NET/crosspoint-sync/dist/index.js"
  local relay_only=false
  [ "${1:-}" != relay ] || relay_only=true
  background tailscaled env TS_NO_LOGS_NO_SUPPORT=true SSL_CERT_FILE="$STATE/relay/ca.pem" \
    TS_DEBUG_ALWAYS_USE_DERP="$relay_only" "$NET/tailscaled" --tun=userspace-networking \
    --state="$STATE/tailscaled.state" --socket="$SOCKET" --statedir="$STATE" --port=41641
  sleep 1
  ts up --login-server=http://127.0.0.1 --auth-key="$(new_key)" --hostname=test-server --timeout=30s
  sync_api /users/create -X POST -H "Content-Type: application/json" \
    -d "{\"username\":\"$SYNC_USER\",\"password\":\"$(sync_key)\"}" >/dev/null
  echo "server: $(ts ip -4)"
}

case "${1:-}" in
  start) shift; start "$@" ;;
  key) shift; new_key "$@" ;;
  address) ts ip -4 ;;
  relays) ts status --json | python3 -c 'import json,sys; print(*(p["Relay"] for p in (json.load(sys.stdin)["Peer"] or {}).values()))' ;;
  names) cat "$STATE/dns.log" ;;
  expire)
    hs nodes expire --force -i "$(hs nodes list -o json | python3 -c 'import json,sys; print(max(n["id"] for n in json.load(sys.stdin)))')" >/dev/null
    ;;
  approve)
    # The address ends with the identifier of the request
    hs auth register --auth-id "${2##*/}" --user "$(hs users list -o json | python3 -c 'import json,sys; print(json.load(sys.stdin)[0]["name"])')" >/dev/null
    ;;
  sync-api) shift; sync_api "$@" ;;
  status) ts status; hs nodes list ;;
  stop) stop ;;
  *) fail "usage: test_network.sh start [relay]|key|address|relays|names|sync-api|expire|approve|status|stop" ;;
esac
