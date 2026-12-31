#pragma once

#include <cstddef>
#include <string_view>

namespace tailscale {

inline constexpr size_t MAX_AUTH_KEY_LENGTH = 128;

// Finds the auth key in the text of a key file: skips a byte order mark and
// surrounding white space. Returns an empty view if the rest is not an auth key.
// The result points into `text`.
std::string_view parseAuthKey(std::string_view text);
bool isBlank(std::string_view text);

}  // namespace tailscale
