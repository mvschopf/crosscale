#!/usr/bin/env bash
# Compiles and runs the tests that do not need the device.
. "$(dirname "$0")/common.sh"
[ -d "$MICROLINK" ] || fail "run scripts/fetch.sh first"
mkdir -p "$BUILD/tests"
tests=$ROOT/tests/host
link=$ROOT/module/tailscale_link/src
guard=$ROOT/module/boot_guard
updates=$ROOT/module/updates

run_test() {  # name, sanitizers, our source files...
  local name=$1 sanitizers=$2
  shift 2
  "${CXX:-g++}" -std=c++20 -Wall -Wextra -Werror -g -pthread "-fsanitize=$sanitizers" \
    -I"$tests/stubs" -I"$link" -I"$guard" -I"$updates" -I"$MICROLINK/components/microlink/include" \
    "$tests/test_$name.cpp" "$tests/support.cpp" "$@" -o "$BUILD/tests/$name"
  "$BUILD/tests/$name"
}

run_test logic address,undefined "$link"/{ConnectionMachine,AuthKey}.cpp
run_test settings address,undefined "$link"/{TailscaleSettings,AuthKey}.cpp
run_test adapter address,undefined "$link"/{LinkState,MicrolinkAdapter,PeerProbe}.cpp
run_test names address,undefined "$link"/{DnsMessage,NameRoutes}.cpp
run_test guard address,undefined "$link"/{ServerGuard,ServerAddress}.cpp
run_test places address,undefined "$link"/ServerPlaces.cpp
run_test updates address,undefined "$updates"/Release.cpp
run_test boot_guard address,undefined "$guard"/{CrashCounter,AppImage}.cpp
connection=("$link"/{TailscaleConnection,ConnectionMachine,LinkState,MicrolinkAdapter,PeerProbe}.cpp)
run_test connection address,undefined "${connection[@]}"
run_test connection thread "${connection[@]}"
