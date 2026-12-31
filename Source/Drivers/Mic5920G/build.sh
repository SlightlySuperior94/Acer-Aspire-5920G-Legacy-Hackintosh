#!/bin/sh
# build.sh <out dir> - Mic5920G.kext: i386 (Mac OS X 10.4, 10.5, 10.6 with the 32-bit kernel) + x86_64 (10.6, 10.7).
# Needs clang-18, llvm-lipo-18 and build/toolchain-kx unpacked at / (mkkext.py). Same sources and tools give the same bytes.
set -e
D=$(cd "$(dirname "$0")" && pwd); O=$1; W=$(mktemp -d); mkdir -p "$O/Mic5920G.kext/Contents/MacOS"
F="-ffreestanding -fno-builtin -fno-common -fno-stack-protector -fno-jump-tables -fno-asynchronous-unwind-tables -fno-unwind-tables
   -fvisibility=hidden -fno-vectorize -fno-slp-vectorize -fno-math-errno -std=gnu99 -O2 -Wall -Wno-unused-function -msse2"
clang-18 -target x86_64-apple-macos10.6 -mkernel -static $F -c "$D/Mic5920G.c" -o $W/64.o
python3 /opt/build/kx/smc5920g/mkkext.py $W/64.o $W/64
clang-18 -target i386-apple-macos10.5 -mkernel -static $F -mfpmath=sse -mstackrealign -S "$D/Mic5920G.c" -o $W/32.s
python3 -I - $W/32.s > $W/32b.s <<'EOP'
import sys, re
for l in open(sys.argv[1]):                                   # what the 10.4 / 10.5 in-kernel linker refuses
    if re.match(r'\s*\.(cfi_|macosx_version_min|build_version)', l): continue
    if re.match(r'\s*\.section\s+__TEXT,__literal16', l): l = '\t.section\t__TEXT,__const\n'
    sys.stdout.write(l)
EOP
clang-18 -target i386-apple-none-macho -c $W/32b.s -o $W/32
python3 -I - $W/32 <<'EOP'
import struct, sys                                            # 10.6's 32-bit kernel (kxld) refuses LC_DYSYMTAB in an object
b = bytearray(open(sys.argv[1], 'rb').read())                 # file; 10.4 and 10.5 don't need it. Offsets in the file stay.
n, size = struct.unpack_from('<2I', b, 16); o = 28; end = 28 + size
for i in range(n):
    c, l = struct.unpack_from('<2I', b, o)
    if c == 11: break
    o += l
else: sys.exit('no LC_DYSYMTAB')
b[o:end] = b[o + l:end] + bytes(l)
struct.pack_into('<2I', b, 16, n - 1, size - l); open(sys.argv[1], 'wb').write(b)
EOP
llvm-lipo-18 -create $W/32 $W/64 -output "$O/Mic5920G.kext/Contents/MacOS/Mic5920G"
cp "$D/Info.plist" "$O/Mic5920G.kext/Contents/Info.plist"; cp $W/64.o $W/32 $W/64 "$O/"; rm -r $W
