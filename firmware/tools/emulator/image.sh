#!/bin/bash
# image.sh NAME [compiler flags]: builds the firmware for the emulator, without Bluetooth (the emulator has none) and with the serial port on UART 0. First run ../sim/setup-esp32-compiler.sh
set -e; F=$(cd "$(dirname "$0")/../.." && pwd); D=${D:-/tmp/w/qemu}; rm -rf "$D/fw"; mkdir -p "$D"; cp -r "$F" "$D/fw"; sed -i 's/  bool begin(const char\* n) {/& return false;/' "$D/fw/hail915/src/board/bt.h"
sed 's/CDCOnBoot=cdc/CDCOnBoot=default/' "$F/tools/sim/build-firmware.sh" > "$D/build.sh"; EXTRA="$2" OUT=out-$1 BP=/tmp/esp/bp-$1 BIN=$1.bin bash "$D/build.sh" "$D/fw"
python3 -I -c 'import sys; d = open(sys.argv[1], "rb").read(); open(sys.argv[2], "wb").write(d + b"\xff" * ((16 << 20) - len(d)))' "/tmp/esp/$1.bin" "$D/$1.img"
