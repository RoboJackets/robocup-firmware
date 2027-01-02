#include "lm75.h"
#include "constants.h"
#include "../hardware.h"
#include "hardware/i2c.h"

static constexpr float TEMP_MIN_C = -55.0f;
static constexpr float TEMP_MAX_C = 125.0f;

/* Power-on defaults of the set-point registers (datasheet Section 7.9):
 * Tos POR state 0x5000 = 80 degC, Thyst POR state 0x4B00 = 75 degC */
static constexpr float OS_DEFAULT_C = 80.0f;
static constexpr float HYST_DEFAULT_C = 75.0f;

/* Select a register via the pointer byte, then read `len` bytes from it. */
bool LM75::read_reg(Register reg, uint8_t *data, size_t len) {
  uint8_t ptr = static_cast<uint8_t>(reg);

  /* nostop holds the bus, so the read follows with a restart, not a fresh start */
  if (i2c_write_timeout_us(I2C_TEMP, I2C_TEMP_ADDR, &ptr, 1, true, I2C_TIMEOUT_US) != 1) {
    return false;
  }
  return i2c_read_timeout_us(I2C_TEMP, I2C_TEMP_ADDR, data, len, false, I2C_TIMEOUT_US) == static_cast<int>(len);
}

/* Read a 16-bit temperature-format register (TEMP, OT, HYST) in degrees C.
 * Format: 9-bit two's complement in bits 15..7, 0.5 degC/LSB. */
float LM75::read_temp_reg(Register reg) {
  uint8_t buf[2];
  if (!read_reg(reg, buf, sizeof(buf))) {
    return 0.0f;
  }

  int16_t raw = static_cast<int16_t>((static_cast<uint16_t>(buf[0]) << 8) | buf[1]);
  raw >>= 7; /* arithmetic shift preserves sign */
  return static_cast<float>(raw) * 0.5f;
}

/* Write a 16-bit temperature-format register from degrees C. */
void LM75::write_temp_reg(Register reg, float temperature) {
  if (temperature < TEMP_MIN_C) {
    temperature = TEMP_MIN_C;
  } else if (temperature > TEMP_MAX_C) {
    temperature = TEMP_MAX_C;
  }

  /* Round to nearest 0.5 degC step */
  float steps = temperature * 2.0f;
  int16_t raw = static_cast<int16_t>(steps >= 0.0f ? steps + 0.5f : steps - 0.5f);
  uint16_t reg_val = static_cast<uint16_t>(static_cast<uint16_t>(raw) << 7);

  uint8_t transmission[3] = {
      static_cast<uint8_t>(reg),
      static_cast<uint8_t>(reg_val >> 8),
      static_cast<uint8_t>(reg_val & 0xFF),
  };
  i2c_write_timeout_us(I2C_TEMP, I2C_TEMP_ADDR, transmission, sizeof(transmission), false, I2C_TIMEOUT_US);
}

bool LM75::detect() {
  /* No ID register exists; a successful Config read means the device ACKed */
  uint8_t config_reg;
  return read_reg(Register::Config, &config_reg, 1);
}

void LM75::reset() {
  /* rewrite the writable registers to POR defaults */
  set_config(Config{}); /* Conf = 0x00: normal, comparator, OS low, queue 1 */
  write_temp_reg(Register::Overtemp, OS_DEFAULT_C);   /* 0x5000 = 80 degC */
  write_temp_reg(Register::Hysteresis, HYST_DEFAULT_C); /* 0x4B00 = 75 degC */
}

void LM75::set_config(const Config &config) {
  uint8_t config_reg = 0;
  config_reg |= static_cast<uint8_t>(config.os_queue) << 3;
  config_reg |= static_cast<uint8_t>(config.os_polarity) << 2;
  config_reg |= static_cast<uint8_t>(config.os_mode) << 1;
  config_reg |= static_cast<uint8_t>(config.mode);

  uint8_t transmission[2] = {static_cast<uint8_t>(Register::Config), config_reg};
  i2c_write_timeout_us(I2C_TEMP, I2C_TEMP_ADDR, transmission, sizeof(transmission), false, I2C_TIMEOUT_US);
}

LM75::Config LM75::get_config() {
  Config config; /* power-on default */

  uint8_t config_reg;
  if (!read_reg(Register::Config, &config_reg, 1)) {
    return config;
  }

  config.os_queue = static_cast<OsQueue>((config_reg >> 3) & 0x03);
  config.os_polarity = static_cast<OsPolarity>((config_reg >> 2) & 0x01);
  config.os_mode = static_cast<OsMode>((config_reg >> 1) & 0x01);
  config.mode = static_cast<Mode>(config_reg & 0x01);
  return config;
}

float LM75::read_temperature() {
  return read_temp_reg(Register::Temp);
}

void LM75::set_overtemp(float temperature) {
  write_temp_reg(Register::Overtemp, temperature);
}

float LM75::get_overtemp() {
  return read_temp_reg(Register::Overtemp);
}

void LM75::set_hysteresis(float temperature) {
  write_temp_reg(Register::Hysteresis, temperature);
}

float LM75::get_hysteresis() {
  return read_temp_reg(Register::Hysteresis);
}
