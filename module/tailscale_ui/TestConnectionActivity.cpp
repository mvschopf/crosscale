#include "TestConnectionActivity.h"

#include <Arduino.h>
#include <I18n.h>
#include <KOReaderCredentialStore.h>
#include <Logging.h>
#include <Memory.h>
#include <TailscaleConnection.h>
#include <WiFi.h>

#include <string>
#include <utility>

#include "OpdsServerStore.h"
#include "TailscaleScreens.h"
#include "activities/network/WifiSelectionActivity.h"

namespace tailscale {

namespace {

constexpr unsigned long TUNNEL_TIMEOUT_MS = 30000;  // As on the connect screen

ServerAddress serverToTest() {
  if (KOREADER_STORE.hasCredentials()) return parseServerAddress(KOREADER_STORE.getBaseUrl());
  if (OPDS_STORE.hasServers()) return parseServerAddress(OPDS_STORE.getServers().front().url);
  return {};
}

}  // namespace

TestConnectionActivity::TestConnectionActivity(GfxRenderer& renderer, MappedInputManager& input)
    : TailscaleListActivity("TailscaleTest", renderer, input) {
  for (int i = 0; i < STEP_COUNT; ++i) rows[i].actionValue = static_cast<int16_t>(i);
}

const char* TestConnectionActivity::headerTitle() const { return tr(STR_TAILSCALE_TEST); }

void TestConnectionActivity::onEnter() {
  UiListActivity::onEnter();
  {
    RenderLock lock(*this);
    server = serverToTest();
    serverText = server.host.empty() ? "" : server.host + ":" + std::to_string(server.port);
    running = true;
  }
  if (WiFi.status() == WL_CONNECTED) {
    startTunnel();
  } else {
    joinWifi();
  }
}

void TestConnectionActivity::enterStep(const Step next) {
  RenderLock lock(*this);
  step = next;
  requestUpdate();
}

void TestConnectionActivity::stop(const char* reason) {
  LOG_INF("TS", "Test connection: step %d, %s", static_cast<int>(step), reason == nullptr ? "reached" : "failed");
  RenderLock lock(*this);
  running = false;
  problem = reason;
  requestUpdate();
}

void TestConnectionActivity::joinWifi() {
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    LOG_ERR("TS", "OOM: Wi-Fi selection, %u bytes", static_cast<unsigned>(sizeof(WifiSelectionActivity)));
    stop(tr(STR_WIFI_CONN_FAILED));
    return;
  }
  // The Wi-Fi screen opens the Tailscale connect screen by itself.
  startActivityForResult(std::move(wifi), [this](const ActivityResult&) {
    if (WiFi.status() != WL_CONNECTED) {
      stop(tr(STR_WIFI_CONN_FAILED));
      return;
    }
    tunnelStartedAt = millis();
    enterStep(STEP_TAILSCALE);
  });
}

void TestConnectionActivity::startTunnel() {
  tunnelStartedAt = millis();
  // Also after an earlier failure. The result is visible in status().
  connection().connect();
  enterStep(STEP_TAILSCALE);
}

void TestConnectionActivity::followTunnel() {
  const ConnectionStatus status = connection().status();
  if (status.state == ConnectionState::Connected) {
    startServerCheck();
  } else if (status.state == ConnectionState::Failed) {
    // The user left the connect screen, which only waits longer than usual without a reason to show.
    stop(status.error == ConnectionError::Cancelled ? tr(STR_TAILSCALE_TIMEOUT) : errorText());
  } else if (millis() - tunnelStartedAt > TUNNEL_TIMEOUT_MS) {
    stop(tr(STR_TAILSCALE_TIMEOUT));
  } else if (status.state == ConnectionState::Off) {
    connection().connect();  // Refused while an earlier connection is still being released
  }
}

void TestConnectionActivity::startServerCheck() {
  enterStep(STEP_ADDRESS);
  if (server.host.empty()) {
    stop(tr(STR_TAILSCALE_TEST_NO_SERVER));
    return;
  }
  check = ServerCheck::start(server);
  if (!check) stop(tr(STR_TAILSCALE_START_FAILED));
}

void TestConnectionActivity::followServerCheck() {
  if (step == STEP_ADDRESS && check->address() != 0) enterStep(STEP_SERVER);
  switch (check->result()) {
    case ServerCheckResult::Running:
      return;
    case ServerCheckResult::NameUnknown:
      stop(tr(STR_TAILSCALE_TEST_NO_NAME));
      return;
    case ServerCheckResult::NoAnswer:
      stop(tr(STR_TAILSCALE_TEST_NO_ANSWER));
      return;
    case ServerCheckResult::Refused:
      stop(tr(STR_TAILSCALE_TEST_REFUSED));
      return;
    case ServerCheckResult::Reached:
      stop(nullptr);
      return;
  }
}

void TestConnectionActivity::loop() {
  if (running && step == STEP_TAILSCALE) followTunnel();
  if (running && check) followServerCheck();
  UiListActivity::loop();
}

const char* TestConnectionActivity::stepValue(const int index) const {
  if (index < step) return tr(STR_OK_BUTTON);
  if (index > step) return "-";
  if (running) return tr(STR_TAILSCALE_TEST_RUNNING);
  return problem == nullptr ? tr(STR_OK_BUTTON) : tr(STR_TAILSCALE_TEST_FAILED);
}

void TestConnectionActivity::buildScreen(UiScreen& screen) {
  rows[STEP_WIFI].label = "Wi-Fi";
  rows[STEP_TAILSCALE].label = tr(STR_TAILSCALE);
  rows[STEP_ADDRESS].label = tr(STR_TAILSCALE_TEST_NAME);
  rows[STEP_SERVER].label = tr(STR_TAILSCALE_TEST_SERVER);
  for (int i = 0; i < STEP_COUNT; ++i) {
    rows[i].value = stepValue(i);
    rows[i].subtitle = i == step ? problem : nullptr;
  }
  if (rows[STEP_ADDRESS].subtitle == nullptr && !serverText.empty()) rows[STEP_ADDRESS].subtitle = serverText.c_str();
  showList(screen, rows);
}

}  // namespace tailscale
