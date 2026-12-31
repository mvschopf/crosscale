#include "AuthKey.h"

#include <algorithm>

namespace tailscale {

namespace {

constexpr std::string_view BYTE_ORDER_MARK = "\xEF\xBB\xBF";
constexpr std::string_view WHITE_SPACE = " \t\r\n";
// Tailscale's prefix, and that of Headscale, the self-hosted control server.
constexpr std::string_view KEY_PREFIXES[] = {"tskey-auth-", "hskey-auth-"};

bool isKeyCharacter(const char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}

}  // namespace

bool isBlank(const std::string_view text) { return text.find_first_not_of(WHITE_SPACE) == std::string_view::npos; }

std::string_view parseAuthKey(std::string_view text) {
  if (text.starts_with(BYTE_ORDER_MARK)) text.remove_prefix(BYTE_ORDER_MARK.size());
  const size_t first = text.find_first_not_of(WHITE_SPACE);
  if (first == std::string_view::npos) return {};
  const std::string_view key = text.substr(first, text.find_last_not_of(WHITE_SPACE) - first + 1);

  const bool knownPrefix = std::any_of(std::begin(KEY_PREFIXES), std::end(KEY_PREFIXES), [key](const auto prefix) {
    return key.starts_with(prefix) && key.size() > prefix.size();
  });
  const bool valid =
      knownPrefix && key.size() <= MAX_AUTH_KEY_LENGTH && std::all_of(key.begin(), key.end(), isKeyCharacter);
  return valid ? key : std::string_view{};
}

}  // namespace tailscale
