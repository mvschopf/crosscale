#include "ConnectionMachine.h"

namespace tailscale {

bool ConnectionMachine::active() const {
  return current.state == ConnectionState::Connecting || current.state == ConnectionState::Connected ||
         current.state == ConnectionState::Reconnecting || current.state == ConnectionState::WaitingForSignIn;
}

bool ConnectionMachine::begin() {
  if (current.state != ConnectionState::Off && current.state != ConnectionState::Failed) return false;
  if (current.error == ConnectionError::StopFailed) return false;
  current = {ConnectionState::Connecting, ConnectionError::None, 0};
  return true;
}

void ConnectionMachine::linkChanged(const LinkState link, const uint32_t address) {
  if (!active()) return;
  switch (link) {
    case LinkState::Off:
    case LinkState::Connecting:
      // MicroLink passes through its connecting states again after a drop.
      if (current.state == ConnectionState::Connected) current.state = ConnectionState::Reconnecting;
      if (current.state == ConnectionState::WaitingForSignIn) current.state = ConnectionState::Connecting;
      current.address = 0;
      break;
    case LinkState::Connected:
      // Without an address existing features cannot use the tunnel yet.
      if (address == 0) return;
      current.state = ConnectionState::Connected;
      current.address = address;
      break;
    case LinkState::Reconnecting:
      if (current.state == ConnectionState::Connected) current.state = ConnectionState::Reconnecting;
      current.address = 0;
      break;
    case LinkState::KeyRejected:
      fail(current.state == ConnectionState::WaitingForSignIn ? ConnectionError::SignInFailed
                                                              : ConnectionError::KeyRejected);
      break;
    case LinkState::LoginRequired:
      fail(ConnectionError::RegistrationExpired);
      break;
    case LinkState::LoginOffered:
      current.state = ConnectionState::WaitingForSignIn;
      current.address = 0;
      break;
    case LinkState::Failed:
      fail(ConnectionError::LinkFailed);
      break;
  }
}

void ConnectionMachine::fail(const ConnectionError error) {
  if (active()) current = {ConnectionState::Stopping, error, 0};
}

void ConnectionMachine::requestStop() {
  if (active()) current = {ConnectionState::Stopping, ConnectionError::None, 0};
}

void ConnectionMachine::stopped() {
  if (current.state != ConnectionState::Stopping) return;
  current.state = current.error == ConnectionError::None ? ConnectionState::Off : ConnectionState::Failed;
}

void ConnectionMachine::stopFailed() {
  if (current.state == ConnectionState::Stopping) current = {ConnectionState::Failed, ConnectionError::StopFailed, 0};
}

}  // namespace tailscale
