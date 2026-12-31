#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

// HTTPS for downloading firmware. CrossPoint's own HttpDownloader accepts any
// certificate, so whoever controls the Wi-Fi could send a false firmware. This one
// checks the server's name and its certificate against ESP-IDF's list of public
// authorities, also after a redirect, and never leaves HTTPS.
namespace updates {

enum class FetchResult : uint8_t {
  Ok,
  NotFound,  // The server answered 404
  Stopped,   // `onData` returned false
  Failed     // No connection, a certificate that is not valid, or an incomplete answer
};

// Gives the body to `onData` piece by piece. Blocks until the end.
FetchResult fetchVerified(const char* url, const std::function<bool(const uint8_t* data, size_t size)>& onData);

}  // namespace updates
