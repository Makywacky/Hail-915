#!/bin/bash
# every test of the firmware, in parallel; prints only fails and ends
cd ${1:-/home/user/hail-915/firmware}; S=${2:-11}; O=/tmp/w/all; rm -rf $O; mkdir -p $O; C=hail915/src/core
one(){ g++ -std=c++17 -O2 -w test/$1.cpp $2 -o $O/$1 && (timeout 580 $O/$1 $3 > $O/$1.txt; echo "$1 exit $? $(tail -1 $O/$1.txt)"; grep -B3 FAIL $O/$1.txt); }
one ui_test "$C/node.cpp $C/seal.cpp $C/secret.cpp $C/ui.cpp $C/gfx.cpp" & one test "$C/node.cpp $C/seal.cpp $C/secret.cpp" & one parity_test "" & one phone_test "$C/node.cpp $C/seal.cpp $C/secret.cpp $C/phone.cpp" & one secret_attacks "$C/node.cpp $C/seal.cpp $C/secret.cpp" & one maps_test "" & one press_test "$C/gfx.cpp" & wait
one hop_test "$C/node.cpp $C/seal.cpp $C/secret.cpp $C/link.cpp" $S & one mesh_test "$C/node.cpp $C/seal.cpp $C/secret.cpp $C/link.cpp" $S & wait
