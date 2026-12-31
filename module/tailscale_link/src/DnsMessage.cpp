#include "DnsMessage.h"

#include <algorithm>

namespace tailscale {

namespace {

// RFC 1035, section 4.1
constexpr size_t HEADER_SIZE = 12;
constexpr size_t FLAGS_OFFSET = 2;
constexpr size_t QUESTION_COUNT_OFFSET = 4;
constexpr size_t ANSWER_COUNT_OFFSET = 6;
constexpr uint8_t FLAG_RECURSION_DESIRED = 0x01;  // First flags byte
constexpr uint8_t FLAG_REPLY = 0x80;
constexpr uint8_t MASK_ERROR = 0x0F;  // Second flags byte
constexpr size_t MAX_LABEL_LENGTH = 63;
constexpr uint8_t POINTER = 0xC0;  // The rest of the name is elsewhere in the message
constexpr uint16_t TYPE_ADDRESS = 1;
constexpr uint16_t CLASS_INTERNET = 1;
constexpr size_t QUESTION_FIELDS_SIZE = 4;  // Type and class
constexpr size_t RECORD_FIELDS_SIZE = 10;   // Type, class, lifetime and data length
constexpr size_t DATA_LENGTH_OFFSET = 8;
constexpr size_t ADDRESS_SIZE = 4;

uint16_t read16(const std::span<const uint8_t> data, const size_t at) {
  return static_cast<uint16_t>(data[at] << 8 | data[at + 1]);
}

void write16(const std::span<uint8_t> data, const size_t at, const uint16_t value) {
  data[at] = static_cast<uint8_t>(value >> 8);
  data[at + 1] = static_cast<uint8_t>(value);
}

// Moves `at` behind the name that starts there. False if the name leaves the message.
bool skipName(const std::span<const uint8_t> data, size_t& at) {
  while (at < data.size()) {
    const uint8_t length = data[at];
    if ((length & POINTER) == POINTER) {
      at += 2;
      return at <= data.size();
    }
    at += size_t{1} + length;
    if (length == 0) return true;
  }
  return false;
}

}  // namespace

size_t writeAddressQuery(const uint16_t id, std::string_view name, const std::span<uint8_t> out) {
  if (name.ends_with('.')) name.remove_suffix(1);
  // A name takes one more byte than its text, plus the final zero.
  const size_t size = HEADER_SIZE + name.size() + 2 + QUESTION_FIELDS_SIZE;
  if (name.empty() || size > std::min(out.size(), MAX_DNS_QUERY_SIZE)) return 0;

  std::fill_n(out.begin(), size, uint8_t{0});
  write16(out, 0, id);
  out[FLAGS_OFFSET] = FLAG_RECURSION_DESIRED;
  write16(out, QUESTION_COUNT_OFFSET, 1);

  size_t at = HEADER_SIZE;
  while (!name.empty()) {
    const std::string_view label = name.substr(0, name.find('.'));
    if (label.empty() || label.size() > MAX_LABEL_LENGTH) return 0;
    out[at++] = static_cast<uint8_t>(label.size());
    at = static_cast<size_t>(std::copy(label.begin(), label.end(), out.begin() + at) - out.begin());
    name.remove_prefix(std::min(name.size(), label.size() + 1));
  }
  write16(out, at + 1, TYPE_ADDRESS);
  write16(out, at + 3, CLASS_INTERNET);
  return size;
}

DnsReply readAddressReply(const std::span<const uint8_t> query, const std::span<const uint8_t> reply,
                          uint32_t& address) {
  if (query.size() < HEADER_SIZE || reply.size() < query.size()) return DnsReply::Ignored;
  const bool sameId = read16(query, 0) == read16(reply, 0);
  const bool sameQuestion = read16(reply, QUESTION_COUNT_OFFSET) == 1 &&
                            std::equal(query.begin() + HEADER_SIZE, query.end(), reply.begin() + HEADER_SIZE);
  if (!sameId || !sameQuestion || (reply[FLAGS_OFFSET] & FLAG_REPLY) == 0) return DnsReply::Ignored;
  if ((reply[FLAGS_OFFSET + 1] & MASK_ERROR) != 0) return DnsReply::NoAddress;

  // An alias comes with the records of the name it stands for, so the first address counts.
  size_t at = query.size();
  for (uint16_t left = read16(reply, ANSWER_COUNT_OFFSET); left > 0; --left) {
    if (!skipName(reply, at) || reply.size() - at < RECORD_FIELDS_SIZE) return DnsReply::Ignored;
    const uint16_t type = read16(reply, at);
    const uint16_t recordClass = read16(reply, at + 2);
    const size_t length = read16(reply, at + DATA_LENGTH_OFFSET);
    at += RECORD_FIELDS_SIZE;
    if (reply.size() - at < length) return DnsReply::Ignored;
    if (type == TYPE_ADDRESS && recordClass == CLASS_INTERNET && length == ADDRESS_SIZE) {
      address = static_cast<uint32_t>(read16(reply, at)) << 16 | read16(reply, at + 2);
      return DnsReply::Address;
    }
    at += length;
  }
  return DnsReply::NoAddress;
}

}  // namespace tailscale
