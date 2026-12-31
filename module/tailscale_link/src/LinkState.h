#pragma once

namespace tailscale {

// Connection states used by our code. MicroLink's own states stay inside the adapter.
enum class LinkState {
  Off,
  Connecting,
  Connected,
  Reconnecting,
  KeyRejected,
  LoginRequired,  // The registration ended, or there is none
  LoginOffered,   // The same, and the server gave an address where the owner can sign in
  Failed,
};

// Maps a microlink_state_t value. Unknown values map to Failed.
LinkState linkStateFromMicrolink(int microlinkState);

}  // namespace tailscale
