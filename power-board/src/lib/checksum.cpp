#include "checksum.h"

#include <cstddef>
#include <cstdint>

uint32_t crc32(uint8_t *buf, size_t length) {
  auto p = buf;
  uint32_t crc = 0;
  crc = ~crc;
  while (length--) {
    crc ^= *p++;
    for (int i = 0; i < 8; ++i)
      crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}
