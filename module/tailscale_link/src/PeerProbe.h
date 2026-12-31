#pragma once

#include <freertos/FreeRTOS.h>

#include <cstdint>

struct microlink_s;
struct microlink_udp_socket;

namespace tailscale {

// MicroLink reports a connection before it has a session with any peer, and a
// request sent in that gap fails at once. The probe asks for those sessions by
// sending one small datagram to each online peer, and tells when all of them
// exist. A time limit covers peers that are listed as online but do not answer.
//
// Used only by the adapter, from its task. Destroy it before the handle.
class PeerProbe {
 public:
  explicit PeerProbe(microlink_s* handle);
  ~PeerProbe();
  PeerProbe(const PeerProbe&) = delete;
  PeerProbe& operator=(const PeerProbe&) = delete;

  // True once every online peer can be reached, or after the time limit. Call it
  // repeatedly; it does not wait.
  bool finished();

 private:
  bool reachAll();

  microlink_s* handle;
  microlink_udp_socket* socket;
  TickType_t startedAt;
  uint32_t reached = 0;  // One bit per index in MicroLink's peer table
};

}  // namespace tailscale
