#pragma once

#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

// The prebuilt core lets mbedTLS use only internal memory, but a connection needs
// two 16 KB buffers, which hardly fit there or not at all. External memory is
// ESP-IDF's CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC, chosen here at run time. Blocks from
// the earlier allocator can still be freed: both use the same heap.
namespace tailscale {

inline void* allocateTlsMemory(const size_t count, const size_t size) {
  return heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

inline bool useExternalMemoryForTls() {
  return mbedtls_platform_set_calloc_free(allocateTlsMemory, heap_caps_free) == 0;
}

}  // namespace tailscale
