#!/usr/bin/env bash
# The single verification command: line limit, formatting, static analysis, host
# tests, secrets, changelog, and the X4 Pro build. Run scripts/fetch.sh first.
. "$(dirname "$0")/common.sh"
MAX_LINES=500
[ -x "$VENV/bin/clang-format" ] || fail "run scripts/fetch.sh first"
cd "$ROOT"
mapfile -t sources < <(find module integration tests -name '*.c' -o -name '*.cpp' -o -name '*.h')

step "Line limit ($MAX_LINES)"
for file in "${sources[@]}"; do
  lines=$(wc -l <"$file")
  [ "$lines" -le "$MAX_LINES" ] || fail "$file has $lines lines"
done

step "Formatting"
"$VENV/bin/clang-format" --dry-run --Werror "${sources[@]}"

step "Static analysis"
# CrashCounter lives in memory that must keep its contents, so it has no constructor.
cppcheck --quiet --std=c++20 --language=c++ --enable=warning,style,performance,portability \
  --suppress=missingIncludeSystem --inline-suppr --error-exitcode=1 \
  -Itests/host/stubs -Imodule/tailscale_link/src -I"$MICROLINK/components/microlink/include" \
  --suppress="noConstructor:*/CrashCounter.h" --suppress="*:$MICROLINK/*" module

step "Secrets"
if grep -rnE '[th]skey-[a-z]+-[A-Za-z0-9]{8,}' --exclude-dir=build --exclude-dir=dist .; then
  fail "something that looks like an auth key is in the project"
fi

step "Changelog"
# The newest entry must be this version, with a one-line summary right after the heading.
newest=$(grep -m1 -A2 '^## ' CHANGELOG.md)
[[ $newest =~ ^"## $PROJECT_VERSION - "[0-9]{4}-[0-9]{2}-[0-9]{2}$'\n\n'[A-Z] ]] ||
  fail "CHANGELOG.md does not start with an entry and a summary line for $PROJECT_VERSION"

step "Originals changed only by our patches"
for name in crosspoint microlink; do
  [ "$(changes_in_patches "$name" || true)" = "$(changes_in_checkout "$name" "$BUILD/$name" || true)" ] ||
    fail "build/$name differs from the original plus patches/"
done

step "Host tests"
"$ROOT/scripts/test_host.sh"

step "X4 Pro build"
"$ROOT/scripts/build.sh"
if grep -qaF 10.0.2.2 "$CROSSPOINT/.pio/build/x4pro-tailscale/firmware.bin"; then
  fail "the release build contains the test server's address"
fi

printf '\nAll checks passed. Next: scripts/emulate.sh\n'
