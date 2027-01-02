#include "constants.h"
#include "drivers/estop.h"
#include "drivers/ina226.h"
#include "drivers/rails.h"
#include "hardware.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/flash.h"
#include "pico/stdlib.h"
#include "pico/sync.h"
#include "statistics.h"

/* Statistics */
mutex rail_stat_lock;
RailStatistics rail_stat;

/* INA226 alerts */

/**
 * The INA226's alert pin lets us get an extremely fast response to an
 * over/under current/voltage. However, we can only choose one of these triggers
 * to send the interrupt.
 *
 * We're going to choose UVLO, as all other cases can be safely handled by the
 * MCU in the ~10 ms (max) window it usually responds in.
 *
 * The failure mode we're covering is a bench power supply switching from CV to
 * CC mode. In this case, the power supply rapidly drops voltage to maintain the
 * specified current, often below the 3.3V the MCU needs to operate. The fall
 * from VBATT UVLO (~18.5 V at time of writing) to 3.3V has been measured to be
 * as fast as 1ms.
 *
 * In this time frame our normal UVLO logic can't react fast enough and the load
 * switch gets stuck in a partially on state as the MCU browns out, blowing up
 * the MOSFET.
 *
 * By using the alert pin with an interrupt, we can react much faster (<500us)
 * and turn the MOSFET completely off before the MCU browns out.
 */

static bool ina226_uvlo_enable() {
  INA226::AlertConfig config = {.function = INA226::AlertFunction::BusUnder,
                                .limit = VBATT_UVLO,
                                .conversion_ready = false,
                                .polarity = INA226::AlertPolarity::Low,
                                .latch = INA226::AlertLatch::Transparent};
  return INA226::set_alert(config);
}

/* Disarm the UVLO alert. Returns whether the writes landed; the panic-path
 * callers ignore it (a stuck alert only re-runs the silent, idempotent
 * shutdown_hard), but the POWER_DOWN transition checks it. */
static bool ina226_uvlo_disable() {
  INA226::AlertConfig config = {.function = INA226::AlertFunction::None,
                                .limit = 0.0f,
                                .conversion_ready = false,
                                .polarity = INA226::AlertPolarity::Low,
                                .latch = INA226::AlertLatch::Transparent};
  return INA226::set_alert(config);
}

static volatile bool uvlo_lockout = false;

static void ina226_interrupt_handler() {
  uint32_t events = gpio_get_irq_event_mask(INT_CURRENT_PIN);
  if (events) {
    gpio_acknowledge_irq(INT_CURRENT_PIN, events);
    Rails::shutdown_hard();
    uvlo_lockout = true;
  }
}

// helper for flashing every 500ms
static inline bool flash_500() { return time_us_64() % 500'000 < 250'000; }

static inline bool tick_freq(uint64_t tick, uint64_t period) {
  return tick % period == 0;
}

enum CORE1_STATE { AWAIT_SW, POWER_UP, ACTIVE, POWER_DOWN };

static CORE1_STATE state = CORE1_STATE::AWAIT_SW;

void core1_main() {

  // initialize rail stats
  if (!mutex_is_initialized(&rail_stat_lock)) {
    critical_panic("Rail stats mutex not initialized!");
  }

  mutex_enter_blocking(&rail_stat_lock);
  rail_stat.system_current = 0.0f;
  rail_stat.system_voltage = 0.0f;
  rail_stat.system_power = 0.0f;
  rail_stat.system_energy = 0.0f;
  mutex_exit(&rail_stat_lock);

  // wait for estop to be confirmed working
  EStop::init();

  // Arm the hardware watchdog.
  watchdog_start_tick(12);
  watchdog_enable(WATCHDOG_TIMEOUT_MS, true);

  // bind the INA226 UVLO handler
  gpio_add_raw_irq_handler(INT_CURRENT_PIN, ina226_interrupt_handler);
  gpio_set_irq_enabled(INT_CURRENT_PIN, GPIO_IRQ_EDGE_FALL, true);
  irq_set_enabled(IO_IRQ_BANK0, true);
  ina226_uvlo_disable();

  // button
  uint64_t last_btn_edge = 0;
  bool last_btn_state = 0;

  // global tick for statistic gathering
  uint64_t stat_tick = 0;

  // statistics
  float system_current = 0.0f;
  float system_voltage = 0.0f;
  float system_power = 0.0f;
  float system_energy = 0.0f;

  uint64_t last_energy_update = time_us_64();
  uint32_t cont_overcurrent_counter = 0;

  while (true) {
    // Heartbeat for the hardware watchdog
    watchdog_update();

    stat_tick++;

    if (EStop::triggered()) {
      ina226_uvlo_disable();
      Rails::shutdown_hard();
      critical_panic("EStop has been triggered!");
    }

    if (uvlo_lockout) {
      ina226_uvlo_disable();
      Rails::shutdown_hard();
      critical_panic("UVLO has been tripped!");
    }

    // Rail status monitoring

    // I2C operations are expensive, so power is only gathered periodically
    // (see the tick_freq block below). Current and voltage are protection
    // inputs, so they are always monitored.
    system_current = INA226::read_current();
    system_voltage = INA226::read_bus_voltage();

    // If we're in ACTIVE, check over-current and UVLO
    if (state == CORE1_STATE::ACTIVE) {
      // over-current (continuous)
      if (system_current > CURRENT_CONT_MAX) {
        if (cont_overcurrent_counter > 0) {
          cont_overcurrent_counter++;
        } else {
          cont_overcurrent_counter = 1;
        }

        if (cont_overcurrent_counter >= CURRENT_CONT_SAMPLES) {
          ina226_uvlo_disable();
          Rails::shutdown_hard();
          critical_panic("Continuous over-current limit tripped!");
        }
      }

      // over-current (instantaneous)
      if (system_current > CURRENT_INST_MAX) {
        ina226_uvlo_disable();
        Rails::shutdown_hard();
        critical_panic("Instantaneous over-current limit tripped!");
      }

      // UVLO
      // system_voltage returns 0.0 on an I2C read failure, so ignore those
      if (system_voltage < VBATT_UVLO && system_voltage > 0.01) {
        ina226_uvlo_disable();
        Rails::shutdown_hard();
        critical_panic("Battery UVLO tripped!");
      }
    }

    // power is only used for statistics, so gather it periodically
    if (tick_freq(stat_tick, 4)) {
      system_power = INA226::read_power();

      uint64_t elapsed_us = time_us_64() - last_energy_update;
      last_energy_update = time_us_64();

      // we cast to double because elapsed_us might go over the float cap
      double elapsed_s = (double)elapsed_us * 0.000001;
      system_energy += system_power * elapsed_s; // W * s = J
    }

    // update statistics
    if (mutex_enter_timeout_us(&rail_stat_lock, 100)) {
      rail_stat.system_current = system_current;
      rail_stat.system_voltage = system_voltage;
      rail_stat.system_power = system_power;
      rail_stat.system_energy = system_energy;
      mutex_exit(&rail_stat_lock);
    }

    // Button
    if (gpio_get(SW_POWER_PIN) != last_btn_state) {
      // is this a rising edge?
      if (!last_btn_state && gpio_get(SW_POWER_PIN)) {
        uint64_t diff = time_us_64() - last_btn_edge;
        if (diff > BTN_DEBOUNCE_US) {
          last_btn_edge = time_us_64();

          if (state == CORE1_STATE::AWAIT_SW) {
            // If we're in AWAIT_SW, move to power up.
            state = CORE1_STATE::POWER_UP;
          } else if (state == CORE1_STATE::ACTIVE) {
            // If we're ACTIVE, move to power down
            state = CORE1_STATE::POWER_DOWN;
            if (!ina226_uvlo_disable()) {
              // an armed alert would fire when VBATT collapses during the
              // soft shutdown and falsely trip the UVLO lockout; cut power
              // hard and report instead
              Rails::shutdown_hard();
              critical_panic("Failed to disarm UVLO alert!");
            }
          }
        }
      }

      last_btn_state = gpio_get(SW_POWER_PIN);
    }

    // State execution
    if (state == CORE1_STATE::AWAIT_SW) {
      // flash SYSTEM to indicate initialization finished
      gpio_put(IND_SYSTEM_PIN, flash_500());
      sleep_ms(1);
    } else if (state == CORE1_STATE::POWER_UP) {
      // turn off SYSTEM while we're starting up
      gpio_put(IND_SYSTEM_PIN, false);
      if (Rails::startup_sequence()) {
        state = CORE1_STATE::ACTIVE;
        if (!ina226_uvlo_enable()) {
          // ACTIVE without the fast UVLO path can't survive the ~1ms
          // brownout the alert exists to catch; cut power and report
          Rails::shutdown_hard();
          critical_panic("Failed to arm UVLO alert!");
        }
      } else {
        // wait 1s to rate limit turn-on attempts
        EStop::sleep_safe_ms(1000);
        state = CORE1_STATE::AWAIT_SW;
      }
    } else if (state == CORE1_STATE::ACTIVE) {
      // solid SYSTEM to indicate active operation
      gpio_put(IND_SYSTEM_PIN, true);
      sleep_ms(1);
    } else if (state == CORE1_STATE::POWER_DOWN) {
      // turn off SYSTEM while we're stopping
      gpio_put(IND_SYSTEM_PIN, false);
      Rails::shutdown_soft();
      // wait 1s to rate limit turn-on attempts
      EStop::sleep_safe_ms(1000);
      state = CORE1_STATE::AWAIT_SW;
    }
  }
}
