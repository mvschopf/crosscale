// The key file and the stored flags, on a fake card and fake internal storage.
#include <HalStorage.h>
#include <Preferences.h>
#include <RelayRegion.h>
#include <TailscaleSettings.h>

#include <string>

#include "support.h"

using namespace tailscale;

FakeCard card;

namespace {

// Version 0.2.1 only removed the file, so the key stayed readable on the card.
void testErasedKeyLeavesNothing() {
  const std::string text = "tskey-auth-example" + std::string(200, ' ') + "\r\n";
  card = FakeCard(text);
  std::string key;
  check(readKeyFile(key) == KeyFile::Present && key == "tskey-auth-example", "reads the key");
  check(eraseKeyFile() && !card.exists, "erases the file");
  check(card.removedContents == std::string(text.size(), ' '), "the whole file was overwritten first");
  check(readKeyFile(key) == KeyFile::Missing && key.empty(), "no key afterwards");
  check(eraseKeyFile(), "nothing to erase is not an error");
}

void testInterruptedErase() {
  std::string key;
  card = FakeCard("tskey-auth-example");
  card.removeFails = true;
  check(!eraseKeyFile(), "reports that the file is still there");
  check(readKeyFile(key) == KeyFile::Missing, "a blank file counts as no key, not as an invalid one");
  card = FakeCard("tskey-auth-example");
  card.writesFail = true;
  check(eraseKeyFile() && !card.exists, "a failed overwrite still removes the file");
}

void testInvalidFiles() {
  std::string key = "old";
  card = FakeCard("not a key");
  check(readKeyFile(key) == KeyFile::Invalid && key.empty(), "text that is not a key");
  card = FakeCard(std::string(600, 'k'));
  check(readKeyFile(key) == KeyFile::Invalid, "a file that is too large");
}

void testFlags() {
  check(!isEnabled() && registration() == Registration::None, "off by default");
  check(setEnabled(true) && isEnabled() && registration() == Registration::None, "flags are independent");
  for (const auto state : {Registration::Registered, Registration::Expired, Registration::None}) {
    check(setRegistration(state) && registration() == state, "keeps the registration");
  }
  storedFlags["registered"] = true;
  check(registration() == Registration::Registered, "a reader registered by an earlier version stays registered");
  internalStorageFails = true;
  check(!setRegistration(Registration::Expired) && !isEnabled(), "storage failure is reported, and reads as off");
  internalStorageFails = false;
  bytesWritten = 0;
  check(!setRegistration(Registration::Expired), "a full storage is reported");
  bytesWritten = 1;
}

void testRelayRegion() {
  constexpr uint16_t SYDNEY = 5;
  constexpr uint16_t UNKNOWN = 999;
  check(relayRegion() == DEFAULT_RELAY_REGION && DEFAULT_RELAY_REGION == 11,
        "Sao Paulo, as in 0.2.3, until one is chosen");
  check(setRelayRegion(SYDNEY) && relayRegion() == SYDNEY, "keeps the chosen region");
  setRelayRegion(UNKNOWN);
  check(relayRegion() == DEFAULT_RELAY_REGION, "a region that no longer exists gives the default");
  internalStorageFails = true;
  check(!setRelayRegion(SYDNEY) && relayRegion() == DEFAULT_RELAY_REGION, "storage failure is reported");
  internalStorageFails = false;
}

void testRememberedServer() {
  check(rememberedPlace("sync.example") == ServerPlace::Unknown, "knows no server at first");
  check(rememberPlace("sync.example", ServerPlace::Outside), "saves");
  check(rememberedPlace("sync.example") == ServerPlace::Outside, "outside the tailnet");
  check(rememberedPlace("other.example") == ServerPlace::Unknown, "another server is another matter");
  check(rememberPlace("sync.example", ServerPlace::Tailnet) && rememberedPlace("sync.example") == ServerPlace::Tailnet,
        "in the tailnet");
  bytesWritten = 0;
  check(!rememberPlace("other.example", ServerPlace::Outside), "a full storage is reported");
  bytesWritten = 1;
  internalStorageFails = true;
  check(rememberedPlace("sync.example") == ServerPlace::Unknown, "storage failure reads as unknown");
  internalStorageFails = false;
}

void testWipe() {
  std::string secret = "tskey-auth-example-long-enough-to-be-on-the-heap";
  wipe(secret);
  check(secret.empty(), "wiped string is empty");
}

}  // namespace

int main() {
  testErasedKeyLeavesNothing();
  testInterruptedErase();
  testInvalidFiles();
  testFlags();
  testRelayRegion();
  testRememberedServer();
  testWipe();
  return finishTests("settings");
}
