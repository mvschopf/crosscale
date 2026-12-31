#pragma once

#include <cstdint>

namespace bootguard {

enum class LastReset : uint8_t {
  Crash,    // The firmware failed: exception, watchdog or abort()
  Restart,  // The firmware restarted itself on purpose, as CrossPoint often does
  Other     // Power, the Reset button, waking up, an empty battery
};

// Counts the starts that ended in a crash, one after the other. It lives in memory
// that survives a restart but holds anything after power on, hence the check value.
class CrashCounter {
 public:
  // Call once at every start. Returns true when the firmware should be given up.
  bool started(LastReset reset);
  // The firmware works: forget earlier crashes.
  void clear() { store(0); }

 private:
  void store(uint32_t value);

  uint32_t crashes;
  uint32_t check;
};

}  // namespace bootguard
