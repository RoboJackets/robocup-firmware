#pragma once

#include "pico/stdlib.h"
#include <cinttypes>

/**
 * Mandated startup sequence
 *
 * 1. Upon startup, wait for the estop to be engaged before doing anything
 * This is to make sure that our estop works before we do anything potentially
 * dangerous
 *
 * 2. Afterwards, we wait for estop to be disengaged until we start normal
 * operations
 *
 * 3. If an estop is triggered, lock down all rails until power is lost.
 * This would only happen if the battery is removed when installed.
 */

/**
 * @brief Driver for the emergency-stop button
 *
 */
class EStop {
public:
  /**
   * @brief Bind the emergency stop interrupts and begin the startup sequence.
   *
   */
  static void init();

  /**
   * @brief Whether the estop is armed and ready to activate.
   *
   */
  static bool armed();

  /**
   * @brief Whether the estop has been triggered.
   *
   */
  static bool triggered();

  /**
   * @brief Sleep up to ms miliseconds, exiting early on estop
   *
   * @param ms length of time to sleep, in ms
   * @return false if exited early due to estop
   */
  static bool sleep_safe_ms(uint64_t ms);

private:
  /**
   * @brief Interrupt handler. Bind to rising edge of the estop switch
   */
  static void interrupt_handler();

  /**
   * @brief Whether the emergency stop interrupt was bound
   *
   */
  static volatile bool initialized;

  /**
   * @brief Whether the emergency stop was engaged
   *
   */
  static volatile bool engaged;
};