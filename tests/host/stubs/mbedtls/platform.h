#pragma once
#include <cstddef>
inline void* (*tlsCalloc)(size_t, size_t) = nullptr;
inline void (*tlsFree)(void*) = nullptr;
int mbedtls_platform_set_calloc_free(void* (*allocate)(size_t, size_t), void (*release)(void*));
