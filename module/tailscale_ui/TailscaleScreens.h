#pragma once

#include <cstddef>

#include "activities/Activity.h"

// The functions CrossPoint calls. The patches use nothing else from this project.
namespace tailscale {

// Shown after a Wi-Fi connection when Tailscale is on: waits for the tunnel, and
// lets the user continue without it. `next` runs when the screen closes, whatever
// the outcome. Returns false, without calling `next`, when there is nothing to
// wait for: Tailscale is off, or this network session already tried.
bool openConnectScreen(Activity& owner, GfxRenderer& renderer, MappedInputManager& input, ActivityResultHandler next);

// Settings > Connectivity > Tailscale.
void openSettingsScreen(Activity& owner, GfxRenderer& renderer, MappedInputManager& input);

// Used on the way to sleep, where no screen can be shown. Blocks for a limited
// time. Does nothing when Tailscale is off.
void connectBeforeSleep();

// Asked before the reader serves its web page: ends a tunnel that is still there.
// Blocks for a limited time. Returns false if the tunnel did not end.
bool endTunnel();

// Text for a status, shared by the screens.
const char* statusText(bool enabled);
const char* errorText();
void formatAddress(char* buffer, size_t size);

}  // namespace tailscale
