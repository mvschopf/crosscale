#pragma once

#include <microlink.h>

#include <atomic>
#include <string>

struct microlink_s {
  microlink_config_t config;
};

// Stands in for MicroLink. Atomic, because the controller uses it from its task.
struct FakeMicrolink {
  std::atomic<bool> initFails{false};
  std::atomic<esp_err_t> startResult{ESP_OK};
  std::atomic<int> busyStops{0};  // stop() calls that time out before one succeeds
  std::atomic<microlink_state_t> state{ML_STATE_CONNECTED};
  std::atomic<int> liveHandles{0};
  std::atomic<int> liveSockets{0};
  std::atomic<int> peers{2};                // The last one is offline
  std::atomic<int> sendsWithoutSession{0};  // Datagrams refused before there is a session
  std::atomic<bool> socketFails{false};
  std::atomic<int> nodeKeysForgotten{0};
  std::atomic<const char*> loginUrl{""};
  std::atomic<const char*> loginUrlForNewKey{""};  // Becomes loginUrl with a new node key
  std::atomic<microlink_s*> last{nullptr};
  std::atomic<const char*> lastKey{nullptr};  // Stays readable after abandon()

  std::atomic<uint32_t> resolver{0};       // Of the only name route; 0 means that there is none
  std::atomic<uint32_t> resolverInUse{0};  // What the adapter passed on

  void reset();
};

extern FakeMicrolink fake;

void check(bool ok, const char* what);
int finishTests(const char* name);
