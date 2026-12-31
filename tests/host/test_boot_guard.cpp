// When the boot guard gives a firmware up, and which firmware it accepts instead.
#include <AppImage.h>
#include <CrashCounter.h>
#include <esp_app_format.h>
#include <mbedtls/sha256.h>
#include <sdkconfig.h>

#include <cstring>
#include <vector>

#include "support.h"

using namespace bootguard;

esp_err_t esp_partition_read(const esp_partition_t* partition, const size_t offset, void* out, const size_t size) {
  if (offset + size > partition->size) return ESP_FAIL;
  memcpy(out, partition->data + offset, size);
  return ESP_OK;
}

namespace {

constexpr size_t PARTITION_SIZE = 64 * 1024;
constexpr size_t SEGMENT_START = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);

CrashCounter counterWithAnything(const uint8_t garbage) {
  CrashCounter counter;
  memset(static_cast<void*>(&counter), garbage, sizeof(counter));
  return counter;
}

void testThreeCrashes() {
  for (const uint8_t garbage : {0x00, 0xFF, 0x5A}) {
    CrashCounter counter = counterWithAnything(garbage);
    check(!counter.started(LastReset::Other), "power on, whatever the memory holds");
    check(!counter.started(LastReset::Crash), "one crash");
    check(!counter.started(LastReset::Crash), "two crashes");
    check(counter.started(LastReset::Crash), "three crashes give the firmware up");
    check(!counter.started(LastReset::Crash), "and the count starts again");
  }
  CrashCounter counter = counterWithAnything(0xA5);
  check(!counter.started(LastReset::Crash), "the first start after an update can follow a crash of the old firmware");
}

void testNormalUse() {
  CrashCounter counter = counterWithAnything(0);
  for (int i = 0; i < 100; ++i) check(!counter.started(LastReset::Other), "switching off and on, or Reset, many times");
  for (int i = 0; i < 100; ++i) check(!counter.started(LastReset::Restart), "CrossPoint's own restarts");
  for (int i = 0; i < 100; ++i) {
    check(!counter.started(LastReset::Crash), "a crash now and then");
    counter.clear();
  }
  counter.started(LastReset::Crash);
  counter.started(LastReset::Crash);
  counter.started(LastReset::Other);
  check(!counter.started(LastReset::Crash), "switching off forgets earlier crashes");
}

void testCrashesAroundRestarts() {
  CrashCounter counter = counterWithAnything(0);
  counter.started(LastReset::Crash);
  counter.started(LastReset::Restart);
  counter.started(LastReset::Crash);
  counter.started(LastReset::Restart);
  check(counter.started(LastReset::Crash), "a restart in between does not hide the crashes");
}

// An image with one segment, as esptool writes it.
std::vector<uint8_t> makeImage(const size_t segmentSize, const uint16_t chip = CONFIG_IDF_FIRMWARE_CHIP_ID) {
  esp_image_header_t header = {};
  header.magic = ESP_IMAGE_HEADER_MAGIC;
  header.segment_count = 1;
  header.chip_id = chip;
  header.hash_appended = 1;
  const esp_image_segment_header_t segment = {0x42000000, static_cast<uint32_t>(segmentSize)};
  std::vector<uint8_t> flash(PARTITION_SIZE, 0xFF);
  memcpy(flash.data(), &header, sizeof(header));
  memcpy(flash.data() + sizeof(header), &segment, sizeof(segment));
  uint8_t checksum = 0xEF;
  size_t end = SEGMENT_START;
  for (size_t i = 0; i < segmentSize; ++i, ++end) {
    flash[end] = static_cast<uint8_t>(i * 7);
    checksum ^= flash[end];
  }
  do flash[end++] = 0;
  while (end % 16 != 0);
  flash[end - 1] = checksum;
  mbedtls_sha256_context sha;
  mbedtls_sha256_starts(&sha, 0);
  mbedtls_sha256_update(&sha, flash.data(), end);
  mbedtls_sha256_finish(&sha, flash.data() + end);
  return flash;
}

bool intact(const std::vector<uint8_t>& flash) { return holdsIntactApp({flash.data(), flash.size()}); }

void testImages() {
  for (const size_t size : {1, 7, 8, 9, 4096, 10000}) check(intact(makeImage(size)), "a good image");
  check(!intact(std::vector<uint8_t>(PARTITION_SIZE, 0xFF)), "an empty area");
  check(!intact(std::vector<uint8_t>(PARTITION_SIZE, 0)), "an area full of zeros");
  check(!intact(makeImage(1000, 5)), "an image for another chip");
  for (const size_t position : {size_t{1}, SEGMENT_START + 500, SEGMENT_START + 9999, SEGMENT_START + 10040}) {
    std::vector<uint8_t> flash = makeImage(10000);
    flash[position] ^= 1;
    check(!intact(flash), "one wrong bit");
  }
  std::vector<uint8_t> interrupted = makeImage(10000);
  std::fill(interrupted.begin() + 5000, interrupted.end(), 0xFF);
  check(!intact(interrupted), "an update that was interrupted");
  std::vector<uint8_t> tooLong = makeImage(1000);
  memset(tooLong.data() + sizeof(esp_image_header_t) + 4, 0xFF, 4);
  check(!intact(tooLong), "a segment longer than the area");
  std::vector<uint8_t> noHash = makeImage(1000);
  noHash[23] = 0;
  check(!intact(noHash), "an image without a hash");
}

}  // namespace

int main() {
  testThreeCrashes();
  testNormalUse();
  testCrashesAroundRestarts();
  testImages();
  return finishTests("boot guard");
}
