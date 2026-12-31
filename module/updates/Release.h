#pragma once

#include <string>

// What a CrosScale release on GitHub looks like. No hardware code.
namespace updates {

// "0.5.0" or "v0.5.0". True only if both are complete versions and `candidate` is
// the higher one, so a release with another kind of tag is never installed.
bool isNewer(const char* candidate, const char* current);

// The only file of a release that a reader accepts. A release can have one for each
// model: `deviceSuffix` is CrossPoint's own name for it, with the dash. The tag 0.5.0
// or v0.5.0 and "-x4pro" give crosscale-0.5.0-x4pro.bin.
std::string firmwareName(const char* tag, const char* deviceSuffix);

}  // namespace updates
