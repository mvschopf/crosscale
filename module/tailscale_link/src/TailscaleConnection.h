#pragma once

#include <atomic>
#include <cstdint>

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
  // Wi-Fi must be connected. Returns false if the worker could not be created or
  // a previous connection is still being released; status() tells which.
  bool connect();
  void disconnect();
  // Like disconnect(), but status() keeps ConnectionError::Cancelled until the next
  // connect(), so that the same network session does not ask the user again.
  void cancel();
  ConnectionStatus status() const { return published.load(); }

 private:
  enum class StopRequest : uint8_t { None, Disconnect, Cancel };

  static void taskEntry(void* self);
  void run();
  bool startLink(class MicrolinkAdapter& adapter);
  void followLink(class MicrolinkAdapter& adapter);
  static void keyUsed(class MicrolinkAdapter& adapter);
  static bool stopLink(class MicrolinkAdapter& adapter);
  void publish() { published.store(machine.status()); }

  ConnectionMachine machine;  // Touched only by the worker while it runs
  std::atomic<ConnectionStatus> published{ConnectionStatus{}};
  std::atomic<bool> workerRunning{false};
  std::atomic<StopRequest> stopRequest{StopRequest::None};
};

// The device has one tunnel, shared by every screen that uses the network.
TailscaleConnection& connection();

}  // namespace tailscale
