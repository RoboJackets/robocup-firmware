#!/usr/bin/env bash
# Build and flash the control firmware to the STM32H723 over USB DFU.
#
# Usage:
#   ./flash.sh              # build build/Debug and flash build/Debug/control.elf
#   ./flash.sh path/to.elf  # flash a specific ELF instead
#
# The board must already be in DFU mode:
#   1. Hold BOOT0
#   2. Press and release RESET
#   3. Release BOOT0

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build/Debug"
DFU_VID_PID="0483:df11"
FLASH_ADDR="0x08000000"   # flash base from STM32H723xG_flash.ld

ELF="${1:-${BUILD_DIR}/control.elf}"
BIN="${ELF%.elf}.bin"

# 1. Build
echo "==> Building firmware (${BUILD_DIR})"
cube-cmake --build "${BUILD_DIR}"

if [[ ! -f "${ELF}" ]]; then
    echo "error: build did not produce ${ELF}" >&2
    exit 1
fi

# 2. Convert ELF -> raw binary (dfu-util 0.11 rejects plain ELF files)
echo "==> Converting ${ELF} -> ${BIN}"
arm-none-eabi-objcopy -O binary "${ELF}" "${BIN}"

# 3. Make sure the board is in DFU mode
echo "==> Looking for DFU device ${DFU_VID_PID}"
if ! dfu-util -l -d "${DFU_VID_PID}" | grep -q "Found DFU"; then
    cat >&2 <<'EOF'
error: no DFU device found. Put the board into DFU mode:
  1. Hold BOOT0
  2. Press and release RESET
  3. Release BOOT0
Then run this script again.
EOF
    exit 1
fi

# 4. Flash (dfu-util erases the needed sectors automatically)
echo "==> Flashing ${BIN} to ${FLASH_ADDR}"
dfu-util -d "${DFU_VID_PID}" -a 0 -D "${BIN}" --dfuse-address "${FLASH_ADDR}"

echo
echo "==> Done. Press the RESET button on the board to boot the firmware."
echo "    Watch the USB serial output with, e.g.:"
echo "      picocom -b 115200 /dev/ttyACM0"