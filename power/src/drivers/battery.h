#pragma once
#include <cinttypes>

class Battery {
public:
  static void init();

  /**
   * @brief Get the cell voltage for a specific cell
   *
   * @param id ID of cell, 0-(BATT_NUM_CELLS-1)
   * @return float Voltage of cell[id]
   */
  static float get_cell_voltage(int16_t id);

  /**
   * @brief Get the estimated percentage of the entire battery
   *
   * @return float Value from 0-1, indicating percentage
   */
  static float get_percent();
};