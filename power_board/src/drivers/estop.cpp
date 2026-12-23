#include "estop.h"
#include "constants.h"
#include "hardware.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "rails.h"
#include <stdio.h>

volatile bool EStop::initialized = false;
volatile bool EStop::engaged = false;

static void set_ind_flashing() {
  // switch to PWM mode
  gpio_put(IND_ESTOP_PIN, false);
  gpio_set_function(IND_ESTOP_PIN, GPIO_FUNC_PWM);
  uint slice = pwm_gpio_to_slice_num(IND_ESTOP_PIN);

  // We are targeting 16 Hz flashing

  // Bring the system clock (typ ~150 MHz) down to pwm clock of 1 MHz
  constexpr float clock_div = (float)SYS_CLK_MHZ;
  pwm_set_clkdiv(slice, clock_div);

  // 1 MHz / 16 Hz = 62500
  uint16_t period = 62500;
  pwm_set_wrap(slice, period);
  pwm_set_chan_level(slice, PWM_CHAN_A, period / 4);
  pwm_set_enabled(slice, true);
}

static void ind_flash_confirm() {
  // Flash twice for an "ok"
  gpio_put(IND_ESTOP_PIN, false);
  sleep_ms(100);
  for (int32_t i = 0; i < 2; i++) {
    gpio_put(IND_ESTOP_PIN, true);
    sleep_ms(100);
    gpio_put(IND_ESTOP_PIN, false);
    sleep_ms(100);
  }
}

void EStop::interrupt_handler() {
  uint32_t events = gpio_get_irq_event_mask(SW_ESTOP_PIN);
  if (events) {
    gpio_acknowledge_irq(SW_ESTOP_PIN, events);
    EStop::engaged = true;
    set_ind_flashing();
  }
};

bool EStop::armed() { return EStop::initialized && !EStop::engaged; }

bool EStop::triggered() { return EStop::engaged; }

void EStop::init() {
  // If we start into an estop, wait for it to be disengaged
  if (gpio_get(SW_ESTOP_PIN)) {
    gpio_put(IND_ESTOP_PIN, true);
    while (gpio_get(SW_ESTOP_PIN)) {
      sleep_ms(250);
    }
    ind_flash_confirm();
  }
  // Wait for estop to be engaged for the first time
  bool ind_state = false;
  while (!gpio_get(SW_ESTOP_PIN)) {
    sleep_ms(250);
    gpio_put(IND_ESTOP_PIN, ind_state);
    ind_state = !ind_state;
  }
  // Now wait for it to be disengaged.
  ind_flash_confirm();
  gpio_put(IND_ESTOP_PIN, true);
  while (gpio_get(SW_ESTOP_PIN)) {
    sleep_ms(250);
  }
  gpio_put(IND_ESTOP_PIN, false);

  gpio_add_raw_irq_handler(SW_ESTOP_PIN, EStop::interrupt_handler);
  gpio_set_irq_enabled(SW_ESTOP_PIN, GPIO_IRQ_EDGE_RISE, true);
  irq_set_enabled(IO_IRQ_BANK0, true);

  EStop::initialized = true;

  // flash twice to indicate armed
  ind_flash_confirm();
}

/**
 * @brief Sleep up to ms miliseconds, exiting early on estop
 *
 * @param ms length of time to sleep, in ms
 * @return false if exited early due to estop
 */
bool EStop::sleep_safe_ms(uint64_t ms) {
  uint64_t end = time_us_64() + ms * 1000;
  while (time_us_64() < end) {
    if (EStop::triggered()) {
      return false;
    } else {
      // heartbeat for the hardware watchdog
      watchdog_update();
      sleep_ms(1);
    }
  }
  return true;
}