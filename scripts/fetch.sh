#!/usr/bin/env bash
# Downloads the originals at the exact versions in versions.env into build/,
# then applies our patches and adds our integration files.
# usage: scripts/fetch.sh [--github-libs]
#   --github-libs  take CrossPoint's registry libraries from GitHub instead, for
#                  networks that block api.registry.platformio.org
. "$(dirname "$0")/common.sh"

checkout() {  # directory, repository, commit
  if [ ! -d "$1/.git" ]; then
    git init -q "$1"
    git -C "$1" remote add origin "$2"
  fi
  if [ "$(git -C "$1" rev-parse -q --verify HEAD || true)" != "$3" ]; then
    git -C "$1" fetch -q --depth 1 origin "$3"
    git -C "$1" checkout -q --detach "$3"
  fi
}

mkdir -p "$BUILD"
step "CrossPoint $CROSSPOINT_TAG"
checkout "$CROSSPOINT" "$CROSSPOINT_REPO" "$CROSSPOINT_COMMIT"
git -C "$CROSSPOINT" submodule update -q --init --recursive --depth 1
step "MicroLink"
checkout "$MICROLINK" "$MICROLINK_REPO" "$MICROLINK_COMMIT"

step "Patches"
for name in crosspoint microlink; do
  if [ -z "$(git -C "$BUILD/$name" status --porcelain --untracked-files=no)" ]; then
    for patch in "$ROOT/patches/$name"-*.patch; do
      git -C "$BUILD/$name" apply --check "$patch" || fail "$(basename "$patch") does not apply"
      git -C "$BUILD/$name" apply "$patch"
    done
  elif [ "$(changes_in_patches "$name")" != "$(changes_in_checkout "$name" "$BUILD/$name")" ]; then
    fail "build/$name has changes that are not in patches/"
  fi
done
install_integration

step "Build tools"
[ -d "$VENV" ] || python3 -m venv "$VENV"
"$VENV/bin/pip" install -q "$PLATFORMIO_CORE_URL" "clang-format==$CLANG_FORMAT_VERSION" \
  -r "$CROSSPOINT/requirements.txt"

if [ "${1:-}" = --github-libs ]; then
  step "Libraries from GitHub"
  python3 "$ROOT/scripts/seed_libs.py" "$CROSSPOINT/.pio/libdeps/x4pro-tailscale"
  for environment in x4pro-gh_release x4pro-tailscale-test; do
    mkdir -p "$CROSSPOINT/.pio/libdeps/$environment"
    cp -a "$CROSSPOINT/.pio/libdeps/x4pro-tailscale/." "$CROSSPOINT/.pio/libdeps/$environment/"
  done
fi
