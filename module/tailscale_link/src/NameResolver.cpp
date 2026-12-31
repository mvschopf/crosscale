#include "NameResolver.h"

#include <Logging.h>
#include <esp_random.h>
#include <lwip/api.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>

#include <array>
#include <mutex>

#include "DnsMessage.h"
#include "NameRoutes.h"

namespace tailscale {

namespace {

constexpr uint16_t DNS_PORT = 53;
constexpr int ATTEMPTS = 3;
constexpr timeval REPLY_TIME_LIMIT = {.tv_sec = 2, .tv_usec = 0};

// lwIP calls the hook below without any context, so what it needs is global.
std::mutex routesMutex;
NameRoutes nameRoutes;

NameRoutes::Match findRoute(const char* name) {
  const std::lock_guard lock(routesMutex);
  return nameRoutes.find(name);
}

class UdpSocket {
 public:
  UdpSocket() : fd(lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) {}
  ~UdpSocket() {
    if (fd >= 0) lwip_close(fd);
  }
  UdpSocket(const UdpSocket&) = delete;
  UdpSocket& operator=(const UdpSocket&) = delete;

  // Afterwards the socket only receives what this resolver sends.
  bool connect(const uint32_t resolver) const {
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(DNS_PORT);
    to.sin_addr.s_addr = htonl(resolver);
    return fd >= 0 && lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &REPLY_TIME_LIMIT, sizeof(REPLY_TIME_LIMIT)) == 0 &&
           lwip_connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) == 0;
  }

  DnsReply ask(const std::span<const uint8_t> query, uint32_t& address) const {
    if (lwip_send(fd, query.data(), query.size(), 0) < 0) return DnsReply::Ignored;
    std::array<uint8_t, MAX_DNS_REPLY_SIZE> reply;
    const ssize_t received = lwip_recv(fd, reply.data(), reply.size(), 0);
    if (received <= 0) return DnsReply::Ignored;
    return readAddressReply(query, std::span(reply).first(static_cast<size_t>(received)), address);
  }

 private:
  int fd;
};

// Returns Ignored if the resolver could not be reached.
DnsReply lookUp(const char* name, const uint32_t resolver, uint32_t& address) {
  std::array<uint8_t, MAX_DNS_QUERY_SIZE> buffer;
  const size_t size = writeAddressQuery(static_cast<uint16_t>(esp_random()), name, buffer);
  const UdpSocket socket;
  if (size == 0 || !socket.connect(resolver)) return DnsReply::Ignored;

  for (int attempt = 0; attempt < ATTEMPTS; ++attempt) {
    const DnsReply reply = socket.ask(std::span(buffer).first(size), address);
    if (reply != DnsReply::Ignored) return reply;
  }
  LOG_ERR("TS", "The tailnet's name server did not answer");
  return DnsReply::Ignored;
}

NameAnswer askInternet(const char* name) {
  addrinfo hints = {};
  hints.ai_family = AF_INET;
  addrinfo* list = nullptr;
  if (lwip_getaddrinfo(name, nullptr, &hints, &list) != 0 || list == nullptr) return {};
  const uint32_t address = ntohl(reinterpret_cast<const sockaddr_in*>(list->ai_addr)->sin_addr.s_addr);
  lwip_freeaddrinfo(list);
  return {NameSource::Internet, address};
}

}  // namespace

void setNameRoutes(const std::span<const microlink_dns_route_t> routes) {
  const std::lock_guard lock(routesMutex);
  nameRoutes.assign(routes);
}

NameAnswer lookUpName(const char* name) {
  const NameRoutes::Match route = findRoute(name);
  if (route.resolver == 0) return askInternet(name);
  uint32_t address = 0;
  const DnsReply reply = lookUp(name, route.resolver, address);
  if (reply == DnsReply::Ignored) return {};
  return {NameSource::Tailnet, address};
}

}  // namespace tailscale

// lwIP's own extension point for name lookups. The core has an empty weak version.
// Returns 0 to let lwIP look the name up as always. That also happens when a resolver
// for every name does not answer, so that the rest of the internet stays reachable.
// A name of the tailnet's own domains is never asked elsewhere: that would reveal it.
extern "C" int lwip_hook_netconn_external_resolve(const char* name, ip_addr_t* addr, u8_t /*addrtype*/, err_t* err) {
  using tailscale::DnsReply;
  const auto route = tailscale::findRoute(name);
  if (route.resolver == 0) return 0;

  uint32_t address = 0;
  const DnsReply reply = tailscale::lookUp(name, route.resolver, address);
  if (reply == DnsReply::Ignored && !route.ownDomain) return 0;
  if (reply == DnsReply::Address) ip_addr_set_ip4_u32(addr, htonl(address));
  *err = reply == DnsReply::Address ? ERR_OK : ERR_VAL;
  return 1;
}
