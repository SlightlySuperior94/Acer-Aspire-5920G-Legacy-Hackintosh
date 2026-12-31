#!/bin/sh
# Rebuild the four VoodooPS2 objects for Mac OS X 10.5 from a pristine RehabMan tree ($1) into ./out
set -e
H=$(cd "$(dirname "$0")" && pwd); T=$H/src; O=$H/out
rm -rf "$T" "$O"; cp -a "$1" "$T"; mkdir -p "$O"
python3 -I "$H/patches/patch_leo.py" "$T"
python3 -I "$H/patches/patch_mux.py" "$T"       # active PS/2 multiplexing + touch media pad
python3 -I "$H/patches/patch_ledmask.py" "$T"   # "LEDMask": keyboard lock lights on / off
cat > "$T/VoodooPS2Trackpad/tp-unity.cpp" <<'EOU'
// one translation unit for the three trackpad drivers (one object per kext); ALPS reuses Synaptics' include guard
#include "VoodooPS2SynapticsTouchPad.cpp"
#undef super
#undef _APPLEPS2SYNAPTICSTOUCHPAD_H
#include "VoodooPS2ALPSGlidePoint.cpp"
#undef super
#include "VoodooPS2SentelicFSP.cpp"
EOU
cd "$O"
$H/build-leo.sh ctl.o org.rehabman.voodoo.driver.PS2Controller 1.9.2 $T/VoodooPS2Controller -- $T/VoodooPS2Controller/VoodooPS2Controller.cpp $T/VoodooPS2Controller/ApplePS2Device.cpp $T/VoodooPS2Controller/ApplePS2KeyboardDevice.cpp $T/VoodooPS2Controller/ApplePS2MouseDevice.cpp $T/VoodooPS2Controller/AppleACPIPS2Nub.cpp $H/patches/leo_runtime.cpp
$H/build-leo.sh kbd.o org.rehabman.voodoo.driver.PS2Keyboard 1.9.2 $T/VoodooPS2Keyboard $T/VoodooPS2Controller -- $T/VoodooPS2Keyboard/VoodooPS2Keyboard.cpp
$H/build-leo.sh tp.o org.rehabman.voodoo.driver.PS2Trackpad 1.9.2 $T/VoodooPS2Trackpad $T/VoodooPS2Controller -- $T/VoodooPS2Trackpad/tp-unity.cpp
$H/build-leo.sh mouse.o org.rehabman.voodoo.driver.PS2Mouse 1.9.2 $T/VoodooPS2Mouse $T/VoodooPS2Controller -- $T/VoodooPS2Mouse/VoodooPS2Mouse.cpp
ls -la "$O"/*.o
