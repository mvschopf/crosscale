#pragma once
#include <chrono>
#include <thread>

#include "FreeRTOS.h"
typedef void* TaskHandle_t;
typedef void (*TaskFunction_t)(void*);
extern bool taskCreationFails;
inline BaseType_t xTaskCreate(TaskFunction_t entry, const char*, uint32_t, void* argument, UBaseType_t, TaskHandle_t*) {
  if (taskCreationFails) return 0;
  std::thread(entry, argument).detach();
  return pdPASS;
}
inline void vTaskDelay(TickType_t ticks) { std::this_thread::sleep_for(std::chrono::milliseconds(ticks)); }
inline TickType_t xTaskGetTickCount() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<TickType_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}
inline void vTaskDelete(TaskHandle_t) {}
inline UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }
