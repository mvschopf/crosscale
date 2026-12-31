#pragma once
// Host stand-in: tasks are detached threads and time runs 100 times faster.
#include <cstdint>
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef uint32_t TickType_t;
#define pdPASS 1
#define pdMS_TO_TICKS(ms) ((ms) / 100)
