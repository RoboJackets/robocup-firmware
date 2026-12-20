# RoboJackets RoboCup - Control

Main Control Board firmware for managing all robot subsystems. See `/docs` for the hardware reference manuals and STM32CubeMX pin-out reports.

## Development environment / Setup Guide

- **MCU:** STM32H723ZGT6
- **Configuration/code generation:** STM32CubeMX (`control.ioc`)
- **Firmware package used for initial generation:** STM32Cube FW_H7 **V1.13.0**
- **Build system:** CMake + Ninja, targeting Arm GNU Toolchain (`arm-none-eabi-gcc`)
- **Editor:** Visual Studio Code, with ST's STM32CubeIDE/STM32 tooling extension
- **Programming:** STM32CubeProgrammer over USB DFU; optional external ST-LINK over SWD

> Follow this short video guide for setting up a new STM project: [Get started with STM32Cube for VS Code](https://www.youtube.com/watch?v=aWMni01XGeI&t=112s).

### What you should install
- **STM32CubeProgrammer** ([Download Link](https://www.st.com/en/development-tools/stm32cubeprog.html#get-software))
   - For uploading your firmware onto the board.
- **STM32CubeMX** ([Download Link](https://www.st.com/en/development-tools/stm32cubemx.html))
   - For setting up pin configurations, clock frequencies, communication speeds, and middleware. Super helpful for finding pin conflicts or if the STM chip you have chosen has everything you need. 
   - Generates all the annoying pin configuration code in firmware for you.
   - We are using just STM32CubeMX, not STM32CubeMX2  
   - Please use **the guide linked above** if you want more information about setting your STM chip for firmware development.
- **STM32CubeIDE for Visual Studio Code** ([Download Link](https://marketplace.visualstudio.com/items?itemName=stmicroelectronics.stm32-vscode-extension))
   - VSCode Extension that allows us to compile STM firmware binaries right on VSCode.
   - Make sure you install the bundle, not just the Core, Debugger, etc.

![](/docs/img/STM32_VSCode.png)

### Clone and build

1. Install CMake, Ninja, an Arm embedded GCC toolchain, and the ST tools/extensions above. The team should use compatible toolchain and Cube firmware-package versions when regenerating the project.
> [!TIP]
> You should be prompted to install CMake, Ninja, and embedded GCC when opening your first project.

> [!WARNING]
> If you want the STM32 VSCode Extension to detect your project, make sure the `CMakeLists.txt` file is in the root of your VSCode workspace.

```bash
git clone https://github.com/RoboJackets/robocup-firmware.git
git submodule update --init --recursive
cd robocup-firmware/control

# Available presets are listed in CMakePresets.json.
cmake --list-presets
cmake --preset Debug
cmake --build build/Debug
```

3. When the STM32 VSCode extension is done loading with your project, you will see a "build" button on the bottom left. This is used to compile your code and output an ELF (compiled binary) `build/Debug/control.elf`.

![](/docs/img/Build_Button.png)
<p style="text-align: center;">
   Successful build: <code>exit code 0</code>; the ELF is written to <code>build/Debug</code>.
</p>

> [!Tip]
> The .elf is a binary file that contains ARM Cortex-M7 firmware; it must be programmed onto the STM32. A successful build is not proof that the firmware works on hardware.

## Programming over USB-C (DFU)

1. Hold **BOOT0**, press and release **RESET**, then release **BOOT0** to enter the STM32 ROM DFU bootloader.
2. Confirm your computer sees the DFU device. Windows should check Device Manager. On Linux:

   ```bash
   lsusb -d 0483:df11
   dfu-util -l -d 0483:df11
   ```

3. Open **STM32CubeProgrammer**, change the connection interface from **ST-LINK** to **USB**, and connect to the detected DFU port.
![](/docs/img/Cube_Programmer_Menu.png)
> [!NOTE]
> The STM will not show up as a connectable device unless it is in bootmode. Select the port dropdown to select the USB port.

4. Under **Erasing & Programming**, select the built `.elf`, enable **Verify programming**, and start programming. Confirm the log reports **Download verified successfully**.
![](/docs/img/Cube_Programmer_Program.png)

5. Disconnect from CubeProgrammer and press RESET (maybe a few times) to boot the application on the STM board.

> [!TIP]
> The DFU bootloader is **not** the USB serial monitor. The application must boot and enumerate its own CDC interface.

### USB serial monitor

Now use your favorite serial monitor tool set to 115200 baude and you should see the STM outputting to the serial monitor with your new firmware!
![](/docs/img/Serial_Monitor.png)

### Where to Write Code

Almost all user code should be linked in some way through `/Core/Src/control.cpp` as to be able to use C++ functionality, and any driver functionality should be stored to separated folders in `/Core/Lib`. Refer to the STM specific caveats below for common pitfalls:

#### STM Code Environment

#### Caveat #1: You can only write code in defined `USER CODE` sections (of pregened files)
There are explicit sections in the code where you can actually write code in the `Core/Src` folder (which is where pretty much all your code will be written). Wherever you see a ``/* USER CODE BEGIN ...*/``, you can write code up until you see a ``/* USER CODE END ... */``. Each user code section is for specific types of code (includes, private variables, hardware interrupt handlers, etc.). Look through `main.c` to find where you should put your code.
![](/docs/img/USER_CODE_EX.png)

> [!WARNING]
> If you write code outside these sections, the compiler either yell at you or silently overwrite your code. If you generate new project code via STM32CubeMX, you *will* get your code replaced if not in user sections.

> [!WARNING]
> Do NOT delete the generated `/* USER CODE BEGIN ... */` and ``/* USER CODE END ...*/`` comments! The STM toolchain (compiler, STM32CubeMX, etc.) uses these comments to distinguish what is user code and what is pre-generated code.

#### Caveat #2: Pretty much only use the Debug preset

When you first open the project, the STM32 VSCode extension will ask if you development in "Release
or "Debug" mode. Almost always select Debug mode, even if it is intended for deployed firmware.

#### Caveat #3: You will have to configure the CMake files yourself

Make sure to link any new libraries or code files into `CMakeLists.txt`.

The general process for adding a new library is:

- add "add_subdirectory(Core/Lib/*libname*)" with the others
- add *libname* to target_link_libraries

The general process for adding a new `.c` file is:

- add file to "target_sources"


## Hardware
The **ControlBoard2027 (C4L2)** uses an **STM32H723ZGT6 (Arm Cortex-M7)** and interfaces with a separate **RadioBoard2027** containing an **ESP32-C5-WROOM-1U-N8R8**. The radio is intended to provide 2.4/5 GHz Wi-Fi through ESP-Hosted over SPI; ESP-Hosted integration has not yet been verified.
The board uses a **25 MHz HSE crystal**, with the CPU/SYSCLK running at 240 MHz, AHB/AXI at 120 MHz, APB1–4 at 60 MHz, and USB/SDMMC2/SPI1–3 kernel clocks at 48 MHz. SPI6 uses the 25 MHz HSE directly. Firmware uses STM32 HAL, C/C++, and FreeRTOS with the CMSIS-RTOS v2 interface.
The pin assignments below follow the STM32CubeMX pinout report ([control.pdf](docs/control.pdf)) and the corresponding [control.ioc](control.ioc) configuration.

| Interface | STM32 pins | Signal labels | Hardware / purpose |
| --- | --- | --- | --- |
| USB_OTG_HS | `PA11`, `PA12` | D−, D+ | USB-C DFU and CDC serial |
| SPI1 | `PB3`, `PB4`, `PB5` | SCK, MISO, MOSI | ESP32-C5 radio bus |
| | `PG15` | `ESP_SPI_CS` | Radio chip select |
| | `PB7` | `ESP_HANDSHAKE` | ESP ready for SPI transaction |
| | `PB6` | `ESP_DATA_READY` | ESP has pending data for STM32 |
| | `PE1` | `ESP_RST` | Active-low radio reset |
| SPI2 | `PB13`, `PB14`, `PB15` | SCK, MISO, MOSI | Rear motor bus |
| | `PB12`, `PD8` | `MOTOR1_SPI_CS`, `MOTOR2_SPI_CS` | Rear motor chip selects |
| SPI3 | `PC10`, `PC11`, `PC12` | SCK, MISO, MOSI | Front motor and dribbler bus |
| | `PD0`, `PD2`, `PD1` | `MOTOR0_SPI_CS`, `MOTOR3_SPI_CS`, `DRIBBLER_SPI_CS` | Front motor and dribbler chip selects |
| SPI6 (TX only) | `PA5`, `PA7` | SCK, MOSI | Five RGB/DotStar SK9822 LEDs |
| I2C1 | `PB8`, `PB9` | SCL, SDA | Kicker board |
| I2C2 | `PF1`, `PF0` | SCL, SDA | Two expansion connectors |
| I2C3 | `PA8`, `PC9` | SCL, SDA | SH1106 128×64 OLED (`0x3C`) |
| I2C4 | `PD12`, `PD13` | SCL, SDA | LSM6DSV32X IMU (`0x6A`) |
| | `PF2`, `PF3` | `GYRO_EXTI`, `ACCEL_EXTI` | Gyroscope and accelerometer interrupts |
| SDMMC2 | `PG9`–`PG12`, `PD6`, `PD7` | D0–D3, CK, CMD | microSD 4-bit interface |
| | `PD5` | `SD_DET` | Active-low card detection |
| USART10 | `PE3`, `PE2` | `PWR_UART_TX`, `PWR_UART_RX` | Powerboard communication |
| USART6 | `PC6`, `PC7` | `DEBUG_UART_TX`, `DEBUG_UART_RX` | Debug UART |
| User buttons | `PD11`, `PD14`, `PD15` | `USER_EXTI0`–`USER_EXTI2` | Three active-low user buttons |
| Robot ID DIP | `PE7`–`PE10`, `PE14`, `PE15` | `DIP0`–`DIP5` | Six active-low Robot ID bits |
| Power-source sense | `PE5`, `PE4`, `PA9` | `PWR_SRC_5V`, `PWR_SRC_3V3`, `VBUS_SENSE` | 5 V, 3.3 V and USB supply status |
| SWD | `PA13`, `PA14`, `NRST` | SWDIO, SWCLK, RESET | External debugger/programmer |
| HSE oscillator | `PH0`, `PH1` | OSC_IN, OSC_OUT | 25 MHz external crystal |

## Firmware and hardware notes
- **Application architecture:** `control_init()` in `Core/Src/control.cpp` is called from `MX_FREERTOS_Init()` before the scheduler starts. Implement application tasks and subsystem drivers in separate source files rather than placing application logic directly in the generated `main.c`.
- **FreeRTOS:** The project uses FreeRTOS V10.6.2 with CMSIS-RTOS v2, preemptive scheduling, a 1 kHz scheduler tick, and a 64 KB heap using `heap_4`. Both static and dynamic allocation are supported. The generated `defaultTask` deletes itself because application tasks are created through `control_init()`. Use `vTaskDelay()` or `vTaskDelayUntil()` instead of busy-waiting. Native FreeRTOS `xTaskCreate()` stack sizes are specified in words, whereas CMSIS-RTOS v2 stack sizes are specified in bytes.
- **Interrupt priorities:** `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` is set to 5. Interrupts calling FreeRTOS `FromISR` functions must have a numerical NVIC priority of 5 or greater. Keep interrupt handlers short and defer substantial processing to tasks.
- **Peripheral initialization:** Only GPIO, SPI1 and SPI6 are automatically initialized in `main.c`. Other peripheral initialization calls are deferred. Each subsystem must initialize its required peripherals before accessing them.
- **USB printing:** The library in `Core/Lib/usb_print` redirects standard `printf()` output to USB CDC using a FreeRTOS stream buffer and mutex. `USB_Print_Init()` initializes the printing infrastructure, and `TaskUSB` handles transmission. Output may be dropped before the scheduler starts or when the transmit buffer is full. Do not call `printf()` from interrupt handlers.
- **SPI:** SPI1 operates at 3 MHz, SPI2 and SPI3 at 6 MHz, and SPI6 at 3.125 MHz. Protect shared SPI buses against concurrent transactions from multiple tasks.
- **I2C:** I2C1, I2C3 and I2C4 are configured for 400 kHz Fast Mode. I2C2 is configured for 100 kHz Standard Mode. Protect shared I2C buses against concurrent access from multiple tasks.
- **GPIO safety:** All SPI chip selects must initialize high (inactive). The radio reset output is open-drain and initially released; do not actively drive it high.
- **Radio:** ESP-Hosted integration remains unverified. Use the compact RadioBoard2027 connector pinout rather than the older prototype pinout.
- **OLED:** The SH1106 requires a compatible driver that accounts for its page addressing and 132-column display RAM. SSD1306 drivers are not directly interchangeable.
- **IMU:** The expected `WHO_AM_I` value is `0x70` at register `0x0F`.
- **SD card:** FatFs is configured with a user-defined disk interface. The current `user_diskio.c` is a generated placeholder, and `get_fattime()` returns zero. A functional disk driver and timestamp implementation are required. Missing cards and filesystem failures must be nonfatal. Serialize filesystem access between tasks unless FatFs reentrancy is explicitly configured.
- **Robot ID:** Invert the GPIO readings so that a switch in the ON position represents a logical `1`. DIP0 is the least significant bit and DIP5 is the most significant bit.
- **User buttons:** Implement software debouncing and use ISR-safe task notifications or queues to forward button events to application tasks.
- **LEDs:** Keep the LED chain within the 100 mA current budget. Limit individual RGB channel values to *100 out of 255* and adjust global brightness accordingly.
- **Voltage scaling:** The STM32 uses its internal LDO in VOS2 mode, which supports the configured 240 MHz CPU frequency. When modifying the clock tree, ensure voltage scaling and flash wait states satisfy the STM32H723 operating limits.
- **Floating-point operations:** `FreeRTOSConfig.h` currently sets `configENABLE_FPU` to `0`. Verify floating-point context handling before implementing floating-point control or estimation tasks.
- **Code generation:** Preserve custom code inside STM32CubeMX `USER CODE` sections or separate source files. Integrate custom libraries through CMake. Verify peripheral initialization, GPIO startup states, interrupt priorities, clock settings and middleware configuration after regeneration. The project uses STM32CubeMX 6.19.0 and STM32Cube FW_H7 V1.13.1.
