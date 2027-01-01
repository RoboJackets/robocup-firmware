#include "control.hpp"
#include "main.h"
#include <stdio.h>
#include <string.h>
#include "spi.h"
#include "gpio.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "usb_print.h"
#include "motors.hpp"
#include "kicker.hpp"
#include "motion.hpp"
#include "imu.hpp"
#include "display.hpp"
#include "leds.hpp"
#include "speaker.hpp"

#include "types.hpp"
#include "config.hpp"

SemaphoreHandle_t status_lock;
SemaphoreHandle_t command_lock;

// TBD by radio
bool alive = true;
static robot_command_t command;
static robot_status_t status;

SemaphoreHandle_t spi2_lock;
SemaphoreHandle_t spi3_lock;

static MotionControl motion_controller = MotionControl();

static MotorController motors[5] = {
    MotorController(&hspi3, spi3_lock, MOTOR0_SPI_CS_Pin, MOTOR0_SPI_CS_GPIO_Port),
    MotorController(&hspi2, spi2_lock, MOTOR1_SPI_CS_Pin, MOTOR1_SPI_CS_GPIO_Port),
    MotorController(&hspi2, spi2_lock, MOTOR2_SPI_CS_Pin, MOTOR2_SPI_CS_GPIO_Port),
    MotorController(&hspi3, spi3_lock, MOTOR3_SPI_CS_Pin, MOTOR3_SPI_CS_GPIO_Port),
    MotorController(&hspi3, spi3_lock, DRIBBLER_SPI_CS_Pin, DRIBBLER_SPI_CS_GPIO_Port),
};

static Kicker kicker(&hi2c1, KICKER_I2C_ADDRESS << 1);

static IMU imu(&hi2c4, IMU_DEFAULT_ADDRESS << 1);
volatile bool imu_shock = false;

static Speaker speaker(&hi2c2, SPK_I2C_ADDRESS << 1);

static struct btn_t {
    volatile bool pressed = false;
    uint32_t last_pressed = 0;
} btn0, btn1, btn2;

static Display display;
static LEDs leds(&hspi6);

// Button ISR
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    uint32_t t = HAL_GetTick();
    if (GPIO_Pin == USER_EXTI0_Pin && t - btn0.last_pressed > BUTTON_DEBOUNCE_MS) {
        btn0.pressed = true;
        btn0.last_pressed = t;
    }
    if (GPIO_Pin == USER_EXTI1_Pin && t - btn1.last_pressed > BUTTON_DEBOUNCE_MS) {
        btn1.pressed = true;
        btn1.last_pressed = t;
    }
    if (GPIO_Pin == USER_EXTI2_Pin && t - btn2.last_pressed > BUTTON_DEBOUNCE_MS) {
        btn2.pressed = true;
        btn2.last_pressed = t;
    }
}

// Demo count test
static void TaskTEST(void* pvParameters) {
    uint32_t count = 0;
    for (;;) {
        printf("Count: %lu\n", count++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void TaskSpeaker(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(SPEAKER_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    uint8_t curr_vol = 15;

    while (speaker.begin() != 0) {
        printf("[SPEAKER] Awaiting speaker startup\n");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    speaker.set_volume(curr_vol);

    for (;;) {

        if (imu_shock) {
            imu_shock = false;
            uint16_t hit_track = (rand() % 6) + 30;
            speaker.play_track(hit_track);
        }

        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

static void TaskStatus(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(STATUS_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    printf("[STATUS] Team: %s | ID: %d\n", team_to_str(status.team), status.id);

    while (imu.begin(IMUGFS::FS1, IMUGOPMode::HP, IMUGODR::ODR3, IMUAFS::FS3, IMUAOPMode::HP, IMUAODR::ODR9) != 0) {
        printf("[STATUS] IMU failed to initialize\n");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    // IMU power-on time
    vTaskDelay(pdMS_TO_TICKS(50));
    imu.enable_shock_int(2.0f);
    printf("[STATUS] IMU successfully initialized\n");

    static imu_gyro_t g;
    static imu_acc_t a;
    static float t;
    static uint32_t last_shock = HAL_GetTick();

    for (;;) {
        if (imu.get_gyro(&g) != 0) {
            printf("[STATUS] IMU error\n");
        } else {
            printf("[STATUS] GX: %.2f GY: %.2f GZ: %.2f (rad/s)\n", g.x, g.y, g.z);
        }

        if (imu.get_acc(&a) != 0) {
            printf("[STATUS] IMU error\n");
        } else {
            printf("[STATUS] AX: %.2f AY: %.2f AZ: %.2f (m/s^2)\n", a.x, a.y, a.z);
        }

        if (imu.get_temp(&t) != 0) {
            printf("[STATUS] IMU error\n");
        } else {
            printf("[STATUS] Temp: %.2f (C)\n", t);
        }

        uint8_t axis = 0;
        if (imu.read_shock(&axis) == 0 && axis) {
            printf("[STATUS] Shock Detected!\n");
            imu_shock = true;
            last_shock = HAL_GetTick();
        } else if (HAL_GetTick() - last_shock > IMU_SHOCK_TIMEOUT_MS) {
            imu_shock = false;
        }
        
        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

static void TaskDisplay(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(DISPLAY_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    display.begin();
    leds.begin();
    
    display.test();
    leds.write(status.team, status.id);
    for (;;) {
        if (btn0.pressed) {
            btn0.pressed = false;
            display.prev_window();
            printf("[DISPLAY] Button 0 pressed\n");
        }
        if (btn1.pressed) {
            btn1.pressed = false;
            printf("[DISPLAY] Button 1 pressed\n");
        }
        if (btn2.pressed) {
            btn2.pressed = false;
            display.next_window();
            printf("[DISPLAY] Button 2 pressed\n");
        }

        xSemaphoreTake(status_lock, portMAX_DELAY);
        display.update_info(status);
        xSemaphoreGive(status_lock);

        display.clear_buffer();
        display.draw_header();
        display.draw_window();
        display.send_buffer();
        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

static void TaskMotion(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(MOTION_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();
    
    spi2_lock = xSemaphoreCreateMutex();
    spi3_lock = xSemaphoreCreateMutex();

    while (1) {
        uint8_t motor_errors = 0;
        for (size_t i = 0; i < 5; i++) {
            if (motors[i].begin() != 0) motor_errors |= (1 << i);
        }
        if (motor_errors == 0) break;
        // Report errors
        xSemaphoreTake(status_lock, portMAX_DELAY);
        status.motor_errors = motor_errors;
        xSemaphoreGive(status_lock);
        printf("[MOTION] Motors failed to initialize: %0x\n", motor_errors);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    printf("[MOTION] Motors successfully initialized\n");

    for (;;) {
        xSemaphoreTake(command_lock, portMAX_DELAY);
        robot_command_t cmd = command;
        xSemaphoreGive(command_lock);


        Vector3f body_velocities {
            cmd.body_x / VELOCITY_SCALE_FACTOR,
            cmd.body_y / VELOCITY_SCALE_FACTOR,
            cmd.body_w / VELOCITY_SCALE_FACTOR
        };
        Vector4i wheel_velocities = motion_controller.body_to_wheels(body_velocities);
        int8_t dribbler_velocity = cmd.dribbler_speed;

        uint8_t motor_errors = 0;
        if (motors[0].send_command(wheel_velocities(0)) != 0) motor_errors |= (1 << 0);
        if (motors[1].send_command(wheel_velocities(1)) != 0) motor_errors |= (1 << 1);
        if (motors[2].send_command(wheel_velocities(2)) != 0) motor_errors |= (1 << 2);
        if (motors[3].send_command(wheel_velocities(3)) != 0) motor_errors |= (1 << 3);
        if (motors[4].send_command(dribbler_velocity) != 0) motor_errors |= (1 << 4);

        xSemaphoreTake(status_lock, portMAX_DELAY);
        status.motor_errors = motor_errors;
        xSemaphoreGive(status_lock);

        printf("[MOTION] Body Velocities: (%.3f, %.3f, %.3f)\n", body_velocities(0), body_velocities(1), body_velocities(2));
        printf("[MOTION] Wheel Velocities: (%d, %d, %d, %d)\n", wheel_velocities(0), wheel_velocities(1), wheel_velocities(2), wheel_velocities(3));
        printf("[MOTION] Dribbler Velocity: %d\n", dribbler_velocity);
        printf("[MOTION] Read Velocities: (%ld, %ld, %ld, %ld, %ld)\n", motors[0].status.velocity, motors[1].status.velocity, motors[2].status.velocity, motors[3].status.velocity, motors[4].status.velocity);
        
        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

static void TaskKicker(void* pvParameters) {
    const TickType_t xFrequency = pdMS_TO_TICKS(KICKER_TASK_FREQUENCY_MS);
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (kicker.begin() != 0) {
        printf("[KICKER] Kicker failed to initialize\n");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    printf("[KICKER] Kicker successfully initialized\n");

    static kicker_command_t kcmd;
    static kicker_status_t kstatus;

    for (;;) {
        memset((uint8_t*)&kcmd, 0, sizeof(kcmd));
        memset((uint8_t*)&kstatus, 0, sizeof(kstatus));

        xSemaphoreTake(command_lock, portMAX_DELAY);
        robot_command_t cmd = command;
        xSemaphoreGive(command_lock);

        kcmd.sm = cmd.sm;
        kcmd.tm = cmd.tm;
        kcmd.kick_str = cmd.kick_str;
        kcmd.charge = (alive ? ChargeAllowed::Allowed : ChargeAllowed::StandDown);

        bool healthy = true;
        if (kicker.send_command(kcmd) != 0) healthy = false;
        if (kicker.get_status(&kstatus) != 0) healthy = false;
        if (kstatus.error != KickerError::None) healthy = false;

        xSemaphoreTake(status_lock, portMAX_DELAY);
        status.bs = kstatus.bs;
        status.kick_healthy = healthy;
        status.kick_status = (cmd.tm != TriggerMode::Disabled);
        xSemaphoreGive(status_lock);

        display.update_info(kstatus);

        printf("[KICKER] Voltage: %d | Ball sensed?: %d | Error: %0x\n", kstatus.voltage, (uint8_t)kstatus.bs, (uint8_t)kstatus.error);
        xTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

extern "C" void control_init(void) {
    /* USB Initialization */
    USB_Print_Init();
    xTaskCreate(TaskUSB, "TaskUSB", 512, NULL, tskIDLE_PRIORITY + 0, NULL);
    /* End USB Intialization */

    /* Status Initialization */
    // Init access mutexes
    status_lock = xSemaphoreCreateMutex();
    command_lock = xSemaphoreCreateMutex();
    // Clear statuses
    memset((uint8_t*)&command, 0, sizeof(command));
    memset((uint8_t*)&status, 0, sizeof(status));
    // Read DIP switch
    status.team = (HAL_GPIO_ReadPin(DIP5_GPIO_Port, DIP5_Pin) ? Team::Yellow : Team::Blue);
    status.id = (HAL_GPIO_ReadPin(DIP0_GPIO_Port, DIP0_Pin) << 0 |
                 HAL_GPIO_ReadPin(DIP1_GPIO_Port, DIP1_Pin) << 1 |
                 HAL_GPIO_ReadPin(DIP2_GPIO_Port, DIP2_Pin) << 2 |
                 HAL_GPIO_ReadPin(DIP3_GPIO_Port, DIP3_Pin) << 3 |
                 HAL_GPIO_ReadPin(DIP4_GPIO_Port, DIP4_Pin) << 4);
    
    MX_I2C4_Init();
    xTaskCreate(TaskStatus, "TaskStatus", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    /* End Status Initialization */

    /* Motion Initialization */
    MX_SPI2_Init();
    MX_SPI3_Init();
    xTaskCreate(TaskMotion, "TaskMotion", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    /* End Motion Initialization */

    /* Kicker Initialization */
    MX_I2C1_Init();
    xTaskCreate(TaskKicker, "TaskKicker", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
    /* End Kicker Initialization */

    /* Display Initialization */
    xTaskCreate(TaskDisplay, "TaskDisplay", 512, NULL, tskIDLE_PRIORITY + 1, NULL);
    /* End Display Initialization */

    /* Speaker Initialization */
    MX_I2C2_Init();
    xTaskCreate(TaskSpeaker, "TaskSpeaker", 512, NULL, tskIDLE_PRIORITY + 1, NULL);
    /* End Speaker Initialization */

    // Temp demo task
    xTaskCreate(TaskTEST, "TaskTEST", 512, NULL, tskIDLE_PRIORITY + 0, NULL);
}