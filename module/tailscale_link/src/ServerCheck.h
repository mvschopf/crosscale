#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

#include "ServerAddress.h"

namespace tailscale {

enum class ServerCheckResult : uint8_t {
  Running,
  NameUnknown,  // No name server knows the name, or none answered
  NoAnswer,     // Nothing came back from the address
  Refused,      // The device answered, but no program listens on the port
  Reached,
};

// Finds a server and opens a connection to it, without sending anything. It runs in
// a task of its own. The task and the caller share the object, so the caller can
// drop it at any time; the task ends by itself, after some 20 seconds at most.
class ServerCheck {
 public:
  // Returns nullptr if there is no memory for it.
  static std::shared_ptr<const ServerCheck> start(ServerAddress server);

  explicit ServerCheck(ServerAddress server) : server(std::move(server)) {}

  ServerCheckResult result() const { return outcome.load(); }
  // In host byte order; 0 until it is known.
  uint32_t address() const { return found.load(); }

 private:
  static void taskEntry(void* shared);
  ServerCheckResult run();

  const ServerAddress server;
  std::atomic<uint32_t> found{0};
  std::atomic<ServerCheckResult> outcome{ServerCheckResult::Running};
};

}  // namespace tailscale
