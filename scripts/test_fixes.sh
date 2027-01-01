#!/usr/bin/env bash
# Shows that the host tests notice when a fix is missing: takes each fix out of a
# copy of our sources and expects its test to fail.
. "$(dirname "$0")/common.sh"
COPY=$BUILD/tests/without_fix
tests=$ROOT/tests/host
failed=0

without() {  # what is missing, file, sed expression, test, our source files...
  local what=$1 file=$2 change=$3 name=$4
  shift 4
  rm -rf "$COPY"
  cp -a "$ROOT/module/tailscale_link/src" "$COPY"
  sed -i "$change" "$COPY/$file"
  ! cmp -s "$COPY/$file" "$ROOT/module/tailscale_link/src/$file" || fail "nothing changed for: $what"
  "${CXX:-g++}" -std=c++20 -g -pthread -fsanitize=address,undefined \
    -I"$tests/stubs" -I"$COPY" -I"$MICROLINK/components/microlink/include" \
    "$tests/test_$name.cpp" "$tests/support.cpp" "${@/#/$COPY/}" -o "$COPY/test"
  # The time limit covers the endless wait that one of the fixes removed.
  if ASAN_OPTIONS=detect_leaks=0 timeout 60 "$COPY/test" >"$COPY/result" 2>&1; then
    echo "NOT NOTICED: $what"
    failed=1
  else
    echo "noticed: $what -> $(grep -m1 FAIL "$COPY/result" || echo "stopped by the time limit")"
  fi
}

adapter=(LinkState.cpp MicrolinkAdapter.cpp PeerProbe.cpp)
connection=(TailscaleConnection.cpp ConnectionMachine.cpp "${adapter[@]}")
without "overwriting the key file" TailscaleSettings.cpp \
  's/if (!overwriteKeyFile())/if (false \&\& !overwriteKeyFile())/' settings TailscaleSettings.cpp AuthKey.cpp
without "wiping the key after registration" TailscaleConnection.cpp \
  's/  adapter.forgetKey();/  static_cast<void>(adapter);/' connection "${connection[@]}"
without "wiping the key when MicroLink is stuck" MicrolinkAdapter.cpp \
  '/^void MicrolinkAdapter::abandon/,/^}/s/  forgetKey();//' adapter "${adapter[@]}"
without "cancelling" TailscaleConnection.cpp \
  's/stopRequest.store(StopRequest::Cancel)/stopRequest.store(StopRequest::None)/' connection "${connection[@]}"
without "the limit on waiting for MicroLink" TailscaleConnection.cpp \
  's/attempt <= STOP_ATTEMPTS/true/' connection "${connection[@]}"
without "refusing a second MicroLink" ConnectionMachine.cpp \
  '/ConnectionError::StopFailed) return false/d' connection "${connection[@]}"
without "requests waiting for the tunnel" ServerGuard.cpp \
  's/!isTailnetAddress(address) || tunnelIsUp()/true/' guard ServerGuard.cpp ServerAddress.cpp
without "a new device key after an expired registration" TailscaleConnection.cpp \
  's/known == Registration::Expired \&\&/false \&\&/' connection "${connection[@]}"
without "stopping a download that lost the tunnel" ServerGuard.cpp \
  's/!isEnabled() || tunnelIsUp()/true/' guard ServerGuard.cpp ServerAddress.cpp
without "the end of a sign-in, which looks like an expired registration" MicrolinkAdapter.cpp \
  's/return loginOffered ? LinkState::Connecting : /return /' connection "${connection[@]}"
without "a stuck MicroLink, beside which the web page must not start" ConnectionStatus.h \
  's/ && error != ConnectionError::StopFailed//' logic ConnectionMachine.cpp AuthKey.cpp
exit "$failed"
