#!/bin/sh
# Acer Setup.app 1.0.4 (25 Dec 2026), built on Linux as ../logcollector is: i386 (10.4, 10.5) + x86_64 (10.6 and later).
# Flat in tools/installer (build_setup.sh). No Apple silicon and no debug build: it is only copied to the laptops' systems.
set -e
cd "$(dirname "$0")"
M=../menubar
T=../apptbd
L=../l32
F=/System/Library/Frameworks
N="-O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-common -ffreestanding -Wall -Wno-unused-parameter"
grep -q '_sysctl,' $T/libSystem.tbd || sed -i 's/_sysctlbyname/_sysctl, _sysctlbyname/' $T/libSystem.tbd   # has its row in symgate's table
clang -target x86_64-apple-macosx10.6 $N -c acer_setup.c -o as_x64.o
clang -target x86_64-apple-macosx10.6 -c $M/start.s -o as_start.o
lld -flavor darwin -arch x86_64 -execute -platform_version macos 10.6.0 26.0.0 -no_data_const -headerpad 0x400 \
  -e start -o AcerSetup.x86_64 as_start.o as_x64.o $T/libSystem.tbd $T/libobjc.tbd $T/CoreFoundation.tbd $T/AppKit.tbd
python3 -I $M/mkthread.py AcerSetup.x86_64
C="-target i386-apple-macosx10.4 $N -I$M"
clang -target i386-apple-macosx10.4 -c $L/start32.s -o as_s32.o
clang $C -c $M/mon_div64.c -o as_d32.o
clang $C -c acer_setup.c -o as_a32.o
CK="-check $L/i386-extra.tbd"
for t in $M/tbd/*.tbd $T/*.tbd; do CK="$CK -check $t"; done
python3 -I $L/mlink32.py -execute -e start -o AcerSetup.i386 -map as_a32.map $CK -dylib /usr/lib/libSystem.B.dylib \
  -dylib /usr/lib/libobjc.A.dylib -dylib $F/CoreFoundation.framework/Versions/A/CoreFoundation:150.0.0 \
  -dylib $F/AppKit.framework/Versions/C/AppKit:45.0.0 as_s32.o as_a32.o as_d32.o
python3 -I $L/verify32.py AcerSetup.i386 as_a32.map as_s32.o as_a32.o as_d32.o
python3 -I $L/mkfat.py -o AcerSetup AcerSetup.i386 AcerSetup.x86_64
A="Acer Setup.app/Contents"
mkdir -p "$A/MacOS" "$A/Resources"
cp AcerSetup "$A/MacOS/AcerSetup"
chmod 755 "$A/MacOS/AcerSetup"
cp Info-setup.plist "$A/Info.plist"
printf 'APPL????' > "$A/PkgInfo"
cp ../icons/installer.icns "$A/Resources/AppIcon.icns"            # retina1: old-school face up to 10.15 ...
cp ../icons/installer-11.icns "$A/Resources/AppIcon-11.icns"      # ... and today's for macOS 11+ (uiThAppPicture)
echo "built Acer Setup.app"
