#!/bin/bash
# setup.sh [work folder]: copies the measuring scripts there and points them at this repository
W=${1:-/tmp/w}; H=$(cd "$(dirname "$0")" && pwd); F=$(cd "$H/../.." && pwd)
mkdir -p $W/v/mt $W/so || exit 1
for f in "$H"/*.sh "$H"/*.cpp "$H"/*.py; do n=$(basename "$f"); [ $n = setup.sh ] || { sed "s#/tmp/w#$W#g; s#/home/user/hail-915/firmware#$F#g" "$f" > $W/$n; cp $W/$n $W/v/$n; }; done
echo "ready: cd $W"
