#include "TailscaleConnection.h"

#include <Logging.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <string>
#include <utility>

#include "MicrolinkAdapter.h"
#include "TailscaleSettings.h"

namespace tailscale {

namespace {

constexpr char DEVICE_NAME[] = "xteink-x4-pro";
constexpr uint32_t WORKER_STACK_BYTES = 6144;
constexpr UBaseType_t WORKER_PRIORITY = 1;  // Same as the main loop
constexpr TickType_t POLL_INTERVAL = pdMS_TO_TICKS(200);
constexpr int STOP_ATTEMPTS = 2;  // Each one waits up to CONFIG_ML_STOP_TIMEOUT_MS

}  // namespace

TailscaleConnection& connection() {
  static TailscaleConnection instance;
  return instance;
}

bool TailscaleConnection::connect(const SignIn signIn) {
  if (workerRunning.load()) return false;
  if (!machine.begin()) return false;
  stopRequest.store(StopRequest::None);
  signInMode = signIn;
  workerRunning.store(true);
  publish();
  if (xTaskCreate(&TailscaleConnection::taskEntry, "tailscale", WORKER_STACK_BYTES, this, WORKER_PRIORITY, nullptr) ==
      pdPASS) {
    return true;
  }
  LOG_ERR("TS", "OOM: worker task, %u bytes", static_cast<unsigned>(WORKER_STACK_BYTES));
  machine.fail(ConnectionError::StartFailed);
  machine.stopped();
  workerRunning.store(false);
  publish();
  return false;
}

void TailscaleConnection::disconnect() { stopRequest.store(StopRequest::Disconnect); }
void TailscaleConnection::cancel() { stopRequest.store(StopRequest::Cancel); }

std::string TailscaleConnection::signInUrl() {
  const std::lock_guard<std::mutex> lock(urlMutex);
  return url;
}

void TailscaleConnection::setSignInUrl(std::string value) {
  const std::lock_guard<std::mutex> lock(urlMutex);
  url = std::move(value);
}

void TailscaleConnection::taskEntry(void* self) {
  static_cast<TailscaleConnection*>(self)->run();
  vTaskDelete(nullptr);
}

void TailscaleConnection::run() {
  {
    MicrolinkAdapter adapter;
    if (startLink(adapter)) followLink(adapter);
    setSignInUrl({});
    publish();
    if (stopLink(adapter)) {
      machine.stopped();
    } else {
      machine.stopFailed();
    }
  }
  LOG_INF("TS", "Stopped, error=%d, free stack=%u", static_cast<int>(machine.status().error),
          static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  // connect() may run as soon as workerRunning is false, so this comes last.
  publish();
  workerRunning.store(false);
}

bool TailscaleConnection::stopLink(MicrolinkAdapter& adapter) {
  for (int attempt = 1; attempt <= STOP_ATTEMPTS; ++attempt) {
    if (adapter.stop()) return true;
    LOG_ERR("TS", "MicroLink is still running, attempt %d", attempt);
  }
  adapter.abandon();
  return false;
}

bool TailscaleConnection::startLink(MicrolinkAdapter& adapter) {
  std::string key;
  const KeyFile file = readKeyFile(key);
  if (file == KeyFile::Invalid) {
    machine.fail(ConnectionError::KeyInvalid);
    return false;
  }
  const Registration known = registration();
  if (file == KeyFile::Missing && known == Registration::None && signInMode == SignIn::Refused) {
    machine.fail(ConnectionError::KeyMissing);
    return false;
  }
  // Without a key, try all the same: the owner may have renewed it in the admin console.
  if (file == KeyFile::Present && known == Registration::Expired &&
      !(MicrolinkAdapter::renewDeviceKey() && setRegistration(Registration::None))) {
    wipe(key);
    machine.fail(ConnectionError::StartFailed);
    return false;
  }
  const bool started = adapter.start(key.c_str(), DEVICE_NAME, relayRegion());
  wipe(key);
  if (!started) machine.fail(ConnectionError::StartFailed);
  return started;
}

// From now on the device's own keys are enough. If the flag cannot be saved, keep
// the file so that the next connection still works.
void TailscaleConnection::keyUsed(MicrolinkAdapter& adapter) {
  if (setRegistration(Registration::Registered)) eraseKeyFile();
  adapter.forgetKey();
}

// The registration ended. Signing in needs a new device key; the device stays the same.
bool TailscaleConnection::signInAgain(MicrolinkAdapter& adapter) {
  return adapter.stop() && MicrolinkAdapter::renewDeviceKey() && setRegistration(Registration::None) &&
         adapter.start("", DEVICE_NAME, relayRegion());
}

LinkState TailscaleConnection::linkState(MicrolinkAdapter& adapter) {
  const LinkState link = adapter.state();
  if (signInMode == SignIn::Refused) return link == LinkState::LoginOffered ? LinkState::LoginRequired : link;
  if (link == LinkState::LoginOffered) setSignInUrl(adapter.loginUrl());
  // Once only: signInAgain() leaves no registration.
  if (link != LinkState::LoginRequired || registration() == Registration::None) return link;
  LOG_INF("TS", "Registration expired, asking for a sign-in");
  if (signInAgain(adapter)) return LinkState::Connecting;
  machine.fail(ConnectionError::StartFailed);
  return LinkState::Failed;
}

void TailscaleConnection::followLink(MicrolinkAdapter& adapter) {
  bool keyHandled = false;
  while (true) {
    const StopRequest request = stopRequest.load();
    if (request == StopRequest::Disconnect) machine.requestStop();
    if (request == StopRequest::Cancel) machine.fail(ConnectionError::Cancelled);
    machine.linkChanged(linkState(adapter), adapter.address());
    const ConnectionStatus now = machine.status();
    if (!(now == published.load())) LOG_INF("TS", "State %d", static_cast<int>(now.state));

    if (now.state == ConnectionState::Connected && !keyHandled) {
      keyUsed(adapter);
      keyHandled = true;
    }
    if (now.error == ConnectionError::KeyRejected) setRegistration(Registration::None);
    if (now.error == ConnectionError::RegistrationExpired) setRegistration(Registration::Expired);
    publish();
    if (now.state == ConnectionState::Stopping) return;
    vTaskDelay(POLL_INTERVAL);
  }
}

}  // namespace tailscale
