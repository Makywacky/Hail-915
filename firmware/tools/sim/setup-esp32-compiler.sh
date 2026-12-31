#!/bin/bash
# Sets up arduino-cli with esp32 core 3.2.0 from GitHub only (the Arduino and Espressif index sites are blocked here). Takes about 1 minute. Then: build-firmware.sh <repo>/firmware
set -e; mkdir -p /tmp/esp; cd /tmp/esp; G=https://github.com/espressif; dl(){ curl -sfL --retry 3 -o $1 $2; }
dl cli.tgz https://github.com/arduino/arduino-cli/releases/download/v1.2.2/arduino-cli_1.2.2_Linux_64bit.tar.gz; tar xzf cli.tgz arduino-cli
dl index.json https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
dl core.zip $G/arduino-esp32/releases/download/3.2.0/esp32-3.2.0.zip & dl libs.zip $G/esp32-arduino-lib-builder/releases/download/idf-release_v5.4/esp32-arduino-libs-idf-release_v5.4-2f7dcd86-v1.zip & dl gcc.tgz $G/crosstool-NG/releases/download/esp-14.2.0_20241119/xtensa-esp-elf-14.2.0_20241119-x86_64-linux-gnu.tar.gz & dl et.tgz $G/arduino-esp32/releases/download/3.1.0-RC3/esptool-v4.9.dev3-linux-amd64.tar.gz & wait
apt-get update >/dev/null 2>&1; apt-get install -y arduino-ctags >/dev/null
P=$HOME/.arduino15/packages; T=$P/esp32/tools; mkdir -p $P/esp32/hardware/esp32/3.2.0 $T/{esp32-arduino-libs/idf-release_v5.4-2f7dcd86-v1,esp-x32/2411,esptool_py/4.9.dev3} $P/builtin/tools/ctags/5.8-arduino11 x1 x2
cp $(which arduino-ctags) $P/builtin/tools/ctags/5.8-arduino11/ctags
unzip -q core.zip -d x1; unzip -q libs.zip 'esp32-arduino-libs/esp32s3/*' 'esp32-arduino-libs/*.*' -d x2; tar xzf gcc.tgz --strip-components=1 -C $T/esp-x32/2411; tar xzf et.tgz --strip-components=1 -C $T/esptool_py/4.9.dev3
mv x1/*/* $P/esp32/hardware/esp32/3.2.0/; mv x2/*/* $T/esp32-arduino-libs/idf-release_v5.4-2f7dcd86-v1/
./arduino-cli config init --overwrite --additional-urls https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
python3 -I - <<'P'
import json,os
h=os.path.expanduser('~/.arduino15/'); d=json.load(open('/tmp/esp/index.json')); k=d['packages'][0]; k['platforms']=[p for p in k['platforms'] if p['version']=='3.2.0']
for p in k['platforms']: p['toolsDependencies']=[t for t in p['toolsDependencies'] if t['name'] in ('esp32-arduino-libs','esp-x32','esptool_py')]; p['discoveryDependencies']=[]; p['monitorDependencies']=[]
json.dump(d,open(h+'package_esp32_index.json','w')); json.dump({"libraries":[]},open(h+'library_index.json','w')); json.dump({"packages":[]},open(h+'package_index.json','w'))
P
