#include <stdio.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/i2c_slave.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/adc.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "kicker.hpp"
#include "config.hpp"
#include "pins.hpp"
#include "i2c_kicker.hpp"

SemaphoreHandle_t adc_lock;

// I2C register information
struct i2c_mem_t {
    uint8_t mem[I2C_MEM_SIZE];
    uint16_t mem_address;
    bool mem_address_written;
} context;

// I2C Slave ISR
void __isr i2c_slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event) {
    switch (event) {
        case I2C_SLAVE_RECEIVE: // Master has written data to the Pico
            if (!context.mem_address_written) {
                // First byte sets the target register/memory address
                context.mem_address = i2c_read_byte_raw(i2c) % I2C_MEM_SIZE;
                context.mem_address_written = true;
            } else {
                // Subsequent bytes write into memory and auto-increment
                context.mem[context.mem_address] = i2c_read_byte_raw(i2c);
                context.mem_address = (context.mem_address + 1) % I2C_MEM_SIZE;
            }
            break;

        case I2C_SLAVE_REQUEST: // Master is requesting data from the Pico
            i2c_write_byte_raw(i2c, context.mem[context.mem_address]);
            context.mem_address = (context.mem_address + 1) % I2C_MEM_SIZE;
            break;

        case I2C_SLAVE_FINISH: // Master sent a STOP or repeated START condition
            context.mem_address_written = false;
            break;

        default:
            break;
    }
}

void TaskBB(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(BB_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    int16_t bb_diff = 0;
    bool bb_primed = false;

    // Blockage error checking
    uint32_t startup = to_ms_since_boot(get_absolute_time());
    bool bb_blockage_check = false;

    for (;;) {
        int16_t bb_off = read_bb();
        gpio_put(PIN_BB_TRIG, 1);
        vTaskDelay(pdMS_TO_TICKS(5));

        int16_t bb_on = read_bb();
        gpio_put(PIN_BB_TRIG, 0);
        vTaskDelay(pdMS_TO_TICKS(20));

        int16_t raw_bb_diff = abs(bb_off - bb_on);
        bb_diff = (bb_primed ? ((255 - KALPHA_BB) * bb_diff + KALPHA_BB * raw_bb_diff) / 255 : raw_bb_diff);
        bb_primed = true;

        if (bb_diff < BB_THRESHOLD) {
            gpio_put(PIN_BB_LED, 0);
            context.mem[KICKER_REG_BALL_SENSED] = (uint8_t)BallSense::Triggered;
            #if DEBUG
            printf("[BB] Triggered!\n");
            #endif
        } else {
            gpio_put(PIN_BB_LED, 1);
            context.mem[KICKER_REG_BALL_SENSED] = (uint8_t)BallSense::None;
        }

        if (!bb_blockage_check && to_ms_since_boot(get_absolute_time()) - startup > BB_BLOCKAGE_CHECK_MS) {
            if (context.mem[KICKER_REG_BALL_SENSED] == (uint8_t)BallSense::Triggered) {
                context.mem[KICKER_REG_ERROR] = (uint8_t)KickerError::BreakbeamBlockage;
            }
            bb_blockage_check = true;
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }  
}

void TaskHV(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(BB_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    uint8_t hv;
    bool hv_primed = false;

    for (;;) {
        float hv_raw = read_hv() * HV_CONVERSION;
        hv = (hv_primed ? ((255 - KALPHA_HV) * hv + KALPHA_HV * (uint16_t)hv_raw) / 255 : (uint16_t)hv_raw);
        hv_primed = true;
        context.mem[KICKER_REG_VOLTAGE] = hv;

        #if DEBUG
        printf("[HV] Cap Voltage: %d\n", hv); 
        #endif
        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

void TaskKicker(void* pvParameters) {

}

void kicker_init() {
    stdio_init_all();

    /* I2C Initialization */
    gpio_init(PIN_CTRL_SDA);
    gpio_set_function(PIN_CTRL_SDA, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_CTRL_SDA);

    gpio_init(PIN_CTRL_SCL);
    gpio_set_function(PIN_CTRL_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_CTRL_SCL);

    memset(&context, 0, sizeof(context));
    context.mem[KICKER_REG_WHO_AM_I] = KICKER_WHO_AM_I;
    kicker_status_t status;
    status.voltage = 0;
    status.bs = BallSense::None;
    status.error = KickerError::None;
    memcpy(context.mem + KICKER_REG_STATUS, &status, sizeof(status));

    i2c_init(I2C_CTRL_PORT, I2C_CTRL_FREQ);
    i2c_slave_init(I2C_CTRL_PORT, KICKER_I2C_ADDRESS, &i2c_slave_handler);
    /* End I2C Initialization */

    /* Charge Sync Initialization */
    #if (CHARGE_SYNC_EN)
    gpio_set_function(PIN_CHARGE_SYNC, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(PIN_CHARGE_SYNC);
    uint channel = pwm_gpio_to_channel(PIN_CHARGE_SYNC);

    // Calculate wrap and divider for desired frequency
    uint32_t divider16 = SYS_CLK_HZ / CHARGE_SYNC_FREQ / 4096 + (SYS_CLK_HZ % (CHARGE_SYNC_FREQ * 4096) != 0);
    if (divider16 / 16 == 0) divider16 = 16;
    uint32_t wrap = SYS_CLK_HZ * 16 / divider16 / CHARGE_SYNC_FREQ- 1;

    pwm_set_clkdiv_int_frac(slice, divider16 / 16, divider16 & 0xF);
    pwm_set_wrap(slice, wrap);
    pwm_set_chan_level(slice, channel, wrap * 0.5f);
    pwm_set_enabled(slice, true);
    #else
    GPIO_OUTPUT_INIT(PIN_CHARGE_SYNC);
    gpio_put(PIN_CHARGE_SYNC, 0);
    #endif
    /* End Charge Sync Initialization */

    /* HV LED Init */
    GPIO_OUTPUT_INIT(PIN_HV0_LED);
    GPIO_OUTPUT_INIT(PIN_HV1_LED);
    GPIO_OUTPUT_INIT(PIN_HV2_LED);
    GPIO_OUTPUT_INIT(PIN_HV3_LED);
    GPIO_OUTPUT_INIT(PIN_HV4_LED);
    hv_led_out(0);
    /* End HV LED Init */

    /* GP LED Init */
    GPIO_OUTPUT_INIT(PIN_GP0_LED);
    GPIO_OUTPUT_INIT(PIN_GP1_LED);
    GPIO_OUTPUT_INIT(PIN_GP2_LED);
    gp_led_out(0);
    /* End GP LED Init */

    /* Button Init */
    GPIO_INPUT_INIT(PIN_CHG_BTN);
    GPIO_INPUT_INIT(PIN_CHP_BTN);
    GPIO_INPUT_INIT(PIN_KCK_BTN);
    /* End Button Init */

    /* Breakbeam Init */
    GPIO_OUTPUT_INIT(PIN_BB_TRIG);
    gpio_put(PIN_BB_TRIG, 0);
    GPIO_OUTPUT_INIT(PIN_BB_LED);
    gpio_put(PIN_BB_LED, 0);
    // ADC init
    adc_lock = xSemaphoreCreateMutex();
    adc_init();
    adc_gpio_init(PIN_BB_SENSE);
    /* End Breakbeam Init */

    /* Power Init */
    GPIO_OUTPUT_INIT(PIN_DCHG_DISABLE);
    gpio_put(PIN_DCHG_DISABLE, 1);
    GPIO_OUTPUT_INIT(PIN_CHARGE_EN);
    gpio_put(PIN_CHARGE_EN, 0);
    GPIO_OUTPUT_INIT(PIN_KICK_TRIG);
    GPIO_OUTPUT_INIT(PIN_CHIP_TRIG);
    adc_gpio_init(PIN_HV_SENSE);
    /* End Power Init */
}

int main() {
    kicker_init();

    xTaskCreateAffinitySet(TaskBB, "TaskBB", 1024, NULL, 1, 2, NULL);
    xTaskCreateAffinitySet(TaskHV, "TaskHV", 1024, NULL, 1, 2, NULL);
    xTaskCreateAffinitySet(TaskKicker, "TaskKicker", 1024, NULL, 1, 1, NULL);

    vTaskStartScheduler();

    while (true) tight_loop_contents();
}

// Bit pattern: 000 | MAX | HIGH | MID | LOW | MIN, 1 = ON
void hv_led_out(uint8_t pattern) {
    if (pattern & 0b1) {
        gpio_put(PIN_HV0_LED, 0);
    } else {
        gpio_put(PIN_HV0_LED, 1);
    }
    if (pattern >> 1 & 0b1) {
        gpio_put(PIN_HV1_LED, 0);
    } else {
        gpio_put(PIN_HV1_LED, 1);
    }
    if (pattern >> 2 & 0b1) {
        gpio_put(PIN_HV2_LED, 0);
    } else {
        gpio_put(PIN_HV2_LED, 1);
    }
    if (pattern >> 3 & 0b1) {
        gpio_put(PIN_HV3_LED, 0);
    } else {
        gpio_put(PIN_HV3_LED, 1);
    }
    if (pattern >> 4 & 0b1) {
        gpio_put(PIN_HV4_LED, 0);
    } else {
        gpio_put(PIN_HV4_LED, 1);
    }
}

// Bit pattern: 00000 | LED_2 | LED_1 | LED_0, 1 = ON
void gp_led_out(uint8_t pattern) {
    if (pattern & 0b1) {
        gpio_put(PIN_GP0_LED, 1);
    } else {
        gpio_put(PIN_GP0_LED, 0);
    }
    if (pattern >> 1 & 0b1) {
        gpio_put(PIN_GP1_LED, 1);
    } else {
        gpio_put(PIN_GP1_LED, 0);
    }
    if (pattern >> 2 & 0b1) {
        gpio_put(PIN_GP2_LED, 1);
    } else {
        gpio_put(PIN_GP2_LED, 0);
    }
}

// Returns breakbeam value: 0-4095
uint16_t read_bb() {
    xSemaphoreTake(adc_lock, portMAX_DELAY);
    adc_select_input(BB_ADC_CHANNEL);
    uint16_t break_val = adc_read();
    xSemaphoreGive(adc_lock);
    return break_val;
}

// Returns voltage value: 0-4095
uint16_t read_hv() {
    xSemaphoreTake(adc_lock, portMAX_DELAY);
    adc_select_input(HV_ADC_CHANNEL);
    uint16_t voltage_val = adc_read();
    xSemaphoreGive(adc_lock);
    return voltage_val;
}