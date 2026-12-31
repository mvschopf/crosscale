#!/usr/bin/env bash
# Downloads Headscale (checksum verified) and compiles a Tailscale client, a relay
# and the CrossPoint Sync server for scripts/test_network.sh. Linux x86-64 only.
# Needs Go and Node 22.13 or newer.
. "$(dirname "$0")/common.sh"
NET=$BUILD/net
mkdir -p "$NET"

step "Headscale $HEADSCALE_VERSION"
file=headscale_${HEADSCALE_VERSION}_linux_amd64
url=https://github.com/juanfont/headscale/releases/download/v$HEADSCALE_VERSION
curl -fsSL -o "$NET/$file" "$url/$file"
curl -fsSL "$url/checksums.txt" | grep " $file\$" >"$NET/headscale.sha256"
(cd "$NET" && sha256sum -c headscale.sha256)
install -m 755 "$NET/$file" "$NET/headscale"
rm "$NET/$file"

step "Tailscale $TAILSCALE_VERSION"
source=$NET/tailscale-source
[ -d "$source" ] ||
  git -c advice.detachedHead=false clone -q --depth 1 --branch "v$TAILSCALE_VERSION" \
    https://github.com/tailscale/tailscale.git "$source"
(cd "$source" && CGO_ENABLED=0 go build -o "$NET/" ./cmd/tailscale ./cmd/tailscaled ./cmd/derper)

step "CrossPoint Sync server"
sync=$NET/crosspoint-sync
if [ ! -d "$sync/.git" ]; then
  git init -q "$sync"
  git -C "$sync" remote add origin "$SYNC_SERVER_REPO"
fi
git -C "$sync" fetch -q --depth 1 origin "$SYNC_SERVER_COMMIT"
git -C "$sync" -c advice.detachedHead=false checkout -q "$SYNC_SERVER_COMMIT"
(cd "$sync" && npm ci --ignore-scripts --no-audit --no-fund && npm run build)

step "Tools for certificates and QR codes"
"$VENV/bin/pip" install -q --disable-pip-version-check cryptography==51.0.1 opencv-python-headless==4.12.0.88
