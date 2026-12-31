#!/bin/bash
# apply-system-patches.command - one run, offline: OpenCore Legacy Patcher's root patches for this laptop.
#   macOS 12 - 26 on the Latitude E6230 (HD 4000 graphics; on 14+ also OCLP's Legacy Wireless, on 26 Modern Audio),
#   macOS 11 - 26 on the Acer / Dell Santa Rosa laptops (GeForce Tesla / GMA X3100 graphics, USB 1.1, Wi-Fi, audio).
#   Big Sur 11 on the E6230 and every Mac OS X up to 10.15 need nothing here.
# What it does:
#   1. finds OCLP's own installer (OpenCore-Patcher-<version>.pkg, which carries all of OCLP's root-patch payloads) in
#      OCLP/ next to this script or one folder up, checks its SHA-256 against OCLP-SHA256.txt beside it;
#   2. installs it when /Library/Application Support/Dortania/OpenCore-Patcher.app is missing or another version;
#   3. runs OCLP's root patcher (OpenCore-Patcher --patch_sys_vol): OCLP itself detects the hardware and decides
#      which patches this Mac needs, exactly as its "Post-Install Root Patch" button does;
#   4. asks to restart.
# Needs the EFI's macOS 12+ (E6230) / SIERRA-TAHOE (Acer) config: SIP 0x803, SecureBootModel Disabled, AMFIPass.
# OCLP downloads a Kernel Debug Kit itself where a patch needs one (GeForce Tesla on 13+): that step needs internet.
# Undo: OpenCore-Patcher.app > Post-Install Root Patch > Revert Root Patches. Log: ~/Library/Logs/apply-system-patches.log
set -u
DIR="$(cd "$(dirname "$0")" && pwd)"
LOG="$HOME/Library/Logs/apply-system-patches.log"
mkdir -p "$(dirname "$LOG")"
exec > >(tee -a "$LOG") 2>&1
echo "Applying the graphics patches (OpenCore Legacy Patcher) on $(sw_vers -productName 2>/dev/null) $(sw_vers -productVersion) ($(sw_vers -buildVersion)), $(date)…"
die() { echo; echo "Not patched: $*"; echo; exit 1; }
# 1530 (owner: never "this Mac" for a hackintosh; as menubar/mon_names.h): what this machine is called in user text
this_name() {        # this_name [lower]: This Laptop / This Hackintosh / This PC, "This Mac" on a real Mac; 1 in 40 a nickname
	if [ -z "${THIS_KIND:-}" ]; then
		if ioreg -lp IODeviceTree -d 3 2>/dev/null | grep '"firmware-vendor"' | tr 'A-F' 'a-f' | grep -q '4100700070006c006500' \
		   && ! ioreg -rc VirtualSMC 2>/dev/null | grep -q VirtualSMC && ! ioreg -rc FakeSMC 2>/dev/null | grep -q FakeSMC \
		   && ! ioreg -rc SMC5920G 2>/dev/null | grep -q SMC5920G; then THIS_KIND=mac
		elif ioreg -rc AppleSmartBattery 2>/dev/null | grep -q AppleSmartBattery || ioreg -rc SMC5920G 2>/dev/null | grep -q SMC5920G; then THIS_KIND=laptop
		else THIS_KIND=hack; fi
		THIS_EGG=""
		[ "$THIS_KIND" = laptop ] && [ $((RANDOM % 40)) = 0 ] && case $((RANDOM % 4)) in
			0) THIS_EGG="This HackBook" ;; 1) THIS_EGG="This HackBook Pro" ;; 2) THIS_EGG="This Thick Boi" ;; *) THIS_EGG="Lappy" ;; esac
	fi
	n="This Hackintosh"; [ "$THIS_KIND" = laptop ] && n="This Laptop"; [ "$THIS_KIND" = mac ] && n="This Mac"
	[ -n "$THIS_EGG" ] && n=$THIS_EGG
	[ "${1:-}" = lower ] && case $n in Lappy) ;; *) n="this ${n#This }" ;; esac
	echo "$n"
}

DAR=$(uname -r | cut -d. -f1)
if [ "$DAR" -lt 20 ]; then
	echo "Nothing was changed: OCLP's root patches are for macOS 11 and later, and this release (Darwin $DAR) needs none."
	exit 0
fi

# lpeng4 (16 Dec): the LegacyPatch engine 0.3.0 first (rootless-first: it skips sets that already work, no OCLP app
# install). It needs its sliced payloads (LegacyPatch-Payloads.dmg, beside the zips). When the engine is missing, has no
# payloads, or says it is not ready, OCLP's own installer below runs as before.
LP=""
for d in "$DIR/LegacyPatch" "$DIR/Extras/LegacyPatch" "$DIR/../Extras/LegacyPatch"; do [ -x "$d/legacypatch" ] && { LP="$d"; break; }; done
PAY=""
for p in "$DIR/OCLP/LegacyPatch-Payloads.dmg" "$DIR/Extras/OCLP/LegacyPatch-Payloads.dmg" "/Library/Application Support/LegacyPatch/LegacyPatch-Payloads.dmg" "$DIR/LegacyPatch-Payloads.dmg" "$DIR/../LegacyPatch-Payloads.dmg" "$DIR/../../LegacyPatch-Payloads.dmg" "$DIR/../../Extras/OCLP/LegacyPatch-Payloads.dmg" "$HOME/Downloads/LegacyPatch-Payloads.dmg"; do
	[ -f "$p" ] && { PAY="$p"; break; }
done
[ -n "$LP" ] && [ -z "$PAY" ] && echo "LegacyPatch payload image not found here: start this from the disk image, which has it. Using OCLP's own installer instead."
if [ -n "$LP" ] && [ -n "$PAY" ]; then
	echo "LegacyPatch engine with ${PAY}…"
	L="/Library/Application Support/LegacyPatch"
	sudo mkdir -p "$L" && sudo cp "$LP/legacypatch" "$LP/legacypatch.x86_64" "$LP/lpdata.txt" "$LP/mfdata.txt" "$L/" && sudo chmod 755 "$L/legacypatch" "$L/legacypatch.x86_64" \
	&& { [ ! -f "$LP/kdk-local.command" ] || { sudo cp "$LP/kdk-local.command" "$L/" && sudo chmod 755 "$L/kdk-local.command"; }; } \
	&& { [ "$PAY" = "$L/LegacyPatch-Payloads.dmg" ] || { sudo cp "$PAY" "$L/" && { [ ! -f "${PAY%.dmg}.SHA256SUMS" ] || sudo cp "${PAY%.dmg}.SHA256SUMS" "$L/"; } \
	     && sudo chmod 644 "$L/LegacyPatch-Payloads.dmg" && PAY="$L/LegacyPatch-Payloads.dmg"; }; } \
	&& sudo chown -R root:wheel "$L" \
	&& { sudo /usr/bin/xattr -dr com.apple.quarantine "$L" 2>/dev/null || :; } \
	&& sudo cp "$LP/org.aspire5920g.legacypatchd.plist" /Library/LaunchDaemons/ \
	&& sudo chown root:wheel /Library/LaunchDaemons/org.aspire5920g.legacypatchd.plist \
	&& sudo chmod 644 /Library/LaunchDaemons/org.aspire5920g.legacypatchd.plist \
	|| die "the LegacyPatch engine could not be copied into $L (see above). Nothing was patched."
	V=$(sudo "$L/legacypatch" validate --payloads "$PAY" 2>&1); echo "$V" | grep '^LP:check_' || echo "$V"
	# 0.4.8: files made for another point release (e.g. macOS 26.3 with the 26.7 graphics files) can end in a login crash loop: stop, no fallback
	H=$(echo "$V" | sed -n 's/^LP:check_host_os=fail://p'); [ -z "$H" ] || die "$H. Nothing was patched."
	if echo "$V" | grep -q '^LP:ready=1'; then
		echo "Patching with the LegacyPatch engine. This takes a few minutes; do not close this window."
		if sudo "$L/legacypatch" patch --yes --payloads "$PAY"; then
			echo; printf "Done. Restart %s now? Type restart and press Return, or just Return to restart later: " "$(this_name lower)"
			read a; case "$a" in restart|RESTART|Restart) sudo /sbin/shutdown -r now ;; esac
			exit 0
		fi
		echo "The LegacyPatch engine reported an error (above). Trying OpenCore Legacy Patcher instead…"
	else
		echo "The LegacyPatch engine is not ready here (the reasons are above). Trying OpenCore Legacy Patcher instead…"
	fi
fi

PKG=""
for d in "$DIR/OCLP" "$DIR/../OCLP" "$DIR/Extras/OCLP" "$DIR/../../Extras/OCLP"; do
	for p in "$d"/OpenCore-Patcher-*.pkg; do [ -f "$p" ] && { PKG="$p"; break 2; }; done
done
[ -n "$PKG" ] || die "OCLP's installer (OCLP/OpenCore-Patcher-<version>.pkg) is not next to this script. Open the disk image again and start it from there. Nothing was changed."
VER=$(basename "$PKG" .pkg | sed 's/^OpenCore-Patcher-//')
SUMF="$(dirname "$PKG")/OCLP-SHA256.txt"
echo "OpenCore Legacy Patcher $VER: $PKG"
if [ -f "$SUMF" ]; then
	WANT=$(awk -v f="$(basename "$PKG")" '$2 == f {print $1}' "$SUMF")
	echo "Checking the installer's SHA-256 (about 1 GB, this takes about a minute)…"
	GOT=$(shasum -a 256 "$PKG" | cut -d' ' -f1)
	[ -n "$WANT" ] && [ "$GOT" = "$WANT" ] || die "the SHA-256 of $(basename "$PKG") does not match OCLP-SHA256.txt, so the copy is damaged. Open the disk image again and start it from there. Nothing was changed."
	echo "  The installer is intact (SHA-256 $GOT)."
else
	# 1529i: without its checksum list the 1 GB installer was run unchecked, as root
	die "OCLP-SHA256.txt is not next to $(basename "$PKG"), so the installer cannot be checked. Open the disk image again and start it from there. Nothing was changed."
fi

APP="/Library/Application Support/Dortania/OpenCore-Patcher.app"
HAVE=$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$APP/Contents/Info.plist" 2>/dev/null)
WANTV=$(echo "$VER" | sed 's/-rc\.[0-9]*$//; s/-beta\.[0-9]*$//')
if [ -z "$HAVE" ] || [ "${HAVE%%-*}" != "$WANTV" ]; then
	echo "Your administrator password is needed to install OpenCore Legacy Patcher and patch the system."
	echo "Installing OpenCore Legacy Patcher $VER (installed now: ${HAVE:-none})…"
	sudo /usr/sbin/installer -pkg "$PKG" -target / || die "Apple's installer reported an error with $(basename "$PKG") (see above). Restart and open Graphics Patch again. The system was not patched."
else
	echo "OpenCore Legacy Patcher $HAVE is already installed."
fi
[ -x "$APP/Contents/MacOS/OpenCore-Patcher" ] || die "OpenCore-Patcher.app did not appear in /Library/Application Support/Dortania after its installer ran. Restart and open Graphics Patch again. The system was not patched."

CSR=$(nvram csr-active-config 2>/dev/null | awk '{print $2}')
echo "SIP (csr-active-config): ${CSR:-not set}"
case "$CSR" in *%03%08%00%00*|*%7f%08%00%00*|*%ff%0f%00%00*) ;; *)
	echo "  Note: OCLP needs SIP partly off (0x803). Start from this project's macOS 12+ EFI (E6230: MONTEREY-TAHOE;"
	echo "  Acer: SIERRA-TAHOE with alt-configs/config-oclp-rootpatch.plist) before patching; OCLP will say so and stop"
	echo "  if it is not." ;;
esac

echo
echo "OCLP now looks at $(this_name lower) and patches the system volume where it needs to. This takes a few minutes;"
echo "do not close this window. OpenCore-Patcher > Post-Install Root Patch > Revert Root Patches undoes it."
read -r -p "Type PATCH to patch the system, or press Return to cancel: " a
case "$a" in patch|PATCH|Patch) ;; *) echo "Stopped. The system was not patched."; exit 0 ;; esac
sudo "$APP/Contents/MacOS/OpenCore-Patcher" --patch_sys_vol
RC=$?
echo
if [ $RC -eq 0 ]; then
	echo "The system is patched. Restart to use it; after a macOS update, OCLP's own agent offers to patch again."
	read -r -p "Type RESTART to restart now, or press Return to restart later: " a
	case "$a" in restart|RESTART|Restart) sudo /sbin/shutdown -r now ;; esac
else
	echo "OCLP did not finish patching (exit $RC): its reason is above and in $LOG. Fix that, then open Graphics Patch again."
fi

