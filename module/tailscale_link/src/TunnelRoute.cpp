#include "TunnelRoute.h"

#include <lwip/ip4.h>
#include <lwip/netif.h>
#include <lwip/tcpip.h>

namespace tailscale {

namespace {
// Tailscale's own service address: in the tailnet's range and never a device's.
constexpr uint32_t TAILNET_SAMPLE = 0x64646464;  // 100.100.100.100
}  // namespace

bool tunnelIsUp() {
  ip4_addr_t destination;
  destination.addr = lwip_htonl(TAILNET_SAMPLE);
  LOCK_TCPIP_CORE();
  const netif* route = ip4_route(&destination);
  // The name that wireguard-lwip gives to its interface
  const bool up = route != nullptr && route->name[0] == 'w' && route->name[1] == 'g';
  UNLOCK_TCPIP_CORE();
  return up;
}

}  // namespace tailscale
