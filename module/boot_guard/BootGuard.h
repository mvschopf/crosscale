#pragma once

namespace bootguard {

// Returns the reader to the firmware in the other application area when this one
// crashes, or gets stuck, three times in a row while starting. The bootloader and
// the partition table are not involved: this uses the same switch as an update.
//
// It starts by itself before setup(). Call this at the beginning of every loop().
void loopRunning();

}  // namespace bootguard
