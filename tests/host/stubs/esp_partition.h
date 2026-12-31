#pragma once
// A partition in memory.
#include <esp_err.h>

#include <cstddef>
#include <cstdint>

struct esp_partition_t {
  const uint8_t* data;
  size_t size;
};

esp_err_t esp_partition_read(const esp_partition_t* partition, size_t offset, void* out, size_t size);
