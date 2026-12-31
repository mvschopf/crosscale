#include "AppImage.h"

#include <esp_app_format.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mbedtls/sha256.h>
#include <sdkconfig.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>

namespace bootguard {

namespace {

constexpr size_t CHUNK_SIZE = 4096;
constexpr size_t CHUNKS_PER_PAUSE = 32;  // Lets the idle task feed its watchdog
constexpr size_t CHECKSUM_ALIGNMENT = 16;
constexpr size_t HASH_SIZE = 32;
constexpr uint8_t CHECKSUM_SEED = 0xEF;

// Reads an image from start to end and keeps its checksum and hash.
class ImageReader {
 public:
  explicit ImageReader(const esp_partition_t& source)
      : partition(source), chunk(new (std::nothrow) uint8_t[CHUNK_SIZE]) {
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
  }
  ~ImageReader() { mbedtls_sha256_free(&sha); }
  ImageReader(const ImageReader&) = delete;
  ImageReader& operator=(const ImageReader&) = delete;

  bool read(void* out, const size_t size) {
    if (size > partition.size - position) return false;
    if (esp_partition_read(&partition, position, out, size) != ESP_OK) return false;
    mbedtls_sha256_update(&sha, static_cast<const uint8_t*>(out), size);
    position += size;
    return true;
  }

  bool readSegment(size_t size) {
    if (!chunk || size > partition.size - position) return false;
    for (size_t chunks = 1; size > 0; ++chunks) {
      const size_t count = std::min(size, CHUNK_SIZE);
      if (!read(chunk.get(), count)) return false;
      for (size_t i = 0; i < count; ++i) checksum ^= chunk[i];
      size -= count;
      if (chunks % CHUNKS_PER_PAUSE == 0) vTaskDelay(1);
    }
    return true;
  }

  // The checksum is the last byte of the padding after the segments.
  bool checksumMatches() {
    uint8_t padding[CHECKSUM_ALIGNMENT];
    const size_t size = CHECKSUM_ALIGNMENT - position % CHECKSUM_ALIGNMENT;
    return read(padding, size) && padding[size - 1] == checksum;
  }

  bool hashMatches() {
    uint8_t computed[HASH_SIZE];
    uint8_t stored[HASH_SIZE];
    mbedtls_sha256_finish(&sha, computed);
    return read(stored, HASH_SIZE) && memcmp(computed, stored, HASH_SIZE) == 0;
  }

 private:
  const esp_partition_t& partition;
  std::unique_ptr<uint8_t[]> chunk;
  mbedtls_sha256_context sha;
  size_t position = 0;
  uint8_t checksum = CHECKSUM_SEED;
};

}  // namespace

bool holdsIntactApp(const esp_partition_t& partition) {
  ImageReader image(partition);
  esp_image_header_t header;
  if (!image.read(&header, sizeof(header))) return false;
  if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID) return false;
  if (header.segment_count == 0 || header.segment_count > ESP_IMAGE_MAX_SEGMENTS) return false;
  // Without the hash a damaged image could pass. Every CrossPoint build has it.
  if (header.hash_appended != 1) return false;

  for (int i = 0; i < header.segment_count; ++i) {
    esp_image_segment_header_t segment;
    if (!image.read(&segment, sizeof(segment)) || !image.readSegment(segment.data_len)) return false;
  }
  return image.checksumMatches() && image.hashMatches();
}

}  // namespace bootguard
