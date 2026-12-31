#!/bin/sh
# build-all.sh <pristine RehabMan tree>: patch (patch_mux.py, patch_ledmask.py) + the four x86_64 objects / kext binaries + checks
set -e
H=$(cd "$(dirname "$0")" && pwd); T=$H/src
rm -rf "$T"; cp -a "$1" "$T"
python3 -I /opt/build/kx/leo/ps2/patches/patch_mux.py "$T"
python3 -I /opt/build/kx/leo/ps2/patches/patch_ledmask.py "$T"
cat > "$T/VoodooPS2Trackpad/tp-unity.cpp" <<'EOU'
// one translation unit for the three trackpad drivers (one object per kext); ALPS reuses Synaptics' include guard
#include "VoodooPS2SynapticsTouchPad.cpp"
#undef super
#undef _APPLEPS2SYNAPTICSTOUCHPAD_H
#include "VoodooPS2ALPSGlidePoint.cpp"
#undef super
#include "VoodooPS2SentelicFSP.cpp"
EOU
cd "$H"
./build-x64.sh ctl.o org.rehabman.voodoo.driver.PS2Controller 1.9.2 $T/VoodooPS2Controller -- $T/VoodooPS2Controller/VoodooPS2Controller.cpp $T/VoodooPS2Controller/ApplePS2Device.cpp $T/VoodooPS2Controller/ApplePS2KeyboardDevice.cpp $T/VoodooPS2Controller/ApplePS2MouseDevice.cpp $T/VoodooPS2Controller/AppleACPIPS2Nub.cpp
./build-x64.sh kbd.o org.rehabman.voodoo.driver.PS2Keyboard 1.9.2 $T/VoodooPS2Keyboard $T/VoodooPS2Controller -- $T/VoodooPS2Keyboard/VoodooPS2Keyboard.cpp
./build-x64.sh tp.o org.rehabman.voodoo.driver.PS2Trackpad 1.9.2 $T/VoodooPS2Trackpad $T/VoodooPS2Controller -- $T/VoodooPS2Trackpad/tp-unity.cpp
./build-x64.sh mouse.o org.rehabman.voodoo.driver.PS2Mouse 1.9.2 $T/VoodooPS2Mouse $T/VoodooPS2Controller -- $T/VoodooPS2Mouse/VoodooPS2Mouse.cpp
for o in ctl kbd tp mouse; do
  python3 /opt/build/kx/tools/mkkext.py $o.o $o.bin
  /usr/bin/ld64.lld-18 -arch x86_64 -dylib -platform_version macos 10.6 10.6 -undefined dynamic_lookup -o $o.dylib $o.o 2>/dev/null
  printf '%s: ' $o; python3 /opt/build/kx/tools/checkkext.py $o.o $o.bin $o.dylib | tail -1
done
