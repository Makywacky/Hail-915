#!/bin/bash
# Builds ../docs/demo from the firmware itself.   pip install ziglang; bash demo/build.sh
set -e; cd "$(dirname "$0")"; S=../firmware/hail915/src; O=${OUT:-/tmp/hail-demo}; mkdir -p $O; Z="python3 -m ziglang"; F="-target wasm32-wasi -Os -w -fno-sanitize=all -ffunction-sections -fdata-sections"
for f in $S/codec2/*.c $S/opus/*.c; do o=$O/$(basename $(dirname $f))_$(basename $f .c).o; [ $o -nt $f ] || $Z cc $F -c $f -o $o; done
$Z c++ $F -std=c++17 -fno-exceptions -fno-rtti -mexec-model=reactor -Wl,--gc-sections -Wl,--strip-all -Wl,-z,stack-size=262144 demo.cpp $S/core/{node,seal,secret,link,ui,gfx,speech}.cpp $O/*.o -o $O/m.wasm
python3 - $O <<'P'
import sys, base64, shutil
b = lambda f: base64.b64encode(open(f, 'rb').read()).decode()
open('../docs/demo/index.html', 'w').write(open('page.html').read().replace('@@WASM@@', b(sys.argv[1] + '/m.wasm')).replace('@@VOICE@@', b('voice.ul')))
P
ls -la $O/m.wasm ../docs/demo/index.html
