#!/bin/sh
# Collect Logs.app 1.0.0 (9 Dec 2026), built on Linux without an Apple SDK like ../usbmaker: plain C on the Objective-C
# runtime, hand-written .tbd stubs (../apptbd). Two apps, as USB Installer Maker and Install Acer EFI:
#   "Collect Logs.app"                = i386 (../l32/buildapps32.sh logcollector/log_collector: Mac OS X 10.4 / 10.5)
#                                       + x86_64 (-platform_version macos 10.6, LC_UNIXTHREAD: 10.6 - macOS 26)
#   "Apple Silicon/Collect Logs.app"  = arm64 only (macOS 11+, LC_MAIN, ad-hoc signed by the linker, own bundle id)
# Launch Services picks the Intel slice by Info.plist LSMinimumSystemVersionByArchitecture (i386 10.4.0, x86_64 10.6.0).
# Icon: CollectLogs.icns (mklogsicon.py + mkicns2.py: the family's flat laptop, teal, a page under a magnifier; no
# ic08 / ic09, so 10.5 shows it).
set -e
cd "$(dirname "$0")"
M=../menubar
T=../apptbd
CF="-O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-common -ffreestanding -Wall -Wno-unused-parameter"
clang -target x86_64-apple-macosx10.6 $CF -c log_collector.c -o log_collector.o
clang -target arm64-apple-macos11 $CF -c log_collector.c -o log_collector.arm64.o
clang -target x86_64-apple-macosx10.6 -c $M/start.s -o start.o
lld -flavor darwin -arch x86_64 -execute -platform_version macos 10.6.0 26.0.0 -no_data_const -headerpad 0x400 \
  -e start -o CollectLogs.x86_64 start.o log_collector.o $T/libSystem.tbd $T/libobjc.tbd $T/CoreFoundation.tbd $T/AppKit.tbd
python3 -I $M/mkthread.py CollectLogs.x86_64
lld -flavor darwin -arch arm64 -execute -platform_version macos 11.0.0 26.0.0 -e _main -o CollectLogs.arm64 log_collector.arm64.o \
  $T/libSystem.tbd $T/libobjc.tbd $T/CoreFoundation.tbd $T/AppKit.tbd
sh ../l32/buildapps32.sh logcollector/log_collector                # CollectLogs.i386
python3 -I ../l32/mkfat.py -o CollectLogs CollectLogs.i386 CollectLogs.x86_64
mk() {   # mk <app folder> <binary> <Info.plist>
	rm -rf "$1"
	mkdir -p "$1/Contents/MacOS" "$1/Contents/Resources"
	cp "$2" "$1/Contents/MacOS/CollectLogs"
	cp "$3" "$1/Contents/Info.plist"
	printf 'APPL????' > "$1/Contents/PkgInfo"
	cp CollectLogs.icns "$1/Contents/Resources/AppIcon.icns"
	chmod 755 "$1/Contents/MacOS/CollectLogs"
	echo "built $1"
}
mk "Collect Logs.app" CollectLogs Info.plist
mkdir -p "Apple Silicon"
mk "Apple Silicon/Collect Logs.app" CollectLogs.arm64 Info-applesilicon.plist
