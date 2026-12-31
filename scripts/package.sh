#!/usr/bin/env bash
# Creates the project's .zip in dist/ without downloads, build output, logs or
# binaries, and copies the release firmware beside it with the version in its name.
. "$(dirname "$0")/common.sh"
package=$ROOT/dist/$PROJECT_NAME.zip
staging=$(mktemp -d)
trap 'rm -rf "$staging"' EXIT
mkdir -p "$ROOT/dist" "$staging/$PROJECT_NAME"
rm -f "$package"
tar -C "$ROOT" --exclude=./build --exclude=./dist --exclude=__pycache__ --exclude='*.log' --exclude='*.bin' -c . |
  tar -C "$staging/$PROJECT_NAME" -x
(cd "$staging" && zip -qr "$package" "$PROJECT_NAME")
unzip -l "$package"
cp "$CROSSPOINT/.pio/build/x4pro-tailscale/firmware.bin" \
  "$ROOT/dist/$PROJECT_NAME-$PROJECT_VERSION-x4pro.bin"  # The name that readers look for
