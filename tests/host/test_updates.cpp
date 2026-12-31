// Which releases are offered as an update, and which file of a release is taken.
#include <Release.h>

#include "support.h"

namespace {

using updates::firmwareName;
using updates::isNewer;

void testVersions() {
  check(isNewer("0.5.1", "0.5.0"), "a higher patch");
  check(isNewer("0.10.0", "0.9.9"), "numbers are not compared as text");
  check(isNewer("1.0.0", "0.99.99"), "a higher major version");
  check(isNewer("v0.5.1", "0.5.0"), "a tag that starts with v");
  check(!isNewer("0.5.0", "0.5.0") && !isNewer("v0.5.0", "0.5.0"), "the same version");
  check(!isNewer("0.4.9", "0.5.0") && !isNewer("0.5.9", "1.0.0"), "an older version");
}

void testOtherTags() {
  for (const char* tag : {"", "v", "1", "1.0", "1.0.", "1..0", "1.0.0.0", "1.0.0-rc1", "1.0.0 ", " 1.0.0", "vv1.0.0",
                          "-1.0.0", "1.-1.0", "latest", "99999999999.0.0"}) {
    check(!isNewer(tag, "0.5.0"), tag);
  }
  check(!isNewer("1.0.0", "unknown"), "an unknown installed version");
}

void testNames() {
  check(firmwareName("0.5.0", "-x4pro") == "crosscale-0.5.0-x4pro.bin", "the file for this reader");
  check(firmwareName("v0.5.0", "-x4pro") == "crosscale-0.5.0-x4pro.bin", "a tag that starts with v");
  check(firmwareName("0.5.0", "-x3-x4") == "crosscale-0.5.0-x3-x4.bin", "the file for other models");
}

}  // namespace

int main() {
  testVersions();
  testOtherTags();
  testNames();
  return finishTests("updates");
}
