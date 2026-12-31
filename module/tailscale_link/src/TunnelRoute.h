#pragma once

namespace tailscale {

// True while packets to the tailnet's addresses go through the tunnel. When its
// last session with a peer ends, lwIP sends them over the Wi-Fi instead, whatever
// the connection's state says. Safe from any task but lwIP's own.
bool tunnelIsUp();

}  // namespace tailscale
