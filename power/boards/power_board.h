/*
 * Board definition for the power board, which is based on the RP2350B.
 *
 * The RP2350B is the QFN-80 package variant of the RP2350. It exposes 48
 * user GPIOs (GP0-GP47) and 9 ADC channels based at GP40. This is different
 * from the RP2350A (QFN-60 package, 30 GPIOs) used by the Raspberry Pi Pico 2
 * and selected by the generic "pico2" board.
 *
 * This board exists because the Pico SDK does not ship a generic RP2350B
 * board definition, and the "pico2" board hard-codes the RP2350A variant.
 * The actual pin assignments used by the firmware live in src/hardware.h; the
 * PICO_DEFAULT_* values below are only fallbacks for SDK helpers.
 *
 * -----------------------------------------------------
 * NOTE: THIS HEADER IS ALSO INCLUDED BY THE ASSEMBLER SO
 *       IT SHOULD ONLY CONSIST OF PREPROCESSOR DIRECTIVES
 * -----------------------------------------------------
 */

#ifndef _BOARDS_RP2350B_H
#define _BOARDS_RP2350B_H

pico_board_cmake_set(PICO_PLATFORM, rp2350)

// For board detection
#define POWER_BOARD_RP2350B 1

// --- RP2350 VARIANT ---
// 0 selects the RP2350B (QFN-80, 48 GPIO). Use 1 for an RP2350A (QFN-60, 30
// GPIO).
#define PICO_RP2350A 0

// --- UART ---
#ifndef PICO_DEFAULT_UART
#define PICO_DEFAULT_UART 0
#endif
#ifndef PICO_DEFAULT_UART_TX_PIN
#define PICO_DEFAULT_UART_TX_PIN 0
#endif
#ifndef PICO_DEFAULT_UART_RX_PIN
#define PICO_DEFAULT_UART_RX_PIN 1
#endif

// --- LED ---
#ifndef PICO_DEFAULT_LED_PIN
#define PICO_DEFAULT_LED_PIN 25
#endif

// --- I2C ---
#ifndef PICO_DEFAULT_I2C
#define PICO_DEFAULT_I2C 0
#endif
#ifndef PICO_DEFAULT_I2C_SDA_PIN
#define PICO_DEFAULT_I2C_SDA_PIN 4
#endif
#ifndef PICO_DEFAULT_I2C_SCL_PIN
#define PICO_DEFAULT_I2C_SCL_PIN 5
#endif

// --- SPI ---
#ifndef PICO_DEFAULT_SPI
#define PICO_DEFAULT_SPI 0
#endif
#ifndef PICO_DEFAULT_SPI_SCK_PIN
#define PICO_DEFAULT_SPI_SCK_PIN 18
#endif
#ifndef PICO_DEFAULT_SPI_TX_PIN
#define PICO_DEFAULT_SPI_TX_PIN 19
#endif
#ifndef PICO_DEFAULT_SPI_RX_PIN
#define PICO_DEFAULT_SPI_RX_PIN 16
#endif
#ifndef PICO_DEFAULT_SPI_CSN_PIN
#define PICO_DEFAULT_SPI_CSN_PIN 17
#endif

// --- FLASH ---
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1

#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif

    pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (2 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#endif

#endif
