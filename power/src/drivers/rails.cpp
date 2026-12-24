#include "rails.h"
#include "constants.h"
#include "drivers/estop.h"
#include "drivers/ina226.h"
#include "hardware.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include <stdio.h>

bool Rails::_VBATT_enabled = false;
bool Rails::_12V_enabled = false;

bool Rails::set_3_3V(bool enabled) {
  // Don't start any rail unless the estop is armed
  if (enabled && !EStop::armed()) {
    printf("3.3V rail: refusing to turn on, estop is not armed\n");
    return false;
  }

  // The 3.3V buck is behind the main load switch,
  // so turning it on without first turning on the main load
  // switch isn't a good idea.
  if (!Rails::_VBATT_enabled && enabled) {
    printf("3.3V rail: refusing to turn on, VBATT is off\n");
    return false;
  }

  gpio_put(IND_3_3V_PIN, enabled);
  gpio_put(EN_3_3V_PIN, enabled);
  if (enabled) {
    printf("3.3V rail turned on\n");
  }
  return true;
}

bool Rails::set_5V(bool enabled) {
  // Don't start any rail unless the estop is armed
  if (enabled && !EStop::armed()) {
    printf("5V rail: refusing to turn on, estop is not armed\n");
    return false;
  }

  // The 5V buck is behind the main load switch,
  // so turning it on without first turning on the main load
  // switch isn't a good idea.
  if (!Rails::_VBATT_enabled && enabled) {
    printf("5V rail: refusing to turn on, VBATT is off\n");
    return false;
  }

  gpio_put(IND_5V_PIN, enabled);
  gpio_put(EN_5V_PIN, enabled);
  if (enabled) {
    printf("5V rail turned on\n");
  }
  return true;
}

bool Rails::set_12V(bool enabled) {

  // Don't start any rail unless the estop is armed
  if (enabled && !EStop::armed()) {
    printf("12V rail: refusing to turn on, estop is not armed\n");
    return false;
  }

  // The 12V buck is behind the main load switch,
  // so turning it on without first turning on the main load
  // switch isn't a good idea.
  if (!Rails::_VBATT_enabled && enabled) {
    printf("12V rail: refusing to turn on, VBATT is off\n");
    return false;
  }

  // if we're already on don't go through the startup sequence
  if (Rails::_12V_enabled && enabled) {
    return true;
  }

  // turn-off is simple
  if (!enabled) {
    gpio_put(IND_12V_PIN, false);
    gpio_put(EN_12V_PIN, false);
    Rails::_12V_enabled = false;
    return true;
  }

  // turn the buck on
  gpio_put(IND_12V_PIN, true);
  gpio_put(EN_12V_PIN, true);
  printf("12V rail turning on, waiting for power ok\n");

  // The 12V buck has a power_ok line,
  // so we'll poll it during startup.
  uint64_t start_time = time_us_64();
  uint64_t timeout_thresh =
      start_time + static_cast<uint64_t>(1'000'000 * TIMEOUT_12V_RAIL_SEC);

  bool startup_success = false;
  while (time_us_64() < timeout_thresh) {
    if (gpio_get(OK_12V_PIN)) {
      startup_success = true;
      break;
    }
    // heartbeat for the hardware watchdog
    watchdog_update();
    sleep_us(10);
  }

  if (!startup_success) {
    Rails::shutdown_hard();
    critical_panic("12V Rail did not turn on in time!");
  }

  printf("12V rail turned on in %llu us\n",
         (unsigned long long)(time_us_64() - start_time));

  Rails::_12V_enabled = true;
  return true;
}

bool Rails::set_VBATT(bool enabled) {
  // Don't start any rail unless the estop is armed
  if (enabled && !EStop::armed()) {
    printf("VBATT rail: refusing to turn on, estop is not armed\n");
    return false;
  }

  // if we're already on don't go through the startup sequence
  if (Rails::_VBATT_enabled && enabled) {
    return true;
  }

  // turn-off is simple
  if (!enabled) {
    // first, turn off all other rails
    Rails::set_3_3V(false);
    Rails::set_5V(false);
    Rails::set_12V(false);

    gpio_put(IND_VBATT_PIN, false);
    gpio_put(EN_VBATT_PIN, false);
    Rails::_VBATT_enabled = false;
    return true;
  }

  // The VBATT load switch has a power_ok line,
  // so we'll poll it during startup.
  // We'll also poll the current sensor to make sure
  // nothing is amiss during the process.

  // There's a couple situations we need to look out for:

  /**
   * 0. There is no voltage at VBATT
   *
   * This means that either our fuse has blown or the battery is not plugged in.
   * This state is really only possible while being debugged (as MCU is powered
   * off USB) so we don't want to hard abort here.
   *
   * In this case we soft abort.
   */

  /**
   * 1. OK_VBATT_PIN is asserted when we're off
   *
   * This means that the load switch controller is either damaged or missing.
   *
   * In this case we hard abort.
   */

  /**
   * 2. Current is flowing despite the load switch being off.
   *
   * This means that there is a physical failure of the load switch,
   * and either the MOSFET or the load switch IC is damaged.
   *
   * In this case we hard abort.
   */

  /**
   * 3. Too much current is flowing (over STARTUP_MAX_CURRENT)
   * during the startup process
   *
   * Downstream boards on VBATT should start up cold with minimal current
   * draw. (<100mA total). If this isn't happening, there is likely a fault with
   * one or more of the downstream boards.
   *
   * In this case we hard abort
   */

  /**
   * 4. We take too long to start up
   *
   * The load switch (TPS2491DGS) will take longer to start up
   * if there's a fault condition, as it will try to automatically
   * resolve the fault. If this goes on for too long we destroy the
   * MOSFET and the load switch controller.
   *
   * In this case we hard abort.
   */

  // Turn off all other rails
  Rails::set_3_3V(false);
  Rails::set_5V(false);
  Rails::set_12V(false);

  // Look for case 0: VBATT is too low
  if (Rails::is_UVLO(INA226::read_bus_voltage())) {
    printf("Battery voltage is too low for a safe startup! Aborting.\n");
    return false;
  }

  // Look for case 1: OK_VBATT is already being asserted
  if (gpio_get(OK_VBATT_PIN)) {
    Rails::shutdown_hard();
    critical_panic("The load switch is damaged or missing!");
  }

  // Look for case 2: current is flowing despite the load switch being off

  if (INA226::read_current() > STARTUP_OFF_CURRENT) {
    Rails::shutdown_hard();
    printf("Triggered in A=%.3f\n", INA226::read_current());
    critical_panic("We have lost control of the load switch!");
  }

  // Startup sequence
  // Do not change the order of operations here, as we need to minimize time
  // to turn off VBATT if a fault is detected

  // turn the load switch on
  printf("VBATT load switch turning on, waiting for power ok\n");

  uint64_t start_time = time_us_64();
  uint64_t timeout_thresh =
      start_time + static_cast<uint64_t>(1'000'000 * TIMEOUT_VBATT_RAIL_SEC);

  gpio_put(IND_VBATT_PIN, true);
  gpio_put(EN_VBATT_PIN, true);

  bool startup_success = false;
  while (time_us_64() < timeout_thresh) {

    // heartbeat for the hardware watchdog
    watchdog_update();

    // are we done yet?
    if (gpio_get(OK_VBATT_PIN)) {
      startup_success = true;
      break;
    }

    // poll the INA226 to monitor current
    if (INA226::read_current() > STARTUP_MAX_CURRENT) {
      Rails::shutdown_hard();
      critical_panic("Load current on VBATT too high on startup! Is there a "
                     "downstream hardware failure?");
    }
  }

  if (!startup_success) {
    Rails::shutdown_hard();
    critical_panic("Primary Load Switch did not turn on in time!");
  }

  printf("VBATT rail turned on in %llu us\n",
         (unsigned long long)(time_us_64() - start_time));

  Rails::_VBATT_enabled = true;
  return true;
}

bool Rails::startup_sequence() {
  printf("Startup sequence starting\n");

  // Turn on the primary load switch
  // Bail early on failure: every downstream rail depends on VBATT, and the
  // other refusal reasons (estop not armed) block them too.
  if (!Rails::set_VBATT(true)) {
    return false;
  }

  // All below EStop::sleep_safe_ms aborts the sequence on estop
  // We will leave calling Rails::shutdown_hard() to the caller

  // Wait a little and start the 12V line
  if (!EStop::sleep_safe_ms(200)) {
    return false;
  }
  if (!Rails::set_12V(true)) {
    return false;
  }

  // Wait a little and start the 5V buck
  if (!EStop::sleep_safe_ms(200)) {
    return false;
  }
  if (!Rails::set_5V(true)) {
    return false;
  }

  // Wait a little and start the 3.3V buck
  if (!EStop::sleep_safe_ms(200)) {
    return false;
  }
  if (!Rails::set_3_3V(true)) {
    return false;
  }

  printf("Startup sequence complete\n");
  return true;
}

void Rails::shutdown_soft() {
  // We assume that a graceful shutdown has already been
  // asked of the control board and completed

  // All below EStop::sleep_safe_ms aborts the sequence on estop
  // We will leave calling Rails::shutdown_hard() to the caller

  // Turn off the 12V rail (dribbler only)
  Rails::set_12V(false);
  if (!EStop::sleep_safe_ms(200)) {
    return;
  }

  // Turn off 5V rail (non-essential perhipherals)
  Rails::set_5V(false);
  if (!EStop::sleep_safe_ms(200)) {
    return;
  }

  // Turn off the logic-level rails
  Rails::set_3_3V(false);
  if (!EStop::sleep_safe_ms(200)) {
    return;
  }

  // Turn off the main load switch
  Rails::set_VBATT(false);
}

void Rails::shutdown_hard() {
  // We deliberately don't do a printf here
  // because we want to minimize time to VBATT off

  // Turn off the main load switch ASAP
  gpio_put(IND_VBATT_PIN, false);
  gpio_put(EN_VBATT_PIN, false);
  Rails::_VBATT_enabled = false;

  // Turn everything else off right after
  Rails::set_12V(false);
  Rails::set_5V(false);
  Rails::set_3_3V(false);
}

bool Rails::is_UVLO(float voltage) { return voltage < VBATT_UVLO; }