#pragma once

#include <microlink.h>

#include <span>

namespace tailscale {

// While there are routes, every name lookup of the firmware that one of them covers
// goes to its resolver. Other names are looked up as always. An empty list ends this. Safe from any task.
void setNameRoutes(std::span<const microlink_dns_route_t> routes);

}  // namespace tailscale
