#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

#include "ConnectionMachine.h"

namespace tailscale {

// Controls the tunnel without blocking the caller. connect() creates one worker
// task, which owns the adapter, the state machine and the key, and releases all
// of them before it ends. Nothing is allocated while the connection is off.
//
// connect() and disconnect() must be called from the main loop task. status()
// can be read from any task.
class TailscaleConnection {
 public:
  // Allowed: a device that is not registered asks the owner to sign in. Only for
  // callers that can show signInUrl(); the others get KeyMissing or RegistrationExpired.
  enum class SignIn : uint8_t { Refused, Allowed };

  // Wi-Fi must be connected. Returns false if the worker could not be created or
  // a previous connection is still being released; status() tells which.
  bool connect(SignIn signIn = SignIn::Refused);
  void disconnect();
  // Like disconnect(), but status() keeps ConnectionError::Cancelled until the next
  // connect(), so that the same network session does not ask the user again.
  void cancel();
  ConnectionStatus status() const { return published.load(); }
  // Not empty while the state is WaitingForSignIn. Never write it to the log.
  std::string signInUrl();

 private:
  enum class StopRequest : uint8_t { None, Disconnect, Cancel };

  static void taskEntry(void* self);
  void run();
  bool startLink(class MicrolinkAdapter& adapter);
  bool signInAgain(class MicrolinkAdapter& adapter);
  void followLink(class MicrolinkAdapter& adapter);
  LinkState linkState(class MicrolinkAdapter& adapter);
  void setSignInUrl(std::string url);
  static void keyUsed(class MicrolinkAdapter& adapter);
  static bool stopLink(class MicrolinkAdapter& adapter);
  void publish() { published.store(machine.status()); }

  ConnectionMachine machine;  // Touched only by the worker while it runs
  std::atomic<ConnectionStatus> published{ConnectionStatus{}};
  std::atomic<bool> workerRunning{false};
  std::atomic<StopRequest> stopRequest{StopRequest::None};
  SignIn signInMode = SignIn::Refused;  // Written before the worker starts, then only by the worker
  std::mutex urlMutex;
  std::string url;  // Guarded by urlMutex
};

// The device has one tunnel, shared by every screen that uses the network.
TailscaleConnection& connection();

}  // namespace tailscale
