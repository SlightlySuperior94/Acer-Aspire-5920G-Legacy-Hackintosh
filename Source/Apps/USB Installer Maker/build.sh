#!/bin/sh
# USB Installer Maker.app (AspireSMC 2.8.4), built on Linux without an Apple SDK like ../installer: plain C on the
# Objective-C runtime, hand-written .tbd stubs (../apptbd = ../menubar/tbd with an arm64 target added). Two apps (27 Nov 2026,
# on request);
# before that one universal binary (2.8.4, on request):
#   x86_64  -platform_version macos 10.6, LC_UNIXTHREAD (../menubar/mkthread.py): Mac OS X 10.6 - macOS 26 on Intel
#   arm64   -platform_version macos 11.0 (SDK 14), LC_MAIN, ad-hoc signed by the linker: Apple silicon, macOS 11 - 27
# Icon: ../icons/usb.icns (../scripts/mkusbicon.py + mkicns2.py: the XPS-family laptop, amber, a USB stick).
# Since 27 Nov: "USB Installer Maker.app" = i386 (../l32/buildapps32.sh: Mac OS X 10.4 / 10.5) + x86_64 (10.6 - 26), and a separate
# "Apple Silicon/USB Installer Maker.app" = arm64 only (macOS 11+, its own bundle id). Launch Services picks the slice by
# Info.plist LSMinimumSystemVersionByArchitecture (i386 10.4.0, x86_64 10.6.0): 10.5 starts i386 even on a 64-bit CPU.
# The errno 86 that 10.11 gave the universal app was not the arm64 slice: mkfat.py had masked the x86_64 slice's cpusubtype
# (LIB64) in the fat header, and 10.11+ refuses a slice whose fat_arch differs from its own header. Fixed in mkfat.py 1529e.
set -e
cd "$(dirname "$0")"
M=../menubar
T=../apptbd
CF="-O2 -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-common -ffreestanding -Wall -Wno-unused-parameter"
clang -target x86_64-apple-macosx10.6 $CF -c usb_maker.c -o usb_maker.o
clang -target arm64-apple-macos11 $CF -c usb_maker.c -o usb_maker.arm64.o
clang -target x86_64-apple-macosx10.6 -c $M/start.s -o start.o
lld -flavor darwin -arch x86_64 -execute -platform_version macos 10.6.0 26.0.0 -no_data_const -headerpad 0x400 \
  -e start -o USBInstallerMaker.x86_64 start.o usb_maker.o $T/libSystem.tbd $T/libobjc.tbd $T/CoreFoundation.tbd $T/AppKit.tbd
python3 -I $M/mkthread.py USBInstallerMaker.x86_64
lld -flavor darwin -arch arm64 -execute -platform_version macos 11.0.0 26.0.0 -e _main -o USBInstallerMaker.arm64 usb_maker.arm64.o \
  $T/libSystem.tbd $T/libobjc.tbd $T/CoreFoundation.tbd $T/AppKit.tbd
sh ../l32/buildapps32.sh usbmaker/usb_maker                 # USBInstallerMaker.i386
python3 -I ../l32/mkfat.py -o USBInstallerMaker USBInstallerMaker.i386 USBInstallerMaker.x86_64
mk() {   # mk <app folder> <binary> <Info.plist>
	rm -rf "$1"
	mkdir -p "$1/Contents/MacOS" "$1/Contents/Resources"
	cp "$2" "$1/Contents/MacOS/USBInstallerMaker"
	cp "$3" "$1/Contents/Info.plist"
	printf 'APPL????' > "$1/Contents/PkgInfo"
	cp ../icons/usb.icns "$1/Contents/Resources/AppIcon.icns"
	cp ../icons/SdCard.icns "$1/Contents/Resources/SdCard.icns"   # sd7h: the SD card targets' icon
	chmod 755 "$1/Contents/MacOS/USBInstallerMaker"
	echo "built $1"
}
mk "USB Installer Maker.app" USBInstallerMaker Info.plist
mkdir -p "Apple Silicon"
mk "Apple Silicon/USB Installer Maker.app" USBInstallerMaker.arm64 Info-applesilicon.plist
