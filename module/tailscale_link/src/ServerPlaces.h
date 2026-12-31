#pragma once

#include <cstdint>
#include <string>

namespace tailscale {

// Where servers were found the last time they could be asked about safely. Kept in
// the reader's internal storage, for the last few servers. Safe to call from any task.
enum class ServerPlace : uint8_t { Unknown, Tailnet, Outside };

ServerPlace rememberedPlace(const std::string& host);
bool rememberPlace(const std::string& host, ServerPlace place);

}  // namespace tailscale
