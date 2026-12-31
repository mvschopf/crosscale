#pragma once

#include <cstdint>
#include <string>

namespace tailscale {

// The owner puts a one-time auth key in this file on the SD card. It is erased
// after the first successful connection, when the device has its own keys.
inline constexpr char KEY_FILE_PATH[] = "/tailscale-key.txt";

enum class KeyFile : uint8_t { Missing, Invalid, Present };

// Settings kept in the reader's internal storage. Defaults to off. Safe to call
// from any task: each call opens and closes the storage itself.
bool isEnabled();
bool setEnabled(bool enabled);

enum class Registration : uint8_t {
  None,        // A key is needed
  Registered,  // This device has joined a tailnet and needs no key
  Expired,     // It had, but needs a new key, unless its owner renews it in the admin console
};
Registration registration();
bool setRegistration(Registration state);

// The relay region MicroLink uses, a Tailscale region number. MicroLink connects
// only to this one, so it must be the "Nearest DERP" of the devices to be reached.
uint16_t relayRegion();
bool setRelayRegion(uint16_t region);

// Where the sync server was found the last time it could be asked about safely.
enum class ServerPlace : uint8_t { Unknown, Tailnet, Outside };
ServerPlace rememberedPlace(const std::string& host);
// Keeps one server, the last one.
bool rememberPlace(const std::string& host, ServerPlace place);

// Reads the key file. `key` is filled only for KeyFile::Present. A blank file is
// Missing: eraseKeyFile() leaves one if the power fails halfway.
KeyFile readKeyFile(std::string& key);
// Overwrites the key before removing the file, because removing it only frees its
// place on the card. The card itself may still keep an old copy out of reach.
bool eraseKeyFile();

// Overwrites the characters before releasing them.
void wipe(std::string& secret);

}  // namespace tailscale
