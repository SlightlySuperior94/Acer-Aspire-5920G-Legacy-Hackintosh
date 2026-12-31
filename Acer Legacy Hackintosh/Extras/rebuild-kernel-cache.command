#!/bin/bash
# Acer Aspire 5920G - rebuild the kernel cache so OpenCore can link the 5920G kexts into it (OS X 10.7 - 10.11).
#
# Why: 10.10 and 10.11 boot only from their prelinked kernel, and OpenCore links the injected kexts (VoodooHDA,
# ACPIBacklight, BCM5722D) into that cache at boot. Their libraries (IOAudioFamily, IOGraphicsFamily,
# IONetworkingFamily) are in the cache only if they were loaded when the cache was last built: kextcache adds every
# kext loaded at that moment (kext_tools 384/426: "-all-loaded" / "-system-prelinked-kernel"). The cache the
# installer leaves was built without them, so after a fresh install audio, the brightness slider and Ethernet stay
# off until this has run once. Nothing is copied into /System/Library/Extensions; this only rebuilds Apple's cache.
#
# Run it from the installed 10.7 - 10.11 system (double-click, or: sh rebuild-kernel-cache.command), then restart.
# 26 Nov (on request): Lion too. Its cache (Startup/kernelcache) lacked IOGraphicsFamily,
# IONetworkingFamily and IOAudioFamily (14 Nov OpenCore logs 141022 / 143812), and forcing OpenCore to add them broke
# Lion's own later links; a cache Lion builds itself while they are loaded has them, as 10.9.5's had (26 Nov logs).
# Run it once on Lion booted with the main (cacheless) config, then the Mkext / installed-mkext config has backlight,
# Ethernet and VoodooHDA there. On 10.5 / 10.6 there is nothing to rebuild; the script says so and stops.

DARWIN=$(uname -r | cut -d. -f1)
echo "Rebuilding the kernel cache so OpenCore can add the 5920G drivers at start-up…"
echo "System: $(sw_vers -productVersion 2>/dev/null) (Darwin $DARWIN)"
echo
if [ "$DARWIN" -lt 11 ] 2>/dev/null; then
    echo "Nothing to rebuild on Mac OS X 10.4 to 10.6: the 5920G configs load the drivers at start-up without a kernel cache."
    exit 0
fi
if [ "$DARWIN" -gt 15 ] 2>/dev/null; then
    echo "This is for OS X 10.7 to 10.11 only. Nothing was changed."
    exit 0
fi
missing=""
for k in com.apple.iokit.IOAudioFamily com.apple.iokit.IOGraphicsFamily com.apple.iokit.IONetworkingFamily; do
    kextstat -b "$k" 2>/dev/null | grep -q "$k" || missing="$missing $k"
done
if [ -n "$missing" ]; then
    echo "The kernel cache was not rebuilt: these are not loaded right now, and they have to be loaded while it is built:$missing"
    echo "Start up normally (not Safe Boot, not from the installer) with the 5920G main config, then open this again."
    exit 1
fi
echo "Your administrator password is needed once, to rebuild the kernel cache."
sudo -v || { echo "Stopped. Nothing was changed: the administrator password was not accepted."; exit 1; }
sudo touch /System/Library/Extensions 2>/dev/null   # 10.11 with System Integrity Protection refuses this: not needed there
echo "Rebuilding the kernel cache…"
R=0; sudo kextcache -u / || R=1
[ "$DARWIN" = 15 ] && { R=0; sudo kextcache -i / || R=1; }   # 10.11: -u can find nothing to do, -i always rebuilds
[ $R = 0 ] || { echo; echo "The kernel cache could not be rebuilt: kextcache reported an error (above). Nothing else was changed. Restart, then try again."; exit 1; }
for f in /System/Library/PrelinkedKernels/prelinkedkernel /System/Library/Caches/com.apple.kext.caches/Startup/kernelcache; do
    [ -f "$f" ] && echo "Cache: $f  $(ls -l "$f" | awk '{print $6, $7, $8}')"
done
echo
echo "Rebuilt the kernel cache. Restart now: from the next start-up OpenCore adds VoodooHDA, ACPIBacklight and BCM5722D to it."
echo "Rebuild it again after a system update (the update rebuilds the cache without them)."
