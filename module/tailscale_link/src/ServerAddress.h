#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace tailscale {

// Where a URL points to. `host` is empty if the URL has none.
struct ServerAddress {
  std::string host;
  uint16_t port = 0;
};

// Accepts what CrossPoint's screens accept: the scheme may be missing, and then it is http.
ServerAddress parseServerAddress(std::string_view url);

// An IPv4 address written as such, in host byte order, or 0 for a name.
uint32_t parseIpv4(std::string_view host);

// Tailscale gives every device an address in 100.64.0.0/10.
bool isTailnetAddress(uint32_t address);

}  // namespace tailscale
