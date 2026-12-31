#include "BootGuard.h"

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_rom_sys.h>
#include <esp_system.h>
#include <esp_timer.h>

#include "AppImage.h"
#include "CrashCounter.h"
#include "network/OtaBootSwitch.h"

// CrossPoint's log does not work before setup(), hence esp_rom_printf().
namespace bootguard {

namespace {

constexpr uint64_t MAX_SETUP_US = 60ULL * 1000 * 1000;  // CrossPoint needs about one second
constexpr unsigned long HEALTHY_MS = 10 * 1000;         // In loop(): the first screen has been drawn

RTC_NOINIT_ATTR CrashCounter crashCounter;
esp_timer_handle_t setupTimer = nullptr;

LastReset lastReset() {
  switch (esp_reset_reason()) {
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_CPU_LOCKUP:
      return LastReset::Crash;
    case ESP_RST_SW:
      return LastReset::Restart;
    default:
      return LastReset::Other;
  }
}

void setupStuck(void*) { esp_system_abort("setup() did not finish"); }

void limitSetupTime() {
  const esp_timer_create_args_t options = {.callback = setupStuck,
                                           .arg = nullptr,
                                           .dispatch_method = ESP_TIMER_TASK,
                                           .name = "bootguard",
                                           .skip_unhandled_events = false};
  if (esp_timer_create(&options, &setupTimer) != ESP_OK || esp_timer_start_once(setupTimer, MAX_SETUP_US) != ESP_OK) {
    esp_rom_printf("[GUARD] No time limit for setup()\n");
  }
}

void useOtherFirmware() {
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (!other || !holdsIntactApp(*other)) {
    esp_rom_printf("[GUARD] Too many crashes, but there is no other intact firmware\n");
    return;
  }
  esp_rom_printf("[GUARD] Too many crashes, returning to the firmware in %s\n", other->label);
  if (ota_boot::switchTo(other)) esp_restart();
}

}  // namespace

void loopRunning() {
  static bool healthy = false;
  static unsigned long firstLoop = 0;
  if (healthy) return;
  if (setupTimer) {
    esp_timer_stop(setupTimer);
    esp_timer_delete(setupTimer);
    setupTimer = nullptr;
    firstLoop = millis();
  }
  if (millis() - firstLoop < HEALTHY_MS) return;
  crashCounter.clear();
  healthy = true;
}

}  // namespace bootguard

// The Arduino core calls this hook at every start, before setup(). Returning false
// keeps its own behavior.
extern "C" bool verifyRollbackLater() {
  if (bootguard::crashCounter.started(bootguard::lastReset())) bootguard::useOtherFirmware();
  bootguard::limitSetupTime();
  return false;
}
