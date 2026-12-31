#include "ServerPlaces.h"

#include <Logging.h>
#include <Preferences.h>

#include <algorithm>
#include <string_view>

namespace tailscale {

namespace {

constexpr char NAMESPACE[] = "tailscale";
// One line for each server, the newest first: a mark for its place, then its name.
constexpr char SERVERS[] = "servers";
constexpr char IN_TAILNET = 'T';
constexpr char OUTSIDE = 'O';
constexpr int MAX_SERVERS = 12;  // Sync, and catalogs with the servers of their covers and books

std::string readServers() {
  Preferences store;
  if (!store.begin(NAMESPACE, false)) return {};
  std::string servers = store.isKey(SERVERS) ? store.getString(SERVERS, "").c_str() : "";
  store.end();
  return servers;
}

// Takes the first line from `text`, without its end.
std::string_view takeLine(std::string_view& text) {
  const size_t end = std::min(text.find('\n'), text.size());
  const std::string_view line = text.substr(0, end);
  text.remove_prefix(std::min(end + 1, text.size()));
  return line;
}

bool isAbout(const std::string_view line, const std::string& host) { return !line.empty() && line.substr(1) == host; }

}  // namespace

ServerPlace rememberedPlace(const std::string& host) {
  const std::string servers = readServers();
  std::string_view rest = servers;
  while (!rest.empty()) {
    const std::string_view line = takeLine(rest);
    if (isAbout(line, host)) return line.front() == OUTSIDE ? ServerPlace::Outside : ServerPlace::Tailnet;
  }
  return ServerPlace::Unknown;
}

bool rememberPlace(const std::string& host, const ServerPlace place) {
  const std::string old = readServers();
  std::string servers = (place == ServerPlace::Outside ? OUTSIDE : IN_TAILNET) + host + '\n';
  std::string_view rest = old;
  for (int count = 1; count < MAX_SERVERS && !rest.empty();) {
    const std::string_view line = takeLine(rest);
    if (line.empty() || isAbout(line, host)) continue;
    servers.append(line).push_back('\n');
    ++count;
  }
  Preferences store;
  if (!store.begin(NAMESPACE, false)) return false;
  const bool saved = store.putString(SERVERS, servers.c_str()) == servers.size();
  store.end();
  if (!saved) LOG_ERR("TS", "Could not save setting %s", SERVERS);
  return saved;
}

}  // namespace tailscale
