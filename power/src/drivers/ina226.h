#pragma once

#include <cinttypes>
#include <cstddef>

/**
 * @brief Driver for the INA226 current/power monitor on the I2C_CURRENT bus.
 *
 * All operations are static and blocking; the bus itself is initialized
 * by hardware_init(). Protocol details: INA226_I2C.md.
 *
 * Register writes are retried a bounded number of times (they only run
 * outside the timing-critical measurement path); measurement reads are
 * single-attempt so the hot loop stays fast.
 *
 * All device registers are volatile: call set_calibration()/set_config()
 * after every power-up. Current and power read 0 until set_calibration()
 * has been called (matching the device's uncalibrated behavior).
 */
class INA226 {
public:
  /* Number of samples averaged per update (AVG bits [11:9]) */
  enum class Avg : uint8_t {
    Avg1 = 0,
    Avg4 = 1,
    Avg16 = 2,
    Avg64 = 3,
    Avg128 = 4,
    Avg256 = 5,
    Avg512 = 6,
    Avg1024 = 7
  };

  /* ADC conversion time in microseconds (VSHCT/VBUSCT bits) */
  enum class ConvTime : uint8_t {
    Us140 = 0,
    Us204 = 1,
    Us332 = 2,
    Us588 = 3,
    Us1100 = 4,
    Us2116 = 5,
    Us4156 = 6,
    Us8244 = 7
  };

  /* Operating mode (MODE bits [2:0]); values match the register encoding.
   * 0b100 is an alternate power-down encoding and is unused here. */
  enum class Mode : uint8_t {
    PowerDown = 0,
    ShuntTriggered = 1,
    BusTriggered = 2,
    ShuntBusTriggered = 3,
    ShuntContinuous = 5,
    BusContinuous = 6,
    ShuntBusContinuous = 7
  };

  /* Alert function enables (Mask/Enable register); values are bit masks.
   * If several are set, the highest bit takes priority. */
  enum class AlertFunction : uint16_t {
    None = 0x0000,
    ShuntOver = 0x8000, // SOL
    ShuntUnder = 0x4000, // SUL
    BusOver = 0x2000,   // BOL
    BusUnder = 0x1000,  // BUL
    PowerOver = 0x0800  // POL
  };
  /* Alert pin polarity (APOL) */
  enum class AlertPolarity : uint8_t { Low = 0, High = 1 };
  /* Alert latching behavior (LEN) */
  enum class AlertLatch : uint8_t { Transparent = 0, Latch = 1 };

  struct Config {
    Avg avg = Avg::Avg1;
    ConvTime vsh_ct = ConvTime::Us1100; // power-on defaults
    ConvTime vbus_ct = ConvTime::Us1100;
    Mode mode = Mode::ShuntBusContinuous;
  };

  struct AlertConfig {
    AlertFunction function = AlertFunction::None;
    /* Threshold in physical units of `function`:
     * volts for ShuntOver/Under and BusOver/Under, watts for PowerOver */
    float limit = 0.0f;
    /* Also assert Alert on Conversion Ready (CNVR) */
    bool conversion_ready = false;
    AlertPolarity polarity = AlertPolarity::Low;
    AlertLatch latch = AlertLatch::Transparent;
  };

  /* Flags from the Mask/Enable register */
  struct Status {
    bool alert_active;     // AFF
    bool conversion_ready; // CVRF
    bool overflow;         // OVF: current/power data invalid
  };

  /**
   * @brief Verify the INA226 is present on the bus.
   *
   * @return true if the Manufacturer ID register (0xFE) reads 0x5449 ("TI")
   */
  static bool detect();

  /**
   * @brief Reset all registers to their power-on defaults (RST bit).
   *
   * @return true if the RST write succeeded
   */
  static bool reset();

  /**
   * @brief Configure conversion times, averaging, and operating mode.
   *
   * @param config Settings to write to the Configuration register
   * @return true if the Configuration write succeeded
   */
  static bool set_config(const Config &config);

  /**
   * @brief Read the configuration from the Configuration register.
   *
   * @return Config Current settings; power-on defaults if the bus failed
   */
  static Config get_config();

  /**
   * @brief Program the Calibration register for current/power scaling.
   *
   * Derives Current_LSB = max_current / 2^15 and
   * CAL = 0.00512 / (Current_LSB * r_shunt), and remembers Current_LSB
   * for read_current()/read_power().
   *
   * @param r_shunt_ohms Shunt resistance in ohms
   * @param max_current_a Maximum expected current in amperes
   * @return true if the Calibration write succeeded; Current_LSB is only
   * remembered on success (false for invalid parameters or bus failure)
   */
  static bool set_calibration(float r_shunt_ohms, float max_current_a);

  /**
   * @brief Read the bus voltage.
   *
   * @return float Bus voltage in volts (1.25 mV/LSB); 0.0 if the bus failed
   */
  static float read_bus_voltage();

  /**
   * @brief Read the shunt voltage drop.
   *
   * @return float Shunt voltage in volts (2.5 uV/LSB, signed two's
   * complement per the datasheet); 0.0 on bus failure
   */
  static float read_shunt_voltage();

  /**
   * @brief Read the calculated current.
   *
   * @return float Current in amperes (signed two's complement per the
   * datasheet, CSIGN bit); 0.0 until calibrated or on bus failure
   */
  static float read_current();

  /**
   * @brief Read the calculated power.
   *
   * @return float Power in watts (25 x Current_LSB per bit, read as
   * unsigned); 0.0 until calibrated or on bus failure
   */
  static float read_power();

  /**
   * @brief Configure the Alert pin and its limit threshold.
   *
   * Converts `limit` to register counts using the LSB of the monitored
   * quantity (2.5 uV for shunt, 1.25 mV for bus, 25 x Current_LSB for
   * power), then writes the Mask/Enable and Alert Limit registers.
   *
   * @param alert Alert function, threshold, polarity, and latching
   * @return true if both the Mask/Enable and Alert Limit writes succeeded
   */
  static bool set_alert(const AlertConfig &alert);

  /**
   * @brief Read the Mask/Enable register status flags.
   *
   * Note: reading Mask/Enable clears CVRF and, in latch mode, AFF — this
   * is also the documented way to clear a latched alert.
   *
   * @return Status Current flags; all false if the bus failed
   */
  static Status get_status();

private:
  /* Registers accessible on the device */
  enum class Register : uint8_t {
    Config = 0x00,
    ShuntVoltage = 0x01,
    BusVoltage = 0x02,
    Power = 0x03,
    Current = 0x04,
    Calibration = 0x05,
    MaskEnable = 0x06,
    AlertLimit = 0x07,
    ManufacturerId = 0xFE,
    DieId = 0xFF
  };

  static constexpr uint16_t MANUFACTURER_ID = 0x5449;
  static constexpr float SHUNT_LSB_V = 2.5e-6f;
  static constexpr float BUS_LSB_V = 1.25e-3f;
  static constexpr float CAL_CONSTANT = 0.00512f;
  static constexpr uint16_t CNVR_BIT = 0x0400;

  /* Current LSB remembered from set_calibration; 0 until calibrated */
  static float current_lsb_;

  /* Select a register via the pointer byte, then read `len` bytes from it.
   * Single attempt: reads run every loop iteration in the hot path. */
  static bool read_reg(Register reg, uint8_t *data, size_t len);

  /* Write a 16-bit register value, MSB first; bounded retry on failure. */
  static bool write_reg(Register reg, uint16_t value);

  /* Read a 16-bit register (MSB first); 0 if the bus failed. */
  static uint16_t read_raw16(Register reg);
};