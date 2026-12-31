#!/bin/bash
# kdk-local.command 1.1 (17 Dec 2026) - installs a Kernel Debug Kit from a file already on this Mac or a plugged-in disk,
# so root patches that need a KDK (USB 1.1 / UHCI on macOS 13+, and the other kdk=1 sets) work without internet.
# Used by the pane's Downloads... sheet ("Get KDK for this macOS" tries this first) and by legacypatch's KDK check.
#   kdk-local.command find [folder...]  print KDK:file=<path>|<kdk name> for the best local match, or KDK:file=none
#   kdk-local.command install [file]    install that file (or the best match) to /Library/Developer/KDKs (admin)
# Looks beside this script, in /Library/Application Support/LegacyPatch/KDK and ~/Downloads, plus any folder named on the
# command line (the pane passes the one the user picks). 1.1: no disk-wide search; a .dmg is opened at a private random
# mount point and closed again by its own device node.
# Accepts Apple's Kernel_Debug_Kit_*.dmg and the KDK .pkg inside it. Match rule = legacypatch's: same build, else the
# newest KDK of the same macOS major that is not newer than this system. Only Apple-signed packages are installed.
# Nothing is downloaded and nothing is written except by Apple's installer into /Library/Developer/KDKs.
PATH=/usr/bin:/bin:/usr/sbin:/sbin
VER=$(sw_vers -productVersion); BUILD=$(sw_vers -buildVersion); MAJ=${VER%%.*}
out() { echo "KDK:$1=$2"; }
vle() { # vle a b: true when version a <= version b
	[ "$(printf '%s\n%s\n' "$1" "$2" | sort -t. -k1,1n -k2,2n -k3,3n | head -1)" = "$1" ]
}
kdk_name() { # kdk_name <pkg>: KDK_<ver>_<build>.kdk from the package's install-location (reads only small XML files)
	local t n; t=$(mktemp -d /tmp/kdkl.XXXXXX) || return 1
	( cd "$t" && xar -x -f "$1" --exclude "Payload" --exclude "Bom" --exclude "Scripts" --exclude "Resources" 2>/dev/null; true )
	n=$(cat "$t"/PackageInfo "$t"/*/PackageInfo 2>/dev/null | sed -n 's|.*install-location="[^"]*/\(KDK_[^"/]*\.kdk\)".*|\1|p' | head -1)
	rm -rf "$t"; echo "$n"
}
MNT=""; DEV=""; MROOT=""
cleanup() { [ -n "$DEV" ] && hdiutil detach "$DEV" -quiet >/dev/null 2>&1; [ -n "$MROOT" ] && rmdir "$MROOT" 2>/dev/null; MNT=""; DEV=""; MROOT=""; }
trap cleanup EXIT
pkg_of() { # pkg_of <file>: sets PKG to the KDK package (a .dmg is attached read-only under a private folder; cleanup closes it)
	PKG=""
	case $1 in
	*.dmg) MROOT=$(mktemp -d /tmp/kdkm.XXXXXX) || return 1
		local o; o=$(hdiutil attach -nobrowse -readonly -noverify -mountrandom "$MROOT" "$1" 2>/dev/null)
		DEV=$(echo "$o" | awk '$1 ~ /^\/dev\/disk[0-9]+$/ {print $1; exit}')
		MNT=$(echo "$o" | awk -F'\t' -v r="$MROOT" 'index($NF, r) == 1 {print $NF}' | tail -1)
		[ -n "$MNT" ] && PKG=$(ls "$MNT"/*.pkg 2>/dev/null | head -1) ;;
	*) PKG=$1 ;;
	esac
	[ -n "$PKG" ]
}
EXTRA=()
candidates() {
	for d in "$(dirname "$0")" "/Library/Application Support/LegacyPatch/KDK" "$HOME/Downloads" "${EXTRA[@]}"; do
		[ -d "$d" ] && find "$d" -maxdepth 1 \( -iname 'Kernel*Debug*Kit*.dmg' -o -iname 'Kernel*Debug*Kit*.pkg' -o -iname 'KDK*.pkg' \) 2>/dev/null
	done | sort -u
}
best() {
	local f p n v b bestf="" bestn="" bestv=""
	while IFS= read -r f; do
		pkg_of "$f" || { cleanup; continue; }
		n=$(kdk_name "$PKG"); cleanup
		v=$(echo "$n" | sed -n 's/^KDK_\([0-9.]*\)_.*/\1/p'); b=$(echo "$n" | sed -n 's/^KDK_[0-9.]*_\([^.]*\)\.kdk$/\1/p')
		[ -n "$v" ] || continue
		if [ "$b" = "$BUILD" ]; then echo "$f|$n"; return 0; fi
		[ "${v%%.*}" = "$MAJ" ] && vle "$v" "$VER" || continue
		if [ -z "$bestv" ] || vle "$bestv" "$v"; then bestf=$f; bestn=$n; bestv=$v; fi
	done < <(candidates)
	[ -n "$bestf" ] && echo "$bestf|$bestn"
}
case ${1:-find} in
find) shift; EXTRA=("$@"); r=$(best); out file "${r:-none}" ;;
install)
	[ "$(id -u)" = 0 ] || exec sudo "$0" "$@"
	f=${2:-}; [ -n "$f" ] || f=$(best | cut -d'|' -f1)
	[ -n "$f" ] || { out result "fail:no local Kernel Debug Kit for $VER ($BUILD)"; exit 1; }
	pkg_of "$f" || { out result "fail:cannot open $f"; exit 1; }; p=$PKG
	pkgutil --check-signature "$p" 2>/dev/null | grep -q 'Apple Inc\.' || { out result "fail:not signed by Apple: $f"; exit 1; }
	n=$(kdk_name "$p"); [ -n "$n" ] && [ -d "/Library/Developer/KDKs/$n" ] && { out result "ok:already installed $n"; exit 0; }
	installer -pkg "$p" -target / >/dev/null || { out result "fail:installer"; exit 1; }
	out result "ok:$n" ;;
*) echo "Usage: $(basename "$0") find [folder...] | install [file]"; exit 2 ;;
esac
