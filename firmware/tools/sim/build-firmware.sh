#!/bin/bash
# build.sh <firmware dir>: builds the ESP32 firmware, makes /tmp/esp/full.bin
set -e; cd /tmp/esp; FQ=esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi
rm -rf ${OUT:-out}; ./arduino-cli compile -b $FQ --output-dir ${OUT:-out} --build-path ${BP:-/tmp/esp/bp} --warnings default ${EXTRA:+--build-property "compiler.cpp.extra_flags=$EXTRA"} $1/hail915 -j 4 2>&1 | grep -v "^Error init" | grep -E "error|Sketch|Global|warning: .*(uninit|overflow|bounds)" || true
S=$(stat -c %s ${OUT:-out}/hail915.ino.bin); head -c $((65536+S)) ${OUT:-out}/hail915.ino.merged.bin > ${BIN:-full.bin}; ls -l ${BIN:-full.bin}
