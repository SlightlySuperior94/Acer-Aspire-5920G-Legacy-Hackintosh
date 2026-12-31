#!/bin/sh
# Acer5920G.prefPane, built on Linux without an Apple SDK (clang 18 + ld64.lld 18):
#  - Acer5920GPane.c uses only C entry points: the Objective-C runtime API (objc_allocateClassPair registers the
#    NSPreferencePane subclass "Acer5920GPane" from a load-time constructor), CoreFoundation and IOKit.
#  - readings / text / writes / the brightness suns are shared with the menu bar app: ../menubar/mon_model.c,
#    mon_io.c, mon_draw.c (+ their headers).
#  - icons: Acer5920G.icns (System Preferences) = 2.8: the XPSSMC pane's green gauge laptop (../icons/green.icns,
#    ../scripts/mkicns2.py: classic elements for 10.4 too); Laptop.icns (the 5920G header) = the owner's Acer_Laptop.icns
#    cut to its 16-128 px elements by mklaptop.py.
#  - ../menubar/tbd/*.tbd are hand-written text stubs listing exactly the symbols used, with the 10.6 install names
#    and compatibility versions, so the bundle binds two-level to libSystem / libobjc / CoreFoundation / IOKit.
#  - -platform_version macos 10.6: LC_VERSION_MIN_MACOSX 10.6, classic dyld info (no chained fixups), no __DATA_CONST.
set -e
cd "$(dirname "$0")"
M=../menubar
CF="-target x86_64-apple-macosx10.6 -O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables
    -fno-common -ffreestanding -Wall -Wno-unused-parameter -I$M"
clang $CF -c Acer5920GPane.c -o pane.o
clang $CF -c $M/mon_model.c -o pane_model.o
clang $CF -c $M/mon_io.c -o pane_io.o
clang $CF -c $M/mon_draw.c -o pane_draw.o
clang $CF -c $M/mon_stats.c -o pane_stats.o
clang $CF -c $M/mon_audio.c -o pane_audio.o
clang $CF -c $M/mon_pods.c -o pane_pods.o
clang $CF -c $M/mon_store.c -o pane_store.o
clang $CF -c ../common/ddc_core.c -o pane_ddc.o   # ddc1
lld -flavor darwin -arch x86_64 -bundle -platform_version macos 10.6.0 10.6.0 -no_data_const -o Acer5920G \
  pane.o pane_model.o pane_io.o pane_draw.o pane_stats.o pane_audio.o pane_pods.o pane_store.o pane_ddc.o $M/tbd/libSystem.tbd $M/tbd/libobjc.tbd $M/tbd/CoreFoundation.tbd $M/tbd/IOKit.tbd $M/tbd/CoreAudio.tbd
mkdir -p AspireSMC.prefPane/Contents/MacOS AspireSMC.prefPane/Contents/Resources
cp Acer5920G AspireSMC.prefPane/Contents/MacOS/
# 1529u: the icons travel in the bundle (Leopard showed no pane icon). 10.5 reads ic08 / ic09 (256 / 512) as JPEG 2000
# only, and PNG data there makes it drop the whole icon, so Acer5920G.icns and Preview-E6230.icns have no ic08 / ic09
# (and no TOC). The Retina elements (ic10, ic11-ic14) stay: 10.5 does not know them and skips them, as with Laptop.icns.
# ../installer/build.sh uses Acer5920G.icns as the installer's icon too, so keep its big elements.
cp Acer5920G.icns Laptop.icns Preview-E6230.icns Preview-XPS9550.png AspireSMC.prefPane/Contents/Resources/
# 10 Dec: every laptop's own header icon (tools/laptop-icons/build.py; table mon_lap_icons.h)
cp Laptops/*.icns Laptops/Lap-*-screen*.png Laptops/Preview-XPS9550-dark.png Laptop-screen.png Laptop-screen-dark.png AspireSMC.prefPane/Contents/Resources/
cp Info.plist AspireSMC.prefPane/Contents/
# lp7h: the legacypatch engine 0.3.0 (x86_64, 10.9+) and its data, for the Patches tab (the Intel pane only), as a small
# bundle of its own whose Info.plist says 10.9.0 (the engine is never run below 10.9; the symbol gate checks it there)
L=AspireSMC.prefPane/Contents/Resources/LegacyPatch.bundle/Contents
rm -rf AspireSMC.prefPane/Contents/Resources/LegacyPatch.bundle && mkdir -p "$L/MacOS" "$L/Resources"
cp LegacyPatch/legacypatch LegacyPatch/legacypatch.x86_64 "$L/MacOS/" && cp LegacyPatch/lpdata.txt LegacyPatch/mfdata.txt "$L/Resources/" && cp LegacyPatch/bundle-Info.plist "$L/Info.plist"
chmod 755 "$L/MacOS/legacypatch" "$L/MacOS/legacypatch.x86_64" && chmod 644 "$L/Info.plist" "$L/Resources/lpdata.txt" "$L/Resources/mfdata.txt"
chmod 644 AspireSMC.prefPane/Contents/Info.plist AspireSMC.prefPane/Contents/Resources/*.icns AspireSMC.prefPane/Contents/Resources/*.png   # every user reads them
# arm64-7f: "Apple Silicon/AspireSMC.prefPane" = arm64 only, for System Settings on Apple silicon (macOS 11 - 27) without
# Rosetta. A separate bundle (owner: the Apple silicon builds stay separate; the pane above stays x86_64 + i386). Same
# sources, -target arm64-apple-macos11, the arm64 stubs ../menubar/tbd-arm64, LC_BUILD_VERSION 11.0 (SDK 14), ad-hoc signed
# by the linker like "../installer/Apple Silicon/Install Acer EFI.app" (no sealed resources: Collect Logs.app and the
# *.command collectors are put into Resources afterwards, as in the Intel pane). Its Info.plist = Info.plist with
# LSMinimumSystemVersion 11.0.0 and LSArchitecturePriority arm64 (as ../installer/Info-applesilicon.plist); same bundle id
# and principal class: only one of the two panes is ever installed.
CA="-target arm64-apple-macos11 -O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables
    -fno-common -ffreestanding -Wall -Wno-unused-parameter -I$M"
clang $CA -c Acer5920GPane.c -o pane.arm64.o
for f in mon_model mon_io mon_draw mon_stats mon_audio mon_pods mon_store; do clang $CA -c $M/$f.c -o pane_$f.arm64.o; done
clang $CA -c ../common/ddc_core.c -o pane_ddc.arm64.o   # ddc1
lld -flavor darwin -arch arm64 -bundle -platform_version macos 11.0.0 14.0.0 -adhoc_codesign -o Acer5920G.arm64 pane.arm64.o \
  pane_mon_model.arm64.o pane_mon_io.arm64.o pane_mon_draw.arm64.o pane_mon_stats.arm64.o pane_mon_audio.arm64.o \
  pane_mon_pods.arm64.o pane_mon_store.arm64.o pane_ddc.arm64.o $M/tbd-arm64/libSystem.tbd $M/tbd-arm64/libobjc.tbd \
  $M/tbd-arm64/CoreFoundation.tbd $M/tbd-arm64/IOKit.tbd $M/tbd-arm64/CoreAudio.tbd
S="Apple Silicon/AspireSMC.prefPane/Contents"
rm -rf "Apple Silicon/AspireSMC.prefPane"
mkdir -p "$S/MacOS" "$S/Resources"
cp Acer5920G.arm64 "$S/MacOS/Acer5920G"
cp Acer5920G-Mac.icns "$S/Resources/Acer5920G.icns"                                    # a MacBook: this pane only runs on real Macs
cp Laptop.icns Preview-E6230.icns Preview-XPS9550.png "$S/Resources/"     # the same files, in the same order,
cp Laptops/*.icns Laptops/Lap-*-screen*.png Laptops/Preview-XPS9550-dark.png Laptop-screen.png Laptop-screen-dark.png "$S/Resources/"                         # as the Intel pane
sed -e 's#<string>10.4.0</string>#<string>11.0.0</string>#' Info.plist | awk '/^<\/dict>/ { print "\t<key>LSArchitecturePriority</key>";
  print "\t<array>"; print "\t\t<string>arm64</string>"; print "\t</array>" } { print }' > "$S/Info.plist"
if ! awk '/<key>LSMinimumSystemVersion<\/key>/ { getline; f = 1; exit !/<string>11\.0\.0<\/string>/ }
    END { if (!f) exit 1 }' "$S/Info.plist"; then echo 'arm64 Info.plist: LSMinimumSystemVersion is not 11.0.0' >&2; exit 1; fi
chmod 644 "$S/Info.plist" "$S/Resources/"*.icns "$S/Resources/"*.png
chmod 755 "$S/MacOS/Acer5920G"
sh ../camhelper/build.sh   # c9: Contents/Helpers/Camera Preview.app in both panes
echo "built Apple Silicon/AspireSMC.prefPane (arm64)"
# 1.3: the log collectors travel inside the pane (Collect Logs works without the EFI folder)
: # collectors added on the Mac
chmod 755 AspireSMC.prefPane/Contents/MacOS/Acer5920G AspireSMC.prefPane/Contents/Resources/*.command
echo "built AspireSMC.prefPane"
