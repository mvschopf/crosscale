// The servers that the reader remembers, and where they were.
#include <Preferences.h>
#include <ServerPlaces.h>

#include <string>

#include "support.h"

using namespace tailscale;

namespace {

void testOneServer() {
  check(rememberedPlace("sync.example") == ServerPlace::Unknown, "knows no server at first");
  check(rememberPlace("sync.example", ServerPlace::Outside), "saves");
  check(rememberedPlace("sync.example") == ServerPlace::Outside, "outside the tailnet");
  for (const char* other : {"other.example", "sync.exampl", "ync.example", "sync.example2", ""}) {
    check(rememberedPlace(other) == ServerPlace::Unknown, "another server is another matter");
  }
  check(rememberPlace("sync.example", ServerPlace::Tailnet) && rememberedPlace("sync.example") == ServerPlace::Tailnet,
        "it moved to the tailnet");
}

// 0.7.0 kept one server only, so sync and a catalog would have pushed each other out.
void testSeveralServers() {
  constexpr int KEPT = 12;
  rememberPlace("catalog.example", ServerPlace::Outside);
  check(rememberedPlace("sync.example") == ServerPlace::Tailnet, "a second server does not replace the first");
  for (int i = 0; i < KEPT; ++i) rememberPlace("cover" + std::to_string(i) + ".example", ServerPlace::Outside);
  check(rememberedPlace("sync.example") == ServerPlace::Unknown, "the oldest is forgotten");
  check(rememberedPlace("cover0.example") == ServerPlace::Outside, "the last ones are kept");
  rememberPlace("cover0.example", ServerPlace::Tailnet);
  check(rememberedPlace("cover1.example") == ServerPlace::Outside, "a change takes no other's place");
}

void testStorageFailures() {
  bytesWritten = 0;
  check(!rememberPlace("new.example", ServerPlace::Outside), "a full storage is reported");
  bytesWritten = 1;
  internalStorageFails = true;
  check(rememberedPlace("cover0.example") == ServerPlace::Unknown, "a storage failure reads as unknown");
  internalStorageFails = false;
}

}  // namespace

int main() {
  testOneServer();
  testSeveralServers();
  testStorageFailures();
  return finishTests("places");
}
