#include "hardware.h"
#include "constants.h"
#include "drivers/ina226.h"
#include "drivers/lm75.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include <stdio.h>

/**
 * @brief Sleep while kicking hardware watchdog
 *
 * @param ms ms to sleep
 */
static void panic_sleep(int32_t ms) {
  while (ms > 0) {
    watchdog_update();
    sleep_ms(1);
    ms -= 1;
  }
}

void critical_panic(const char *msg) {
  // flash SOS on IND_SYSTEM and print msg before every SOS
  static constexpr int32_t delay_unit = 75;

  // tell the other core to start its shutdown sequence. The FIFO is
  // write-exclusive to this core, so the writable check guarantees the
  // push won't block forever if the other core is unresponsive
  if (multicore_fifo_wready()) {
    multicore_fifo_push_blocking(static_cast<uint32_t>(SHUTDOWN));
  }

  while (true) {

    printf("%s\n", msg);

    // S
    for (int16_t i = 0; i < 3; i++) {
      gpio_put(IND_SYSTEM_PIN, true);
      panic_sleep(delay_unit);
      gpio_put(IND_SYSTEM_PIN, false);
      panic_sleep(delay_unit);
    }

    // O
    for (int16_t i = 0; i < 3; i++) {
      gpio_put(IND_SYSTEM_PIN, true);
      panic_sleep(delay_unit * 2);
      gpio_put(IND_SYSTEM_PIN, false);
      panic_sleep(delay_unit * 2);
    }

    // S
    for (int16_t i = 0; i < 3; i++) {
      gpio_put(IND_SYSTEM_PIN, true);
      panic_sleep(delay_unit);
      gpio_put(IND_SYSTEM_PIN, false);
      panic_sleep(delay_unit);
    }

    panic_sleep(delay_unit * 2);
  }
}

static void hardware_gpio_init() {

  // Indicators (rail enables)
  gpio_init(IND_VBATT_PIN);
  gpio_set_dir(IND_VBATT_PIN, GPIO_OUT);
  gpio_put(IND_VBATT_PIN, false);
  gpio_init(IND_12V_PIN);
  gpio_set_dir(IND_12V_PIN, GPIO_OUT);
  gpio_put(IND_12V_PIN, false);
  gpio_init(IND_5V_PIN);
  gpio_set_dir(IND_5V_PIN, GPIO_OUT);
  gpio_put(IND_5V_PIN, false);
  gpio_init(IND_3_3V_PIN);
  gpio_set_dir(IND_3_3V_PIN, GPIO_OUT);
  gpio_put(IND_3_3V_PIN, false);

  // Indicators (system)
  gpio_init(IND_SYSTEM_PIN);
  gpio_set_dir(IND_SYSTEM_PIN, GPIO_OUT);
  gpio_put(IND_SYSTEM_PIN, false);
  gpio_init(IND_ESTOP_PIN);
  gpio_set_dir(IND_ESTOP_PIN, GPIO_OUT);
  gpio_put(IND_ESTOP_PIN, false);

  // Indicators (cooling system)
  gpio_init(IND_OVERTEMP_PIN);
  gpio_set_dir(IND_OVERTEMP_PIN, GPIO_OUT);
  gpio_put(IND_OVERTEMP_PIN, false);
  gpio_init(IND_COOL_CH1_PIN);
  gpio_set_dir(IND_COOL_CH1_PIN, GPIO_OUT);
  gpio_put(IND_COOL_CH1_PIN, false);
  gpio_init(IND_COOL_CH2_PIN);
  gpio_set_dir(IND_COOL_CH2_PIN, GPIO_OUT);
  gpio_put(IND_COOL_CH2_PIN, false);

  // Rail enables
  gpio_init(EN_VBATT_PIN);
  gpio_set_dir(EN_VBATT_PIN, GPIO_OUT);
  gpio_put(EN_VBATT_PIN, false);
  gpio_init(EN_12V_PIN);
  gpio_set_dir(EN_12V_PIN, GPIO_OUT);
  gpio_put(EN_12V_PIN, false);
  gpio_init(EN_5V_PIN);
  gpio_set_dir(EN_5V_PIN, GPIO_OUT);
  gpio_put(EN_5V_PIN, false);
  gpio_init(EN_3_3V_PIN);
  gpio_set_dir(EN_3_3V_PIN, GPIO_OUT);
  gpio_put(EN_3_3V_PIN, false);

  // Rail OK lines
  // no internal pulls: the PG lines are open-drain with external pull-ups,
  // so the MCU must present a plain high-impedance input
  gpio_init(OK_VBATT_PIN);
  gpio_set_dir(OK_VBATT_PIN, GPIO_IN);
  gpio_disable_pulls(OK_VBATT_PIN);
  gpio_init(OK_12V_PIN);
  gpio_set_dir(OK_12V_PIN, GPIO_IN);
  gpio_disable_pulls(OK_12V_PIN);

  // Interrupt lines
  // no internal pulls: the INT lines are open-drain with external pull-ups,
  // so the MCU must present a plain high-impedance input
  gpio_init(INT_CURRENT_PIN);
  gpio_set_dir(INT_CURRENT_PIN, GPIO_IN);
  gpio_disable_pulls(INT_CURRENT_PIN);

  // Switches
  // no internal pulls: all switches have external pull-downs (100k) and are
  // active high
  gpio_init(SW_POWER_PIN);
  gpio_set_dir(SW_POWER_PIN, GPIO_IN);
  gpio_disable_pulls(SW_POWER_PIN);
  gpio_init(SW_ESTOP_PIN);
  gpio_set_dir(SW_ESTOP_PIN, GPIO_IN);
  gpio_disable_pulls(SW_ESTOP_PIN);

  // Battery balance leads (BATT_CELL0-4) are ADC pins, configured in
  // hardware_adc_init
}

static void hardware_adc_init() {
  // Battery balance leads
  adc_gpio_init(BATT_CELL0_PIN);
  adc_gpio_init(BATT_CELL1_PIN);
  adc_gpio_init(BATT_CELL2_PIN);
  adc_gpio_init(BATT_CELL3_PIN);
  adc_gpio_init(BATT_CELL4_PIN);

  // enable the ADC hardware
  adc_init();
}

static void hardware_i2c_init() {
  // I2C0 (temperature sense), 400 kHz. External pull-ups on SCL/SDA
  i2c_init(I2C_TEMP, 400 * 1000);
  gpio_set_function(I2C0_SCL_PIN, GPIO_FUNC_I2C);
  gpio_set_function(I2C0_SDA_PIN, GPIO_FUNC_I2C);

  // I2C1 (current sense), 400 kHz. External pull-ups on SCL/SDA
  i2c_init(I2C_CURRENT, 400 * 1000);
  gpio_set_function(I2C1_SCL_PIN, GPIO_FUNC_I2C);
  gpio_set_function(I2C1_SDA_PIN, GPIO_FUNC_I2C);
}

static void hardware_uart_init() {
  // UART0 (to control board), 115200 8N1
  uart_init(UART_COMMAND, 115200);
  gpio_set_function(UART0_TX_PIN, UART_FUNCSEL_NUM(UART_COMMAND, UART0_TX_PIN));
  gpio_set_function(UART0_RX_PIN, UART_FUNCSEL_NUM(UART_COMMAND, UART0_RX_PIN));
}

static void hardware_sensors_init() {
  // Is the LM75 there?
  if (!LM75::detect()) {
    critical_panic("Cannot find LM75!");
  }

  // Is the INA226 there?
  if (!INA226::detect()) {
    critical_panic("Cannot find INA226!");
  }

  // try configuring the INA226
  if (!INA226::set_calibration(CURRENT_SHUNT_OHM, CURRENT_MAX_VALUE)) {
    critical_panic("INA226 calibration write failed!");
  }

  // Configure the current/vbus sense to run faster so we can catch faults
  // faster
  struct INA226::Config config = {.avg = INA226::Avg::Avg1,
                                  .vsh_ct = INA226::ConvTime::Us204,
                                  .vbus_ct = INA226::ConvTime::Us204,
                                  .mode = INA226::Mode::ShuntBusContinuous};

  // without the fast conversion settings, UVLO detection would be slower
  // than the brownout window, so a failed write is unrecoverable
  if (!INA226::set_config(config)) {
    critical_panic("INA226 config write failed!");
  }
}

void hardware_init() {
  // initialize all GPIOs
  hardware_gpio_init();

  // initialize ADC (battery balance leads)
  hardware_adc_init();

  // initialize I2C (temperature and current sense)
  hardware_i2c_init();

  // initialize UART (to control board)
  hardware_uart_init();

  // initialize sensor drivers
  hardware_sensors_init();
}