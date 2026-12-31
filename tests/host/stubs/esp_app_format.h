#pragma once
// The parts of the image format that the boot guard uses, at their real offsets.
#include <cstdint>

#define ESP_IMAGE_HEADER_MAGIC 0xE9
#define ESP_IMAGE_MAX_SEGMENTS 16

struct esp_image_header_t {
  uint8_t magic;
  uint8_t segment_count;
  uint8_t other[10];
  uint16_t chip_id;
  uint8_t more[9];
  uint8_t hash_appended;
};
static_assert(sizeof(esp_image_header_t) == 24);

struct esp_image_segment_header_t {
  uint32_t load_addr;
  uint32_t data_len;
};
