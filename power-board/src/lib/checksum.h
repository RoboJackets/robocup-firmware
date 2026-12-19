#pragma once

#include <cstddef>
#include <cstdint>

/**
 * @brief Returns the CRC32 checksum of the given buffer
 *
 * @param buf raw buffer
 * @param length length of buffer (bytes)
 * @return uint32_t CRC32 checksum
 */
uint32_t crc32(uint8_t *buf, size_t length);