#pragma once
#include "constants.h"
#include "pico/stdlib.h"
#include <cinttypes>
#include <cstddef>

// FIXME: untested on real hardware!

#define CONFIG_HEADER_SIZE (8 + 4 + 4 + 4)
#define CONFIG_BLOCK_SIZE (CONFIG_SIZE_KB * 1024)
#define CONFIG_DATA_SIZE (CONFIG_BLOCK_SIZE - CONFIG_HEADER_SIZE)
#define CONFIG_BASE                                                            \
  XIP_BASE + PICO_FLASH_SIZE_BYTES - (CONFIG_TOP_RESERVED_KB * 1024) -         \
      (CONFIG_NUM_BLOCKS * CONFIG_BLOCK_SIZE)

struct FlashConfigData {
  uint64_t magic;  // CONFIG_MAGIC
  uint32_t idx;    // increments from 0 every time we write a new block
  uint32_t length; // size of the following data block
  uint8_t data[CONFIG_DATA_SIZE]; // arbitrary data
  uint32_t checksum;              // CRC32 checksum of all of the above
};

// The on-flash layout must exactly match the struct: no padding, checksum last
static_assert(CONFIG_DATA_SIZE % 4 == 0,
              "Config data size must keep the checksum 4-byte aligned!");
static_assert(sizeof(FlashConfigData) == CONFIG_BLOCK_SIZE,
              "FlashConfigData must exactly fill one flash block!");
static_assert(offsetof(FlashConfigData, checksum) == CONFIG_BLOCK_SIZE - 4,
              "Checksum must be the last field of the block!");

/**
 * @brief Helpers for reading and writing to persistent config in flash memory
 * This is stored in the high bytes of the on-board flash. The top 4kB is
 * reserved for picotool, so this starts right below
 *
 */
class FlashConfig {
public:
  /* Local copy of the flash configuration in SRAM*/
  static uint8_t flash_data[CONFIG_DATA_SIZE];

  /**
   * @brief Reads flash for a valid config. If one is found, reads it into
   * memory.
   *
   * @return true config was fetched successfully
   * @return false config fetch failed
 */
  static bool read_config();

  /**
   * @brief Writes the stored config in memory to flash. This can only be called
   * from core 0. This must never be called when both cores are running.
   *
   * @return true config was written successfully
   * @return false config write failed
   */
  static bool write_config();

private:
  /**
   * @brief  read flash and find the idx of the most recent valid block.
   *
   * @return uint8_t* pointer to most recent valid block
   */
  static uint8_t *seek();

  // config idx of the next block to write (1 + last block or 0 when new)
  static uint32_t config_idx;

  // idx of next block to write
  static int16_t next_block;
};