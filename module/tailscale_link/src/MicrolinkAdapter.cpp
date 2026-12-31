#include "MicrolinkAdapter.h"

#include <esp_heap_caps.h>
#include <mbedtls/platform.h>
#include <mbedtls/platform_util.h>
#include <microlink.h>
#include <sdkconfig.h>

#include <array>
#include <cstring>
#include <new>

#include "AuthKey.h"
#include "NameResolver.h"
#include "PeerProbe.h"
#include "TlsMemory.h"

namespace tailscale {

namespace {

constexpr size_t MAX_DEVICE_NAME_LENGTH = 63;  // One DNS label
// While the tunnel runs, malloc() puts blocks above this size in external memory.
constexpr size_t TUNNEL_INTERNAL_LIMIT = 128;

template <size_t Size>
bool copyText(char (&destination)[Size], const char* source) {
  const size_t length = source == nullptr ? 0 : strnlen(source, Size);
  if (length == Size) return false;
  memcpy(destination, source == nullptr ? "" : source, length);
  destination[length] = '\0';
  return true;
}

// The tunnel leaves about 40 KB of internal memory. A page of a book catalog needs
// more than that in small texts, and then the relay and Wi-Fi had none left and the
// answer stopped halfway. malloc() already uses external memory when the internal
// one is full, so every caller accepts either; this only changes which comes first.
void preferExternalMemory() { heap_caps_malloc_extmem_enable(TUNNEL_INTERNAL_LIMIT); }
void restoreMemoryPreference() { heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL); }

}  // namespace

// MicroLink's tasks read these until they exit.
struct MicrolinkAdapter::Credentials {
  char authKey[MAX_AUTH_KEY_LENGTH + 1];
  char deviceName[MAX_DEVICE_NAME_LENGTH + 1];

  ~Credentials() { wipeKey(); }
  void wipeKey() { mbedtls_platform_zeroize(authKey, sizeof(authKey)); }
};

MicrolinkAdapter::MicrolinkAdapter() = default;

MicrolinkAdapter::~MicrolinkAdapter() {
  if (!stop()) abandon();
}

void MicrolinkAdapter::abandon() {
  if (handle == nullptr) return;
  forgetKey();
  microlink_destroy(handle);
  handle = nullptr;
  // A stuck task may still read the (now empty) strings, so they are leaked on purpose.
  static_cast<void>(credentials.release());
}

void MicrolinkAdapter::forgetKey() {
  if (credentials) credentials->wipeKey();
}

bool MicrolinkAdapter::renewDeviceKey() { return microlink_forget_node_key() == ESP_OK; }

bool MicrolinkAdapter::start(const char* authKey, const char* deviceName, const uint16_t relayRegion) {
  if (handle != nullptr || !useExternalMemoryForTls()) return false;

  credentials.reset(new (std::nothrow) Credentials{});
  if (!credentials) return false;
  if (!copyText(credentials->authKey, authKey) || !copyText(credentials->deviceName, deviceName)) {
    credentials.reset();
    return false;
  }

  microlink_config_t config = {};
  config.auth_key = credentials->authKey;
  config.device_name = credentials->deviceName;
  config.derp_region = relayRegion;

  preferExternalMemory();
  handle = microlink_init(&config);
  if (handle == nullptr) {
    restoreMemoryPreference();
    credentials.reset();
    return false;
  }
  if (microlink_start(handle) == ESP_OK) return true;
  // If stop() fails here, the handle stays owned and the caller can retry stop().
  stop();
  return false;
}

bool MicrolinkAdapter::stop() {
  if (handle == nullptr) return true;
  probe.reset();
  peersReached = false;
  loginOffered = false;
  setNameRoutes({});
  if (microlink_stop(handle) != ESP_OK) return false;
  microlink_destroy(handle);
  handle = nullptr;
  credentials.reset();
  restoreMemoryPreference();
  return true;
}

LinkState MicrolinkAdapter::state() {
  if (handle == nullptr) return LinkState::Off;
  const LinkState link = linkStateFromMicrolink(microlink_get_state(handle));
  if (link == LinkState::LoginRequired) return loginState();
  if (link != LinkState::Connected) return link;
  updateNameRoutes();
  if (peersReached) return link;

  if (!probe) probe.reset(new (std::nothrow) PeerProbe(handle));
  if (probe && !probe->finished()) return LinkState::Connecting;
  probe.reset();
  peersReached = true;
  return link;
}

// MicroLink keeps its login state for a moment after the owner has signed in, but
// already without the address. Only before any offer does that mean "expired".
LinkState MicrolinkAdapter::loginState() {
  if (!loginUrl().empty()) {
    loginOffered = true;
    return LinkState::LoginOffered;
  }
  return loginOffered ? LinkState::Connecting : LinkState::LoginRequired;
}

std::string MicrolinkAdapter::loginUrl() const {
  std::array<char, MICROLINK_AUTH_URL_MAX> url{};
  return handle != nullptr && microlink_get_auth_url(handle, url.data(), url.size()) == ESP_OK ? url.data() : "";
}

// The network's owner can change them at any time.
void MicrolinkAdapter::updateNameRoutes() const {
  std::array<microlink_dns_route_t, MICROLINK_MAX_DNS_ROUTES> routes;
  const int count = microlink_get_dns_routes(handle, routes.data());
  setNameRoutes(std::span(routes).first(static_cast<size_t>(count)));
}

uint32_t MicrolinkAdapter::address() const { return handle == nullptr ? 0 : microlink_get_vpn_ip(handle); }

}  // namespace tailscale
