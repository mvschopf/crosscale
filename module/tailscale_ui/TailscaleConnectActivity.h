#pragma once

#include <ConnectionStatus.h>

#include <atomic>
#include <string>

#include "activities/Activity.h"

namespace tailscale {

// Waits for the tunnel after Wi-Fi connects. If the reader is not registered, shows
// the address to sign in as a QR code. Closes by itself on success. Closing
// it any other way cancels the connection.
class TailscaleConnectActivity final : public Activity {
 public:
  TailscaleConnectActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("TailscaleConnect", renderer, input) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return waiting(); }

 private:
  enum class Phase : uint8_t { Waiting, SignIn, TimedOut, SignInTimedOut, Failed };

  bool waiting() const { return phase.load() == Phase::Waiting || phase.load() == Phase::SignIn; }
  void enterPhase(Phase next);
  void followSignIn(bool wanted);
  void checkTime();
  const char* message() const;
  int drawLines(const char* text, int y);  // Returns where the next text goes
  void renderSignIn();
  void renderMessage();

  std::atomic<Phase> phase{Phase::Waiting};  // Written by the loop, read by the render task
  std::string url;                           // Written by the loop under the render lock
  unsigned long startedAt = 0;
};

}  // namespace tailscale
