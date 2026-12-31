#include "RelayRegionActivity.h"

#include <I18n.h>
#include <TailscaleConnection.h>
#include <TailscaleSettings.h>

namespace tailscale {

RelayRegionActivity::RelayRegionActivity(GfxRenderer& renderer, MappedInputManager& input)
    : TailscaleListActivity("TailscaleRelayRegion", renderer, input) {}

const char* RelayRegionActivity::headerTitle() const { return tr(STR_TAILSCALE_REGION); }

void RelayRegionActivity::onEnter() {
  UiListActivity::onEnter();
  RenderLock lock(*this);
  nav.selected = static_cast<int>(relayRegionIndex(relayRegion()));
  for (int i = 0; i < listCount(); ++i) {
    rows[i].label = RELAY_REGIONS[i].name;
    rows[i].value = i == nav.selected ? tr(STR_SELECTED) : nullptr;
    rows[i].actionValue = static_cast<int16_t>(i);
  }
}

void RelayRegionActivity::activateIndex(const int index) {
  app.clearTapFlash();
  const uint16_t chosen = RELAY_REGIONS[index].id;
  // MicroLink reads the region only when it starts.
  if (chosen != relayRegion() && setRelayRegion(chosen)) connection().disconnect();
  finish();
}

void RelayRegionActivity::buildScreen(UiScreen& screen) { showList(screen, rows); }

}  // namespace tailscale
