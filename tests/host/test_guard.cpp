// Which requests may leave the reader, and how the server is read from a URL.
#include <NameResolver.h>
#include <ServerAddress.h>
#include <ServerGuard.h>
#include <ServerPlaces.h>
#include <TailscaleSettings.h>
#include <TunnelRoute.h>

#include <string>

#include "support.h"

using namespace tailscale;

namespace {

constexpr uint32_t INSIDE = 0x64400001;   // 100.64.0.1
constexpr uint32_t OUTSIDE = 0xCB007101;  // 203.0.113.1
const std::string BY_NAME = "https://sync.home.example/crosspoint";

bool enabled = true;
bool tunnel = true;
NameAnswer answer;
int lookups = 0;
std::string knownHost;
ServerPlace knownPlace = ServerPlace::Unknown;

void reset(const bool tunnelUp, const ServerPlace place = ServerPlace::Unknown) {
  enabled = true;
  tunnel = tunnelUp;
  answer = {};
  lookups = 0;
  knownHost = place == ServerPlace::Unknown ? "" : "sync.home.example";
  knownPlace = place;
}

void testUrls() {
  const struct {
    const char* url;
    const char* host;
    uint16_t port;
  } cases[] = {{"http://100.64.0.1:8080/crosspoint", "100.64.0.1", 8080},
               {"https://Sync.Home.Example", "sync.home.example", 443},
               {"HTTPS://sync.example/a:b@c", "sync.example", 443},
               {"sync.example:81?x=1", "sync.example", 81},
               {"http://user:pass@sync.example/", "sync.example", 80},
               {"http://", "", 80},
               {"", "", 80}};
  for (const auto& c : cases) {
    const ServerAddress server = parseServerAddress(c.url);
    check(server.host == c.host && server.port == c.port, c.url);
  }
  for (const char* bad : {"http://sync.example:", "http://sync.example:x", "http://sync.example:99999"}) {
    check(parseServerAddress(bad).host.empty(), bad);
  }
}

void testAddresses() {
  check(parseIpv4("100.64.0.1") == INSIDE && parseIpv4("203.0.113.1") == OUTSIDE, "written addresses");
  for (const char* name :
       {"", "100.64.0", "100.64.0.1.", "100.64.0.1.2", "100.64.0.256", "100.64..1", "a.b.c.d", "1"}) {
    check(parseIpv4(name) == 0, name);
  }
  check(isTailnetAddress(parseIpv4("100.64.0.0")) && isTailnetAddress(parseIpv4("100.127.255.255")), "the whole range");
  check(!isTailnetAddress(parseIpv4("100.63.255.255")) && !isTailnetAddress(parseIpv4("100.128.0.0")), "nothing else");
}

// Until 0.6.0 the password went out over the ordinary network when the tunnel was missing.
void testWrittenAddress() {
  reset(false);
  check(!mayContact("http://100.64.0.1:8080"), "a tailnet address waits for the tunnel");
  check(mayContact("http://192.168.0.10:8080") && mayContact("http://203.0.113.1"), "other addresses do not");
  tunnel = true;
  check(mayContact("http://100.64.0.1:8080") && lookups == 0, "with the tunnel, without a lookup");
  reset(false);
  enabled = false;
  check(mayContact("http://100.64.0.1:8080") && mayContact(BY_NAME) && lookups == 0, "as the original while off");
}

void testNameWithTunnel() {
  reset(true);
  answer = {NameSource::Tailnet, INSIDE};
  check(mayContact(BY_NAME) && knownPlace == ServerPlace::Tailnet && knownHost == "sync.home.example",
        "in the tailnet");
  answer = {NameSource::Tailnet, OUTSIDE};
  check(mayContact(BY_NAME) && knownPlace == ServerPlace::Outside, "the tailnet's name server can say that it moved");
  reset(true);
  answer = {NameSource::Internet, OUTSIDE};
  check(mayContact(BY_NAME) && knownPlace == ServerPlace::Outside, "a public server");
  reset(true, ServerPlace::Tailnet);
  answer = {NameSource::Internet, OUTSIDE};
  check(!mayContact(BY_NAME) && knownPlace == ServerPlace::Tailnet, "the Wi-Fi cannot move a tailnet server");
  reset(true, ServerPlace::Tailnet);
  check(!mayContact(BY_NAME), "nor may a silent name server let the Wi-Fi answer");
  answer = {NameSource::Tailnet, 0};
  check(mayContact(BY_NAME) && knownPlace == ServerPlace::Tailnet, "no such name: the request fails by itself");
}

void testNameWithoutTunnel() {
  reset(false);
  answer = {NameSource::Internet, OUTSIDE};
  check(!mayContact(BY_NAME) && knownPlace == ServerPlace::Unknown, "a name never seen with the tunnel waits for it");
  reset(false, ServerPlace::Tailnet);
  check(!mayContact(BY_NAME), "so does a server of the tailnet");
  reset(false, ServerPlace::Outside);
  check(mayContact(BY_NAME) && lookups == 0, "a public server does not");
}

// A download connects again by itself, with the password, when its connection breaks.
void testTunnelLost() {
  reset(false, ServerPlace::Tailnet);
  check(tunnelLost("http://100.64.0.1:8080/book") && tunnelLost(BY_NAME), "a tailnet server without the tunnel");
  check(!tunnelLost("https://203.0.113.1/font") && !tunnelLost("https://fonts.example/a"), "other downloads go on");
  tunnel = true;
  check(!tunnelLost("http://100.64.0.1:8080/book") && !tunnelLost(BY_NAME), "nothing is lost with the tunnel");
  tunnel = false;
  enabled = false;
  check(!tunnelLost("http://100.64.0.1:8080/book") && !tunnelLost(BY_NAME), "as the original while off");
  check(lookups == 0, "without a lookup");
}

}  // namespace

namespace tailscale {
bool isEnabled() { return enabled; }
bool tunnelIsUp() { return tunnel; }
NameAnswer lookUpName(const char* name) {
  check(name == std::string("sync.home.example"), "asks for the host only");
  ++lookups;
  return answer;
}
ServerPlace rememberedPlace(const std::string& host) { return host == knownHost ? knownPlace : ServerPlace::Unknown; }
bool rememberPlace(const std::string& host, const ServerPlace place) {
  knownHost = host;
  knownPlace = place;
  return true;
}
}  // namespace tailscale

int main() {
  testUrls();
  testAddresses();
  testWrittenAddress();
  testNameWithTunnel();
  testNameWithoutTunnel();
  testTunnelLost();
  return finishTests("guard");
}
