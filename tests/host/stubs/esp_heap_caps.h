#pragma once
#include <cstdint>
#include <cstdlib>

#include "sdkconfig.h"
constexpr uint32_t MALLOC_CAP_8BIT = 1 << 2;
constexpr uint32_t MALLOC_CAP_SPIRAM = 1 << 10;
inline uint32_t lastHeapCaps = 0;  // What the last allocation asked for
inline void* heap_caps_calloc(size_t count, size_t size, uint32_t caps) {
  lastHeapCaps = caps;
  return calloc(count, size);
}
inline size_t mallocInternalLimit = CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL;
inline void heap_caps_malloc_extmem_enable(size_t limit) { mallocInternalLimit = limit; }
inline void heap_caps_free(void* block) { free(block); }
