#pragma once

#include <string>

namespace tailscale {

// Asked before each request to a sync server or a book catalog. With Tailscale on, a
// server of the tailnet is contacted only through the tunnel: over the ordinary
// network the request would reach nobody, or a stranger. Servers outside the
// tailnet, and everything while Tailscale is off, are not affected.
//
// Without the tunnel nobody can say where a name leads. A name counts as outside
// the tailnet only if it was seen there while the tunnel was up.
//
// May look the name up, so call it where the request itself could wait.
bool mayContact(const std::string& url);

// For a transfer that connects again by itself after a failure: the tunnel that
// led to this server has ended. A server that is not known to be in the tailnet
// never counts, so callers need not know what the transfer is for. Quick.
bool tunnelLost(const std::string& url);

}  // namespace tailscale
