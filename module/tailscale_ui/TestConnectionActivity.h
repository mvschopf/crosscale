#pragma once

#include <ServerCheck.h>

#include <memory>

#include "TailscaleListActivity.h"

namespace tailscale {

// Settings > Connectivity > Tailscale > Test connection: goes the way to the sync
// server, or to the first catalog if there is none, and shows where it stops.
class TestConnectionActivity final : public TailscaleListActivity {
 public:
  TestConnectionActivity(GfxRenderer& renderer, MappedInputManager& input);

  void onEnter() override;
  void loop() override;
  bool preventAutoSleep() override { return running; }

 private:
  enum Step : uint8_t { STEP_WIFI, STEP_TAILSCALE, STEP_ADDRESS, STEP_SERVER, STEP_COUNT };

  int listCount() const override { return STEP_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override { app.clearTapFlash(); }
  const char* headerTitle() const override;

  void joinWifi();
  void startTunnel();
  void followTunnel();
  void startServerCheck();
  void followServerCheck();
  void enterStep(Step next);
  void stop(const char* reason);  // nullptr if everything worked
  const char* stepValue(int index) const;

  // Written by the loop under the render lock, read by the render task.
  Step step = STEP_WIFI;
  bool running = false;
  const char* problem = nullptr;
  ServerAddress server;
  std::string serverText;  // Host and port, as shown
  freeink::ui::ListItem rows[STEP_COUNT]{};

  std::shared_ptr<const ServerCheck> check;
  unsigned long tunnelStartedAt = 0;
};

}  // namespace tailscale
