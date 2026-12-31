#pragma once
// Host stand-in for ESP-IDF's esp_err.h: only what microlink.h needs.
#include <stdint.h>
#include <stdio.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_TIMEOUT 0x107
