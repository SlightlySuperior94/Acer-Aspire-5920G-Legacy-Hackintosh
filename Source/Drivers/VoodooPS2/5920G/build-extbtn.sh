#!/bin/sh
# build.sh <pristine RehabMan tree> <out name> [extbtn]: trackpad object only, no MUX patch (as the shipped "lights only" set)
set -e
H=$(cd "$(dirname "$0")" && pwd); T=$H/src-$2
rm -rf "$T"; cp -a "$1" "$T"
python3 -I /opt/build/kx/leo/ps2/patches/patch_ledmask.py "$T"
if [ "$3" = extbtn ] || [ "$3" = extras ] || [ "$3" = extras29 ] || [ "$3" = extras30 ] || [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_extbtn.py "$T"; fi
if [ "$3" = extras ] || [ "$3" = extras29 ] || [ "$3" = extras30 ] || [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_scrollphase.py "$T"; fi
if [ "$3" = extras ] || [ "$3" = extras29 ] || [ "$3" = extras30 ] || [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_swipe.py "$T"; fi
if [ "$3" = extras ] || [ "$3" = extras29 ] || [ "$3" = extras30 ] || [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_resync.py "$T"; fi
if [ "$3" = extras29 ] || [ "$3" = extras30 ] || [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_mediapad.py "$T"; fi
if [ "$3" = extras30 ] || [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_mediapad2.py "$T"; fi
if [ "$3" = extras31 ] || [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_mediapad3.py "$T"; fi
if [ "$3" = extras32 ] || [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_pane.py "$T"; fi
if [ "$3" = extras33 ]; then python3 -I /opt/build/kx/leo/ps2/patches/patch_resync2.py "$T"; fi
cat > "$T/VoodooPS2Trackpad/tp-unity.cpp" <<'EOU'
#include "VoodooPS2SynapticsTouchPad.cpp"
#undef super
#undef _APPLEPS2SYNAPTICSTOUCHPAD_H
#include "VoodooPS2ALPSGlidePoint.cpp"
#undef super
#include "VoodooPS2SentelicFSP.cpp"
EOU
cd "$H"
./build-x64.sh $2.o org.rehabman.voodoo.driver.PS2Trackpad 1.9.2 $T/VoodooPS2Trackpad $T/VoodooPS2Controller -- $T/VoodooPS2Trackpad/tp-unity.cpp
python3 /opt/build/kx/tools/mkkext.py $2.o $2.bin
/usr/bin/ld64.lld-18 -arch x86_64 -dylib -platform_version macos 10.6 10.6 -undefined dynamic_lookup -o $2.dylib $2.o 2>/dev/null
python3 /opt/build/kx/tools/checkkext.py $2.o $2.bin $2.dylib | tail -1
