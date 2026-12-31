#!/bin/bash
# tiger-apple.command (30 Dec 2026, from tiger-1): Apple's own 10.4.11 kernel, start-up file and drivers ("system"), and Apple's NVIDIA driver for the
# 8600M GS ("nvidia"), on another volume's Tiger. For the Aspire 5920G, from OS X 10.6 to macOS 12. The preference pane's switches and the installer use:
#   list                             no root. One line per 10.4.11 volume: volume <tab> system <tab> nvidia, each on (put in by us), off (lacking),
#                                    own (Apple's is there already) or na (another graphics card). Nothing at all where these fixes can't be used
#   on|off <volume> system|nvidia    root. "nvidia" stands on "system": its on brings system along, and system's off takes nvidia out too
#   setup <volume>                   root, the installer: both, but not what was switched off by hand
# on/off end with 0 (done), 1 (failed, what it changed was put back) or 3 (can't be done here), and the last line says so.
# A distribution's kernel doesn't take our clock patch for the T9300, and its extras can replace or delete Apple's drivers. The files come from Apple's
# Software Update server and count only when their SHA-256 is the recorded one. Every old file is kept in "Tiger-1 backup" on that volume.
MODE=$1; T=${2%/}; PART=$3; HERE=$(cd "$(dirname "$0")" && pwd); A="$HERE/tiger_apple.py"; NAME=$(basename "$T")
S=http://swcdn.apple.com/content/downloads
system="$S/19/05/zzz061-4049/W3bK3CTB9kRSwr5HWcWWbKDMQq9DPhyvkY/MacOSXUpdCombo10.4.11Intel.tar"
nvidia="$S/01/30/061-3996/vJqgLxgcGdTk5spkHRvVRkyZqvpnN75JPv/MacBookProSoftwareUpdate1.2.tar"
case "$MODE $PART" in "list "|"setup "|"on system"|"on nvidia"|"off system"|"off nvidia") ;; *) echo "Use: list, setup <volume>, or on|off <volume> system|nvidia."; exit 3 ;; esac
no() { [ "$MODE" = list ] || echo "  $1"; case $MODE in on|off) exit 3 ;; esac; exit 0; }       # can't be done here: the installer just goes on
tiger() { [ "$(cd "$1/" 2>/dev/null && pwd -P)" != / ] && grep -A1 '<key>ProductVersion</key>' "$1/System/Library/CoreServices/SystemVersion.plist" 2>/dev/null | grep -q '<string>10\.4\.11</string>'; }
# the board's own PCI numbers: Acer board 1025:0121. The model name in OpenCore plays no part
IOR=$(ioreg -lw0 2>/dev/null | grep '"compatible" = <')
case "$IOR" in *'"pci1025,121"'*) ;; *) [ "$MODE" = setup ] && exit 0; no "These Tiger fixes are for the Aspire 5920G only." ;; esac
nv=""; echo "$IOR" | grep -qE '"pci10de,(425|40[0-9a-f])"' && nv=nv
PY=""; for p in /usr/bin/python2.7 /usr/bin/python2.6 /usr/bin/python; do [ -x $p ] && $p -c 'import sys; sys.exit(sys.version_info[:2] < (2, 6))' 2>/dev/null && { PY=$p; break; }; done
[ -n "$PY" ] || no "The Tiger fixes need OS X 10.6 to macOS 12 running."
export PYTHONDONTWRITEBYTECODE=1
if [ "$MODE" = list ]; then
	for v in "${TIGER_VOLUMES:-/Volumes}"/*; do tiger "$v" && s=$($PY "$A" state "$v" $nv 2>/dev/null) && printf '%s\t%s\n' "$v" "$s"; done; exit 0
fi
tiger "$T" || no "No Mac OS X 10.4.11 on ${T:-that volume}, or it is the system that is running. Start another one."
[ "$PART$nv" != nvidia ] || no "This graphics card isn't one Apple's Tiger driver for the 8600M knows."
[ "$(id -u)" = 0 ] && [ -w "$T" ] || no "$NAME can't be written to from here."
L=/var/run/tiger-apple.lock      # one at a time. After a crash the old number in it is nobody's
mkdir $L 2>/dev/null || { kill -0 "$(cat $L/pid 2>/dev/null)" 2>/dev/null && no "The Tiger fixes are being changed already. Try again when that is done."; }
echo $$ > $L/pid; W=""
trap '[ -z "$W" ] || rm -rf "$W"; rm -f $L/pid; rmdir $L 2>/dev/null' EXIT; trap 'exit 1' INT TERM HUP
# with "ignore ownership" on, Apple's files would belong to nobody and 10.4 would refuse the drivers
diskutil info "$T" 2>/dev/null | grep -i -q 'Owners: *Disabled' && diskutil enableOwnership "$T" >/dev/null 2>&1
if [ "$MODE" = off ]; then
	$PY "$A" out "$T" $PART || { echo "  Not everything on $NAME could be put back."; exit 1; }
	[ $PART != system ] || [ ! -f "$T/System/Library/CoreServices/boot.efi" ] || bless --folder "$T/System/Library/CoreServices" --file "$T/System/Library/CoreServices/boot.efi" >/dev/null 2>&1
	sync; exit 0
fi
s=$($PY "$A" state "$T" $nv) || no "$NAME could not be read."
case $MODE in
	setup) N=$($PY "$A" need "$T" $nv) || exit 0; [ -n "$N" ] || { echo "  $NAME: Apple's own 10.4.11 kernel and drivers are in place, or were switched off by hand."; exit 0; } ;;
	on)	N=""; case $s in off*) N=system ;; esac; [ $PART = system ] || case $s in *off) N="$N nvidia" ;; esac
		[ -n "$N" ] || { echo "  $NAME has it already."; exit 0; } ;;
esac
bad() { echo "  $1"; [ "$MODE" = setup ] && { echo "  The installer tries again the next time it sets this system up."; exit 0; }; exit 1; }
free=$(df -k "$T" | awk 'END { for (i = 1; i <= NF; i++) if ($i ~ /%$/) { print $(i - 1); exit } }')
[ "${free:-0}" -gt 307200 ] 2>/dev/null || no "$NAME has less than 300 MB free, so Apple's 10.4.11 parts were not put on it."
# netfetch-block 1 (30 Dec 2026): our own downloader where it is installed and root's alone. Else the system's curl, which is as good here: Apple serves
# both files over plain HTTP, and the SHA-256 decides
nf="/Library/Application Support/Acer5920G/net"
if [ -f "$nf/netfetch.sh" ] && [ -z "$(find "$nf/.." "$nf" "$nf"/* "$nf"/bin/* -prune \( -type l -o ! -user 0 -o -perm -020 -o -perm -002 \) -print 2>&1 | head -1)" ]; then . "$nf/netfetch.sh"; nf_init "$nf" || :; fi
W=$(mktemp -d /tmp/tigerapple.XXXXXX) || bad "There is no room for the download."
set -o pipefail
for k in $N; do
	case $k in system) u=$system; w="Apple's 10.4.11 kernel, drivers and start-up file (347 MB from Apple)" ;; *) u=$nvidia; w="Apple's NVIDIA driver for the 8600M GS (16 MB from Apple)" ;; esac
	echo "  $NAME: getting $w..."
	mkdir "$W/$k" || bad "There is no room for the download."
	curl -fsS --connect-timeout 20 -Y 2000 -y 60 -m 3600 "$u" | $PY "$A" get $k "$W/$k" || bad "It could not be fetched, so that part of $NAME was not changed."
	$PY "$A" put "$T" "$W/$k" || bad "That part of $NAME is as it was before."
	[ $k != system ] || bless --folder "$T/System/Library/CoreServices" --file "$T/System/Library/CoreServices/boot.efi" >/dev/null 2>&1
done
sync; echo "  $NAME: done."; exit 0
