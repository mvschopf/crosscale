#pragma once

#include <ConnectionStatus.h>

#include <atomic>

#include "activities/Activity.h"

namespace tailscale {

// Waits for the tunnel after Wi-Fi connects. Closes by itself on success. Closing
// it any other way cancels the connection.
class TailscaleConnectActivity final : public Activity {
 public:
  TailscaleConnectActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("TailscaleConnect", renderer, input) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return phase.load() == Phase::Waiting; }

 private:
  enum class Phase : uint8_t { Waiting, TimedOut, Failed };

  void enterPhase(Phase next);

  std::atomic<Phase> phase{Phase::Waiting};  // Written by the loop, read by the render task
  unsigned long startedAt = 0;
};

}  // namespace tailscale
