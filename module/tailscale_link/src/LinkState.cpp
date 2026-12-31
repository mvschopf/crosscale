#include "LinkState.h"

#include <microlink.h>

namespace tailscale {

LinkState linkStateFromMicrolink(const int microlinkState) {
  switch (microlinkState) {
    case ML_STATE_IDLE:
      return LinkState::Off;
    case ML_STATE_WIFI_WAIT:
    case ML_STATE_CONNECTING:
    case ML_STATE_REGISTERING:
      return LinkState::Connecting;
    case ML_STATE_CONNECTED:
      return LinkState::Connected;
    case ML_STATE_RECONNECTING:
      return LinkState::Reconnecting;
    case ML_STATE_AUTH_FAILED:
      return LinkState::KeyRejected;
    case ML_STATE_NEEDS_LOGIN:
      return LinkState::LoginRequired;
    default:
      return LinkState::Failed;
  }
}

}  // namespace tailscale
