#pragma once
// Internal storage in memory, for test_settings.cpp.
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

inline std::map<std::string, bool> storedFlags;
inline std::map<std::string, uint16_t> storedNumbers;
inline std::map<std::string, std::string> storedTexts;
inline bool internalStorageFails = false;
inline size_t bytesWritten = 1;  // What saving a flag returns; 0 when the storage is full

class Preferences {
 public:
  bool begin(const char*, bool) { return !internalStorageFails; }
  void end() {}
  bool getBool(const char* name, const bool fallback) {
    const auto found = storedFlags.find(name);
    return found == storedFlags.end() ? fallback : found->second;
  }
  size_t putBool(const char* name, const bool value) {
    storedFlags[name] = value;
    return bytesWritten;
  }
  bool isKey(const char* name) { return storedTexts.count(name) != 0; }
  std::string getString(const char* name, const char* fallback) { return isKey(name) ? storedTexts[name] : fallback; }
  size_t putString(const char* name, const char* value) {
    if (bytesWritten == 0) return 0;
    storedTexts[name] = value;
    return storedTexts[name].size();
  }
  uint16_t getUShort(const char* name, const uint16_t fallback) {
    const auto found = storedNumbers.find(name);
    return found == storedNumbers.end() ? fallback : found->second;
  }
  size_t putUShort(const char* name, const uint16_t value) {
    storedNumbers[name] = value;
    return bytesWritten == 0 ? 0 : sizeof(value);
  }
};
