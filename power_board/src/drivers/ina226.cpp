#include "ina226.h"
#include "constants.h"
#include "../hardware.h"
#include "hardware/i2c.h"
#include "pico/time.h"

/* Current LSB remembered from set_calibration; 0 until calibrated */
float INA226::current_lsb_ = 0.0f;

/* Convert a physical limit to 16-bit register counts, clamped to range. */
static uint16_t limit_to_counts(float limit, float lsb) {
  float counts = limit / lsb;
  if (counts > 65535.0f) {
    counts = 65535.0f;
  }
  if (counts < 0.0f) {
    counts = 0.0f;
  }
  return static_cast<uint16_t>(counts);
}

/* Select a register via the pointer byte, then read `len` bytes from it. */
bool INA226::read_reg(Register reg, uint8_t *data, size_t len) {
  uint8_t ptr = static_cast<uint8_t>(reg);

  /* nostop holds the bus, so the read follows with a restart, not a fresh start */
  if (i2c_write_timeout_us(I2C_CURRENT, I2C_CURRENT_ADDR, &ptr, 1, true, I2C_TIMEOUT_US) != 1) {
    return false;
  }
  return i2c_read_timeout_us(I2C_CURRENT, I2C_CURRENT_ADDR, data, len, false, I2C_TIMEOUT_US) == static_cast<int>(len);
}

/* Write a 16-bit register value, MSB first; bounded retry on bus failure
 * (REG_WRITE_ATTEMPTS / REG_WRITE_RETRY_PAUSE_US). Writes only run outside
 * the timing-critical measurement path (boot configuration, alert arming
 * and disarming), so retrying is safe and self-heals transient glitches. */
bool INA226::write_reg(Register reg, uint16_t value) {
  uint8_t transmission[3] = {
      static_cast<uint8_t>(reg),
      static_cast<uint8_t>(value >> 8),
      static_cast<uint8_t>(value & 0xFF),
  };
  for (int attempt = 0; attempt < REG_WRITE_ATTEMPTS; attempt++) {
    if (attempt > 0) {
      sleep_us(REG_WRITE_RETRY_PAUSE_US);
    }
    if (i2c_write_timeout_us(I2C_CURRENT, I2C_CURRENT_ADDR, transmission, sizeof(transmission), false, I2C_TIMEOUT_US) == static_cast<int>(sizeof(transmission))) {
      return true;
    }
  }
  return false;
}

/* Read a 16-bit register (MSB first); 0 if the bus failed. */
uint16_t INA226::read_raw16(Register reg) {
  uint8_t buf[2];
  if (!read_reg(reg, buf, sizeof(buf))) {
    return 0;
  }
  return static_cast<uint16_t>((static_cast<uint16_t>(buf[0]) << 8) | buf[1]);
}

bool INA226::detect() {
  return read_raw16(Register::ManufacturerId) == MANUFACTURER_ID;
}

bool INA226::reset() {
  return write_reg(Register::Config, 0x8000); /* RST bit only */
}

bool INA226::set_config(const Config &config) {
  uint16_t reg_val =
      (static_cast<uint16_t>(config.avg) << 9) |
      (static_cast<uint16_t>(config.vbus_ct) << 6) |
      (static_cast<uint16_t>(config.vsh_ct) << 3) |
      static_cast<uint16_t>(config.mode);
  return write_reg(Register::Config, reg_val);
}

INA226::Config INA226::get_config() {
  Config config; /* power-on default */

  uint8_t buf[2];
  if (!read_reg(Register::Config, buf, sizeof(buf))) {
    return config;
  }

  uint16_t reg_val = static_cast<uint16_t>((static_cast<uint16_t>(buf[0]) << 8) | buf[1]);
  config.avg = static_cast<Avg>((reg_val >> 9) & 0x07);
  config.vbus_ct = static_cast<ConvTime>((reg_val >> 6) & 0x07);
  config.vsh_ct = static_cast<ConvTime>((reg_val >> 3) & 0x07);
  config.mode = static_cast<Mode>(reg_val & 0x07);
  return config;
}

bool INA226::set_calibration(float r_shunt_ohms, float max_current_a) {
  if (r_shunt_ohms <= 0.0f || max_current_a <= 0.0f) {
    return false;
  }

  /* Eq. 2: Current_LSB = Imax / 2^15; Eq. 1: CAL = 0.00512 / (Current_LSB * R_SHUNT) */
  float lsb = max_current_a / 32768.0f;
  float cal = CAL_CONSTANT / (lsb * r_shunt_ohms);

  /* Only remember the LSB if the write landed; reads stay 0 ("uncalibrated")
   * otherwise, matching the device's behavior. */
  if (!write_reg(Register::Calibration, static_cast<uint16_t>(cal > 65535.0f ? 65535.0f : cal))) {
    return false;
  }
  current_lsb_ = lsb;
  return true;
}

float INA226::read_bus_voltage() {
  return static_cast<float>(read_raw16(Register::BusVoltage)) * BUS_LSB_V;
}

float INA226::read_shunt_voltage() {
  /* Signed two's complement per the datasheet (SIGN bit) */
  int16_t raw = static_cast<int16_t>(read_raw16(Register::ShuntVoltage));
  return static_cast<float>(raw) * SHUNT_LSB_V;
}

float INA226::read_current() {
  /* Signed two's complement per the datasheet (CSIGN bit, D15) */
  int16_t raw = static_cast<int16_t>(read_raw16(Register::Current));
  return static_cast<float>(raw) * current_lsb_;
}

float INA226::read_power() {
  /* Read as unsigned; power LSB = 25 x Current_LSB */
  return static_cast<float>(read_raw16(Register::Power)) * 25.0f * current_lsb_;
}

bool INA226::set_alert(const AlertConfig &alert) {
  uint16_t mask = static_cast<uint16_t>(alert.function);
  if (alert.conversion_ready) {
    mask |= CNVR_BIT;
  }
  mask |= static_cast<uint16_t>(alert.polarity) << 1;
  mask |= static_cast<uint16_t>(alert.latch);
  bool mask_ok = write_reg(Register::MaskEnable, mask);

  uint16_t limit = 0;
  switch (alert.function) {
    case AlertFunction::ShuntOver:
    case AlertFunction::ShuntUnder:
      limit = limit_to_counts(alert.limit, SHUNT_LSB_V);
      break;
    case AlertFunction::BusOver:
    case AlertFunction::BusUnder:
      limit = limit_to_counts(alert.limit, BUS_LSB_V);
      break;
    case AlertFunction::PowerOver:
      limit = current_lsb_ > 0.0f ? limit_to_counts(alert.limit, 25.0f * current_lsb_) : 0;
      break;
    case AlertFunction::None:
    default:
      limit = 0;
      break;
  }
  bool limit_ok = write_reg(Register::AlertLimit, limit);
  return mask_ok && limit_ok;
}

INA226::Status INA226::get_status() {
  Status status = {};

  uint8_t buf[2];
  if (!read_reg(Register::MaskEnable, buf, sizeof(buf))) {
    return status;
  }

  uint16_t reg_val = static_cast<uint16_t>((static_cast<uint16_t>(buf[0]) << 8) | buf[1]);
  status.alert_active = (reg_val & 0x0010) != 0;     /* AFF, bit 4 */
  status.conversion_ready = (reg_val & 0x0008) != 0; /* CVRF, bit 3 */
  status.overflow = (reg_val & 0x0004) != 0;         /* OVF, bit 2 */
  return status;
}