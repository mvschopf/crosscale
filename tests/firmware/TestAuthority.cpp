// Part of the test build only (environment x4pro-tailscale-test).
//
// Replaces the public certificate authorities by the test network's invented one,
// so that the update check verifies the test server as it verifies GitHub.
#include <esp_rom_sys.h>

#include "../../build/microlink/components/microlink/microlink_test_server.h"

namespace {

__attribute__((constructor)) void trustTestAuthority() {
  const esp_err_t result = esp_crt_bundle_set(TEST_RELAY_CA, sizeof(TEST_RELAY_CA));
  esp_rom_printf("[TEST] Test certificate authority: %s\n", result == ESP_OK ? "ok" : "failed");
}

}  // namespace
