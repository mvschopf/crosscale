#pragma once

#include <microlink.h>

#include <cstdint>
#include <span>

namespace tailscale {

// While there are routes, every name lookup of the firmware that one of them covers
// goes to its resolver. Other names are looked up as always. An empty list ends this. Safe from any task.
void setNameRoutes(std::span<const microlink_dns_route_t> routes);

enum class NameSource : uint8_t {
  Nobody,    // No answer
  Tailnet,   // The tailnet's name server that covers the name
  Internet,  // The ordinary name server, because no route covers the name
};
struct NameAnswer {
  NameSource source = NameSource::Nobody;
  uint32_t address = 0;  // In host byte order; 0 if there is no such name
};

// Asks only who is responsible for the name. Unlike an ordinary lookup, it does not
// go on to the Wi-Fi's name server when the tailnet's one is silent. Can take some seconds.
NameAnswer lookUpName(const char* name);

}  // namespace tailscale
