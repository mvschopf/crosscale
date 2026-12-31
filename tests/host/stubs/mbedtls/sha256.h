#pragma once
// Not SHA-256: any function of all bytes shows whether they were all compared.
#include <cstddef>
#include <cstdint>
#include <cstring>

struct mbedtls_sha256_context {
  uint32_t value;
};

inline void mbedtls_sha256_init(mbedtls_sha256_context*) {}
inline void mbedtls_sha256_free(mbedtls_sha256_context*) {}
inline int mbedtls_sha256_starts(mbedtls_sha256_context* sha, int) {
  sha->value = 2166136261U;
  return 0;
}
inline int mbedtls_sha256_update(mbedtls_sha256_context* sha, const uint8_t* data, size_t size) {
  for (size_t i = 0; i < size; ++i) sha->value = (sha->value ^ data[i]) * 16777619U;
  return 0;
}
inline int mbedtls_sha256_finish(const mbedtls_sha256_context* sha, uint8_t* out) {
  memset(out, 0x5A, 32);
  memcpy(out, &sha->value, sizeof(sha->value));
  return 0;
}
