#pragma once

#include <microlink.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace tailscale {

// Says which of the tailnet's resolvers to ask for a name, as set under "Nameservers"
// in the Tailscale admin console. Not thread-safe.
class NameRoutes {
 public:
  struct Match {
    uint32_t resolver = 0;   // In host byte order; 0 if no route covers the name
    bool ownDomain = false;  // The route is for a domain, not for every name
  };

  void assign(std::span<const microlink_dns_route_t> newRoutes);
  // The longest matching domain wins. Written addresses never match. Tailscale's own servers never match: the tunnel
  // needs them to come back, so finding them must not need the tunnel.
  Match find(std::string_view name) const;

 private:
  std::array<microlink_dns_route_t, MICROLINK_MAX_DNS_ROUTES> routes{};
  size_t count = 0;
};

}  // namespace tailscale
