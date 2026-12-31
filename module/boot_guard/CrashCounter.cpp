#include "CrashCounter.h"

namespace bootguard {

namespace {

constexpr uint32_t MAX_CRASHES = 3;
constexpr uint32_t CHECK_PATTERN = 0x43574B31;

}  // namespace

bool CrashCounter::started(const LastReset reset) {
  const bool valid = check == (crashes ^ CHECK_PATTERN) && crashes < MAX_CRASHES;
  uint32_t count = valid ? crashes : 0;
  if (reset == LastReset::Other) count = 0;
  if (reset == LastReset::Crash) ++count;
  const bool giveUp = count >= MAX_CRASHES;
  store(giveUp ? 0 : count);
  return giveUp;
}

void CrashCounter::store(const uint32_t value) {
  crashes = value;
  check = value ^ CHECK_PATTERN;
}

}  // namespace bootguard
