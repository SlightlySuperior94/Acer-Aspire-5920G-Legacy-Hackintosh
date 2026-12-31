#!/bin/sh
# cleanup-old-installs.command 1.2.1 (23 Dec 2026) - shared by Install Acer EFI (Acer 5920G and the HP / MORE-LAPTOPS
# slots), Install XPS EFI and Install E6230 EFI. Finds what our own tools left behind on this Mac (log bundles, extra
# copies of the READY download (zips, folders, disk images), dead login items, superseded app copies, staged extras, temp
# files) and removes only the items it was told to, after checking each one again. It never lists or removes an EFI backup,
# in the home folder or on an EFI partition: the installers keep the newest ones themselves.
#
#   --list  [--project acer|xps|e6230|hp|all] [--keep N] [--in-use PATH|none] [--home DIR] [--esp MOUNT] [--log-dir DIR]
#           [--exclude PATH]   (can be given more than once)       --esp is accepted and has no effect since 1.2.1
#           prints  C<TAB>kind<TAB>path<TAB>bytes<TAB>reason   one line per item that can go
#                   K<TAB>kind<TAB>path<TAB>reason            one line per item kept (and why)
#                   I<TAB>key<TAB>value                       facts (home, keep, in-use); readers ignore unknown lines
#           then DONE (or FAIL <reason>). Nothing is changed. This is the default (no arguments = --list).
#   --apply --items FILE|all|PATH  [same options]
#           removes exactly the listed C items that a fresh scan still lists as C (FILE: one path per line, or the C
#           lines of a --list run); prints REMOVED<TAB>path<TAB>bytes, SKIPPED<TAB>path<TAB>reason or
#           FAILED<TAB>path<TAB>reason for each, then DONE or FAIL <reason>.
#
# Safety: only exact name patterns in exact folders that our own scripts create (the ALLOW table below); never a
# symbolic link, never anything whose folders lead elsewhere through a link, never anything in or under a folder that
# holds CLAUDE.md, SESSION-HISTORY.md, build-unified.py, tools/ or a "Ready to use" folder (the project's source and
# shipped zips on the build Mac), never iCloud (~/Library/Mobile Documents, CloudStorage, dataless files), never a
# folder that is a mount point or has one in it, never "/" or an empty path.
# Always kept, whatever --keep says: the copy of the download in use; the newest of each kind and the last one saved
# (by file number, so a wrong clock does not matter); any bundle dated before 2025; log bundles less than 14 days
# old; paths given with --exclude (the calling app's own work folder). The run folders of our apps (acer-root-*-efi-*,
# acer-root-*-usb-*) are not listed: the app may be open.
# --keep (default 2) counts per kind: downloads, disk images. A caller that removes without asking may take only ready-copy
# lines whose path ends in .zip (an unzipped folder may hold the user's own changes), install-log, temp and staged-extras.
# Runs on Mac OS X 10.4 (bash 2.05 as /bin/sh) to macOS 27: POSIX sh, BSD/GNU tools only, no python. It takes no
# power assertion and starts nothing in the background (it cannot keep the laptop awake).
# Test hooks: CLEANUP_ROOT=<folder> puts /Library, /Applications and /tmp under that folder.

VERSION=1.2.1
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
LC_ALL=C; export LC_ALL
TAB=$(printf '\t')
NL='
'
R=${CLEANUP_ROOT:-}
case "$R" in ''|/?*) ;; *) echo "FAIL CLEANUP_ROOT must be an absolute path"; exit 1 ;; esac
R=${R%/}

MODE=list; PROJECT=all; KEEP=2; ITEMS=; INUSE=; INUSE_SET=; UHOME=; LOGDIRS=; EXCL=
usage() {
	sed -n '2,36p' "$0" 2>/dev/null | sed 's/^# \{0,1\}//'
}
while [ $# -gt 0 ]; do
	case "$1" in
	--list) MODE=list ;;
	--apply) MODE=apply ;;
	--items) shift; ITEMS=$1 ;;
	--project) shift; PROJECT=$1 ;;
	--keep) shift; KEEP=$1 ;;
	--in-use) shift; INUSE=$1; INUSE_SET=1 ;;
	--home) shift; UHOME=$1 ;;
	--esp) shift ;;
	--log-dir) shift; LOGDIRS="$LOGDIRS$1$NL" ;;
	--exclude) shift; EXCL="$EXCL${1%/}$NL" ;;
	-h|--help) usage; exit 0 ;;
	*) echo "FAIL unknown option: $1"; exit 1 ;;
	esac
	shift
done
case "$PROJECT" in acer|xps|e6230|hp|all) ;; *) echo "FAIL --project must be acer, xps, e6230, hp or all"; exit 1 ;; esac
case "$KEEP" in ''|*[!0-9]*) echo "FAIL --keep must be a number from 1 to 99"; exit 1 ;; esac
[ "$KEEP" -ge 1 ] && [ "$KEEP" -le 99 ] || { echo "FAIL --keep must be a number from 1 to 99"; exit 1; }
[ "$MODE" = apply ] && [ -z "$ITEMS" ] && { echo "FAIL --apply needs --items FILE, all or a path"; exit 1; }
LOGKEEP=$KEEP; [ "$LOGKEEP" -lt 3 ] && LOGKEEP=3     # log bundles: Collect Logs itself keeps 3
SYSKEEP=$KEEP; [ "$SYSKEEP" -lt 5 ] && SYSKEEP=5     # install logs in /Library/Logs: the installer itself keeps 5

want() {       # want acer|xps|e6230: is that project in scope (hp is a slot of the Acer package: same files)
	case "$PROJECT" in all) return 0 ;; "$1") return 0 ;; hp) [ "$1" = acer ] && return 0 ;; esac
	return 1
}

# ---- whose files: the logged-in user's (the installer runs this as root, where $HOME can be root's)
if [ -z "$UHOME" ]; then
	UHOME=$HOME
	if [ "$(id -u)" = 0 ]; then
		cu=$(ls -l /dev/console 2>/dev/null | awk '{print $3}')
		case "$cu" in ''|root|*[!A-Za-z0-9._-]*) ;; *)
			h=$(eval echo "~$cu" 2>/dev/null); [ -d "$h" ] && UHOME=$h ;;
		esac
	fi
fi
UHOME=${UHOME%/}
case "$UHOME" in /?*) ;; *) echo "FAIL no usable home folder (${UHOME:-empty})"; exit 1 ;; esac
[ -d "$UHOME" ] || { echo "FAIL the home folder $UHOME is not there"; exit 1; }

umask 077
TMPD=$(mktemp -d /tmp/cleanup-old-installs.XXXXXX 2>/dev/null) || { echo "FAIL cannot make a temporary folder"; exit 1; }
RECS=$TMPD/r; OUT=$TMPD/o; REQ=$TMPD/q; OKF=$TMPD/ok       # everything inside our own private folder
trap 'rm -f "$RECS" "$OUT" "$REQ" "$OKF"; rmdir "$TMPD"' EXIT
trap 'exit 1' HUP INT TERM
DESTS=
XD=-xdev; find / -prune -xdev >/dev/null 2>&1 || XD=-x
: > "$RECS"; : > "$OUT"; : > "$OKF"
bad_write() { rm -f "$OKF"; }          # a line that could not be written: the list is not complete (the disk is full)
CUT14=$(date -v-14d +%Y%m%d%H%M%S 2>/dev/null || date -d '14 days ago' +%Y%m%d%H%M%S 2>/dev/null)

info() { printf 'I\t%s\t%s\n' "$1" "$2"; }

# ---- small helpers
isstamp() {    # YYYYmmdd-HHMMSS, as every one of our scripts names its files
	case "$1" in [12][0-9][0-9][0-9][01][0-9][0-3][0-9]-[0-2][0-9][0-5][0-9][0-6][0-9]) return 0 ;; esac
	return 1
}
goodyear() { case "$1" in 202[5-9]*|20[3-9]*) return 0 ;; esac; return 1; }      # else: the clock was not set
later() { [ "$(printf '%s\n%s\n' "$1" "$2" | sort -r | head -1)" != "$2" ]; }      # 14-digit stamps: $1 later than $2
listed() { [ -n "$2" ] && printf '%s' "$2" | grep -qxF -e "$1"; }                   # listed PATH LINES
inode() { ls -di "$1" 2>/dev/null | awk '{ print $1; exit }'; }
# BSD find rounds an age UP to whole days and GNU find DOWN, so +0 would match a file one second old on a Mac: +1 is more
# than 24 hours there (48 on GNU). A folder counts as old only when nothing in it changed since.
older_than_day() {
	[ -n "$(find "$1" -prune -mtime +1 2>/dev/null)" ] || return 1
	[ -d "$1" ] || return 0
	[ -z "$(find "$1" -mtime -2 2>/dev/null | head -1)" ]
}
unfinished() {      # a download that is still arriving (or stopped half way)
	[ -d "$1" ] && return 1
	[ -s "$1" ] || return 0
	for g_e in download part crdownload; do [ -e "$1.$g_e" ] && return 0; done
	return 1
}
copyname() {        # what a browser or the Finder adds to a second copy: "", " N", "-N", " (N)" (one or two digits)
	n=$1
	case "$n" in
	'') return 0 ;;
	' ('*')') n=${n#' ('}; n=${n%')'} ;;
	' '*|-*) n=${n#?} ;;
	*) return 1 ;;
	esac
	case "$n" in ''|*[!0-9]*|???*) return 1 ;; esac
	return 0
}
bytes_of() {
	if [ -d "$1" ]; then du -sk "$1" 2>/dev/null | awk '{ printf "%.0f\n", $1 * 1024 }'
	else wc -c < "$1" 2>/dev/null | awk '{ print $1 + 0 }'; fi
}
mounted_on() {      # the mount point of the volume that holds a folder, "" when it cannot be told
	{ df -P "$1" || df -k "$1"; } 2>/dev/null </dev/null | sed -n '2s/^.*[0-9]%[[:space:]]*\(\/.*\)$/\1/p'
}
is_mount() {        # 0: the folder is a mount point itself, or that cannot be told
	v_a=$(mounted_on "$1"); v_b=$(mounted_on "${1%/*}/")
	[ -z "$v_a" ] || [ "$v_a" != "$v_b" ]
}
physdir() { (cd -P "$1" 2>/dev/null && pwd -P); }
icloud_path() {     # 0: the path is iCloud / a file provider folder or a dataless placeholder
	case "$1" in *"/Library/Mobile Documents"*|*/Library/CloudStorage*|*/com~apple~CloudDocs*) return 0 ;; esac
	ls -ldO "$1" 2>/dev/null | awk '{print $5}' | grep -q dataless && return 0
	if command -v xattr >/dev/null 2>&1; then
		xattr "$1" 2>/dev/null | grep -qE 'com\.apple\.file-provider-domain-id|com\.apple\.icloud' && return 0
	fi
	return 1
}
has_marker() {      # has_marker DIR [notools]: the folder is a project source / shipped-zip folder
	[ -e "$1/CLAUDE.md" ] || [ -e "$1/SESSION-HISTORY.md" ] || [ -e "$1/build-unified.py" ] && return 0
	[ "$2" = notools ] || { [ -d "$1/tools" ] && return 0; }
	for g_m in "$1"/[Rr]eady[\ _-][Tt]o[\ _-][Uu]se*; do [ -d "$g_m" ] && return 0; done
	return 1
}

# guard PATH: every rule that has nothing to do with the name. Sets WHY when it refuses.
guard() {
	g_p=$1; WHY=
	case "$g_p" in
	''|/|//*) WHY="empty or root path"; return 1 ;;
	/*) ;;
	*) WHY="not an absolute path"; return 1 ;;
	esac
	case "$g_p" in */|*/./*|*/../*|*/.|*/..|*"$TAB"*|*"$NL"*) WHY="odd path"; return 1 ;; esac
	g_par=${g_p%/*}; [ -n "$g_par" ] || { WHY="top-level folder"; return 1; }
	g_ok=
	for g_b in "$R/tmp" "$R/Applications" "$R/Library" "$UHOME"; do
		case "$g_par/" in "$g_b"/*) g_ok=1 ;; esac
	done
	[ -n "$DESTS" ] && printf '%s\n' "$DESTS" | grep -qxF "$g_par" && g_ok=1
	[ -n "$g_ok" ] || { WHY="outside the folders this tool looks in"; return 1; }
	if listed "$g_p" "$EXCL"; then WHY="in use by the installer that is open"; return 1; fi
	if [ -h "$g_p" ]; then WHY="a symbolic link (never followed or removed)"; return 1; fi
	[ -e "$g_p" ] || { WHY="gone"; return 1; }
	g_ph=$(physdir "$g_par")
	if [ "$g_ph" != "$g_par" ] && [ "$g_ph" != "/private$g_par" ]; then
		WHY="its folder leads elsewhere through a link ($g_ph)"; return 1
	fi
	if icloud_path "$g_ph/${g_p##*/}" || icloud_path "$g_p"; then WHY="iCloud (never touched)"; return 1; fi
	if [ -d "$g_p" ] && is_mount "$g_p"; then WHY="a disk is mounted there, or that cannot be told"; return 1; fi
	case "${g_p##*/}" in [Rr]eady[\ _-][Tt]o[\ _-][Uu]se*) WHY="a Ready to use folder"; return 1 ;; esac
	if [ -d "$g_p" ] && has_marker "$g_p" notools; then WHY="a project folder (CLAUDE.md / build files / Ready to use)"; return 1; fi
	g_a=$g_par
	while [ -n "$g_a" ]; do
		case "${g_a##*/}" in [Rr]eady[\ _-][Tt]o[\ _-][Uu]se*) WHY="inside a Ready to use folder"; return 1 ;; esac
		# tools/ counts below the home folder and the system folders (a home or / with a tools folder is not a project)
		case "$g_a" in "$UHOME"|"$R"|"$R/Library"|"$R/tmp"|"$R/Applications"|/Users|/private|/private/tmp) g_t=notools ;; *) g_t= ;; esac
		if has_marker "$g_a" $g_t; then WHY="inside a project folder ($g_a)"; return 1; fi
		g_a=${g_a%/*}
	done
	return 0
}

# ---- the records: group keepN sortkey unit kind path creason kreason force inode
# Within a group the units are ranked by sortkey (newest first); the first keepN units are kept (K), the rest offered (C).
# With keepN above 0 the unit saved last (highest file number) stays too, and so does a unit with a "force" item in it.
# An item the guard refuses never takes part in the ranking: it is listed as K "not offered" and takes no keep place.
FORCE=
rec() {
	case "$6" in *"$TAB"*|*"$NL"*) return 0 ;; esac      # cannot be one line of the list, and none of ours has it
	r_g=$1; r_n=$2; r_s=$3; r_u=$4; r_k=$8; r_f=$FORCE; r_i=0
	if [ "$1" != "!keep" ]; then
		if ! guard "$6"; then r_g='!keep'; r_n=999; r_s=0; r_u=$6; r_k="not offered: $WHY"; r_f=
		elif [ "$2" -gt 0 ]; then r_i=$(inode "$6"); fi
	fi
	printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$r_g" "$r_n" "$r_s" "$r_u" "$5" "$6" "$7" "$r_k" "$r_f" "${r_i:-0}" >> "$RECS" || bad_write
}
keep() { rec "!keep" 999 0 "$2" "$1" "$2" "" "$3"; }      # keep kind path reason

# ---- 1. log bundles (Collect Logs / collect-*-logs.command): <PREFIX>-logs-<stamp>/ and .zip, one unit per stamp
scan_bundles() {               # $1 = folder, $2 = name prefix (5920G XPS E6230), $3 = group
	d=$1; [ -d "$d" ] || return 0
	for f in "$d/$2"-logs-*; do
		[ -e "$f" ] || [ -h "$f" ] || continue
		n=${f##*/}; b=${n%.zip}; s=${b#"$2"-logs-}
		isstamp "$s" || continue
		if [ "$b" = "$n" ]; then [ -d "$f" ] || continue; else [ -f "$f" ] || continue; fi
		sk=$(echo "$s" | sed "s/-//")
		if ! goodyear "$sk"; then keep log-bundle "$f" "kept: its date ($s) cannot be right, so its age is not known"; continue; fi
		w="one of the newest $LOGKEEP log bundles"
		if [ -z "$CUT14" ] || later "$sk" "$CUT14" || [ -z "$(find "$f" -prune -mtime +14 2>/dev/null)" ]; then
			FORCE=1; w="less than 14 days old"; fi
		rec "$3" "$LOGKEEP" "$sk" "$s" log-bundle "$f" "older log bundle from $s (the newest $LOGKEEP are kept)" "$w"
		FORCE=
	done
}

# ---- 2. copies of the READY download (zips and unzipped folders) in Downloads and on the Desktop
INUSE_UNIT=
scan_ready() {                 # $1 = prefix (EFI-5920G-READY ...), $2 = group base
	set --
	for d in "$UHOME/Downloads" "$UHOME/Desktop"; do
		[ -d "$d" ] || continue
		if icloud_path "$d" || icloud_path "$(physdir "$d")/x"; then info skipped-icloud "$d"; continue; fi
		for f in "$d/$PFX"*; do
			[ -e "$f" ] || [ -h "$f" ] || continue
			# our releases: "<prefix>", "<prefix>-macOS15+", "<prefix>-X.Y.Z", each with a second copy's number or not
			n=${f##*/}; n=${n#"$PFX"}
			case "$n" in *.zip) [ -f "$f" ] || [ -h "$f" ] || continue; n=${n%.zip} ;; *) [ -d "$f" ] || continue ;; esac
			case "$n" in
			-macOS15+*) n=${n#-macOS15+} ;;
			-[0-9]*.[0-9]*.[0-9]*) n=$(printf '%s\n' "$n" | sed 's/^-[0-9]\{1,3\}\.[0-9]\{1,3\}\.[0-9]\{1,3\}//') ;;
			esac
			copyname "$n" || continue
			set -- "$@" "$f"
		done
	done
	[ $# -gt 0 ] || return 0
	rank=0
	ls -1dt "$@" 2>/dev/null | while IFS= read -r f; do
		rank=$((rank + 1))
		n=${f##*/}; u=${f%.zip}
		g=$GRP; case "$n" in *[Mm]ac[Oo][Ss]1[5-9]*|*[Mm]ac[Oo][Ss][2-9][0-9]*) g="$GRP-macos15" ;; esac
		sk=$(printf '%05d' $((99999 - rank)))
		if [ -z "$INUSE_KNOWN" ]; then
			keep ready-copy "$f" "kept: the copy in use is not known (the installer passes --in-use)"
			continue
		fi
		w="one of the newest $KEEP copies"
		case "$INUSE/" in "$u"/*|"$f"/*) FORCE=1 ;; esac
		case "$INUSE" in "$u.zip") FORCE=1 ;; esac
		if [ -n "$FORCE" ]; then w="in use: the installer runs from it"
		elif unfinished "$f"; then keep ready-copy "$f" "kept: this download is not finished"; continue; fi
		rec "$g" "$KEEP" "$sk" "$u" ready-copy "$f" "older copy of the download (the one in use and the newest $KEEP are kept)" "$w"
		FORCE=
	done
}
ready() { PFX=$1; GRP=$2; scan_ready; }

# ---- 3. our disk images (cldmg1): "<name>.dmg" and the names a browser or the Finder gives a second download
# ("<name> 2.dmg", "<name>-1.dmg", "<name> (1).dmg"), nothing else. An image that is open now is kept and takes no keep
# place. When the open images cannot be listed, every image is kept.
OPENIMG=; OPENIMG_KNOWN=
open_images() {                # once per scan
	[ -z "$OPENIMG_KNOWN" ] || return 0
	OPENIMG_KNOWN=no
	command -v hdiutil >/dev/null 2>&1 || return 0
	oi=$(hdiutil info 2>/dev/null </dev/null) || return 0
	OPENIMG_KNOWN=yes
	OPENIMG=$(printf '%s\n' "$oi" | sed -n 's/^image-path[[:space:]]*:[[:space:]]*//p')
}
image_open() {                 # the same file under any spelling of its path
	while IFS= read -r oi; do
		[ -n "$oi" ] || continue
		[ "$oi" = "$1" ] && return 0
		[ "$oi" -ef "$1" ] && return 0
	done <<EOI
$OPENIMG
EOI
	return 1
}
scan_images() {                # $1 = image name without .dmg, $2 = group
	im=$1; ig=$2; set --
	for d in "$UHOME/Downloads" "$UHOME/Desktop"; do
		[ -d "$d" ] || continue
		if icloud_path "$d" || icloud_path "$(physdir "$d")/x"; then continue; fi     # scan_ready has said so
		for f in "$d/$im"*.dmg; do
			[ -f "$f" ] || [ -h "$f" ] || continue
			n=${f##*/}; n=${n%.dmg}; n=${n#"$im"}
			copyname "$n" || continue
			set -- "$@" "$f"
		done
	done
	[ $# -gt 0 ] || return 0
	open_images
	rank=0
	ls -1dt "$@" 2>/dev/null | while IFS= read -r f; do
		rank=$((rank + 1))
		if [ "$OPENIMG_KNOWN" != yes ]; then
			keep ready-image "$f" "kept: cannot tell which disk images are open"; continue
		fi
		if image_open "$f"; then keep ready-image "$f" "in use: this disk image is open now"; continue; fi
		if unfinished "$f"; then keep ready-image "$f" "kept: this download is not finished"; continue; fi
		rec "$ig" "$KEEP" "$(printf '%05d' $((99999 - rank)))" "$f" ready-image "$f" \
			"older disk image of the download (the newest $KEEP are kept)" "one of the newest $KEEP disk images"
	done
}

# ---- 4. login items / start-up jobs of ours whose program is gone (left by an older version)
scan_launchd() {               # $1 = folder, $2... = name globs
	d=$1; shift; [ -d "$d" ] || return 0
	for g in "$@"; do
		for f in "$d"/$g; do
			[ -f "$f" ] || [ -h "$f" ] || continue
			if ! grep -q '<plist' "$f" 2>/dev/null; then keep dead-login-item "$f" "kept: not an XML plist, cannot tell"; continue; fi
			# its program: Program, or else the first word of ProgramArguments; for a shell or "open", the path after it. Later
			# arguments say nothing. Nothing is printed for another system tool or a command line in one word (-c).
			own=$(tr -d '\r\t' < "$f" | tr '<' '\n' | awk '
				function sys(p) { return p ~ /^\/(bin|sbin|usr\/bin|usr\/sbin|usr\/libexec|System)\// }
				/^key>/ { k = substr($0, 5); next }
				/^string>/ { v = substr($0, 8); gsub(/&amp;/, "\\&", v); if (k == "Program") p = v; else if (k == "ProgramArguments") a[++n] = v }
				END { if (p == "") p = a[1]
					if (sys(p)) { t = p; sub(/.*\//, "", t); p = ""
						if (t ~ /^(sh|bash|zsh|open)$/) for (i = 2; i <= n && a[i] !~ /^-[a-z]*c$/; i++) if (a[i] ~ /^\//) { p = a[i]; break } }
					if (p ~ /^\// && !sys(p)) print p }')
			if [ -n "$own" ] && [ ! -e "$R$own" ]; then
				rec "launchd" 0 0 "$f" dead-login-item "$f" "start-up item of an older version: $own is gone" ""
			elif [ -n "$own" ]; then keep login-item "$f" "in use: its program is there"
			else keep login-item "$f" "kept: runs a system tool, cannot tell"; fi
		done
	done
}

# ---- 5. superseded app / pane copies, staged extras, temp files
real_bundle() {                # a finished app or pane: a real folder with a program in it
	[ -d "$1" ] && [ ! -h "$1" ] && [ -n "$(find "$1/Contents/MacOS" -type f -size +0 2>/dev/null | head -1)" ]
}
bundle_ver() {
	{ tr -d '\r\n\t' < "$1/Contents/Info.plist"; echo; } 2>/dev/null |
		sed -n 's|.*<key>CFBundleVersion</key> *<string>\([0-9][0-9.]*\)</string>.*|\1|p'
}
ver_ge() {                     # version $1 is $2 or later
	awk -v a="$1" -v b="$2" 'BEGIN { n = split(a, x, "."); m = split(b, y, "."); if (m > n) n = m
		for (i = 1; i <= n; i++) { if (x[i] + 0 > y[i] + 0) exit 0; if (x[i] + 0 < y[i] + 0) exit 1 }; exit 0 }'
}
old_copy() {                   # old_copy kind path reason newpath...: offered only when a newer one is there
	k=$1; p=$2; why=$3; shift 3
	[ -e "$p" ] || [ -h "$p" ] || return 0
	for n in "$@"; do
		real_bundle "$n" && { rec "$k" 0 0 "$p" "$k" "$p" "$why (the new one: ${n#$R})" ""; return 0; }
	done
	keep "$k" "$p" "kept: the newer copy is not installed"
}
hidden_pane() {                # a per-user pane that hides the all-users one: only when that one is whole and not older
	p="$UHOME/Library/PreferencePanes/$1"; n="$R/Library/PreferencePanes/$1"
	[ -e "$p" ] || [ -h "$p" ] || return 0
	if ! real_bundle "$n"; then keep old-pane "$p" "kept: there is no complete copy for all users"; return 0; fi
	va=$(bundle_ver "$n"); vu=$(bundle_ver "$p")
	if [ -z "$va" ] || [ -z "$vu" ]; then keep old-pane "$p" "kept: cannot tell which copy is newer"
	elif ver_ge "$va" "$vu"; then
		rec old-pane 0 0 "$p" old-pane "$p" "a per-user copy $vu that hides the all-users one ($va in /Library/PreferencePanes)" ""
	else keep old-pane "$p" "kept: it is newer ($vu) than the one for all users ($va)"; fi
}
scan_tmp() {                   # temp files of our scripts, more than a day old
	for g in "$@"; do
		for f in "$R/tmp"/$g; do
			[ -e "$f" ] || [ -h "$f" ] || continue
			n=${f##*/}
			case "$n" in acer-root-*-efi-*|acer-root-*-usb-*) continue ;; esac      # the run folder of an app that may be open
			case "$n" in acer-efi-[0-9]*-[0-9]*-*)      # acer-efi-<uid>-<pid>-...: that installer may still be open
				n=${n#acer-efi-}; n=${n#*-}; n=${n%%-*}
				if ps -p "$n" >/dev/null 2>&1; then keep temp "$f" "kept: the installer that made it is open"; continue; fi ;;
			esac
			if older_than_day "$f"; then rec temp 0 0 "$f" temp "$f" "temporary file of an earlier run (over a day old)" ""
			else keep temp "$f" "kept: less than a day old (may be in use)"; fi
		done
	done
}

# ---- the folder the installer runs from
INUSE_KNOWN=
if [ -n "$INUSE_SET" ]; then
	case "$INUSE" in none) INUSE_KNOWN=1; INUSE=/nonexistent/none ;; /?*) INUSE=${INUSE%/}; INUSE_KNOWN=1 ;; *) INUSE= ;; esac
else
	here=$(physdir "$(dirname "$0")")
	case "$here" in */AppTranslocation/*) ;; *EFI-*-READY*) INUSE=$here; INUSE_KNOWN=1 ;; esac
fi
case "$INUSE" in */AppTranslocation/*) INUSE_KNOWN=; INUSE= ;; esac

scan_all() {
	: > "$RECS"
	# where log bundles go: the Desktop, Downloads (since 17 Dec), Collect Logs' "Save To" folder and any --log-dir
	dests="$UHOME/Desktop$NL$UHOME/Downloads$NL$LOGDIRS"
	for dom in org.acer5920g.collectlogs org.xpssmc.collectlogs org.legacysmc.collectlogs; do
		pf="$UHOME/Library/Preferences/$dom"
		[ -f "$pf.plist" ] && command -v defaults >/dev/null 2>&1 || continue
		v=$(defaults read "$pf" SaveTo 2>/dev/null)
		case "$v" in /?*) dests="$dests$v$NL" ;; esac
	done
	DESTS=$(printf '%s' "$dests" | awk 'length && !s[$0]++')
	if want acer; then
		ready EFI-5920G-READY acer-ready
		scan_images 'Acer 5920G and friends' acer-image
		L="$R/Library/Logs/Acer5920G"
		for f in "$L"/install-acer-efi-*.txt "$L"/extras-at-start-*.txt; do
			[ -f "$f" ] || [ -h "$f" ] || continue
			n=${f##*/}; b=${n%.txt}; s=${b##*-}; r=${b%-*}; dt=${r##*-}; k=${r%-*}
			isstamp "$dt-$s" || continue
			rec "acer-log-$k" "$SYSKEEP" "$dt$s" "$dt-$s" install-log "$f" \
				"older installer log (the newest $SYSKEEP of each kind are kept)" "one of the newest $SYSKEEP installer logs"
		done
		S="$R/Library/Application Support/Acer5920G"
		old_copy old-app "$S/EFI-Installer/Update Old macOS.app" "the old name of Legacy Software Update" \
			"$S/EFI-Installer/Legacy Software Update.app"
		old_copy old-app "$R/Applications/Update Old macOS.app" "the old name of Legacy Software Update" \
			"$R/Applications/Legacy Software Update.app" "$S/EFI-Installer/Legacy Software Update.app"
		old_copy old-app "$R/Applications/Acer5920G Monitor.app" "the menu bar app's name before 19 Nov" "$R/Applications/AspireSMC.app"
		for pp in "$UHOME/Library/PreferencePanes/Acer5920G.prefPane" "$R/Library/PreferencePanes/Acer5920G.prefPane"; do
			old_copy old-pane "$pp" "the pane's name before AspireSMC" \
				"$UHOME/Library/PreferencePanes/AspireSMC.prefPane" "$R/Library/PreferencePanes/AspireSMC.prefPane"
		done
		hidden_pane AspireSMC.prefPane
		if [ -e "$S/.EFI-Installer.new" ] || [ -h "$S/.EFI-Installer.new" ]; then
			if older_than_day "$S/.EFI-Installer.new"; then
				rec staged 0 0 "$S/.EFI-Installer.new" staged-extras "$S/.EFI-Installer.new" "half-made installer copy of a run that stopped" ""
			else keep staged-extras "$S/.EFI-Installer.new" "kept: less than a day old (an install may be running)"; fi
		fi
		for f in "$S/firstboot" "$S/firstboot-runs"; do
			[ -e "$f" ] || [ -h "$f" ] || continue
			if [ -f "$R/Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist" ]; then
				keep staged-extras "$f" "in use: the start-up job that runs it is there"
			else rec staged 0 0 "$f" staged-extras "$f" "staged extras and drivers whose start-up job is gone" ""; fi
		done
		scan_launchd "$R/Library/LaunchDaemons" 'org.acer5920g.*.plist' 'com.aspire5920g.*.plist'
		scan_launchd "$R/Library/LaunchAgents" 'org.acer5920g.*.plist' 'com.aspire5920g.*.plist'
		scan_launchd "$UHOME/Library/LaunchAgents" 'org.acer5920g.*.plist' 'com.aspire5920g.*.plist'
		scan_tmp 'acer-efi-*' 'acer-root-*' 'acer-logs.*' '5920g-*' 'updold.*' '.cpx.*'
	fi
	if want xps; then
		ready EFI-XPS9550-READY xps-ready
		scan_images 'XPS 9550' xps-image
		hidden_pane XPSSMC.prefPane
		scan_launchd "$R/Library/LaunchDaemons" 'org.xpssmc.*.plist'
		scan_launchd "$UHOME/Library/LaunchAgents" 'org.xpssmc.*.plist'
		scan_tmp 'xpssmc.*' 'xpssmc-install.log'
	fi
	if want e6230; then
		ready EFI-E6230-READY e6230-ready
		scan_images 'Latitude E6230' e6230-image
		hidden_pane LegacySMC.prefPane
		scan_launchd "$UHOME/Library/LaunchAgents" 'org.legacysmc.*.plist'
		scan_tmp 'legacysmc.*' 'legacysmc-esp.*' 'legacysmc-install.log' 'legacysmc-parallels.log'
	fi
	echo "$DESTS" | while IFS= read -r d; do
		[ -n "$d" ] && [ -d "$d" ] || continue
		if icloud_path "$d" || icloud_path "$(physdir "$d")/x"; then info skipped-icloud "$d"; continue; fi
		want acer && scan_bundles "$d" 5920G logs-acer
		want xps && scan_bundles "$d" XPS logs-xps
		want e6230 && scan_bundles "$d" E6230 logs-e6230
	done
	# rank, keep, guard, size -> OUT (C and K lines)
	: > "$OUT"
	sort -t "$TAB" -k1,1 -k3,3r "$RECS" | awk -F "$TAB" '
		{ l[NR] = $0; k = $1 SUBSEP $4; if (!(k in no)) no[k] = ++c[$1]
		  if ($9 == 1) f[k] = $8
		  if ($2 + 0 > 0 && $10 + 0 > top[$1] + 0) { top[$1] = $10; un[$1] = $4 } }
		END { for (i = 1; i <= NR; i++) { split(l[i], a, "\t"); k = a[1] SUBSEP a[4]; t = "K"; w = a[8]
			if (a[1] == "!keep") ;
			else if (k in f) w = f[k]
			else if (no[k] <= a[2] + 0) ;
			else if (a[2] + 0 > 0 && un[a[1]] == a[4]) w = "the last one saved here, whatever its date says"
			else { t = "C"; w = a[7] }
			print t "\t" a[5] "\t" a[6] "\t" w }
		  print "END\t-\t-\t-" }' |
	while IFS="$TAB" read -r t k p why; do
		case "$t" in
		C) printf 'C\t%s\t%s\t%s\t%s\n' "$k" "$p" "$(bytes_of "$p")" "$why" >> "$OUT" || bad_write ;;
		K) printf 'K\t%s\t%s\t%s\n' "$k" "$p" "$why" >> "$OUT" || bad_write ;;
		END) echo END >> "$OUT" || bad_write ;;
		esac
	done
}

info version "$VERSION"
info home "$UHOME"
info keep "$KEEP"
if [ -n "$INUSE_KNOWN" ]; then info in-use "$INUSE"; else info in-use "unknown (READY copies are all kept)"; fi
scan_all 2>/dev/null
# every line written, up to the end mark? (on a full disk the writes fail and the list would look empty)
if [ ! -f "$OKF" ] || [ "$(tail -1 "$OUT")" != END ] || [ "$(wc -l < "$OUT")" -ne $(($(wc -l < "$RECS") + 1)) ]; then
	echo "FAIL the disk is full, or its temporary folder is not writable"; exit 1
fi

if [ "$MODE" = list ]; then
	sed '$d' "$OUT"
	echo DONE
	exit 0
fi

# ---- apply: exactly the requested items that the fresh scan still offers
if [ "$ITEMS" = all ]; then
	awk -F "$TAB" '$1 == "C" { print $3 }' "$OUT" > "$REQ"
elif [ -n "$(awk -F "$TAB" -v p="$ITEMS" '$3 == p { print 1; exit }' "$OUT")" ]; then
	printf '%s\n' "$ITEMS" > "$REQ"                      # a path the scan lists (also when it is a file: never read as a list)
elif [ -f "$ITEMS" ]; then
	awk -F "$TAB" '$1 == "C" && NF >= 3 { print $3; next } /^\// { print }' "$ITEMS" > "$REQ"
else
	case "$ITEMS" in /?*) printf '%s\n' "$ITEMS" > "$REQ" ;; *) echo "FAIL --items: no such file: $ITEMS"; exit 1 ;; esac
fi
[ -s "$REQ" ] || printf 'SKIPPED\t%s\t%s\n' "$ITEMS" "nothing in it to remove"
ours() {                       # the name once more, just before removing: only names our own tools give
	case "${1##*/}" in
	acer-root-*-efi-*|acer-root-*-usb-*) return 1 ;;
	EFI-5920G-READY*|EFI-XPS9550-READY*|EFI-E6230-READY*|5920G-logs-*|XPS-logs-*|E6230-logs-*|install-acer-efi-*.txt|extras-at-start-*.txt) ;;
	'Acer 5920G and friends'*.dmg|'XPS 9550'*.dmg|'Latitude E6230'*.dmg|'Update Old macOS.app'|'Acer5920G Monitor.app') ;;
	Acer5920G.prefPane|AspireSMC.prefPane|XPSSMC.prefPane|LegacySMC.prefPane|.EFI-Installer.new|firstboot|firstboot-runs) ;;
	org.acer5920g.*.plist|com.aspire5920g.*.plist|org.xpssmc.*.plist|org.legacysmc.*.plist) ;;
	acer-efi-*|acer-root-*|acer-logs.*|5920g-*|updold.*|.cpx.*|xpssmc.*|xpssmc-install.log|legacysmc.*|legacysmc-*) ;;
	*) return 1 ;;
	esac
}
remove() {                     # from inside its folder, so a link put in place of the folder now cannot lead it elsewhere
	(cd -P "${1%/*}" && w=$(pwd -P) && { [ "$w" = "${1%/*}" ] || [ "$w" = "/private${1%/*}" ]; } && /bin/rm -rf "./${1##*/}") 2>/dev/null
}
bad=0
while IFS= read -r p; do
	[ -n "$p" ] || continue
	line=$(awk -F "$TAB" -v p="$p" '$3 == p { print; exit }' "$OUT")
	case "$line" in
	C"$TAB"*) ;;
	K"$TAB"*) printf 'SKIPPED\t%s\t%s\n' "$p" "$(echo "$line" | cut -f4)"; continue ;;
	*) printf 'SKIPPED\t%s\t%s\n' "$p" "not offered now (gone, renamed or not ours)"; continue ;;
	esac
	if ! ours "$p"; then printf 'SKIPPED\t%s\t%s\n' "$p" "not a name our tools give"; continue; fi
	if ! guard "$p"; then printf 'SKIPPED\t%s\t%s\n' "$p" "$WHY"; continue; fi
	if [ -d "$p" ] && [ "$(find "$p" $XD 2>/dev/null | wc -l)" -ne "$(find "$p" 2>/dev/null | wc -l)" ]; then
		printf 'SKIPPED\t%s\t%s\n' "$p" "a disk is mounted inside it"; continue
	fi
	case "$p" in *.dmg)
		OPENIMG_KNOWN=; open_images
		if [ "$OPENIMG_KNOWN" != yes ] || image_open "$p"; then
			printf 'SKIPPED\t%s\t%s\n' "$p" "this disk image is open"; continue
		fi ;;
	esac
	sz=$(echo "$line" | cut -f4)
	if ! remove "$p" || [ -e "$p" ] || [ -h "$p" ]; then printf 'FAILED\t%s\t%s\n' "$p" "could not be removed (permissions or in use)"; bad=1
	else printf 'REMOVED\t%s\t%s\n' "$p" "$sz"; fi
done < "$REQ"
if [ $bad = 0 ]; then echo DONE; else echo "FAIL some items could not be removed"; fi
exit $bad
