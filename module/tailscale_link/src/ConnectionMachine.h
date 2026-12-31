#pragma once

#include "ConnectionStatus.h"
#include "LinkState.h"

namespace tailscale {

// Every state change of the connection happens here. It has no I/O, tasks or
// locks, so host tests cover all of it. The controller's worker task drives it.
//
//   Off/Failed --begin--> Connecting <--> Connected <--> Reconnecting
//   Connecting <--> WaitingForSignIn
//   any active state --requestStop/fail/link error--> Stopping
//   Stopping --stopped--> Off, or Failed when there was an error
//   Stopping --stopFailed--> Failed for good: begin() is refused until a restart
class ConnectionMachine {
 public:
  // Returns false (and changes nothing) unless the machine is Off or Failed, and
  // always after stopFailed(): a second MicroLink must not run beside a stuck one.
  bool begin();
  void linkChanged(LinkState link, uint32_t address);
  void fail(ConnectionError error);
  void requestStop();
  void stopped();
  void stopFailed();

  const ConnectionStatus& status() const { return current; }

 private:
  bool active() const;
  ConnectionStatus current;
};

}  // namespace tailscale
