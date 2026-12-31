#!/bin/sh
# Acer 5920G, Mac OS X Lion 10.7.x only: install the codeless audio anchor kext into the Lion volume's
# /System/Library/Extensions so that Lion's own kextcache always puts IOAudioFamily (and its dependency
# OSvKernDSPLib) into the kernelcache. OpenCore (KernelCache Mkext = prelinked on Darwin 11) can then link
# VoodooHDA-5920G into that kernelcache. Nothing of Apple's is modified.
#
# Usage: sudo sh install-lion-audio-anchor.command [/Volumes/<Lion volume>]   (default: /)
#        sudo sh install-lion-audio-anchor.command --remove [/Volumes/<Lion volume>]
# Exit codes: 0 done, 1 bad target / not Lion, 2 copy failed, 3 cache check failed.

KEXT=Acer5920G-LionAudioAnchor.kext
HERE=$(cd "$(dirname "$0")" && pwd)
REMOVE=0
if [ "$1" = "--remove" ]; then REMOVE=1; shift; fi
VOL=${1:-/}
VOL=${VOL%/}; [ -z "$VOL" ] && VOL=/

if [ "$(id -u)" != "0" ]; then echo "The Lion audio anchor was not installed: this script needs administrator rights. Use Install Acer EFI (Extras…) instead. Nothing was changed."; exit 1; fi
VER=$(defaults read "$VOL/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null)
case "$VER" in
  10.7|10.7.*) ;;
  *) echo "The Lion audio anchor was not installed: $VOL has Mac OS X ${VER:-(unknown)}, and the anchor is for Lion (10.7) only. Nothing was changed."; exit 1 ;;
esac
if [ $REMOVE = 1 ]; then echo "Removing the Lion audio anchor from ${VOL}…"; else echo "Installing the Lion audio anchor on ${VOL}…"; fi
SLE="$VOL/System/Library/Extensions"
# 1529v: another system's Lion volume: hold this system's kextd off it while writing, then stamp Lion's kernelcache
# newer than its S/L/E and mach_kernel (same as install-acer-extras.command)
foreign_guard_on() {      # $1 = volume root
	local d="$1/private/var/run" t
	mkdir -p "$d" || return 1
	t="$d/.installd.commit.pid.$$"
	echo $$ > "$t" && mv -f "$t" "$d/installd.commit.pid" || { rm -f "$t"; return 1; }
	sleep 6
}
foreign_guard_off() {     # only our own file goes
	p="$1/private/var/run/installd.commit.pid"
	[ -f "$p" ] && [ "$(cat "$p" 2>/dev/null)" = "$$" ] && rm -f "$p"
	return 0
}
kc_stamp_lion() {         # $1 = Lion volume root; kernelcache mtime = max(S/L/E + 1, mach_kernel + 1)
	local kc="$1/System/Library/Caches/com.apple.kext.caches/Startup/kernelcache" sle="$1/System/Library/Extensions" mk="$1/mach_kernel" a b t
	[ -f "$kc" ] || { echo "  There is no kernel cache on $1 yet; Lion builds it at its next start."; return 0; }
	a=$(stat -f %m "$sle") || return 1
	b=$(stat -f %m "$mk" 2>/dev/null || echo 0)
	if [ "$b" = $((a + 1)) ]; then touch "$sle" || return 1; a=$(stat -f %m "$sle") || return 1; fi
	t=$((a + 1)); [ $((b + 1)) -gt $t ] && t=$((b + 1))
	/usr/bin/perl -e 'utime($ARGV[0], $ARGV[0], $ARGV[1]) or exit 1' "$t" "$kc" || return 1
	[ "$(stat -f %m "$kc")" = "$t" ] || { echo "  The kernel cache's date could not be set, so another system's kextd may rebuild it. Run Extras again from Lion itself."; return 1; }
	echo "  Kernel cache dated $t (S/L/E $a, mach_kernel $b), so no other system's kextd rebuilds it."
}
if [ "$VOL" != "/" ]; then foreign_guard_on "$VOL" || { echo "The Lion audio anchor was not installed: this system's kextd could not be held off $VOL. Try again in a minute. Nothing was changed."; exit 2; }; trap 'foreign_guard_off "$VOL"' EXIT; fi

if [ $REMOVE = 1 ]; then
  rm -rf "$SLE/$KEXT"
  [ "$VOL" = "/" ] && touch "$SLE"   # never touch another volume's S/L/E: that volume's own kcheal job rebuilds
  echo "Removed $SLE/$KEXT."
else
  [ -d "$HERE/$KEXT" ] || { echo "The Lion audio anchor was not installed: $KEXT is missing from $HERE. Open the disk image again and try again. Nothing was changed."; exit 2; }
  rm -rf "$SLE/$KEXT"
  ditto "$HERE/$KEXT" "$SLE/$KEXT" || { echo "The Lion audio anchor was not installed: the copy to $SLE failed (is the disk full?). Free some space and try again."; exit 2; }
  # kextcache omits kexts that are not owned by root:wheel or are group/world writable ("not authentic").
  chown -R root:wheel "$SLE/$KEXT"
  find "$SLE/$KEXT" -type d -exec chmod 755 {} \;
  find "$SLE/$KEXT" -type f -exec chmod 644 {} \;
  [ "$VOL" = "/" ] && touch "$SLE"
  echo "Installed $SLE/$KEXT."
fi

if [ "$VOL" != "/" ]; then
  kc_stamp_lion "$VOL"; foreign_guard_off "$VOL"
  # Never build Lion's cache with another release's kextcache. Lion's kextd sees the newer /S/L/E date and
  # rebuilds on the next Lion boot; the anchor takes effect on the Lion boot after that.
  echo "Lion rebuilds its kernel cache itself at its next start, and has sound from the start after that."
  exit 0
fi

# Running on Lion itself: rebuild now (kext_tools-268: -system-prelinked-kernel = -local-root + every loaded kext).
kextcache -system-prelinked-kernel
kextcache -u / >/dev/null 2>&1

[ $REMOVE = 1 ] && exit 0

# Proof before reboot: build an uncompressed test cache with the same filter and look for the libraries in
# its prelink info. -all-loaded is left out on purpose, so a pass proves the anchor, not this boot, put them there.
KD=$(mktemp -d /tmp/acer5920g-kc.XXXXXX) || { echo "The anchor is installed, but it could not be checked: /tmp may be full. Free some space, then run Extras again from Install Acer EFI."; exit 3; }   # instmp2
T=$KD/kc
kextcache -arch x86_64 -local-root -K /mach_kernel -uncompressed -c "$T" /System/Library/Extensions >/dev/null 2>&1
OK=0
for ID in com.apple.iokit.IOAudioFamily com.apple.kext.OSvKernDSPLib org.aspire5920g.LionAudioAnchor; do
  # review: match the kext's own CFBundleIdentifier value, not any key (the anchor's OSBundleLibraries name IOAudioFamily too)
  if ID="$ID" perl -0777 -ne 'exit(/<key>CFBundleIdentifier<\/key>\s*<string(?:\s+ID="\d+")?>\Q$ENV{ID}\E<\/string>/ ? 0 : 1)' "$T" 2>/dev/null; then echo "In the test kernel cache: $ID"; else echo "Missing from the test kernel cache: $ID"; OK=3; fi
done
rm -rf "$KD"
if [ $OK = 0 ]; then echo "Restart: Lion has sound from the next start."
else echo "The anchor is installed, but the test kernel cache lacks the parts listed above, so sound may still be missing. Restart, then run Extras again from Install Acer EFI."; fi

exit $OK
