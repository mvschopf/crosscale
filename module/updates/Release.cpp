#include "Release.h"

#include <array>
#include <charconv>
#include <cstring>
#include <optional>

namespace updates {

namespace {

using Version = std::array<unsigned, 3>;  // Major, minor, patch

const char* withoutPrefix(const char* tag) { return *tag == 'v' ? tag + 1 : tag; }

std::optional<Version> parse(const char* tag) {
  const char* position = withoutPrefix(tag);
  const char* const end = position + strlen(position);
  Version version{};
  for (size_t i = 0; i < version.size(); ++i) {
    if (i > 0 && (position == end || *position++ != '.')) return std::nullopt;
    const auto [next, error] = std::from_chars(position, end, version[i]);
    if (error != std::errc()) return std::nullopt;
    position = next;
  }
  if (position != end) return std::nullopt;
  return version;
}

}  // namespace

bool isNewer(const char* candidate, const char* current) {
  const auto offered = parse(candidate);
  const auto installed = parse(current);
  return offered && installed && *offered > *installed;
}

std::string firmwareName(const char* tag, const char* deviceSuffix) {
  return std::string("crosscale-") + withoutPrefix(tag) + deviceSuffix + ".bin";
}

}  // namespace updates
