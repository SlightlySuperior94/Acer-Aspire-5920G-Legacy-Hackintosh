#!/bin/bash
# wfh-check.sh - which Wowfunhappy patches are on a system, out of date, missing, broken by an Apple update, or waiting for one.
# Read-only: changes nothing, needs no administrator, and uses no internet. For 10.6 - 10.9.
#   wfh-check.sh [--root /Volumes/Name] [--only id,id] [--catalog file] [--no-hold]
#     --catalog: this list instead of the one beside it (Extra Apps adds the versions Wowfunhappy published since to a copy)
#     --no-hold says what is on the disk, whatever Apple update is still to come (missing or broken instead of hold)
# Each line (no | or line breaks inside a field; a number is empty when unknown):
#   WFH:item=id|group|state|installed|newest|waits-id|waits-name|download KB|restart|offline|name
#     group    extra-apps (install-extra-apps.command --install id) or mf (legacypatch mf id apply)
#     state    current; update; missing; hold (do not install yet: waits-name first); broken (installed, but an Apple update
#              replaced part of it: install it again); unknown (there, version or state can't be read)
#     waits-id a Legacy Software Update row id or "restart". On a current, update or broken line it is empty, except
#              current + waits-id: that Apple update is still to come and will replace part of it, so it goes in again afterwards
#     restart  0 none, 1 restart, 2 log out. offline 1 = the package is beside this script, nothing to download
# Last line: WFH:v=1|os=10.9.5|build=13F34|current=n|update=n|missing=n|hold=n|broken=n|unknown=n
# Exit 0 = checked, 2 = could not check (reason on stderr), 3 = not for this macOS.
WFHCHECK=1.1   # wfhlive32a
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
LC_ALL=C; export LC_ALL
HERE=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
CAT="$HERE/extra-apps-catalog.txt"; NEEDS="$HERE/wfh-needs.txt"; R=""; ONLY=""; NOHOLD=0
while [ $# -gt 0 ]; do
	case "$1" in
	--root) R="$2"; [ "$R" = / ] && R=""; [ $# -gt 1 ] && shift ;;
	--only) ONLY=",$2,"; [ $# -gt 1 ] && shift ;;
	--catalog) CAT="$2"; [ $# -gt 1 ] && shift ;;
	--online) ;;   # before 1.1
	--no-hold) NOHOLD=1 ;;
	*) echo "wfh-check: unknown option $1" >&2; exit 2 ;;
	esac; shift
done
SV="$R/System/Library/CoreServices/SystemVersion.plist"
[ -r "$SV" ] || { echo "wfh-check: no system there" >&2; exit 2; }
svkey() { sed -n "/<key>$1<\/key>/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}" "$SV" | head -1; }
PV=$(svkey ProductVersion); BUILD=$(svkey ProductBuildVersion)
case "$PV" in 10.6|10.6.*|10.7|10.7.*|10.8|10.8.*|10.9|10.9.*) ;; "") echo "wfh-check: can't read the system version" >&2; exit 2 ;; *) exit 3 ;; esac
[ -r "$CAT" ] && [ -r "$NEEDS" ] || { echo "wfh-check: extra-apps-catalog.txt or wfh-needs.txt is missing beside it" >&2; exit 2; }

older() { # a b -> 0 when a is older than b; every run of digits counts (9.9p2.1, 2026.12.20-acer-launchpad, 13F34)
	awk -v a="$1" -v b="$2" 'BEGIN { gsub(/[^0-9]+/, " ", a); gsub(/[^0-9]+/, " ", b); n = split(a, x, " "); m = split(b, y, " ")
		k = n > m ? n : m; for (i = 1; i <= k; i++) { p = x[i] + 0; q = y[i] + 0; if (p < q) exit 0; if (p > q) exit 1 } exit 1 }'
}
rcpt() { pkgutil --volume "${R:-/}" --pkg-info "$1" 2>/dev/null | sed -n 's/^version: //p' | head -1; }
pkey() { defaults read "$1/Contents/Info" "$2" 2>/dev/null | head -1; }
clean() { echo "$1" | tr '|' '/'; }

# ---------- the Apple update that is still to come (POINT, SEC: id|name, or nothing) ----------
POINT=""; SEC=""; LAST=$PV
while IFS='|' read -r _t lo hi kind test id name; do
	[ "$_t" = U ] || continue
	older "$PV" "$lo" && continue; older "$PV" "$hi" || continue
	case "$test" in
	pv) POINT="$id|$name"; LAST=$hi ;;
	build:*) older "$BUILD" "${test#build:}" && SEC="$id|$name" ;;
	rcpt:*) [ -n "$(rcpt "${test#rcpt:}")" ] || SEC="$id|$name" ;;
	esac
done < "$NEEDS"
RESTART=""   # an Apple update is in, but the old kernel still runs
if [ -z "$R" ]; then _k=$(sysctl -n kern.osversion 2>/dev/null); [ -n "$_k" ] && [ "$_k" != "$BUILD" ] && RESTART="restart|a restart, to finish an Apple update"; fi
rsdue() { # an Apple update waits for its restart. Line 2 of the marker is the start it was made in (10.9+; older systems empty /var/run at start). No clock times: they can jump
	[ -f /var/run/acer-restart-needed ] || return 1
	_rm=$(sed -n 2p /var/run/acer-restart-needed 2>/dev/null); _rb=$(sysctl -n kern.bootsessionuuid 2>/dev/null)
	[ -z "$_rm" ] || [ -z "$_rb" ] || [ "$_rm" = "$_rb" ]
}
[ -z "$R" ] && rsdue && RESTART="restart|a restart, to finish an Apple update"   # made by Legacy Software Update
waitfor() { # sec|point -> id|name of what comes first
	[ $NOHOLD = 1 ] && return
	[ -n "$RESTART" ] && { echo "$RESTART"; return; }
	[ -n "$POINT" ] && { [ "$1" = sec ] || [ "$2" = 1 ]; } && { echo "$POINT"; return; }
	[ "$1" = sec ] && echo "$SEC"
}
N_current=0; N_update=0; N_missing=0; N_hold=0; N_broken=0; N_unknown=0
emit() { # id group state installed newest waits kb restart offline name
	eval "N_$3=\$((N_$3 + 1))"
	_w=${6:-|}; echo "WFH:item=$1|$2|$3|$(clean "$4")|$(clean "$5")|$_w|$7|$8|$9|$(clean "${10}")"
}
fits() { # id version -> the newest build for that system: version|file|url|size
	grep "^I|$1|" "$CAT" | while IFS='|' read -r _t _i _lo _hi _v _f _u _s _rest; do
		older "$2" "$_lo" && continue; older "$2" "$_hi" || continue
		echo "$_v|$_f|$_u|$_s"; break; done
}

REC="$R/Library/Application Support/Acer5920G/ExtraApps/installed.txt"   # item|our version|the version it showed then
# ---------- packages, plug-ins and apps from the Extra Apps catalog ----------
while IFS='|' read -r _t id probe arg waits rs <&3; do
	[ "$_t" = W ] || continue
	case "$ONLY" in ""|*",$id,"*) ;; *) continue ;; esac
	later=0; b=$(fits "$id" "$PV")
	[ -n "$b" ] || { [ -n "$POINT" ] && { later=1; b=$(fits "$id" "$LAST"); }; }   # it fits this system's last point release only
	[ -n "$b" ] || continue
	IFS='|' read -r new file url size <<EOF
$b
EOF
	have=""
	case "$probe" in
	rcpt) have=$(rcpt "$arg") ;;
	ver|short) if [ -d "$R$arg" ]; then _k=CFBundleVersion; [ "$probe" = short ] && _k=CFBundleShortVersionString
			have=$(pkey "$R$arg" $_k); [ -n "$have" ] || have="?"; fi ;;
	there) [ -e "$R$arg" ] && have="?" ;;
	date) if [ -d "$R$arg" ]; then have="?"; case "$(pkey "$R$arg" CFBundleIdentifier)" in website.*|org.openemu.*|com.citra-emu.*|"")   # not somebody else's app of that name
			_k=$(find "$R$arg" -type f ! -name .DS_Store -print0 2>/dev/null | xargs -0 stat -f %m 2>/dev/null | sort -n | tail -1)
			[ -n "$_k" ] && have=$(date -u -r "$_k" +%Y.%m.%d) ;; esac; fi ;;
	esac
	is=$have; bad=0   # put in by Extra Apps and unchanged since: the version it had there counts, whatever the file itself says
	if [ -n "$have" ] && [ -f "$REC" ] && [ ! -L "$REC" ]; then _k=$(awk -F'|' -v i="$id" -v h="$have" '$1 == i && (h == "?" || $3 == h) { print $2 }' "$REC" | tail -1); is=${_k:-$have}; fi
	if [ -n "$have" ]; then
		while IFS='|' read -r _t _i iff f text; do
			[ "$_t" = B ] && [ "$_i" = "$id" ] && [ -e "$R$iff" ] || continue
			grep -q -F -e "$text" "$R$f" 2>/dev/null || bad=1
		done < "$NEEDS"
	fi
	w=$(waitfor $waits $later)
	off=0; [ -f "$HERE/WFH/files/$file" ] && [ "$(wc -c < "$HERE/WFH/files/$file" | tr -d ' ')" = "$size" ] && off=1
	kb=""; [ -n "$size" ] && kb=$(( (size + 1023) / 1024 ))
	if [ -z "$have" ]; then st=missing
	elif [ $bad = 1 ]; then st=broken
	elif [ "$is" = "?" ]; then st=unknown
	elif older "$is" "$new"; then st=update
	else st=current; fi
	case "$st" in missing|update|broken)
		if [ -n "$w" ]; then st=hold
		fi ;;
	unknown) w="" ;;
	esac
	name=$(grep "^N|$id|" "$CAT" | head -1 | cut -d'|' -f4)
	emit "$id" extra-apps "$st" "$have" "$new" "$w" "$kb" "$rs" $off "$name"
done 3< "$NEEDS"

# ---------- Mavericks Forever's own fixes, from the legacypatch engine (only for the system that is running) ----------
LP="/Library/Application Support/LegacyPatch/legacypatch"; ME=$(id -u)
if [ -z "$R" ] && [ -x "$LP" ] && [ -f "$(dirname "$LP")/mfdata.txt" ] && { [ "$ME" != 0 ] || [ -z "$(find "$LP" "$LP.x86_64" "$(dirname "$LP")" -prune \( ! -user 0 -o -perm -020 -o -perm -002 \) -print 2>/dev/null)" ]; }; then
	case "$PV" in 10.9|10.9.*)
	while IFS='|' read -r id _scope st label; do
		case "$id" in font-cves|security-cve|font-contours) ;; *) continue ;; esac
		case "$ONLY" in ""|*",$id,"*) ;; *) continue ;; esac
		w=""; case "$st" in
		applied) s=current ;;
		"not applied") s=missing; w=$(waitfor sec 0); [ -n "$w" ] && s=hold ;;
		"needs build"*) s=hold; w=$(waitfor sec 0) ;;
		*) s=unknown ;;
		esac
		emit "$id" mf $s "" "" "$w" 0 1 1 "$label"
	done <<EOF
$("$LP" mf list --mfdata "$(dirname "$LP")/mfdata.txt" < /dev/null 2>/dev/null | sed -n 's/^LP:mf=//p')
EOF
	;; esac
fi
echo "WFH:v=1|os=$PV|build=$BUILD|current=$N_current|update=$N_update|missing=$N_missing|hold=$N_hold|broken=$N_broken|unknown=$N_unknown"
exit 0
