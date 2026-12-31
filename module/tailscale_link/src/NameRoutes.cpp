#include "NameRoutes.h"

#include <algorithm>

namespace tailscale {

namespace {

constexpr std::string_view TAILSCALE_DOMAIN = "tailscale.com";

char lower(const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool belongsTo(const std::string_view name, const std::string_view domain) {
  if (domain.empty()) return true;
  if (name.size() < domain.size()) return false;
  const std::string_view end = name.substr(name.size() - domain.size());
  const bool same =
      std::equal(end.begin(), end.end(), domain.begin(), [](char a, char b) { return lower(a) == lower(b); });
  return same && (name.size() == domain.size() || name[name.size() - domain.size() - 1] == '.');
}

// lwIP also asks for the "name" 100.64.0.1. No top-level domain has only digits (RFC 3696).
bool isAddress(const std::string_view name) {
  const std::string_view last = name.substr(name.rfind('.') + 1);
  return name.find(':') != std::string_view::npos ||
         std::all_of(last.begin(), last.end(), [](char c) { return c >= '0' && c <= '9'; });
}

}  // namespace

void NameRoutes::assign(const std::span<const microlink_dns_route_t> newRoutes) {
  count = std::min(newRoutes.size(), routes.size());
  std::copy_n(newRoutes.begin(), count, routes.begin());
}

NameRoutes::Match NameRoutes::find(std::string_view name) const {
  if (name.ends_with('.')) name.remove_suffix(1);
  if (isAddress(name) || belongsTo(name, TAILSCALE_DOMAIN)) return {};
  Match best;
  size_t longest = 0;
  for (const auto& route : std::span(routes).first(count)) {
    const std::string_view domain = route.suffix;
    if (!belongsTo(name, domain) || (best.resolver != 0 && domain.size() <= longest)) continue;
    longest = domain.size();
    best = {route.resolver, !domain.empty()};
  }
  return best;
}

}  // namespace tailscale
