#include "TailscaleSettingsActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <RelayRegion.h>
#include <TailscaleConnection.h>
#include <WiFi.h>

#include <string>
#include <utility>

#include "RelayRegionActivity.h"
#include "SilentRestart.h"
#include "TailscaleConnectActivity.h"
#include "TailscaleScreens.h"
#include "TestConnectionActivity.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"

namespace tailscale {

namespace {
constexpr unsigned long WIFI_SETTLE_MS = 30;  // As CrossPoint's own screens do
}  // namespace

TailscaleSettingsActivity::TailscaleSettingsActivity(GfxRenderer& renderer, MappedInputManager& input)
    : TailscaleListActivity("TailscaleSettings", renderer, input) {
  for (int i = 0; i < ROW_COUNT; ++i) rows[i].actionValue = static_cast<int16_t>(i);
}

const char* TailscaleSettingsActivity::headerTitle() const { return tr(STR_TAILSCALE); }

void TailscaleSettingsActivity::onEnter() {
  UiListActivity::onEnter();
  RenderLock lock(*this);
  enabled = isEnabled();
  region = RELAY_REGIONS[relayRegionIndex(relayRegion())].name;
  shown = connection().status();
  refreshKeyState();
}

void TailscaleSettingsActivity::onExit() {
  UiListActivity::onExit();
  if (WiFi.getMode() == WIFI_MODE_NULL) return;
  // Every CrossPoint network screen ends this way. The restart also releases the
  // tunnel. It returns without restarting when the reader is going to sleep.
  WiFi.disconnect(false);
  delay(WIFI_SETTLE_MS);
  silentRestartToSettings();
}

void TailscaleSettingsActivity::refreshKeyState() {
  std::string key;
  keyFile = readKeyFile(key);
  wipe(key);
  known = registration();
}

const char* TailscaleSettingsActivity::keyText() const {
  if (keyFile == KeyFile::Present) return tr(STR_TAILSCALE_KEY_FOUND);
  if (keyFile == KeyFile::Invalid) return tr(STR_TAILSCALE_KEY_INVALID);
  if (known == Registration::Expired) return tr(STR_TAILSCALE_KEY_EXPIRED);
  return known == Registration::Registered ? tr(STR_TAILSCALE_KEY_NOT_NEEDED) : tr(STR_TAILSCALE_KEY_MISSING);
}

bool TailscaleSettingsActivity::tunnelInUse() const {
  return shown.state != ConnectionState::Off && shown.state != ConnectionState::Failed;
}

void TailscaleSettingsActivity::loop() {
  const ConnectionStatus now = connection().status();
  if (!(now == shown)) {
    RenderLock lock(*this);
    shown = now;
    refreshKeyState();
    requestUpdate();
  }
  UiListActivity::loop();
}

void TailscaleSettingsActivity::activateIndex(const int index) {
  app.clearTapFlash();
  if (index == ROW_ENABLED) toggleEnabled();
  if (index == ROW_CONNECT) toggleConnection();
  if (index == ROW_REGION) openRegions();
  if (index == ROW_TEST) openTest();
}

void TailscaleSettingsActivity::toggleEnabled() {
  if (!setEnabled(!enabled)) return;
  {
    RenderLock lock(*this);
    enabled = !enabled;
  }
  if (!enabled) connection().disconnect();
  requestUpdate();
}

void TailscaleSettingsActivity::toggleConnection() {
  if (tunnelInUse()) {
    connection().disconnect();
    return;
  }
  if (!enabled) return;
  if (WiFi.status() == WL_CONNECTED) {
    // Only the connect screen can show the code to sign in.
    if (known == Registration::Registered || keyFile != KeyFile::Missing) {
      connection().connect();
    } else {
      openConnectScreen();
    }
    return;
  }
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    LOG_ERR("TS", "OOM: Wi-Fi selection, %u bytes", static_cast<unsigned>(sizeof(WifiSelectionActivity)));
    return;
  }
  // The Wi-Fi screen opens the Tailscale connect screen by itself.
  startActivityForResult(std::move(wifi), [this](const ActivityResult&) { requestUpdate(); });
}

void TailscaleSettingsActivity::openConnectScreen() {
  auto screen = makeUniqueNoThrow<TailscaleConnectActivity>(renderer, mappedInput);
  if (!screen) {
    LOG_ERR("TS", "OOM: connect screen, %u bytes", static_cast<unsigned>(sizeof(TailscaleConnectActivity)));
    return;
  }
  startActivityForResult(std::move(screen), [this](const ActivityResult&) { requestUpdate(); });
}

void TailscaleSettingsActivity::openRegions() {
  auto regions = makeUniqueNoThrow<RelayRegionActivity>(renderer, mappedInput);
  if (!regions) {
    LOG_ERR("TS", "OOM: relay regions, %u bytes", static_cast<unsigned>(sizeof(RelayRegionActivity)));
    return;
  }
  startActivityForResult(std::move(regions), [this](const ActivityResult&) {
    {
      RenderLock lock(*this);
      region = RELAY_REGIONS[relayRegionIndex(relayRegion())].name;
    }
    requestUpdate();
  });
}

void TailscaleSettingsActivity::openTest() {
  if (!enabled) return;
  auto test = makeUniqueNoThrow<TestConnectionActivity>(renderer, mappedInput);
  if (!test) {
    LOG_ERR("TS", "OOM: connection test, %u bytes", static_cast<unsigned>(sizeof(TestConnectionActivity)));
    return;
  }
  startActivityForResult(std::move(test), [this](const ActivityResult&) { requestUpdate(); });
}

void TailscaleSettingsActivity::buildScreen(UiScreen& screen) {
  formatAddress(address, sizeof(address));
  rows[ROW_ENABLED].label = tr(STR_TAILSCALE);
  GUI.setCheckboxRow(rows[ROW_ENABLED], enabled);
  rows[ROW_STATE].label = tr(STR_TAILSCALE_STATE);
  rows[ROW_STATE].value = statusText(enabled);
  const char* error = errorText();
  rows[ROW_STATE].subtitle = *error == '\0' ? nullptr : error;
  rows[ROW_ADDRESS].label = tr(STR_TAILSCALE_ADDRESS);
  rows[ROW_ADDRESS].value = address;
  rows[ROW_KEY].label = tr(STR_TAILSCALE_KEY);
  rows[ROW_KEY].value = keyText();
  rows[ROW_CONNECT].label = tunnelInUse() ? tr(STR_TAILSCALE_DISCONNECT) : tr(STR_TAILSCALE_CONNECT_NOW);
  rows[ROW_CONNECT].value = enabled || tunnelInUse() ? nullptr : tr(STR_TAILSCALE_TURN_ON_FIRST);
  rows[ROW_REGION].label = tr(STR_TAILSCALE_REGION);
  rows[ROW_REGION].value = region;
  rows[ROW_TEST].label = tr(STR_TAILSCALE_TEST);
  rows[ROW_TEST].value = enabled ? nullptr : tr(STR_TAILSCALE_TURN_ON_FIRST);

  showList(screen, rows);
}

}  // namespace tailscale
