#!/bin/bash
# Picker Size 8730G.command 1.3 (24 Dec 2026): how big OpenCore's picker is on the Aspire 8730G.
#   status       PICKER:size=1080|800|none, PICKER:hidpi=on|off|none and PICKER:look=1600|1x|hidpi|800|none, no change (needs an administrator: the config is on the EFI partition)
#   1600         the standard since 24 Dec 2026: 1920x1080, everything 1.2 times as big, like a 1600x900 screen (OpenCanopy-1600.efi).
#                1080 and hidpi-off mean the same (older panes call hidpi-off)
#   1x           1920x1080, small (the plain OpenCanopy.efi)      hidpi-on   1920x1080, double size (OpenCanopy-1600.efi, UIScale -1)
#   800          1280x800, the way back (the plain OpenCanopy.efi, no 1920x1080 driver)
#                Each sets it in EFI/OC/config.plist of this Mac's EFI; exit 0 done, 3 already so, 1 failed
#   "HiDPI on" or "Size 1x" in the 1920x1080 driver's Comment marks a choice: Install Acer EFI carries it into a new EFI (picker_keep).
#   Without a verb: a small menu. It takes effect at the next start.
# Every answer is also written to STATE (HiDPI: on|off|none) and STATE2 (the look, as in PICKER:look), readable without a password: the Acer pane's Display tab reads them.
# The pane runs this text with bash -c as root, so nothing may depend on the folder this file is in.
# The edit is made and checked in a private copy. Then the old config is kept as EFI/OC/config-before-picker.plist and the new one
# takes its place, each written under another name and compared first. A failure leaves config.plist as it was.
PB=/usr/libexec/PlistBuddy; OCG=4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102; DRV=PickerMode-8730G.efi; OLD=OpenCanopy.efi; NEW=OpenCanopy-1600.efi
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
STATE="/Library/Application Support/Acer5920G/picker-hidpi"; STATE2="${STATE%/*}/picker-look"
HERE=""; case "$0" in */*.command) HERE=$(cd "$(dirname "$0")" && pwd) ;; esac
MOUNTED=""; T=""; CFG=""
say() { echo "$*" >&2; }
finish() { trap '' HUP INT TERM; [ -z "$T" ] || rm -rf "${T:?}"; [ -z "$MOUNTED" ] || diskutil unmount "$EFIDEV" >/dev/null 2>&1 || { sleep 1; diskutil unmount "$EFIDEV" >/dev/null 2>&1; }; exit "$1"; }
die() { say "$1"; echo "PICKER:result=fail"; finish 1; }
trap 'finish 1' HUP INT TERM
keep() { echo "$2" > "$1.new" 2>/dev/null && chmod 644 "$1.new" && mv -f "$1.new" "$1" || rm -f "$1.new"; }
answer() {	# look: 1600 1x hidpi 800 none
	local z=1080 h=off
	case "$1" in hidpi) h=on ;; 800) z=800 ;; none) z=none; h=none ;; esac
	echo "PICKER:size=$z"; echo "PICKER:hidpi=$h"; echo "PICKER:look=$1"
	mkdir -p "${STATE%/*}" 2>/dev/null && { keep "$STATE" $h; keep "$STATE2" "$1"; }
}
pb() { "$PB" -c "$1" "$C" >/dev/null 2>&1; }
get() { "$PB" -c "Print $1" "$C" 2>/dev/null; }

V=$1
if [ -z "$V" ]; then
	echo "Picker size on the Aspire 8730G"; echo "  1  Standard (looks like 1600x900)"; echo "  2  Small (1920x1080)"; echo "  3  Large (HiDPI, double size, slower)"; echo "  4  1280x800"; echo "  Return  change nothing"
	printf "Your choice: "; read -r a
	case "$a" in 1) V=1600 ;; 2) V=1x ;; 3) V=hidpi-on ;; 4) V=800 ;; *) echo "Nothing changed."; exit 0 ;; esac
fi
case "$V" in 1080|hidpi-off) W=1600 ;; hidpi-on) W=hidpi ;; status|1600|1x|800) W=$V ;; *) say "usage: $0 status|1600|1x|hidpi-on|hidpi-off|800"; exit 2 ;; esac
[ "$(id -u)" = 0 ] || { say "This step needs an administrator password."; exec sudo /bin/bash "$0" "$V"; }

# The EFI this Mac started from first, then the one on the disk of the running system: after a start from the USB stick (its EFI
# has no such driver) the internal one is meant. The first one whose config names the driver is used.
efis() {
	local guid id parent store
	guid=$(nvram "$OCG:boot-path" 2>/dev/null | sed -n 's/.*HD([0-9]*,GPT,\([0-9A-Fa-f-]\{36\}\),.*/\1/p' | head -1)
	if [ -n "$guid" ]; then
		for id in $(diskutil list 2>/dev/null | grep -o 'disk[0-9]*s[0-9]*$'); do
			diskutil info "$id" 2>/dev/null | grep -i "Partition UUID: *$guid" >/dev/null && { echo "$id"; break; }
		done
	fi
	store=$(diskutil info / 2>/dev/null | sed -n 's/^ *APFS Physical Store: *//p' | head -1)
	[ -n "$store" ] || store=$(diskutil info / 2>/dev/null | sed -n 's/^ *Device Identifier: *//p' | head -1)
	parent=$(diskutil info "$store" 2>/dev/null | sed -n 's/^ *Part of Whole: *//p' | head -1)
	[ -z "$parent" ] || diskutil list "$parent" 2>/dev/null | awk '/ EFI /{print $NF; exit}'
}
where() { mount | sed -n "s|^/dev/$EFIDEV on \(.*\) (.*|\1|p" | head -1; }
L=$(efis); [ -n "$L" ] || die "Could not find the EFI partition this Mac started from."
SEEN=""
for EFIDEV in $L; do
	M=$(where); MOUNTED=""
	if [ -z "$M" ]; then diskutil mount "$EFIDEV" >/dev/null 2>&1 || continue; MOUNTED=1; M=$(where); fi
	CFG="$M/EFI/OC/config.plist"
	if [ -n "$M" ] && [ -f "$CFG" ]; then SEEN=1; grep "$DRV" "$CFG" >/dev/null && break; fi
	CFG=""; [ -z "$MOUNTED" ] || diskutil unmount "$EFIDEV" >/dev/null 2>&1; MOUNTED=""
done
if [ -z "$CFG" ]; then
	[ -n "$SEEN" ] || die "Could not read EFI/OC/config.plist on the EFI partition."
	answer none; [ "$V" = status ] && finish 0; die "This EFI has no 1920x1080 picker. It is only for the Aspire 8730G."
fi
T=$(mktemp -d /tmp/pickersize.XXXXXX) || die "No room for a working copy."
C="$T/config.plist"; cp "$CFG" "$C" && cmp -s "$CFG" "$C" || die "Could not read config.plist."

I=""; J=""; n=0
while p=$(get ":UEFI:Drivers:$n:Path"); do case "$p" in "$DRV") I=$n ;; "$OLD"|"$NEW") [ -n "$J" ] || J=$n ;; esac; n=$((n + 1)); done
if [ -z "$I" ]; then answer none; [ "$V" = status ] && finish 0; die "This EFI has no 1920x1080 picker. It is only for the Aspire 8730G."; fi
[ -n "$J" ] || die "This EFI does not use the graphical picker. Nothing changed."
canopy=$(get ":UEFI:Drivers:$J:Path")
now=800
if [ "$(get ":UEFI:Drivers:$I:Enabled")" = true ] && [ "$(get :UEFI:Output:Resolution)" = 1920x1080 ]; then
	now=1x; [ "$(get :UEFI:Output:UIScale)" = -1 ] && now=hidpi; [ "$canopy/$now" = "$NEW/1x" ] && now=1600
fi
[ "$V" = status ] && { answer $now; finish 0; }
[ "$V" = hidpi-off ] && [ $now != hidpi ] && { answer $now; say "The picker is set to that already."; finish 3; }
on=true; res=1920x1080; ui=1; can=$OLD; cm="Picker at 1920x1080. HiDPI off."
case "$W" in
	1600) can=$NEW ;;
	1x) cm="Picker at 1920x1080. Size 1x." ;;
	hidpi) ui=-1; [ -f "$M/EFI/OC/Drivers/$NEW" ] && can=$NEW; cm="Picker at 1920x1080. HiDPI on." ;;
	800) on=false; res=1280x800; ui=0 ;;
esac
cm="$cm Change: Extras, Picker Size 8730G"
if [ $W = 1600 ] && [ ! -f "$M/EFI/OC/Drivers/$NEW" ]; then	# an EFI from before 1.3
	[ "$V" = 1600 ] && die "This EFI is older and has no standard size picker yet. Install the EFI again first."
	W=1x; can=$OLD
fi
[ -f "$M/EFI/OC/Drivers/$can" ] || die "The picker's file $can is missing on this EFI. Install the EFI again first."
want="$on/$res/$ui/$cm/$can"
state() { echo "$(get ":UEFI:Drivers:$I:Enabled")/$(get :UEFI:Output:Resolution)/$(get :UEFI:Output:UIScale)/$(get ":UEFI:Drivers:$I:Comment")/$(get ":UEFI:Drivers:$J:Path")"; }
if [ "$(state)" = "$want" ]; then
	answer $W; say "The picker is set to that already."; finish 3
fi
[ -f "$M/EFI/OC/Drivers/$DRV" ] || [ $W = 800 ] || die "The picker's 1920x1080 driver is missing on this EFI. Install the EFI again first."
pb "Set :UEFI:Drivers:$I:Enabled $on" && pb "Set :UEFI:Output:Resolution $res" && pb "Set :UEFI:Output:UIScale $ui" && pb "Set :UEFI:Drivers:$I:Comment $cm" && pb "Set :UEFI:Drivers:$J:Path $can" || die "Could not edit the config. Nothing changed."
[ "$(state)" = "$want" ] && plutil -lint "$C" >/dev/null 2>&1 || die "The edited config did not pass its check. Nothing changed."
for v in "$HERE/ocvalidate" "$HERE/../Utilities/ocvalidate"; do
	[ -n "$HERE" ] && [ -x "$v" ] || continue
	"$v" "$C" >/dev/null 2>&1 || die "OpenCore's own check refused the edited config. Nothing changed."; break
done
O="$M/EFI/OC/config-before-picker.plist"
swap() { cp "$1" "$2.new" && cmp -s "$1" "$2.new" && mv -f "$2.new" "$2" && cmp -s "$1" "$2"; }     # source, target on the EFI
cp "$CFG" "$T/old.plist" && swap "$T/old.plist" "$O" || { rm -f "$O.new"; die "No room on the EFI partition for a copy of the old config. Nothing changed."; }
if ! swap "$C" "$CFG"; then
	rm -f "$CFG.new"; cmp -s "$T/old.plist" "$CFG" || cp "$T/old.plist" "$CFG"
	cmp -s "$T/old.plist" "$CFG" && die "Could not write the new config. The old one is in place."
	die "Could not write config.plist. Before you restart, copy config-before-picker.plist to config.plist in EFI/OC."
fi
sync; answer $W; echo "PICKER:result=ok"; say "Done. It takes effect at the next start."; finish 0
