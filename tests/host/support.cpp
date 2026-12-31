#include "support.h"

#include <NameResolver.h>
#include <mbedtls/platform.h>

#include <cstdio>

FakeMicrolink fake;

namespace {
int failures = 0;
constexpr uint32_t FIRST_PEER = 0x64400002;  // 100.64.0.2
}  // namespace

void FakeMicrolink::reset() {
  initFails = false;
  startResult = ESP_OK;
  busyStops = 0;
  state = ML_STATE_CONNECTED;
  peers = 2;
  sendsWithoutSession = 0;
  socketFails = false;
  nodeKeysForgotten = 0;
  loginUrl = "";
  loginUrlForNewKey = "";
  resolver = 0;
  resolverInUse = 0;
}

void check(const bool ok, const char* what) {
  if (ok) return;
  ++failures;
  std::printf("FAIL: %s\n", what);
}

int finishTests(const char* name) {
  std::printf("%s: %s\n", name, failures == 0 ? "all tests passed" : "failures");
  return failures == 0 ? 0 : 1;
}

microlink_t* microlink_init(const microlink_config_t* config) {
  if (fake.initFails) return nullptr;
  ++fake.liveHandles;
  auto* handle = new microlink_s{*config};
  fake.last = handle;
  fake.lastKey = config->auth_key;
  return handle;
}
esp_err_t microlink_forget_node_key() {
  check(fake.liveHandles == 0, "the node key changes only while MicroLink is off");
  ++fake.nodeKeysForgotten;
  fake.loginUrl = fake.loginUrlForNewKey.load();
  return ESP_OK;
}
esp_err_t microlink_start(microlink_t*) { return fake.startResult; }
esp_err_t microlink_stop(microlink_t*) {
  if (fake.busyStops == 0) return ESP_OK;
  --fake.busyStops;
  return ESP_ERR_TIMEOUT;
}
void microlink_destroy(microlink_t* handle) {
  if (handle != nullptr) --fake.liveHandles;
  delete handle;
}
microlink_state_t microlink_get_state(const microlink_t*) { return fake.state; }
esp_err_t microlink_get_auth_url(microlink_t*, char* buffer, const size_t size) {
  const std::string url = fake.loginUrl.load();
  if (url.empty()) return ESP_FAIL;
  check(size > url.size(), "room for the address");
  url.copy(buffer, size);
  buffer[url.size()] = '\0';
  return ESP_OK;
}
uint32_t microlink_get_vpn_ip(const microlink_t*) { return 0x64400001; }  // 100.64.0.1

int microlink_get_peer_count(const microlink_t*) { return fake.peers; }
esp_err_t microlink_get_peer_info(const microlink_t*, const int index, microlink_peer_info_t* info) {
  *info = {};
  info->vpn_ip = FIRST_PEER + static_cast<uint32_t>(index);
  info->online = index < fake.peers - 1;
  return ESP_OK;
}
microlink_udp_socket_t* microlink_udp_create(microlink_t* handle, uint16_t) {
  if (fake.socketFails) return nullptr;
  ++fake.liveSockets;
  return reinterpret_cast<microlink_udp_socket_t*>(handle);
}
void microlink_udp_close(microlink_udp_socket_t* socket) {
  if (socket != nullptr) --fake.liveSockets;
}
esp_err_t microlink_udp_send(microlink_udp_socket_t*, const uint32_t address, uint16_t, const void*, size_t) {
  check(address != FIRST_PEER + static_cast<uint32_t>(fake.peers) - 1, "offline peers are left alone");
  if (fake.sendsWithoutSession == 0) return ESP_OK;
  --fake.sendsWithoutSession;
  return ESP_FAIL;
}

int microlink_get_dns_routes(const microlink_t*, microlink_dns_route_t* out) {
  out[0] = {"home.example", fake.resolver};
  return fake.resolver == 0 ? 0 : 1;
}

// Stands in for NameResolver.cpp, which needs lwIP.
void tailscale::setNameRoutes(const std::span<const microlink_dns_route_t> routes) {
  fake.resolverInUse = routes.empty() ? 0 : routes.front().resolver;
}

int mbedtls_platform_set_calloc_free(void* (*allocate)(size_t, size_t), void (*release)(void*)) {
  tlsCalloc = allocate;
  tlsFree = release;
  return 0;
}
