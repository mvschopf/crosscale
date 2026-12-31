#pragma once
// A memory card that holds one file, for test_settings.cpp.
#include <fcntl.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

struct FakeCard {
  FakeCard() = default;
  explicit FakeCard(std::string text) : exists(true), contents(std::move(text)) {}

  bool exists = false;
  std::string contents;
  std::string removedContents;  // What removing the file left readable on the card
  bool writesFail = false;
  bool removeFails = false;
};
extern FakeCard card;

class HalFile {
 public:
  explicit HalFile(const bool open) : isOpen(open) {}
  explicit operator bool() const { return isOpen; }
  size_t size() const { return card.contents.size(); }
  size_t write(const void* data, const size_t count) {
    if (card.writesFail) return 0;
    card.contents.replace(position, count, static_cast<const char*>(data), count);
    position += count;
    return count;
  }
  void flush() {}
  bool close() { return true; }

 private:
  bool isOpen;
  size_t position = 0;
};

struct FakeStorage {
  bool exists(const char*) const { return card.exists; }
  HalFile open(const char*, int) const { return HalFile(card.exists); }
  bool remove(const char*) const {
    if (card.removeFails) return false;
    card.exists = false;
    card.removedContents = card.contents;
    return true;
  }
  bool readFileToString(const char*, const char*, const size_t cap, std::string& out) const {
    if (!card.exists || card.contents.empty() || card.contents.size() > cap) return false;
    out = card.contents;
    return true;
  }
};
inline FakeStorage Storage;
