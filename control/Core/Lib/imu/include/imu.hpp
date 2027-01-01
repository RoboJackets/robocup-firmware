#pragma once

#include <stdint.h>
#include "i2c.h"

#define IMU_DEFAULT_ADDRESS 0x6A
// Timeout to use for SPI communications
#define IMU_I2C_TIMEOUT_MS 50

#define IMU_REG_INT1_CTRL 0x0D
#define IMU_REG_INT2_CTRL 0x0E
#define IMU_REG_WHO_AM_I 0x0F
#define IMU_REG_CTRL1 0x10
#define IMU_REG_CTRL2 0x11
#define IMU_REG_CTRL3 0x12
#define IMU_REG_CTRL4 0x13
#define IMU_REG_CTRL5 0x14
#define IMU_REG_CTRL6 0x15
#define IMU_REG_CTRL7 0x16
#define IMU_REG_CTRL8 0x17
#define IMU_REG_CTRL9 0x18
#define IMU_REG_CTRL10 0x19
#define IMU_REG_TEMP_L 0x20
#define IMU_REG_TEMP_H 0x21
#define IMU_REG_GX_L 0x22
#define IMU_REG_GX_H 0x23
#define IMU_REG_GY_L 0x24
#define IMU_REG_GY_H 0x25
#define IMU_REG_GZ_L 0x26
#define IMU_REG_GZ_H 0x27
#define IMU_REG_AX_L 0x28
#define IMU_REG_AX_H 0x29
#define IMU_REG_AY_L 0x2A
#define IMU_REG_AY_H 0x2B
#define IMU_REG_AZ_L 0x2C
#define IMU_REG_AZ_H 0x2D
#define IMU_REG_WAKE_UP_SRC 0x45
#define IMU_REG_FUNCTIONS_ENABLE 0x50
#define IMU_REG_INACTIVITY_DUR 0x54
#define IMU_REG_TAP_CFG0 0x56
#define IMU_REG_WAKE_UP_THS 0x5B
#define IMU_REG_WAKE_UP_DUR 0x5C
#define IMU_REG_MD1_CFG 0x5E


#define IMU_INT1_CNT_BDR (1 << 6)
#define IMU_INT1_FIFO_FULL (1 << 5)
#define IMU_INT1_FIFO_OVR (1 << 4)
#define IMU_INT1_FIFO_TH (1 << 3)
#define IMU_INT1_DRDY_G (1 << 1)
#define IMU_INT1_DRDY_XL (1 << 0)

#define IMU_INT2_EMB_FUNC_ENDOP (1 << 7)
#define IMU_INT2_CNT_BDR (1 << 6)
#define IMU_INT2_FIFO_FULL (1 << 5)
#define IMU_INT2_FIFO_OVR (1 << 4)
#define IMU_INT2_FIFO_TH (1 << 3)
#define IMU_INT2_DRDY_G_EIS (1 << 2)
#define IMU_INT2_DRDY_G (1 << 1)
#define IMU_INT2_DRDY_XL (1 << 0)

// Expected value from WHO_AM_I reg
#define IMU_WHO_AM_I 0x70
// Write to CTRL3 to boot device
#define IMU_BOOT 0x44

// IMU Accelerometer Operation Mode
enum class IMUAOPMode : uint8_t {
    HP = 0b0000000, // High preformance mode
    HA = 0b0010000, // High accuracy ODR mode
    ODRT = 0b0110000, // ODR-triggered mode
    LP1 = 0b1000000, // Low-power mode 1 (2 mean)
    LP2 = 0b1010000, // Low-power mode 2 (4 mean)
    LP3 = 0b1100000, // Low-power mode 3 (8 mean)
    NORM = 0b1110000, // Normal mode
};

// IMU Accelerometer ODR Select
enum class IMUAODR : uint8_t {
    PD = 0b0000, // Power Down
    ODR1 = 0b0001, // 1.875Hz (low-power mode)
    ODR2 = 0b0010, // 7.5Hz (high-preformance, normal mode)
    ODR3 = 0b0011, // 15Hz (low-power, high-preformance, normal mode)
    ODR4 = 0b0100, // 30Hz (low-power, high-preformance, normal mode)
    ODR5 = 0b0101, // 60Hz (low-power, high-preformance, normal mode)
    ODR6 = 0b0110, // 120Hz (low-power, high-preformance, normal mode)
    ODR7 = 0b0111, // 240Hz (low-power, high-preformance, normal mode)
    ODR8 = 0b1000, // 480Hz (high-preformance, normal mode)
    ODR9 = 0b1001, // 960Hz (high-preformance, normal mode)
    ODR10 = 0b1010, // 1.92kHz (high-preformance, normal mode)
    ODR11 = 0b1011, // 3.84kHz (high-preformance mode)
    ODR12 = 0b1100, // 7.68kHz (high-preformance mode)
};

// IMU Gryroscope Operation Mode
enum class IMUGOPMode : uint8_t {
    HP = 0b0000000, // High preformance mode
    HA = 0b0010000, // High accuracy ODR mode
    ODRT = 0b0110000, // ODR-triggered mode
    SLP = 0b1000000, // Sleep mode
    LP = 0b1010000, // Low-power mode
};

// IMU Gyroscope ODR Select
enum class IMUGODR : uint8_t {
    PD = 0b0000, // Power Down
    ODR1 = 0b0010, // 7.5Hz (low-power, high-preformance)
    ODR2 = 0b0011, // 15Hz (low-power, high-preformance)
    ODR3 = 0b0100, // 30Hz (low-power, high-preformance)
    ODR4 = 0b0101, // 60Hz (low-power, high-preformance)
    ODR5 = 0b0110, // 120Hz (low-power, high-preformance)
    ODR6 = 0b0111, // 240Hz (low-power, high-preformance)
    ODR7 = 0b1000, // 480Hz (high-preformance)
    ODR8 = 0b1001, // 960Hz (high-preformance)
    ODR9 = 0b1010, // 1.92kHz (high-preformance)
    ODR10 = 0b1011, // 3.84kHz (high-preformance mode)
    ODR11 = 0b1100, // 7.68kHz (high-preformance mode)
};

// Gyroscope full-scale select
enum class IMUGFS : uint8_t {
    FS1 = 0b0000, // +/-125dps
    FS2 = 0b0001, // +/-250dps
    FS3 = 0b0010, // +/-500dps
    FS4 = 0b0011, // +/-1000dps
    FS5 = 0b0100, // +/-2000dps
    FS6 = 0b1100, // +/-4000dps
};

// // Gyroscope low-pass filter bandwitch select
// enum class IMUGBW : uint8_t {
//     LPF1 = 0b0000000,
//     LPF2 = 0b0010000,
//     LPF3 = 0b0100000,
//     LPF4 = 0b0110000,
//     LPF5 = 0b1000000,
//     LPF6 = 0b1010000,
//     LPF7 = 0b1100000,
//     LPF8 = 0b1110000,
// };

// Accelerometer full-scale select
enum class IMUAFS : uint8_t {
    FS1 = 0b00, // +/-4G
    FS2 = 0b01, // +/-8G
    FS3 = 0b10, // +/-16G
    FS4 = 0b11, // +/-32G
};

// Information packet for gyroscopic readings
struct imu_gyro_t {
    // Gyro X value (rad/s)
    float x;
    // Gyro Y value (rad/s)
    float y;
    // Gyro Z value (rad/s)
    float z;
};

// Information packet for acceleration readings
struct imu_acc_t {
    // Acceleration X value (m/s^2)
    float x;
    // Acceleration Y value (m/s^2)
    float y;
    // Acceleration Z value (m/s^2)
    float z;
};

class IMU {
public:
    /**
     * Constructor of an IMU object
     * 
     * @param i2c_bus I2C bus to use
     * @param address I2C address to use
     * 
     * @note per STM conventions addresses must be (addr << 1)
     */
    IMU(I2C_HandleTypeDef* i2c_bus, uint8_t address);

    /**
     * Initializes the IMU
     * 
     * @param gyro_fs gyroscope full-scaler
     * @param gyro_mode gyroscope mode
     * @param gyro_odr gyroscope sample rate
     * @param acc_fs accelerometer full-scaler
     * @param acc_mode accelerometer mode
     * @param acc_odr accelerometer sample rate
     * 
     * @return 0 on success, -1 on failure
     */
    int begin(IMUGFS gyro_fs, IMUGOPMode gyro_mode, IMUGODR gyro_odr, IMUAFS acc_fs, IMUAOPMode acc_mode, IMUAODR acc_odr);
    
    /**
     * Fills g with gyroscope readings (rad/s)
     * 
     * @param g data packet to fill
     * 
     * @return 0 on success, -1 on failure
     */
    int get_gyro(imu_gyro_t* g);

    /**
     * Fills a with accelerometer readings (m/s^2)
     * 
     * @param a data packet to fill
     * 
     * @return 0 on success, -1 on failure
     */
    int get_acc(imu_acc_t* a);

    /**
     * Fills t with temperature reading (°C)
     * 
     * @param t data packet to fill
     * 
     * @return 0 on success, -1 on failure
     */
    int get_temp(float* t);

    /**
     * Enables an interrupt to be triggered on shock
     * 
     * @param trig_g gyro reading to trigger on (0.125 - 7.875 g)
     * 
     * @return 0 on success, -1 on failure
     */
    int enable_shock_int(float trig_g);

    /**
     * Reads and clears the shock interrupt
     * 
     * @param axes shock direction (X=4, Y=2, Z=1, 0=no shock)
     * 
     * @return 0 on success, -1 on failure
     */
    int read_shock(uint8_t* axes);
private:
    int write_reg(uint8_t reg, uint8_t data);
    int read_reg(uint8_t reg, uint8_t* data);

    I2C_HandleTypeDef* _i2c;
    uint8_t _addr = IMU_DEFAULT_ADDRESS;
    float _g_scaler = 0.0f;
    float _a_scaler = 0.0f;
};