#pragma once

/**
 * @brief Driver for the voltage rails
 *
 */
class Rails {
public:
  /**
   * @brief Perform the standard startup sequence
   *
   * @return true if all rails came up successfully, false if any rail refused
   * to start. Note: critical errors hang on critical_panic() instead of
   * returning.
   */
  static bool startup_sequence();

  /**
   * @brief Perform a soft (controlled) shutdown
   *
   */
  static void shutdown_soft();

  /**
   * @brief Perform a hard (emergency) shutdown
   *
   */
  static void shutdown_hard();

  /**
   * @brief Checks if the given bus voltage is under the UVLO.
   *
   */
  static bool is_UVLO(float voltage);

private:
  /**
   * @brief Turn on/off the 3V3 rail
   *
   * @param enabled true for enable, false for disable
   * @return true if the rail was put in (or was already in) the requested
   * state, false if the request was refused (e.g. estop not armed). Note:
   * critical errors hang on critical_panic() instead of returning.
   */
  static bool set_3_3V(bool enabled);

  /**
   * @brief Turn on/off the 5V rail
   *
   * @param enabled true for enable, false for disable
   * @return true if the rail was put in (or was already in) the requested
   * state, false if the request was refused (e.g. estop not armed). Note:
   * critical errors hang on critical_panic() instead of returning.
   */
  static bool set_5V(bool enabled);

  /**
   * @brief Turn on/off the 12V rail
   *
   * @param enabled true for enable, false for disable
   * @return true if the rail was put in (or was already in) the requested
   * state, false if the request was refused (e.g. estop not armed). Note:
   * critical errors hang on critical_panic() instead of returning.
   */
  static bool set_12V(bool enabled);

  /**
   * @brief Turn on/off the VBATT rail
   *
   * @param enabled true for enable, false for disable
   * @return true if the rail was put in (or was already in) the requested
   * state, false if the request was refused (e.g. estop not armed). Note:
   * critical errors hang on critical_panic() instead of returning.
   */
  static bool set_VBATT(bool enabled);

  /* Whether the VBATT rail is on. If not on, doesn't allow the other rails to
   * turn on*/
  static bool _VBATT_enabled;

  /* Whether the 12V rail is on. Used as the 12V rail has a startup sequence*/
  static bool _12V_enabled;
};