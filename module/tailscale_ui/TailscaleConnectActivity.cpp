#include "TailscaleConnectActivity.h"

#include <Arduino.h>
#include <I18n.h>
#include <TailscaleConnection.h>

#include "TailscaleScreens.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace tailscale {

namespace {
constexpr unsigned long TIMEOUT_MS = 30000;
constexpr int SIDE_MARGIN = 30;
constexpr int MAX_MESSAGE_LINES = 6;
}  // namespace

void TailscaleConnectActivity::onEnter() {
  Activity::onEnter();
  startedAt = millis();
  // A false return is visible in status(), which loop() checks.
  connection().connect();
  requestUpdate();
}

void TailscaleConnectActivity::onExit() {
  Activity::onExit();
  // Also on the way to sleep, so that nothing goes on unseen.
  if (connection().status().state != ConnectionState::Connected) connection().cancel();
}

void TailscaleConnectActivity::enterPhase(const Phase next) {
  phase.store(next);
  requestUpdate();
}

void TailscaleConnectActivity::loop() {
  const ConnectionStatus status = connection().status();
  if (status.state == ConnectionState::Connected) {
    finish();
    return;
  }
  if (phase.load() != Phase::Failed && status.error != ConnectionError::None) {
    enterPhase(Phase::Failed);
    return;
  }
  if (phase.load() == Phase::Waiting && millis() - startedAt > TIMEOUT_MS) {
    enterPhase(Phase::TimedOut);
    return;
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
    finish();
  }
}

void TailscaleConnectActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int middle = renderer.getScreenHeight() / 2;
  const Phase shown = phase.load();

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_TAILSCALE));

  const char* title = shown == Phase::Waiting ? tr(STR_CONNECTING) : tr(STR_CONNECTION_FAILED);
  renderer.drawCenteredText(UI_12_FONT_ID, middle - renderer.getLineHeight(UI_12_FONT_ID) * 2, title, true,
                            EpdFontFamily::BOLD);

  const char* message = shown == Phase::Failed     ? errorText()
                        : shown == Phase::TimedOut ? tr(STR_TAILSCALE_TIMEOUT)
                                                   : "";
  int y = middle;
  for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, message, width - 2 * SIDE_MARGIN, MAX_MESSAGE_LINES)) {
    renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
    y += renderer.getLineHeight(UI_10_FONT_ID);
  }
  y += renderer.getLineHeight(UI_10_FONT_ID);
  renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_TAILSCALE_SKIP_HINT));

  renderer.displayBuffer();
}

}  // namespace tailscale
