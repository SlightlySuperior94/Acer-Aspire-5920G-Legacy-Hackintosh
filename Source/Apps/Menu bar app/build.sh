#!/bin/sh
# Acer5920G Monitor.app (menu bar item), built on Linux without an Apple SDK (clang 18 + ld64.lld 18), like
# ../prefpane: plain C on the Objective-C runtime, hand-written .tbd stubs (tbd/), -platform_version macos 10.6.
#   ./build.sh            builds "Acer5920G Monitor.app" next to this script
# Inputs: mon_*.c, Info.plist, AppIcon.icns (2.8: the XPSSMC app's blue gauge laptop, ../icons/blue.icns).
# The menu bar e: mon_eglyph.h (../eglyph/mkeglyph.py).
# 1.8: the log collectors are no longer inside the app (they are in the preference pane).
set -e
cd "$(dirname "$0")"
CF="-target x86_64-apple-macosx10.6 -O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables
    -fno-common -ffreestanding -Wall -Wno-unused-parameter"
for f in mon_model mon_io mon_draw mon_stats mon_audio mon_pods mon_store mon_app; do clang $CF -c $f.c -o $f.o; done
clang $CF -c ../common/ddc_core.c -o ddc_core.o   # ddc1
clang -target x86_64-apple-macosx10.6 -c start.s -o start.o
# entry = start.s (crt1-style start: no crt1.o without an SDK); mkthread.py turns lld's LC_MAIN (10.8+) into the
# LC_UNIXTHREAD 10.6 / 10.7 need, in the header room reserved by -headerpad
lld -flavor darwin -arch x86_64 -execute -platform_version macos 10.6.0 26.0.0 -no_data_const -headerpad 0x400 \
  -e start -o Acer5920GMonitor start.o mon_model.o mon_io.o mon_draw.o mon_stats.o mon_audio.o mon_pods.o mon_store.o mon_app.o ddc_core.o \
  tbd/libSystem.tbd tbd/libobjc.tbd tbd/CoreFoundation.tbd tbd/IOKit.tbd tbd/AppKit.tbd tbd/HIToolbox.tbd tbd/CoreServices.tbd tbd/CoreAudio.tbd
python3 -I mkthread.py Acer5920GMonitor
A="AspireSMC.app/Contents"
mkdir -p "$A/MacOS" "$A/Resources"
cp Acer5920GMonitor "$A/MacOS/"
cp Info.plist "$A/"
printf 'APPL????' > "$A/PkgInfo"
cp AppIcon.icns "$A/Resources/Acer5920G.icns"
chmod 755 "$A/MacOS/Acer5920GMonitor"
# r1529y (RC item 8): the modern build is ad-hoc signed, as `codesign -s - --force --deep` would sign it (adhocsign.py:
# SHA-1 code directory for 10.6 - 10.11.4, SHA-256 alternate for later, sealed resources). Info.plist must say LSUIElement
# and NSAppleEventsUsageDescription; no _MASReceipt is made (adhocsign.py removes any). The i386 copy for 10.4 / 10.5
# (../l32/build32.sh) is not signed.
grep -q '<key>LSUIElement</key>' "$A/Info.plist"
grep -q '<key>NSAppleEventsUsageDescription</key>' "$A/Info.plist"
rm -rf "$A/_MASReceipt"
rm -rf "$A/_CodeSignature"   # nosign7f: the Mac signs it with codesign (both slices, default rules)
test ! -e "$A/_MASReceipt"
echo "built $A"
# arm64-7f: "Apple Silicon/AspireSMC.app" = arm64 only (macOS 11 - 27 on Apple silicon, no Rosetta), a separate bundle
# (owner: the Apple silicon builds stay separate; the app above stays x86_64, legacy/ i386). Same sources,
# -target arm64-apple-macos11, the arm64 stubs tbd-arm64/, LC_MAIN (-e _main: no start.s / mkthread.py on 11+). Signed by
# the linker (-adhoc_codesign, as the pane; a hand-made bundle seal fails codesign -v on the Mac, 10 Dec). Its Info.plist = Info.plist with
# LSMinimumSystemVersion 11.0.0 and LSArchitecturePriority arm64; the same bundle id (org.acer5920g.monitor: launchd
# label, settings, one copy per login are all keyed on it), so it replaces /Applications/AspireSMC.app on Apple silicon.
CA="-target arm64-apple-macos11 -O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables
    -fno-common -ffreestanding -Wall -Wno-unused-parameter"
rm -rf arm64out; mkdir arm64out
for f in mon_model mon_io mon_draw mon_stats mon_audio mon_pods mon_store mon_app; do clang $CA -c $f.c -o $f.arm64.o; done
clang $CA -c ../common/ddc_core.c -o ddc_core.arm64.o   # ddc1
lld -flavor darwin -arch arm64 -execute -platform_version macos 11.0.0 26.0.0 -adhoc_codesign -e _main -o arm64out/Acer5920GMonitor \
  mon_model.arm64.o mon_io.arm64.o mon_draw.arm64.o mon_stats.arm64.o mon_audio.arm64.o mon_pods.arm64.o mon_store.arm64.o \
  mon_app.arm64.o ddc_core.arm64.o tbd-arm64/libSystem.tbd tbd-arm64/libobjc.tbd tbd-arm64/CoreFoundation.tbd tbd-arm64/IOKit.tbd \
  tbd-arm64/AppKit.tbd tbd-arm64/HIToolbox.tbd tbd-arm64/CoreServices.tbd tbd-arm64/CoreAudio.tbd
S="Apple Silicon/AspireSMC.app/Contents"
rm -rf "Apple Silicon/AspireSMC.app"
mkdir -p "$S/MacOS" "$S/Resources"
mv arm64out/Acer5920GMonitor "$S/MacOS/Acer5920GMonitor"; rmdir arm64out    # moved: signed by the linker (no _CodeSignature: Apple silicon needs a valid seal)
sed -e 's#<string>10.6.0</string>#<string>11.0.0</string>#' Info.plist | awk '/^<\/dict>/ { print "\t<key>LSArchitecturePriority</key>";
  print "\t<array>"; print "\t\t<string>arm64</string>"; print "\t</array>" } { print }' > "$S/Info.plist"
if ! awk '/<key>LSMinimumSystemVersion<\/key>/ { getline; f = 1; exit !/<string>11\.0\.0<\/string>/ }
    END { if (!f) exit 1 }' "$S/Info.plist"; then echo 'arm64 Info.plist: LSMinimumSystemVersion is not 11.0.0' >&2; exit 1; fi
grep -q '<key>LSUIElement</key>' "$S/Info.plist"
grep -q '<key>NSAppleEventsUsageDescription</key>' "$S/Info.plist"
printf 'APPL????' > "$S/PkgInfo"
cp AppIcon.icns "$S/Resources/Acer5920G.icns"
chmod 755 "$S/MacOS/Acer5920GMonitor"
test ! -e "$S/_CodeSignature"
test ! -e "$S/_MASReceipt"
echo "built Apple Silicon/AspireSMC.app (arm64)"
