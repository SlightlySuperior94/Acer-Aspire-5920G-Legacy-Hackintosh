#!/bin/sh
# SMC5920G-Leopard: SMC5920G.cpp (SMC5920G_LEO, from __i386__ / LEO105) with build-leo-abi105.sh (10.5 i386 kext ABI,
# no LC_VERSION_MIN, no __literal16, zerofill last, smc31's pad105 renames, gate105 with the xnu-1228.9.59 KPI lists).
set -e
H=$(cd "$(dirname "$0")" && pwd); P=/tmp/build/r1529r/leo-abi-final
export PAD105=/opt/build/kx/leo/smc31/pad105.py
mkdir -p $H/build $H/out
cd $H/build
PLIST=$H/Info.plist sh $P/build-leo-abi105.sh $H/build/smc5920g-leo.o as.acer5920g.SMC5920G 1.5.48 $H -- $H/SMC5920G.cpp
K=$H/out/SMC5920G-Leopard.kext
rm -rf $K; mkdir -p $K/Contents/MacOS
cp $H/build/smc5920g-leo.o $K/Contents/MacOS/SMC5920G
cp $H/Info.plist $K/Contents/Info.plist
