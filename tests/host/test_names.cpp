// Host tests for the lookup of the tailnet's names: which resolver is asked, and
// the messages exchanged with it.
#include <DnsMessage.h>
#include <NameRoutes.h>

#include <algorithm>
#include <array>
#include <random>
#include <string>
#include <vector>

#include "support.h"

using tailscale::DnsReply;
using tailscale::NameRoutes;

namespace {

using Bytes = std::vector<uint8_t>;

constexpr uint16_t ID = 0x1234;
constexpr uint32_t ADDRESS = 0x64400001;  // 100.64.0.1
constexpr uint32_t HOME_RESOLVER = 0x64400002;
constexpr uint32_t OFFICE_RESOLVER = 0x64400003;
const std::string NAME = "books.home.example";

Bytes makeQuery(const std::string& name, const uint16_t id = ID) {
  Bytes query(tailscale::MAX_DNS_QUERY_SIZE);
  query.resize(tailscale::writeAddressQuery(id, name, query));
  return query;
}

// A record for the name in the question (a pointer to byte 12).
Bytes record(const uint8_t type, const Bytes& data) {
  Bytes bytes = {0xC0, 12, 0, type, 0, 1, 0, 0, 0, 60, 0, static_cast<uint8_t>(data.size())};
  bytes.insert(bytes.end(), data.begin(), data.end());
  return bytes;
}
const Bytes ADDRESS_RECORD = record(1, {100, 64, 0, 1});
const Bytes ALIAS_RECORD = record(5, {1, 'a', 0xC0, 12});

Bytes makeReply(Bytes reply, const std::vector<Bytes>& records, const uint8_t error = 0) {
  reply[2] |= 0x80;
  reply[3] = static_cast<uint8_t>(0x80 | error);
  reply[7] = static_cast<uint8_t>(records.size());
  for (const auto& bytes : records) reply.insert(reply.end(), bytes.begin(), bytes.end());
  return reply;
}

DnsReply read(const Bytes& query, const Bytes& reply) {
  uint32_t address = 0;
  const DnsReply result = tailscale::readAddressReply(query, reply, address);
  check(address == (result == DnsReply::Address ? ADDRESS : 0), "the address comes only with Address");
  return result;
}

void testQuery() {
  const Bytes expected = {0x12, 0x34, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 'a', 2, 'b', 'c', 0, 0, 1, 0, 1};
  check(makeQuery("a.bc") == expected, "the question on the wire");
  check(makeQuery("a.bc.") == expected, "a final dot changes nothing");
  check(makeQuery("").empty() && makeQuery(".").empty() && makeQuery("a..b").empty(), "empty labels are refused");
  check(!makeQuery(std::string(63, 'a')).empty() && makeQuery(std::string(64, 'a')).empty(), "label limit");
  std::string longest;
  for (int i = 0; i < 126; ++i) longest += "a.";
  check(!makeQuery(longest + 'a').empty() && makeQuery(longest + "aa").empty(), "name limit");
  std::array<uint8_t, 10> small;
  check(tailscale::writeAddressQuery(ID, NAME, small) == 0, "a small buffer is refused");
}

void testReply() {
  const Bytes query = makeQuery(NAME);
  const Bytes good = makeReply(query, {ADDRESS_RECORD});
  check(read(query, good) == DnsReply::Address, "an address");
  check(read(query, makeReply(query, {ALIAS_RECORD, ADDRESS_RECORD})) == DnsReply::Address, "behind an alias");
  check(read(query, makeReply(query, {ALIAS_RECORD})) == DnsReply::NoAddress, "an alias alone");
  check(read(query, makeReply(query, {})) == DnsReply::NoAddress, "no records");
  check(read(query, makeReply(query, {}, 3)) == DnsReply::NoAddress, "no such name");
  check(read(query, query) == DnsReply::Ignored, "a question is not a reply");
  check(read(makeQuery(NAME, ID + 1), good) == DnsReply::Ignored, "the reply to another query");
  check(read(makeQuery("cooks.home.example"), good) == DnsReply::Ignored, "the reply about another name");
}

void testDamagedReplies() {
  constexpr int ROUNDS = 100000;
  const Bytes query = makeQuery(NAME);
  const Bytes good = makeReply(query, {ALIAS_RECORD, ADDRESS_RECORD});
  uint32_t address = 0;
  for (size_t size = 0; size < good.size(); ++size) {
    const Bytes cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size));
    check(tailscale::readAddressReply(query, cut, address) == DnsReply::Ignored, "a cut reply is ignored");
  }
  std::mt19937 random(1);
  for (int i = 0; i < ROUNDS; ++i) {
    Bytes damaged = good;
    // After the question, which must match anyway. The sanitizers watch the reading.
    for (int n = 0; n < 3; ++n) damaged[query.size() + random() % (good.size() - query.size())] = random() & 0xFF;
    damaged[7] = random() & 0xFF;
    tailscale::readAddressReply(query, damaged, address);
  }
}

void testRoutes() {
  NameRoutes routes;
  check(routes.find(NAME).resolver == 0, "no routes, no resolver");
  const std::array<microlink_dns_route_t, 2> given = {
      {{"home.example", HOME_RESOLVER}, {"office.home.example", OFFICE_RESOLVER}}};
  routes.assign(given);
  check(routes.find(NAME).resolver == HOME_RESOLVER, "a name in the domain");
  check(routes.find("home.example").resolver == HOME_RESOLVER, "the domain itself");
  check(routes.find("BOOKS.Home.Example.").resolver == HOME_RESOLVER, "capitals and a final dot");
  check(routes.find("a.office.home.example").resolver == OFFICE_RESOLVER, "the longest domain wins");
  check(routes.find("nothome.example").resolver == 0, "only whole labels count");
  check(routes.find("example").resolver == 0 && routes.find("").resolver == 0, "other names");
  check(routes.find(NAME).ownDomain, "a route for a domain");

  const std::array<microlink_dns_route_t, 2> forEveryName = {{{"", OFFICE_RESOLVER}, {"home.example", HOME_RESOLVER}}};
  routes.assign(forEveryName);
  check(routes.find(NAME).resolver == HOME_RESOLVER, "a domain before the resolver for every name");
  const auto other = routes.find("example");
  check(other.resolver == OFFICE_RESOLVER && !other.ownDomain, "the resolver for every name");
  check(routes.find("relay.tailscale.com").resolver == 0, "never for Tailscale's own servers");
  check(routes.find("").resolver == 0, "never without a name");
  check(routes.find("100.64.0.1").resolver == 0 && routes.find("fd7a::1").resolver == 0, "never for an address");
  routes.assign({});
  check(routes.find(NAME).resolver == 0, "an empty list ends it");
}

}  // namespace

int main() {
  testQuery();
  testReply();
  testDamagedReplies();
  testRoutes();
  return finishTests("names");
}
