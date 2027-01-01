#include "TailscaleScreens.h"

#include <Arduino.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <TailscaleConnection.h>
#include <TailscaleSettings.h>

#include <cstdio>
#include <memory>
#include <utility>

#include "TailscaleConnectActivity.h"
#include "TailscaleSettingsActivity.h"

namespace tailscale {

namespace {
// MicroLink may wait 15 s for its relay, and the peers may take 8 s more.
constexpr unsigned long SLEEP_TIMEOUT_MS = 30000;
constexpr unsigned long STOP_TIMEOUT_MS = 4000;  // Below the 5 s of the task watchdog
constexpr unsigned long POLL_MS = 100;
}  // namespace

bool openConnectScreen(Activity& owner, GfxRenderer& renderer, MappedInputManager& input, ActivityResultHandler next) {
  if (connection().status().state != ConnectionState::Off || !isEnabled()) return false;
  auto screen = makeUniqueNoThrow<TailscaleConnectActivity>(renderer, input);
  if (!screen) {
    LOG_ERR("TS", "OOM: connect screen, %u bytes", static_cast<unsigned>(sizeof(TailscaleConnectActivity)));
    return false;
  }
  owner.startActivityForResult(std::move(screen), std::move(next));
  return true;
}

void openSettingsScreen(Activity& owner, GfxRenderer& renderer, MappedInputManager& input) {
  auto screen = makeUniqueNoThrow<TailscaleSettingsActivity>(renderer, input);
  if (!screen) {
    LOG_ERR("TS", "OOM: settings screen, %u bytes", static_cast<unsigned>(sizeof(TailscaleSettingsActivity)));
    return;
  }
  owner.startActivityForResult(std::move(screen), [&owner](const ActivityResult&) { owner.requestUpdate(); });
}

void connectBeforeSleep() {
  if (!isEnabled() || !connection().connect()) return;
  const unsigned long startedAt = millis();
  while (connection().status().state == ConnectionState::Connecting && millis() - startedAt < SLEEP_TIMEOUT_MS) {
    delay(POLL_MS);
  }
  if (connection().status().state == ConnectionState::Connected) return;
  LOG_INF("TS", "No tunnel before sleep");
  // The SD card is about to be stopped, so do not leave the worker using it.
  connection().disconnect();
}

bool endTunnel() {
  const unsigned long startedAt = millis();
  if (!connection().status().tunnelEnded()) connection().disconnect();
  while (!connection().status().tunnelEnded()) {
    if (millis() - startedAt > STOP_TIMEOUT_MS) {
      LOG_ERR("TS", "The tunnel did not end");
      return false;
    }
    delay(POLL_MS);
  }
  return true;
}

const char* statusText(const bool enabled) {
  const ConnectionStatus status = connection().status();
  const char* idle = enabled ? tr(STR_TAILSCALE_WITH_WIFI) : tr(STR_TAILSCALE_OFF);
  switch (status.state) {
    case ConnectionState::Off:
      return idle;
    case ConnectionState::Connecting:
      return tr(STR_CONNECTING);
    case ConnectionState::Connected:
      return tr(STR_CONNECTED);
    case ConnectionState::WaitingForSignIn:
      return tr(STR_TAILSCALE_SIGN_IN);
    case ConnectionState::Reconnecting:
      return tr(STR_TAILSCALE_RECONNECTING);
    case ConnectionState::Stopping:
      return tr(STR_TAILSCALE_DISCONNECTING);
    case ConnectionState::Failed:
      return status.error == ConnectionError::Cancelled ? idle : tr(STR_CONNECTION_FAILED);
  }
  return "";
}

const char* errorText() {
  switch (connection().status().error) {
    case ConnectionError::None:
    case ConnectionError::Cancelled:
      return "";
    case ConnectionError::KeyMissing:
      return tr(STR_TAILSCALE_KEY_MISSING_HINT);
    case ConnectionError::KeyInvalid:
      return tr(STR_TAILSCALE_KEY_INVALID_HINT);
    case ConnectionError::KeyRejected:
      return tr(STR_TAILSCALE_KEY_REJECTED_HINT);
    case ConnectionError::RegistrationExpired:
      return tr(STR_TAILSCALE_EXPIRED_HINT);
    case ConnectionError::SignInFailed:
      return tr(STR_TAILSCALE_SIGN_IN_FAILED);
    case ConnectionError::StartFailed:
      return tr(STR_TAILSCALE_START_FAILED);
    case ConnectionError::LinkFailed:
      return tr(STR_TAILSCALE_LINK_FAILED);
    case ConnectionError::StopFailed:
      return tr(STR_TAILSCALE_STOP_FAILED);
  }
  return "";
}

void formatAddress(char* buffer, const size_t size) {
  const uint32_t ip = connection().status().address;
  if (ip == 0) {
    snprintf(buffer, size, "-");
    return;
  }
  snprintf(buffer, size, "%u.%u.%u.%u", static_cast<unsigned>(ip >> 24), static_cast<unsigned>(ip >> 16 & 0xFF),
           static_cast<unsigned>(ip >> 8 & 0xFF), static_cast<unsigned>(ip & 0xFF));
}

}  // namespace tailscale
