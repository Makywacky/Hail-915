#!/bin/bash
# setup.sh [folder]: Espressif's version of QEMU with the parts of a Hail around the chip, and an image of the firmware for it. About 5 minutes. Ubuntu: apt install ninja-build libglib2.0-dev libgcrypt20-dev libpixman-1-dev python3-venv flex bison; pip install pillow
set -e; H=$(cd "$(dirname "$0")" && pwd); D=${1:-/tmp/w/qemu}; T=esp-develop-9.2.2-20261109; mkdir -p "$D/air"; cd "$D"
[ -d esrc ] || git clone -q --depth 1 -b $T https://github.com/espressif/qemu esrc
cp "$H/hail.c" esrc/hw/xtensa/; echo 'void hail_init(MemoryRegion *m, DeviceState *im);' > esrc/hw/xtensa/hail.h
grep -q hail.c esrc/hw/xtensa/meson.build || sed -i "s/  'esp32s3.c',/  'esp32s3.c',\n  'hail.c',/" esrc/hw/xtensa/meson.build
grep -q hail_init esrc/hw/xtensa/esp32s3.c || sed -i 's|#include "hw/misc/unimp.h"|&\n#include "hail.h"|; s|^    esp32s3_machine_init_sd(ss);|&\n    hail_init(sys_mem, intmatrix_dev);|' esrc/hw/xtensa/esp32s3.c
cd esrc; [ -f build/build.ninja ] || ./configure --target-list=xtensa-softmmu --disable-docs --disable-werror --disable-sdl --disable-gtk --disable-vnc --disable-tools --disable-guest-agent --enable-gcrypt > ../configure.txt 2>&1
ninja -C build qemu-system-xtensa | tail -1
