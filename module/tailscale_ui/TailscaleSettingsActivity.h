#pragma once

#include <ConnectionStatus.h>
#include <TailscaleSettings.h>

#include "TailscaleListActivity.h"

namespace tailscale {

// Settings > Connectivity > Tailscale: on/off, state, address, key, a manual
// connection to try it out, the relay region, and a test of the way to the server. A connection made here ends when the
// screen closes.
class TailscaleSettingsActivity final : public TailscaleListActivity {
 public:
  TailscaleSettingsActivity(GfxRenderer& renderer, MappedInputManager& input);

  void onEnter() override;
  void onExit() override;
  void loop() override;

 private:
  enum Row : uint8_t { ROW_ENABLED, ROW_STATE, ROW_ADDRESS, ROW_KEY, ROW_CONNECT, ROW_REGION, ROW_TEST, ROW_COUNT };
  static constexpr size_t ADDRESS_SIZE = sizeof("255.255.255.255");

  int listCount() const override { return ROW_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;

  void refreshKeyState();
  const char* keyText() const;
  bool tunnelInUse() const;
  void toggleEnabled();
  void toggleConnection();
  void openConnectScreen();
  void openRegions();
  void openTest();

  // Written by the loop under the render lock, read by the render task.
  bool enabled = false;
  Registration known = Registration::None;
  const char* region = "";
  KeyFile keyFile = KeyFile::Missing;
  ConnectionStatus shown;
  char address[ADDRESS_SIZE] = {};
  freeink::ui::ListItem rows[ROW_COUNT]{};
};

}  // namespace tailscale
