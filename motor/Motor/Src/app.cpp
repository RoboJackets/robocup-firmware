#include "app.hpp"
#include "adc.h"
#include "board_constants.hpp"
#include "encoder.hpp"
#include "fix32.h"
#include "i2c.h"
#include "i2c_generic.h"
#include "logger.hpp"
#include "main.h"
#include "motor.hpp"
#include "spi.h"
#include "stm32g0xx_hal.h"
#include "stm32g0xx_hal_adc.h"
#include "stm32g0xx_hal_gpio.h"
#include "stm32g0xx_hal_spi.h"
#include "stm32g0xx_hal_tim.h"
#include "stm32g0xx_hal_uart.h"
#include "temp.hpp"
#include "tim.h"
#include "usart.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "spi_motors.hpp"

/**
 * THIS IS A PLACEHOLDER FILE WHILE DRIVERS ARE WRITTEN AND TESTED!
 */

// CCW from shaft side (facing shell)
enum motor_phase_state_t phase_table_fwd[6][3] = {
    {MOTOR_PHASE_FLOAT, MOTOR_PHASE_LOW, MOTOR_PHASE_HIGH}, // 0:   C+ B-
    {MOTOR_PHASE_HIGH, MOTOR_PHASE_LOW, MOTOR_PHASE_FLOAT}, // 60:  A+ B-
    {MOTOR_PHASE_HIGH, MOTOR_PHASE_FLOAT, MOTOR_PHASE_LOW}, // 120: A+ C-
    {MOTOR_PHASE_FLOAT, MOTOR_PHASE_HIGH, MOTOR_PHASE_LOW}, // 180: B+ C-
    {MOTOR_PHASE_LOW, MOTOR_PHASE_HIGH, MOTOR_PHASE_FLOAT}, // 240: B+ A-
    {MOTOR_PHASE_LOW, MOTOR_PHASE_FLOAT, MOTOR_PHASE_HIGH}  // 300: C+ A-
};
// CW from shaft side
enum motor_phase_state_t phase_table_rev[6][3] = {
    {MOTOR_PHASE_FLOAT, MOTOR_PHASE_HIGH, MOTOR_PHASE_LOW}, // 0:   B+ C-
    {MOTOR_PHASE_LOW, MOTOR_PHASE_HIGH, MOTOR_PHASE_FLOAT}, // 60:  B+ A-
    {MOTOR_PHASE_LOW, MOTOR_PHASE_FLOAT, MOTOR_PHASE_HIGH}, // 120: C+ A-
    {MOTOR_PHASE_FLOAT, MOTOR_PHASE_LOW, MOTOR_PHASE_HIGH}, // 180: C+ B-
    {MOTOR_PHASE_HIGH, MOTOR_PHASE_LOW, MOTOR_PHASE_FLOAT}, // 240: A+ B-
    {MOTOR_PHASE_HIGH, MOTOR_PHASE_FLOAT, MOTOR_PHASE_LOW}  // 300: A+ C-
};

float clamp(float d, float min, float max) {
  const float t = d < min ? min : d;
  return t > max ? max : t;
}

static void await_uart() {
  uint8_t tmp;
  HAL_UART_Receive(&hlpuart1, &tmp, 1, 100000);
}

// ADC
struct adc_out_t {
  uint32_t current;
  uint32_t dietemp;
}; 

static volatile adc_out_t adc_out = {0, 0};

// velocity loop
static volatile int32_t velocity = 0;
static volatile int32_t velocity_setpoint = 0;

// current loop
static volatile fix32_t current = 0;
static volatile fix32_t current_setpoint = 0;
static volatile motor_direction_t command_direction = MOTOR_FWD;
static volatile fix32_t duty = 0;

static volatile motor_direction_t motor_direction = MOTOR_FWD;
static volatile bool motor_coast = true;

extern "C" void app_main(void) {
    // initialize I2C peripheral

  enum boardtype board_type = get_board_type();
  if (board_type == BOARD_TYPE_UNKNOWN) {
    log_info("Unknown board type");
  } else if (board_type == BOARD_TYPE_DRIVE_V1) {
    log_info("Drive board v1 identified!");
  } else if (board_type == BOARD_TYPE_DRIBBLER_v1) {
    log_info("Dribbler board identified!");
  }
  log_flush();
  HAL_GPIO_WritePin(FAULT_LED_GPIO_Port, FAULT_LED_Pin, GPIO_PIN_SET);

  // start the ADC DMA
  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)&adc_out, 2);

  // start TIM1 CH4
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4);

  // TIM14 is used for the motion control loop
  HAL_TIM_Base_Start_IT(&htim14);

  // TIM2 is the encoder
  HAL_TIM_Base_Start_IT(&htim2);

  // calibrate the ADC offset
  motor_adc_calibrate(adc_out.current);

  int32_t watchdog = 0;
  int32_t tick = 0;

  motor_command_t spi_command;
  motor_status_t spi_response;
  while (1) {
    temp_readings_t temps = temp_get_readings();
    // prepare response (sent during the NEXT transaction)
    spi_response.velocity = velocity;
    spi_response.velocity_setpoint = velocity_setpoint;
    spi_response.current_mA =
        fix_to_int(fix_mul(current, FIX_FROM_FLOAT(1000)));
    spi_response.current_setpoint_mA =
        fix_to_int(fix_mul(current_setpoint, FIX_FROM_FLOAT(1000)));
    spi_response.duty_m = fix_to_int(fix_mul(duty, FIX_FROM_FLOAT(1000)));
    spi_response.motor_direction = motor_direction;
    spi_response.motor_coast = motor_coast;
    spi_response.amb_temp = temps.ambient;
    spi_response.die_temp = temps.die;
    spi_response.motor_temp = temps.motor;
    spi_response.magic = MOTOR_STATUS_MAGIC;
    

    // full duplex: blocks until master clocks out 16 bytes
    HAL_StatusTypeDef st = HAL_SPI_TransmitReceive(
        &hspi1, (uint8_t *)&spi_response, (uint8_t *)&spi_command,
        sizeof(spi_command), 10);

    if (st != HAL_OK || spi_command.magic != MOTOR_COMMAND_MAGIC) {
      // bad/misaligned frame: resync the peripheral and drop it
      HAL_SPI_Abort(&hspi1);
      __HAL_RCC_SPI1_FORCE_RESET();
      __HAL_RCC_SPI1_RELEASE_RESET();
      HAL_SPI_Init(&hspi1);
      watchdog++;

      if (watchdog > 100) {
        velocity_setpoint = 0;
        motor_coast = true;
        log_info("SPI watchdog triggered, resetting motor");
        log_flush();
      } else {
        continue;
      }
    } else {
      watchdog = 0;
      // valid command
      velocity_setpoint = spi_command.velocity;
      motor_coast = false;
    }
  }
}

// 1Khz sampling loop
void TIM16_ISR() {}

static volatile float temp_res = 0.0;

// 4kHz velocity control loop
void velocity_loop() {
  static fix32_t velocity_acc = FIX_FROM_FLOAT(0.0);
  static const fix32_t velocity_kp = FIX_FROM_FLOAT(4);
  static const fix32_t velocity_kd = FIX_FROM_FLOAT(10);
  static const fix32_t velocity_ki = FIX_FROM_FLOAT(0.1);
  static const fix32_t I_MAX = FIX_FROM_FLOAT(2.0);
  static const fix32_t I_MIN = FIX_FROM_FLOAT(0.0);
  static const fix32_t V_ACC_MAX = FIX_FROM_FLOAT(2.0);
  static const fix32_t V_ACC_MIN = FIX_FROM_FLOAT(-2.0);

  static const fix32_t last_error = FIX_FROM_FLOAT(0.0);

  velocity_update();
  velocity = velocity_get();

  if (motor_coast == true) {
    velocity_acc = FIX_FROM_FLOAT(0.0);
    current_setpoint = FIX_FROM_FLOAT(0.0);
    return;
  }

  fix32_t error = fix_sub(velocity_setpoint / 8, velocity / 8);
  velocity_acc = fix_add(velocity_acc, error);

  velocity_acc = fix_clamp(velocity_acc, V_ACC_MIN, V_ACC_MAX);

  current_setpoint =
      fix_add(fix_mul(velocity_kp, error), fix_mul(velocity_ki, velocity_acc));
  current_setpoint = fix_add(current_setpoint,
                             fix_mul(velocity_kd, fix_sub(error, last_error)));

  if (current_setpoint < 0) {
    command_direction = MOTOR_REV;
  } else {
    command_direction = MOTOR_FWD;
  }

  current_setpoint = fix_abs(current_setpoint);
  current_setpoint = fix_clamp(current_setpoint, I_MIN, I_MAX);
}

// 25kHz current loop
void current_loop(fix32_t current_k) {
  static fix32_t current_acc = FIX_FROM_FLOAT(0.0);
  static const fix32_t current_kp = FIX_FROM_FLOAT(1.5);
  static const fix32_t current_kd = FIX_FROM_FLOAT(0.0);
  static const fix32_t current_ki = FIX_FROM_FLOAT(0.1);
  static const fix32_t DUTY_MAX = FIX_FROM_FLOAT(0.95);
  static const fix32_t DUTY_MIN = FIX_FROM_FLOAT(0.0);
  static const fix32_t C_ACC_MAX = FIX_FROM_FLOAT(5.0);
  static const fix32_t C_ACC_MIN = FIX_FROM_FLOAT(0.0);

  static fix32_t last_error = FIX_FROM_FLOAT(0.0);

  if (motor_coast == true) {
    current_acc = FIX_FROM_FLOAT(0.0);
    motor_set_duty_cycle_fix(FIX_FROM_FLOAT(0.0));
    return;
  }

  motor_direction = command_direction;

  fix32_t error = fix_sub(current_setpoint, current_k);
  fix32_t next_acc = fix_add(current_acc, error);

  fix32_t duty_raw = fix_add(fix_mul(current_kp, error),
                             fix_mul(current_kd, fix_sub(error, last_error)));
  duty_raw = fix_add(duty_raw, fix_mul(current_ki, current_acc));

  last_error = error;

  duty = fix_clamp(duty_raw, DUTY_MIN, DUTY_MAX);

  // anti-windup for the integrator
  current_acc = fix_clamp(next_acc, C_ACC_MIN, C_ACC_MAX);

  motor_set_duty_cycle_fix(fix_abs(duty));

  // trigger the commutation itr
  __HAL_GPIO_EXTI_GENERATE_SWIT(HALL_A_Pin);
}

// 4kHz velocity control loop
void TIM14_ISR() { velocity_loop(); }

// Called on hall edge update
void HALL_ISR() {

  motor_hall_state_t halls = get_motor_hall_state();
  int8_t index = halls_to_index(halls);

  if (motor_coast) {
    motor_set_phase_state(MOTOR_PHASE_FLOAT, MOTOR_PHASE_FLOAT,
                          MOTOR_PHASE_FLOAT);
  } else {
    enum motor_phase_state_t *motor_phases = (motor_direction == MOTOR_FWD)
                                                 ? phase_table_fwd[index]
                                                 : phase_table_rev[index];
    motor_set_phase_state(motor_phases[0], motor_phases[1], motor_phases[2]);
  }
}

// Called every time an ADC conversion is complete
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
  static bool even_tick = false;
  static uint32_t current_sum = 0;

  if (hadc->Instance == ADC1) {
    current_sum += adc_out.current;
    if (even_tick) {
      // only convert every other tick, averaging out

      current = motor_adc_to_current(current_sum / 2);
      current_sum = 0;
      current_loop(current);
    }
    even_tick = !even_tick;
  }
}