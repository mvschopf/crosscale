#include "TailscaleConnectActivity.h"

#include <Arduino.h>
#include <I18n.h>
#include <TailscaleConnection.h>

#include <utility>

#include "TailscaleScreens.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/QrUtils.h"

namespace tailscale {

namespace {
constexpr unsigned long TIMEOUT_MS = 30000;
constexpr unsigned long SIGN_IN_TIMEOUT_MS = 10 * 60 * 1000;  // Time to find the phone and sign in
constexpr int SIDE_MARGIN = 30;
constexpr int MAX_MESSAGE_LINES = 6;
constexpr int QR_SIZE = 330;
}  // namespace

void TailscaleConnectActivity::onEnter() {
  Activity::onEnter();
  startedAt = millis();
  // A false return is visible in status(), which loop() checks.
  connection().connect(TailscaleConnection::SignIn::Allowed);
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

// The server can replace the address while the owner has not signed in yet.
void TailscaleConnectActivity::followSignIn(const bool wanted) {
  if (!wanted && phase.load() == Phase::Waiting) return;
  std::string current = wanted ? connection().signInUrl() : std::string();
  if (current == url) return;
  if (wanted != (phase.load() == Phase::SignIn)) startedAt = millis();
  {
    RenderLock lock(*this);
    url = std::move(current);
  }
  enterPhase(wanted ? Phase::SignIn : Phase::Waiting);
}

void TailscaleConnectActivity::checkTime() {
  const unsigned long elapsed = millis() - startedAt;
  if (phase.load() == Phase::Waiting && elapsed > TIMEOUT_MS) enterPhase(Phase::TimedOut);
  if (phase.load() == Phase::SignIn && elapsed > SIGN_IN_TIMEOUT_MS) enterPhase(Phase::SignInTimedOut);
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
  if (waiting()) {
    followSignIn(status.state == ConnectionState::WaitingForSignIn);
    checkTime();
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
    finish();
  }
}

const char* TailscaleConnectActivity::message() const {
  switch (phase.load()) {
    case Phase::Waiting:
      return "";
    case Phase::SignIn:
      return tr(STR_TAILSCALE_SIGN_IN_HINT);
    case Phase::TimedOut:
      return tr(STR_TAILSCALE_TIMEOUT);
    case Phase::SignInTimedOut:
      return tr(STR_TAILSCALE_SIGN_IN_FAILED);
    case Phase::Failed:
      return errorText();
  }
  return "";
}

void TailscaleConnectActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 tr(STR_TAILSCALE));
  if (phase.load() == Phase::SignIn) {
    renderSignIn();
  } else {
    renderMessage();
  }
  renderer.displayBuffer();
}

int TailscaleConnectActivity::drawLines(const char* text, int y) {
  const int width = renderer.getScreenWidth() - 2 * SIDE_MARGIN;
  for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, text, width, MAX_MESSAGE_LINES)) {
    renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
    y += renderer.getLineHeight(UI_10_FONT_ID);
  }
  return y + renderer.getLineHeight(UI_10_FONT_ID) / 2;
}

void TailscaleConnectActivity::renderSignIn() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  renderer.drawCenteredText(UI_12_FONT_ID, y, tr(STR_TAILSCALE_SIGN_IN), true, EpdFontFamily::BOLD);
  y = drawLines(message(), y + renderer.getLineHeight(UI_12_FONT_ID) * 3 / 2);
  QrUtils::drawQrCode(renderer, Rect{(renderer.getScreenWidth() - QR_SIZE) / 2, y, QR_SIZE, QR_SIZE}, url);
  y = drawLines(url.c_str(), y + QR_SIZE + renderer.getLineHeight(UI_10_FONT_ID) / 2);
  drawLines(tr(STR_TAILSCALE_SKIP_HINT), y);
}

void TailscaleConnectActivity::renderMessage() {
  const int middle = renderer.getScreenHeight() / 2;
  const char* title = phase.load() == Phase::Waiting ? tr(STR_CONNECTING) : tr(STR_CONNECTION_FAILED);
  renderer.drawCenteredText(UI_12_FONT_ID, middle - renderer.getLineHeight(UI_12_FONT_ID) * 2, title, true,
                            EpdFontFamily::BOLD);
  drawLines(tr(STR_TAILSCALE_SKIP_HINT), drawLines(message(), middle) + renderer.getLineHeight(UI_10_FONT_ID) / 2);
}

}  // namespace tailscale
