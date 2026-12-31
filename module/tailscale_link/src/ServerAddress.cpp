#include "ServerAddress.h"

#include <algorithm>
#include <charconv>

namespace tailscale {

namespace {

constexpr uint16_t HTTP_PORT = 80;
constexpr uint16_t HTTPS_PORT = 443;
constexpr uint32_t TAILNET = 0x64400000;  // 100.64.0.0
constexpr uint32_t TAILNET_MASK = 0xFFC00000;
constexpr int IPV4_PARTS = 4;
constexpr uint32_t MAX_IPV4_PART = 255;

char lower(const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

std::string toLower(const std::string_view text) {
  std::string result(text);
  std::transform(result.begin(), result.end(), result.begin(), lower);
  return result;
}

// The whole text must be one number.
template <typename Number>
bool parseNumber(const std::string_view text, Number& number) {
  const char* end = text.data() + text.size();
  const auto [stop, error] = std::from_chars(text.data(), end, number);
  return error == std::errc{} && stop == end;
}

}  // namespace

ServerAddress parseServerAddress(std::string_view url) {
  ServerAddress server;
  server.port = HTTP_PORT;
  const size_t scheme = url.find("://");
  if (scheme != std::string_view::npos) {
    if (toLower(url.substr(0, scheme)) == "https") server.port = HTTPS_PORT;
    url.remove_prefix(scheme + 3);
  }
  url = url.substr(0, url.find_first_of("/?#"));
  const size_t user = url.rfind('@');
  if (user != std::string_view::npos) url.remove_prefix(user + 1);
  const size_t colon = url.rfind(':');
  if (colon != std::string_view::npos) {
    if (!parseNumber(url.substr(colon + 1), server.port)) return {};
    url = url.substr(0, colon);
  }
  server.host = toLower(url);
  return server;
}

uint32_t parseIpv4(std::string_view host) {
  uint32_t address = 0;
  for (int part = 1; part <= IPV4_PARTS; ++part) {
    const size_t dot = host.find('.');
    uint32_t value = 0;
    if (!parseNumber(host.substr(0, dot), value) || value > MAX_IPV4_PART) return 0;
    if ((dot == std::string_view::npos) != (part == IPV4_PARTS)) return 0;
    address = address << 8 | value;
    if (part < IPV4_PARTS) host.remove_prefix(dot + 1);
  }
  return address;
}

bool isTailnetAddress(const uint32_t address) { return (address & TAILNET_MASK) == TAILNET; }

}  // namespace tailscale
