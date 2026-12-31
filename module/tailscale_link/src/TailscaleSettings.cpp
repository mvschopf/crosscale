#include "TailscaleSettings.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Preferences.h>
#include <mbedtls/platform_util.h>

#include <algorithm>
#include <cstring>

#include "AuthKey.h"
#include "RelayRegion.h"

namespace tailscale {

namespace {

constexpr char NAMESPACE[] = "tailscale";
constexpr char ENABLED[] = "enabled";
constexpr char REGISTERED[] = "registered";
constexpr char EXPIRED[] = "expired";
constexpr char REGION[] = "region";
constexpr char SERVER[] = "server";
constexpr char SERVER_IN_TAILNET[] = "server_inside";
// Room for the key plus a byte order mark, spaces and line ends.
constexpr size_t MAX_KEY_FILE_SIZE = 512;

bool readFlag(const char* name) {
  Preferences store;
  // Read-write, because opening a missing namespace read-only logs an error.
  if (!store.begin(NAMESPACE, false)) return false;
  const bool value = store.getBool(name, false);
  store.end();
  return value;
}

bool writeFlag(const char* name, const bool value) {
  Preferences store;
  if (!store.begin(NAMESPACE, false)) {
    LOG_ERR("TS", "Internal storage unavailable");
    return false;
  }
  const bool saved = store.getBool(name, false) == value || store.putBool(name, value) == sizeof(uint8_t);
  store.end();
  if (!saved) LOG_ERR("TS", "Could not save setting %s", name);
  return saved;
}

// Replaces the contents in place, with spaces and without changing the size.
bool overwriteKeyFile() {
  HalFile file = Storage.open(KEY_FILE_PATH, O_RDWR);
  if (!file) return false;
  char blanks[64];
  memset(blanks, ' ', sizeof(blanks));
  size_t left = file.size();
  while (left > 0) {
    const size_t count = std::min(left, sizeof(blanks));
    if (file.write(blanks, count) != count) return false;
    left -= count;
  }
  file.flush();
  return file.close();
}

}  // namespace

bool isEnabled() { return readFlag(ENABLED); }
bool setEnabled(const bool enabled) { return writeFlag(ENABLED, enabled); }

Registration registration() {
  if (readFlag(EXPIRED)) return Registration::Expired;
  return readFlag(REGISTERED) ? Registration::Registered : Registration::None;
}

bool setRegistration(const Registration state) {
  return writeFlag(REGISTERED, state == Registration::Registered) && writeFlag(EXPIRED, state == Registration::Expired);
}

ServerPlace rememberedPlace(const std::string& host) {
  Preferences store;
  if (!store.begin(NAMESPACE, false)) return ServerPlace::Unknown;
  const bool same = store.isKey(SERVER) && host == store.getString(SERVER, "").c_str();
  const bool inside = store.getBool(SERVER_IN_TAILNET, true);
  store.end();
  if (!same) return ServerPlace::Unknown;
  return inside ? ServerPlace::Tailnet : ServerPlace::Outside;
}

bool rememberPlace(const std::string& host, const ServerPlace place) {
  // First, so that a failure in between cannot leave a tailnet server as an outside one.
  if (!writeFlag(SERVER_IN_TAILNET, true)) return false;
  Preferences store;
  if (!store.begin(NAMESPACE, false)) return false;
  const bool saved = store.putString(SERVER, host.c_str()) == host.size();
  store.end();
  if (!saved) LOG_ERR("TS", "Could not save setting %s", SERVER);
  return saved && (place == ServerPlace::Tailnet || writeFlag(SERVER_IN_TAILNET, false));
}

uint16_t relayRegion() {
  Preferences store;
  if (!store.begin(NAMESPACE, false)) return DEFAULT_RELAY_REGION;
  const uint16_t saved = store.getUShort(REGION, DEFAULT_RELAY_REGION);
  store.end();
  return RELAY_REGIONS[relayRegionIndex(saved)].id;
}

bool setRelayRegion(const uint16_t region) {
  Preferences store;
  if (!store.begin(NAMESPACE, false)) {
    LOG_ERR("TS", "Internal storage unavailable");
    return false;
  }
  const bool saved = store.putUShort(REGION, region) == sizeof(region);
  store.end();
  if (!saved) LOG_ERR("TS", "Could not save setting %s", REGION);
  return saved;
}

KeyFile readKeyFile(std::string& key) {
  key.clear();
  if (!Storage.exists(KEY_FILE_PATH)) return KeyFile::Missing;
  std::string text;
  if (!Storage.readFileToString("TS", KEY_FILE_PATH, MAX_KEY_FILE_SIZE, text)) return KeyFile::Invalid;
  key.assign(parseAuthKey(text));
  const bool blank = isBlank(text);
  wipe(text);
  if (blank) return KeyFile::Missing;
  return key.empty() ? KeyFile::Invalid : KeyFile::Present;
}

bool eraseKeyFile() {
  if (!Storage.exists(KEY_FILE_PATH)) return true;
  if (!overwriteKeyFile()) LOG_ERR("TS", "Could not overwrite %s", KEY_FILE_PATH);
  if (Storage.remove(KEY_FILE_PATH)) return true;
  LOG_ERR("TS", "Could not erase %s", KEY_FILE_PATH);
  return false;
}

void wipe(std::string& secret) {
  mbedtls_platform_zeroize(secret.data(), secret.size());
  secret.clear();
}

}  // namespace tailscale
