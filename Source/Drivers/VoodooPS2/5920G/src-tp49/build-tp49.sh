#!/bin/sh
# build-tp49.sh [49|48|46x|47x]: tp49 = src-tp43 (unchanged copy, ../tp46/in/) + patch_tp44.py + patch_tp45.py +
# patch_tp46.py + patch_tp47.py + patch_tp48.py + patch_tp49.py ("did not cure" restores 80 pps, valve back-off).
# "48" rebuilds tp48 from the same copies as the reference; "46x" / "47x" run patch_tp49.py on the tp46 / tp47 tree, so
# it brings that tree up to tp48 itself. Same build-x64.sh flags, mkkext and checkkext as build-tp48.sh. Never touches
# tp46/tp47/tp48. patch_tp47.py / patch_tp48.py here are unchanged copies of ../tp47 and ../tp48.
set -e
V=${1:-49}
H=/opt/build/ps2w; P=/tmp/build/r1529v/next/tp46
D=/tmp/build/r1529v/next/tp49; T=$D/src-tp$V
rm -rf "$T"; cp -a "$P/in/src-tp43" "$T"
python3 -I $P/in/patch_tp44.py "$T"
python3 -I $P/in/patch_tp45.py "$T"
python3 -I $P/patch_tp46.py "$T"
case $V in 46x) ;; 47x) python3 -I $D/patch_tp47.py "$T" ;; *) python3 -I $D/patch_tp47.py "$T"; python3 -I $D/patch_tp48.py "$T" ;; esac
[ "$V" = 48 ] || python3 -I $D/patch_tp49.py "$T"
cd "$D"
$H/build-x64.sh tp$V.o org.rehabman.voodoo.driver.PS2Trackpad 1.9.2 $T/VoodooPS2Trackpad $T/VoodooPS2Controller -- $T/VoodooPS2Trackpad/tp-unity.cpp
python3 /opt/build/kx/tools/mkkext.py tp$V.o tp$V.bin
/usr/bin/ld64.lld-18 -arch x86_64 -dylib -platform_version macos 10.6 10.6 -undefined dynamic_lookup -o tp$V.dylib tp$V.o 2>/dev/null
python3 /opt/build/kx/tools/checkkext.py tp$V.o tp$V.bin tp$V.dylib | tail -1
llvm-objdump-18 -d --no-show-raw-insn --no-leading-addr --disassemble-symbols=__ZN25ApplePS2SynapticsTouchPad17interruptOccurredEh tp$V.o | tail -n +6 > tp$V.o.io.s
