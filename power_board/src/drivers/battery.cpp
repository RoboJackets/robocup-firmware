#include "battery.h"
#include "../constants.h"
#include "../hardware.h"
#include "hardware/adc.h"

static const float BATT_CELL_SCALES[] = {
    BATT_CELL0_DEFAULT_SCALE, BATT_CELL1_DEFAULT_SCALE,
    BATT_CELL2_DEFAULT_SCALE, BATT_CELL3_DEFAULT_SCALE,
    BATT_CELL4_DEFAULT_SCALE,
};

static const int32_t BATT_CELL_CH[] = {
    BATT_CELL0_CH, BATT_CELL1_CH, BATT_CELL2_CH, BATT_CELL3_CH, BATT_CELL4_CH};

/**
 * @brief Get the raw voltage at a battery cell channel
 *
 * @param ch Channel ID, valid for 0-(BATT_NUM_CELLS-1)
 * @return float Raw voltage at that channel (scaled)
 */
static float get_raw_ch_voltage(int16_t ch) {
  if (ch < 0 || ch > BATT_NUM_CELLS - 1) {
    return 0.0f;
  }

  adc_select_input(BATT_CELL_CH[ch]);
  uint16_t raw_adc = adc_read();

  return raw_adc * 3.3f / 4095.0f * BATT_CELL_SCALES[ch];
}

void Battery::init() {
  // do nothing for now
}

float Battery::get_cell_voltage(int16_t id) {
  if (id < 0 || id > BATT_NUM_CELLS - 1) {
    return 0.0f;
  }

  // Get the raw voltage of this cell and the cell below it
  float cell = get_raw_ch_voltage(id);

  // Going negative is fine here, as get_raw_ch_voltage defaults to 0.0
  float cell_below = get_raw_ch_voltage(id - 1);

  return cell - cell_below;
}

/**
 * @brief Converts between average cell voltage to a percent estimate
 *
 * @param cell_voltage averaged cell voltage
 * @return float percent charge from 0-1
 */
static float voltage_to_percent(float cell_voltage) {
  // Clamp below the first table point
  if (cell_voltage <= BATT_SOC_VOLTS[0]) {
    return BATT_SOC_PERCENT[0];
  }

  // Clamp above the last table point
  if (cell_voltage >= BATT_SOC_VOLTS[SOC_POINTS - 1]) {
    return BATT_SOC_PERCENT[SOC_POINTS - 1];
  }

  // Find the table segment containing this voltage and interpolate within it
  for (int i = 1; i < SOC_POINTS; i++) {
    if (cell_voltage < BATT_SOC_VOLTS[i]) {
      float v0 = BATT_SOC_VOLTS[i - 1];
      float v1 = BATT_SOC_VOLTS[i];
      float p0 = BATT_SOC_PERCENT[i - 1];
      float p1 = BATT_SOC_PERCENT[i];
      return p0 + (p1 - p0) * (cell_voltage - v0) / (v1 - v0);
    }
  }

  return BATT_SOC_PERCENT[SOC_POINTS - 1];
}

float Battery::get_percent() {
  // Get the average cell reading
  float sum = 0.0;
  for (int16_t ch = 0; ch < BATT_NUM_CELLS; ch++) {
    sum += Battery::get_cell_voltage(ch);
  }
  sum /= (float)BATT_NUM_CELLS;

  return voltage_to_percent(sum);
}