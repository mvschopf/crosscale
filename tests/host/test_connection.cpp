// The controller with real threads, a fake MicroLink and fake settings.
#include <TailscaleConnection.h>
#include <TailscaleSettings.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <string>

#include "support.h"

using namespace tailscale;

bool taskCreationFails = false;

namespace {

std::atomic<KeyFile> keyFile{KeyFile::Present};
std::atomic<Registration> known{Registration::None};
std::atomic<bool> savingFails{false};

bool waitFor(const TailscaleConnection& c, const ConnectionState state) {
  constexpr int ATTEMPTS = 2000;
  for (int i = 0; i < ATTEMPTS; ++i) {
    if (c.status().state == state) return true;
    vTaskDelay(1);
  }
  return false;
}

// A released connection accepts connect() a moment after it reports its state.
bool reconnect(TailscaleConnection& c) {
  constexpr int ATTEMPTS = 2000;
  for (int i = 0; i < ATTEMPTS; ++i) {
    if (c.connect()) return true;
    vTaskDelay(1);
  }
  return false;
}

void reset(const KeyFile file, const bool isRegistered) {
  fake.reset();
  keyFile = file;
  known = isRegistered ? Registration::Registered : Registration::None;
  savingFails = false;
}

void testKeyIsUsedOnce(TailscaleConnection& c) {
  reset(KeyFile::Present, false);
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects with a key");
  check(c.status().address != 0, "has an address");
  check(!c.connect(), "second connect is refused");
  vTaskDelay(10);
  check(known == Registration::Registered && keyFile == KeyFile::Missing, "registered, and the key file is erased");
  check(*fake.lastKey == '\0', "and the key is gone from memory");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off) && fake.liveHandles == 0, "disconnect releases MicroLink");
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects again without a key");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off), "off");
}

void testKeyIsKeptWhenRegistrationIsNotSaved(TailscaleConnection& c) {
  reset(KeyFile::Present, false);
  savingFails = true;
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off) && keyFile == KeyFile::Present, "key file kept");
}

void testCycles(TailscaleConnection& c) {
  constexpr int CYCLES = 200;
  reset(KeyFile::Missing, true);
  for (int i = 0; i < CYCLES; ++i) {
    fake.busyStops = i % 2;
    check(reconnect(c), "cycle: connect");
    if (i % 2 == 0) check(waitFor(c, ConnectionState::Connected), "cycle: connected");
    c.disconnect();
    check(waitFor(c, ConnectionState::Off) && fake.liveHandles == 0, "cycle: released");
  }
}

void expectFailure(TailscaleConnection& c, const ConnectionError error, const char* what) {
  check(reconnect(c) && waitFor(c, ConnectionState::Failed) && c.status().error == error, what);
  check(fake.liveHandles == 0, "nothing left after a failure");
}

void testFailures(TailscaleConnection& c) {
  reset(KeyFile::Missing, false);
  expectFailure(c, ConnectionError::KeyMissing, "no key and not registered");
  reset(KeyFile::Invalid, true);
  expectFailure(c, ConnectionError::KeyInvalid, "invalid key file");
  reset(KeyFile::Present, false);
  fake.initFails = true;
  expectFailure(c, ConnectionError::StartFailed, "MicroLink does not start");
  reset(KeyFile::Present, true);
  fake.state = ML_STATE_AUTH_FAILED;
  expectFailure(c, ConnectionError::KeyRejected, "key rejected");
  check(known == Registration::None && keyFile == KeyFile::Present, "a rejected device needs a key again");
  reset(KeyFile::Missing, true);
  vTaskDelay(10);
  taskCreationFails = true;
  check(!c.connect() && c.status().error == ConnectionError::StartFailed, "no memory for the task");
  taskCreationFails = false;
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "recovers");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off), "off");
}

// Until 0.6.0 an expired registration looked like a missing key, and a new key was not accepted.
void testExpiredRegistration(TailscaleConnection& c) {
  reset(KeyFile::Missing, true);
  fake.state = ML_STATE_NEEDS_LOGIN;
  expectFailure(c, ConnectionError::RegistrationExpired, "registration expired");
  check(known == Registration::Expired, "remembers that it expired");
  expectFailure(c, ConnectionError::RegistrationExpired, "says so again without a new key");
  check(fake.nodeKeysForgotten == 0, "and keeps the device key, which the owner may renew");

  fake.state = ML_STATE_CONNECTED;
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects without a key once it was renewed");
  vTaskDelay(10);
  check(known == Registration::Registered && fake.nodeKeysForgotten == 0, "registered again, same device key");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off), "off");

  known = Registration::Expired;
  keyFile = KeyFile::Present;
  fake.state = ML_STATE_REGISTERING;
  check(reconnect(c), "starts with a new key");
  c.cancel();
  check(waitFor(c, ConnectionState::Failed) && fake.nodeKeysForgotten == 1, "a new device key for the new key");
  fake.state = ML_STATE_CONNECTED;
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects after an interruption");
  vTaskDelay(10);
  check(fake.nodeKeysForgotten == 1, "with the same device key, because the auth key may be used up");
  check(known == Registration::Registered && keyFile == KeyFile::Missing, "registered, and the key file is erased");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off), "off");
}

constexpr auto ALLOWED = TailscaleConnection::SignIn::Allowed;
constexpr char LOGIN_URL[] = "https://login.example/a/1234";

bool signIn(TailscaleConnection& c) {
  constexpr int ATTEMPTS = 2000;
  for (int i = 0; i < ATTEMPTS; ++i) {
    if (c.connect(ALLOWED)) return true;
    vTaskDelay(1);
  }
  return false;
}

void testSignIn(TailscaleConnection& c) {
  reset(KeyFile::Missing, false);
  fake.state = ML_STATE_NEEDS_LOGIN;
  fake.loginUrl = LOGIN_URL;
  check(signIn(c) && waitFor(c, ConnectionState::WaitingForSignIn), "waits for the owner");
  check(c.signInUrl() == LOGIN_URL && *fake.lastKey == '\0', "with the address, and without a key");
  // MicroLink keeps its state for a moment after the owner has signed in.
  fake.loginUrl = "";
  check(waitFor(c, ConnectionState::Connecting) && fake.nodeKeysForgotten == 0, "goes on without another device key");
  fake.state = ML_STATE_CONNECTED;
  check(waitFor(c, ConnectionState::Connected), "connects");
  vTaskDelay(10);
  check(known == Registration::Registered, "registered");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off) && c.signInUrl().empty(), "off, and the address is gone");
}

void testSignInEndsWithoutTheOwner(TailscaleConnection& c) {
  reset(KeyFile::Missing, false);
  fake.state = ML_STATE_NEEDS_LOGIN;
  fake.loginUrl = LOGIN_URL;
  check(signIn(c) && waitFor(c, ConnectionState::WaitingForSignIn), "waits");
  c.cancel();
  check(waitFor(c, ConnectionState::Failed) && c.status().error == ConnectionError::Cancelled, "the user left");
  check(signIn(c) && waitFor(c, ConnectionState::WaitingForSignIn), "waits again");
  fake.state = ML_STATE_AUTH_FAILED;
  check(waitFor(c, ConnectionState::Failed) && c.status().error == ConnectionError::SignInFailed, "the server refused");
  check(c.signInUrl().empty() && fake.liveHandles == 0, "nothing left");
}

void testSignInAfterExpiry(TailscaleConnection& c) {
  reset(KeyFile::Missing, true);
  fake.state = ML_STATE_NEEDS_LOGIN;
  fake.loginUrlForNewKey = LOGIN_URL;
  check(signIn(c), "starts with the registration it has");
  check(waitFor(c, ConnectionState::WaitingForSignIn), "asks to sign in when it has expired");
  check(fake.nodeKeysForgotten == 1 && known == Registration::None, "with a new device key");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off) && fake.liveHandles == 0, "off");

  reset(KeyFile::Missing, true);
  fake.state = ML_STATE_NEEDS_LOGIN;
  check(signIn(c) && waitFor(c, ConnectionState::Failed) && fake.nodeKeysForgotten == 1, "does not renew for ever");

  reset(KeyFile::Missing, true);
  fake.state = ML_STATE_NEEDS_LOGIN;
  fake.loginUrl = LOGIN_URL;
  expectFailure(c, ConnectionError::RegistrationExpired, "without a screen there is nobody to sign in");
  check(c.signInUrl().empty(), "and no address");
}

// Version 0.2.1 went on connecting after the user left the connect screen.
void testCancel(TailscaleConnection& c) {
  reset(KeyFile::Missing, true);
  fake.state = ML_STATE_REGISTERING;
  check(reconnect(c), "starts");
  c.cancel();
  check(waitFor(c, ConnectionState::Failed) && fake.liveHandles == 0, "cancelled while authenticating");
  check(c.status().error == ConnectionError::Cancelled, "remembers that the user cancelled");
  fake.reset();
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects when asked again");
  c.disconnect();
  check(waitFor(c, ConnectionState::Off), "off");
}

// Version 0.2.1 waited for ever. Runs last: the instance is unusable afterwards.
void testMicrolinkNeverStops(TailscaleConnection& c) {
  reset(KeyFile::Present, true);
  check(reconnect(c) && waitFor(c, ConnectionState::Connected), "connects");
  fake.busyStops = 1000000;
  c.disconnect();
  check(waitFor(c, ConnectionState::Failed), "gives up instead of waiting for ever");
  check(c.status().error == ConnectionError::StopFailed && *fake.lastKey == '\0', "says so, without the key in memory");
  vTaskDelay(10);
  fake.busyStops = 0;
  check(!c.connect() && c.status().error == ConnectionError::StopFailed, "no second MicroLink beside a stuck one");
}

}  // namespace

namespace tailscale {
Registration registration() { return known; }
uint16_t relayRegion() { return 11; }
bool setRegistration(const Registration value) {
  if (savingFails) return false;
  known = value;
  return true;
}
KeyFile readKeyFile(std::string& key) {
  key = keyFile == KeyFile::Present ? "tskey-auth-example" : "";
  return keyFile;
}
bool eraseKeyFile() {
  keyFile = KeyFile::Missing;
  return true;
}
void wipe(std::string& secret) { secret.clear(); }
}  // namespace tailscale

int main() {
  TailscaleConnection& c = connection();
  testKeyIsUsedOnce(c);
  testKeyIsKeptWhenRegistrationIsNotSaved(c);
  testCycles(c);
  testFailures(c);
  testExpiredRegistration(c);
  testSignIn(c);
  testSignInEndsWithoutTheOwner(c);
  testSignInAfterExpiry(c);
  testCancel(c);
  testMicrolinkNeverStops(c);
  vTaskDelay(50);  // Let the last worker thread end
  return finishTests("connection");
}
