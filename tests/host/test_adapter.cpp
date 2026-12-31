// Host tests for the adapter, using a fake MicroLink and the real microlink.h.
#include <LinkState.h>
#include <MicrolinkAdapter.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mbedtls/platform.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "support.h"

using tailscale::LinkState;
using tailscale::MicrolinkAdapter;

namespace {

constexpr uint16_t REGION = 5;

bool isWiped(const char* key) {
  constexpr size_t KEY_LENGTH = sizeof("example-key");
  return std::all_of(key, key + KEY_LENGTH, [](const char c) { return c == '\0'; });
}

void testStateMapping() {
  check(tailscale::linkStateFromMicrolink(ML_STATE_IDLE) == LinkState::Off, "idle is Off");
  check(tailscale::linkStateFromMicrolink(ML_STATE_WIFI_WAIT) == LinkState::Connecting, "wifi wait is Connecting");
  check(tailscale::linkStateFromMicrolink(ML_STATE_CONNECTING) == LinkState::Connecting, "connecting is Connecting");
  check(tailscale::linkStateFromMicrolink(ML_STATE_REGISTERING) == LinkState::Connecting, "registering is Connecting");
  check(tailscale::linkStateFromMicrolink(ML_STATE_CONNECTED) == LinkState::Connected, "connected is Connected");
  check(tailscale::linkStateFromMicrolink(ML_STATE_RECONNECTING) == LinkState::Reconnecting, "reconnecting");
  check(tailscale::linkStateFromMicrolink(ML_STATE_AUTH_FAILED) == LinkState::KeyRejected, "auth failed");
  check(tailscale::linkStateFromMicrolink(ML_STATE_NEEDS_LOGIN) == LinkState::LoginRequired, "needs login");
  check(tailscale::linkStateFromMicrolink(ML_STATE_ERROR) == LinkState::Failed, "error is Failed");
  check(tailscale::linkStateFromMicrolink(999) == LinkState::Failed, "unknown is Failed");
}

void testRepeatedCycles() {
  constexpr int CYCLES = 100;
  fake.reset();
  MicrolinkAdapter adapter;
  check(adapter.state() == LinkState::Off && adapter.address() == 0, "new adapter is off");
  for (int i = 0; i < CYCLES; ++i) {
    check(adapter.start("example-key", "example-reader", REGION), "start");
    check(!adapter.start("example-key", "example-reader", REGION), "second start is refused");
    check(adapter.state() == LinkState::Connected && adapter.address() != 0, "connected with an address");
    check(adapter.stop() && adapter.stop(), "stop, and stop again");
    check(adapter.state() == LinkState::Off && fake.liveHandles == 0, "nothing left after stop");
  }
}

// MicroLink stores the pointers it is given (config copy is shallow).
void testStringsOutliveTheCaller() {
  fake.reset();
  MicrolinkAdapter adapter;
  {
    std::string key(100, 'k');
    std::string name = "example-reader";
    check(adapter.start(key.c_str(), name.c_str(), REGION), "start with temporary strings");
    key.assign(100, 'x');
    name.assign("changed");
  }
  check(std::string(100, 'k') == fake.last.load()->config.auth_key, "key is the adapter's own copy");
  check(std::strcmp(fake.last.load()->config.device_name, "example-reader") == 0, "name is the adapter's own copy");
  check(fake.last.load()->config.derp_region == REGION, "MicroLink gets the chosen region");
}

void testNameRoutesFollowTheConnection() {
  constexpr uint32_t FIRST = 0x64400002;
  constexpr uint32_t SECOND = 0x64400003;
  fake.reset();
  fake.resolver = FIRST;
  fake.state = ML_STATE_CONNECTING;
  MicrolinkAdapter adapter;
  check(adapter.start("example-key", "example-reader", REGION), "start");
  adapter.state();
  check(fake.resolverInUse == 0, "no names of the tailnet before the connection");
  fake.state = ML_STATE_CONNECTED;
  adapter.state();
  check(fake.resolverInUse == FIRST, "names once connected");
  fake.resolver = SECOND;
  adapter.state();
  check(fake.resolverInUse == SECOND, "a change by the network's owner arrives");
  check(adapter.stop() && fake.resolverInUse == 0, "no names after the connection");
}

// Version 0.2.0 left TLS in internal memory, where the relay's buffers did not fit.
void testTlsUsesExternalMemory() {
  constexpr size_t TLS_BUFFER_SIZE = 16 * 1024;
  fake.reset();
  MicrolinkAdapter adapter;
  check(adapter.start("example-key", "example-reader", REGION) && tlsCalloc != nullptr,
        "start chooses the TLS allocator");
  void* buffer = tlsCalloc(1, TLS_BUFFER_SIZE);
  check(buffer != nullptr && (lastHeapCaps & MALLOC_CAP_SPIRAM) != 0, "TLS buffers are in external memory");
  tlsFree(buffer);
}

// Version 0.2.2 left the texts of a long catalog in internal memory, until none was left for the tunnel.
void testSmallBlocksUseExternalMemoryOnlyWithTheTunnel() {
  constexpr size_t ORIGINAL_LIMIT = CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL;
  constexpr size_t CATALOG_TEXT_SIZE = 200;
  fake.reset();
  MicrolinkAdapter adapter;
  check(mallocInternalLimit == ORIGINAL_LIMIT, "original preference before the tunnel");
  check(adapter.start("example-key", "example-reader", REGION) && mallocInternalLimit < CATALOG_TEXT_SIZE,
        "catalog texts go to external memory");
  check(adapter.stop() && mallocInternalLimit == ORIGINAL_LIMIT, "original preference after stop");

  fake.initFails = true;
  check(!adapter.start("example-key", "example-reader", REGION) && mallocInternalLimit == ORIGINAL_LIMIT,
        "original preference after a failed init");
  fake.reset();
  fake.startResult = ESP_FAIL;
  check(!adapter.start("example-key", "example-reader", REGION) && mallocInternalLimit == ORIGINAL_LIMIT,
        "original preference after a failed start");
}

// Version 0.2.0 said Connected before any peer had a session, so the first request failed.
void testConnectedMeansPeersAnswer() {
  fake.reset();
  fake.sendsWithoutSession = 3;
  MicrolinkAdapter adapter;
  check(adapter.start("example-key", "example-reader", REGION), "start");
  for (int i = 0; i < 3; ++i) check(adapter.state() == LinkState::Connecting, "still connecting without a session");
  check(adapter.state() == LinkState::Connected && fake.liveSockets == 0, "connected with a session, probe closed");
  fake.sendsWithoutSession = 1;
  check(adapter.state() == LinkState::Connected, "peers are checked once per connection");
  fake.state = ML_STATE_RECONNECTING;
  check(adapter.state() == LinkState::Reconnecting, "drops are still reported");

  fake.reset();
  fake.peers = 0;
  check(adapter.stop() && adapter.start("example-key", "example-reader", REGION), "start again");
  check(adapter.state() == LinkState::Connecting && fake.liveSockets == 1, "waits for the peer list");
  check(adapter.stop() && fake.liveSockets == 0, "stop closes the probe");
}

void testSilentPeersDoNotBlock() {
  constexpr TickType_t LIMIT = pdMS_TO_TICKS(8000);
  fake.reset();
  fake.sendsWithoutSession = 1000000;
  MicrolinkAdapter adapter;
  check(adapter.start("example-key", "example-reader", REGION), "start");
  check(adapter.state() == LinkState::Connecting, "waits for a silent peer");
  vTaskDelay(LIMIT + 1);
  check(adapter.state() == LinkState::Connected && fake.liveSockets == 0, "but only up to the limit");

  fake.reset();
  fake.socketFails = true;
  check(adapter.stop() && adapter.start("example-key", "example-reader", REGION), "start without memory for the probe");
  check(adapter.state() == LinkState::Connected, "still connects");
}

void testFailures() {
  MicrolinkAdapter adapter;
  fake.reset();
  check(!adapter.start(std::string(200, 'k').c_str(), "example", REGION), "oversized key is refused, not truncated");
  check(!adapter.start("example-key", std::string(64, 'n').c_str(), REGION), "oversized name is refused");
  check(adapter.start(nullptr, nullptr, REGION) && adapter.stop(), "missing strings mean empty strings");

  fake.initFails = true;
  check(!adapter.start("example-key", "example", REGION) && adapter.state() == LinkState::Off, "init failure");
  fake.initFails = false;
  fake.startResult = ESP_FAIL;
  check(!adapter.start("example-key", "example", REGION) && fake.liveHandles == 0, "start failure frees the handle");

  fake.startResult = ESP_OK;
  check(adapter.start("example-key", "example", REGION), "start after failures");
  fake.busyStops = 1;
  check(!adapter.stop() && fake.liveHandles == 1, "busy stop keeps the handle");
  check(adapter.stop() && fake.liveHandles == 0, "stop can be retried");
}

// Version 0.2.1 kept the key in memory for the whole session.
void testKeyIsForgotten() {
  fake.reset();
  MicrolinkAdapter adapter;
  check(adapter.start("example-key", "example-reader", REGION), "start");
  check(std::strcmp(fake.lastKey, "example-key") == 0, "MicroLink has the key while it registers");
  adapter.forgetKey();
  check(isWiped(fake.lastKey), "no byte of the key is left");
  check(adapter.state() == LinkState::Connected, "the connection goes on");
}

void testAbandon() {
  fake.reset();
  MicrolinkAdapter adapter;
  check(adapter.start("example-key", "example-reader", REGION), "start");
  fake.busyStops = 1000;
  check(!adapter.stop(), "MicroLink does not stop");
  adapter.abandon();
  check(isWiped(fake.lastKey), "the key is wiped although a task may still read it");
  check(adapter.state() == LinkState::Off && adapter.stop(), "nothing left to stop");
}

}  // namespace

int main() {
  testStateMapping();
  testRepeatedCycles();
  testStringsOutliveTheCaller();
  testNameRoutesFollowTheConnection();
  testTlsUsesExternalMemory();
  testSmallBlocksUseExternalMemoryOnlyWithTheTunnel();
  testConnectedMeansPeersAnswer();
  testSilentPeersDoNotBlock();
  testFailures();
  testKeyIsForgotten();
  testAbandon();
  return finishTests("adapter");
}
