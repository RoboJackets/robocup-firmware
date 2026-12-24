#include "hardware.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/sync.h"
#include "statistics.h"
#include <stdio.h>

void core0_main();
void core1_main();

int main() {
  stdio_init_all();
  hardware_init();

  // init global mutex
  mutex_init(&rail_stat_lock);

  // launch core1
  multicore_launch_core1(core1_main);

  // launch core0
  core0_main();

  critical_panic("Core0 returned unexpectedly!");
}
