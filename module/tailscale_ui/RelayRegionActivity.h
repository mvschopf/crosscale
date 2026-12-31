#pragma once

#include <RelayRegion.h>

#include "TailscaleListActivity.h"

namespace tailscale {

// Settings > Connectivity > Tailscale > Relay region: saves the chosen region and closes.
class RelayRegionActivity final : public TailscaleListActivity {
 public:
  RelayRegionActivity(GfxRenderer& renderer, MappedInputManager& input);

  void onEnter() override;

 private:
  int listCount() const override { return static_cast<int>(RELAY_REGIONS.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;

  freeink::ui::ListItem rows[RELAY_REGIONS.size()]{};
};

}  // namespace tailscale
