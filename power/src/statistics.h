#pragma once

#include "pico/sync.h"
#include <cstdint>

/* Rail statistics */

struct RailStatistics {
  // Voltage at VBATT (Volts)
  float system_voltage;

  // System-wide current draw (Amps)
  float system_current;

  // System-wide power draw (Watts)
  float system_power;

  // (Estimated) total energy consumption since power-on (Joules)
  double system_energy;
};

extern mutex rail_stat_lock;
extern RailStatistics rail_stat;