#include "flashconfig.h"
#include "hardware/flash.h"
#include "lib/checksum.h"
#include "pico/flash.h"
#include "pico/sync.h"
#include <string.h>

uint8_t FlashConfig::flash_data[] = {0};
uint32_t FlashConfig::config_idx = 0;
int16_t FlashConfig::next_block = 0;

static bool verify_block(uint8_t *block_start) {
  if (block_start == nullptr) {
    return false;
  }

  // reinterpret the block as FlashConfigData
  FlashConfigData *block = reinterpret_cast<FlashConfigData *>(block_start);

  // check magic
  if (block->magic != CONFIG_MAGIC) {
    return false;
  }

  // check if the claimed length is what we expect
  else if (block->length != CONFIG_DATA_SIZE) {
    return false;
  }

  // run a checksum on everything but the saved checksum
  uint32_t checksum =
      crc32(reinterpret_cast<uint8_t *>(block), CONFIG_BLOCK_SIZE - 4);
  if (block->checksum != checksum) {
    return false;
  }

  return true;
};

uint8_t *FlashConfig::seek() {
  uint8_t *newest_block = nullptr;
  uint32_t max_idx = 0;
  bool found = false;

  for (int16_t block_num = 0; block_num < CONFIG_NUM_BLOCKS; block_num++) {
    uint8_t *block_base = reinterpret_cast<uint8_t *>(CONFIG_BASE) +
                          block_num * CONFIG_BLOCK_SIZE;

    if (verify_block(block_base)) {
      FlashConfigData *block = reinterpret_cast<FlashConfigData *>(block_base);
      if (!found || block->idx > max_idx) {
        found = true;
        max_idx = block->idx;
        newest_block = block_base;

        // make the next block the target for the next write
        FlashConfig::config_idx = max_idx + 1;
        FlashConfig::next_block = (block_num + 1) % CONFIG_NUM_BLOCKS;
      }
    }
  }

  return newest_block;
}

bool FlashConfig::read_config() {
  uint8_t *config_ptr = FlashConfig::seek();
  if (config_ptr != nullptr) {
    FlashConfigData *config = reinterpret_cast<FlashConfigData *>(config_ptr);

    // copy the config into memory
    memcpy(&FlashConfig::flash_data, &config->data, CONFIG_DATA_SIZE);
    return true;
  } else {
    // otherwise just zero out the config
    memset(&FlashConfig::flash_data, 0, CONFIG_DATA_SIZE);
    return false;
  }
}

bool FlashConfig::write_config() {
  // This must only run on core0
  if (get_core_num() != 0) {
    return false;
  }

  uint32_t flash_offset_base = PICO_FLASH_SIZE_BYTES -
                               CONFIG_TOP_RESERVED_KB * 1024 -
                               CONFIG_NUM_BLOCKS * CONFIG_BLOCK_SIZE;
  uint32_t flash_offset =
      flash_offset_base + FlashConfig::next_block * CONFIG_BLOCK_SIZE;

  // construct the struct to flash
  FlashConfigData new_block = {.magic = CONFIG_MAGIC,
                               .idx = FlashConfig::config_idx,
                               .length = CONFIG_DATA_SIZE,
                               .data = {0},
                               .checksum = 0};

  // copy data from our buffer in memory
  memcpy(&new_block.data, &FlashConfig::flash_data, CONFIG_DATA_SIZE);

  // compute the checksum
  new_block.checksum =
      crc32(reinterpret_cast<uint8_t *>(&new_block), CONFIG_BLOCK_SIZE - 4);

  // We must trust that the other core is not running when this is called.
  // We can't really use flash_safe_execute_core_init()
  uint32_t irq = save_and_disable_interrupts();
  flash_range_erase(flash_offset, CONFIG_BLOCK_SIZE);
  flash_range_program(flash_offset, reinterpret_cast<uint8_t *>(&new_block),
                      CONFIG_BLOCK_SIZE);
  restore_interrupts_from_disabled(irq);

  // check flash to make sure the block is valid
  uint8_t *block_base =
      reinterpret_cast<uint8_t *>(CONFIG_BASE) + next_block * CONFIG_BLOCK_SIZE;

  if (!verify_block(block_base)) {
    return false;
  }

  // advance to the next block and idx for the next write
  FlashConfig::config_idx++;
  FlashConfig::next_block = (next_block + 1) % CONFIG_NUM_BLOCKS;
  return true;
}