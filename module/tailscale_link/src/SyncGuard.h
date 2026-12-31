#pragma once

#include <string>

namespace tailscale {

// Asked before each request that carries the sync password. With Tailscale on, a
// server of the tailnet is contacted only through the tunnel: over the ordinary
// network the request would reach nobody, or a stranger. Servers outside the
// tailnet, and everything while Tailscale is off, are not affected.
//
// Without the tunnel nobody can say where a name leads. A name counts as outside
// the tailnet only if it was seen there while the tunnel was up.
//
// May look the name up, so call it where the request itself could wait.
bool mayContact(const std::string& url);

}  // namespace tailscale
