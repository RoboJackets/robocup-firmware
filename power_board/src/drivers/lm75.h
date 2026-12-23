#pragma once

#include <cinttypes>
#include <cstddef>

/**
 * @brief Driver for the LM75A temperature sensor on the I2C_TEMP bus.
 *
 * All operations are static and blocking; the bus itself is initialized
 * by hardware_init().
 */
class LM75 {
public:
  /* How many OS fault-queue entries must accumulate before OS is flagged */
  enum class OsQueue : uint8_t {
    Queue1 = 0,
    Queue2 = 1,
    Queue4 = 2,
    Queue6 = 3
  };
  /* Level the OS pin takes when a fault is flagged */
  enum class OsPolarity : uint8_t { Low = 0, High = 1 };
  /* Whether OS acts as a comparator or an interrupt */
  enum class OsMode : uint8_t { Comparator = 0, Interrupt = 1 };
  /* Whether the sensor is active or in shutdown mode */
  enum class Mode : uint8_t { Normal = 0, Shutdown = 1 };

  struct Config {
    OsQueue os_queue = OsQueue::Queue1;
    OsPolarity os_polarity = OsPolarity::Low;
    OsMode os_mode = OsMode::Comparator;
    Mode mode = Mode::Normal;
  };

  /**
   * @brief Verify the LM75A is present on the bus.
   * 
   * @return True if an LM75 was detected
   */
  static bool detect();

  /**
   * @brief Reset the writable registers to their power-on defaults.
   */
  static void reset();

  /**
   * @brief Configure the LM75 sensor.
   *
   * @param config Settings to write to the sensor
   */
  static void set_config(const Config &config);

  /**
   * @brief Read the configuration from the LM75 sensor.
   *
   * @return Config Current settings; power-on defaults if the bus failed
   */
  static Config get_config();

  /**
   * @brief Read the temperature from the LM75 sensor.
   *
   * @return float Temperature in degrees Celsius; 0.0 if the bus failed
   */
  static float read_temperature();

  /**
   * @brief Set the overtemperature threshold on the LM75 sensor.
   *
   * @param temperature Threshold in degrees Celsius, clamped to -55..125
   */
  static void set_overtemp(float temperature);

  /**
   * @brief Get the overtemperature threshold on the LM75 sensor.
   *
   * @return float Threshold in degrees Celsius; 0.0 if the bus failed
   */
  static float get_overtemp();

  /**
   * @brief Set the overtemperature hysteresis on the LM75 sensor.
   *
   * @param temperature Hysteresis in degrees Celsius, clamped to -55..125
   */
  static void set_hysteresis(float temperature);

  /**
   * @brief Get the overtemperature hysteresis on the LM75 sensor.
   *
   * @return float Hysteresis in degrees Celsius; 0.0 if the bus failed
   */
  static float get_hysteresis();

private:
  /* Registers accessible on the sensor */
  enum class Register : uint8_t {
    Temp = 0x00,
    Config = 0x01,
    Hysteresis = 0x02,
    Overtemp = 0x03   
  };

  /* Select a register via the pointer byte, then read `len` bytes from it. */
  static bool read_reg(Register reg, uint8_t *data, size_t len);

  /* Read a 16-bit temperature-format register (TEMP, OT, HYST) in degrees C. */
  static float read_temp_reg(Register reg);

  /* Write a 16-bit temperature-format register from degrees C. */
  static void write_temp_reg(Register reg, float temperature);
};
