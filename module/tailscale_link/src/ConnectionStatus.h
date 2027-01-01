#pragma once

#include <cstdint>

namespace tailscale {

enum class ConnectionState : uint8_t {
  Off,               // No task and no tunnel
  Connecting,        // Reading the key, starting MicroLink or waiting for the tailnet
  Connected,         // The tunnel is up and has an address
  Reconnecting,      // It was connected and MicroLink is trying again
  Stopping,          // Releasing the tunnel, after a request or an error
  Failed,            // Over because of `error`; connect() tries again, except after StopFailed
  WaitingForSignIn,  // The owner has to open signInUrl() and approve this device
};

enum class ConnectionError : uint8_t {
  None,
  KeyMissing,           // Not registered yet, and there is no key
  KeyInvalid,           // The key file does not contain an auth key
  KeyRejected,          // The control server refused the key or the device
  StartFailed,          // Not enough memory, or storage failure
  LinkFailed,           // MicroLink reported a general error
  Cancelled,            // The user went on without waiting for the connection
  StopFailed,           // MicroLink did not end in time; only a restart releases it
  RegistrationExpired,  // The registration ended, or was removed in the admin console
  SignInFailed,         // The control server ended the sign-in
};

struct ConnectionStatus {
  ConnectionState state = ConnectionState::Off;
  ConnectionError error = ConnectionError::None;
  uint32_t address = 0;  // Tailnet IPv4 in host byte order; 0 unless connected

  // Nothing of the tunnel is left. After StopFailed MicroLink may still be running.
  bool tunnelEnded() const {
    return state == ConnectionState::Off || (state == ConnectionState::Failed && error != ConnectionError::StopFailed);
  }
};

inline bool operator==(const ConnectionStatus& a, const ConnectionStatus& b) {
  return a.state == b.state && a.error == b.error && a.address == b.address;
}

}  // namespace tailscale
