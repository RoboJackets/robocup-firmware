#pragma once

#include <stddef.h>
#include <stdint.h>

static inline uint32_t crc32(uint8_t *buf, size_t length) {
  uint32_t crc = ~0u;
  while (length--) {
    crc ^= *buf++;
    for (int i = 0; i < 8; ++i)
      crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}
