#include "PeerProbe.h"

#include <Logging.h>
#include <freertos/task.h>
#include <microlink.h>

namespace tailscale {

namespace {

constexpr uint16_t DISCARD_PORT = 9;  // RFC 863: the receiver ignores the data
constexpr uint8_t PAYLOAD[] = {0};
// Enough for WireGuard to repeat a lost handshake once, 5 s after the first.
constexpr TickType_t TIME_LIMIT = pdMS_TO_TICKS(8000);
constexpr int MAX_PEERS = 32;  // Bits in `reached`; microlink_config.h allows fewer

}  // namespace

PeerProbe::PeerProbe(microlink_s* handle)
    : handle(handle), socket(microlink_udp_create(handle, 0)), startedAt(xTaskGetTickCount()) {
  if (socket == nullptr) LOG_ERR("TS", "OOM: peer probe");
}

PeerProbe::~PeerProbe() { microlink_udp_close(socket); }

bool PeerProbe::finished() {
  // Without the probe the tunnel still works, so do not refuse the connection.
  if (socket == nullptr || reachAll()) return true;
  if (xTaskGetTickCount() - startedAt < TIME_LIMIT) return false;
  LOG_INF("TS", "Some online peers did not answer");
  return true;
}

bool PeerProbe::reachAll() {
  const int count = microlink_get_peer_count(handle);
  if (count <= 0) return false;  // The list may still be on its way
  bool all = true;
  for (int i = 0; i < count && i < MAX_PEERS; ++i) {
    const uint32_t bit = uint32_t{1} << i;
    microlink_peer_info_t peer;
    if ((reached & bit) != 0 || microlink_get_peer_info(handle, i, &peer) != ESP_OK || !peer.online) continue;
    // The send fails while there is no session, and then asks for one.
    if (microlink_udp_send(socket, peer.vpn_ip, DISCARD_PORT, PAYLOAD, sizeof(PAYLOAD)) == ESP_OK) {
      reached |= bit;
    } else {
      all = false;
    }
  }
  return all;
}

}  // namespace tailscale
