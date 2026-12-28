#include "kicker.hpp"

// Lock protecting ADC accesses
SemaphoreHandle_t adc_lock;

TaskHandle_t kick_task = NULL;
TaskHandle_t err_task = NULL;

// HV value from 500ms ago
volatile uint8_t hv_old = 0;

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

struct btn_t {
    volatile bool pressed = false;
    uint32_t last_pressed = 0;
} chg_btn, chp_btn, kck_btn;

// Button ISR
void __isr gpio_callback(uint gpio, uint32_t events) {
    uint32_t t = to_ms_since_boot(get_absolute_time());
    if (gpio == PIN_CHG_BTN && (events & GPIO_IRQ_EDGE_RISE)) {
        if (t - chg_btn.last_pressed > BTN_DEBOUNCE_MS) {
            chg_btn.last_pressed = t;
            chg_btn.pressed = true;
        }
    }
    if (gpio == PIN_CHP_BTN && (events & GPIO_IRQ_EDGE_RISE)) {
        if (t - chp_btn.last_pressed > BTN_DEBOUNCE_MS) {
            chp_btn.last_pressed = t;
            chp_btn.pressed = true;
        }
    }
    if (gpio == PIN_KCK_BTN && (events & GPIO_IRQ_EDGE_RISE)) {
        if (t - kck_btn.last_pressed > BTN_DEBOUNCE_MS) {
            kck_btn.last_pressed = t;
            kck_btn.pressed = true;
        }
    }
}

// Button read task
void TaskBTN(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(BTN_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;) {
        if (chg_btn.pressed) {
            chg_btn.pressed = false;
            #if DEBUG
            printf("[BTN] Charge BTN pressed\n");
            #endif
            context.mem[(uint8_t)KickerReg::Watchdog] = WATCHDOG_OVERRIDE;
            if (context.mem[(uint8_t)KickerReg::ChargeAllowed] == (uint8_t)ChargeAllowed::Allowed) {
                context.mem[(uint8_t)KickerReg::ChargeAllowed] = (uint8_t)ChargeAllowed::StandDown;
            } else {
                context.mem[(uint8_t)KickerReg::ChargeAllowed] = (uint8_t)ChargeAllowed::Allowed;
            }
        }
        if (chp_btn.pressed) {
            chp_btn.pressed = false;
            #if DEBUG
            printf("[BTN] Chip BTN pressed\n");
            #endif
            context.mem[(uint8_t)KickerReg::Watchdog] = WATCHDOG_OVERRIDE;
            context.mem[(uint8_t)KickerReg::ShootMode] = (uint8_t)ShootMode::Chip;
            context.mem[(uint8_t)KickerReg::KickStrength] = MAX_KICK_STR;
            context.mem[(uint8_t)KickerReg::TriggerMode] = (uint8_t)TriggerMode::Immediate;
        }
        if (kck_btn.pressed) {
            kck_btn.pressed = false;
            #if DEBUG
            printf("[BTN] Kick BTN pressed\n");
            #endif
            context.mem[(uint8_t)KickerReg::Watchdog] = WATCHDOG_OVERRIDE;
            context.mem[(uint8_t)KickerReg::ShootMode] = (uint8_t)ShootMode::Kick;
            context.mem[(uint8_t)KickerReg::KickStrength] = MAX_KICK_STR;
            context.mem[(uint8_t)KickerReg::TriggerMode] = (uint8_t)TriggerMode::Immediate;
        }
        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

// Breakbeam read task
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
        vTaskDelay(pdMS_TO_TICKS(2));

        int16_t bb_on = read_bb();
        gpio_put(PIN_BB_TRIG, 0);
        // vTaskDelay(pdMS_TO_TICKS(8));

        int16_t raw_bb_diff = abs(bb_off - bb_on);
        bb_diff = (bb_primed ? ((255 - KALPHA_BB) * bb_diff + KALPHA_BB * raw_bb_diff) / 255 : raw_bb_diff);
        bb_primed = true;

        if (bb_diff < BB_THRESHOLD) {
            gpio_put(PIN_BB_LED, 0);
            context.mem[(uint8_t)KickerReg::BallSensed] = (uint8_t)BallSense::Triggered;
            #if DEBUG
            printf("[BB] Triggered!\n");
            #endif
        } else {
            gpio_put(PIN_BB_LED, 1);
            context.mem[(uint8_t)KickerReg::BallSensed] = (uint8_t)BallSense::None;
        }

        if (!bb_blockage_check && to_ms_since_boot(get_absolute_time()) - startup > BB_BLOCKAGE_CHECK_MS) {
            if (E_BB_BLOCKAGE && context.mem[(uint8_t)KickerReg::BallSensed] == (uint8_t)BallSense::Triggered) {
                error_handler(KickerError::BreakbeamBlockage);
            }
            bb_blockage_check = true;
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

// HV read task
void TaskHV(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(HV_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    uint16_t hv;
    bool hv_primed = false;

    static uint16_t hv_hist[20];
    static uint8_t hist_idx = 0;

    for (;;) {
        float hv_raw = read_hv() * HV_CONVERSION;
        hv = (hv_primed ? ((255 - KALPHA_HV) * hv + KALPHA_HV * (uint16_t)hv_raw) / 255 : (uint16_t)hv_raw);
        if (!hv_primed) {
            for (size_t i = 0; i < 20; i++) hv_hist[i] = hv;
            hv_old = hv;
        } else {
            hv_old = hv_hist[hist_idx];
            hv_hist[hist_idx] = hv;
        }
        hist_idx = (hist_idx + 1) % 20;
        
        hv_primed = true;
        context.mem[(uint8_t)KickerReg::Voltage] = hv;

        uint8_t pattern = 0;
        pattern |= hv > HV_MIN;
        pattern |= (hv > HV_MAX / 4) << 1;
        pattern |= (hv > HV_MAX / 2) << 2;
        pattern |= (hv > 3 * HV_MAX / 4) << 3;
        pattern |= (hv > HV_MAX - HV_MIN) << 4;
        if (context.mem[(uint8_t)KickerReg::Error] == (uint8_t)KickerError::None) hv_led_out(pattern);

        #if DEBUG
        printf("[HV] Cap Voltage: %d\n", hv); 
        #endif

        // Error checking
        if (E_OVER_VOLTAGE && hv > HV_OVERVOLT) {
            if (E_MAJOR_OVER_VOLTAGE && hv > HV_OVEROVERVOLT) {
                error_handler(KickerError::MajorOverVoltage);
            } else {
                error_handler(KickerError::OverVoltage);
            }
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

// Watchdog monitor task
void TaskWD(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(WD_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    uint32_t wdt = to_ms_since_boot(get_absolute_time());
    for (;;) {
        uint32_t t = to_ms_since_boot(get_absolute_time());
        if (context.mem[(uint8_t)KickerReg::Restart] != 0) {
            printf("[WD] REBOOTING\n");
            watchdog_reboot(0, 0, 0);
            while(1) tight_loop_contents();
        }
        if (context.mem[(uint8_t)KickerReg::Watchdog] == KICKER_WHO_AM_I) {
            wdt = t;
            context.mem[(uint8_t)KickerReg::Watchdog] = 0;
        }
        // Internal override set by button to disable watchdog for a time
        if (context.mem[(uint8_t)KickerReg::Watchdog] == WATCHDOG_OVERRIDE) {
            context.mem[(uint8_t)KickerReg::Watchdog] = 0;
            vTaskDelay(pdMS_TO_TICKS(WATCHDOG_OVERRIDE_TIME_MS));
            xLastWakeTime = xTaskGetTickCount();
            continue;
        }

        // Disable charging and kicking on watchdog timeout
        if (t - wdt > WATCHDOG_TIMEOUT_MS) {
            context.mem[(uint8_t)KickerReg::ChargeAllowed] = (uint8_t)ChargeAllowed::StandDown;
            context.mem[(uint8_t)KickerReg::TriggerMode] = (uint8_t)TriggerMode::Disabled;

            #if DEBUG
            printf("[WD] Watchdog tiggered\n");
            #endif
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

// Charge and Kick manager
void TaskKicker(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(Kicker_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    bool charging = false;
    uint32_t last_charge = to_ms_since_boot(get_absolute_time());
    uint32_t charge_start = to_ms_since_boot(get_absolute_time());
    uint32_t last_kick = to_ms_since_boot(get_absolute_time());

    kicker_command_t last{};

    for (;;) {
        uint32_t t = to_ms_since_boot(get_absolute_time());

        kicker_command_t raw, cmd;
        // Ensure complete message received
        taskENTER_CRITICAL();
        memcpy(&raw, context.mem + (uint8_t)KICKER_REG_COMMAND, sizeof(raw));
        taskEXIT_CRITICAL();

        if (raw._num1 == raw._num2) {
            cmd = raw;
            #if DEBUG
            if (cmd._num1 == last._num1) {
                printf("[KICKER] Continuing last command\n");
            } else {
                printf("[KICKER] New command\n");
            }
            #endif
            last = raw;
        } else {
            #if DEBUG
            printf("[KICKER] Command incomplete\n");
            #endif
            cmd = last;
            cmd.tm = TriggerMode::Disabled;
            cmd.charge = raw.charge;
        }

        kicker_status_t ks;
        memcpy(&ks, context.mem + (uint8_t)KICKER_REG_STATUS, sizeof(ks));

        bool charge_allowed = cmd.charge == ChargeAllowed::Allowed;
        bool bs = ks.bs == BallSense::Triggered;

        // Check for valid kick
        if (cmd.tm != TriggerMode::Disabled && t - last_kick > KICK_COOLDOWN_MS) {
            // Disable charging when about to kick (Can still charge if awaiting breakbeam)
            if (charging && !(cmd.tm == TriggerMode::Breakbeam && !bs)) {
                charging = false;
                last_charge = t;
                gpio_put(PIN_CHARGE_EN, 0);
                #if DEBUG
                printf("[KICKER] Stopping charge\n");
                #endif
                sleep_ms(1);
            }
            if (cmd.tm == TriggerMode::Immediate) {
                if (charging) {
                    error_handler(KickerError::ChargeKickOverlap);
                }
                uint8_t v1 = read_hv() * HV_CONVERSION;
                kick(cmd.kick_str, cmd.sm);
                uint8_t v2 = read_hv() * HV_CONVERSION;
                if (E_NO_DISCHARGE && v1 > 10 && cmd.kick_str > 1 && v1 - v2 < MIN_VOLT_DROP) {
                    error_handler(KickerError::NoDischarge);
                }
                last_kick = t;
            } else if (cmd.tm == TriggerMode::Breakbeam && bs) {
                if (charging) {
                    error_handler(KickerError::ChargeKickOverlap);
                }
                uint8_t v1 = read_hv() * HV_CONVERSION;
                kick(cmd.kick_str, cmd.sm);
                uint8_t v2 = read_hv() * HV_CONVERSION;
                if (E_NO_DISCHARGE && v1 > 10 && cmd.kick_str > 1 && v1 - v2 < MIN_VOLT_DROP) {
                    error_handler(KickerError::NoDischarge);
                }
                last_kick = t;
            }
        }

        // Charge when allowed, needed, and safe
        if (!charging && charge_allowed && ks.voltage < HV_MAX - HV_MIN && t - last_charge > KICK_COOLDOWN_MS && t - last_kick > KICK_COOLDOWN_MS) {
            taskENTER_CRITICAL();
            if (DISABLE_ERRORS || context.mem[(uint8_t)KickerReg::Error] == (uint8_t)KickerError::None) {
                charging = true;
                charge_start = t;
                gpio_put(PIN_DCHG_DISABLE, 1);
                gpio_put(PIN_CHARGE_EN, 1);
                #if DEBUG
                printf("[KICKER] Starting charge\n");
                #endif
            } else {
                #if DEBUG
                printf("[KICKER Error detected canceling charge!\n");
                #endif
            }
            taskEXIT_CRITICAL();
        } else if (charging && (ks.voltage >= HV_MAX || !charge_allowed)) {
            charging = false;
            last_charge = t;
            gpio_put(PIN_CHARGE_EN, 0);
            #if DEBUG
            printf("[KICKER] Stopping charge\n");
            #endif
        }

        // Drive GP LEDs
        uint8_t pattern = 0;
        if (cmd.tm != TriggerMode::Disabled) {
            if (cmd.sm == ShootMode::Chip) {
                pattern |= 0b010;
            } else {
                pattern |= 0b100;
            }
        }
        if (charging) {
            pattern |= 0b001;
        }
        gp_led_out(pattern);

        // Error Checking
        if (E_CHARGE_TIMEOUT && charging && t - charge_start > CHARGE_TIMEOUT_MS) {
            error_handler(KickerError::ChargeTimeout);
        }

        if (E_NO_CHARGE && charging && t - charge_start > NO_CHARGE_TIMEOUT_MS && ks.voltage < 170 && (int16_t)ks.voltage - (int16_t)hv_old < 2) {
            error_handler(KickerError::NoCharge);
        }

        if (E_CONTINUOUS_CHARGING && !charging && t - last_charge > CONT_CHARGE_TIMEOUT_MS && t - last_kick > (CONT_CHARGE_TIMEOUT_MS * 2) && (int16_t)ks.voltage - (int16_t)hv_old > 2) {
            error_handler(KickerError::ContinuousCharging);
        }

        if (E_CONTINUOUS_DISCHARGING && t - last_kick > CONT_DCHG_TIMEOUT_MS && (int16_t)hv_old - (int16_t)ks.voltage > 3) {
            error_handler(KickerError::ContinuousDischarge);
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
    // Error occured stop
    vTaskDelete(NULL);
}

// Unrecoverable error handler, does nothing till error occurs
void TaskERR(void* pvParameters) {
    static uint16_t blink_rate = 500;

    // Await error
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    // Kill self on error
    hard_shutdown();

    for (;;) {
        KickerError err = static_cast<KickerError>(context.mem[(uint8_t)KickerReg::Error]);
        printf("[ERROR] KICKER ERROR: %0x\n", (uint8_t)err);
        if (err == KickerError::MajorOverVoltage) {
            suicide_protocol();
            blink_rate = 200;
            printf("I DON'T WANT TO DIE\n");
        }
        hv_led_out((uint8_t)err);
        vTaskDelay(pdMS_TO_TICKS(blink_rate));
        hv_led_out(0);
        vTaskDelay(pdMS_TO_TICKS(blink_rate));
    }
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
    context.mem[(uint8_t)KickerReg::WhoAmI] = KICKER_WHO_AM_I;
    kicker_status_t status;
    status.voltage = 0;
    status.bs = BallSense::None;
    status.error = KickerError::None;
    memcpy(context.mem + (uint8_t)KICKER_REG_STATUS, &status, sizeof(status));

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

    gpio_set_irq_enabled_with_callback(PIN_CHG_BTN, GPIO_IRQ_EDGE_RISE, true, gpio_callback);
    gpio_set_irq_enabled(PIN_CHP_BTN, GPIO_IRQ_EDGE_RISE, true);
    gpio_set_irq_enabled(PIN_KCK_BTN, GPIO_IRQ_EDGE_RISE, true);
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
    xTaskCreateAffinitySet(TaskBTN, "TaskBTN", 1024, NULL, 1, 2, NULL);
    xTaskCreateAffinitySet(TaskWD, "TaskWD", 512, NULL, 1, 2, NULL);
    xTaskCreateAffinitySet(TaskKicker, "TaskKicker", 1024, NULL, 1, 1, &kick_task);
    xTaskCreate(TaskERR, "TaskERR", 512, NULL, 3, &err_task);

    vTaskStartScheduler();

    while (true) tight_loop_contents();
}

// Performs a kick and clears the kick request
void kick(uint8_t str, ShootMode sm) {
    // Allow dischage
    gpio_put(PIN_DCHG_DISABLE, 0);
    if (str > MAX_KICK_STR) str = MAX_KICK_STR;
    uint32_t kick_time = (MAX_KICK_TIME_US * str * str) / 225;

    #if DEBUG
    printf("[KICKER] KICKING!!!!!\n");
    #endif

    taskENTER_CRITICAL();
    if (sm == ShootMode::Chip) {
        gpio_put(PIN_CHIP_TRIG, 1);
    } else {
        gpio_put(PIN_KICK_TRIG, 1);
    }
    busy_wait_us(kick_time);
    gpio_put(PIN_CHIP_TRIG, 0);
    gpio_put(PIN_KICK_TRIG, 0);
    gpio_put(PIN_DCHG_DISABLE, 1);
    taskEXIT_CRITICAL();

    // Clear kick command
    context.mem[(uint8_t)KickerReg::TriggerMode] = (uint8_t)TriggerMode::Disabled;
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

// Semi-safe shutdown to be called if an error occurs
void hard_shutdown() {
    xSemaphoreTake(adc_lock, portMAX_DELAY);
    vTaskDelete(kick_task);
    xSemaphoreGive(adc_lock);

    gpio_put(PIN_BB_TRIG, 0);
    gpio_put(PIN_BB_LED, 1);
    gpio_put(PIN_CHARGE_EN, 0);
    gpio_put(PIN_DCHG_DISABLE, 0);
    sleep_ms(CHARGE_COOLDOWN_MS);
    gpio_put(PIN_KICK_TRIG, 1);
    busy_wait_us(MAX_KICK_TIME_US);
    gpio_put(PIN_KICK_TRIG, 0);
    sleep_ms(KICK_COOLDOWN_MS);
    gpio_put(PIN_DCHG_DISABLE, 1);
}

// Unsafe shutdown in event over major over-voltage event
// WILL DESTROY THE BOARD
void suicide_protocol() {
    gpio_put(PIN_BB_TRIG, 0);
    gpio_put(PIN_BB_LED, 1);
    gpio_put(PIN_CHARGE_EN, 0);
    gpio_put(PIN_DCHG_DISABLE, 0);
    gpio_put(PIN_KICK_TRIG, 1);
    gpio_put(PIN_CHIP_TRIG, 1);
}

// Call to trigger TaskERR and shutdown
void error_handler(KickerError err) {
    if (DISABLE_ERRORS || err == KickerError::None) return;
    const uint8_t reg = (uint8_t)KickerReg::Error;

    taskENTER_CRITICAL();
    uint8_t cur = context.mem[reg];
    bool changed = cur == (uint8_t)KickerError::None || (err == KickerError::MajorOverVoltage && cur != (uint8_t)err);
    if (changed) {
        context.mem[reg] = (uint8_t)err;
        gpio_put(PIN_CHARGE_EN, 0);
    }
    taskEXIT_CRITICAL();

    if (changed) xTaskNotifyGive(err_task);
    // The kicker must never carry on past a fault
    if (xTaskGetCurrentTaskHandle() == kick_task) vTaskSuspend(NULL);
}