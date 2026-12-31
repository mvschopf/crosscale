#include "ServerGuard.h"

#include <Logging.h>

#include "NameResolver.h"
#include "ServerAddress.h"
#include "ServerPlaces.h"
#include "TailscaleSettings.h"
#include "TunnelRoute.h"

namespace tailscale {

namespace {

bool mayContactName(const std::string& host) {
  const ServerPlace known = rememberedPlace(host);
  const NameAnswer answer = tunnelIsUp() ? lookUpName(host.c_str()) : NameAnswer{};
  if (answer.source == NameSource::Nobody) return known == ServerPlace::Outside;
  if (answer.address == 0) return true;  // There is no such name, so nothing will be sent

  const ServerPlace place = isTailnetAddress(answer.address) ? ServerPlace::Tailnet : ServerPlace::Outside;
  // The Wi-Fi's own name server cannot move a server of the tailnet elsewhere.
  if (answer.source == NameSource::Internet && known == ServerPlace::Tailnet && place != known) return false;
  if (place != known) rememberPlace(host, place);
  return true;
}

}  // namespace

bool mayContact(const std::string& url) {
  if (!isEnabled()) return true;
  const std::string host = parseServerAddress(url).host;
  if (host.empty()) return true;  // CrossPoint refuses such a URL itself
  const uint32_t address = parseIpv4(host);
  const bool allowed = address == 0 ? mayContactName(host) : !isTailnetAddress(address) || tunnelIsUp();
  if (!allowed) LOG_ERR("TS", "Request not sent: no tunnel");
  return allowed;
}

bool tunnelLost(const std::string& url) {
  if (!isEnabled() || tunnelIsUp()) return false;
  const std::string host = parseServerAddress(url).host;
  const uint32_t address = parseIpv4(host);
  return address == 0 ? rememberedPlace(host) == ServerPlace::Tailnet : isTailnetAddress(address);
}

}  // namespace tailscale
