// Part of the test build only (environment x4pro-tailscale-test).
//
// The emulator's network card needs less internal memory than the real radio.
// Tests passed there with little to spare while a reader ran out, so the test
// build gives up some memory at start and never returns it.
#include <esp_heap_caps.h>
#include <esp_rom_sys.h>

namespace {

// Between 5 and 28 KB explain what a reader with 0.2.3 did: a page of 50 books
// opened (28.8 KB left in the emulator), but no download started (CrossPoint asks
// for 40 KB and the emulator had 44.5 KB). See reports/0.3.0.md.
constexpr size_t RESERVED_BYTES = 24 * 1024;

__attribute__((constructor)) void reserveMemory() {
  const void* block = heap_caps_malloc(RESERVED_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  esp_rom_printf("[TEST] Reserved %u bytes of internal memory: %s\n", static_cast<unsigned>(RESERVED_BYTES),
                 block == nullptr ? "failed" : "ok");
}

}  // namespace
