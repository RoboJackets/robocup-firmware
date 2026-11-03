/*
 * RadioBoard2027: ESP32-C5 <-> STM32H723 raw-SPI ping/pong smoke test.
 *
 * TEMPORARY TEST PROTOCOL, NOT ESP-HOSTED. Flash the matching STM32 test
 * main.c on the ControlBoard2027 to communicate with this responder.
 *
 * SPI2 slave (FSPI on ESP32-C5), mode 3, 8 bits, MSB first:
 *   GPIO6  SCLK         <- STM32 PB3
 *   GPIO7  MOSI         <- STM32 PD6
 *   GPIO2  MISO         -> STM32 PB4
 *   GPIO10 CS (active low) <- STM32 PB5
 *   GPIO3  HANDSHAKE    -> STM32 PB6; high when a transaction is armed
 *   GPIO4  DATA_READY   -> STM32 PB7; high when the PONG is armed
 *   GPIO9  PWR_SRC_HOST <- power mux; must be high before driving host pins
 *
 * Transaction A: receive 16-byte PING (MISO contents ignored by STM32).
 * Transaction B: send 16-byte PONG (STM32 clocks dummy MOSI bytes).
 * One transaction per CS assertion, 16 bytes exactly.
 *
 * This is a short-term hardware test. It does not implement ESP-Hosted/Wi-Fi.
 */

#include <cstdint>
#include <cstring>
#include <inttypes.h>

#include "driver/gpio.h"
#include "driver/spi_slave.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
constexpr const char *TAG = "radio_smoke";

constexpr spi_host_device_t kSpi = SPI2_HOST;
constexpr gpio_num_t kSck = GPIO_NUM_6;
constexpr gpio_num_t kMosi = GPIO_NUM_7;
constexpr gpio_num_t kMiso = GPIO_NUM_2;
constexpr gpio_num_t kCs = GPIO_NUM_10;
constexpr gpio_num_t kHandshake = GPIO_NUM_3;
constexpr gpio_num_t kDataReady = GPIO_NUM_4;
constexpr gpio_num_t kHostPower = GPIO_NUM_9;
constexpr gpio_num_t kStatusLed = GPIO_NUM_24;

constexpr size_t kPacketBytes = 16;
constexpr size_t kCrcBytes = 14;
constexpr uint8_t kVersion = 1;
constexpr uint8_t kPing = 1;
constexpr uint8_t kPong = 2;

// Constant test buffers are valid for the lifetime of queued SPI transactions.
// 16-byte size and 4-byte alignment would also work with DMA, but for this
// minimal test we deliberately use SPI_DMA_DISABLED (no DMA setup needed).
alignas(4) uint8_t ping_rx[kPacketBytes] = {};
alignas(4) uint8_t ping_tx[kPacketBytes] = {};
alignas(4) uint8_t pong_rx[kPacketBytes] = {};
alignas(4) uint8_t pong_tx[kPacketBytes] = {};

uint16_t crc16_ccitt_false(const uint8_t *bytes, size_t size)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < size; ++i) {
        crc ^= static_cast<uint16_t>(bytes[i]) << 8;
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000U)
                ? static_cast<uint16_t>((crc << 1) ^ 0x1021U)
                : static_cast<uint16_t>(crc << 1);
        }
    }
    return crc;
}

uint32_t get_sequence(const uint8_t *f)
{
    return static_cast<uint32_t>(f[4]) |
           (static_cast<uint32_t>(f[5]) << 8) |
           (static_cast<uint32_t>(f[6]) << 16) |
           (static_cast<uint32_t>(f[7]) << 24);
}

bool valid_ping(const uint8_t *f)
{
    const uint16_t received = static_cast<uint16_t>(f[14]) |
                              (static_cast<uint16_t>(f[15]) << 8);
    return f[0] == 'R' && f[1] == 'J' &&
           f[2] == kVersion && f[3] == kPing &&
           std::memcmp(&f[8], "RJ27", 4) == 0 &&
           f[12] == 0x5A && f[13] == 0xA5 &&
           received == crc16_ccitt_false(f, kCrcBytes);
}

void make_pong(const uint8_t *ping, uint8_t *pong)
{
    std::memcpy(pong, ping, kPacketBytes); // Echo sequence, payload, marker.
    pong[3] = kPong;
    const uint16_t crc = crc16_ccitt_false(pong, kCrcBytes);
    pong[14] = static_cast<uint8_t>(crc);
    pong[15] = static_cast<uint8_t>(crc >> 8);
}

void log_frame(const char *direction, const char *kind, const uint8_t *f)
{
    const uint16_t crc = static_cast<uint16_t>(f[14]) |
                         (static_cast<uint16_t>(f[15]) << 8);
    ESP_LOGI(TAG, "[%s] %s seq=%" PRIu32 " len=%u crc=0x%04X",
             direction, kind, get_sequence(f),
             static_cast<unsigned>(kPacketBytes), crc);
    ESP_LOGI(TAG,
             "[%s] %02X %02X %02X %02X %02X %02X %02X %02X "
             "%02X %02X %02X %02X %02X %02X %02X %02X",
             direction,
             f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7],
             f[8], f[9], f[10], f[11], f[12], f[13], f[14], f[15]);
}

// Called inside the SPI ISR once the queued transaction is actually armed.
// The STM32 must not lower CS until HANDSHAKE is HIGH.
// These callbacks must not log, block, or allocate memory.
void IRAM_ATTR on_spi_ready(spi_slave_transaction_t *)
{
    gpio_set_level(kHandshake, 1);
}

// Called inside the SPI ISR when CS has finished the 16-byte transfer.
void IRAM_ATTR on_spi_done(spi_slave_transaction_t *)
{
    gpio_set_level(kHandshake, 0);
    gpio_set_level(kDataReady, 0);
}

// Drive no signals into an unpowered control board. The RadioBoard2027
// specification requires MISO, HANDSHAKE, DATA_READY to be inputs when
// PWR_SRC_HOST (GPIO9) is low, e.g. standalone radio-board USB powering.
void configure_safe_boot_pins()
{
    gpio_config_t cfg = {};
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    cfg.pin_bit_mask = (1ULL << kHostPower) |
                       (1ULL << kMiso) |
                       (1ULL << kHandshake) |
                       (1ULL << kDataReady);
    ESP_ERROR_CHECK(gpio_config(&cfg));

    cfg = {};
    cfg.mode = GPIO_MODE_OUTPUT;
    cfg.pin_bit_mask = 1ULL << kStatusLed;
    cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&cfg));
    ESP_ERROR_CHECK(gpio_set_level(kStatusLed, 0));
}

// Configure handshake outputs only after we know the STM32 host has power.
void configure_handshake_outputs()
{
    ESP_ERROR_CHECK(gpio_set_level(kHandshake, 0));
    ESP_ERROR_CHECK(gpio_set_level(kDataReady, 0));
    gpio_config_t cfg = {};
    cfg.pin_bit_mask = (1ULL << kHandshake) | (1ULL << kDataReady);
    cfg.mode = GPIO_MODE_OUTPUT;
    cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&cfg));
}

void init_spi_slave()
{
    spi_bus_config_t bus = {};
    bus.mosi_io_num = kMosi;
    bus.miso_io_num = kMiso;
    bus.sclk_io_num = kSck;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = kPacketBytes;

    spi_slave_interface_config_t slave = {};
    slave.spics_io_num = kCs;
    slave.flags = 0;
    slave.queue_size = 1;
    slave.mode = 3; // CPOL=1, CPHA=1, matching STM32 SPI3.
    slave.post_setup_cb = on_spi_ready;
    slave.post_trans_cb = on_spi_done;

    // 16 bytes fits the non-DMA hardware FIFO; simple for first bring-up.
    ESP_ERROR_CHECK(spi_slave_initialize(kSpi, &bus, &slave,
                                         SPI_DMA_DISABLED));
}

// The STM32 is the master: it must generate SCLK and assert CS.
// `spi_slave_queue_trans()` by itself does NOT start the exchange.
// We only return when the entire 16-byte transaction has completed.
void transaction(const uint8_t *tx, uint8_t *rx)
{
    std::memset(rx, 0, kPacketBytes);
    spi_slave_transaction_t t = {};
    t.length = kPacketBytes * 8; // ESP-IDF length is measured in BITS.
    t.tx_buffer = tx;
    t.rx_buffer = rx;
    ESP_ERROR_CHECK(spi_slave_queue_trans(kSpi, &t, portMAX_DELAY));

    spi_slave_transaction_t *completed = nullptr;
    for (;;) {
        const esp_err_t rc = spi_slave_get_trans_result(
            kSpi, &completed, pdMS_TO_TICKS(50));
        if (rc == ESP_OK) break;
        if (rc != ESP_ERR_TIMEOUT) ESP_ERROR_CHECK(rc);
        if (gpio_get_level(kHostPower) == 0) {
            // On actual power-source switch the module may brown out anyway.
            // Reboot to reset SPI pin mux rather than leave it driving an
            // unpowered STM32. The boot path restores safe input modes.
            gpio_set_level(kHandshake, 0);
            gpio_set_level(kDataReady, 0);
            esp_restart();
        }
    }
    if (completed != &t || t.trans_len != kPacketBytes * 8) {
        ESP_LOGW(TAG, "Unexpected SPI transaction length: %u bits",
                 static_cast<unsigned>(t.trans_len));
    }
}

} // namespace

extern "C" void app_main(void)
{
    configure_safe_boot_pins();
    ESP_LOGI(TAG, "RadioBoard2027 ESP32-C5 custom SPI ping/pong responder");
    ESP_LOGI(TAG, "Waiting for GPIO9 PWR_SRC_HOST HIGH (STM32 powered)");

    // In USB-only mode, DO NOT enable SPI, MISO, or handshake outputs.
    while (gpio_get_level(kHostPower) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    vTaskDelay(pdMS_TO_TICKS(100)); // Allow the power mux to settle.
    if (gpio_get_level(kHostPower) == 0) {
        esp_restart(); // Power changed during settle interval.
    }

    configure_handshake_outputs();
    init_spi_slave();
    ESP_LOGI(TAG, "Host powered; SPI2 slave ready: mode3, 16 bytes, GPIO6/7/2/10");
    ESP_LOGI(TAG, "GPIO3 HANDSHAKE, GPIO4 DATA_READY. Awaiting PING...");

    uint32_t good = 0;
    uint32_t bad = 0;

    while (true) {
        // STAGE A: Receive PING. DATA_READY=0 while receiving request.
        gpio_set_level(kDataReady, 0);
        std::memset(ping_tx, 0, sizeof(ping_tx));
        transaction(ping_tx, ping_rx);

        if (!valid_ping(ping_rx)) {
            ++bad;
            log_frame("SPI RX", "BAD PING", ping_rx);
            ESP_LOGW(TAG, "Rejected frame; count_bad=%" PRIu32, bad);
            // STM32 will time out waiting for DATA_READY and retry.
            continue;
        }

        ++good;
        make_pong(ping_rx, pong_tx);

        // STAGE B: Queue response; only then advertise DATA_READY=1.
        // The on_spi_ready callback raises HANDSHAKE when hardware is armed.
        std::memset(pong_rx, 0, sizeof(pong_rx));
        spi_slave_transaction_t reply = {};
        reply.length = kPacketBytes * 8;
        reply.tx_buffer = pong_tx;
        reply.rx_buffer = pong_rx;
        ESP_ERROR_CHECK(spi_slave_queue_trans(kSpi, &reply, portMAX_DELAY));
        gpio_set_level(kDataReady, 1);

        spi_slave_transaction_t *completed = nullptr;
        for (;;) {
            const esp_err_t rc = spi_slave_get_trans_result(
                kSpi, &completed, pdMS_TO_TICKS(50));
            if (rc == ESP_OK) break;
            if (rc != ESP_ERR_TIMEOUT) ESP_ERROR_CHECK(rc);
            if (gpio_get_level(kHostPower) == 0) {
                gpio_set_level(kHandshake, 0);
                gpio_set_level(kDataReady, 0);
                esp_restart();
            }
        }
        gpio_set_level(kDataReady, 0);
        if (completed != &reply || reply.trans_len != kPacketBytes * 8) {
            ESP_LOGW(TAG, "PONG transfer incomplete: %u bits",
                     static_cast<unsigned>(reply.trans_len));
            continue;
        }
        // Print both results after the STM32 clocks the response. Logging
        // before queuing the reply could delay DATA_READY and cause a
        // spurious 250-ms timeout on the STM32 USB bring-up test.
        log_frame("SPI RX", "PING", ping_rx);
        log_frame("SPI TX", "PONG", pong_tx);
        ESP_LOGI(TAG, "PASS seq=%" PRIu32 " (total valid=%" PRIu32 ")",
                 get_sequence(ping_rx), good);
        gpio_set_level(kStatusLed, (good & 1U) != 0U);
    }
}
