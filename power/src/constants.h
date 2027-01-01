#pragma once

/* Battery Status Reader */

// Battery balance leads scaling constants
#define BATT_CELL0_DEFAULT_SCALE 1.55f
#define BATT_CELL1_DEFAULT_SCALE 3.05f
#define BATT_CELL2_DEFAULT_SCALE 4.63f
#define BATT_CELL3_DEFAULT_SCALE 6.46f
#define BATT_CELL4_DEFAULT_SCALE 7.66f

// Number of battery cells
#define BATT_NUM_CELLS 5

// State of Charge table for standard LiPo (per cell)
// Voltages in Volts, percent as a fraction (0.0 - 1.0)
// TODO: Experimentally verify this using a real battery.
// The below table was generated using data from
// https://www.sciencedirect.com/science/article/pii/S2352340923006613
#define SOC_POINTS 32
const float BATT_SOC_VOLTS[SOC_POINTS] = {
    3.30f, 3.37f,  3.425f, 3.47f,  3.535f, 3.57f,  3.60f,  3.63f,
    3.66f, 3.715f, 3.78f,  3.795f, 3.81f,  3.825f, 3.83f,  3.835f,
    3.84f, 3.845f, 3.85f,  3.86f,  3.87f,  3.885f, 3.915f, 3.955f,
    4.05f, 4.13f,  4.14f,  4.155f, 4.16f,  4.17f,  4.185f, 4.20f};
const float BATT_SOC_PERCENT[SOC_POINTS] = {
    0.00f,  0.025f, 0.036f, 0.048f, 0.073f, 0.091f, 0.111f, 0.136f,
    0.167f, 0.231f, 0.301f, 0.321f, 0.346f, 0.38f,  0.394f, 0.413f,
    0.441f, 0.488f, 0.516f, 0.552f, 0.579f, 0.613f, 0.665f, 0.722f,
    0.849f, 0.941f, 0.956f, 0.981f, 0.987f, 0.994f, 0.999f, 1.00f};

/* Current Sense */

// Size of shunt resistor
#define CURRENT_SHUNT_OHM 0.0015f // 1.5 mOhm
#define CURRENT_MAX_VALUE 40.0f   // 40 A

/* Rails configuration */

// Maximum allowed timeout between rail enable and getting the OK
// signal
#define TIMEOUT_12V_RAIL_SEC 0.010f   // 10 ms
#define TIMEOUT_VBATT_RAIL_SEC 0.030f // 30 ms

// Maximum allowed current during the startup sequence
// If this is exceeded, immediately critical_panic
#define STARTUP_MAX_CURRENT 1.500f // 1.5 A

// Maximum allowed quiscent current when the load switch is off
#define STARTUP_OFF_CURRENT 0.010f // 10 mA

// Minimum allowed voltage to start up normally
#define VBATT_UVLO 18.5f // 18.5 V

// Maximum allowed continuous current
#define CURRENT_CONT_MAX 20.0f // 20 A

// Number of consecutive samples needed to count as continuous.
#define CURRENT_CONT_SAMPLES 10

// Maximum allowed instantaneous current
#define CURRENT_INST_MAX 30.0f // 30 A

/* I2C configuration */

// Maximum time to wait for a single I2C transaction to complete
#define I2C_TIMEOUT_US 1'000 // 1 ms (>40 bytes @ 400k, plenty )

// Register write retries. Writes only happen outside the timing-critical
// measurement path, so retrying is safe; transient bus glitches self-heal
#define REG_WRITE_ATTEMPTS 3
#define REG_WRITE_RETRY_PAUSE_US 1'000 // 1 ms pause between attempts

/* Multicore FIFO messages */
enum FIFO_MESSAGE {
  PING,     // Heartbeat for the watchdog
  SHUTDOWN, // Shutdown signal. If either core receives this, they will
            // start the shutdown sequence. This should only be called on
            // critical errors
};
/* Hardware Watchdog */

#define WATCHDOG_TIMEOUT_MS 50 // 50 ms

/* User eXperience */

// Software button debounce
#define BTN_DEBOUNCE_US 200'000 // 200 ms

/* Persistent config store */

// Magic for the data block
#define CONFIG_MAGIC 0x6263706E616D6970ULL // "pimanpcb"

// How much of the top flash to put aside for the bootloader. Must be a multiple
// of 4
#define CONFIG_TOP_RESERVED_KB 4
static_assert(CONFIG_TOP_RESERVED_KB % 4 == 0,
              "Config offset must be a multiple of 4kB!");

// Size of the each (identical) config block. Must be a multiple of 4
#define CONFIG_SIZE_KB 4 // 4 kB
static_assert(CONFIG_SIZE_KB % 4 == 0,
              "Config sizes must be a multiple of 4kB!");

// How many blocks to rotate through for wear leveling
#define CONFIG_NUM_BLOCKS 4 // 4 rotating blocks
//INIT handshake
#define INIT_PERIOD_US 100000   // resend INIT every 100ms (100,000us) until answered
#define LINK_TIMEOUT_US 500000  // link is considered lost after 500ms with no ping