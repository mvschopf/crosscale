#pragma once

#include <esp_partition.h>

namespace bootguard {

// True if the partition holds a complete firmware for this chip: its structure,
// checksum and SHA-256 are right. Reads the whole image, which takes seconds.
//
// ESP-IDF's own esp_image_verify() is not used: CrossPoint's OtaBootSwitch.h
// reports that it refuses good images on some readers.
bool holdsIntactApp(const esp_partition_t& partition);

}  // namespace bootguard
