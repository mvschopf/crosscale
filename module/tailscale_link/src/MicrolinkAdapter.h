#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "LinkState.h"

struct microlink_s;

namespace tailscale {

// The only class that talks to MicroLink. It owns the MicroLink handle: start()
// creates it, stop() and the destructor release it. Not thread-safe: one task
// must own the instance.
//
// start() returns quickly, and the connection continues in MicroLink's tasks.
// stop() can block for up to CONFIG_ML_STOP_TIMEOUT_MS, so never call it (or
// destroy a running adapter) from the UI task.
class MicrolinkAdapter {
 public:
  MicrolinkAdapter();
  ~MicrolinkAdapter();
  MicrolinkAdapter(const MicrolinkAdapter&) = delete;
  MicrolinkAdapter& operator=(const MicrolinkAdapter&) = delete;

  // A server does not accept a new auth key together with an expired device key. Call
  // it before start(); MicroLink then makes a new one and stays the same device.
  static bool renewDeviceKey();

  // Wi-Fi must already be connected. The adapter keeps its own copy of both
  // strings, because MicroLink only stores the pointers it is given.
  bool start(const char* authKey, const char* deviceName, uint16_t relayRegion);
  // Returns false if a MicroLink task is still busy; call stop() again, or abandon().
  bool stop();
  // For a MicroLink that does not stop: wipes the key and gives everything else up.
  // MicroLink parks its memory instead of freeing what a stuck task may still use.
  // Start no other MicroLink until the device restarts.
  void abandon();

  // Wipes the key once the device is registered. MicroLink then finds an empty key
  // and identifies itself with the device's own keys, as in every later session.
  void forgetKey();

  // Call it repeatedly while connecting. It reports Connected only when the online
  // peers can be reached (see PeerProbe), and does not wait.
  LinkState state();
  // Where the owner can sign in, or empty. Whoever opens it can add this device to
  // an account, so it is only for the screen, never for the log.
  std::string loginUrl() const;
  // Tailnet IPv4 address in host byte order, or 0 while there is none.
  uint32_t address() const;

 private:
  struct Credentials;

  void updateNameRoutes() const;
  LinkState loginState();

  microlink_s* handle = nullptr;
  std::unique_ptr<Credentials> credentials;
  std::unique_ptr<class PeerProbe> probe;  // Only between MicroLink's connection and ours
  bool loginOffered = false;               // Since start()
  bool peersReached = false;               // Checked once; later drops are MicroLink's own states
};

}  // namespace tailscale
