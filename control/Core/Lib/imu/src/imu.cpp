#include "imu.hpp"

// Precomputed scalers to convert raw gyroscope data to rad/s
static float g_fs_to_sclaer(IMUGFS gfs) {
    switch (gfs) {
        case IMUGFS::FS1:
            return 0.0000763582f;
        case IMUGFS::FS2:
            return 0.000152716f;
        case IMUGFS::FS3:
            return 0.000305433f;
        case IMUGFS::FS4:
            return 0.000610865f;
        case IMUGFS::FS5:
            return 0.00122173f;
        case IMUGFS::FS6:
            return 0.00244346f;
    }
    return 0.0f;
}

// Precomputed scalers to convert raw accelerometer data to m/s^2
static float a_fs_to_scaler(IMUAFS afs) {
    switch (afs) {
        case IMUAFS::FS1:
            return 0.00119641f;
        case IMUAFS::FS2:
            return 0.00239282f;
        case IMUAFS::FS3:
            return 0.00478565f;
        case IMUAFS::FS4:
            return 0.00957129f;
    }
    return 0.0f;
}

// Converts 2's compliment LE IMU data to int16_t
static int16_t s16(uint8_t* p) {
    return (int16_t)((uint16_t)p[1] << 8 | p[0]);
}

IMU::IMU(I2C_HandleTypeDef* i2c_bus, uint8_t address) :
    _i2c(i2c_bus), _addr(address) {}

int IMU::begin(IMUGFS gyro_fs, IMUGOPMode gyro_mode, IMUGODR gyro_odr, IMUAFS acc_fs, IMUAOPMode acc_mode, IMUAODR acc_odr) {
    // Check connection
    uint8_t who_am_i;
    if (IMU::read_reg(IMU_REG_WHO_AM_I, &who_am_i) != 0 || who_am_i != IMU_WHO_AM_I) return -1;

    // Shut down sensors
    if (IMU::write_reg(IMU_REG_CTRL1, 0x00) != 0) return -1;
    if (IMU::write_reg(IMU_REG_CTRL2, 0x00) != 0) return -1;
    // Boot IMU
    if (IMU::write_reg(IMU_REG_CTRL3, IMU_BOOT) != 0) return -1;
    // Set fullscales
    if (IMU::write_reg(IMU_REG_CTRL6, (uint8_t)gyro_fs) != 0) return -1;
    if (IMU::write_reg(IMU_REG_CTRL8, (uint8_t)acc_fs | 0x04) != 0) return -1;
    // Set mode and ODR
    if (IMU::write_reg(IMU_REG_CTRL2, (uint8_t)gyro_mode | (uint8_t)gyro_odr) != 0) return -1;
    if (IMU::write_reg(IMU_REG_CTRL1, (uint8_t)acc_mode | (uint8_t)acc_odr) != 0) return -1;
    
    _g_scaler = g_fs_to_sclaer(gyro_fs);
    _a_scaler = a_fs_to_scaler(acc_fs);
    return 0;
}

int IMU::get_gyro(imu_gyro_t* g) {
    uint8_t raw[6];
    if (HAL_I2C_Mem_Read(_i2c, _addr, IMU_REG_GX_L, I2C_MEMADD_SIZE_8BIT, raw, sizeof(raw), IMU_I2C_TIMEOUT_MS) != HAL_OK) return -1;

    g->x = s16(&raw[0]) * _g_scaler;
    g->y = s16(&raw[2]) * _g_scaler;
    g->z = s16(&raw[4]) * _g_scaler;

    return 0;
}

int IMU::get_acc(imu_acc_t* a) {
    uint8_t raw[6];
    if (HAL_I2C_Mem_Read(_i2c, _addr, IMU_REG_AX_L, I2C_MEMADD_SIZE_8BIT, raw, sizeof(raw), IMU_I2C_TIMEOUT_MS) != HAL_OK) return -1;

    a->x = s16(&raw[0]) * _a_scaler;
    a->y = s16(&raw[2]) * _a_scaler;
    a->z = s16(&raw[4]) * _a_scaler;

    return 0;
}

int IMU::get_temp(float* t) {
    uint8_t raw[2];
    if (HAL_I2C_Mem_Read(_i2c, _addr, IMU_REG_TEMP_L, I2C_MEMADD_SIZE_8BIT, raw, sizeof(raw), IMU_I2C_TIMEOUT_MS) != HAL_OK) return -1;

    *t = s16(&raw[0]) / 256.0 + 25.0;
    return 0;
}

int IMU::enable_shock_int(float threshold_g) {
    int ths = (int)(threshold_g / 0.125f);
    if (ths < 1) ths = 1;
    if (ths > 63) ths = 63;

    // 125 mg per LSB; 0x04 keeps the default inactivity ODR
    if (write_reg(IMU_REG_INACTIVITY_DUR, 0x44) != 0) return -1;
    if (write_reg(IMU_REG_WAKE_UP_THS, (uint8_t)ths) != 0) return -1;
    if (write_reg(IMU_REG_WAKE_UP_DUR, 0x00) != 0) return -1; // no minimum duration
    if (write_reg(IMU_REG_TAP_CFG0, 0x01) != 0) return -1; // latch the interrupt
    if (write_reg(IMU_REG_MD1_CFG, 0x20) != 0) return -1; // wake-up -> INT1
    if (write_reg(IMU_REG_FUNCTIONS_ENABLE, 0x80) != 0) return -1; // enable interrupts
    return 0;
}

int IMU::read_shock(uint8_t* axes) {
    uint8_t src;
    if (read_reg(IMU_REG_WAKE_UP_SRC, &src) != 0) return -1; // also clears the latch
    *axes = (src & 0x08) ? (src & 0x07) : 0;
    return 0;
}

int IMU::write_reg(uint8_t reg, uint8_t data) {
    if (HAL_I2C_Mem_Write(_i2c, _addr, reg, I2C_MEMADD_SIZE_8BIT, &data, sizeof(data), IMU_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}

int IMU::read_reg(uint8_t reg, uint8_t* data) {
    if (HAL_I2C_Mem_Read(_i2c, _addr, reg, I2C_MEMADD_SIZE_8BIT, data, sizeof(*data), IMU_I2C_TIMEOUT_MS) != HAL_OK) return -1;
    return 0;
}