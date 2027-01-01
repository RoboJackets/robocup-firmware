set -e
cube cmake --build build/Debug --
arm-none-eabi-objcopy -O binary build/Debug/motor.elf build/Debug/motor.bin
st-flash --reset write build/Debug/motor.bin 0x08000000