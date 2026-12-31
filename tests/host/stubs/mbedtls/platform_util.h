#pragma once
#include <cstddef>
#include <cstring>
inline void mbedtls_platform_zeroize(void* buffer, size_t length) { memset(buffer, 0, length); }
