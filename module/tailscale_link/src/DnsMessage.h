#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace tailscale {

inline constexpr size_t MAX_DNS_QUERY_SIZE = 12 + 255 + 4;  // Header, longest name, type and class
inline constexpr size_t MAX_DNS_REPLY_SIZE = 512;           // RFC 1035, over UDP

// Writes a question for the IPv4 address of `name`, and returns its size. Returns
// 0 if the name is not valid or does not fit.
size_t writeAddressQuery(uint16_t id, std::string_view name, std::span<uint8_t> out);

enum class DnsReply {
  Ignored,    // Damaged, or not the answer to this query
  NoAddress,  // The resolver knows no such name, or no IPv4 address for it
  Address,
};

// Checks a reply against the query it belongs to. `address` is set, in host byte
// order, only with DnsReply::Address. Any input is safe.
DnsReply readAddressReply(std::span<const uint8_t> query, std::span<const uint8_t> reply, uint32_t& address);

}  // namespace tailscale
