#!/bin/bash
# collect-boot-logs.command - Acer Aspire 5920G, Mac OS X 10.4 and later (written for 10.6.8, bash 2.05 / 3.2).
#
# Collects everything needed to analyse the boot that is running now, into one zip on the Desktop:
#   kernel message buffer (dmesg), full I/O Registry (IOService, ACPI and device-tree planes), the root-port
#   check (rp-window-fix on RP01), loaded kexts, boot-args, kernel/system logs, saved panic reports,
#   /mach_kernel (to resolve panic addresses) and, from every EFI System Partition it can read, the newest
#   OpenCore logs and the config.plist in use.
# v2: also every OTHER Mac OS X system on a mounted volume (for example the Lion partition, collected from
#   Snow Leopard): version, kernel.log / system.log / install.log, panic reports, kernel, startup kernelcache,
#   kext cache and Extensions listings, under other-systems/<volume>/.
#   Multiple boots: kernel.log (and its rotated copy) is split into boots/boot-1.txt (newest) .. boot-5.txt for
#   the running system and every other system, with a per-boot summary in quick-look.txt. A boot that panics or
#   hangs before syslogd starts writes nothing to kernel.log; its trace is only its OpenCore log (the newest
#   12 are collected per EFI partition) and a photo of the screen.
# v3 (19 Nov): radio/ (Bluetooth, WiFi, sleep / wake state: run it right after a bad wake, before restarting),
#   system_profiler reports, crash reports, installer / download logs, EFI listings, OpenCore on any mounted stick.
# v4 (21 Nov, AspireSMC 2.8): versions.txt first - what is running where (OS, OpenCore build and config tag, laptop
#   profile, SMBIOS, SMC5920G and the other kexts with versions, AspireSMC app / pane / installers: version, binary
#   checksum, architectures, running or not); aspiresmc/ (all SMC5920G properties, the app's / pane's / installers'
#   settings and log lines, every crash report of AspireSMC or of System Preferences with the pane in it); extras.txt
#   (login items, agents and daemons, sleep settings against what setup-sleep sets, NVRAM hook, webcam agent, colour
#   profiles, display name, VoodooHDA pane, Bluetooth assistant); installers/ (the last Install Acer EFI, extras and
#   USB Installer Maker runs, kept in /Library/Logs/Acer5920G, and install-efi's log); 10.4 / 10.5: panic.log and the
#   kernel lines of system.log split into boots; 10.12+: the unified kernel log of this boot and of the 40 minutes
#   before it (a boot that panicked or lost its wake); the emulated NVRAM file of every EFI partition.
# v5 (21 Nov 02:50, on request): hints.txt - things worth a look, found by rules (OpenCore build,
#   boot time, startup disk space, devices without a driver, Bluetooth resets, WiFi switch, sleep / wake, kexts that
#   failed, crashes of our apps, duplicate AspireSMC, battery health), also at the top of quick-look.txt; devices.txt -
#   every PCI / USB / ACPI device with the driver bound to it and how long it was busy at boot, disks (SMART),
#   network ports, input devices, battery, kexts that failed to load; audio.txt - every output / input and its
#   sample rate, volume / mute, the audio engines and controls, coreaudiod's lines, the codec with jack sense;
#   bluetooth.txt - the controller, every paired device, AirPods as AspireSMC reads them (battery, ear, mode), the
#   Bluetooth audio lines; boots are found by their "BSD root" line too (10.6 Release boots have no kernel banner in
#   kernel.log: 3 of 4 10.6.8 boots were missed); /mach_kernel and other systems' kernels and kernel caches only when
#   there is a panic report to resolve (EFI5920G_KERNELS=1: always) - they were 130 of the 163 MB.
# Nothing on the system or on the EFI partition is changed: EFI partitions this script mounts are mounted
# read-only and unmounted again; one that was already mounted is left as it was.
#
# It asks for the administrator password once (sudo): dmesg and the EFI partition need root.
# Without it the script still collects what it can and says what is missing.

NEWEST_OC_LOGS=12
BOOTS="${EFI5920G_BOOTS:-5}"        # kernel.log is split into the last $BOOTS boots
VOLUMES="${EFI5920G_VOLUMES:-/Volumes}"

export PATH="/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
STAMP=$(date +%Y%m%d-%H%M%S)
NAME="logs-$STAMP"      # cp42a: the name of the machine goes in front, see cc_machine below
# cp27a (the owner 27 Dec): EFI5920G_LOG_ONLY=vacuumtube collects only what VacuumTube did, into a small zip of its own
ONLY=""; [ "${EFI5920G_LOG_ONLY:-}" = vacuumtube ] && { ONLY=vacuumtube; NAME="VacuumTube-logs-$STAMP"; }
{ DL="$HOME/Downloads"; [ "$(uname -r | LC_ALL=C cut -d. -f1)" != 8 ] || DL=/Users/Shared      # cp42a: 10.4 has no Downloads folder
mkdir -p "$DL" 2>/dev/null && [ -w "$DL" ] || DL="$HOME/Desktop"; }   # owner 17 Dec: logs to Downloads (Desktop can be iCloud)
BASE="${EFI5920G_LOG_DEST:-${EFI5920G_OUT:-$DL}}"
# 1530 (10 Dec 08:58 log: every AspireSMC setting "gone"): Collect Logs runs this as root, so $HOME and "defaults read
# <domain>" were root's. The logged-in user's home and settings are read instead (as that user; 10.4+ stat / ~user).
CU=$(stat -f%Su /dev/console 2>/dev/null); UHOME="$HOME"
if [ "$(id -u)" = 0 ] && [ -n "$CU" ] && [ "$CU" != root ]; then
    h=$(eval echo "~$CU" 2>/dev/null); [ -d "$h" ] && UHOME="$h"
fi
udefaults() {      # udefaults read <domain> ...: the logged-in user's preferences
    if [ "$(id -u)" != 0 ] || [ -z "$CU" ] || [ "$CU" = root ]; then defaults "$@"; return; fi      # cp39a: was HOME = the user's, also true for root on 10.4
    # 1530d (10.5 bundle: no AspireSMC prefs at all): sudo on 10.4/10.5 keeps root's HOME, which CFPreferences can follow,
    # so -H gives the user's own HOME; if that still finds nothing, read the user's plist file itself (by path, as root).
    sudo -H -u "$CU" defaults "$@" 2>/dev/null && return 0
    if [ "$1" = read ] && [ -n "$2" ] && [ "${2#/}" = "$2" ] && [ -f "$UHOME/Library/Preferences/$2.plist" ]; then
        local d="$2"; shift 2; defaults read "$UHOME/Library/Preferences/$d" "$@"
    else sudo -H -u "$CU" defaults "$@"; fi
}
# 1530b (security): a helper this script runs as root must not be replaceable by a non-admin user. rootsafe <file>: the
# file and every folder above it owned by root, not writable by others, group-writable only for wheel / admin (who can
# become root anyway: Leopard's /Library is root:admin 775), never under /Users. Reading user files is not affected.
rootsafe() {
    local p=$1 m
    case "$p" in /*) ;; *) p="$(pwd)/$p" ;; esac
    case "$p" in /Users/*|*/../*) return 1 ;; esac
    while :; do
        set -- $(stat -L -f '%u %g %Lp' "$p" 2>/dev/null)
        [ "$1" = 0 ] || return 1
        m=$((8#$3))
        [ $((m & 2)) = 0 ] || return 1
        if [ $((m & 16)) != 0 ]; then case "$2" in 0|80) ;; *) return 1 ;; esac; fi
        [ "$p" = / ] && return 0
        p=${p%/*}; [ -n "$p" ] || p=/
    done
}
# missed-1: privcopy <file> prints the path to run. As root: the file, checked by rootsafe, copied into this run's own
# root-only folder (made here, outside any subshell, removed at exit), and checked again after the copy; nothing when a
# check fails. As a user: the file itself.
PRIV=""
if [ "$(id -u)" = 0 ]; then
    PRIV=$(mktemp -d /tmp/acer-helpers.XXXXXX 2>/dev/null) && chmod 700 "$PRIV" || PRIV=""
    [ -n "$PRIV" ] && trap 'rm -rf "$PRIV"' EXIT
fi
PRIVN=0
privcopy() {
    [ "$(id -u)" = 0 ] || { echo "$1"; return 0; }
    [ -n "$PRIV" ] && rootsafe "$1" || return 1
    PRIVN=$((PRIVN + 1))
    local d="$PRIV/$PRIVN-${1##*/}"
    cp "$1" "$d" 2>/dev/null && chmod 700 "$d" && rootsafe "$1" && echo "$d"
}
# 1529v3b (Collect Logs app): EFI5920G_GUI=1 = run by the app: "@@STEP n/total" before each step, one "@@DONE <zip>" or
# "@@FAIL <reason>" at the end, no prompt, no read, no Finder window. EFI5920G_LOG_QUICK=1 skips the slow parts (two extra
# I/O Registry planes, the extensions list of the hardware report). EFI5920G_LOG_INCLUDE_OTHER=0 leaves the other
# systems' logs out (default: in). EFI5920G_LOG_DEST: where the bundle goes. Unset: Terminal behaviour as before.
GUI=""; [ "${EFI5920G_GUI:-}" = 1 ] && GUI=1
QUICK=""; XEXT=SPExtensionsDataType; [ "${EFI5920G_LOG_QUICK:-}" = 1 ] && { QUICK=1; XEXT=""; }
SN=0; STOT=$(grep -c '^ *step "' "$0" 2>/dev/null); STOT=${STOT:-20}
fail() { [ -n "$GUI" ] && echo "@@FAIL $1"; exit 1; }
# cp10b (17 Dec, 10.9.5 in Terminal: "permission denied" on most lines): opened in Terminal as a user, it borrowed root
# for a few copies only, so root-owned files could not be read or cleaned of private details. It now asks for the
# password once and starts again as root (the result is handed back to the user at the end, or when stopped);
# Return at the prompt without a password still collects what a user can read.
if [ -z "$GUI" ] && [ "$(id -u)" != 0 ] && [ "${EFI5920G_MEDIAKEYS:-}" != only ] && [ -z "${EFI5920G_AS_USER:-}" ]; then
    echo "Your administrator password is needed once: the logs are then read as the administrator and the result is yours."
    echo "Press Return at the prompt without typing it to collect only what your account can read."
    if sudo -v; then
        exec sudo /usr/bin/env EFI5920G_LOG_DEST="$BASE" EFI5920G_LOG_QUICK="${EFI5920G_LOG_QUICK:-}" \
            EFI5920G_LOG_INCLUDE_OTHER="${EFI5920G_LOG_INCLUDE_OTHER:-1}" EFI5920G_BOOTS="$BOOTS" \
            EFI5920G_VOLUMES="$VOLUMES" EFI5920G_AS_USER=0 /bin/bash "$0" "$@"
    fi
    EFI5920G_AS_USER=1
fi
# the result folder must be writable before anything is collected (a root-owned leftover, a locked Downloads)
mkdir -p "$BASE" 2>/dev/null
if [ ! -d "$BASE" ] || [ ! -w "$BASE" ]; then
    echo "Collect Logs cannot write to $BASE (it belongs to $(stat -f %Su "$BASE" 2>/dev/null || echo another account))."
    echo "Nothing was collected. Run it again with your administrator password, or set EFI5920G_LOG_DEST to a folder you can write to."
    fail "Collect Logs cannot write to $BASE"
fi
OUT="$BASE/$NAME"
NOTES=""

note() {
    NOTES="$NOTES
  - $1"
    echo "   Note: $1"
}

step() {
    echo "$1"
    [ -d "${OUT:-/nonexistent}" ] && echo "step: $1 ($(date +%H:%M:%S))" >> "$OUT/collector.txt" 2>/dev/null   # cp10c: a stopped run shows where
    [ -n "$GUI" ] && { SN=$((SN + 1)); echo "@@STEP $SN/$STOT $1"; }
    return 0
}

# >>> tiger-ioreg 1 (tigertools-1) with ioregids
# 10.4's ioreg has no -r, -d, -k and its nvram takes bare names only. There these two answer the newer way; elsewhere nothing changes.
if [ "`uname -r | cut -d. -f1`" = 8 ]; then
ioregids() {      # cp39a: 10.4 prints ids of printable bytes as text ("I(" is 2849): in hexadecimal, as every later system does
	command ioreg "$@" | perl -pe 'if (/-(?:id|code)" = </) { s/("(?:vendor|device|subsystem|subsystem-vendor|revision)-id" = |"class-code" = )<"([^"]{1,4}|[^"]*"[^"]*)">/$1 . "<" . substr(unpack("H*", $2) . "00000000", 0, 8) . ">"/e }'
}
ioreg() {
	local o r= l= d= k= p=IOService c= n= OPTIND=1 OPTARG=
	while getopts abc:d:fik:ln:p:rStw:x o 2>/dev/null; do case $o in
		r) r=1 ;; l) l=-l ;; d) d=$OPTARG ;; k) k=$OPTARG ;; p) p=$OPTARG ;; c) c=$OPTARG ;; n) n=$OPTARG ;; a) return 1 ;; esac; done
	[ -n "$r$d$k" ] || { ioregids -w 0 -p "$p" $l ${c:+-c "$c"} ${n:+-n "$n"}; return; }
	{	# first which objects match (10.4 shows the properties of those only), then the tree itself
		if [ -n "$k" ]; then ioregids -w 0 -p "$p" -l
		elif [ -n "$c" ]; then ioregids -w 0 -p "$p" -c "$c"
		elif [ -n "$n" ]; then ioregids -w 0 -p "$p" -n "$n"; fi
		echo '@@'
		if [ -n "$l" ]; then ioregids -w 0 -p "$p" -l
		elif [ -n "$c" ]; then ioregids -w 0 -p "$p" -c "$c"
		elif [ -n "$n" ]; then ioregids -w 0 -p "$p" -n "$n"
		else ioregids -w 0 -p "$p"; fi
	} 2>/dev/null | awk -v r="$r" -v d="${d:-999}" -v k="$k" '
		$0 == "@@" { tree = 1; for (i in seen) delete seen[i]; next }
		{ at = index($0, "+-o "); if (at && substr($0, 1, at - 1) ~ /[^ |]/) at = 0 }
		at { o = substr($0, at); sub(/  <.*/, "", o); o = o "/" ++seen[o] }
		!tree { if (!at && (k != "" ? index($0, "\"" k "\" = ") : $0 ~ /^[ |]*[{]$/)) hit[o] = 1; next }
		at && r && !(base && at > base) { if (base) print ""; base = (o in hit) ? at : 0 }
		at && !r && !base { base = at }
		at { show = base && (at - base) / 2 < d }
		show { print substr($0, base) }
		END { if (r && base) print "" }'
}
nvram() {
	local a i=$#
	while [ $i -gt 0 ]; do a=$1; shift; set -- "$@" "${a#7C436110-AB2A-4BBB-A880-FE41995C9F82:}"; i=$((i - 1)); done
	a=`command nvram "$@"` || return 1      # cp41a: 10.4 shows the end of our texts as %00
	printf '%s\n' "$a" | LC_ALL=C sed 's/\([^%]..\)%00$/\1/'
}
fi
# <<< tiger-ioreg
# cp37a (5920G, 31 Dec): 10.4's head has no -c, and its ps stops after the first "name=": asked with headers there, first line dropped
if [ "`uname -r | cut -d. -f1`" = 8 ]; then
head() {
	[ "$1" = -c ] || { command head "$@"; return; }
	if [ $# -gt 2 ]; then perl -e '$n = shift; read(STDIN, $b, $n); print $b' "$2" < "$3"; else perl -e '$n = shift; read(STDIN, $b, $n); print $b' "$2"; fi
}
ps() {
	case "$*" in *=*) ;; *) command ps "$@"; return ;; esac
	local a i=$#
	while [ $i -gt 0 ]; do a=$1; shift; set -- "$@" "`echo "$a" | tr -d =`"; i=$((i - 1)); done
	command ps "$@" | sed 1d
}
# cp39a: the same answers as from 10.5 up: when it started, its boot-args (kern.bootargs is 10.5's), top without -stats, mdutil without -a
sysctl() {
	local v
	case "$*" in
	"-n kern.boottime") v=`command sysctl -n kern.boottime 2>/dev/null`; case "$v" in *[!0-9]*) v=`date -j -f '%a %b %d %T %Y' "$v" +%s 2>/dev/null` ;; esac
		[ -n "$v" ] && echo "{ sec = $v, usec = 0 } `date -r "$v"`" ;;
	"-n kern.bootargs") command ioreg -w 0 -p IODeviceTree -n chosen 2>/dev/null | sed -n 's/^[ |]*"boot-args" = <"\(.*\)">$/\1/p' | head -n 1 ;;
	-*|*=*) command sysctl "$@" ;;
	*)	for v in "$@"; do case "$v" in      # cp41a: a list of names: 10.4 has no kern.bootargs, sleeptime and waketime
			kern.bootargs) echo "kern.bootargs: `sysctl -n kern.bootargs`" ;;
			kern.sleeptime|kern.waketime) ;;
			*) command sysctl "$v" ;; esac; done ;; esac
}
# cp41a: 10.4's pmset knows only -g disk, cap, live, sched, ups and batt; it answers the rest with its instructions
pmset() {
	case "$*" in
	"-g custom") command pmset -g disk ;;
	"-g ps") command pmset -g batt ;;
	"-g log"|"-g assertions"|"-g everything") echo "(10.4's pmset has no list of this)" >&2; return 1 ;;
	*) command pmset "$@" ;; esac
}
top() {
	local a i=$# x=
	while [ $i -gt 0 ]; do a=$1; shift; if [ -n "$x" ]; then x=; elif [ "$a" = -stats ]; then x=1; else set -- "$@" "$a"; fi; i=$((i - 1)); done
	command top "$@" | awk '{ i = index($0, "CPU usage:"); if (i > 1) { print substr($0, 1, i - 1); $0 = substr($0, i) } print }'
}
mdutil() { case "$*" in *-a*) for v in / /Volumes/*; do [ -L "$v" ] && continue; command mdutil -s "$v"; done ;; *) command mdutil "$@" ;; esac; }
fi

# cp1: the shared collector block (collect-common), the same in every collector of the project
# >>> collect-common 1.53 (shared by every collector; edit only build/collect-parity/collect-common.sh, then run sync_common.py)
# One block, byte-identical in the Acer, XPS, E6230, HP and real-Mac collectors (gate: check_collect_parity.py). Plain
# /bin/sh with the BSD tools of Mac OS X 10.4 up to macOS 26: no GNU flags (sed -r, grep -P, stat -c, date -d,
# readlink -f, timeout), no {n} in awk regexes (10.4's awk), nothing that keeps the computer awake, no python3 (on
# 10.15+ without the Command Line Tools /usr/bin/python3 only asks to install them). Every function name starts with
# cc_ and every variable with CC_, so nothing here can clash with the collector's own (1530d lesson: the privacy step's
# Wi-Fi counter SN reset the progress counter of the same name).

CC_VERSION=1.53
CC_DARWIN=$(uname -r 2>/dev/null | cut -d. -f1); case "$CC_DARWIN" in ''|*[!0-9]*) CC_DARWIN=0 ;; esac
CC_OSV=$(sw_vers -productVersion 2>/dev/null)
CC_ARCH=$(uname -m 2>/dev/null)
CC_BOOT=$(sysctl -n kern.boottime 2>/dev/null | sed -n 's/^{ *sec = \([0-9][0-9]*\).*/\1/p')
case "$CC_BOOT" in ''|*[!0-9]*) CC_BOOT=0 ;; esac
CC_TMPS=""

# cc_tmp: a private temporary file, removed at exit (cc_cleanup); the name goes to CC_T
cc_tmp() {
	if CC_T=$(mktemp "/tmp/collect-cc.$$.XXXXXX" 2>/dev/null); then chmod 600 "$CC_T" 2>/dev/null
	else   # cp10t fallback: a new private folder (mkdir -m 700 never follows a planted link, refuses any existing name)
		CC_T=/tmp/collect-cc.$$.${RANDOM:-0}$(date +%s 2>/dev/null)
		mkdir -m 700 "$CC_T" 2>/dev/null || { CC_T=""; return 1; }
		CC_TMPS="$CC_TMPS $CC_T"; CC_T=$CC_T/t; : > "$CC_T"
	fi
	CC_TMPS="$CC_TMPS $CC_T"
}
# cc_kgrep <grep args>: grep the loaded-kext list. cp10u: kextstat runs ONCE per run (cc_kload, under a 60 s limit) and every
# later call greps that copy. A timeout prints "(kextstat timed out)" and returns 2 (never read as "not loaded"; callers
# branch on 2). Collectors call cc_kload at top level right after the block, so $(...) and pipe calls reuse the copy.
cc_kload() {
	[ -n "${CC_KSF:-}" ] && return 0
	cc_tmp || return 1
	CC_KSF=$CC_T; cc_limit "${CC_KLIM:-60}" kextstat > "$CC_KSF" 2>/dev/null; [ $? = 124 ] && CC_KTO=1
	return 0
}
cc_kgrep() {
	[ -n "${CC_KSF:-}" ] || cc_kload
	[ "${CC_KTO:-0}" = 1 ] && { echo "(kextstat timed out)"; return 2; }
	if [ -n "${CC_KSF:-}" ]; then LC_ALL=C grep "$@" "$CC_KSF"; return $?; fi
	CC_KS=$(cc_limit 60 kextstat 2>/dev/null); [ $? = 124 ] && { echo "(kextstat timed out)"; return 2; }
	printf '%s\n' "$CC_KS" | LC_ALL=C grep "$@"
}
# cc_pdir: the privacy pass's private folder (700) -> CC_PDP; mktemp -d, else mkdir -m 700 of a new name; fails closed
cc_pdir() {
	CC_PDP=$(mktemp -d "${CC_PDB:-/tmp}/collect-priv.XXXXXX" 2>/dev/null) || { CC_PDP=/tmp/collect-priv.$$.${RANDOM:-0}$(date +%s 2>/dev/null)
		mkdir -m 700 "$CC_PDP" 2>/dev/null || { CC_PDP=""; return 1; }; }
}
cc_pdrm() {
	case "${CC_PDP:-}" in /tmp/collect-priv.?*|/tmp/collect-ccf.?*/collect-priv.?*) [ -d "$CC_PDP" ] && [ ! -L "$CC_PDP" ] && rm -rf "$CC_PDP" 2>/dev/null ;; esac
	CC_PDP=""
}
# cc_cleanup [bundle folder]: removes the temporary files and, in the bundle, every half-made file of the privacy step
# (the <file>.t / .a / .px it lists, *.kx, its list files), so a stopped or failed run never leaves a copy behind.
# A bundle the privacy step did not pass gets NOT-CHECKED-FOR-PRIVATE-DETAILS.txt. Collectors call it from their EXIT
# trap, with TERM / INT / HUP turned into an exit so the trap runs when Collect Logs presses Stop.
# cc_killtree <pid>: that process and everything it started (ps -ax -o pid= -o ppid=, 10.4 up)
cc_killtree() {
	kill -STOP "$1" 2>/dev/null      # cp10u: stopped first, so it can't start a new child while its children go
	for CC_K in $(ps -ax -o pid= -o ppid= 2>/dev/null | awk -v p="$1" '$2 == p { print $1 }'); do cc_killtree "$CC_K"; done
	kill -9 "$1" 2>/dev/null
	return 0
}
# cc_pstage <name>: privacy.txt and the progress text say which part of the privacy pass is running, and since when
cc_pstage() {
	echo "privacy step: $1 at $(( $(date +%s) - ${CC_PS0:-0} )) s" >> privacy.txt
	echo "Checking for private details: $1…"
}
# cc_onefile <file>: starts the report of a one-file tool as NOT-CHECKED-<name> beside it (cp13: after a kill -9 or a power
# loss nothing raw has the normal name). The tool appends (>>) to $CC_ONE; cc_onedone checks it and only then gives it its
# name ($CC_ONEF). Until then cc_cleanup removes it; Stop, Control-C and a closed window become an exit, so the EXIT trap runs.
cc_onefile() {
	CC_ONEF=$1; CC_ONE="${1%/*}/NOT-CHECKED-${1##*/}"
	trap 'exit 143' TERM HUP; trap 'exit 130' INT
	echo "NOT CHECKED for private details: do not send this file; run Collect Logs again." 2>/dev/null > "$CC_ONE" || { CC_ONE=""; return 1; }
}
# cc_onedone: 0 = the report passed the privacy step and now has its own name; 1 = it did not (cc_cleanup removes it)
cc_onedone() {      # cp14b: line 1 is always cc_onefile's own; by number, as a network called "private" rewords it
	cc_privacy_file "$CC_ONE" || return 1
	LC_ALL=C sed '1d' "$CC_ONE" 2>/dev/null > "$CC_ONE.m" || return 1
	CC_X=$(cc_nr "$CC_ONE"); [ $((${CC_X:-0} - 1)) = "$(cc_nr "$CC_ONE.m")" ] || return 1
	mv -f "$CC_ONE.m" "$CC_ONEF" 2>/dev/null || return 1
	rm -f "$CC_ONE"; CC_ONE=""
}
# cc_nr <file>: how many lines awk sees in it (a last line without a newline counts)
cc_nr() { LC_ALL=C awk 'END { print NR }' "$1" 2>/dev/null; }
# cc_pbad <what> [file]: a step of the privacy pass did not do its work (disk full, a tool that died): the pass must fail
cc_pbad() { [ -n "${CC_BAD:-}" ] || { CC_BAD="$1${2:+ (${2#./})}"; CC_PF=${2:-./privacy.txt}; }; }
cc_cleanup() {
	trap '' TERM INT HUP      # cp13 (C1): a second Stop or Control-C can't cut the clean-up short
	[ -n "${CC_ONE:-}" ] && rm -f "$CC_ONE" "$CC_ONE".* 2>/dev/null
	# cp12 (B1): everything this shell started and still runs (cc_limit, tmo, searches in the background, also inside ( ) and
	# pipes) ends with it: the children are listed first, each with its whole tree
	for CC_X in $(ps -ax -o pid= -o ppid= 2>/dev/null | awk -v p="$$" '$2 == p { print $1 }'); do cc_killtree "$CC_X"; done; CC_JOBS=""
	# cp12 (B2): a one-file report the privacy step has not passed never stays (again: a child may have written it anew)
	[ -n "${CC_ONE:-}" ] && { rm -f "$CC_ONE" "$CC_ONE".* 2>/dev/null; CC_ONE=""; }
	case "${CC_PFD:-}" in /tmp/collect-ccf.?*) [ -d "$CC_PFD" ] && [ ! -L "$CC_PFD" ] && rm -rf "$CC_PFD" ;; esac; CC_PFD=""
	[ -n "${CC_PP:-}" ] && { cc_killtree "$CC_PP"; CC_PP=""; }
	cc_pdrm
	for CC_X in $CC_TMPS; do case "$CC_X" in /tmp/collect-cc.?*) ;; *) continue ;; esac
		if [ -d "$CC_X" ] && [ ! -L "$CC_X" ]; then rm -rf "$CC_X" 2>/dev/null; else rm -f "$CC_X" "$CC_X".* 2>/dev/null; fi; done
	CC_TMPS=""
	# cp14c: also those of its subshells, whose lists are lost ($$ is this script's pid there too); rm never follows a planted link
	rm -rf /tmp/collect-cc.$$.* 2>/dev/null
	# cp10o: temp files of a step stopped from outside (its subshell's list was lost), ours and over 10 minutes old
	find /tmp/ -maxdepth 1 -type f -name 'collect-cc.*' -user "$(id -u)" -mmin +10 -exec rm -f {} \; 2>/dev/null
	find /tmp/ -maxdepth 1 -type d \( -name 'collect-cc.*' -o -name 'collect-ccf.*' -o -name 'collect-priv.*' -o -name '5920g-perf.*' \) -user "$(id -u)" -mmin +60 -exec rm -rf {} \; 2>/dev/null
	# cp14b (B6): 12 hours, as a collector run by Collect All sweeps too and must not take that run's own folder (also the names before cp14b)
	find /tmp/ -maxdepth 1 \( -type d -o -type f \) \( -name 'acer-all.*' -o -name 'acer-all-logs.*' -o -name 'acer-all-start.*' -o -name 'acer-helpers.*' -o -name 'acer-limited.*' \) -user "$(id -u)" -mmin +720 -exec rm -rf {} \; 2>/dev/null
	[ -n "${1:-}" ] && [ -d "$1" ] || return 0
	if [ -n "${CC_PLIT:-}" ] && [ -f "$CC_PLIT.f" ]; then
		while IFS= read -r CC_X; do
			case "$CC_X" in ./*) CC_X="$1/${CC_X#./}" ;; esac
			rm -f "$CC_X.t" "$CC_X.a" "$CC_X.px" "$CC_X.ln" 2>/dev/null
		done < "$CC_PLIT.f"
	fi
	[ -n "${CC_PLIT:-}" ] && rm -f "$CC_PLIT" "$CC_PLIT".* "${CC_PSED:-/nonexistent}" "${CC_PSED:-/nonexistent}".* 2>/dev/null
	find "$1" -type f \( -name '*.kx' -o -name '.kf.txt' -o -name '.pz.txt' -o -name '.ql.txt' \) -exec rm -f {} \; 2>/dev/null
	( cd "$1" 2>/dev/null && cc_phalf )      # cp10b: the pass runs in a subshell, so CC_PLIT is not set here
	[ "${CC_CHECKED:-}" = 1 ] || echo "This folder did not pass the privacy step (the run stopped or failed first): it can hold serial numbers, MAC addresses and names. Do not send it; run Collect Logs again." > "$1/NOT-CHECKED-FOR-PRIVATE-DETAILS.txt" 2>/dev/null
	return 0
}
# cc_phalf: the half-made files of a privacy pass that was stopped (run in the bundle folder): <file>.t / .a / .ln / .px
# next to their file, the typed-key copies and the pass's own lists
cc_phalf() {
	find . -type f \( -name '*.kx' -o -name '.kf.txt' -o -name '.pz.txt' -o -name '.ql.txt' -o -name '.privacy.rc' \) -exec rm -f {} \; 2>/dev/null
	find . -type f \( -name '*.t' -o -name '*.a' -o -name '*.ln' -o -name '*.px' \) -print 2>/dev/null |
	while IFS= read -r CC_X; do
		CC_B=$CC_X; while :; do case "$CC_B" in *.t|*.a|*.ln|*.px) CC_B=${CC_B%.*} ;; *) break ;; esac; done
		case "${CC_B##*/}" in .ql.txt|.kf.txt|.pz.txt) rm -f "$CC_X"; continue ;; esac
		[ "$CC_B" != "$CC_X" ] && [ -f "$CC_B" ] && rm -f "$CC_X"
	done
	return 0
}
# cc_fgrep n|q|l <literals file> <file | list file>: many fixed strings at once. n: the numbers of the lines of the file
# that hold one; q: exit 0 when the file holds one (any bytes); l: the first file named in the list file that holds one,
# or "ok" when none does (cp13: no answer at all = the search died). s (cp26a, perl only): for every file of the list file its
# copy without NULs (<file>.t) and the numbers of the lines that hold one (<file>.ln), then "ok <files>"; else use n per file.
# cp10b (5920G, 10.9.5, 17 Dec: "Removing typed keys and private details" for an eternity): BSD grep -F -f (10.8 - 26)
# tries every literal on every line, so a few hundred values (each Wi-Fi network in 5 forms) over several systems' logs
# took hours. perl (every release 10.4 - 26) makes one alternation of them, a trie from perl 5.10: one pass whatever the
# count. grep only where perl does not start. stdin is never read (callers sit inside while-read loops).
# cp10f (XPS 17 Dec bundle: a 4-letter Wi-Fi name replaced inside VTDecoderXPCService): a literal starting with \002 is a
# name and matches only as a whole word (no letter or digit either side; grep -w where perl does not start).
CC_FGPL='my ($m, $pf, $x) = @ARGV; my @p; my $ml = 0;
my (@w, @wl, @wr); open(P, "<", $pf) or exit 2; while (<P>) { chomp; my $iw = s/^\x02//; next unless length($_); if ($iw) { my $l = /^[A-Za-z0-9]/; my $r = /[A-Za-z0-9]$/; push @{$l && $r ? \@w : $l ? \@wl : $r ? \@wr : \@p}, quotemeta($_) } else { push @p, quotemeta($_) } $ml = length($_) + 2 if length($_) + 2 > $ml } close(P);
unless (@p || @w || @wl || @wr) { print "ok\n" if $m eq "l"; exit 1 } my @a; push @a, join("|", sort { length($b) <=> length($a) } @p) if @p;
push @a, "(?<![A-Za-z0-9])(?:" . join("|", sort { length($b) <=> length($a) } @w) . ")(?![A-Za-z0-9])" if @w;
push @a, "(?<![A-Za-z0-9])(?:" . join("|", sort { length($b) <=> length($a) } @wl) . ")" if @wl; push @a, "(?:" . join("|", sort { length($b) <=> length($a) } @wr) . ")(?![A-Za-z0-9])" if @wr; my $re = join("|", @a); $re = qr/$re/;
sub has { my $f = shift; local *F; open(F, "<", $f) or exit 3; binmode(F); my ($b, $k) = ("", "");
	while (read(F, $b, 1048576)) { my $s = $k . $b; if ($s =~ $re) { close(F); return 1 } $k = ($ml > 1 && length($s) >= $ml) ? substr($s, 1 - $ml) : ($ml > 1 ? $s : "") }
	close(F); return 0 }
if ($m eq "n") { open(F, "<", $x) or exit 2; binmode(F); while (<F>) { print "$.\n" if $_ =~ $re } close(F); close(STDOUT) or exit 3; exit 0 }
if ($m eq "s") { my $c = 0; open(L, "<", $x) or exit 2; while (my $f = <L>) { chomp($f); my ($n, $k) = (0, 0);
	open(F, "<", $f) or exit 3; binmode(F); open(T, ">", "$f.t") or exit 3; binmode(T); open(N, ">", "$f.ln") or exit 3;
	while (my $l = <F>) { $n += length($l); $k++; $l =~ tr/\0//d; print T $l or exit 3; if ($l =~ $re) { print N "$k\n" or exit 3 } }
	exit 3 if $n != -s F; close(F); close(T) or exit 3; close(N) or exit 3; $c++ } print "ok $c\n"; exit 0 }
if ($m eq "q") { exit(has($x) ? 0 : 1) }
if ($m eq "l") { open(L, "<", $x) or exit 2; while (my $f = <L>) { chomp($f); if (-f $f && has($f)) { print "$f\n"; exit 0 } } print "ok\n"; exit 1 }
exit 2;'
cc_fgrep() {
	if [ -z "${CC_FGP:-}" ]; then
		CC_FGP=grep; [ -x /usr/bin/perl ] && /usr/bin/perl -e 'exit 0' < /dev/null > /dev/null 2>&1 && CC_FGP=/usr/bin/perl
	fi
	if [ "$CC_FGP" != grep ]; then LC_ALL=C "$CC_FGP" -e "$CC_FGPL" "$@" < /dev/null; return $?; fi
	CC_W=$(printf '\002'); LC_ALL=C grep -v "^$CC_W" "$2" > "$2.fp" 2>/dev/null; LC_ALL=C sed -n "s/^$CC_W//p" "$2" > "$2.fw" 2>/dev/null
	[ "$(cat "$2.fp" "$2.fw" | wc -l | tr -d ' ')" = "$(wc -l < "$2" | tr -d ' ')" ] || return 3      # cp13 (F1): the lists were cut short
	case "$1" in
		n) { LC_ALL=C grep -n -a -F -f "$2.fp" "$3" < /dev/null 2>/dev/null; LC_ALL=C grep -n -a -w -F -f "$2.fw" "$3" < /dev/null 2>/dev/null; } | LC_ALL=C cut -d: -f1 | sort -n -u ;;
		q) LC_ALL=C grep -q -a -F -f "$2.fp" "$3" < /dev/null 2>/dev/null || LC_ALL=C grep -q -a -w -F -f "$2.fw" "$3" < /dev/null 2>/dev/null ;;
		l) while IFS= read -r CC_X; do
			[ -f "$CC_X" ] || continue
			LC_ALL=C grep -q -a -F -f "$2.fp" "$CC_X" < /dev/null 2>/dev/null; CC_FGR=$?
			[ "$CC_FGR" = 1 ] && { LC_ALL=C grep -q -a -w -F -f "$2.fw" "$CC_X" < /dev/null 2>/dev/null; CC_FGR=$?; }
			[ "$CC_FGR" = 1 ] || { echo "$CC_X"; return 0; }      # held one, or could not be searched
		done < "$3"; echo ok; return 1 ;;
	esac
}
# cc_traps <bundle folder> [extra command]: the EXIT trap every collector sets right after it makes its folder
cc_traps() {
	CC_TDIR=$1; CC_TX=${2:-:}
	# cp10d (17 Dec 10.9.5 bundle -120405: stopped while a command hung, so the EXIT trap never ran and the unchecked
	# folder had no marker): the marker is there from the start and only a passed privacy check removes it
	echo "This folder did not pass the privacy step (the run stopped or failed first): it can hold serial numbers, MAC addresses and names. Do not send it; run Collect Logs again. (If no "How the run ended" line follows, the run was killed outright: force quit, kill -9 or power loss.)" > "$1/NOT-CHECKED-FOR-PRIVATE-DETAILS.txt" 2>/dev/null
	# cp10t (XPS Terminal run 21:55 stopped after "the list of drivers" with no hint why): the marker and collector.txt
	# say how the run ended (signal or exit status) and its last step
	CC_WHY=""
	trap 'CC_RC=$?; cc_cleanup "$CC_TDIR"; cc_whynote "$CC_RC"; eval "$CC_TX"' EXIT
	trap 'CC_WHY="stopped from outside (TERM: the Stop button, the app quitting, or the system)"; exit 143' TERM
	trap 'CC_WHY="stopped: the Terminal window or its session closed (HUP)"; exit 143' HUP
	trap 'CC_WHY="stopped with Control-C (INT)"; exit 130' INT
}
cc_whynote() {
	[ -f "$CC_TDIR/NOT-CHECKED-FOR-PRIVATE-DETAILS.txt" ] || return 0
	CC_X=$(grep '^step:' "$CC_TDIR/collector.txt" 2>/dev/null | tail -n 1)
	CC_X="How the run ended: ${CC_WHY:-exit status $1}${CC_X:+; last step: ${CC_X#step: }} ($(date '+%H:%M:%S'))"
	echo "$CC_X" >> "$CC_TDIR/NOT-CHECKED-FOR-PRIVATE-DETAILS.txt" 2>/dev/null; echo "$CC_X" >> "$CC_TDIR/collector.txt" 2>/dev/null
	return 0
}

# cc_lsu [to]: Legacy Software Update's own records (installed, skipped, hidden, caches, passes, settings). Never its
# Downloads or any .LegacySoftwareUpdate.* folder.
cc_lsu() {
	CC_LD="${1:-legacy-software-update}"; CC_LS="/Library/Application Support/Acer5920G/UpdateOldMacOS"
	mkdir -p "$CC_LD"
	if [ -d "$CC_LS" ]; then
		for CC_X in "$CC_LS"/*.txt; do   # installed, skipped, hidden, caches, passes, settings, inventory (summary), any later ones
			[ -f "$CC_X" ] && cp "$CC_X" "$CC_LD/" 2>/dev/null
		done
		{ echo "$CC_LS:"; ls -l "$CC_LS" 2>/dev/null | grep -v -E 'Downloads|\.LegacySoftwareUpdate'; } > "$CC_LD/folder.txt"
	else
		echo "Legacy Software Update has not run on this system ($CC_LS is not there)." > "$CC_LD/folder.txt"
	fi
	CC_LS="${CC_LS%/*}/EFI-Installer"      # cp15: where the extras step puts the app and its script
	{ echo; if [ -d "$CC_LS" ]; then echo "$CC_LS:"; ls -l "$CC_LS" 2>/dev/null | head -n 60; else echo "$CC_LS: not there"; fi; } >> "$CC_LD/folder.txt"
	return 0
}

# cc_limit <seconds> <command...>: runs it, stops it (and says so) when it takes longer. Spotlight, log show and
# system_profiler can hang for minutes just after start-up.
cc_limit() {
	CC_LT=$1; shift
	if cc_tmp; then CC_LF=$CC_T; "$@" > "$CC_LF" 2>&1 &
	else CC_LF=""; "$@" 2>&1 & fi      # cp10t: no safe temp file: output goes straight through (never rm /dev/null)
	CC_LP=$!; CC_LN=0; CC_LR=0
	# cp13 (C2): in a pipe, ( ) or $( ) Control-C ends this subshell but not the job (it ignores INT) and nobody would stop it;
	# after TERM / HUP its output file would stay
	[ "$(exec sh -c 'echo $PPID')" = "$$" ] || trap '[ -n "$CC_LF" ] && rm -f "$CC_LF"; [ -n "$CC_LP" ] && cc_killtree "$CC_LP"; exit 130' INT TERM HUP
	while kill -0 "$CC_LP" 2>/dev/null; do
		if [ "$CC_LN" -ge "$CC_LT" ]; then
			cc_killtree "$CC_LP"      # cp10d: and everything it started (a hung grandchild kept the step stuck)
			CC_LR=124; break
		fi
		sleep 1; CC_LN=$((CC_LN + 1))
	done
	wait "$CC_LP" 2>/dev/null; CC_LW=$?; [ "$CC_LR" = 0 ] && CC_LR=$CC_LW; CC_LP=""      # cp10o: the command's own status (was always 0)
	[ -n "$CC_LF" ] && { cat "$CC_LF"; rm -f "$CC_LF"; case "$CC_LF" in /tmp/collect-cc.*/t) rmdir "${CC_LF%/t}" 2>/dev/null ;; esac; }   # cp10u: and the fallback folder
	[ "$CC_LR" = 124 ] && echo "(stopped: $1 did not finish in $CC_LT seconds)"
	return $CC_LR
}

# cc_python: prints the Python that has PyObjC (Quartz) on this system, or nothing: /usr/bin/python on 10.5 - 12.2
# (10.4's Python 2.3 has no Quartz module; 12.3+ has no /usr/bin/python)
cc_python() {
	[ "$CC_DARWIN" -ge 9 ] && [ -x /usr/bin/python ] && /usr/bin/python -c 'import Quartz' >/dev/null 2>&1 && echo /usr/bin/python
	return 0
}

# cc_display_modes: the main display (size, pixels, ids) and its mode list, on every release. 10.5 / 10.6 PyObjC has no
# CGDisplayCopyAllDisplayModes (deep pass 16 Dec: Traceback in display.txt): CGDisplayAvailableModes there. No Python
# (10.4, 12.3+): JavaScript for Automation (10.10+) reads the same through its ObjC bridge, else system_profiler.
cc_display_modes() {
	CC_PY=$(cc_python)
	if [ -n "$CC_PY" ]; then
		"$CC_PY" -c 'import Quartz
d = Quartz.CGMainDisplayID(); s = Quartz.CGDisplayScreenSize(d)
print("main display 0x%x: %.1f x %.1f mm, %d x %d px, built-in %d, vendor 0x%x model 0x%x" % (d, s.width, s.height, Quartz.CGDisplayPixelsWide(d), Quartz.CGDisplayPixelsHigh(d), Quartz.CGDisplayIsBuiltin(d), Quartz.CGDisplayVendorNumber(d), Quartz.CGDisplayModelNumber(d)))
f = getattr(Quartz, "CGDisplayCopyAllDisplayModes", None)
if f is not None:
    ms = [(Quartz.CGDisplayModeGetWidth(m), Quartz.CGDisplayModeGetHeight(m), Quartz.CGDisplayModeGetRefreshRate(m)) for m in (f(d, None) or [])]
else:
    ms = [(int(m.get("Width", 0)), int(m.get("Height", 0)), int(m.get("RefreshRate", 0) or 0)) for m in (Quartz.CGDisplayAvailableModes(d) or [])]
print("modes (%d): " % len(ms) + ", ".join(sorted(set(["%dx%d@%d" % (w, h, r) for (w, h, r) in ms]))))' 2>&1 | sed 's/^Traceback.*/(Python could not read the display: see the next lines)/'
	elif [ "$CC_DARWIN" -ge 14 ] && [ -x /usr/bin/osascript ]; then
		cc_limit 15 /usr/bin/osascript -l JavaScript -e 'ObjC.import("CoreGraphics"); ObjC.import("Foundation");
var d = $.CGMainDisplayID(), s = $.CGDisplayScreenSize(d), o = [];
o.push("main display 0x" + d.toString(16) + ": " + s.width.toFixed(1) + " x " + s.height.toFixed(1) + " mm, " + $.CGDisplayPixelsWide(d) + " x " + $.CGDisplayPixelsHigh(d) + " px, built-in " + $.CGDisplayIsBuiltin(d) + ", vendor 0x" + $.CGDisplayVendorNumber(d).toString(16) + " model 0x" + $.CGDisplayModelNumber(d).toString(16));
var a = null, n = 0, m = {}, how = "";   // 17 Dec XPS 26: CFArrayGetValueAtIndex gives a void Ref ("Ref has incompatible type")
try { a = $.CGDisplayCopyAllDisplayModes(d, $()); n = $.CFArrayGetCount(a); } catch (e) { how = "list: " + e; }
var tries = [function (i) { return $.CFArrayGetValueAtIndex(a, i); },
  function (i) { return ObjC.castObjectToRef(ObjC.castRefToObject(a).objectAtIndex(i)); },
  function (i) { return ObjC.castRefToObject(a).objectAtIndex(i); }];
for (var t = 0; a && t < tries.length && !Object.keys(m).length; t++) {
  try { for (var i = 0; i < n; i++) { var x = tries[t](i); m[$.CGDisplayModeGetWidth(x) + "x" + $.CGDisplayModeGetHeight(x) + "@" + Math.round($.CGDisplayModeGetRefreshRate(x))] = 1; } how = "";
  } catch (e) { m = {}; how = "way " + (t + 1) + ": " + e; } }
o.push(Object.keys(m).length ? "modes (" + n + "): " + Object.keys(m).sort().join(", ") : "modes: the list of modes cannot be read on this macOS without Python (" + how + "); system_profiler below has the current mode");
o.join("\n")' 2>&1
	else
		echo "main display: no Python with Quartz on this release; system_profiler (graphics) has the current mode"
	fi
	return 0
}

# cc_ddc [earlier lines]: displays/ddc.txt (monitor control thread): the menu app's DDC settings of the logged-in user, from every
# <x>.<y>.monitor preference file (each laptop family has its own), and the app's own "DDC:" lines. Call it late in the run. Key names
# end in vendor.model.serial of a screen: the serial is left out, and only numbers are copied as values. With a file of earlier lines
# only the last 30 minutes are searched.
cc_ddc() {
	mkdir -p displays; CC_CU=$(stat -f %Su /dev/console 2>/dev/null); CC_RU=""
	[ "$(id -u)" = 0 ] && [ -n "$CC_CU" ] && [ "$CC_CU" != root ] && CC_RU="sudo -H -u $CC_CU"
	{ echo "== monitor control settings (the last number of a screen, its serial, is left out)"
	  for CC_X in $(cc_limit 20 $CC_RU defaults domains 2>/dev/null | tr ',' '\n' | LC_ALL=C sed -n 's/^ *\([a-z]*\.[a-z0-9]*\.monitor\)$/\1/p'); do
		echo "-- $CC_X"; cc_limit 20 $CC_RU defaults read "$CC_X" 2>/dev/null | LC_ALL=C sed -n -E \
			-e 's/^    "?(DDC[A-Za-z]+)"? = "?(-?[0-9]+(\.[0-9]+)?)"?;$/\1 = \2/p' \
			-e 's/^    "?(DDC[A-Za-z]+\.[0-9]+\.[0-9]+)\.[0-9]+"? = "?(-?[0-9]+(\.[0-9]+)?)"?;$/\1.(serial) = \2/p'
	  done
	  echo "== the app's DDC lines since the start"
	  if [ "$CC_DARWIN" -ge 16 ]; then
		if [ -s "${1:-}" ]; then CC_X=30m; else CC_X=boot; fi
		{ [ ! -s "${1:-}" ] || LC_ALL=C grep 'DDC: ' "$1"
		  cc_limit 60 log show --last $CC_X --style compact --predicate 'eventMessage BEGINSWITH "DDC: "' 2>/dev/null | LC_ALL=C grep -E 'DDC: |^\(stopped'; } | LC_ALL=C sort -u | tail -n 2000
	  else LC_ALL=C grep -a ' DDC: ' /var/log/system.log 2>/dev/null | tail -n 2000; fi
	} > displays/ddc.txt 2>&1
	return 0
}

# cc_hibtest (cp10y, asked by the XPS hibernate thread): /Library/Logs/Hibernate (hibmode.log, hibtest.log, the last result and
# the newest 5 test folders) to hibernate-test/. The test saves nvram -p output, and boot-image-key / IOHibernateRTCVariables
# hold the key of the memory image: of every nvram.txt only names and value lengths are kept (boot-args in full), elsewhere
# long hex is hidden. Plain files of the folder's owner only, no links, last 512 KB of each.
# cc_hibjob: the Acers' daily hibernation job (cp27a, names agreed with its thread): log.txt, network.txt and state of every
# /Library/Application Support/<name>-hibernate into hibernate-job/, of its other files (learned.txt and nvram-now.txt hold a
# device path) only name, size and date. Long hex values and nvram-style values are blanked in all three.
cc_hibjob() {
	for CC_JD in "/Library/Application Support"/*-hibernate; do
		[ -d "$CC_JD" ] && [ ! -L "$CC_JD" ] || continue
		CC_JN=${CC_JD##*/}; case "$CC_JN" in *[!A-Za-z0-9-]*) continue ;; esac
		mkdir -p "hibernate-job/$CC_JN"
		{ echo "== jobs"; launchctl list 2>/dev/null | LC_ALL=C grep -i 'hibernat' || echo "(none running, or not visible without the administrator password)"
		  echo "== files (only log.txt, network.txt and state are copied)"; ls -ln "$CC_JD" /Library/LaunchDaemons/org.acer*hibernat* 2>&1
		  # cp27b: which version is installed, and whether the learned device path is still the one in NVRAM (same md5)
		  echo "== md5"; for CC_JF in "$CC_JD"/*.sh "$CC_JD"/*.py "$CC_JD/learned.txt" "$CC_JD/nvram-now.txt" /Library/LaunchDaemons/org.acer*hibernat*.plist; do
			[ -f "$CC_JF" ] && [ ! -L "$CC_JF" ] && echo "$(md5 -q "$CC_JF" 2>/dev/null | cut -c1-8)  ${CC_JF##*/}"; done; } > "hibernate-job/$CC_JN/files.txt"
		for CC_JF in log.txt network.txt state; do
			cc_vsafe "$CC_JD" "$CC_JD/$CC_JF" || continue
			tail -n 4000 "$CC_JD/$CC_JF" 2>/dev/null | LC_ALL=C tr -d '\000\r' | LC_ALL=C sed -E \
				-e 's/^(lhex=).*/\1[hidden]/' -e 's/[0-9A-Fa-f]{8}-([0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}/(uuid)/g' \
				-e 's/([Kk]ey|Variables)("?[ ]*[:=][ ]*)<[^>]*>/\1\2<hidden>/g' -e 's/(%[0-9A-Fa-f]{2}[^ %]*){3,}/[hidden]/g' \
				-e 's/[0-9A-Fa-f]{16,}/[hidden]/g' -e 's/(SSID|network)([ =:]*)"[^"]*"/\1\2(hidden)/g' | cc_vtscrub > "hibernate-job/$CC_JN/$CC_JF"
		done
	done
	return 0
}
cc_hibtest() {
	CC_TD=/Library/Logs/Hibernate; { [ -d "$CC_TD" ] && [ ! -L "$CC_TD" ]; } || return 0
	{ ls "$CC_TD" 2>/dev/null | LC_ALL=C grep -E '^[A-Za-z0-9._-]+\.(log|txt)$'
	  ls -t "$CC_TD" 2>/dev/null | LC_ALL=C grep -E '^(xps-)?hibtest-[0-9]+-[0-9]+$' | while read -r CC_TF; do
		[ -L "$CC_TD/$CC_TF" ] || echo "$CC_TF"; done | head -n 5 | while read -r CC_TF; do
		ls "$CC_TD/$CC_TF" 2>/dev/null | LC_ALL=C grep -E '^[A-Za-z0-9._-]+\.(log|txt)$' | sed "s,^,$CC_TF/,"; done
	} | while read -r CC_TF; do
		cc_vsafe "$CC_TD" "$CC_TD/$CC_TF" || continue
		case "$CC_TF" in */*) mkdir -p "hibernate-test/${CC_TF%/*}" ;; *) mkdir -p hibernate-test ;; esac
		tail -c 524288 "$CC_TD/$CC_TF" 2>/dev/null | LC_ALL=C tr -d '\000\r' | case "$CC_TF" in
			*nvram*) LC_ALL=C awk -F'\t' '$1 == "boot-args" { print; next } NF > 1 { print $1 "\t(" length($0) - length($1) - 1 " characters, value not copied)"; next } /^[A-Za-z0-9:_-]+ \([0-9]+ characters\)$/ { print; next } { print "(a line without a name, not copied)" }' ;;
			*) LC_ALL=C sed -E -e 's/[0-9A-Fa-f]{8}-([0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}/(uuid)/g' -e 's/([Kk]ey|Variables)("?[ ]*[:=][ ]*)<[^>]*>/\1\2<hidden>/g' -e 's/[0-9A-Fa-f]{32,}/[hidden]/g' | cc_vtscrub ;;
		esac > "hibernate-test/$CC_TF"
	done
	if [ -f hibernate-test/xps-last-test.txt ]; then echo "== last hibernation test (all of it is in hibernate-test/)"; head -n 2 hibernate-test/xps-last-test.txt; fi >> hibernate.txt
	return 0
}
# cc_hibernate: hibernate.txt for every machine. Settings, the image file and its size against the memory, the NVRAM
# variables hibernation uses (NAMES only: IOHibernateRTCVariables holds the image key), the last sleeps and wakes.
cc_hibernate() {
	{
		echo "== hibernate settings (pmset)"
		pmset -g 2>/dev/null | grep -i -E 'hibernate|standby|autopoweroff|powernap|sleep'
		echo "== both power profiles (pmset -g custom)"
		pmset -g custom 2>/dev/null | grep -i -E 'Power:|hibernatemode|standby|autopoweroff|^ *sleep' || echo "(not offered by this system)"
		echo "== image file"
		CC_HF=$(pmset -g 2>/dev/null | awk '$1 == "hibernatefile" { print $2 }'); CC_HF=${CC_HF:-/var/vm/sleepimage}
		if [ -f "$CC_HF" ]; then ls -l "$CC_HF" 2>&1; else echo "$CC_HF: none (hibernatemode 0 never writes one)"; fi
		echo "memory: $(( $(sysctl -n hw.memsize 2>/dev/null || echo 0) / 1048576 )) MB; free on the start-up disk: $(df -k / 2>/dev/null | awk 'NR == 2 { print int($4 / 1024) " MB" }')"
		echo "== kernel"
		sysctl kern.hibernatemode kern.hibernatefile 2>/dev/null
		echo "== NVRAM variables hibernation uses (names only; their values hold the image key)"
		nvram -p 2>/dev/null | awk '{ print $1 }' | grep -i -E 'hibernat|boot-image|boot-signature|boot-switch|IOHibernate|wake-failure|SleepWakeFailure' || echo "none"
		# cp27a: one status phrase the start-up driver HibernateGuard leaves ("resume", "ordinary: no image"...)
		nvram hibernate-guard 2>/dev/null | LC_ALL=C tr -cd ' -~\t' | cut -c1-120
		ioreg -w 0 -r -c IOPMrootDomain -d 1 2>/dev/null | grep '"IOHibernateState"'      # cp27b: 2 = this start came back from hibernation
		echo "== last sleeps and wakes"
		if [ "$CC_DARWIN" -ge 10 ]; then
			cc_limit 30 pmset -g log 2>/dev/null | grep -E '(Sleep|Wake|DarkWake|Hibernate|Failure)[ 	]' | tail -n 40
		fi
		if [ "$CC_DARWIN" -ge 16 ]; then
			cc_limit 45 log show --last boot --style syslog --predicate 'eventMessage CONTAINS[c] "hibernat" OR eventMessage CONTAINS[c] "IOHibernate"' 2>/dev/null | tail -n 60
		else
			for CC_X in /var/log/kernel.log /var/log/system.log; do
				[ -f "$CC_X" ] && grep -a -i -E 'hibernat|IOHibernate' "$CC_X" | tail -n 40
			done
		fi
	} > hibernate.txt 2>&1
	cc_hibjob
	cc_hibtest
	return 0
}

# cc_lapdump <mounted partition> <to> [command prefix to read as root, or ""]: cp12c (LD153-2). LaptopDump's folders
# LAPTOP-DUMP/<date-time>/ on an EFI partition: the newest complete one (its full-dump.txt is there and not empty, LaptopDump 1.5.5) and the newest
# of all; no complete one marked = the newest two. Left on the partition, and said so: BIOS images, the SMBIOS and memory
# areas, disk identify data, network card VPD, memory SPD and MSDM (serial numbers, the Windows key, typed keys); in the lists
# the USB and disk serials and the contents of every firmware variable but the BIOS setup ones (Wi-Fi keys, the hibernation key).
cc_lapdump() {
	CC_DD="$1/LAPTOP-DUMP"; CC_DO=$2; CC_DS=${3:-}
	CC_DL=$($CC_DS ls "$CC_DD" 2>/dev/null | LC_ALL=C grep -E '^[0-9]{8}-[0-9]{6}$' | LC_ALL=C sort)
	[ -n "$CC_DL" ] || return 0
	CC_DF=""; for CC_DN in $CC_DL; do $CC_DS test -s "$CC_DD/$CC_DN/full-dump.txt" && CC_DF=$CC_DN; done
	if [ -n "$CC_DF" ]; then CC_DP=$({ echo "$CC_DF"; echo "$CC_DL" | tail -n 1; } | sort -u); else CC_DP=$(echo "$CC_DL" | tail -n 2); fi
	mkdir -p "$CC_DO"; CC_DU=""
	for CC_DN in $CC_DP; do
		[ -L "$CC_DD/$CC_DN" ] && continue
		# cp17d: 1.7 blanks private values in its texts itself; its new files are taken only from a dump that says it is by 1.7 or later
		CC_DV=$($CC_DS head -n 1 "$CC_DD/$CC_DN/summary.txt" 2>/dev/null | LC_ALL=C tr -d '\000' | LC_ALL=C sed -n 's/^LaptopDump \([0-9][0-9]*\)\.\([0-9][0-9]*\)[^0-9].*/\1 \2/p' | awk '{ print ($1 > 1 || $2 >= 7) ? "new" : "old" }')
		CC_DB=""; $CC_DS cat "$CC_DD/$CC_DN/summary.txt" 2>/dev/null | LC_ALL=C tr -d '\000' | LC_ALL=C grep -q 'NOT blanked' && { CC_DB=1; CC_DU="$CC_DU $CC_DN"; }   # cp18a
		$CC_DS find "$CC_DD/$CC_DN" -type f -size -8192 -print 2>/dev/null | while IFS= read -r CC_DX; do
			CC_DR=${CC_DX#"$CC_DD/$CC_DN/"}
			case "$CC_DR" in *[!A-Za-z0-9._/-]*|*..*|/*) continue ;; esac
			case "$(echo "$CC_DR" | tr 'A-Z' 'a-z')" in
				# cp14b: only what is named here (LaptopDump 1.6 adds whole chips); a new kind of file stays out until it is added
				acpi/*msdm*) continue ;;
				acpi/*.aml|vars/*) [ -z "$CC_DB" ] || continue ;;
			esac
			case "$(echo "$CC_DR" | tr 'A-Z' 'a-z')" in
				acpi/*.aml|acpi/*-rsdp.bin|vars/setup-*.bin|vars/sasetup-*.bin|vars/pchsetup-*.bin|vars/cpusetup-*.bin) ;;
				*/*) continue ;;
				00-*.txt|audio.txt|chips.txt|chips-not-read.txt|chipset.txt|cpu.txt|disks.txt|disks-late.txt|edid.txt|edid-late.txt) ;;
				ethernet-chip.txt|flash.txt|full-dump.txt|gpu-chip.txt|graphics.txt|input.txt|input-late-[0-9].txt|media-keys.txt|memmap.txt) ;;
				msr.txt|partial-dump.txt|pci.txt|ps2.txt|roms.txt|smbus.txt|summary.txt|superio.txt|tpm.txt|uefi-vars.txt|usb.txt|wifi-chip.txt|wmi.txt) ;;
				pmc.txt|gpio.txt|nvme.txt|hostbridge.txt|cpu-all.txt|msr-all.txt|igpu.txt|gop.txt|xhci.txt|thunderbolt.txt|cardreader.txt|dell-smbios.txt|cmos.txt|uefi-images.txt|uefi-protocols.txt|uefi-tables.txt|acpi-orig.txt|media-keys-[0-9]*.txt|*.same.txt|chip-kept.txt|snapshots-only.txt) [ "$CC_DV" = new ] || continue ;;
				io-gpio.bin|io-pm.bin|rcba.bin|mchbar.bin|dmibar.bin|epbar.bin|igd-vbt.bin|wmi-mof-*.bmf) ;;
				*) continue ;;
			esac
			case "$CC_DR" in */*) mkdir -p "$CC_DO/$CC_DN/${CC_DR%/*}" ;; *) mkdir -p "$CC_DO/$CC_DN" ;; esac
			case "$CC_DR" in
				*.txt) CC_DZ='s/^//'; [ "$CC_DR" != uefi-vars.txt ] || CC_DZ='s/^([0-9A-Fa-f]+:)( 00)?(( [3-7][0-9A-Fa-f] 00)+|( (3[0-9]|4[1-9A-Fa-f]|5[0-9Aa])){2,})/\1 (hidden)/;/^[0-9A-Fa-f]+: /s/(( [3-7][0-9A-Fa-f] 00)+( [3-7][0-9A-Fa-f])?|( (3[0-9]|4[1-9A-Fa-f]|5[0-9Aa])){2,}) *$/ (hidden)/;/^[0-9A-Fa-f]+: /s/( [3-7][0-9A-Fa-f] 00){2,}|( (3[0-9]|4[1-9A-Fa-f]|5[0-9Aa])){5,}/ (hidden)/g'      # cp24a: the same in the hex rows; cp24b: a value can go on in the next row, so shorter runs at a row's ends too
					$CC_DS cat "$CC_DX" 2>/dev/null | LC_ALL=C tr -d '\000\r' | LC_ALL=C awk -v u="$CC_DR" '
					u == "uefi-vars.txt" { if ($0 ~ /  attributes [0-9A-Fa-f]+  size [0-9]+/) { k = ($0 ~ /^(Setup|SaSetup|PchSetup|CpuSetup)  [{]/); print; if (!k) print "(contents not copied)"; next }
						if (k || $0 ~ /^(UEFI variables|are OpenDuet|[(]|$)/) print; next }
					/^ *device / { o = ""; n = 0; s = $0
						while (match(s, /"[^"]*"/)) { q = substr(s, RSTART, RLENGTH); n++
							if (n > 2 || q ~ /[0-9]/) q = "\"(hidden)\""
							o = o substr(s, 1, RSTART - 1) q; s = substr(s, RSTART + RLENGTH) }
						$0 = o s }
					u == "chips.txt" && /^USB [0-9A-Fa-f]+:[0-9A-Fa-f]+ .*[(]class / { m = split($0, w, " "); o = w[1] " " w[2]; k = 0
						for (n = 3; n <= m; n++) { if (w[n] == "(class") k = 1; o = o " " ((!k && w[n] ~ /[0-9]/) ? "(hidden)" : w[n]) }; $0 = o }
					{ print }' | LC_ALL=C sed -E -e 's/(, serial ).*(, firmware )/\1(hidden)\2/' -e 's/([Ss]erial( [Nn]umber)?[ :=]+)[^ (,][^,]*/\1(hidden)/' -e 's/(MAC\()[0-9A-Fa-f]+/\1hidden/g' -e 's/(03\.(17:[0-9A-Fa-f]{8}|0[Bb]:))[0-9A-Fa-f]+/\1(hidden)/g' -e "$CC_DZ" > "$CC_DO/$CC_DN/$CC_DR" ;;
				# cp24a (XPS bundle 25 Dec): the Setup variable holds the laptop's own service tag, and macOS only knows the made-up serial
				# number (LaptopDump blanks it itself from 1.7 on): 5 or more letters and digits in two-byte text, or 7 or more capitals and digits, become X
				vars/*|VARS/*) [ -x /usr/bin/perl ] && $CC_DS cat "$CC_DX" 2>/dev/null | /usr/bin/perl -0777 -e 'binmode STDIN; binmode STDOUT; $_ = <STDIN>; exit 1 unless defined $_;
						s/((?:[A-Za-z0-9-]\0){5,})/"X\0" x (length($1) \/ 2)/ge; s/([A-Z0-9]{7,})/my $x = $1; $x =~ m{[0-9]} ? "X" x length($x) : $x/ge; print or exit 1;' > "$CC_DO/$CC_DN/$CC_DR" 2>/dev/null || rm -f "$CC_DO/$CC_DN/$CC_DR" ;;
				*) $CC_DS cat "$CC_DX" > "$CC_DO/$CC_DN/$CC_DR" 2>/dev/null ;;
			esac
		done
	done
	{ echo "$(echo "$CC_DL" | wc -l | tr -d ' ') hardware dump(s) on the EFI partition; copied here: $(echo $CC_DP)"
	  if [ -n "$CC_DF" ]; then echo "complete dump: $CC_DF"; else echo "none is marked complete (full-dump.txt): the newest two are copied"; fi
	  [ -z "$CC_DU" ] || echo "left out of$CC_DU: the ACPI tables (acpi) and BIOS setup variables (vars), because the dump says that serial numbers in them are NOT blanked"
	  echo "not copied, still on the partition: BIOS and chip images (flash-spi.bin, rom-top4m.bin, bios-chip.*, *-chip-*.bin, gpu-bios-*.bin, rom/*.rom), md5.txt, any file this step does not know, PCI Express configuration space (pciext, it can hold the network card's MAC address), the screen's EDID (edid*.bin, igd-opregion.bin), CMOS contents (cmos.bin, cmos-ext.bin: they can hold a BIOS password), the embedded controller's memory (ec-*.bin), SMBIOS and memory areas, disk identify data, VPD, SPD, MSDM and the contents of firmware variables that are not BIOS setup (they hold serial numbers and keys)"
	} > "$CC_DO/README.txt"
	return 0
}
# cc_oc_hib <folder with opencore-*.txt> <to, or ""> <config.plist>: cp10w (XPS hibernate thread). The start right after a
# hibernation that did not resume is the evidence, and one more restart hid it: up to 3 older logs that show a waiting
# image go to <to>/hibernation/ ("" = only named, they are in the bundle already). hibernate.txt lists them and says when
# the installed config writes no log file. OpenCore's lines (AppleHibernate.c, OpenCoreMisc.c): "OCB: boot-image is N
# bytes - %r", "OC: Hibernation activation - %r, hibernation wake - yes|no", "OCB: Found legacy boot-switch-vars". They
# hold sizes only; long hex on any line that names a key variable is hidden all the same.
cc_oc_hib() {
	{
		echo; echo "== OpenCore logs that show a hibernation (newest 12 on the EFI partition checked)"
		CC_HV=$(/usr/libexec/PlistBuddy -c "Print :Misc:Debug:Target" "$3" 2>/dev/null)
		case "$CC_HV" in
			''|*[!0-9]*) echo "Misc > Debug > Target: not read" ;;
			0) echo "Misc > Debug > Target is 0: OpenCore writes no logs here now (Release install). Install the Debug setup before a hibernation test; logs below are from an earlier Debug install." ;;
			*) if [ $((CC_HV & 65)) = 65 ]; then echo "Misc > Debug > Target $CC_HV: log files are on (the Debug build writes the most)"
			   else echo "Misc > Debug > Target $CC_HV: logging to a file is off (it needs 1 and 64), so no new logs are written"; fi ;;
		esac
		CC_HN=0; CC_HC=0
		for CC_HF in $(ls "$1" 2>/dev/null | grep '^opencore-[0-9-]*\.txt$' | sort -r | head -n 12); do
			[ -f "$1/$CC_HF" ] || continue; CC_HN=$((CC_HN + 1))
			CC_HL=$(LC_ALL=C tr -d '\000\r' < "$1/$CC_HF" 2>/dev/null | LC_ALL=C grep -E 'boot-image is [1-9][0-9]* bytes|hibernation wake - yes|Found legacy boot-switch-vars' | head -n 4)
			[ -n "$CC_HL" ] || continue
			CC_HC=$((CC_HC + 1)); [ "$CC_HC" -le 3 ] || break
			echo "$CC_HF:"; printf '%s\n' "$CC_HL" | LC_ALL=C cut -c1-200 | sed 's/^/   /'
			if [ -n "$2" ] && [ ! -f "$2/$CC_HF" ]; then mkdir -p "$2/hibernation"
				LC_ALL=C tr -d '\000\r' < "$1/$CC_HF" 2>/dev/null | LC_ALL=C sed -E '/[Kk][Ee][Yy]|RTCVar|boot-switch|boot-signature/s/[0-9A-Fa-f]{16,}|([0-9A-Fa-f]{2}[ :,]){7,}[0-9A-Fa-f]{2}/[hidden]/g' > "$2/hibernation/$CC_HF"
			fi
		done
		echo "checked: $CC_HN log(s); $([ "$CC_HC" = 0 ] && echo "none shows a hibernation" || echo "newest $([ "$CC_HC" -gt 3 ] && echo 3 || echo "$CC_HC") listed above")"
	} >> hibernate.txt 2>&1
	return 0
}
# cc_oc_this_boot <folder with opencore-*.txt> <to>: only the OpenCore log of THIS start-up (deep pass 16 Dec: XPS
# bundles carried 5-day-old Debug logs and no log of the boot being diagnosed). The name is the firmware clock (UTC on
# a Mac or most PCs, local time on some), so both readings count: the newest log from 30 minutes before the kernel
# started up to 2 minutes after it. None: <to>/NO-LOG-THIS-BOOT.txt says why (Release build writes none).
cc_oc_this_boot() {
	CC_OF=$1; CC_OD=$2; mkdir -p "$CC_OD"
	CC_TZ=$(date +%z | awk '{ s = (substr($0, 1, 1) == "-") ? -1 : 1; print s * (substr($0, 2, 2) * 3600 + substr($0, 4, 2) * 60) }')
	CC_BEST=""; CC_BT=0; CC_RN=$(cc_root_name); CC_SKIP=""; CC_OTH=""; CC_OT=0; CC_ONM=""
	for CC_X in "$CC_OF"/opencore-*.txt; do
		[ -f "$CC_X" ] || continue
		# deep pass 2 (bundle 1215-211440): a stick's start 3 min earlier ("Install OS X Mavericks", same 13.4.0 kernel)
		# was taken for this one ("Mavericks"). A log whose picker choice names another volume is never this start.
		CC_LNM=$(LC_ALL=C tr -d '\000' < "$CC_X" | sed -n 's/.*OCB: Should boot from [0-9]*\. \(.*\) (T:.*/\1/p' | tail -n 1)
		CC_N=${CC_X##*/}; CC_N=${CC_N#opencore-}; CC_N=${CC_N%.txt}
		CC_U=$(date -j -u -f '%Y-%m-%d-%H%M%S' "$CC_N" +%s 2>/dev/null) || continue
		if [ -n "$CC_RN" ] && [ -n "$CC_LNM" ] && [ "$CC_LNM" != "$CC_RN" ]; then
			# cp10h (E6230 17 Dec: entry "mac", volume "Archive SSD", the log of this very start skipped): a picker name
			# can be a custom label, so another name is only remembered; it is taken below when it is the newest log
			# of all, from 10 minutes before the kernel started (either clock reading) and nothing with this name is
			CC_SKIP="$CC_SKIP ${CC_X##*/} (started \"$CC_LNM\")"
			for CC_W in "$CC_U" $((CC_U - CC_TZ)); do
				[ "$CC_BOOT" -gt 0 ] && [ "$CC_W" -ge $((CC_BOOT - 600)) ] && [ "$CC_W" -le $((CC_BOOT + 120)) ] && [ "$CC_W" -gt "${CC_OT:-0}" ] && { CC_OTH=$CC_X; CC_OT=$CC_W; CC_ONM=$CC_LNM; }
			done
			continue
		fi
		for CC_W in "$CC_U" $((CC_U - CC_TZ)); do
			if [ "$CC_BOOT" -gt 0 ] && [ "$CC_W" -ge $((CC_BOOT - 1800)) ] && [ "$CC_W" -le $((CC_BOOT + 120)) ] && [ "$CC_W" -gt "$CC_BT" ]; then
				CC_BEST=$CC_X; CC_BT=$CC_W
			fi
		done
	done
	if [ -z "$CC_BEST" ] && [ -n "$CC_OTH" ] && [ "$(ls -t "$CC_OF"/opencore-*.txt 2>/dev/null | head -n 1)" = "$CC_OTH" ]; then
		cp "$CC_OTH" "$CC_OD/" 2>/dev/null
		echo "${CC_OTH##*/}: taken by its time (the newest log, written as this system started); its picker entry is \"$CC_ONM\", this volume is \"$CC_RN\" (a custom picker name)." > "$CC_OD/PICKED-BY-TIME.txt"
	elif [ -n "$CC_BEST" ]; then
		cp "$CC_BEST" "$CC_OD/" 2>/dev/null
	else
		CC_OV=$(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null | awk '{ print $2 }')
		{ echo "No OpenCore log from this start-up (it began $(date -r "$CC_BOOT" 2>/dev/null))."
		  case "$CC_OV" in
			DBG-*) echo "OpenCore $CC_OV is the troubleshooting build, so a log should be there: Misc > Debug > Target may not include the file (bit 0x40; 0x10 is the UEFI variable), or the EFI partition was full." ;;
			REL-*) echo "OpenCore $CC_OV is the Release build, which writes no log file. Choose the troubleshooting (Debug) setup in the installer for one." ;;
			'') echo "OpenCore did not start this system (no opencore-version in NVRAM)." ;;
			*) echo "OpenCore $CC_OV." ;;
		  esac
		  [ -n "$CC_SKIP" ] && echo "Logs from about this time that started another volume, not \"$CC_RN\" (not copied):$CC_SKIP"
		  echo "Older logs on the partition (not copied):"; ls -l "$CC_OF"/opencore-*.txt 2>/dev/null | tail -n 5
		} > "$CC_OD/NO-LOG-THIS-BOOT.txt"
	fi
	return 0
}

# CC_HAWK (cp12): awk functions that hide the values of the NVRAM variables holding the hibernation image key and place, always
# as REDACTED (never the last characters): "name<TAB>value" (nvram -p), "name" = <..> or ".." (ioreg), <key>name</key> with
# its value on the same line, the next or over many (nvram.plist, ioreg -a). hs is the state between lines (0 at a file start).
CC_HAWK='function hx(l,   o, m) {
		o = ""
		while (1) {
			if (hs == 2) {
				m = index(l, "</"); if (!m) { if (l ~ /[^ \t\r]/) sub(/[^ \t].*/, "REDACTED", l); return o l }
				if (substr(l, 1, m - 1) ~ /[^ \t\r]/) o = o "REDACTED" substr(l, m, 2); else o = o substr(l, 1, m + 1)
				l = substr(l, m + 2); hs = 0
			} else if (hs == 1) {
				if (l !~ /[^ \t\r]/) return o l
				if (match(l, /^[ \t\r]*<[a-z]+[^>]*>/)) { m = substr(l, RSTART, RLENGTH); o = o m; l = substr(l, RLENGTH + 1); hs = (m ~ /\/>$/) ? 0 : 2 }
				else hs = 0
			} else {
				if (!match(l, "<key>[^<]*" HN "</key>")) return o l
				o = o substr(l, 1, RSTART + RLENGTH - 1); l = substr(l, RSTART + RLENGTH); hs = 1
			}
		}
	}
	function hid(l,   o, g, i, c) {
		if (hs || index(l, "<key>")) return hx(l)
		if (match(l, HN "\t")) { i = RSTART + RLENGTH; g = substr(l, i); if (g !~ /^\([0-9]+ characters/) l = substr(l, 1, i - 1) "REDACTED" }
		o = ""
		while (match(l, "\"([^\"]*:)?" HN "\"[ \t]*[=:][ \t]*(<[^>]*>?|\"[^\"]*\"?)")) {
			g = substr(l, RSTART, RLENGTH); o = o substr(l, 1, RSTART - 1); l = substr(l, RSTART + RLENGTH)
			i = index(substr(g, 2), "\"") + 1; c = substr(g, i + 1); match(c, /[<"]/)
			o = o substr(g, 1, i) substr(c, 1, RSTART) "REDACTED" (substr(c, RSTART, 1) == "<" ? ">" : "\"")
		}
		return o l
	}
	function sv(v) {      # cp15: a serial number as it may stay: its last 4 characters, or nothing of a short one
		if (v !~ /[0-9A-Za-z]/ || index(v, "\342\200\246") == 1 || v == "REDACTED") return v
		sub(/[ \t]+$/, "", v)
		return length(v) < 8 ? "REDACTED" : "\342\200\246" substr(v, length(v) - 3)
	}
	function sq(s,   n, i) {      # the quote that ends a value: not after a backslash, and before , } ) ] ; a blank or the end
		n = 0
		while (i = index(s, "\"")) {
			n += i; if ((i == 1 || substr(s, i - 1, 1) != "\\") && (i == length(s) || substr(s, i + 1, 1) ~ /[],}); \t\r]/)) return n
			s = substr(s, i + 1)
		}
		return 0
	}
	function edid(h,   i, z) {      # cp15c: a screen data block in hex: its serial number (bytes 12-15) and serial text (ff descriptors) as zeros
		z = "00000000000000000000000000"
		if (length(h) >= 32) h = substr(h, 1, 24) "00000000" substr(h, 33)
		for (i = 109; i < 218; i += 36) if (tolower(substr(h, i, 8)) == "000000ff") h = substr(h, 1, i + 9) substr(z, 1, length(substr(h, i + 10, 26))) substr(h, i + 36)
		return h
	}
	function geo(l) {      # cp38a: where the laptop is: SkyLight logs "time zone based location -12.345678,123.456789" for the light and dark switch
		if (l ~ /[Ll]oc(ation|_|:| )|[Cc]oord/) gsub(/-?[0-9][0-9]*\.[0-9][0-9][0-9][0-9]*, ?-?[0-9][0-9]*\.[0-9][0-9][0-9][0-9]*/, "(place removed)", l)
		if (l ~ /[Ll](at|ong)itude[^0-9]*[:=][^0-9]*[0-9]/) gsub(/-?[0-9][0-9]*\.[0-9][0-9][0-9][0-9]*/, "(place removed)", l)
		return l
	}
	function ser(l,   o, c, i, v) {      # cp15: "Serial Number"="x", = <x>, = x and = (x), also inside the registry one-line dictionaries
		# cp15c: the USB signature is vendor, product and revision (12 digits), then the serial number as hex
		o = ""
		while (match(l, /UsbDeviceSignature"?[ \t]*[=:][ \t]*<[0-9A-Fa-f]*/)) {
			v = substr(l, RSTART, RLENGTH); i = index(v, "<"); o = o substr(l, 1, RSTART - 1) substr(v, 1, i + 12); l = substr(l, RSTART + RLENGTH)
			if (length(v) > i + 12) { o = o "REDACTED"; sub(/^REDACTED/, "", l) }
		}
		l = o l; o = ""
		while (match(l, /00[Ff][Ff][Ff][Ff][Ff][Ff][Ff][Ff][Ff][Ff][Ff][Ff]00[0-9A-Fa-f]*/)) {
			o = o substr(l, 1, RSTART - 1) edid(substr(l, RSTART, RLENGTH)); l = substr(l, RSTART + RLENGTH) }
		l = o l
		if (match(l, /USBMSC Identifier[^:]*:[ \t]*/)) {      # the kernel: <serial> 0x<vendor> 0x<product> 0x<revision>
			o = substr(l, 1, RSTART + RLENGTH - 1); l = substr(l, RSTART + RLENGTH)
			i = match(l, /(^|[ \t]+)0x[0-9A-Fa-f]+[ \t]+0x/) ? RSTART : length(l) + 1
			return o sv(substr(l, 1, i - 1)) substr(l, i)
		}
		if (match(l, /^[ \t|]*Serial Number[^:"=]*:[ \t]+/)) {      # system_profiler: also a value with blanks in it
			o = substr(l, 1, RLENGTH); v = substr(l, RLENGTH + 1); if (v ~ /[^ \t\r][ \t]+[^ \t\r]/ && v ~ /[0-9]/) { sub(/[ \t\r]+$/, "", v); return o sv(v) }
		}
		o = ""
		while (match(l, SK)) {
			o = o substr(l, 1, RSTART + RLENGTH - 1); l = substr(l, RSTART + RLENGTH); c = substr(l, 1, 1)
			if (c == "\"" || c == "<" || c == "(") {
				if (c == "\"") i = sq(substr(l, 2)); else i = index(substr(l, 2), c == "<" ? ">" : ")")
				if (!i) i = length(l)
				v = substr(l, 2, i - 1); l = substr(l, i + 1)
				if (c == "\"") v = sv(v); else if (v ~ /[1-9A-Za-z]/) v = "REDACTED"
				o = o c v
			} else if (match(l, /^[0-9A-Za-z._-]+/)) {
				v = substr(l, 1, RLENGTH); l = substr(l, RLENGTH + 1)
				if (length(v) > 3 && v !~ /^(0+|0x0+|true|false|None|none|null|IO[A-Z].*)$/) v = "REDACTED"
				o = o v
			}
		}
		return o l
	}
	BEGIN { SP = "[Ss][Ee][Rr][Ii][Aa][Ll]"
		SK = "\"[^\"=]*" SP "([ _-]?([Nn][Uu][Mm][Bb][Ee][Rr]|[Nn][Uu][Mm]|[Nn][Oo]|[Ss][Tt][Rr][Ii][Nn][Gg]))*\"[ \t]*[=:][ \t]*"
		SL = SP "|UsbDeviceSignature|00[Ff][Ff][Ff][Ff][Ff][Ff]|USBMSC"
		HP = "boot-(image|signature|switch)|ibernat"; hs = 0
		HN = "(boot-image[A-Za-z0-9_-]*|boot-signature|boot-switch-vars|[A-Za-z0-9_-]*[Hh]ibernat[A-Za-z0-9_-]*([Kk][Ee][Yy]|[Vv]ariables)[A-Za-z0-9_-]*)" }
	'
# cc_privacy_file <file>: the same privacy pass for a one-file result (Wi-Fi & Bluetooth, performance, trackpad test):
# the file goes through cc_privacy in a private folder of its own and comes back only when the check passed. 1 = it
# still held a private detail (the caller then reports @@FAIL and removes it).
cc_privacy_file() {
	CC_PFD=$(mktemp -d /tmp/collect-ccf.XXXXXX 2>/dev/null) || return 1
	chmod 700 "$CC_PFD"; { mkdir "$CC_PFD/w" && cp "$1" "$CC_PFD/w/"; } 2>/dev/null || { rm -rf "$CC_PFD"; CC_PFD=""; return 1; }
	if ( CC_PDB=$CC_PFD; trap '[ -n "${CC_PP:-}" ] && cc_killtree "$CC_PP"; exit 130' INT TERM HUP; cd "$CC_PFD/w" && cc_privacy >/dev/null 2>&1 ) && cat "$CC_PFD/w/${1##*/}" > "$1"; then
		rm -rf "$CC_PFD"; CC_PFD=""; return 0
	fi
	rm -rf "$CC_PFD"; CC_PFD=""; return 1
}

# cc_bootsec [sudo or ""]: cp18a, start-sectors.txt (8730G, 23 Dec: only a blinking cursor, its SSD had no start-up code and no bundle showed
# it). Internal disks only, read-only, nothing is mounted: the first 440 bytes and the partition table of the disk, the first sector of the
# EFI / FAT and Mac OS X partitions, fdisk, gpt, the file list of an EFI partition that is mounted already. Disk signature, volume serials
# and labels are left out; of an APFS partition only what it is (its first block holds an id).
CC_BSA='function nz(a, e,   i, c) { c = 0; for (i = a; i <= e; i++) if (b[i]) c++; return c }
function txt(a, l,   i, s) { s = ""; for (i = a; i < a + l; i++) s = s (b[i] >= 32 && b[i] < 127 ? sprintf("%c", b[i]) : "."); return s }
function hex(a, e,   i, s) { s = ""; for (i = a; i <= e; i++) { if (i == a || i % 16 == 0) { if (s != "") print s; s = sprintf("    %03x ", i) } s = s " " ((i >= h1 && i <= h2) ? ".." : sprintf("%02x", b[i])) } print s }
function le(a) { return b[a] + 256 * b[a + 1] + 65536 * b[a + 2] + 16777216 * b[a + 3] }
{ for (i = 1; i <= NF; i++) b[n++] = $i + 0 }
END {
	if (n < 512) { print "  could not be read (administrator rights are needed)"; exit }
	h1 = -1; h2 = -1; sig = (b[510] == 85 && b[511] == 170) ? "55 aa (right)" : sprintf("%02x %02x (WRONG: 55 aa expected)", b[510], b[511])
	if (m == "disk") {
		c = nz(0, 439)
		if (c) print "  start-up code: there, " c " of 440 bytes are not zero"; else print "  start-up code: NONE, all 440 bytes are zero (a PC BIOS cannot start from this disk: blinking cursor)"
		print "  end mark: " sig; if (c) hex(0, 439); print "    (1b8 to 1bd, the disk signature, are left out)"
		act = 0
		for (p = 0; p < 4; p++) { o = 446 + 16 * p; f = "not active"; if (b[o] == 128) { act++; f = "ACTIVE" } else if (b[o]) f = sprintf("flag %02x (wrong)", b[o])
			printf "  partition %d: %s, type %02x, first sector %.0f, sectors %.0f\n", p + 1, f, b[o + 4], le(o + 8), le(o + 12) }
		print "  active partitions: " act; exit }
	if (txt(32, 4) == "NXSB") { print "  APFS (contents not copied: an id is in this block)"; exit }
	k = "no known format"
	if (txt(82, 5) == "FAT32") { k = "FAT32"; h1 = 67; h2 = 81 } else if (txt(54, 4) == "FAT1") { k = txt(54, 5); h1 = 39; h2 = 53 }
	else if (txt(3, 4) == "NTFS") { k = "NTFS"; h1 = 72; h2 = 79 } else if (txt(3, 5) == "EXFAT") { k = "exFAT"; h1 = 100; h2 = 103 }
	if (!nz(0, 511)) { print "  first sector: all zero (no start-up code; right for a Mac OS X partition that OpenCore starts)"; exit }
	print "  first sector: " k ", end mark: " sig; if (h1 > 0) print "    (the volume serial and label are shown as ..)"
	if (k == "no known format" && b[510] != 85) { print "  (contents not copied)"; exit }
	hex(0, 511) }'
cc_bs1() {
	# cc_bs1 <disk or partition> <disk|part>
	$CC_BSU dd if="/dev/r$1" bs=4096 count=1 2>/dev/null | dd bs=512 count=1 2>/dev/null | od -A n -v -t u1 | LC_ALL=C awk -v m="$2" "$CC_BSA"
}
cc_bsdisk() {
	CC_BI=$(diskutil info "$1" 2>/dev/null)
	echo "$CC_BI" | grep -q -E '^ *(Virtual: *Yes|Protocol: *Disk Image|Optical )' && return 0
	if echo "$CC_BI" | grep -q -E '^ *(Internal|Device Location): '; then echo "$CC_BI" | grep -q -E '^ *(Internal: *Yes|Device Location: *Internal)' || return 0
	else echo "$CC_BI" | grep -q -E '^ *Protocol: *(ATA|SATA|PCI|NVMe)' || return 0; fi
	echo; echo "==== $1 (internal)"; cc_bs1 "$1" disk
	[ -x /usr/sbin/fdisk ] && { echo "-- fdisk"; $CC_BSU /usr/sbin/fdisk "/dev/$1" 2>&1 < /dev/null | head -n 30; }
	[ -x /usr/sbin/gpt ] && { echo "-- gpt -r show"; $CC_BSU /usr/sbin/gpt -r show "$1" 2>&1 < /dev/null | head -n 60 | sed -e 's/C12A7328-F81F-11D2-BA4B-00A0C93EC93B/EFI system/' -e 's/48465300-0000-11AA-AA11-00306543ECAC/Mac OS X (HFS)/' -e 's/7C3457EF-0000-11AA-AA11-00306543ECAC/APFS/' -e 's/426F6F74-0000-11AA-AA11-00306543ECAC/Apple boot/' -e 's/EBD0A0A2-B9E5-4433-87C0-68B6B72699C7/Windows data/'; }
	diskutil list "$1" 2>/dev/null | awk '$2 ~ /^(EFI|DOS_FAT_(12|16|32)|Windows_FAT_(16|32)|MS-DOS|Apple_(HFS|HFSX|APFS|CoreStorage|Boot))$/ && $NF ~ /^disk[0-9]+s[0-9]+$/ { print $NF, $2 }' | head -n 12 | while read -r CC_BP CC_BT; do
		echo "-- $CC_BP ($CC_BT)"; cc_bs1 "$CC_BP" part
		case "$CC_BT" in Apple_*) continue ;; esac
		CC_BM=$(mount | sed -n "s,^/dev/$CC_BP on \(.*\) ([^(]*)\$,\1,p" | head -n 1)
		if [ -z "$CC_BM" ]; then echo "  not mounted: no file list"
		elif [ "$CC_BT" = EFI ] || $CC_BSU test -d "$CC_BM/EFI"; then echo "  file list of its top folder:"; $CC_BSU ls -la "$CC_BM" 2>&1 | head -n 100 | cut -c1-200 | sed 's/^/    /'; fi
	done
}
cc_bsnone() {
	echo; echo "== no disk was recognised as internal; what diskutil says of each:"
	for CC_BD in $(diskutil list 2>/dev/null | sed -n 's,^/dev/\(disk[0-9][0-9]*\).*,\1,p' | head -n 12); do
		echo "-- $CC_BD"; diskutil info "$CC_BD" 2>&1 | LC_ALL=C grep -E '^ *([A-Za-z]+ )*(Internal|Location|Protocol|Virtual|Whole|Ejectable|Removable|Type|Size)( [A-Za-z]+)*:' | cut -c1-120
	done
}
cc_bootsec() {
	CC_BSU=${1:-}
	{ echo "Start-up sectors of the internal disks (read only; disk signature, volume serials and labels left out)"
	  for CC_BD in $(diskutil list 2>/dev/null | sed -n 's,^/dev/\(disk[0-9][0-9]*\).*,\1,p' | head -n 12); do cc_limit 20 cc_bsdisk "$CC_BD"; done
	  echo; echo "== restart needed after an Apple update (/var/run/acer-restart-needed)"
	  if [ -f /var/run/acer-restart-needed ]; then ls -l /var/run/acer-restart-needed; head -n 20 /var/run/acer-restart-needed | cut -c1-300; else echo "(no)"; fi
	} > start-sectors.txt 2>&1
	# cp23a: 10.4 - 10.6 may word it otherwise; no disk name or volume name, they can be personal
	LC_ALL=C grep -q '^==== ' start-sectors.txt || cc_limit 60 cc_bsnone >> start-sectors.txt 2>&1
	return 0
}

# cc_vtd: vtd-vtx.txt, what the VT-d / VT-x choice did (moved here from Collect Logs 1.0.14's own step, redesign round
# ui-7j3, so Terminal runs get it too and it goes through the privacy pass): the vtd= device choice from NVRAM, AppleVTD,
# the firmware's DMAR table (and OpenCore SysReport DMAR dumps in the bundle), hv_support / VMX, and on 10.12+ (not
# quick) IOPCIFamily's VT-d / DMAR / mapper lines of this boot. Runs as the user; names and hex only.
cc_vtd() {
	{
		echo "== device choice (NVRAM acer5920g-devices): vtd=$(nvram acer5920g-devices 2>/dev/null | sed -n 's/.*vtd=\([^ %]*\).*/\1/p')"
		echo; echo "== AppleVTD"
		ioreg -r -c AppleVTD -l 2>/dev/null || true
		echo; echo "== DMAR (ACPI Tables)"
		ioreg -l -w0 -p IOService -r -c AppleACPIPlatformExpert -d 1 2>/dev/null | tr ',' '\n' | grep '"DMAR"' | head -n 4
		find . -path '*SysReport*' -iname '*DMAR*' 2>/dev/null | while read -r CC_X; do echo "SysReport dump: $CC_X ($(wc -c < "$CC_X" | tr -d ' ') bytes)"; done
		echo; echo "== VT-x"
		sysctl kern.hv_support 2>/dev/null || echo "kern.hv_support: (not on this system)"
		CC_CF=$(sysctl -n machdep.cpu.features 2>/dev/null); echo "machdep.cpu.features: $CC_CF"
		case " $CC_CF " in *" VMX "*) echo "VMX: yes (VT-x on in the firmware)" ;; *) echo "VMX: not listed" ;; esac
		CC_VL=""
		if [ "$CC_DARWIN" -ge 16 ] && [ -z "${EFI5920G_LOG_QUICK:-}" ]; then
			echo; echo "== IOPCIFamily VT-d / DMAR / mapper lines, this boot"
			CC_VL=$(cc_limit 90 log show --last boot --style compact --predicate 'sender == "IOPCIFamily" OR (process == "kernel" AND (eventMessage CONTAINS[c] "vtd" OR eventMessage CONTAINS[c] "dmar" OR eventMessage CONTAINS[c] "mapper"))' | grep -i -E 'vtd|dmar|mapper|stopped:' | tail -n 400); [ -z "$CC_VL" ] || printf '%s\n' "$CC_VL"
		fi
		# cp10h (E6230 17 Dec: the sections above empty, DMAR only in dmesg): the message buffer (root; 10.4 - 26)
		echo; echo "== VT-d / DMAR lines in the message buffer (dmesg)"
		if [ "$(id -u)" = 0 ]; then CC_X=$(cc_limit 30 dmesg 2>/dev/null | LC_ALL=C grep -i -E 'vtd|dmar|DMA remap|mapper' | tail -n 200); [ -z "$CC_X" ] || printf '%s\n' "$CC_X"; else CC_X=""; echo "(needs the administrator run)"; fi
		ioreg -l -w0 -p IOService -r -c AppleACPIPlatformExpert -d 1 2>/dev/null | grep -q '"DMAR"' || {      # cp16: judged on both logs; "No DMAR ACPI table" is no proof of one
			if printf '%s\n%s\n' "$CC_VL" "$CC_X" | LC_ALL=C grep -i dmar | LC_ALL=C grep -q -i -v -E 'no dmar|not found'; then echo "(the registry lists no DMAR table, the lines above name one: VT-d is on in the firmware)"
			elif [ "$(id -u)" != 0 ]; then echo "(no DMAR table seen; whether VT-d is on is not known without the administrator run)"
			else echo "(no DMAR table found in ACPI: VT-d is off in the firmware, or OpenCore drops the table)"; fi; }
	} > vtd-vtx.txt 2>&1
	return 0
}

# cc_patchstate [dir]: root-patch state, read-only (OCLP thread: legacypatch INTEGRATION-CONTRACT 51d7ce7c s8.3, UI-CONTRACT
# s6). Only the read-only verbs: status --json, validate, detect, kdk-local find. Whatever isn't on this system is skipped
# with a plain line; 11+ only commands are skipped before Darwin 20.
cc_patchstate() {
	CC_PD="${1:-root-patches}"; mkdir -p "$CC_PD"; CC_LPD="/Library/Application Support/LegacyPatch"
	{
		CC_LPE=""; CC_PB="Library/PreferencePanes/AspireSMC.prefPane/Contents/Resources/LegacyPatch.bundle/Contents/MacOS/legacypatch"
		for CC_X in "$CC_LPD/legacypatch" "$CC_LPD/bin/legacypatch" "/$CC_PB" \
			"$(eval echo "~$(stat -f %Su /dev/console 2>/dev/null)" 2>/dev/null)/$CC_PB"; do [ -x "$CC_X" ] && { CC_LPE=$CC_X; break; }; done
		if [ -n "$CC_LPE" ]; then
			CC_LDA=""; CC_X=${CC_LPE%/*}; [ -f "$CC_X/lpdata.txt" ] || CC_X="${CC_X%/*}/Resources"   # as Collect Logs 1.0.16
			[ -f "$CC_X/lpdata.txt" ] && CC_LDA="--data $CC_X/lpdata.txt"
			echo "engine: $CC_LPE ${CC_LDA:+($CC_LDA)}"
			for CC_X in "status --json" validate detect; do
				echo "== legacypatch $CC_X"; cc_limit 120 "$CC_LPE" $CC_X ${CC_LDA:+--data} ${CC_LDA:+"${CC_LDA#--data }"}; echo
			done
		else echo "== legacypatch: not installed here ($CC_LPD)"; echo; fi
		if [ -x "$CC_LPD/kdk-local.command" ]; then echo "== kdk-local.command find"; cc_limit 120 "$CC_LPD/kdk-local.command" find; echo; fi
		echo "== csrutil status"; if command -v csrutil >/dev/null 2>&1; then csrutil status 2>&1; else echo "(no csrutil before 10.11)"; fi
		if [ "$CC_DARWIN" -ge 20 ]; then
			echo; echo "== csrutil authenticated-root status"; csrutil authenticated-root status 2>&1
			echo; echo "== diskutil apfs listSnapshots /"; cc_limit 60 diskutil apfs listSnapshots /
		fi
		echo; echo "== bless --info /"; bless --info / 2>&1
		echo; echo "== /Library/Developer/KDKs"; ls -l /Library/Developer/KDKs 2>/dev/null || echo "(none)"
		echo; echo "== AMFIPass"; cc_kgrep -i amfipass; case $? in 0|2) ;; *) echo "(not loaded)" ;; esac
		if [ "$CC_DARWIN" -ge 20 ]; then echo; echo "== kmutil showloaded --list-only"; cc_limit 90 kmutil showloaded --list-only; fi
		CC_CU=$(stat -f %Su /dev/console 2>/dev/null)
		echo; echo "== Moraea / Amy keys in the user's global defaults"
		if [ -n "$CC_CU" ] && [ "$CC_CU" != root ] && [ "$(id -u)" = 0 ]; then
			sudo -u "$CC_CU" defaults read -g 2>/dev/null | grep -i -E 'moraea|amy' || echo "(none)"
		else defaults read -g 2>/dev/null | grep -i -E 'moraea|amy' || echo "(none)"; fi
	} > "$CC_PD/patch-state.txt" 2>&1
	for CC_X in "/Library/Logs/LegacyPatch.log" "$CC_LPD/wanted.txt" "$CC_LPD/last-auto.txt" \
		"/Library/Preferences/org.aspire5920g.legacypatch.plist" "/System/Library/CoreServices/OpenCore-Legacy-Patcher.plist"; do
		[ -f "$CC_X" ] || continue
		case "$CC_X" in *.log) tail -n 4000 "$CC_X" > "$CC_PD/${CC_X##*/}" 2>/dev/null ;;
			*.plist) plutil -convert xml1 -o "$CC_PD/${CC_X##*/}" "$CC_X" 2>/dev/null || cp "$CC_X" "$CC_PD/" 2>/dev/null ;;
			*) cp "$CC_X" "$CC_PD/" 2>/dev/null ;; esac
	done
	return 0
}

# cc_nvweb [file]: NVIDIA Web Driver switch state (nvweb-1 UI-CONTRACT): the script's read-only `status` (as root it adds
# config_on / config, the real switch state; on_this_boot is the nvram view), plus nvram nvda_drv and loaded drivers.
cc_nvweb() {
	{
		CC_NV=""; for CC_X in "/Library/Application Support/Acer5920G/nvidia-webdriver/nvidia-webdriver.command" \
			"${CC_EXTRAS:-/nonexistent}/nvidia-webdriver/nvidia-webdriver.command"; do [ -f "$CC_X" ] && { CC_NV=$CC_X; break; }; done
		if [ -n "$CC_NV" ]; then echo "== $CC_NV status"; cc_limit 60 /bin/bash "$CC_NV" status
		else echo "== nvidia-webdriver.command: not installed here"; fi
		echo; echo "== nvram nvda_drv"; nvram nvda_drv 2>&1
		echo; echo "== loaded NVIDIA drivers"; cc_kgrep -i -E 'nvda|geforce|nvidia'; case $? in 0|2) ;; *) echo "(none)" ;; esac
	} > "${1:-nvidia-webdriver.txt}" 2>&1
	return 0
}

# cc_pods <file> (cp45a, cp45b): the AirPods as our menu app logged them (AspireSMC: AirPods: ...), one line per drop with its length and what the app
# knew, then their volume, sound quality and connection lines. Only the app's own fixed sentences: nothing that can name a device or a network
CC_PODSP='
my %mon; @mon{qw(Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec)} = (0 .. 11); my @cum = (0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334); my (@d, @k, $o, %n, @len, %why);
sub sec { my $t = shift; $t =~ /^(?:([A-Z][a-z][a-z]) +(\d+)|\d+-(\d+)-(\d+)) (\d+):(\d+):(\d+)/ or return 0; my ($m, $d) = defined $1 ? ($mon{$1}, $2) : ($3 - 1, $4); (($cum[$m || 0] + $d) * 24 + $5) * 3600 + $6 * 60 + $7 }
while (<STDIN>) { next unless /^([A-Z][a-z][a-z] [ \d]\d \d\d:\d\d:\d\d|\d{4}-\d\d-\d\d \d\d:\d\d:\d\d).*?(?:AspireSMC|LegacySMC): AirPods: (.*)/; my ($t, $m) = ($1, $2); $m =~ s/\s+$//;
	if ($m =~ /^the link went after (\d+) s, (.*?) \((.*)\); connecting by itself waits (\d+) min/) { my ($s, $c, $w, $h) = ($1, $2, $3, $4); $w =~ s/^reason not reported by OS X; //;
		$n{all}++; $n{$s < 60 ? "a" : $s < 300 ? "b" : "c"}++; $n{early}++ if $c =~ /^(\d+) s after/ && $1 <= 45; $n{play}++ if $w =~ /playing for|while playing/; $n{other}++ if $w =~ /[1-9]\d* other device/; $n{weak}++ if $w =~ /signal weak/; push @len, $s; $why{$_}++ for map { my $x = $_; $x =~ s/^last heard \d+ s ago$//; $x =~ s/^playing for \d+ s$/playing/; $x =~ s/^([1-9]\d*) other device.*had the sound.*/another device on them had the sound/; $x =~ s/^[1-9]\d* other device.*/another device on them, without the sound/; $x =~ s/^0 other device.*/no other device on them/; $x eq "" ? () : $x } split /, /, $w; push @d, $o = [$t, "connected for $s s ($c); $w", ""]; next }
	if ($o && $o->[2] eq "" && $m =~ /^(control channel open to|connected again|back \d+ s after)/) { my $x = sec($t) - sec($o->[0]); $o->[2] = $x >= 0 && $x < 86400 ? "; back after $x s" : "" }
	$m =~ s/^(control channel open to) .*/$1 the AirPods/;
	$n{here}++ if $m =~ /^connecting to the AirPods because sound started here/; $n{took}++ if $m =~ / took them/;
	$m =~ s/(sound output moved (?:from|to)|to) (?!the AirPods|the built-in output|another output|their |go back)(.{1,60}?) (to the AirPods|first|\()/$1 another output $3/ if $m =~ /sound output moved/;
	push @k, "$t $m" if $m =~ /^(their own volume |their volume channel |they do not let this laptop set|no answer about their own volume|OS X.s own remote control program has|volume (?:\d+ %|put back)|settings here: |SBC bit pool |busy 2\.4 GHz|the last \d+ connections ended|sound output |back, (?:and they were the sound output|but )|put in, |asked for here, |set up as headphones|no stereo sound device for them|no sound device for them|registering their |the stereo sound driver was refused|sound only for |(?:the )?(?:another device|iPhone|iPad|Mac|Apple Watch|Apple TV|Apple Vision Pro)(?: for a call)? took them|disconnected \(|disconnecting|control channel |signal (?:good|fair|weak) |sound source is now |playback to them |hand-off this session|connecting to the AirPods |connected again |back \d+ s |15 s of sound|Apple.s stereo driver|their stereo sound device|stereo sound |3 tries in a row|the AirPods .{3,40} after \d+ min|Bluetooth (?:is back|went off|not ready)|they went while|a write to the control|the system |macOS |OS X )/ }
print "drops: ", $n{all} || 0, "\n"; printf("  under a minute %d, 1 to 5 minutes %d, longer %d; within 45 s of the control channel opening %d; while playing %d; with another device connected to them %d; weak signal %d\n", map { $_ || 0 } @n{qw(a b c early play other weak)}) if $n{all};
if (@len) { my @s = sort { $a <=> $b } @len; print "  middle length: $s[int(@s / 2)] s\n  what the app saw, how often: ", join("; ", map { "$_: $why{$_}" } sort { $why{$b} <=> $why{$a} || $a cmp $b } keys %why), "\n" }
print "asked back because sound started here: ", $n{here} || 0, "; taken by another device: ", $n{took} || 0, "\n";
@d = @d[-40 .. -1] if @d > 40; print "  $_->[0] $_->[1]$_->[2]\n" for @d; my $x = @k; @k = @k[-120 .. -1] if @k > 120; print "volume, sound quality and connection lines: $x", $x > 120 ? ", the newest 120" : "", "\n"; print "  $_\n" for @k;'
cc_pods() { if [ -x /usr/bin/perl ]; then LC_ALL=C /usr/bin/perl -e "$CC_PODSP" < "$1"; else echo "(no /usr/bin/perl here)"; fi; }

# cc_eco [file] (cp45a; on request): one row per Apple
# feature: does this system have it, is it on, what the log shows of it, then its lines. Log lines go through a closed list of words, so no
# device, person, account, number or file can be in them; kept besides words: error codes. No keys or account names are read, only yes / no
CC_ECOF='AirDrop|11|sharingd
AirPlay and Screen Mirroring|12|AirPlayXPCHelper AirPlayUIAgent
AirPods and Bluetooth sound|9|bluetoothd blued bluetoothaudiod audioaccessoryd
Messages|12|imagent
FaceTime and phone calls|10|callservicesd avconferenced IMAVAgent
Handoff|14|useractivityd
Universal Clipboard|16|useractivityd
Instant Hotspot|14|sharingd
Auto Unlock with Apple Watch|16|sharingd
iCloud Drive|14|bird cloudd
Find My|15|searchpartyd findmydeviced
Home|18|homed
Continuity Camera|18|ContinuityCaptureAgent
Sidecar|19|SidecarRelay
Universal Control|21|UniversalControl
AirPlay to this computer|21|AirPlayXPCHelper
iPhone Mirroring|24|
Apple account and push|11|apsd identityservicesd akd'
CC_ECOP='
my %w = map { $_ => 1 } qw(airdrop airplay airpods sidecar handoff continuity universal control clipboard pasteboard hotspot tethering camera unlock auto watch mirroring mirror
 message messages delivered delivery facetime call calls incoming outgoing ring ringing answer answered hangup ended relay registration register registered unregistered activation activate
 activated deactivate deactivated active inactive account signed push token courier keepalive home accessory accessories findmy beacon drive upload download uploading downloading sync synced syncing
 failed failure fail error errors not timed out timeout send sending sent receive receiving received connect connecting connected connection connections disconnect disconnected disconnecting
 invalidate invalidated interrupted cancel cancelled canceled start started starting stop stopped ready waiting finished completed complete discover discovered discovery browse resolve resolved
 advertise advertising scan scanning peer bonjour quic tls handshake pair pairing paired unpaired verify verified auth authenticated authentication denied allowed refused rejected accept accepted
 declined trusted untrusted encrypted ble bluetooth wifi usb on off no yes found lost unavailable available supported unsupported enabled disabled enable disable missing added removed interface
 service session sessions listener server client request requested response reply link route routing unreachable reset network rssi low high quality latency encoder decoder video audio stream
 display virtual keyboard mouse pointer reconnect reconnecting retry attempt nearby proximity range strength locked unlocked sleep wake channel transport wired wireless companion rapport sender
 receiver sink source capture payload hevc h264 h265 codec fps drop dropped stall stalled lag jitter loss packet packets rate state changed transition heartbeat alive teardown terminated closed
 open opened abort aborted busy pending suspended resumed idle invalid expired unknown unable identity awdl awdl0 llw0 p2p setup select selected endpoint password ntp timing microphone speaker
 volume absolute mute muted a2dp hfp hsp sco avrcp avdtp aacp aac sbc l2cap rfcomm headset headphones bitpool underrun overflow glitch dropout buffer retransmit supervision role switch master
 slave encryption key ear case bud left right automatic switching owner ownership profile playback play playing paused pause resume default output input reason status everyone contacts only
 ask is with by from to for after before because);
my @f = split(/\n/, shift); my (%i, %min, @n); for (@f) { my ($a, $b) = split /\|/; $i{$a} = @n; push @n, $a; $min{$a} = $b }
my (%c, %e, %a, %z, %l, $k); $k = 0;
sub feat { my ($p, $g, $m) = @_;
	return "AirPods and Bluetooth sound" if $p =~ /^(bluetoothd|blued|bluetoothaudiod|audioaccessoryd|coreaudiod|BluetoothAudioAgent|kernel|AspireSMC|LegacySMC|XPSSMC.*)$/;
	return "iPhone Mirroring" if "$p $g" =~ /iPhone Mirroring|ScreenContinuity/;
	return "AirPlay to this computer" if "$p $g $m" =~ /airplay ?receiver|receiver ?server/i && $p =~ /AirPlay|ControlCenter/;
	return "AirPlay and Screen Mirroring" if "$p $g" =~ /AirPlay|coremedia/i;
	return "Universal Control" if "$p $g" =~ /universal ?control/i;
	return "Sidecar" if "$p $g $m" =~ /sidecar/i;
	return "Continuity Camera" if "$p $g $m" =~ /continuity ?(capture|camera)/i;
	return "Auto Unlock with Apple Watch" if "$g $m" =~ /auto ?unlock/i;
	return "Instant Hotspot" if "$g $m" =~ /hotspot|tethering/i;
	return "AirDrop" if "$p $g $m" =~ /airdrop|wifip2pd/i;
	return "Universal Clipboard" if "$g $m" =~ /pasteboard|clipboard/i;
	return "Handoff" if "$p $g $m" =~ /useractivity|handoff/i;
	return "FaceTime and phone calls" if $p =~ /^(callservicesd|avconferenced|IMAVAgent|FaceTime|Phone)$/;
	return "Messages" if $p =~ /^(imagent|Messages|iChat|iChatAgent)$/;
	return "iCloud Drive" if $p =~ /^(bird|cloudd|ubd)$/; return "Home" if $p eq "homed"; return "Find My" if $p =~ /^(searchpartyd|findmydeviced)$/;
	return "Apple account and push" if $p =~ /^(apsd|identityservicesd|akd|accountsd)$/;
	return "" }
while (<STDIN>) { my ($t, $p, $m, $g) = ("", "", "", "");
	if (/^\d{4}-(\d\d-\d\d \d\d:\d\d:\d\d)\S*\s+\S+\s+([^\[\]]{1,60})\[\d+\]: ?(.*)/) { ($t, $p, $m) = ($1, $2, $3); $m =~ s/^\([^()]*\) *//; $g = $1 if $m =~ s/^\[([\w.]+:[\w. -]*)\] *// }
	elsif (/^([A-Z][a-z][a-z] [ \d]\d \d\d:\d\d:\d\d) \S+ ([^\[\]]{1,60})\[\d+\]: ?(.*)/) { ($t, $p, $m) = ($1, $2, $3); $p =~ s/^.*\.(?=\w+$)//; next if $p =~ /^(kernel|coreaudiod)$/ && $m !~ /bluetooth|a2dp|sco\b/i }
	else { next }
	$p =~ s/ +$//; my $q = feat($p, $g, $m); next if $q eq "" || !exists $i{$q};
	$c{$q}++; $a{$q} = $t unless $a{$q}; $z{$q} = $t; my $bad = $m =~ /error|fail|timed? ?out|denied|refused|reject|invalidat|lost|drop|disconnect|unreachable|underrun|(?<![\w-])-\d{4,5}\b/i ? 1 : 0; $e{$q} += $bad;
	$p = "another program" unless $p =~ /^(?:(?:AirPlay|Sidecar|ContinuityCapture|ScreenContinuity)\w*|UniversalControl|useractivityd|callservicesd|avconferenced|FaceTime|Phone|IMAVAgent|iPhone Mirroring|audioaccessoryd|blued|bluetoothd|bluetoothaudiod|BluetoothAudioAgent|coreaudiod|AirDropUIAgent|sharingd|imagent|Messages|iChat|iChatAgent|airportd|WiFiAgent|rapportd|loginwindow|apsd|identityservicesd|akd|accountsd|bird|cloudd|ubd|homed|searchpartyd|findmydeviced|kernel|Finder|AspireSMC|LegacySMC|XPSSMC)$/;
	my @o; while ($m =~ /((?<![A-Za-z])(?-i:Code=)(?:-\d{1,6}|\d{1,5})\b(?![ ,._-]\d)|(?<![A-Za-z])(?:error|state|status|reason)[ :=]+(?:-\d{1,6}|\d{1,5}|0x[0-9a-f]{1,8})\b(?![ ,._-]\d)|(?<![\w-])-\d{3,5}\b(?!-)|[A-Za-z0-9]+)/gi) { my $x = $1; push @o, $x if $x =~ /[ :=-]/ || $w{lc $x} }
	next unless @o > 1; my $l = "$p: " . join(" ", @o[0 .. ($#o > 23 ? 23 : $#o)]); 
	my $r = $l{$q}{$l}; $r = $l{$q}{$l} = [$t, $t, 0, $k++, $bad] unless $r; $r->[1] = $t; $r->[2]++ }
my $d = shift; print "== what the log shows\n"; for my $q (@n) { next if $min{$q} > $d; print "  $q: ", $c{$q} ? "$c{$q} lines, $a{$q} to $z{$q}, " . ($e{$q} || 0) . " about an error or a lost connection" : "nothing", "\n" }
for my $q (@n) { next unless $l{$q}; my @s = sort { $l{$q}{$a}[3] <=> $l{$q}{$b}[3] } keys %{$l{$q}}; print "\n== $q\n";
	for my $b (1, 0) { my @g = grep { $l{$q}{$_}[4] == $b } @s; my $x = @g; next unless $x; my $m = $b ? 60 : 30; @g = @g[map { int($_ * $x / $m) } 0 .. $m - 1] if $x > $m;
		print "  ", $b ? "errors and lost connections" : "the rest", $x > $m ? ", $m of $x, spread over the time" : "", ":\n"; for (@g) { my @r = @{$l{$q}{$_}}; print "  $r[0]", $r[2] > 1 ? " to $r[1], $r[2] times" : "", ": $_\n" } } }'
cc_eco() {
	CC_EU=$(stat -f %Su /dev/console 2>/dev/null); CC_ED=$(uname -r | LC_ALL=C cut -d. -f1); case "$CC_ED" in ''|*[!0-9]*) CC_ED=0 ;; esac
	ccu() { if [ "$(id -u)" = 0 ]; then case "$CC_EU" in ''|root) return 1 ;; esac; sudo -H -u "$CC_EU" "$@" 2>/dev/null < /dev/null; else "$@" 2>/dev/null < /dev/null; fi; }
	cch() { case "$1" in '') echo "on (not set)" ;; *) ccy "$1" ;; esac; }
	ccy() { case "$1" in 1|true|YES) echo on ;; 0|false|NO) echo off ;; '') echo "not set" ;; Everyone|"Contacts Only"|Off) echo "$1" ;; *) echo other ;; esac; }
	{
		echo "== Apple's features on this laptop: which ones this system has, and whether their part of the system runs now"
		CC_EP=$(ps -axc -o command 2>/dev/null)
		printf '%s\n' "$CC_ECOF" | while IFS='|' read -r CC_EN CC_EM CC_EX; do
			if [ "$CC_ED" -lt "$CC_EM" ]; then echo "  $CC_EN: this system is too old for it"; continue; fi
			CC_ER=""; for CC_X in $CC_EX; do printf '%s\n' "$CC_EP" | LC_ALL=C grep -q "^$CC_X *\$" && CC_ER="$CC_ER $CC_X"; done
			echo "  $CC_EN: has it$([ -z "$CC_EX" ] || { [ -n "$CC_ER" ] && echo ", running:$CC_ER" || echo ", not running now"; })"; done
		echo; echo "== switches"
		echo "  an Apple account is signed in: $(ccu defaults read MobileMeAccounts Accounts | LC_ALL=C grep -q AccountID && echo yes || echo no)"
		echo "  AirDrop, who can send here: $(ccy "$(ccu defaults read com.apple.sharingd DiscoverableMode)")"
		CC_X=com.apple.coreservices.useractivityd
		echo "  Handoff, sending: $(cch "$(ccu defaults -currentHost read $CC_X ActivityAdvertisingAllowed)"), receiving: $(cch "$(ccu defaults -currentHost read $CC_X ActivityReceivingAllowed)"), clipboard: $(cch "$(ccu defaults -currentHost read $CC_X ClipboardSharingEnabled)")"
		echo "  AirPlay to this computer: $(ccy "$(ccu defaults -currentHost read com.apple.controlcenter AirplayRecieverEnabled)")"      # Apple's own spelling
		echo "  Universal Control switched off by hand: $(ccy "$(ccu defaults -currentHost read com.apple.universalcontrol Disable)")"
		echo; echo "== what the radios can do, as macOS sees them"
		cc_limit 60 system_profiler SPBluetoothDataType 2>/dev/null | LC_ALL=C sed -n -E 's/^ *((Bluetooth Low Energy|Handoff|Instant Hot ?Spot|Hotspot|AirDrop|Auto Unlock) ?(Supported)?: (Yes|No|Supported|Not Supported)|LMP Version: [0-9.]+ ?\(?0x[0-9A-Fa-f]+\)?|Transport: [A-Za-z]+) *$/  Bluetooth: \1/p' | sort -u
		cc_limit 60 system_profiler SPAirPortDataType 2>/dev/null | LC_ALL=C sed -n -E '/Other Local|Current Network/q; s/^ *((AirDrop|Auto Unlock|AirPlay|Wake On Wireless|Supported PHY Modes): [A-Za-z0-9.\/ ]{1,40}) *$/  Wi-Fi: \1/p' | sort -u
		for CC_X in awdl0 llw0 p2p0; do echo "  $CC_X: $(ifconfig $CC_X 2>/dev/null | LC_ALL=C sed -n -E 's/^.*(flags=[^ ]*).*/\1/p; s/^[[:space:]]*(status: [a-z]+).*/\1/p' | tr '\n' ' ' | LC_ALL=C grep . || echo "not there")"; done
		for CC_X in ROM MLB; do echo "  $CC_X for Messages and FaceTime in NVRAM: $(nvram 4D1EDE05-38C7-4A6A-9CC6-4BCCA8B38C14:$CC_X > /dev/null 2>&1 && echo there || echo missing)"; done
		echo "  the first network port counts as built in (Messages needs it): $(cc_limit 60 ioreg -l -w0 2>/dev/null | LC_ALL=C awk '/<class /{b = n = 0} /"IOBuiltin" = Yes/{b = 1} /"BSD Name" = "en0"/{n = s = 1} b && n {y = 1} END {print s ? (y ? "yes" : "no") : "no en0"}')"
		echo
		if [ ! -x /usr/bin/perl ]; then echo "(no /usr/bin/perl here: the log lines can hold names, so none are copied)"
		elif [ -x /usr/bin/log ]; then
			echo "(the last 3 hours of the log)"
			CC_X='(process MATCHES "AirPlay.*|UniversalControl|Sidecar.*|useractivityd|ContinuityCapture.*|callservicesd|avconferenced|FaceTime|Phone|IMAVAgent|iPhone Mirroring|ScreenContinuity.*|audioaccessoryd|bluetoothaudiod|AirDropUIAgent|sharingd|imagent|Messages") OR (process == "bluetoothd" AND (eventMessage CONTAINS[c] "a2dp" OR eventMessage CONTAINS[c] "airpods" OR eventMessage CONTAINS[c] "aacp" OR eventMessage CONTAINS[c] "hfp" OR eventMessage CONTAINS[c] "avrcp" OR eventMessage CONTAINS[c] "disconnect")) OR (process == "coreaudiod" AND eventMessage CONTAINS[c] "bluetooth") OR ((process == "airportd" OR process == "WiFiAgent" OR process == "rapportd") AND eventMessage CONTAINS[c] "hotspot") OR (process == "loginwindow" AND eventMessage CONTAINS[c] "auto unlock") OR (process MATCHES "apsd|identityservicesd|akd|bird|cloudd|homed|searchpartyd|findmydeviced" AND (messageType == error OR messageType == fault))'
			cc_limit 240 /usr/bin/log show --last 3h --style syslog --predicate "$CC_X" 2>/dev/null | LC_ALL=C /usr/bin/perl -e "$CC_ECOP" "$CC_ECOF" "$CC_ED"
		else
			echo "(system.log, today's part)"
			tail -n 60000 /var/log/system.log 2>/dev/null | LC_ALL=C /usr/bin/perl -e "$CC_ECOP" "$CC_ECOF" "$CC_ED"
		fi
	} > "${1:-ecosystem.txt}" 2>&1
	return 0
}

# cc_devpicks [file] (devopts-5, device options thread): the card picks (NVRAM 7C436110:acer5920g-devices, "slot=opt ...")
# and the cards install-efi.command finds in this machine (its Y lines: "Y <slot> <option>", incl. "Y gpu <slug>"), so
# a bundle shows a picked-vs-fitted mismatch. E6230: install-e6230-efi.command `list devices` (same O/X lines). Read-only list call. As root, a copy not owned by root runs as the
# console user (never root-runs a user-writable script).
cc_devpicks() {
	{
		echo "== card picks (NVRAM acer5920g-devices)"
		nvram 7C436110-AB2A-4BBB-A880-FE41995C9F82:acer5920g-devices 2>/dev/null || nvram acer5920g-devices 2>/dev/null || echo "(none set)"
		CC_IE=""; CC_SD=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
		for CC_X in "/Library/Application Support/Acer5920G/EFI-Installer/install-efi.command" "$CC_SD/install-efi.command" \
			"$CC_SD/../install-efi.command" "$CC_SD/../../install-efi.command" \
			"/Applications/Install E6230 EFI.app/Contents/Resources/payload/install-e6230-efi.command" \
			"$(eval echo "~$(stat -f %Su /dev/console 2>/dev/null)" 2>/dev/null)/Library/PreferencePanes/LegacySMC.prefPane/Contents/Resources/install-e6230-efi.command" \
			"/Library/PreferencePanes/LegacySMC.prefPane/Contents/Resources/install-e6230-efi.command" \
			"$CC_SD/install-e6230-efi.command" "$CC_SD/../install-e6230-efi.command" "$CC_SD/../../install-e6230-efi.command"; do
			[ -f "$CC_X" ] && { CC_IE=$CC_X; break; }; done   # E6230 places: e6230 thread 16 Dec (a copy older than 16 Dec has no list devices)
		echo; echo "== cards found in this machine (the EFI installer's device list: install-efi Y lines, E6230 X lines)"
		if [ -z "$CC_IE" ]; then echo "(no install-efi.command here: the package copy is not installed)"
		else
			echo "from: $CC_IE"; CC_CU=$(stat -f %Su /dev/console 2>/dev/null); CC_RU=""
			if [ "$(id -u)" = 0 ] && [ "$(stat -f %Su "$CC_IE" 2>/dev/null)" != root ]; then
				[ -n "$CC_CU" ] && [ "$CC_CU" != root ] && CC_RU=$CC_CU || { echo "(skipped: not owned by root and no console user)"; CC_IE=""; }
			fi
			if [ -n "$CC_IE" ]; then
				CC_IN=${CC_IE##*/}; CC_IA=""; CC_FL=Y; [ "$CC_IN" = install-e6230-efi.command ] && { CC_IA="list devices"; CC_FL=X; }   # found-card lines: install-efi Y, E6230 X
				# cp10e: the cd in a subshell. cp9 - cp10c ran it in the collector's own shell, so every later step wrote
				# into the EFI installer's folder (17 Dec 10.9.5: radio/ missing, "permission denied" as a user, and as
				# root the privacy pass over the whole installer folder that never ended)
				( cd "$(dirname "$CC_IE")" 2>/dev/null || exit 0
					if [ -n "$CC_RU" ]; then cc_limit 90 sudo -u "$CC_RU" /usr/bin/env EFI5920G_LIST=laptops /bin/bash "./$CC_IN" $CC_IA
					else cc_limit 90 /usr/bin/env EFI5920G_LIST=laptops /bin/bash "./$CC_IN" $CC_IA; fi
				) | grep -E "^$CC_FL	|^\(stopped" || echo "(no $CC_FL lines: nothing on this machine's card lists was found)"
			fi
		fi
	} > "${1:-devices.txt}" 2>&1
	return 0
}

# cc_crashlist: crashes/all-reports.txt (cp10v, asked by the XPS log thread): one summary per crash report of EVERY
# process in the last 7 days, newest first, so a fault of ours can be told from one of the whole machine. System, own and
# console user's DiagnosticReports (+ Retired) and, on 10.4 / 10.5, CrashReporter. cp10x (review cp10v): no folder from the
# home down may be a link or on another volume; as root a home is read with that user's rights; files are opened without
# following links or waiting on a FIFO and checked again once open (plain, one name, same file). Only the named fields are
# written: no paths outside /System, /usr, /Library, no UUIDs; the folders are "system" / "home of userN". .ips bodies are JSON (12+): JSON::PP, part of the system Perl there; .crash is plain text.
CC_CRPL='
use strict; $| = 1; my $t0 = time; my $js = eval { require JSON::PP; 1 };
sub cl { my ($s, $n) = @_; $s = "" unless defined $s; $s = "" if ref $s; utf8::encode($s) if utf8::is_utf8($s);
	$s =~ s/[\x00-\x1f\x7f]+/ /g; $s =~ s/^ +| +$//g; $s =~ s#/Users/[^/ ]+#/Users/(user)#g; return length($s) > $n ? substr($s, 0, $n) . "..." : $s; }
# fr: free text (termination, subtype): cut before the dyld path lists, no UUIDs, a path outside /System /usr /Library ends it
sub fr { my ($s, $n) = @_; $s = cl($s, 4000); $s =~ s/\s*\b(?:Referenced from|Reason)\s*:.*$//s; $s =~ s/[0-9A-Fa-f]{8}-(?:[0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}/(uuid)/g;
	$s =~ s{(^|[^\w@.\-/])(~?/+(?:(?!(?:System|usr|Library)/)|\S*\.\.).*)$}{$1(path)}s; $s =~ s{/(?:Users|Volumes|home)/.*$}{/(path)}s; return cl($s, $n); }
sub sy { my $s = cl($_[0], 200); $s =~ tr/:=/\001\002/; return $s; }      # symbols: Query::run is no search (cc_crashlist turns them back)
my $nf = eval { require Fcntl; Fcntl::O_NOFOLLOW() } || 0x100; my $nb = eval { Fcntl::O_NONBLOCK() } || 4;
sub rd { my ($p, $dev, $ino) = @_; my $fh; sysopen($fh, $p, $nf | $nb) or return; my @s = stat($fh);
	return unless @s && -f _ && $s[3] == 1 && $s[0] == $dev && $s[1] == $ino && $s[7] <= 16777216; binmode $fh;
	my ($t, $n) = ("", 0); while (length $t <= 16777216 && ($n = sysread($fh, $t, 1048576, length $t))) { } close $fh; return $t; }
my ($u0, $g0) = ($>, $));
sub as { my $u = shift; if ($u0 != 0) { return 1; } $> = 0; $) = $g0; return 1 if $u == 0; my $g = (getpwuid($u))[3]; return 0 unless defined $g;
	$) = "$g $g"; $> = $u; return $> == $u; }
my %h; my $chome = eval { (getpwuid((stat("/dev/console"))[4]))[7] }; my $shome = $ENV{SUDO_USER} ? eval { (getpwnam($ENV{SUDO_USER}))[7] } : "";
my (@f, %n, $hn, $c300); my %un = map { my @x = split /\t/, $_, 2; $x[1] => $x[0] } grep { /\t/ } split /\n/, ($ENV{CC_UT} || ""); my $now = time;
print "# crash reports of every process, last 7 days, newest first (summaries only). A corpse in the kernel log without a line\n# here left no report, or one skipped below: a wrong clock (flat battery) dates reports wrong. Folders:\n";
for my $r ("", grep { defined && length && $_ ne "/" && !$h{$_}++ } ($ENV{HOME}, $shome, $chome)) {
	my ($ho) = $r =~ m{([^/]+)/*$}; my $lb = !length $r ? "system" : $un{$ho} ? "home of user$un{$ho}" : "home " . ++$hn; my $b = length $r ? $r : "/Library"; my @hs = lstat($b); next unless @hs; if (!-d _) { print "#   $lb: not read (its folder is a link)\n"; next; }
	my $uid = length $r ? $hs[4] : 0; unless (as($uid)) { print "#   $lb: not read (no rights of its user)\n"; next; }
	for my $q (["DiagnosticReports"], ["DiagnosticReports", "Retired"], ["CrashReporter"]) { my ($d, $ok) = ($b, 1);
		for my $x ((length $r ? "Library" : ()), "Logs", @$q) { $d .= "/$x"; my @s = lstat($d); if (!@s) { $ok = 0; last; }
			if (!-d _ || $s[0] != $hs[0]) { $ok = -1; last; } }
		my $l = "$lb " . join("/", @$q); if ($ok < 0) { print "#   $l: not read (a link or another volume)\n"; next; } next unless $ok;
		my $dh; unless (opendir($dh, $d)) { print "#   $l: not readable by this user\n"; next; }
		my ($c, $old, $fut, $odd) = (0, 0, 0, 0);
		for my $e (readdir $dh) { next unless $e =~ /\.(ips|crash|crash\.log)$/; my $p = "$d/$e"; my @s = lstat($p); next unless @s;
			if (!-f _ || $s[3] != 1 || $s[0] != $hs[0]) { $odd++; next; } if ($now - $s[9] >= 7 * 86400) { $old++; next; }
			my $fd = $s[9] - $now > 86400; $fut++ if $fd; push @f, [$s[9], $p, $e, $s[7], $uid, $s[0], $s[1], $fd]; $c++; }
		closedir $dh; print "#   $l: $c listed", ($fut ? " ($fut dated in the future)" : ""), ($old ? ", $old older skipped" : ""), ($odd ? ", $odd links or odd files skipped" : ""), "\n"; } }
@f = sort { $b->[0] <=> $a->[0] } @f; print "# ", scalar(@f), " reports", (@f > 300 ? ", the newest 300 below" : ""), "\n\n";
$#f = 299 if @f > 300;
for my $r (@f) { my ($mt, $p, $e, $sz, $uid, $dev, $ino, $fd) = @$r; my ($proc, $when, $type, $sub, $term, $th, $kind, @fr, @ex) = ("", "", "", "", "", "", "");
	my @l = localtime($mt); my $mw = sprintf("%04d-%02d-%02d %02d:%02d:%02d", $l[5] + 1900, $l[4] + 1, @l[3, 2, 1, 0]);
	my $t = as($uid) ? rd($p, $dev, $ino) : undef; $kind = "not read" . ($sz > 16777216 ? ": over 16 MB" : "") unless defined $t; $t = "" unless defined $t;
	if ($e =~ /\.ips$/ && $t =~ /^\s*\{/) { my ($a, $b) = split(/\n/, $t, 2); my $bt = $a =~ /"bug_type"\s*:\s*"?(\d+)/ ? $1 : "?";
		$proc = $1 if $a =~ /"app_name"\s*:\s*"([^"]*)"/ || $a =~ /"name"\s*:\s*"([^"]*)"/; $when = $1 if $a =~ /"timestamp"\s*:\s*"([^"]*)"/;
		$kind = "bug_type $bt" . ($bt eq "309" ? "" : $bt eq "298" ? " (memory pressure, not a crash)" : " (not a plain crash)");
		my $j; if ($b && $b =~ /^\s*\{/ && ($bt eq "309" || $bt eq "109")) {
			if (!$js) { $kind .= ", no JSON::PP: first line only"; } elsif (time - $t0 > 100) { $kind .= ", out of time: first line only"; }
			else { $j = eval { JSON::PP->new->utf8->decode($b) }; $kind .= ", body not readable" unless ref $j eq "HASH"; } }
		else { $t = $b || ""; }
		if (ref $j eq "HASH") { $t = ""; $proc = $j->{procName} || $proc; $when = $j->{captureTime} || $when;
			my $x = ref $j->{exception} eq "HASH" ? $j->{exception} : {}; my $m = ref $j->{termination} eq "HASH" ? $j->{termination} : {};
			$type = join(" ", grep { length } cl($x->{type}, 60), $x->{signal} ? "(" . cl($x->{signal}, 40) . ")" : ""); $sub = $x->{subtype} || $x->{codes} || "";
			$term = join(" ", grep { length } cl($m->{namespace}, 40), cl($m->{code}, 40), fr($m->{indicator}, 100), $m->{byProc} ? "by " . cl($m->{byProc}, 60) : "",
				ref $m->{reasons} eq "ARRAY" ? map { fr($_, 200) } grep { defined && !ref } @{$m->{reasons}} : ());
			my $im = ref $j->{usedImages} eq "ARRAY" ? $j->{usedImages} : [];
			my $fl = sub { my ($q, $c) = @_; my @o; for my $y (ref $q eq "ARRAY" ? @$q : ()) { last if @o >= $c; next unless ref $y eq "HASH";
				my $i = $y->{imageIndex}; my $g = defined $i && $i =~ /^\d+$/ && ref $im->[$i] eq "HASH" ? $im->[$i]{name} : ""; 
				push @o, (cl($g, 80) || "???") . "  " . (defined $y->{symbol} ? sy($y->{symbol}) . " + " . ($y->{symbolLocation} || 0) : "+ " . ($y->{imageOffset} || 0)); } return @o; };
			$th = $j->{faultingThread}; my $ts = $j->{threads}; my $q = defined $th && $th =~ /^\d+$/ && ref $ts eq "ARRAY" && ref $ts->[$th] eq "HASH" ? $ts->[$th]{frames} : undef;
			@fr = $fl->($q, 3); @fr = $fl->($q, 7) if grep { /abort|pthread_kill/ } @fr; @ex = $fl->($j->{lastExceptionBacktrace}, 15); } }
	if (length $t && !($kind =~ /bug_type/ && $t =~ /^\s*\{/)) {
		$t =~ s/\r\n?/\n/g; $t = (grep { /Thread \d+ Crashed/ } split(/^\*{8,}$/m, $t))[-1] || $t;      # 10.4 / 10.5: one file per program, last report
		my $g = sub { my $k = shift; return $t =~ /^$k:[ \t]*(.+)$/m ? $1 : ""; };
		($proc = $g->("Process") || $g->("Command") || $proc) =~ s/\s*\[\d+\]\s*$//; $when = $g->("Date/Time") || $when;
		$type = $g->("Exception Type") || $g->("Exception"); $sub = $g->("Exception Subtype") || $g->("Exception Codes") || $g->("Codes");
		$term = join("; ", grep { length } fr($g->("Termination Reason"), 200), fr($g->("Termination Signal"), 100));
		my $fl = sub { my ($s, $c) = @_; my @o; for (split(/\n/, $s)) { last if @o >= $c; next unless /^\d+\s+(.+?)\s+(0x[0-9a-fA-F]+)\s*(.*)$/; push @o, cl($1, 80) . "  " . sy($3); } return @o; };
		if ($t =~ /^Thread (\d+) Crashed:.*\n((?:\d+\s.*\n?)+)/m) { $th = $1; my $s = $2; @fr = $fl->($s, 3); @fr = $fl->($s, 7) if grep { /abort|pthread_kill/ } @fr; }
		@ex = $fl->($1, 15) if $t =~ /^(?:Application Specific Backtrace \d+|Last Exception Backtrace):.*\n((?:\d+\s.*\n?)+)/m; }
	unless (length $proc) { ($proc = $e) =~ s/[-_]\d{4}-\d\d-\d\d-\d{6}.*$//; $proc =~ s/\.(ips|crash|crash\.log)$//; }
	$proc = cl($proc, 80); $n{$proc}++; $e =~ s/(_\d{4}-\d\d-\d\d-\d{6})(-\d+)?_.*(\.crash\.log|\.crash|\.ips)$/$1 . ($2 || "") . $3/e;      # the text names end in the host name
	print "== ", cl($e, 160), "\n   process:     $proc", ($kind ? "  [$kind]" : ""), "\n   time:        ", cl($when, 60) || $mw, ($fd ? "  (file dated in the future: $mw)" : ""), "\n";
	print "   exception:   ", fr($type, 120), "\n" if $type; print "   subtype:     ", fr($sub, 200), "\n" if $sub; print "   termination: ", cl($term, 500), "\n" if $term;
	print "   thread ", cl($th, 8), " crashed:\n", map { "      $_\n" } @fr if @fr; print "   exception thrown at:\n", map { "      $_\n" } @ex if @ex; print "\n"; }
print "# reports per process\n", map { sprintf("%5d  %s\n", $n{$_}, $_) } sort { $n{$b} <=> $n{$a} || $a cmp $b } keys %n;
'
cc_crashlist() {
	mkdir -p crashes
	cc_users; if [ -x /usr/bin/perl ]; then /usr/bin/perl -e "$CC_CRPL" 2>/dev/null | cc_vtscrub | LC_ALL=C tr '\001\002' ':=' > crashes/all-reports.txt
	else   # no Perl (a later macOS may drop it): the names at least
		{ echo "# no /usr/bin/perl here: names of the crash reports of the last 7 days only"
		  for CC_CD in /Library "$HOME/Library"; do
			[ -L "$CC_CD" ] || [ -L "$CC_CD/Logs" ] || [ -L "$CC_CD/Logs/DiagnosticReports" ] || [ ! -d "$CC_CD/Logs/DiagnosticReports" ] && continue
			find "$CC_CD/Logs/DiagnosticReports" -xdev -type f \( -name "*.ips" -o -name "*.crash" \) -mtime -7 2>/dev/null
		  done | LC_ALL=C sed -E 's#.*/##; s#(_[0-9]{4}-[0-9]{2}-[0-9]{2}-[0-9]{6}(-[0-9]+)?)_.*(\.crash\.log|\.crash|\.ips)$#\1\3#'
		} | cc_vtscrub > crashes/all-reports.txt
	fi
	return 0
}

# cc_extra_apps_log [dir]: the Extra Apps & Tools log (install-extra-apps.command writes /Library/Logs/Acer5920G/
# install-extra-apps.log on every machine it runs on, XPS and E6230 too). Acer collect-boot-logs already copies that
# whole folder into installers/; this is for the collectors that don't. Skipped when the copy is already there.
cc_extra_apps_log() {
	CC_XD="${1:-installers}"; CC_XL=/Library/Logs/Acer5920G/install-extra-apps.log
	if [ -f "$CC_XL" ] && [ ! -f "$CC_XD/install-extra-apps.log" ]; then
		mkdir -p "$CC_XD"; cat "$CC_XL" > "$CC_XD/install-extra-apps.log" 2>/dev/null || sudo -n cat "$CC_XL" > "$CC_XD/install-extra-apps.log" 2>/dev/null
	fi
	# cp14 (extras-apps-19d): root writes here instead when that folder or file is a link or is not root's; both can exist
	CC_XL=/private/var/log/install-extra-apps.log
	[ -f "$CC_XL" ] && [ ! -L "$CC_XL" ] && { mkdir -p "$CC_XD"; cat "$CC_XL" > "$CC_XD/install-extra-apps-varlog.log" 2>/dev/null || echo "$CC_XL is there but could not be read" > "$CC_XD/install-extra-apps-varlog.log"; }
	cc_rootmode "$CC_XD"; cc_vacuumtube "$CC_XD"      # cp10m: root mode first (quick), then the slower VacuumTube data
	return 0
}
# cc_rootmode <dir>: the mode of / (rootfix1 thread, 17 Dec: Collect Logs on 10.9.5 refused to run after / lost its
# sticky bit, and no bundle showed it). <dir>/root-folder.txt holds ls -ldn / (plus ls -lde / when it shows + or @),
# and Collect Logs' /Library/Logs/Acer5920G/root-folder-repair.log is copied when present and not there yet.
cc_rootmode() {
	mkdir -p "$1"; CC_RM=$(/bin/ls -ldn / 2>&1)
	{ echo "$CC_RM"; case "$CC_RM" in ??????????[+@]*) /bin/ls -lde / 2>&1 ;; esac
	  echo "(expected on 10.4-10.14: drwxrwxr-t 0 80 = root:admin 1775; 10.15+ system volumes differ)"
	} > "$1/root-folder.txt" 2>&1
	CC_RL=/Library/Logs/Acer5920G/root-folder-repair.log
	[ -f "$CC_RL" ] && [ ! -f "$1/root-folder-repair.log" ] && cat "$CC_RL" > "$1/root-folder-repair.log" 2>/dev/null
	return 0
}
# cc_vsafe <home> <file>: 0 only for a plain file (no link) under <home>/ owned by the home's owner with one hard link,
# and no link in any folder from the home down (cp10m review F1/VT2). Only a filter: the read itself goes through cc_vread.
cc_vsafe() {
	case "$2" in "$1"/*) ;; *) return 1 ;; esac
	[ -f "$2" ] && [ ! -L "$2" ] && [ ! -L "$1" ] || return 1
	CC_VS=${2%/*}
	while [ "$CC_VS" != "$1" ]; do [ -L "$CC_VS" ] && return 1; case "$CC_VS" in "$1"/*) CC_VS=${CC_VS%/*} ;; *) return 1 ;; esac; done
	[ "$(stat -f %u "$2" 2>/dev/null)" = "$(stat -f %u "$1" 2>/dev/null)" ] && [ "$(stat -f %l "$2" 2>/dev/null)" = 1 ]
}
# cc_vread <home> <command...>: runs the read as the home's owner when the collector is root (cp10n review S1: a file
# swapped after cc_vsafe is then opened with that user's own rights, never root's), under a 10 s limit (a FIFO swapped in
# can only stall it that long). sudo -u "#uid" works from 10.4's sudo 1.6 on; no -n (1.7+ only: root is never asked for a
# password anyway); the command's own error text is dropped so it never becomes file content (cp10o review S1).
cc_vread() {
	CC_VR=$(stat -f %u "$1" 2>/dev/null); shift
	if [ "$(id -u)" = 0 ]; then case "$CC_VR" in ''|0|*[!0-9]*) return 1 ;; esac
		cc_limit 10 /bin/sh -c 'sudo -u "$0" /bin/sh -c "\"\$@\" 2>/dev/null" cc_vread "$@" 2>/dev/null' "#$CC_VR" "$@" </dev/null      # sudo's own errors dropped too
	else cc_limit 10 /bin/sh -c '"$@" 2>/dev/null' cc_vread "$@" </dev/null; fi
}
# cc_vtscrub: stdin to stdout, for everything VacuumTube-related that is copied (log, crash reports, system log lines,
# config): web addresses cut to the host (googlevideo edge hidden), query strings and scheme-relative paths cut, title /
# author / channel / query / search / ids / text values (escapes included) and e-mail addresses [hidden], crash-report
# ids hidden, the sound output name hidden (except Built-in), home folder and volume names out of paths
cc_vtscrub() {
	LC_ALL=C sed -E \
		-e 's/(VacuumTube( Legacy)?[ \/](v|version )?)([0-9][.][0-9]{1,2}[.][0-9]{1,3})[.]([0-9]{1,3})([^0-9.]|$)/\1\4 (\5)\6/g' \
		-e 's#[a-z0-9]+---sn-[a-z0-9-]+\.googlevideo\.com#edge.googlevideo.com#g' \
		-e 's,([A-Za-z][A-Za-z0-9+.-]*://[^/?# "<>]+)[^ "<>]*,\1/...,g' \
		-e 's#([ "=(])(//[^/ "<>]+)/[^ "<>]*#\1\2/...#g' \
		-e 's#(/[A-Za-z0-9_./-]*)\?[^ "<>]*#\1?...#g' \
		-e 's#(^|[^A-Za-z0-9._/-])(([a-z0-9-]+\.)*(youtube|googlevideo|ytimg|google|ggpht|googleapis)\.com)/[^ "<>]*#\1\2/...#g' \
		-e 's#([Tt]itle|[Aa]uthor|[Cc]hannel|[Qq]uery|[Ss]earch|[Vv]ideo_?[Ii]d|[Cc]hannel_?[Ii]d|[Pp]laylist_?[Ii]d|[Ee]mail|docid|cpn|simpleText|[Tt]ext|label)(\\?"?[ ]*[:=][ ]*)\\?"([^"\\]|\\.)*\\?"#\1\2"[hidden]"#g' \
		-e 's#(^|[^A-Za-z])([Ss]ponsor[Bb]lock_?[Uu][Uu][Ii][Dd]|[Uu]ser_?[Ii][Dd]|[Aa]ccess_?[Tt]oken|[Rr]efresh_?[Tt]oken|[Tt]oken)(\\?"?[ ]*[:=][ ]*)(\\?")([^"\\]|\\.)*\\?"#\1\2\3\4[hidden]\4#g' \
		-e 's#(^|[^A-Za-z])([Ss]ponsor[Bb]lock_?[Uu][Uu][Ii][Dd]|[Uu]ser_?[Ii][Dd]|[Aa]ccess_?[Tt]oken|[Rr]efresh_?[Tt]oken|[Tt]oken)(\\?")([ ]*:[ ]*)[A-Za-z0-9._~+/=-]+#\1\2\3\4\3[hidden]\3#g' \
		-e 's#(^|[^A-Za-z])([Ss]ponsor[Bb]lock_?[Uu][Uu][Ii][Dd]|[Uu]ser_?[Ii][Dd]|[Aa]ccess_?[Tt]oken|[Rr]efresh_?[Tt]oken|[Tt]oken)(\\?"?[ ]*[:=][ ]*)[A-Za-z0-9._~+/=-]+#\1\2\3[hidden]#g' \
		-e 's#(^|[[:blank:]"])([Tt]itle|[Aa]uthor|[Cc]hannel|[Qq]uery|[Ss]earch)([ ]*[:=][ ]*)[^]"}].*$#\1\2\3[hidden]#' \
		-e 's#((Anonymous|Sleep/Wake) UUID|Incident Identifier|CrashReporter Key|crashReporterKey|sleepWakeUUID|bootSessionUUID|incident(_id)?|deviceIdentifierForVendor)("?[ ]*[:=][ ]*"?)[0-9A-Fa-f-]+#\1\4[hidden]#g' \
		-e 's#[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z][A-Za-z]+#[email hidden]#g' \
		-e '/sound output( is now| changed)?:? (Built-in( Output| Speakers| Line Output| Digital Output)?|Internal Speakers|Headphones|External Headphones|Line Out|Digital Out|MacBook( Pro| Air)? Speakers)0?( at [0-9]+ Hz)?$|sound output changed0?$/!s#(sound output( is now| changed)?:? ).* (at [0-9]+ Hz)$#\1[hidden] \3#' \
		-e '/sound output( is now| changed)?:? (Built-in( Output| Speakers| Line Output| Digital Output)?|Internal Speakers|Headphones|External Headphones|Line Out|Digital Out|MacBook( Pro| Air)? Speakers)0?( at [0-9]+ Hz)?$|sound output changed0?$|sound output( is now| changed)?:? \[hidden\] at [0-9]+ Hz$/!s#(sound output( is now| changed)?:? ).*#\1[hidden]#' \
		-e 's#(audio output is now ).*: (no player|nothing playing|no video id|reloaded [^ ]* at [0-9]+s|reload failed: .*)$#\1[hidden]: \2#' \
		-e 's#(audio output is now \[hidden\]: reloaded )[^ ]*#\1[hidden]#' \
		-e '/audio output is now \[hidden\]: /!s#(audio output is now ).*#\1[hidden]#' \
		-e 's#(nothing is playing to ).* (while)#\1[hidden] \2#' \
		-e 's#(video ID|dislikes of|segments for) [A-Za-z0-9_-]+#\1 [hidden]#g' \
		-e 's#(\[Userstyles\] (Injected|Removed|Skipping disabled):).*#\1 [hidden]#' \
		-e 's#(\[Userstyles\] Toggle) .*(: (enabled|disabled))$#\1 [hidden]\2#' \
		-e 's#(\[Userstyles\] Failed to load) .*\.css#\1 [hidden]#' \
		-e 's#(a style sheet for ).*#\1[hidden]#' \
		-e 's#(youtu\.be|youtube\.com/(shorts|live|embed))/[A-Za-z0-9_-]+#\1/...#g' \
		-e 's#USER=[^ ;]+#USER=<user>#g' \
		-e 's#/Users/[^/ "]+/#~/#g' \
		-e 's#\\/Users\\/[^\\/ "]+\\/#~\\/#g' \
		-e 's#/Volumes/[^/]+/#/Volumes/(disk)/#g' \
		-e 's#/Volumes/[^/"]+$#/Volumes/(disk)#' \
		-e 's#\\/Volumes\\/([^"\\]|\\[^/])+\\/#\\/Volumes\\/(disk)\\/#g' \
		-e 's#\\/Volumes\\/([^"\\]|\\[^/])+"#\\/Volumes\\/(disk)"#g' \
		-e 's#/Volumes/[^/"()]+(["()])#/Volumes/(disk)\1#g' \
		-e 's#(\\?/Users\\?/)[A-Za-z0-9._-]+#\1(user)#g'
}
# cc_vtlines: system log lines about VacuumTube, stdin to stdout: dated first lines only, no sudo, no Now Playing, newest 400
cc_vtlines() {
	LC_ALL=C grep -a -E '^(20[0-9][0-9]-|[A-Z][a-z][a-z] +[0-9]+ |[(]stopped)' | LC_ALL=C grep -a -v -i -E 'COMMAND=|sudo\[|mediaremote|mediaplayer|now ?playing' | tail -n 400 | cc_vtscrub
}
# cp47a (on request): every account is user1, user2 ... in the whole zip, by its number (the first one made is
# user1), in every place that names one. $CC_UT = "number<TAB>short name" lines. The names themselves go in the privacy pass (cc_unames)
cc_users() { [ -z "${CC_UT:-}" ] || return 0
	CC_UT=$({ dscl . -list /Users UniqueID 2>/dev/null | LC_ALL=C awk '$2 >= 501 && $2 < 4000000000 && $1 !~ /^_/ { print $2 "\t" $1 }'
	  for CC_X in /Users/*; do case "${CC_X##*/}" in (Shared|Guest|'*') continue ;; esac
		[ -d "$CC_X/Library" ] && [ ! -L "$CC_X" ] && printf '4000000001\t%s\n' "${CC_X##*/}"; done
	  CC_X=$(stat -f %Su /dev/console 2>/dev/null); case "$CC_X" in (""|root|_*|loginwindow) ;; (*) printf '4000000002\t%s\n' "$CC_X" ;; esac
	} | LC_ALL=C sort -n | LC_ALL=C awk -F '\t' '!s[$2]++ { print ++n "\t" $2 }'); export CC_UT
}
cc_unum() {
	cc_users; printf '%s\n' "$CC_UT" | LC_ALL=C awk -F '\t' '$2 == ENVIRON["CC_UX"] { print $1; exit }'      # the number of account $CC_UX
}
# words the logs use themselves: as a name such a word only goes where a name stands
CC_UW=" jan feb mar apr jun jul aug sep oct nov dec mon tue wed thu fri ivy sandy ram rom lan pam usb nic bin sierra pascal maxwell kepler iris amber jasper boot power sound driver sleep radio monitor grace grant young king bell stone serial device files file check final share network step names lines removed typed privacy other macintosh imac ace admin administrator acer air amy angel apple archive art aspire bash black blue book bridges bug build builder bus case chip core cpu daemon dad data dell demo desktop dev developer disk don dot ed eve family field fields fox game gateway gray green guest hackintosh hidd home host hp inspiron intel ion jack jenkins jo key kit kernel lab lane laptop latitude library link little local lock log login logs long mac macbook macports main major mark max may me media mini mobile mom music my name net new nobody none office old owner page park pat pc peg phone photo photos pip port precision private pro public ray red root ruby runner sat server service shared short sky small snow start steps student studio sun support sys system tab temp test tester the thinkpad tmp trace travis trip ty unknown update use user users video wall web white wifi will win work xcode xps "
cc_ucommon() { case "$CC_UW" in *" $(printf '%s' "$1" | LC_ALL=C tr 'A-Z' 'a-z') "*) return 0 ;; esac; case "$1" in *[!0-9]*) return 1 ;; esac; return 0; }
cc_uword() {      # <word> <label>: as a whole word, also with a capital, in capitals and as "Annas-MacBook"
	[ ${#1} -ge 3 ] && ! cc_ucommon "$1" || return 0
	CC_UK=w; [ ${#1} -ge 4 ] || CC_UK=wn      # 3 letters: no search in binary files, chance would hit there
	CC_UC=$(printf '%s' "$1" | LC_ALL=C cut -c1 | LC_ALL=C tr 'a-z' 'A-Z')$(printf '%s' "$1" | LC_ALL=C cut -c2-)
	CC_UU=$(printf '%s' "$1" | LC_ALL=C tr 'a-z' 'A-Z')      # file sharing writes names of computers in capitals
	for CC_X in %2F %20 %3A %3D; do cc_plit "$CC_X$1" "$CC_X$2" w 3; done
	for CC_X in "$1" "$CC_UC" "$CC_UU"; do case " $CC_UV " in *" $CC_X "*) continue ;; esac; CC_UV="$CC_UV $CC_X"
		case ${#CC_X} in 4|5|6|7|8|9|10) CC_Y=$(echo PQRSTUVWXYZ | cut -c$((${#CC_X} + 1))); cc_plit "$CC_Y$CC_X" "$CC_Y$2" "" 3 ;; esac      # in a binary plist its length stands before it
		cc_plit "$CC_X" "$2" $CC_UK 3; CC_Y=s; [ "$CC_X" != "$CC_UU" ] || CC_Y=S; cc_plit "$CC_X$CC_Y" "${2}s" $CC_UK 3; printf '%s\t%s\n%s\t%ss\n' "$CC_X" "$2" "$CC_X$CC_Y" "$2" >> "$CC_PLIT.u"; done; }
cc_uname() {      # <short name> <label> [path]: path = only as a home folder
	for e in / " " '"' "'" ":" ")" "," ";"; do cc_plit "/Users/$1$e" "/Users/$2$e" "" 3; done
	cc_plit "/Users/$1" "/Users/$2" w 3; cc_plit "\\/Users\\/$1" "\\/Users\\/$2" w 3
	[ -z "${3:-}" ] || return 0
	cc_uword "$1" "$2"; ! cc_ucommon "$1" && [ ${#1} -ge 3 ] && return 0
	cc_pcw "$1" "$2"; cc_plit "$1-5920G" "$2-5920G" w 3; printf '%s-5920G\t%s-5920G\n' "$1" "$2" >> "$CC_PLIT.u"; }      # (copies of the installers' logs)
cc_pcw() { CC_PWN=$((CC_PWN + 1)); printf '%s\t%s\n' "$1" "$2" >> "$CC_PCW"; }      # an everyday word: only where a name stands (wctx, below)
cc_unames() {      # called by the privacy pass, in the folder of the logs
	cc_users; : > "$CC_PLIT.u"; CC_UN=0; CC_UV=""; CC_X=$(stat -f %Su /dev/console 2>/dev/null); CC_UF=$(CC_UX=$CC_X; export CC_UX; cc_unum)
	printf '%s\n' "$CC_UT" > "$CC_PLIT.t"
	while IFS="$(printf '\t')" read -r n u; do [ -n "$u" ] || continue; CC_UN=$n
		case "$u" in user[0-9]|user[0-9][0-9]) continue ;; esac
		cc_uname "$u" "user$n"
		r=$(dscl . -read "/Users/$u" RealName 2>/dev/null | sed -n 's/^RealName: *\(..*\)$/\1/p; /^RealName: *$/{n;s/^ *//p;}' | head -n 1); [ -n "$r" ] || continue
		[ ${#r} -ge 3 ] || { cc_pcw "$r" "user$n"; continue; }
		CC_UK=""; set -f; for e in $r; do cc_ucommon "$e" || CC_UK=1; done; set +f      # "Acer Laptop" as a full name is no name
		cc_plit "$r ($u)" "user$n (user$n)" w 3; case "$r" in *" "*) CC_UK=1 ;; esac
		[ -n "$CC_UK" ] || { cc_pcw "$r" "user$n"; continue; }
		case " $r " in *" "[Aa]cer" "*|*" "[Ll]aptop" "*|*" "[Mm]ac" "*|*" "[Pp]ro" "*|*" "[Uu]ser" "*|*" "[Tt]est" "*|*" "[Hh]ome" "*|*" "[Ss]erver" "*|*" "[Aa]dmin*) continue ;; esac
		cc_plit "$r" "user$n" w 3; set -f; for e in $(printf '%s' "$r" | LC_ALL=C tr '-' ' '); do case "$e" in *.|"("*) ;; *) cc_uword "$e" "user$n" ;; esac; done; set +f
		CC_X=$(printf '%s' "${r%% *}" | LC_ALL=C tr 'A-Z' 'a-z'); CC_Y=$(printf '%s' "${r##* }" | LC_ALL=C tr 'A-Z' 'a-z'); [ "$CC_X" = "$CC_Y" ] || for e in "$CC_X.$CC_Y" "${CC_X}_$CC_Y" "$CC_X-$CC_Y" "$CC_X$CC_Y" "$CC_Y.$CC_X" "${r%% *}${r##* }"; do cc_plit "$e" "user$n" w 5; done
	done < "$CC_PLIT.t"
	# accounts of the other systems on this laptop go on counting; other people's folders (a driver maker's build folder in a crash report) are otherN
	CC_UA='{ gsub(/\\\//, "/"); l = $0; while (match(l, /\/Users\/[A-Za-z0-9._-]+/)) { v = substr(l, RSTART + 7, RLENGTH - 7); l = substr(l, RSTART + RLENGTH); sub(/[.]+$/, "", v)
		if (v != "" && v !~ /^(Shared|Guest|Deleted|user[0-9]+|[.].*)$/) c[v]++ }
		if (match($0, /[A-Za-z0-9._-]+ : TTY=/)) { v = substr($0, RSTART, RLENGTH - 7); if (v !~ /^(root|_.*|user[0-9]+)$/) { c[v] += 1000000; a[v] = 1 } } }
		END { for (v in c) print c[v] "\t" (v in a) "\t" v }'
	CC_UO=0; CC_UP=0
	for CC_UD in ./other-systems .; do [ -d "$CC_UD" ] || continue
		LC_ALL=C grep -r -h -a -F -e /Users -e " : TTY=" "$CC_UD" 2>/dev/null | LC_ALL=C awk "$CC_UA" | LC_ALL=C sort -rn | head -n 60 | LC_ALL=C cut -f2- | LC_ALL=C sort -k 2 > "$CC_PLIT.x"
		while IFS="$(printf '\t')" read -r e u; do LC_ALL=C cut -f2 "$CC_PLIT.t" | LC_ALL=C grep -q -x -F -e "$u" && continue
			if [ "$CC_UD" = . ] && [ "$e" != 1 ]; then CC_UP=$((CC_UP + 1)); cc_uname "$u" "other$CC_UP" path; else CC_UO=$((CC_UO + 1)); cc_uname "$u" "user$((CC_UN + CC_UO))"; fi
			printf '0\t%s\n' "$u" >> "$CC_PLIT.t"; done < "$CC_PLIT.x"; done
	echo "accounts: $CC_UN on this system (user1 was made first$([ -z "$CC_UF" ] || echo "; user$CC_UF is the one at the screen"))$([ $CC_UO = 0 ] || echo ", $CC_UO more on its other systems or in older logs"); their names are replaced everywhere" >> privacy.txt
	rm -f "$CC_PLIT.t" "$CC_PLIT.x"; }
cc_ufiles() {      # names in names of files and folders
	find . -depth -print 2>/dev/null | CC_UL="$CC_PLIT.u" LC_ALL=C awk 'BEGIN { while ((getline x < ENVIRON["CC_UL"]) > 0) { split(x, q, "\t"); if (length(q[1]) > 2) { V[++n] = q[1]; R[n] = q[2] } } }
	{ k = match($0, /[^\/]*$/); d = substr($0, 1, k - 1); b = c = substr($0, k)
		for (i = 1; i <= n; i++) { v = V[i]; if (!index(b, v)) continue; o = ""; while ((j = index(b, v)) > 0) {
			if ((j > 1 ? substr(b, j - 1, 1) : substr(o, length(o), 1)) ~ /[A-Za-z0-9]/ || substr(b, j + length(v), 1) ~ /[A-Za-z0-9]/) { o = o substr(b, 1, j); b = substr(b, j + 1) }
			else { o = o substr(b, 1, j - 1) R[i]; b = substr(b, j + length(v)) } } b = o b }
		while (match(b, /[A-Za-z]+_s_/) && substr(b, RSTART, 7) != "someone") b = substr(b, 1, RSTART - 1) "someone" substr(b, RSTART + RLENGTH - 3)      # Marks_HD, the folder of a disk
		if (b != c) { print $0; print d b } }' > "$CC_PLIT.x"
	while IFS= read -r f && IFS= read -r n; do [ ! -e "$n" ] || n="$n-2"; [ -e "$n" ] || mv "$f" "$n" 2>/dev/null; done < "$CC_PLIT.x"; rm -f "$CC_PLIT.x"; }

# cc_vacuumtube <dir>: VacuumTube data (VacuumTube thread 17 Dec; the owner 10:05 UTC "collect vacuum tube data for
# improving this"), this system only, into <dir>/vacuumtube/: app.txt (every VacuumTube*.app in /Applications and the
# homes: versions, upstream version, file(1) architectures, packed or unpacked Frameworks, codesign -dv), per home
# (userN, no names, homes that are links skipped): VacuumTube.log and the 10.9+ engines' app.log (last 3000 lines), settings.txt (Engine / Transport
# values, names of the other keys), config.json (every string value hidden, lists shortened: only the switches and
# numbers stay), the newest 3 crash reports; system-log.txt (lines naming VacuumTube) and extra-apps.txt (ExtraApps cache
# / replaced names). cp20a (the owner 24 Dec "vacuumtube/legacy use on both"): usage.txt (processor use now, three looks),
# userN/use.txt (starts, page crashes, failures, frame rates and dropped frames added up from app.log). User files: cc_vsafe filter, read as their owner (cc_vread), then cc_vtscrub.
# NEVER the WebKit data folders (Cookies, LocalStorage, WebsiteData, Caches).
cc_vacuumtube() {
	CC_VD="$1/vacuumtube"; CC_VN=0
	for CC_VA in /Applications/VacuumTube*.app /Users/*/Applications/VacuumTube*.app; do
		[ -d "$CC_VA/Contents" ] && [ ! -L "$CC_VA" ] || continue
		CC_VS=""
		case "$CC_VA" in /Users/*) CC_VS=${CC_VA%/Applications/*}
			[ -L "$CC_VS" ] || [ -L "$CC_VS/Applications" ] || [ -L "$CC_VA/Contents" ] || [ -L "$CC_VA/Contents/Resources" ] || [ -L "$CC_VA/Contents/MacOS" ] && continue ;; esac
		mkdir -p "$CC_VD"
		{ echo "== $(echo "$CC_VA" | sed 's|^/Users/[^/]*/|~/|')"
		  for CC_VK in CFBundleIdentifier CFBundleShortVersionString CFBundleVersion LSMinimumSystemVersion; do
			if [ -n "$CC_VS" ]; then CC_VX=$(cc_vsafe "$CC_VS" "$CC_VA/Contents/Info.plist" && cc_vread "$CC_VS" defaults read "$CC_VA/Contents/Info" "$CC_VK" 2>/dev/null)
			else CC_VX=$(defaults read "$CC_VA/Contents/Info" "$CC_VK" 2>/dev/null); fi
			echo "$CC_VK: $CC_VX"; done | LC_ALL=C sed -E "s/^([^:]*: [0-9][.][0-9]{1,2}[.][0-9]{1,3})[.]([0-9]{1,3})$/\1 (\2)/"      # cp27a: 2.1.3.11 as 2.1.3 (11): the privacy pass takes four numbers for an address
		  for CC_VF in version.txt upstream-version.txt; do
			CC_VF="$CC_VA/Contents/Resources/$CC_VF"
			if [ -n "$CC_VS" ]; then cc_vsafe "$CC_VS" "$CC_VF" && echo "${CC_VF##*/}: $(cc_vread "$CC_VS" head -n 1 "$CC_VF" 2>/dev/null)"
			else [ -f "$CC_VF" ] && [ ! -L "$CC_VF" ] && echo "${CC_VF##*/}: $(head -n 1 "$CC_VF")"; fi
		  done | LC_ALL=C sed -E "s/^([^:]*: [0-9][.][0-9]{1,2}[.][0-9]{1,3})[.]([0-9]{1,3})$/\1 (\2)/"
		  for CC_VF in "$CC_VA"/Contents/MacOS/*; do [ -f "$CC_VF" ] && [ ! -L "$CC_VF" ] && echo "arch ${CC_VF##*/}: $(cc_limit 10 /usr/bin/file -b "$CC_VF" 2>&1 | tr '\n' ' ')"; done
		  if [ -d "$CC_VA/Contents/Frameworks" ]; then echo "Frameworks: unpacked (Contents/Frameworks)"; elif [ -f "$CC_VA/Contents/Resources/Frameworks.tgz" ]; then echo "Frameworks: packed (Resources/Frameworks.tgz only)"; fi
		  echo "owner: $(/bin/ls -ldn "$CC_VA" 2>/dev/null | awk '{ print $3 ":" $4 }')"
		  # VacuumTube --check (engine checks, 10.9+): only for a root-owned copy in /Applications, run as the console user
		  CC_VX=$(stat -f %Su /dev/console 2>/dev/null)
		  CC_VE="$CC_VA/Contents/MacOS/VacuumTube"; [ "$CC_DARWIN" -ge 14 ] && CC_VE="$CC_VA/Contents/MacOS/VacuumTube-Safari"      # the engine in use
		  if [ -z "$CC_VS" ] && [ "$CC_DARWIN" -ge 13 ] && [ -x "$CC_VE" ] && [ ! -L "$CC_VE" ] && [ "$(stat -f %u "$CC_VE" 2>/dev/null)" = 0 ] && [ -n "$CC_VX" ] && [ "$CC_VX" != root ]; then
			echo "-- ${CC_VE##*/} --check (as the console user)"
			if [ "$(id -u)" = 0 ]; then cc_limit 20 sudo -H -u "$CC_VX" "$CC_VE" --check 2>&1 </dev/null | tail -n 60 | cc_vtscrub
			else cc_limit 20 "$CC_VE" --check 2>&1 </dev/null | tail -n 60 | cc_vtscrub; fi
		  fi
		  echo "-- codesign -dv --verbose=2"
		  if [ -x /usr/bin/codesign ]; then cc_limit 10 codesign -dv --verbose=2 "$CC_VA" 2>&1 | sed 's|/Users/[^/]*/|~/|g'; else echo "(no codesign before 10.5)"; fi; echo
		} >> "$CC_VD/app.txt" 2>&1
	done
	for CC_VH in /Users/*; do
		[ -L "$CC_VH" ] && continue
		[ -d "$CC_VH/Library" ] && [ ! -L "$CC_VH/Library" ] || continue; case "$CC_VH" in /Users/Shared|/Users/Guest) continue ;; esac
		CC_UX=${CC_VH##*/}; export CC_UX; CC_VN=$(cc_unum); CC_VN=${CC_VN:-0}; CC_VO="$CC_VD/user$CC_VN"; CC_VL="$CC_VH/Library/Logs/VacuumTube.log"
		if cc_vsafe "$CC_VH" "$CC_VL"; then mkdir -p "$CC_VO"
			{ echo "# ~/Library/Logs/VacuumTube.log (last 3000 lines; addresses cut to host, titles and ids hidden)"
			  cc_vread "$CC_VH" tail -n 3000 "$CC_VL" 2>/dev/null | cc_vtscrub
			} > "$CC_VO/VacuumTube.log" 2>/dev/null
		fi
		# the 10.9+ engines (0.6.5 code) log to ~/Library/Application Support/VacuumTube Legacy/app.log (VacuumTube thread)
		CC_VL="$CC_VH/Library/Application Support/VacuumTube Legacy/app.log"
		if cc_vsafe "$CC_VH" "$CC_VL"; then mkdir -p "$CC_VO"
			{ echo "# ~/Library/Application Support/VacuumTube Legacy/app.log (last 3000 lines; addresses cut to host, titles and ids hidden)"
			  cc_vread "$CC_VH" tail -n 3000 "$CC_VL" 2>/dev/null | cc_vtscrub
			} > "$CC_VO/app.log" 2>/dev/null
			# cp20a: VTLog's own lines and the "page playback:" line of pages065 main.js, added up
			LC_ALL=C awk '
			function after(t,  i) { i = index($0, t); return i ? substr($0, i + length(t)) + 0 : -1 }
			$1 !~ /^20[0-9][0-9]-[0-9][0-9]-[0-9][0-9]$/ { next }
			{ if (first == "") first = $1 " " $2; last = $1 " " $2 }
			/ starting on OS X / { st++; ls = $1 " " $2 }
			/ the web content process quit unexpectedly/ { cr++; print "page crashed: " $1 " " $2 }
			/ failed to load: / { fl++ }
			/ the tv interface didn.t start with identity / { id++ }
			/ nothing is playing to .* restarting the audio/ { au++ }
			/ page (uncaught|unhandled rejection): / { un++ }
			/ graphics: .*hardware H.264 decoding: / { hw = substr($0, 21) }
			/ page playback: [0-9]+x[0-9]+, / { z = $5; sub(/,$/, "", z); if (z == "0x0") next; if (!(z in n)) { k++; nm[k] = z }
				n[z]++; f = -1; if (match($0, /, last [0-9]+s: /)) f = substr($0, RSTART + RLENGTH) + 0
				if (f >= 0) { fn[z]++; fs[z] += f; if (!(z in lo) || f < lo[z]) lo[z] = f
					if (match($0, / fps, -?[0-9]+ dropped/)) dr[z] += substr($0, RSTART + 6) + 0 }
				c = after("web content cpu "); if (c >= 0) { cn[z]++; cs[z] += c; if (c > hi[z]) hi[z] = c } }
			END {
				print "app.log from " (first == "" ? "(no dated line)" : first " to " last)
				print "starts: " st + 0 (ls == "" ? "" : ", last " ls)
				print "page crashes: " cr + 0 ", failed loads: " fl + 0 ", interface did not start: " id + 0 ", sound restarted: " au + 0 ", page errors: " un + 0
				if (hw != "") print hw
				for (i = 1; i <= k; i++) { z = nm[i]; line = "video " z ": " n[z] " looks"
					if (fn[z]) line = line sprintf(", %.1f fps on average, lowest %.1f, %d frames dropped", fs[z] / fn[z], lo[z], dr[z])
					if (cn[z]) line = line sprintf(", page processor use %.0f%% on average, highest %.0f%% (100%% = one core)", cs[z] / cn[z], hi[z])
					print line }
				if (!k) print "no video was played in this part of the log" }' "$CC_VO/app.log" > "$CC_VO/use.txt" 2>&1
		fi
		for CC_VP in "$CC_VH"/Library/Preferences/rocks.shy.VacuumTube*.plist; do
			cc_vsafe "$CC_VH" "$CC_VP" || continue; mkdir -p "$CC_VO"; CC_VP=${CC_VP%.plist}
			{ echo "== ${CC_VP##*/}"
			  for CC_VK in Engine Transport; do CC_VX=$(cc_vread "$CC_VH" defaults read "$CC_VP" "$CC_VK" 2>/dev/null | cc_vtscrub); echo "$CC_VK: ${CC_VX:-(not set)}"; done
			  echo "other keys (names only): $(cc_vread "$CC_VH" defaults read "$CC_VP" 2>/dev/null | LC_ALL=C sed -n 's/^    \([A-Za-z0-9_."-]*\) = .*/\1/p' | tr -d '"' | grep -v -x -E 'Engine|Transport' | tr '\n' ' ')"; echo
			} >> "$CC_VO/settings.txt" 2>&1
		done
		for CC_VF in "VacuumTube/config.json" "VacuumTube Legacy/config.json"; do
			cc_vsafe "$CC_VH" "$CC_VH/Library/Application Support/$CC_VF" || continue; mkdir -p "$CC_VO"
			cc_vread "$CC_VH" head -c 262144 "$CC_VH/Library/Application Support/$CC_VF" 2>/dev/null | LC_ALL=C tr '\r\t' '  ' | LC_ALL=C sed -E \
				-e 's#("([^"\\]|\\.)*"[ ]*:[ ]*)"([^"\\]|\\.)*"#\1"[hidden]"#g' \
				-e 's#^([ ]*)"([^"\\]|\\.)*"([ ]*,?)[ ]*$#\1"[hidden]"\3#' \
				-e 's#"([^"\\]|\\.)*"([ ]*([],}]|$))#"[hidden]"\2#g' \
				-e 's#(^|[[,:{])([ ]*)"([^"\\]|\\.)*\\?$#\1\2"[hidden]"#' \
				-e ':a' -e 's#([[,:][ ]*)\[([^]["]|"([^"\\]|\\.)*")*\]#\1"[hidden]"#' -e 'ta' | cc_vtscrub > "$CC_VO/$(echo "${CC_VF%%/*}" | tr ' ' '-')-config.json"
		done
		# cp20a: the newer VacuumTube (Electron) keeps its own dumps; they hold memory, so only their dates and sizes are noted
		CC_VX="$CC_VH/Library/Application Support/VacuumTube"
		if [ -d "$CC_VX/Crashpad" ] && [ ! -L "$CC_VX" ] && [ ! -L "$CC_VX/Crashpad" ] && [ ! -L "${CC_VX%/*}" ]; then mkdir -p "$CC_VO"
			{ echo "crash dumps VacuumTube itself kept (size, date; not copied):"
			  for CC_VF in completed pending new; do [ -L "$CC_VX/Crashpad/$CC_VF" ] || cc_vread "$CC_VH" ls -lt "$CC_VX/Crashpad/$CC_VF" 2>/dev/null; done | awk '/[.]dmp$/ { print "  " $5 " bytes, " $6 " " $7 " " $8; n++ } END { print n + 0 " in all" }'
			} > "$CC_VO/crash-dumps.txt" 2>&1
		fi
		# cp24a: VacuumTube Legacy's own engine (10.5 - 10.8) leaves Engine/starting when it died during its start. Only that file's size and
		# date: the Engine folder holds the YouTube sign-in and nothing else in it is ever read or listed
		CC_VX="$CC_VH/Library/Application Support/VacuumTube Legacy/Engine/starting"
		if cc_vsafe "$CC_VH" "$CC_VX"; then mkdir -p "$CC_VO"
			cc_vread "$CC_VH" ls -ln "$CC_VX" 2>/dev/null | awk 'NR == 1 && /^-/ { print "the engine died during a start: Engine/starting, " $5 " bytes, " $6 " " $7 " " $8 }' > "$CC_VO/engine-start.txt"; fi
		{ ls -t "$CC_VH"/Library/Logs/DiagnosticReports/VacuumTube* "$CC_VH"/Library/Logs/DiagnosticReports/Retired/VacuumTube* "$CC_VH"/Library/Logs/CrashReporter/VacuumTube* 2>/dev/null | head -n 5
		  ls -t "$CC_VH"/Library/Logs/DiagnosticReports/com.apple.WebKit* 2>/dev/null | head -n 10; } | while IFS= read -r CC_VC; do
			cc_vsafe "$CC_VH" "$CC_VC" || continue
			case "${CC_VC##*/}" in com.apple.WebKit*) [ "$(cc_vread "$CC_VH" grep -l VacuumTube "$CC_VC" 2>/dev/null)" = "$CC_VC" ] || continue ;; esac
			[ "$(ls "$CC_VO/crashes" 2>/dev/null | wc -l)" -ge 5 ] && break
			mkdir -p "$CC_VO/crashes"; cc_vread "$CC_VH" cat "$CC_VC" 2>/dev/null | cc_vtscrub > "$CC_VO/crashes/${CC_VC##*/}"
		done
	done
	ls -t /Library/Logs/DiagnosticReports/VacuumTube* 2>/dev/null | head -n 3 | while IFS= read -r CC_VC; do
		[ -f "$CC_VC" ] && [ ! -L "$CC_VC" ] && [ "$(stat -f %l "$CC_VC" 2>/dev/null)" = 1 ] || continue
		mkdir -p "$CC_VD/crashes"; cc_limit 10 cat "$CC_VC" 2>/dev/null </dev/null | cc_vtscrub > "$CC_VD/crashes/${CC_VC##*/}"
	done
	[ -d "$CC_VD" ] || return 0
	# cp20a: processor use of VacuumTube and the web engine's own processes (the engine's are shared with Safari and others)
	{ if ps -axo comm= 2>/dev/null | grep -q '/VacuumTube[^/]*$'; then
		for CC_VF in 1 2 3; do [ "$CC_VF" = 1 ] || sleep 3
			echo "== look $CC_VF: pid, running for, processor time so far, %cpu, %mem, memory (KB), program"
			ps -axo pid=,etime=,time=,%cpu=,%mem=,rss=,comm= 2>/dev/null | LC_ALL=C grep -E '/VacuumTube[^/]*$|com[.]apple[.]WebKit[^/]*$|/WebKitPluginHost$|/WebProcess$|/coreaudiod$|/WindowServer$' | awk '{ p = $0; sub(/.*\//, "", p); print $1, $2, $3, $4, $5, $6, p }'
		done
	  else echo "VacuumTube was not open while the logs were collected."; fi
	} > "$CC_VD/usage.txt" 2>&1
	# cp20a: only starts, ends, faults and the "playing" notes of powerd. Two searches, newest first, so a slow disk still gives
	# the last half hour. Only first lines of entries, and nothing from the Now Playing parts (they can carry titles).
	{ if [ "$CC_DARWIN" -ge 16 ]; then
		CC_VP='process != "sudo" AND ((process BEGINSWITH "VacuumTube" AND (messageType == error OR messageType == fault)) OR (process == "powerd" AND eventMessage CONTAINS "VacuumTube") OR (process == "ReportCrash" AND eventMessage CONTAINS "VacuumTube") OR ((process == "launchd" OR process == "runningboardd" OR process == "kernel") AND eventMessage CONTAINS "VacuumTube" AND (eventMessage CONTAINS "termination reported" OR eventMessage CONTAINS "exited" OR eventMessage CONTAINS "Now tracking process" OR eventMessage CONTAINS "memorystatus" OR eventMessage CONTAINS "cpu usage")))'
		CC_VX=$(date -v -30M '+%Y-%m-%d %H:%M:%S' 2>/dev/null); CC_VF=$(date -v -3H '+%Y-%m-%d %H:%M:%S' 2>/dev/null)
		echo "== the last 30 minutes: starts, ends, faults, playing (newest 400)"; cc_limit 30 log show --start "$CC_VX" --style syslog --predicate "$CC_VP" 2>/dev/null | cc_vtlines
		echo "== before that, back to 3 hours ago (newest 400)"; cc_limit 40 log show --start "$CC_VF" --end "$CC_VX" --style syslog --predicate "$CC_VP" 2>/dev/null | cc_vtlines
	  else echo "== system.log lines naming VacuumTube (newest 400)"; LC_ALL=C grep -h VacuumTube /var/log/system.log 2>/dev/null | cc_vtlines; fi
	} > "$CC_VD/system-log.txt" 2>&1
	{ for CC_VF in cache replaced; do echo "== /Library/Application Support/Acer5920G/ExtraApps/$CC_VF (names)"
		CC_VX=$(ls -1 "/Library/Application Support/Acer5920G/ExtraApps/$CC_VF" 2>/dev/null); if [ -n "$CC_VX" ]; then echo "$CC_VX" | sed 's|/Users/[^/]*/|~/|g'; else echo "(none)"; fi; done
	  echo "== installed.txt (item, our version then, the version the system showed after it)"
	  CC_VX="/Library/Application Support/Acer5920G/ExtraApps/installed.txt"
	  if [ -f "$CC_VX" ] && [ ! -L "$CC_VX" ]; then LC_ALL=C grep -E '^[A-Za-z0-9._+-]+[|][A-Za-z0-9 ._+()-]*[|][A-Za-z0-9 ._+()-]*$' "$CC_VX" 2>/dev/null | head -n 200 | cut -c1-160; else echo "(none)"; fi
	} > "$CC_VD/extra-apps.txt" 2>&1
	return 0
}

# Clean-up (on request, zip the results, delete
# the rest, remove old logs from the EFI and keep no more than 3 copies on any OS X volume). Block 1.8.
CC_KEEP=3
CC_OURS='5920G-logs-*.zip 5920G-perf-*.txt radio-diag-*.txt 5920G-trackpad-*.txt XPS-logs-*.zip E6230-logs-*.zip VacuumTube-logs-*.zip Touchscreen-logs-*.zip'
# cc_keep3 <dir>: in <dir>, the newest CC_KEEP of each of our result kinds stay; older ones go. Work folders of earlier
# runs (over 1 hour old) go only when their own zip holds them; one left by a run that stopped (never zipped, marked
# NOT-CHECKED) moves into "Unchecked (do not send)" in that folder, never deleted (17 Dec).
cc_keep3() {
	[ -d "$1" ] && [ -w "$1" ] || return 0
	for CC_X in $CC_OURS; do
		ls -t "$1"/$CC_X 2>/dev/null | sed "1,${CC_KEEP}d" | while IFS= read -r CC_Y; do rm -f "$CC_Y"; done
		case $CC_X in *.zip)   # earlier runs' work folders (over 1 hour old): gone only when their zip holds them, else kept aside
			find "$1" -maxdepth 1 -type d -name "${CC_X%.zip}" -mmin +60 2>/dev/null | while IFS= read -r CC_Y; do
				if [ -f "$CC_Y.zip" ] && unzip -tq "$CC_Y.zip" >/dev/null 2>&1; then rm -rf "$CC_Y"
				else mkdir -p "$1/Unchecked (do not send)" && mv "$CC_Y" "$1/Unchecked (do not send)/" 2>/dev/null; fi
			done ;;
		esac
	done
	return 0
}
# cc_desk2dl <home>: our result files on <home>/Desktop MOVE to <home>/Downloads (17 Dec: logs live in Downloads; never
# delete anything that might be needed), keeping their names (" 2", " 3"... before the extension when taken).
cc_desk2dl() {
	[ "$CC_DARWIN" != 8 ] && [ -d "$1/Desktop" ] && [ -d "$1/Downloads" ] && [ -w "$1/Downloads" ] || return 0
	for CC_X in $CC_OURS; do
		for CC_Y in "$1"/Desktop/$CC_X; do
			[ -f "$CC_Y" ] || continue
			CC_B=${CC_Y##*/}; CC_T="$1/Downloads/$CC_B"; CC_I=2
			while [ -e "$CC_T" ]; do CC_T="$1/Downloads/${CC_B%.*} $CC_I.${CC_B##*.}"; CC_I=$((CC_I + 1)); done
			mv "$CC_Y" "$CC_T" 2>/dev/null && echo "moved ${CC_B} from Desktop to Downloads"
		done
	done
	return 0
}
# cc_finish <zip> <work folder> <base>: once the zip tests good (unzip -tq), the work folder goes; then cc_keep3 on <base>
# and Downloads; our old results on a Desktop move to that user's Downloads first. Root: every user of this system (never other systems' volumes). A zip that does not test good
# keeps the folder (it is then the result). Prints what it removed.
cc_finish() {
	if [ -f "$1" ] && unzip -tq "$1" >/dev/null 2>&1; then
		[ -n "$2" ] && [ -d "$2" ] && rm -rf "$2" && echo "cleaned up: the working folder (everything is in ${1##*/})"
	fi
	cc_desk2dl "$HOME"; cc_keep3 "$3"; [ "$3" = "$HOME/Downloads" ] || cc_keep3 "$HOME/Downloads"
	if [ "$(id -u)" = 0 ]; then
		for CC_U in /Users/*; do   # cp10g: this system's users only, never another system's volume (builder other_systems gate)
			[ -d "$CC_U/Downloads" ] || continue; cc_desk2dl "$CC_U"; [ "$CC_U/Downloads" = "$3" ] || cc_keep3 "$CC_U/Downloads"
		done
	fi
	return 0
}
# cc_esp_prune: on every EFI partition (mounted for this and unmounted again when it was not mounted before), the
# newest CC_KEEP opencore-*.txt logs stay and older ones go (OpenCore writes one per start with Target logging to file).
# Root only; run after the collector has copied the logs it wants.
cc_esp_prune() {
	[ "$(id -u)" = 0 ] || return 0
	for CC_D in $(diskutil list 2>/dev/null | awk '$2 == "EFI" { print $NF }'); do
		CC_M=$(diskutil info "$CC_D" 2>/dev/null | sed -n 's/^ *Mount Point: *//p'); CC_MM=""
		if [ -z "$CC_M" ]; then diskutil mount "$CC_D" >/dev/null 2>&1 && CC_MM=1
			CC_M=$(diskutil info "$CC_D" 2>/dev/null | sed -n 's/^ *Mount Point: *//p'); fi
		if [ -n "$CC_M" ] && [ -d "$CC_M" ]; then
			CC_N=$(ls "$CC_M"/opencore-*.txt 2>/dev/null | sort -r | sed "1,${CC_KEEP}d" | wc -l | tr -d ' ')
			ls "$CC_M"/opencore-*.txt 2>/dev/null | sort -r | sed "1,${CC_KEEP}d" | while IFS= read -r CC_Y; do rm -f "$CC_Y"; done
			[ "$CC_N" -gt 0 ] 2>/dev/null && echo "cleaned up: $CC_N old OpenCore log(s) on $CC_D (the newest $CC_KEEP stay)"
		fi
		[ -n "$CC_MM" ] && diskutil unmount "$CC_D" >/dev/null 2>&1
	done
	return 0
}

# cc_newer_kexts <volume root>: bundle ID, version and place of every kext in that system's /System/Library/Extensions
# (with PlugIns) and /Library/Extensions whose Info.plist is newer than the system's own SystemVersion.plist, i.e. not
# from that build (a 10.6.8 disk holding a newer IOGraphicsFamily or IOPCIFamily shows up). Names and versions only.
cc_newer_kexts() {
	CC_SV="$1/System/Library/CoreServices/SystemVersion.plist"
	[ -f "$CC_SV" ] || { echo "no SystemVersion.plist under $1"; return 0; }
	echo "== kexts newer than $(defaults read "${CC_SV%.plist}" ProductVersion 2>/dev/null) ($(defaults read "${CC_SV%.plist}" ProductBuildVersion 2>/dev/null)) on ${1:-/}"
	CC_NK=0
	for CC_K in "$1"/System/Library/Extensions/*.kext "$1"/System/Library/Extensions/*.kext/Contents/PlugIns/*.kext "$1"/Library/Extensions/*.kext; do
		CC_I="$CC_K/Contents/Info.plist"; [ -f "$CC_I" ] || CC_I="$CC_K/Info.plist"; [ -f "$CC_I" ] || continue
		[ "$CC_I" -nt "$CC_SV" ] || continue
		echo "$(defaults read "${CC_I%.plist}" CFBundleIdentifier 2>/dev/null) $(defaults read "${CC_I%.plist}" CFBundleVersion 2>/dev/null)  ${CC_K#$1}"
		CC_NK=$((CC_NK + 1))
	done
	echo "($CC_NK newer than the system)"
	return 0
}

# cc_vtonly (cp27a, on request): what a VacuumTube-only bundle needs beside vacuumtube/: which computer, graphics,
# sound, drivers and power it runs on. Run inside the bundle folder
cc_vtonly() {
	{
		echo "== computer"; sysctl -n hw.model machdep.cpu.brand_string hw.ncpu hw.memsize 2>/dev/null; uptime 2>/dev/null; pmset -g batt 2>/dev/null | head -n 3
		echo "== graphics, sound and screen drivers"; cc_kgrep -i -E 'GeForce|NVDA|AppleIntel.*(Graphics|Framebuffer|GMA|HD)|AMDRadeon|ATIRadeon|WhateverGreen|VoodooHDA|AppleHDA|AppleALC|SimpleHDA' || echo "(none listed)"
		echo "== graphics and sound (System Information)"; cc_limit 60 system_profiler SPDisplaysDataType SPAudioDataType 2>/dev/null </dev/null
	} > this-computer.txt 2>&1
	cc_limit 180 cc_vacuumtube .
	[ -d vacuumtube ] || { mkdir -p vacuumtube; echo "VacuumTube is not installed on this system and left no logs here." > vacuumtube/none.txt; }
	return 0
}
# cc_onlyend <folder> (cp27a): the end of a small bundle (VacuumTube or touchscreen only): privacy pass, zip, last line, exit.
# Run inside that folder, after cc_traps
cc_onlyend() {
	CC_OD=${1%/*}; CC_ON=${1##*/}; CC_OM=""; CC_OG=""; [ "${XPSSMC_GUI:-${EFI5920G_GUI:-}}" = 1 ] && CC_OG=1
	if ! cc_privacy; then CC_OM="A private detail was still in ${CC_PF#./}, so no zip was made. The folder is $CC_ON."
	elif rm -f .ql.txt; for CC_X in ./*/; do rmdir "$CC_X" 2>/dev/null; done; cd "$CC_OD" && zip -qr "$CC_ON.zip" "$CC_ON" 2>/dev/null && unzip -tq "$CC_ON.zip" >/dev/null 2>&1; then :
	else CC_OM="The zip could not be made. The folder is $CC_ON."; fi
	if [ "$(id -u)" = 0 ]; then
		CC_OU="${SUDO_UID:-$(stat -f %u /dev/console 2>/dev/null)}"
		case "$CC_OU" in [1-9]*) chown -R "$CC_OU" "$1" 2>/dev/null; [ -f "$1.zip" ] && chown "$CC_OU" "$1.zip" 2>/dev/null ;; esac
	fi
	if [ -n "$CC_OM" ]; then echo "$CC_OM"; [ -n "$CC_OG" ] && echo "@@FAIL $CC_OM"; exit 1; fi
	cc_finish "$1.zip" "$1" "$CC_OD"
	echo "Saved the logs to $CC_ON.zip in ${CC_OD##*/}."
	if [ -n "$CC_OG" ]; then echo "@@DONE $1.zip"; else open -R "$1.zip" 2>/dev/null; fi
	exit 0
}
# cc_header <collector name> <its version>: collector.txt, the same first lines in every bundle
# cc_safe_boot: 0 when this start is Safe Mode (-x in the kernel's boot arguments, which is what Shift at the OpenCore
# picker adds with PollAppleHotKeys on, or kern.safeboot). Deep pass 2 (16 Dec, 10.9.5 bundle 1211-200107): the hints then
# blamed sound, DSMOS and kext failures that Safe Mode causes on purpose. CC_SAFE_TEXT is the line to put first.
CC_SAFE_TEXT="This start was in Safe Mode: sound, graphics acceleration and most drivers are off on purpose, so missing drivers, a long wait for DSMOS and kext load failures in this bundle are expected and not faults. Safe Mode comes from holding Shift at the OpenCore picker (or -x in boot-args); restart without Shift for a normal start, then collect again."
cc_safe_boot() {
	case " $(sysctl -n kern.bootargs 2>/dev/null) " in *" -x "*) return 0 ;; esac
	[ "$(sysctl -n kern.safeboot 2>/dev/null)" = 1 ] && return 0
	return 1
}
# cc_root_name: the running system's volume name (what the OpenCore picker shows for it)
cc_root_name() {
	diskutil info / 2>/dev/null | sed -n 's/^ *Volume Name: *//p' | head -n 1
}
# cc_netcounters: network-counters.txt, what the network has counted since this start (cp23a, 8730G Ethernet stalls): read at the
# start of the run, before our own steps add to it. netstat has had -I, -b, -d, -n, -s, -p and -m since 10.4 (network_cmds-245).
# Every enN port, those in use first; only the port's own line: the others show this computer's addresses.
cc_netcounters() {
	CC_X=$(date +%s 2>/dev/null); CC_B=0; [ "$CC_BOOT" -gt 0 ] && CC_B=$(((${CC_X:-0} - CC_BOOT) / 60))
	echo "Network counters since the last start ($([ "$CC_B" -gt 0 ] && echo "$CC_B minutes ago" || echo "time not known"))"
	[ "$CC_BOOT" -gt 0 ] && [ "$CC_B" -ge 0 ] && [ "$CC_B" -lt 60 ] && echo "NOTE: This computer was started only $CC_B minutes ago, and a restart sets the network counters to zero. If the network trouble was before that, network-counters.txt can't show it: collect again after it happens, before a restart."
	for CC_W in active other; do for CC_I in $(ifconfig -l 2>/dev/null); do
		case "$CC_I" in en[0-9]|en[0-9][0-9]) ;; *) continue ;; esac
		CC_X=$(ifconfig "$CC_I" 2>/dev/null | LC_ALL=C sed -n -E 's/^[[:space:]]*((media|status): .*)$/\1/p')
		case "$CC_X" in *"status: active"*) CC_L=active ;; *) CC_L=other ;; esac
		[ "$CC_L" = "$CC_W" ] || continue
		echo; echo "== $CC_I"; [ -n "$CC_X" ] && echo "$CC_X"
		for CC_X in -b -d; do netstat -n -I "$CC_I" $CC_X 2>&1 | LC_ALL=C awk 'NR == 1 || /<Link/'; done
	done; done
	for CC_X in tcp ip; do echo; echo "== netstat -s -p $CC_X"; netstat -s -p $CC_X 2>&1 | head -n 300; done
	echo; echo "== netstat -m"; netstat -m 2>&1 | head -n 80
}
# cc_kind: was THIS start Troubleshoot or Release (Install ... EFI)? cp40a, the owner 31 Dec 2026. OpenCore writes its version (DBG- or REL-) anew at
# every start, and the boot-args are the running kernel's, so an EFI changed since then does not count. One line; only fixed words of the boot-args
cc_kind() {
	local v a k=""
	v=$(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null | awk '{ print $2 }' | LC_ALL=C tr -cd 'A-Za-z0-9.-' | cut -c1-30)
	a=" $(sysctl -n kern.bootargs 2>/dev/null) "; [ "$a" != "  " ] || a=" $(nvram boot-args 2>/dev/null | LC_ALL=C sed 's/^boot-args[[:space:]]*//') "
	case "$a" in *" -v "*) k=" -v" ;; esac; case "$a" in *" debug=0x"*) k="$k debug" ;; esac; case "$a" in *" -liludbgall "*) k="$k -liludbgall" ;; esac
	case "$v" in
		DBG-*) case "$k" in *-v*|*-liludbgall*) echo "Troubleshoot (OpenCore $v; boot-args:$k)" ;; *) echo "MIXED: OpenCore $v is Troubleshoot's, the boot-args are Release's (no -v)" ;; esac ;;
		REL-*) case "$k" in " -v") echo "Release, with start-up text (OpenCore $v; only -v, as Command-V in the picker gives)" ;; *-v*|*-liludbgall*) echo "MIXED: OpenCore $v is Release's, the boot-args are Troubleshoot's:$k" ;; *) echo "Release (OpenCore $v)" ;; esac ;;
		"") echo "neither (OpenCore did not start this system)" ;;
		*) echo "not known (OpenCore $v; boot-args:${k:- quiet})" ;;
	esac
}
# cc_kindfile: this-start.txt, late in the run and before the privacy check: what Troubleshoot adds, and what this zip holds of it. Counts and file names only
cc_kindfile() {
	local k f n v m=none
	k=$(cc_kind)
	{ echo "THIS START: $k"; echo "MACHINE: ${CC_MD:-not known}"
	  echo "It began $(date -r "$CC_BOOT" 2>/dev/null)."
	  case "$k" in Release*) echo "Release keeps no start-up log and no debug lines, so none is right for those." ;; Troubleshoot*|MIXED*) m=MISSING ;; esac
	  # the pane's More Logging switch (Acer pane 3.5.45) leaves "on <seconds> ..." or "off <seconds>"; it counts from the start after it
	  f="/Library/Application Support/Acer5920G/logging-switch"; v=""; n=""; [ -f "$f" ] && read -r v n f < "$f"
	  case "$v:$n" in *[!0-9]|*:) ;; on:*|off:*) echo "More Logging in the AspireSMC pane: $v since $(date -r "$n" 2>/dev/null)$([ "$n" -gt "${CC_BOOT:-0}" ] && echo ", so not in this start yet")" ;; esac
	  echo; echo "WHAT TROUBLESHOOT ADDS, AND WHAT THIS ZIP HOLDS OF IT"
	  n=""; for f in opencore/opencore-20*.txt esp/*/this-boot/opencore-20*.txt; do [ -s "$f" ] && n="$n $f ($(cc_nr "$f") lines)"; done
	  echo "OpenCore's log of this start:${n:- $m}"
	  [ -n "$n" ] || for f in opencore/NO-LOG-THIS-BOOT.txt esp/*/this-boot/NO-LOG-THIS-BOOT.txt; do [ -s "$f" ] && { sed -n 2p "$f" | sed 's/^/  /'; break; }; done
	  n=""; for f in opencore/earlier-starts/opencore-20*.txt esp/*/opencore-20*.txt; do [ -s "$f" ] && n="$n ${f##*/}"; done
	  echo "OpenCore's logs on the disk, earlier starts too:${n:- none}"
	  if [ -s dmesg.txt ]; then
		if LC_ALL=C grep -a -q 'Darwin Kernel Version' dmesg.txt; then v="from the start on"; else v="the first part of the start is no longer in it"; fi
		echo "Kernel messages: dmesg.txt ($(cc_nr dmesg.txt) lines, $v)"
	  else echo "Kernel messages: MISSING (dmesg.txt needs the password)"; fi
	  n=$(cat dmesg.txt kernel-boot.txt boots/boot-1.txt 2>/dev/null | LC_ALL=C awk '{ for (i = split(L, a, " "); i > 0; i--) if (index($0, a[i] ":") || index($0, a[i] " ")) { c[a[i]]++; break } } BEGIN { L = "SMC5920G SMC8730G LaptopSMC ThinkSMC EnvySMC UVC5920G ACPIBacklight VoodooHDA VoodooPS2 LegacySMC XPSSMC XPSSD NVMeFixXPS CASyncXPS XPSRC6Fix IntelBTWakeFix itlwm VirtualSMC AppleALC WhateverGreen RestrictEvents HBFX Lilu" } END { for (x in c) printf " %s %d,", x, c[x] }')
	  n=${n%,}; echo "Lines of our drivers in them:${n:- none}"
	  if [ -s ioreg.txt ]; then set -- $(LC_ALL=C sed -n 's/^.*"VersionInfo" = "\([DR][BE][GL]\)-.*/\1/p' ioreg.txt | awk '{ c[$1]++ } END { print c["DBG"] + 0, c["REL"] + 0 }'); echo "Lilu drivers running: $1 Debug builds, $2 Release builds"; fi
	  n=$(LC_ALL=C grep -h -o '<string>[A-Za-z0-9_-]*-dbg[.]kext</string>' esp/*/config.plist opencore/config-on-esp.plist 2>/dev/null | sed 's/<[^>]*>//g' | sort -u | tr '\n' ' '); [ -z "$n" ] || echo "Test builds of our drivers in a setup on the disk: $n"
	  n=$(LC_ALL=C grep -c ': debug' opencore/kexts-on-esp.txt 2>/dev/null); case "$n" in ''|0) ;; *) echo "Debug builds of our drivers on the EFI partition: $n" ;; esac
	} > this-start.txt 2>&1
	[ ! -f quick-look.txt ] || { echo "THIS START: $k"; echo "MACHINE: ${CC_MD:-not known}"; cat quick-look.txt; } > .ql.txt 2>/dev/null && [ -s .ql.txt ] && mv -f .ql.txt quick-look.txt
	return 0
}
# cc_oc_before <folder with opencore-*.txt> <to>: the logs of up to 3 earlier starts of the last 3 days (a start that hung is one of them), in <to>/earlier-starts
cc_oc_before() {
	local f n=0 u
	for f in $(ls -r "$1" 2>/dev/null | LC_ALL=C grep '^opencore-20[0-9-]*[.]txt$'); do
		[ ! -f "$2/$f" ] && [ $n -lt 3 ] || continue
		u=${f#opencore-}; u=$(date -j -u -f '%Y-%m-%d-%H%M%S' "${u%.txt}" +%s 2>/dev/null) || continue
		[ "$u" -ge $(($(date +%s) - 259200)) ] || break
		mkdir -p "$2/earlier-starts" && cp "$1/$f" "$2/earlier-starts/" 2>/dev/null && n=$((n + 1))
	done
	return 0
}
# cc_machine (cp42a; on request; the 8730G's were
# called 5920G): CC_MD is what this machine really is, "Aspire 8730G", CC_MN the same for file names, CC_MW how it was found.
# The maker's number on most of its PCI devices decides (a swapped card changes one of them, a Mac's model name in the EFI
# none), then the id our EFI left in NVRAM, then a real Mac's model; anything else gets its maker and that number.
cc_machine() {
	CC_MI=$(cc_limit 30 ioreg -lw0 2>/dev/null | LC_ALL=C awk '
		function id(x) { sub(/^.*= </, "", x); x = substr(x, 3, 2) substr(x, 1, 2); return (length(x) == 4 && x !~ /[^0-9a-f]/) ? x : "" }
		function add() { if (v != "" && s != "") n[v "-" s]++; v = ""; s = "" }
		/^[ |]*\+-o / { add(); next }
		/"subsystem-vendor-id" = </ { v = id($0); next }
		/"subsystem-id" = </ { s = id($0); next }
		m == "" && /^[ |]*"manufacturer" = <"/ { m = $0; sub(/^.*= <"/, "", m); sub(/[" ,].*$/, "", m) }
		END { add(); b = "-"; for (i in n) if (n[i] > c || (n[i] == c && i < b)) { b = i; c = n[i] }; print b, m }')
	CC_MB=${CC_MI#* }; CC_MI=${CC_MI%% *}; CC_MD=""; CC_MW="its PCI devices say $CC_MI"
	case "$CC_MI" in
		1025-0121) CC_MD="Aspire 5920G" ;;
		1025-017e) CC_MD="Aspire 8730G" ;;
		1028-06e4) CC_MD="XPS 15 9550" ;;
		1028-0532) CC_MD="Latitude E6230" ;;
		103c-8637) CC_MD="HP EliteBook x360 1030 G4" ;;
	esac
	if [ -z "$CC_MD" ]; then case "$CC_MB,$CC_MI" in Apple*|*,106b-*) CC_MD=$(sysctl -n hw.model 2>/dev/null); CC_MW="a real Mac" ;; esac; fi
	if [ -z "$CC_MD" ]; then
		CC_MD=$(nvram 7C436110-AB2A-4BBB-A880-FE41995C9F82:acer5920g-model 2>/dev/null | LC_ALL=C cut -f2 | LC_ALL=C sed 's/%00.*//' | LC_ALL=C tr -cd 'A-Za-z0-9._-')
		# a disk from one of the laptops above, in another one: its id would be a wrong name
		case "$CC_MI,$CC_MD" in -,*) ;; *,a5920*|*,a8730*|*,dell-xps-15-9550|*,hp-elitebook-x360-1030-g4) CC_MD="" ;; esac
		if [ -n "$CC_MD" ]; then
			CC_MW="our EFI was installed for $CC_MD; its PCI devices say $CC_MI"; CC_MX="/Library/Application Support/Acer5920G/EFI-Installer"
			CC_MX=$({ LC_ALL=C awk -F'|' -v i="$CC_MD" '$1 == i { print $2; exit }' "$CC_MX/LAPTOPS/models.txt"; LC_ALL=C awk -F'\t' -v i="$CC_MD" '$1 == i { print $5; exit }' "$CC_MX/MORE-LAPTOPS/models.txt"; } 2>/dev/null | LC_ALL=C sed -e 's/ *[(/].*//' -e 's/^Acer \(Aspire \)/\1/' | head -n 1)
			[ -z "$CC_MX" ] || CC_MD=$CC_MX
		fi
	fi
	if [ -z "$CC_MD" ]; then case "$CC_MI" in ????-????) CC_MD="${CC_MB:-Laptop} $CC_MI" ;; *) CC_MD="Laptop"; CC_MW="nothing on it says which one" ;; esac; fi
	CC_MN=$(printf '%s' "$CC_MD" | LC_ALL=C tr -c 'A-Za-z0-9.,_-' '-' | LC_ALL=C sed -e 's/--*/-/g' -e 's/^[-.]*//' -e 's/-$//' | LC_ALL=C cut -c1-48); CC_MN=${CC_MN:-Laptop}
	CC_OURS="$CC_OURS $CC_MN-logs-*.zip $CC_MN-perf-*.txt $CC_MN-radio-diag-*.txt $CC_MN-trackpad-*.txt $CC_MN-VacuumTube-logs-*.zip $CC_MN-Touchscreen-logs-*.zip"
	return 0
}
cc_header() {
	{
		echo "collector: $1 $2 (collect-common $CC_VERSION)"
		echo "md5: $(md5 -q "$0" 2>/dev/null || md5sum < "$0" 2>/dev/null | cut -c1-32)"
		echo "system: $(sw_vers -productName 2>/dev/null) $CC_OSV ($(sw_vers -buildVersion 2>/dev/null)), Darwin $(uname -r), $CC_ARCH"
		echo "model: $(sysctl -n hw.model 2>/dev/null)   OpenCore: $(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null | awk '{ print $2 }')"
		echo "machine: ${CC_MD:-not known} (${CC_MW:-})"
		echo "this start: $(cc_kind)"
		echo "started up: $(date -r "$CC_BOOT" 2>/dev/null)   collected: $(date)"
		echo "options: quick=${EFI5920G_LOG_QUICK:-0} other-systems=${EFI5920G_LOG_INCLUDE_OTHER:-1} gui=${EFI5920G_GUI:-0} only=${EFI5920G_LOG_ONLY:-all} user=$(id -u)"
		cc_safe_boot && echo "SAFE MODE: yes (kern.bootargs: $(sysctl -n kern.bootargs 2>/dev/null))"
	} > collector.txt 2>&1
	cc_safe_boot && echo "$CC_SAFE_TEXT" > SAFE-MODE-START.txt
	cc_limit 30 cc_netcounters > network-counters.txt 2>&1
	return 0
}

# cc_privacy: run inside the bundle folder, after everything is copied. Removes typed-key lines, then this machine's
# serials, UUIDs, MLB, ROM, MAC addresses, Wi-Fi network names, paired device names, computer / host / full names,
# network shares and IP addresses from every text file (other-systems/ too). Returns 1 with CC_PF = the first file
# that still holds one: the collector must then make NO zip. A binary file (not a kernel or cache) that holds one is
# removed first and named in privacy.txt.
cc_privacy_run() {
	find . -type d ! -perm -500 -exec chmod u+rwx {} \; 2>/dev/null
	find . -type f ! -perm -400 -exec chmod u+rw {} \; 2>/dev/null
	CC_BTF=$(find . -type f -name '*luetooth*.txt' ! -path './other-systems/*' -print 2>/dev/null | sort)
	CC_SPF=$(find . -type f -name '*system-profiler*.txt' ! -path './other-systems/*' -print 2>/dev/null | sort)
	VOLUMES=${VOLUMES:-/Volumes}; CU=${CU:-$(stat -f%Su /dev/console 2>/dev/null)}
	: >> privacy.txt
	cc_pstage "typed keys and this machine's values"
	find . \( -type p -o -type s -o -type c -o -type b \) -print 2>/dev/null | while IFS= read -r f; do rm -f "$f"; echo "removed (not a plain file): ${f#./}" >> privacy.txt; done
	find . -type f -name 'secure.log*' -print 2>/dev/null | while IFS= read -r f; do rm -f "$f"; echo "removed (sign-in and sudo records): ${f#./}" >> privacy.txt; done
CC_KEYRX='sending key [0-9a-fA-F]+='
CC_KEYN=0
CC_BAD=""
CC_X=$(find . -type f \( -name '*.txt' -o -name '*.log' -o -name '*.log.*' -o -name '*.bz2' -o -name '*.gz' -o -name '*.crash' -o -name '*.panic' -o -name '*.diag' \) -print 2>/dev/null | tee .kf.txt | LC_ALL=C awk 'END { print NR }')
[ -n "$CC_X" ] && [ "$CC_X" = "$(cc_nr .kf.txt)" ] || cc_pbad "listing the logs"
while IFS= read -r f; do
    case "$f" in   # a damaged archive (it fails without writing too) is searched as far as it unpacks
        *.bz2) t="${f%.bz2}"; bzcat "$f" > "$t.kx" 2>/dev/null || { bzcat "$f" > /dev/null 2>&1 && cc_pbad "unpacking" "$f"; } ;;
        *.gz)  t="${f%.gz}";  gzcat "$f" > "$t.kx" 2>/dev/null || { gzcat "$f" > /dev/null 2>&1 && cc_pbad "unpacking" "$f"; } ;;
        *)     t="$f"; LC_ALL=C grep -a -q -E "$CC_KEYRX" "$f" 2>/dev/null || continue; cp "$f" "$t.kx" && cmp -s "$f" "$t.kx" || cc_pbad "removing typed keys" "$f" ;;
    esac
    n=$(LC_ALL=C grep -a -c -E "$CC_KEYRX" "$t.kx" 2>/dev/null); n=${n:-0}
    if [ "$n" -gt 0 ] && [ -z "$CC_BAD" ]; then
        CC_X=$(cc_nr "$t.kx")
        LC_ALL=C grep -a -v -E "$CC_KEYRX" "$t.kx" > "$t" 2>/dev/null
        [ $((${CC_X:-0} - n)) = "$(cc_nr "$t")" ] || cc_pbad "removing typed keys" "$f"
        [ "$t" != "$f" ] && rm -f "$f"
        CC_KEYN=$((CC_KEYN + n))
    fi
    rm -f "$t.kx"
done < .kf.txt
rm -f .kf.txt
echo "typed-key lines removed from the copied logs: $CC_KEYN" | tee -a privacy.txt >> system.txt
printf 'typed-key lines removed from the copied logs: %s\n' "$CC_KEYN" | cat - quick-look.txt > .ql.txt 2>/dev/null && mv .ql.txt quick-look.txt

# ---------------------------------------------------------------- private details out (1530)
# Log pass 10 Dec: the bundle held the SMBIOS serial, the board serial (MLB), the platform UUID, every MAC address and the
# AirPods' name (installer logs, ioreg, system_profiler, nvram, config.plist, OpenCore logs, AspireSMC lines). One pass
# over every copied text file (other-systems/ too), BSD sed / awk / grep only: this machine's own values (ioreg, nvram,
# ifconfig) and the paired Bluetooth devices' names (bluetooth.txt) by value, then every MAC address and every serial /
# UUID / MLB / ROM by its key. Serials and UUIDs keep their last 4 characters ("…1234", to match bundles); MAC
# addresses and device names do not. The rules and values stay in /tmp, never in the bundle.
{ [ -n "${CC_PDP:-}" ] && [ -d "$CC_PDP" ] && [ ! -L "$CC_PDP" ]; } || cc_pdir || return 1
CC_PSED=$CC_PDP/s; CC_PLIT=$CC_PDP/l
# Literal values (this machine's, the networks', the names) are replaced by awk (index(), longest first); only the lines
# awk then marks with a leading \001 (a MAC-like string or a key word) go through the sed rules: BSD sed's regexes on
# every line took 11 s for a 30 MB system.log, awk's one test 1 s.
printf '/^\001/!b\ns/^\001//\n' > "$CC_PSED"; : > "$CC_PLIT"; : > "$CC_PSED.r"; CC_PLN=0; CC_PLM=0
CC_PCW=$CC_PLIT.cw; CC_PWN=0; export CC_PCW; : > "$CC_PCW"
CC_H='[0-9A-Fa-f]'; CC_HH="$CC_H$CC_H?"
cc_plit() {      # cc_plit <value> <replacement> [n] [min length]: replace this literal value everywhere; n = no final check for it
	[ ${#1} -ge "${4:-4}" ] || return 0
	CC_PW=""; case "${3:-}" in *w*) CC_PW=w ;; esac
	CC_PLN=$((CC_PLN + 1))
	printf '%s\t%s\t%s\t%s\n' "${#1}" "$1" "$2" "$CC_PW" >> "$CC_PSED.r"      # longest first, below
	case "${3:-}" in *n*) ;; *) CC_PLM=$((CC_PLM + 1)); if [ -n "$CC_PW" ]; then printf '\002%s\n' "$1"; else printf '%s\n' "$1"; fi >> "$CC_PLIT" ;; esac
}
cc_last4() { echo "$1" | sed 's/.*\(....\)$/\1/'; }
CC_PSER=$(ioreg -rd1 -c IOPlatformExpertDevice 2>/dev/null | sed -n 's/.*"IOPlatformSerialNumber" = "\([^"]*\)".*/\1/p' | head -n 1)
CC_PUID=$(ioreg -rd1 -c IOPlatformExpertDevice 2>/dev/null | sed -n 's/.*"IOPlatformUUID" = "\([^"]*\)".*/\1/p' | head -n 1)
CC_PMLB=$(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:MLB 2>/dev/null | LC_ALL=C cut -f2- | sed 's/%00//g')
echo "$CC_PMLB" | grep -q -E '^[A-Za-z0-9]{8,}$' || CC_PMLB=""
for v in "$CC_PSER" "$CC_PMLB" "$CC_PUID" "$(echo "$CC_PUID" | tr A-F a-f)" "$(echo "$CC_PUID" | tr -d -)"; do
	[ -n "$v" ] && cc_plit "$v" "…$(cc_last4 "$v")"
done
for m in $(ifconfig -a 2>/dev/null | awk '$1 == "ether" || $1 == "lladdr" { print $2 }' | sort -u); do
	h=$(echo "$m" | awk -F: 'NF == 6 { for (i = 1; i <= 6; i++) printf "%s", (length($i) < 2 ? "0" $i : $i); print "" }')
	[ ${#h} = 12 ] || continue
	cc_plit "$h" REDACTED; cc_plit "$(echo "$h" | tr a-f A-F)" REDACTED
	b=$(echo "$h" | xxd -r -p 2>/dev/null | openssl base64 2>/dev/null)      # as config.plist's ROM <data>
	[ ${#b} = 8 ] && cc_plit "$b" REDACTED
done
# collect-common: serials / UUIDs / UDIDs named in the copied reports, and the local users' home folders
LC_ALL=C grep -r -h -a -E '^ *(Serial Number[^:]*|[A-Za-z ]*UUID|[A-Za-z ]*UDID): ' . 2>/dev/null |
	sed 's/^[^:]*: *//; s/[[:space:]]*$//' | grep -E '^[A-Za-z0-9._-]{8,}$' | sort -u > "$CC_PLIT.v"
LC_ALL=C grep -r -h -a -i 'serial[^"=]*"[ ]*=[ ]*"[^"]' . 2>/dev/null | LC_ALL=C awk "$CC_HAWK"'{ l = $0
	while (match(l, SK)) { l = substr(l, RSTART + RLENGTH); if (substr(l, 1, 1) != "\"") continue
		v = substr(l, 2); i = sq(v); if (!i) break; v = substr(v, 1, i - 1); gsub(/^[ \t]+|[ \t]+$/, "", v)
		if (v !~ /^[A-Za-z0-9._-]+$/ || length(v) < 8 || !(v ~ /[0-9]/ && (v ~ /[A-Za-z]/ || length(v) > 9))) continue
		n = 0; s = ""; for (i = 1; i <= length(v); i++) if (!index(s, substr(v, i, 1))) { s = s substr(v, i, 1); n++ }
		if (n > 3 && !D[v]++) print v } }' >> "$CC_PLIT.v" 2>/dev/null
{ LC_ALL=C grep -r -h -a -E '"(USB Vendor Name|kUSBVendorString)"[ ]*=[ ]*"[A-Za-z0-9]' . 2>/dev/null | LC_ALL=C awk '{ l = $0
	while (match(l, /"(USB Vendor Name|kUSBVendorString)"[ ]*=[ ]*"[^"]*"/)) { v = substr(l, RSTART, RLENGTH - 1); l = substr(l, RSTART + RLENGTH); sub(/.*"/, "", v); print v } }'
  LC_ALL=C grep -r -h -a -E '^ *Manufacturer: *[A-Za-z0-9]+ *$' . 2>/dev/null | LC_ALL=C sed 's/^ *Manufacturer: *//; s/ *$//'
} | LC_ALL=C awk 'length($0) >= 12 && $0 ~ /^[A-Za-z0-9]+$/ && $0 ~ /[0-9].*[0-9].*[0-9]/ && !D[$0]++' >> "$CC_PLIT.v" 2>/dev/null
# cp15c: a maker's placeholder (0123456789ABCDEF, 1234567890) is no value to search for: binary files that hold a table of hex digits would go
LC_ALL=C awk '{ v = toupper($0); if (!index("0123456789ABCDEF0123456789ABCDEF", v) && !index("12345678901234567890", v)) print }' "$CC_PLIT.v" > "$CC_PLIT.w" && mv -f "$CC_PLIT.w" "$CC_PLIT.v" || cc_pbad "listing the serial numbers"
while IFS= read -r v; do cc_plit "$v" "…$(cc_last4 "$v")"; done < "$CC_PLIT.v"
rm -f "$CC_PLIT.v"
cc_unames
cc_pstage "device and network names"
# names of paired devices: a system_profiler heading right above an "Address:" line, DeviceCache "Name = ", PodsState name
CC_APO=$(printf '\342\200\231')
{
	awk 'p != "" && /^ *Address: / { print p } { p = "" } /^  +[^ ].*:$/ { p = $0; sub(/^ +/, "", p); sub(/:$/, "", p) }' $CC_BTF $CC_SPF /dev/null 2>/dev/null
	sed -n 's/^ *Name = "\{0,1\}\([^"]*\)"\{0,1\};$/\1/p' $CC_BTF /dev/null 2>/dev/null
	sed -n 's/^name: \(.*\)  model: .*/\1/p' $CC_BTF /dev/null 2>/dev/null
	# 1530b: the other systems' own paired devices (their Bluetooth preferences, and any Bluetooth output copied from them)
	for bp in "$VOLUMES"/*/Library/Preferences/com.apple.Bluetooth.plist; do
		[ -f "$bp" ] && defaults read "${bp%.plist}" DeviceCache 2>/dev/null | sed -n 's/^ *Name = "\{0,1\}\([^"]*\)"\{0,1\};$/\1/p'
	done
	for bf in other-systems/*/*luetooth*.txt; do
		[ -f "$bf" ] || continue
		awk 'p != "" && /^ *Address: / { print p } { p = "" } /^  +[^ ].*:$/ { p = $0; sub(/^ +/, "", p); sub(/:$/, "", p) }' "$bf"
		sed -n 's/^ *Name = "\{0,1\}\([^"]*\)"\{0,1\};$/\1/p' "$bf"
	done
} | sort -u > "$CC_PLIT.n"
while IFS= read -r n; do
	case "$n" in ''|'Hardware Settings'|AirPods|'AirPods Pro'|'AirPods Max'|*'(name removed)'*) continue ;; esac
	echo "$n" | grep -q -E '^[A-Za-z]+$' && continue      # MacBook, iPhone: a model, not a name (and in every log)
	case "$n" in *'AirPods Pro'*) r="AirPods Pro (name removed)" ;; *'AirPods Max'*) r="AirPods Max (name removed)" ;;
		*AirPods*) r="AirPods (name removed)" ;; *) r="(device name removed)" ;; esac
	cc_plit "$n" "$r" nw
	d=$(printf '%s\n' "$n" | sed 's/\\\\U2019/@CC_APO@/g; s/\\U2019/@CC_APO@/g' | sed "s/@CC_APO@/$CC_APO/g")
	[ "$d" != "$n" ] && cc_plit "$d" "$r" nw
done < "$CC_PLIT.n"
rm -f "$CC_PLIT.n"
# 1530b: Wi-Fi network names, numbered "Wi-Fi network 1, 2..." in this bundle: the known-network lists (this system's and
# the other systems' airport preferences: KnownNetworks / RememberedNetworks / 10.4-10.5 layout, SSIDString, SSID_STR,
# SSID <data>), networksetup's preferred list, airport -I, and every network named in the copied text (SSID: x,
# SSID 'x', ssid=x, "IO80211SSID" = "x", a system_profiler network heading). Also as hex and base64 (<data>).
cc_ssid_of() {      # stdin: text -> one SSID per line (BSD sed BRE: no \|)
	LC_ALL=C sed -n -e "s/.* SSID '\([^']*\)'.*/\1/p" -e 's/.*[^Bb]ssid=\([^,]*\),.*/\1/p' -e 's/^ *SSID: \(.*\)$/\1/p' \
		-e 's/.*[^B]SSID: \(.*\)$/\1/p' -e 's/.*"IO80211SSID" = "\([^"]*\)".*/\1/p' \
		-e 's/^ *"\{0,1\}SSIDString"\{0,1\} = "\{0,1\}\([^"]*[^";]\)"\{0,1\};$/\1/p' \
		-e 's/^ *"\{0,1\}SSID_STR"\{0,1\} = "\{0,1\}\([^"]*[^";]\)"\{0,1\};$/\1/p' \
		-e 's/^ *\(Current \)\{0,1\}Network Name: *\(..*\)$/\2/p'
}
cc_unhex() { tr -d ' ' | while IFS= read -r x; do [ -n "$x" ] && echo "$x" | xxd -r -p 2>/dev/null && echo; done; }
{
	for ap in "$VOLUMES"/*/Library/Preferences/SystemConfiguration/com.apple.airport.preferences.plist; do
		[ -f "$ap" ] || continue
		defaults read "${ap%.plist}" 2>/dev/null > "$CC_PLIT.a"
		cc_ssid_of < "$CC_PLIT.a"
		LC_ALL=C sed -n 's/^ *"\{0,1\}SSID"\{0,1\} = <\([0-9a-fA-F ]*\)>;$/\1/p' "$CC_PLIT.a" | cc_unhex
		LC_ALL=C sed -n 's/^ *"\{0,1\}wifi\.ssid\.<\{0,1\}\([0-9a-fA-F ]*\)>\{0,1\}"\{0,1\} = .*/\1/p' "$CC_PLIT.a" | cc_unhex
	done
	for e in $(networksetup -listallhardwareports 2>/dev/null | awk '/^Hardware Port: (Wi-Fi|AirPort)/ { w = 1; next } w && /^Device:/ { print $2; w = 0 }'); do
		networksetup -listpreferredwirelessnetworks "$e" 2>/dev/null | sed -n 's/^	\{1,\}//p'
	done
	/System/Library/PrivateFrameworks/Apple80211.framework/Versions/Current/Resources/airport -I 2>/dev/null | cc_ssid_of
	awk 'w && /^ +PHY Mode:/ { print w } { w = "" } /^  +[^ ].*:$/ { w = $0; sub(/^ +/, "", w); sub(/:$/, "", w) }' $CC_SPF /dev/null 2>/dev/null
	LC_ALL=C grep -r -h -a -E "SSID|ssid=|Network Name" . 2>/dev/null | cc_ssid_of
} | LC_ALL=C sed 's/^ *//; s/ *$//' | sort -u > "$CC_PLIT.s"
rm -f "$CC_PLIT.a"
CC_SN=0
while IFS= read -r w; do
	case "$w" in ''|unavailable|REDACTED|'(null)'|*'Wi-Fi network '*) continue ;; esac
	[ ${#w} -ge 3 ] || continue
	CC_SN=$((CC_SN + 1)); r="Wi-Fi network $CC_SN"
	cc_plit "$w" "$r" w 3
	x=$(printf '%s' "$w" | xxd -p 2>/dev/null | tr -d '\n')
	cc_plit "$x" "$r" n; cc_plit "$(echo "$x" | tr a-f A-F)" "$r" n
	cc_plit "$(echo "$x" | sed 's/\(........\)/\1 /g; s/ $//')" "$r" n      # defaults' <4d795769 6669> form
	cc_plit "$(printf '%s' "$w" | openssl base64 2>/dev/null | tr -d '\n')" "$r" n 8
done < "$CC_PLIT.s"
rm -f "$CC_PLIT.s"
# 1530b: the computer name, the local host name (X.local and X, the host field of every syslog line) and the console
# user's full name become "This Laptop" (3 characters or more)
CC_PCN=$(scutil --get ComputerName 2>/dev/null); CC_PLH=$(scutil --get LocalHostName 2>/dev/null)
# (the host name as one word, This-Laptop, so a syslog line keeps its fields)
case "$CC_PCN" in Mac|iMac|MacBook|"MacBook Pro"|"MacBook Air"|"Mac mini"|"Mac Pro"|Macintosh|Hackintosh|Laptop) ;; *) cc_plit "$CC_PCN" "This Laptop" w 3 ;; esac
case "$CC_PLH" in Mac|iMac|MacBook|MacBook-Pro|MacBook-Air|Mac-mini|Mac-Pro|Macintosh|Hackintosh|Laptop) CC_PLH="" ;; esac
[ ${#CC_PLH} -ge 3 ] && { cc_plit "$CC_PLH.local" "This-Laptop.local" w 3; cc_plit "$CC_PLH" "This-Laptop" w 3; }
# 1530 (log pass C): a mounted network volume is named after the share (here the user's name): its mount point goes
mount 2>/dev/null | sed -n -E 's#^.* on /Volumes/(.*) \((smbfs|afpfs|nfs|webdav|cifs)[,)].*#\1#p' > "$CC_PLIT.m"
while IFS= read -r v; do [ -n "$v" ] && cc_plit "/Volumes/$v" "/Volumes/(network share)" "" 3; done < "$CC_PLIT.m"     # no pipe: cc_plit counts
rm -f "$CC_PLIT.m"
for h in "$(hostname 2>/dev/null)" "$(hostname -s 2>/dev/null)" "$(echo "$CC_PLH" | tr 'A-Z' 'a-z')"; do
	case "$h" in ""|localhost|localhost.*|[Mm]ac|[Mm]ac.*|i[Mm]ac|i[Mm]ac.*|[Mm]acintosh|[Mm]acintosh.*|[Hh]ackintosh|[Hh]ackintosh.*|[Ll]aptop|[Ll]aptop.*|[Mm]ac[Bb]ook-[Pp]ro*) continue ;; esac
	cc_plit "$h" "This-Laptop" w
done
sort -rn "$CC_PSED.r" 2>/dev/null | LC_ALL=C cut -f2- > "$CC_PLIT.l"; rm -f "$CC_PSED.r"
CC_PLITS="$CC_PLIT.l"; export CC_PLITS
cat >> "$CC_PSED" <<'PRIV'
s/([0-9A-Fa-f]{1,2}:){5,7}[0-9A-Fa-f]{1,2}/REDACTED/g
s/([0-9A-Fa-f]{2}-){5,7}[0-9A-Fa-f]{2}/REDACTED/g
s/("(IOMACAddress|local-mac-address|mac-address|BluetoothDeviceAddressData|BluetoothDeviceAddress|serial-number|SystemSerialNumber|system-id|platform-uuid|SystemUUID|MLB|ROM|board-serial|BoardSerialNumber)" = <)[^>]*>/\1REDACTED>/g
s/("(IOPlatformSerialNumber|IOPlatformUUID|SystemSerialNumber|SystemUUID|MLB|BoardSerialNumber|board-serial|platform-uuid)" = ")[^"]*([^"]{4})"/\1…\3"/g
s/((Serial Number[^:]*|Hardware UUID|Platform UUID|MLB|SystemUUID): +)[^ ]*([^ ]{4})[[:space:]]*$/\1…\3/
s/(Setting (HW_)?(SSN|MLB|system-id|SystemSerialNumber|SystemUUID) )[^ ]*([^ ]{4})/\1…\4/g
s/((^|[ ,(])(serial|board|UUID) )(…)?[0-9A-Z-]{4,}([0-9A-Z]{4})/\1…\5/g
s/(:(ROM|MLB|SSN|SystemSerialNumber|system-id|SystemUUID|HW_ROM|HW_MLB|HW_SSN)[[:cntrl:]]).*/\1REDACTED/
s/((^|;)name=)[^;]*/\1(name removed)/g
s/^(name: ).*(  model: )/\1(name removed)\2/
s#(smb|afp|nfs|cifs|webdav)://[^[:space:]"'<>]*#//(network share)#g
s#//[^/[:space:]"'<>@]+@[^/[:space:]"'<>]+(/[^[:space:]"'<>]*)?#//(network share)#g
s#[^[:space:]/"'<>@;]+\._[A-Za-z0-9-]+\._(tcp|udp)\.local\.?#(network device)#g
\#rejecting invalid page .* in file "/(Applications|Developer|Library|Network|System|Users|Volumes|bin|cores|opt|private|sbin|usr)/[ -~]*" \(cs_mtime#!s#(rejecting invalid page .* in file ").*/([ -.0-~]*" \(cs_mtime)#\1(damaged path)/\2#
\#rejecting invalid page .* in file "(/(Applications|Developer|Library|Network|System|Users|Volumes|bin|cores|opt|private|sbin|usr)|\(damaged path\))/[ -~]*" \(cs_mtime#!s#(rejecting invalid page .* in file ").*(" \(cs_mtime)#\1(damaged path)\2#
\#rejecting invalid page .* in file .*" \(cs_mtime#!s#(rejecting invalid page .* in file ).*#\1(cut short)#
s#^//.* on (.*) \((smbfs|afpfs|nfs|webdav|cifs)([,)])#//(network share) on \1 (\2\3#
PRIV
# cp13 (F1): the values and rules must all be there, and /tmp must have room for more
dd if=/dev/zero of="$CC_PDP/z" bs=1024 count=64 2>/dev/null; [ "$(wc -c < "$CC_PDP/z" 2>/dev/null | tr -d ' ')" = 65536 ] || cc_pbad "writing to /tmp"; rm -f "$CC_PDP/z"
CC_X=$(cc_nr "$CC_PLITS"); CC_B=$(cc_nr "$CC_PLIT"); [ "${CC_X:-0}" -ge "$CC_PLN" ] && [ "${CC_B:-0}" -ge "$CC_PLM" ] && [ "$(cc_nr "$CC_PCW")" = "$CC_PWN" ] || cc_pbad "listing this machine's values"
case "$(LC_ALL=C sed -n '1p' "$CC_PSED" 2>/dev/null)$(LC_ALL=C sed -n '$p' "$CC_PSED" 2>/dev/null)" in '/^'?'/!b'*'on \1 (\2\3#') ;; *) cc_pbad "writing the rules" ;; esac
# config.plist / nvram.plist: the value on the line after <key>MLB</key>, <key>SystemSerialNumber</key>, <key>ROM</key>...
# (awk); then the mark for sed
# (a <data> block over several lines: each line inside it). 1530b: IP addresses -> first part + .x.x.x / :x:x:x; kept:
# 127.0.0.1, 0.0.0.0, ::1, fe80 link-local, versions (after "version" or a bundle id), longer dotted strings, parts over 255
# One awk for every file (ENVIRON["CC_PFILES"] = the list; each <file>.t in, <file>.a out), one sed for every marked line of
# every file (they go to ENVIRON["CC_PCOMB"], a line \001\002\001 holds their place in <file>.a), one awk to put them back
# (<file>.px): awk compiles its patterns and BSD sed its rules in about 0.1 s each, so not once per file (343 files).
CC_PMACF='function mac(l) {
		if (index(l, ":") && l ~ /[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f]/) return 1
		return index(l, "-") && l ~ /[0-9A-Fa-f][0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]/
	}'
CC_PAWK="$CC_HAWK$CC_PMACF
"'function trg(l) {      # 1 = a line for the sed rules. Short patterns, each behind a plain search: see cp26a
		if (index(l, "erial") || index(l, "UUID") || index(l, "uuid") || index(l, "MLB") || index(l, "ROM") || index(l, "SSN") || index(l, "system-id")) return 1
		if (index(l, "name=") || index(l, "name: ") == 1 || index(l, "board ") || index(l, "rejecting invalid page") || index(l, "_tcp.local") || index(l, "_udp.local")) return 1
		if (index(l, "ddress") && l ~ /ddress[A-Za-z]*" = </) return 1
		if (index(l, "//") && (l ~ /(smb|afp|nfs|cifs|webdav):\/\// || l ~ /\/\/[^\/ @]+@/)) return 1
		if (index(l, " (") && l ~ / \((smbfs|afpfs|nfs|webdav|cifs)[,)]/) return 1
		return mac(l)
	}
	function cn(s,   o, k) {      # another computer, phone, mouse or disk that has a name of a person: "Annas-MacBook-Pro", "Anna\342\200\231s iPhone"
		o = ""
		while (match(s, /[A-Za-z]+((s-|S-|\047s |\342\200\231s |\\+[Uu]2019s |\\M-b\\M\^@\\M\^Ys |\\342\\200\\231s )(MacBook|macbook|MACBOOK|iMac|imac|IMAC|Mac[ -]|iPhone|iPad|iPod|iBook|PowerBook|powerbook|Apple Watch|AirPods|Laptop|laptop|PC|Aspire|ASPIRE|Acer|ACER|Dell|DELL|XPS|Latitude|LATITUDE|Computer|computer)|(\047s |\342\200\231s |\\+[Uu]2019s |\\M-b\\M\^@\\M\^Ys |\\342\\200\\231s )(Mouse|mouse|Keyboard|keyboard|Trackpad|trackpad|Magic|Power Mac|Time Capsule|AirPort|HD|Disk|disk|Drive|drive|Backup|USB|Public Folder))/)) {
			k = substr(s, RSTART, RLENGTH); o = o substr(s, 1, RSTART - 1); s = substr(s, RSTART + RLENGTH)
			if (k !~ /^(user[0-9]|other[0-9]|someone|Apple|This|That|Its|It.s|it.s|the.s|this|macOS|[Mm]ac.s|Acer.s|Dell.s|[Ll]aptop|[Cc]omputer|[Ss]ystem|[Uu]ser.s|driver|SMBIOS|SSDT|DSDT|kext|patche)/ && (k ~ /^[A-Z]/ || k !~ /(mouse|keyboard|trackpad|computer|disk|drive|\047s laptop)$/)) { match(k, /(s-|S-|\047s |\342\200\231s |\\+[Uu]2019s |\\M-b\\M\^@\\M\^Ys |\\342\\200\\231s )/); k = "someone" substr(k, RSTART) }
			o = o k }
		return o s
	}
	function v4(s,   o, pre, k, a, i, ok) {
		o = ""
		while (match(s, /[0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*/)) {
			pre = substr(s, 1, RSTART - 1); k = substr(s, RSTART, RLENGTH); s = substr(s, RSTART + RLENGTH)
			split(k, a, "."); ok = 1
			for (i = 1; i <= 4; i++) if (length(a[i]) > 3 || a[i] + 0 > 255) ok = 0
			if (pre ~ /[0-9A-Za-z_.]$/ || s ~ /^[0-9A-Za-z_]/ || s ~ /^\.[0-9]/) ok = 0
			if (pre ~ /(kernel\[0\]: |[Cc]ontroller |[Dd]river |[Ff]irmware |[Ff][Ww] |[Ff][Ww]=)$/) ok = 0      # Broadcom wl: 5.10.131.36
			if (pre ~ /[Vv]ersion[ :=]*[(]?$/ || pre ~ /[A-Za-z][A-Za-z0-9_-]*\.[A-Za-z][A-Za-z0-9_.-]*[ \t]*[(]?$/) ok = 0
			# 1530 pass E (E10): our apps print 4-part versions ("Install Acer EFI 2.9.9.17 - Install" became "2.x.x.x")
			if (pre ~ /(Install Acer EFI|USB Installer Maker|Collect Logs|AspireSMC|Acer5920GMonitor|SMC5920G|UVC5920G|VoodooPS2[A-Za-z]*|VoodooHDA[A-Za-z-]*|OpenCore|Lilu|VirtualSMC|AppleALC|WhateverGreen) v?$/) ok = 0
			if (k == "127.0.0.1" || k == "0.0.0.0") ok = 0
			o = o pre (ok ? a[1] ".x.x.x" : k)
		}
		return o s
	}
	function v6(s,   o, pre, k, g, n, i, ok, c) {
		o = ""
		while (match(s, /[0-9A-Fa-f:]*::[0-9A-Fa-f:]*|[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+/)) {
			pre = substr(s, 1, RSTART - 1); k = substr(s, RSTART, RLENGTH); s = substr(s, RSTART + RLENGTH)
			n = split(k, g, ":"); ok = 1; c = 0
			for (i = 1; i <= n; i++) { if (length(g[i]) > 4) ok = 0; if (g[i] != "") c++ }
			if (c < 2 || k !~ /[0-9]/ || tolower(k) ~ /^fe80:/ || pre ~ /[0-9A-Za-z_.:]$/ || s ~ /^[0-9A-Za-z_.:]/) ok = 0
			o = o pre (ok ? g[1] ":x:x:x" : k)
		}
		return o s
	}
	function lit(l,   i, j, o, v) {
		for (i = 1; i <= nl; i++) {
			v = LV[i]; if (!index(l, v)) continue
			o = ""; while ((j = index(l, v)) > 0) {
				if ((LA[i] && (j > 1 ? substr(l, j - 1, 1) : substr(o, length(o), 1)) ~ /[A-Za-z0-9]/) || (LZ[i] && substr(l, j + length(v), 1) ~ /[A-Za-z0-9]/)) { o = o substr(l, 1, j); l = substr(l, j + 1); continue }
				o = o substr(l, 1, j - 1) LR[i]; l = substr(l, j + length(v)) }
			l = o l
		}
		return l
	}
	# cp49a: a name that is also an everyday word (mark, max, admin) goes only where a name stands: L = the text before it, R = the text after it
	function wctx(L, R) {
		if (L ~ /((context values set|principal name|[Pp]assword|publickey|\/pam|hostbased|gssapi-with-mic|authentication error|home directory|autologin|[Ss]ession [0-9]+) for|login by|(User not found|[Ii]nvalid username|failures for username:|user record for|(Created|Got) principal:)) ["\047]?$/) return 1
		if (L ~ /(reboot|rebooted|shutdown|halt|halted|sleep|powered off) by ["\047]?$/ && R !~ /^ [a-z]/) return 1
		if (R ~ /^["\047]? ?\((\/Users\/|(uid|UID)[ =]?[0-9])/ || (L ~ /( for|[Uu]ser|[Cc]redential) $/ && R ~ /^ \([0-9][0-9][0-9]+\)/)) return 1
		if (L ~ /([Gg]ot|[Uu]nknown|[Ii]nvalid|[Ii]llegal|[Aa]utologin|authenticated|authenticated as|authenticate|authenticating|authentication for|[Ll]ogin for|for|from|as|[Cc]onsole|[Cc]reating|[Ss]witch to) r?user:? ["\047\[<]?$/) return 1
		if (L ~ /(^|[^A-Za-z])([Uu]ser|USER|[Uu]ser ?[Nn]ame|[A-Za-z]+User(Name)?|USERNAME|SUDO_USER|LOGNAME|[Ll]ogin|UserName|shortUsername|[a-zA-Z]*UserNameKey)\\?["\047]? *(:|=|=>) *[(]?\\?["\047\[<]?$/) return 1
		if (L ~ /[Uu]ser ["\047\[]$/ && R ~ /^["\047\]]/) return 1
		if (L ~ /(^|[^A-Za-z])[Uu]ser $/ && R ~ /^( \((uid )?[0-9]|, uid| from [0-9a-f]+[.:]| by \(uid| logged | is not | not )/) return 1
		if (L ~ /(^|[^A-Za-z])[Uu]ser $/ && L !~ /[Pp]er [Uu]ser $/ && R ~ /^[.,;]?[ \r]*$/) return 1
		if (L ~ /(create|add|delete|remove|make)_user $/ || (L ~ /(create|add|delete|remove|make)_user ([^ ]+ )+$/ && R ~ /^[ \r]*$/)) return 1      # create_user NAME HOST NAME
		if (R ~ /^ : (TTY=|PWD=|HOST=|no tty|command not allowed|user NOT|[0-9]+ incorrect|a password is|sorry|problem|unable|\(command)/) return 1
		if (R ~ /^ to [A-Za-z0-9._-]+ on \/dev\/tty/ || (L ~ / to $/ && R ~ /^ on \/dev\/tty/) || (L ~ /started by $/ && R ~ /^, uid/) || (L ~ /mounted by $/ && R ~ /^\)/) || (L ~ /completed: record "$/ && R ~ /^"/)) return 1
		if (L ~ /^ *Name : $/ && R ~ /^ *$/) return 1
		if (L ~ /^ *$/ && (R ~ /^ +(console|tty[a-z]*[0-9]*|s[0-9][0-9][0-9]) +([A-Z0-9]|-)/ || R ~ /^ +[0-9]+ +[0-9]+[.,][0-9]+ +[0-9]+[.,][0-9]+ /)) return 1
		if (L ~ /^ *[-dlbcpsw][-rwxsStTl]+[@+.]? *[0-9]+ +$/ && R ~ /^ +[A-Za-z_0-9.\\-]+ +(-|[a-z,]+)? *[0-9]/) return 1
		if (R ~ /^  +(staff|admin|wheel|everyone)( |$)/ || R ~ /^:(staff|admin|wheel)([^A-Za-z]|$)/ || (L ~ / user:$/ && R ~ /^ (allow|deny|inherited) /)) return 1
		if (L ~ /[^ ] +[0-9]+ +$/ && R ~ /^ +(cwd|txt|twd|rtd|mem|[0-9]+[a-zA-Z]*) +(DIR|REG|CHR|BLK|FIFO|LINK|unix|IPv[46]|PIPE|KQUEUE|PSXSHM|PSXSEM|systm|[0-9a-fx]+) /) return 1
		if (R ~ /^\)/ && L ~ /((^|[^0-9])50[0-9] ?|uid[ =][0-9]+ ?|user[0-9]+ )\($/) return 1
		if (L ~ /(^|[^A-Za-z])([Uu]sers|tabs)(\/|\\+\/?|%2[Ff])$/ || L ~ /(^|[-_:])Users[-_:]$/ || (L ~ /(^|[^A-Za-z0-9])~$/ && R ~ /^\//)) return 1
		if (L ~ /[A-Za-z0-9_-]:[^ ]* $/ && R ~ /^[$] ?/) return 1
		if (L !~ /[A-Za-z0-9][._-]$/ && R ~ /^@[A-Za-z]/) return 1
		if ((L ~ /\($/ && R ~ /^\) (CMD|MAIL|ORPHAN|RELOAD|LIST|BEGIN|END|REPLACE|DELETE|login)/) || L ~ /\) (LIST|BEGIN EDIT|END EDIT|REPLACE|DELETE) \($/) return 1
		if ((L ~ /(from|to|uid)=<$/ && R ~ /^>/) || (L ~ /"Login $/ && R ~ /^"/) || (L ~ /> \[$/ && R ~ /^\] /) || (L ~ /sshd: $/ && R ~ /^(@| \[|$)/)) return 1
		if (R ~ /^\047s password/ || R ~ /^(\047|\342\200\231)s Public Folder/ || R ~ /^,[0-9A-F]+-[0-9A-F]+-[0-9A-F]+-[0-9A-F]+-/) return 1
		if (L ~ /^[ \t]*(<key>[A-Za-z]*([Uu]ser|[Uu]ser[Nn]ame|[Oo]wner)<\/key>[ \t]*)?<string>$/ && R ~ /^<\/string>/ && (L ~ /<key>/ || p ~ /<key>[A-Za-z]*([Uu]ser|[Uu]ser[Nn]ame|[Oo]wner)<\/key>[ \t\r]*$/)) return 1
		return 0
	}
	function wn(s, v, r,   o, j, L, R) {
		o = ""
		while ((j = index(s, v)) > 0) {
			L = o substr(s, 1, j - 1); R = substr(s, j + length(v))
			if ((L !~ /[A-Za-z0-9]$/ || L ~ /%2[Ff]$/) && R !~ /^[A-Za-z0-9]/ && wctx(L, R)) { o = L r; s = R; continue }
			o = L substr(v, 1, 1); s = substr(s, j + 1)
		}
		return o s
	}
	function hom(l,   o, k) {      # a home folder of someone who is not in the list
		o = ""
		while (match(l, /\/Users\/[A-Za-z0-9._-]+/)) { k = substr(l, RSTART + 7, RLENGTH - 7); o = o substr(l, 1, RSTART + 6)
			o = o ((k ~ /^(Shared|Guest|Deleted|other|(user|other)[0-9]+)([^A-Za-z0-9].*)?$/ || k ~ /^[.]/) ? k : "other")
			l = substr(l, RSTART + RLENGTH) }
		return o l
	}
	function hst(l,   h, z) {      # the computer in a system.log line, and where a line says it: an older name of this laptop, or another one
		if (index(l, "etting hostname to \"") && l !~ /ostname to "(localhost|This-Laptop)/) sub(/ostname to "[^"]*"/, "ostname to \"Other-Laptop\"", l)
		if (l ~ /^Host Name: +[^ ]/ && l !~ /^Host Name: +(localhost|This-Laptop)/) return "Host Name:      Other-Laptop"
		if (!match(l, /^[A-Z][a-z][a-z] [ 0-9][0-9] [0-9][0-9]:[0-9][0-9]:[0-9][0-9] [^ ]+ /)) return l
		h = substr(l, 17, RLENGTH - 17); z = substr(l, RLENGTH + 1)
		if (h ~ /^(localhost|This-Laptop|[Mm]ac|i[Mm]ac|[Mm]ac[Bb]ook.*|[Mm]ac-.*|[Mm]acintosh.*|[Ll]aptop|[0-9]+|[^A-Za-z0-9]*)$/ || h ~ /[]:[]/ || z !~ /^([^ ]+\[[0-9]+\]|kernel:)/) return l
		return substr(l, 1, 16) "Other-Laptop " z
	}
	function eml(s,   o, k) {      # mail addresses (Apple IDs)
		o = ""
		while (match(s, /[A-Za-z0-9._%+-]+@[A-Za-z][A-Za-z0-9-]*(\.[A-Za-z0-9-]+)*\.[A-Za-z][A-Za-z]+/)) { k = substr(s, RSTART, RLENGTH); o = o substr(s, 1, RSTART - 1)
			s = substr(s, RSTART + RLENGTH); o = o ((k ~ /\.(png|jpg|gif|icns|tiff|pdf|plist|kext|dylib|local)$/) ? k : "(mail address)") }
		return o s
	}
	function one(l,   v, r, k, o, s, g, i, j) {
		if (nl && (ln in H)) l = lit(l)
		for (i = 1; i <= nw; i++) if (index(l, WN[i])) l = wn(l, WN[i], WR[i])
		l = hst(l); if (index(l, "/Users/")) l = hom(l)
		if (index(l, "@")) l = eml(l)
		if (index(l, "ff:fe")) gsub(/[0-9A-Fa-f]+:[0-9A-Fa-f]*ff:fe[0-9A-Fa-f][0-9A-Fa-f]:[0-9A-Fa-f]+/, "REDACTED", l)      # an address made from the hardware address
		if (index(l, "AirPort: Link ")) sub(/".*" - [0-9A-Fa-f]+ - /, "\"(network)\" - REDACTED - ", l)
		if (index(l, "s-") || index(l, "S-") || index(l, "\047s ") || index(l, "\342\200\231s ") || index(l, "2019s ") || index(l, "\\M^Ys ") || index(l, "\\231s ")) l = cn(l)
		if (hs || l ~ HP) l = hid(l)
		if (l ~ SL) l = ser(l)
		if (index(l, "oc") || index(l, "oord") || index(l, "itude")) l = geo(l)
		if (l ~ /[0-9]\.[0-9][0-9]*\.[0-9][0-9]*\.[0-9]/) l = v4(l)
		if (index(l, "::") || l ~ /[0-9A-Fa-f]:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]+:[0-9A-Fa-f]/) l = v6(l)
		if (d && l ~ /<\/data>/) d = 0
		if (d) { sub(/[^ \t].*/, "REDACTED", l); return l }
		k = index(p, "<key>") && (p ~ /<key>[^<]*(MLB|[Ss]erial([ _-]?[Nn]um(ber)?)?([Ss]tring)?|SystemSerialNumber|SystemUUID|SmUUID|ROM|BoardSerialNumber|ChassisSerialNumber|system-id|SSN)<\/key>[ \t\r]*$/)
		if (k && l ~ /^[ \t]*<data>[ \t]*$/) d = 1
		if (k && l ~ /^[ \t]*<(string|data|integer)>/ && match(l, />[^<]*</)) {
			v = substr(l, RSTART + 1, RLENGTH - 2); r = (p ~ /ROM|system-id/ || length(v) < 8) ? "REDACTED" : "…" substr(v, length(v) - 3)
			l = substr(l, 1, RSTART) r substr(l, RSTART + RLENGTH - 1) }
		if (index(l, "<key>") && l ~ /<key>[^<]*(MLB|[Ss]erial([ _-]?[Nn]um(ber)?)?([Ss]tring)?|SystemSerialNumber|SystemUUID|SmUUID|ROM|BoardSerialNumber|ChassisSerialNumber|system-id|SSN)<\/key>[ \t]*<(string|data)>[^<]/) {
			o = ""; s = l
			while (match(s, /<key>[^<]*(MLB|[Ss]erial([ _-]?[Nn]um(ber)?)?([Ss]tring)?|SystemSerialNumber|SystemUUID|SmUUID|ROM|BoardSerialNumber|ChassisSerialNumber|system-id|SSN)<\/key>[ \t]*<(string|data)>[^<]*</)) {
				g = substr(s, RSTART, RLENGTH); i = index(g, "</key>"); j = i + 5 + index(substr(g, i + 6), ">")
				v = substr(g, j + 1, length(g) - j - 1)
				r = (g ~ /ROM|system-id/ || length(v) < 8) ? "REDACTED" : "\342\200\246" substr(v, length(v) - 3)
				o = o substr(s, 1, RSTART - 1) substr(g, 1, j) r "<"; s = substr(s, RSTART + RLENGTH)
			}
			l = o s
		}
		p = l
		return trg(l) ? "\001" l : l
	}
	BEGIN { while ((getline x < ENVIRON["CC_PCW"]) > 0) { split(x, q, "\t"); WN[++nw] = q[1]; WR[nw] = q[2] }
		while ((getline x < ENVIRON["CC_PLITS"]) > 0) { nl++; split(x, q, "\t"); LV[nl] = q[1]; LR[nl] = q[2]; LW[nl] = (q[3] == "w"); LA[nl] = (LW[nl] && q[1] ~ /^[A-Za-z0-9]/); LZ[nl] = (LW[nl] && q[1] ~ /[A-Za-z0-9]$/) }
		while ((getline f < ENVIRON["CC_PFILES"]) > 0) {
			p = ""; d = 0; hs = 0; ln = 0; split("", H)
			while ((getline x < (f ".ln")) > 0) H[x + 0] = 1
			close(f ".ln")
			while ((getline l < (f ".t")) > 0) {
				ln++; l = one(l)
				if (substr(l, 1, 1) == "\001") { print l > ENVIRON["CC_PCOMB"]; print "\001\002\001" > (f ".a") } else print l > (f ".a")
			}
			close(f ".t"); close(f ".a")
		}
		close(ENVIRON["CC_PCOMB"]); print "ok " (nl + nw)
	}'
CC_X=$(find . -type f \( -name '*.bz2' -o -name '*.gz' \) -print 2>/dev/null | tee .pz.txt | LC_ALL=C awk 'END { print NR }')      # unpacked, so they are checked too
[ -n "$CC_X" ] && [ "$CC_X" = "$(cc_nr .pz.txt)" ] || cc_pbad "listing the archives"
while IFS= read -r f; do
	case "$f" in *.bz2) CC_X=bzcat ;; *) CC_X=gzcat ;; esac
	if ! $CC_X "$f" > "${f%.*}" 2>/dev/null; then
		if $CC_X "$f" > /dev/null 2>&1; then cc_pbad "unpacking" "$f"; continue; fi
		echo "a damaged archive, kept as far as it unpacks: ${f#./}" >> privacy.txt
	fi
	rm -f "$f"
done < .pz.txt
rm -f .pz.txt
CC_PRIVN=0
find . -type f \( -name '*_*.crash' -o -name '*_*.ips' -o -name '*_*.panic' -o -name '*_*.spin' -o -name '*_*.hang' -o -name '*_*.diag' \) -print 2>/dev/null | while IFS= read -r f; do
	n=$(echo "${f##*/}" | LC_ALL=C sed -E 's/(_[0-9]{4}-[0-9]{2}-[0-9]{2}-[0-9]{6}(-[0-9]+)?)_[^.]+(\.[A-Za-z_.]+)$/\1\3/')
	[ "$n" = "${f##*/}" ] || [ -e "${f%/*}/$n" ] || mv "$f" "${f%/*}/$n" 2>/dev/null
done
cc_ufiles
# 1530b: file names with the local host name in them (powerstats_<date>_<host>.diag)
if [ ${#CC_PLH} -ge 3 ]; then
	find . -type f -name "*$CC_PLH*" -print 2>/dev/null | while IFS= read -r f; do
		mv "$f" "${f%/*}/$(echo "${f##*/}" | sed "s/$CC_PLH/This-Laptop/g")" 2>/dev/null
	done
fi
# cp10k: another system's file over 8 MB keeps its last 8 MB (one NUL-padded 34 MB syslog sank a whole bundle)
find ./other-systems -type f -size +16384 -print 2>/dev/null | while IFS= read -r f; do
	tail -c 8388608 "$f" > "$f.cut" 2>/dev/null && mv "$f.cut" "$f" && echo "cut to its last 8 MB: ${f#./}" >> privacy.txt
done
# text = what grep calls text, and every log / report / plist by its name (a log with a few NUL bytes counts as binary
# for grep; its NULs go); kernels and caches stay as they are
CC_X=$({ LC_ALL=C grep -r -I -l '' . 2>/dev/null
  find . -type f \( -name '*.txt' -o -name '*.log' -o -name '*.log.*' -o -name '*.crash' -o -name '*.panic' -o -name '*.ips' -o -name '*.spin' -o -name '*.hang' -o -name '*.diag' \) -print && echo '~cc-end'; } | LC_ALL=C sed 's|^\./||; s|^|./|' | LC_ALL=C sort -u | {
	n=0; e=""
	while IFS= read -r f; do
		[ "$f" = './~cc-end' ] && { e=ok; continue; }
		[ -f "$f" ] || continue
		[ -r "$f" ] || { rm -f "$f"; echo "left out (it cannot be read): ${f#./}" >> privacy.txt; continue; }
		printf '%s\n' "$f" >&3; n=$((n + 1))
	done; echo "$n$e"; } 3> "$CC_PLIT.f")
[ "$CC_X" = "$(cc_nr "$CC_PLIT.f")ok" ] || cc_pbad "listing the files"
cc_pstage "replacing them in $(wc -l < "$CC_PLIT.f" | tr -d ' ') files ($(wc -l < "$CC_PLITS" | tr -d ' ') values)"
LC_ALL=C awk -F '\t' '{ print ($3 == "w" ? "\002" : "") $1 }' "$CC_PLITS" > "$CC_PLIT.all" 2>/dev/null
[ "$(cc_nr "$CC_PLIT.all")" = "$(cc_nr "$CC_PLITS")" ] || cc_pbad "listing this machine's values"
CC_X=""; [ -n "$CC_BAD" ] || [ ! -s "$CC_PLIT.all" ] || { cc_fgrep q /dev/null /dev/null; [ "$CC_FGP" = grep ] || CC_X=$(cc_fgrep s "$CC_PLIT.all" "$CC_PLIT.f" 2>/dev/null); }
[ -n "$CC_BAD" ] || [ "$CC_X" = "ok $(cc_nr "$CC_PLIT.f")" ] || while IFS= read -r f; do      # no perl, or it stopped: file by file
	LC_ALL=C tr -d '\000' < "$f" > "$f.t" 2>/dev/null
	# the copy is the file less its NULs; else (a tr that cannot do this, or no room) perl, which says when a write fails
	CC_X=$(wc -c < "$f" 2>/dev/null); CC_B=$(wc -c < "$f.t" 2>/dev/null); CC_X=$((${CC_X:-0})); CC_B=$((${CC_B:-0}))
	if [ $CC_X != $CC_B ] && [ $CC_X != $((CC_B + $(LC_ALL=C tr -cd '\000' < "$f" 2>/dev/null | wc -c))) ]; then
		LC_ALL=C perl -e 'while (<STDIN>) { s/\0//g; print or exit 3 } close(STDOUT) or exit 3' < "$f" > "$f.t" 2>/dev/null || { cc_pbad "copying" "$f"; break; }
	fi
	if [ -s "$CC_PLIT.all" ]; then cc_fgrep n "$CC_PLIT.all" "$f.t" > "$f.ln" 2>/dev/null; [ $? -le 1 ] || { cc_pbad "searching" "$f"; break; }; else : > "$f.ln"; fi
done < "$CC_PLIT.f"
CC_PFILES="$CC_PLIT.f"; CC_PCOMB="$CC_PLIT.c"; export CC_PFILES CC_PCOMB
if [ -z "$CC_BAD" ]; then
	: > "$CC_PCOMB"
	[ "$(LC_ALL=C awk "$CC_PAWK" < /dev/null 2>/dev/null)" = "ok $(($(cc_nr "$CC_PLITS") + CC_PWN))" ] || cc_pbad "replacing the values"
	LC_ALL=C sed -E -f "$CC_PSED" "$CC_PCOMB" > "$CC_PCOMB.s" 2>/dev/null || cc_pbad "applying the rules"
	[ "$(cc_nr "$CC_PCOMB")" = "$(cc_nr "$CC_PCOMB.s")" ] || cc_pbad "applying the rules"
fi
if [ -z "$CC_BAD" ]; then   # put back, then every file's new copy must have as many lines as it had
	CC_X=$(LC_ALL=C awk 'BEGIN { c = ENVIRON["CC_PCOMB"] ".s"; L = ENVIRON["CC_PFILES"]
	while ((getline f < L) > 0) {
		n = 0
		while ((getline l < (f ".a")) > 0) { if (l == "\001\002\001") if ((getline l < c) != 1) { print f; exit }; print l > (f ".px"); n++ }
		close(f ".a"); if (n) close(f ".px")
	}
	if ((getline l < c) > 0) { print "./privacy.txt"; exit }
	close(L)
	while ((getline f < L) > 0) {
		n = 0; while ((getline l < (f ".t")) > 0) n++
		close(f ".t"); if (!n) continue
		while ((getline l < (f ".px")) > 0) n--
		close(f ".px"); if (n) { print f; exit }
	}
	print "ok" }' < /dev/null 2>/dev/null)
	[ "$CC_X" = ok ] || cc_pbad "putting the lines back" "$CC_X"
fi
rm -f "$CC_PCOMB" "$CC_PCOMB.s"
while IFS= read -r f; do
	if [ -z "$CC_BAD" ] && [ -s "$f.px" ] && ! cmp -s "$f" "$f.px"; then
		if mv -f "$f.px" "$f"; then CC_PRIVN=$((CC_PRIVN + 1)); else cc_pbad "replacing" "$f"; fi
	fi
	rm -f "$f.t" "$f.a" "$f.ln" "$f.px"
done < "$CC_PLIT.f"
if [ -n "$CC_BAD" ]; then
	cc_phalf; rm -f "$CC_PSED" "$CC_PLIT" "$CC_PLIT".*
	echo "privacy pass stopped: $CC_BAD did not work (the disk is full, or a system tool failed)" >> privacy.txt
	echo "privacy check FAILED: ${CC_PF#./}" >> privacy.txt; return 1
fi
rm -f "$CC_PSED"
echo "files with serial numbers, UUIDs, MAC addresses or device names removed: $CC_PRIVN" | tee -a privacy.txt >> system.txt
printf 'files with serial numbers, UUIDs, MAC addresses or device names removed: %s\n' "$CC_PRIVN" | cat - quick-look.txt > .ql.txt 2>/dev/null && mv .ql.txt quick-look.txt
cc_pstage "final check"
# the check: no MAC address in any text file and none of this machine's values in any file, else no zip
CC_OSN=0
while :; do      # cp17a: again after each file of another system that is left out (8 at most, then the whole folder goes)
CC_PF=""; CC_PWHY="a hardware address"
CC_H='[0-9A-Fa-f]'; CC_HH="$CC_H$CC_H?"      # awk (fast); its regex has no {n}: 10.4's awk lacks it
[ "$(LC_ALL=C awk "$CC_PMACF"'BEGIN { while ((getline f < ENVIRON["CC_PFILES"]) > 0) { while ((r = (getline l < f)) > 0) if (mac(l)) { print f; exit }
	if (r < 0) { print f; exit }; close(f) }; print "ok" }' < /dev/null 2>/dev/null)" = ok ] || while IFS= read -r f; do      # which file, one by one
	[ -f "$f" ] && [ "$(LC_ALL=C awk -v re="$CC_HH:$CC_HH:$CC_HH:$CC_HH:$CC_HH:$CC_HH|$CC_H$CC_H-$CC_H$CC_H-$CC_H$CC_H-$CC_H$CC_H-$CC_H$CC_H-$CC_H$CC_H" '$0 ~ re { f = 1; exit } END { print f ? "hit" : "ok" }' "$f" 2>/dev/null)" != ok ] && { CC_PF=$f; break; }
done < "$CC_PLIT.f"
# cp12 (P1): no value of a hibernation key variable is left
[ -n "$CC_PF" ] || { CC_PWHY="a serial number or a hibernation key"; false; } || CC_PF=$(LC_ALL=C awk "$CC_HAWK"'BEGIN { while ((getline f < ENVIRON["CC_PFILES"]) > 0) { hs = 0
	while ((getline l < f) > 0) { if (hs || l ~ HP) if (hid(l) != l) { print f; exit }
		if (l ~ SL) if (ser(l) != l) { print f; exit }
		if (index(l, "oc") || index(l, "oord") || index(l, "itude")) if (geo(l) != l) { print f; exit } }
	close(f) }; print "ok" }' < /dev/null 2>/dev/null)
case "$CC_PF" in ok) CC_PF="" ;; '') CC_PF=./privacy.txt; echo "privacy pass stopped: the final check gave no result" >> privacy.txt ;; esac
# collect-common: a binary file (not a kernel or cache) with one of the literals is removed and named in privacy.txt
if [ -z "$CC_PF" ] && [ -s "$CC_PLIT" ]; then
	find . -type f ! -name mach_kernel ! -name kernel ! -name 'kernelcache*' ! -name 'prelinkedkernel*' ! -name '*.mkext' -print 2>/dev/null |
	while IFS= read -r f; do
		LC_ALL=C grep -q -x -F -e "$f" "$CC_PLIT.f" 2>/dev/null && continue      # cp10b: checked as text above
		LC_ALL=C grep -q -I '' "$f" 2>/dev/null && continue
		cc_fgrep q "$CC_PLIT" "$f" 2>/dev/null && { rm -f "$f"; echo "removed (a binary file holding a private detail): ${f#./}" >> privacy.txt; }
	done
fi
# (every file but Apple's own kernels and kext caches: they cannot hold these, and a short network name could be in them)
if [ -z "$CC_PF" ] && [ -s "$CC_PLIT" ]; then
	CC_X=$(find . -type f ! -name mach_kernel ! -name kernel ! -name 'kernelcache*' ! -name 'prelinkedkernel*' ! -name '*.mkext' -print 2>/dev/null | tee "$CC_PLIT.k" | LC_ALL=C awk 'END { print NR }')
	CC_PWHY="one of this machine's own values or names"
	if [ -n "$CC_X" ] && [ "$CC_X" = "$(cc_nr "$CC_PLIT.k")" ]; then CC_PF=$(cc_fgrep l "$CC_PLIT" "$CC_PLIT.k" 2>/dev/null); else CC_PF=""; fi
	case "$CC_PF" in ok) CC_PF="" ;; '') CC_PF=./privacy.txt; echo "privacy pass stopped: the final search gave no result" >> privacy.txt ;; esac; rm -f "$CC_PLIT.k"
fi
case "$CC_PF" in ./other-systems/*) ;; *) break ;; esac
[ "$CC_OSN" -lt 8 ] && [ -f "$CC_PF" ] && rm -f "$CC_PF" && [ ! -e "$CC_PF" ] || break
CC_OSN=$((CC_OSN + 1)); echo "left out ($CC_PWHY was still in it after the privacy pass): ${CC_PF#./}" >> privacy.txt
done
rm -f "$CC_PLIT" "$CC_PLIT.f" "$CC_PLIT.l" "$CC_PLIT.all"
[ -z "$CC_PF" ] || { echo "privacy check FAILED: ${CC_PF#./} ($CC_PWHY)" >> privacy.txt; return 1; }
	CC_CHECKED=1
	return 0
}

# cc_privacy_try <seconds>: cc_privacy_run in the background (stdin /dev/null) with that time limit and a line every 60 s.
# 0 = passed, 1 = a private detail is left (CC_PF), 2 = not finished in time or no result.
cc_privacy_try() {
	rm -f .privacy.rc
	cc_pdir || { echo "privacy pass stopped: no private temporary folder in /tmp" >> privacy.txt; CC_PF=./privacy.txt; return 2; }   # cp10s
	( cc_privacy_run; echo "$? ${CC_PF:-}" > .privacy.rc ) < /dev/null &
	CC_PP=$!; CC_PW=0
	while kill -0 "$CC_PP" 2>/dev/null; do
		if [ "$CC_PW" -ge "$1" ]; then
			cc_killtree "$CC_PP"; CC_PP=""; cc_pdrm; rm -f .privacy.rc 2>/dev/null
			echo "privacy pass stopped: not finished after $CC_PW s ($(grep '^privacy step:' privacy.txt 2>/dev/null | tail -n 1))" >> privacy.txt
			cc_phalf; CC_PF=./privacy.txt; return 2
		fi
		sleep 2; CC_PW=$((CC_PW + 2))
		[ $((CC_PW % 60)) -eq 0 ] && echo "Still checking for private details ($CC_PW s)…"
	done
	wait "$CC_PP" 2>/dev/null; CC_PP=""; cc_pdrm
	if [ ! -s .privacy.rc ]; then
		echo "privacy pass stopped without a result ($(grep '^privacy step:' privacy.txt 2>/dev/null | tail -n 1))" >> privacy.txt
		cc_phalf; CC_PF=./privacy.txt; return 2
	fi
	read CC_PRC CC_PF < .privacy.rc; rm -f .privacy.rc
	[ "$CC_PRC" = 0 ] && { CC_PF=""; return 0; }
	CC_PF=${CC_PF:-./privacy.txt}; return 1
}
# cc_privacy: the privacy pass with a time limit (CC_PRIV_LIMIT, default 900 s). cp10b: when it does not finish with the
# other systems' copied logs, other-systems/ is left out (said in privacy.txt, system.txt, quick-look.txt) and the pass
# runs again on this system's files (CC_PRIV_LIMIT2, default 600 s), so a slow pass still gives a usable bundle. Only a
# second time-out, or a value left behind, ends with "privacy check FAILED" (no zip, NOT-CHECKED marker).
cc_privacy() {
	CC_PS0=$(date +%s)
	cc_privacy_try "${CC_PRIV_LIMIT:-900}"; CC_PRC=$?
	CC_X=""
	if [ "$CC_PRC" = 2 ] && [ -d other-systems ]; then
		CC_X="the privacy pass did not finish in ${CC_PRIV_LIMIT:-900} s with the other systems' logs ($(du -sk other-systems 2>/dev/null | cut -f1) KB): other-systems/ was left out and the pass ran again on this system's files"
	elif [ "$CC_PRC" = 1 ] && [ -d other-systems ]; then
		# cp10k (1530l Lion bundle): a private detail left in another system's log no longer sinks the whole bundle
		case "$CC_PF" in ./other-systems/*|other-systems/*) CC_X="a private detail was left in ${CC_PF#./} after the privacy pass: other-systems/ was left out and the pass ran again on this system's files" ;; esac
	fi
	if [ -n "$CC_X" ]; then
		rm -rf other-systems
		echo "$CC_X" >> privacy.txt
		[ -f system.txt ] && echo "notes: $CC_X" >> system.txt
		[ -f quick-look.txt ] && printf '%s\n' "$CC_X" | cat - quick-look.txt > .ql.txt 2>/dev/null && mv .ql.txt quick-look.txt
		echo "Checking for private details again, without the other systems' logs…"
		cc_privacy_try "${CC_PRIV_LIMIT2:-600}"; CC_PRC=$?
	fi
	echo "privacy step: done at $(( $(date +%s) - CC_PS0 )) s (result $CC_PRC)" >> privacy.txt
	[ "$CC_PRC" = 0 ] && { CC_PF=""; CC_CHECKED=1; rm -f NOT-CHECKED-FOR-PRIVATE-DETAILS.txt; return 0; }
	[ "$CC_PRC" = 2 ] && echo "privacy check FAILED: not finished in time ($(grep '^privacy step:' privacy.txt 2>/dev/null | grep -v ': done at' | tail -n 1))" >> privacy.txt
	CC_PF=${CC_PF:-./privacy.txt}; return 1
}

# <<< collect-common 1.53
trap cc_cleanup EXIT   # cp10z (F1/N2): the kext list copy never stays in /tmp
cc_kload   # cp10u: kextstat once per run (a 60 s limit); every cc_kgrep after this greps that copy
# cp6 (builder, 16 Dec): the OS by its own name for that version, as the installers say it
os_name() {      # os_name <version>: "Mac OS X 10.6.8", "OS X 10.9.5", "macOS 14.7"
	case "$1" in
		10.[0-7]|10.[0-7].*) echo "Mac OS X $1" ;;
		10.8|10.8.*|10.9|10.9.*|10.1[01]|10.1[01].*) echo "OS X $1" ;;
		''|'?') echo "Mac OS X ${1:-?}" ;;
		*) echo "macOS $1" ;;
	esac
}

# 1529o (3 Dec, owner: the collection "halted or taking WAY too long"): Spotlight (mdfind / mdutil) can wait minutes
# while it indexes just after start-up, with many volumes mounted. limited <seconds> <command...> prints its output, or
# a note when it had to be stopped.
limited() {      # cp14b (B4): cc_limit does it (it also ends the job on Control-C inside a pipe)
    cc_limit "$@"; [ $? = 124 ] && echo "(Spotlight may still be indexing.)"
    return 0
}

cc_machine; NAME="$CC_MN-$NAME"; OUT="$BASE/$NAME"
if ! mkdir -p "$OUT/logs" "$OUT/esp" "$OUT/other-systems"; then
    echo "Could not start: the folder $OUT cannot be created. Check that $BASE is there and not locked, then try again."
    fail "cannot create $OUT"
fi
# 1529v (log pass F6 / O7): what this machine is - Extras/machine-kind.sh next to this script or in the package copy in
# Application Support; else SMC5920G loaded = acer, Apple's EFI firmware = mac, otherwise pc. M5920 = the 5920G itself
# (or its Aspire 5920 siblings): the hints about its second WiFi card and its SMBus follow it.
CBL_DIR=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
MACHINE=""; MODEL=""
for mk in "$CBL_DIR/Extras/machine-kind.sh" "/Library/Application Support/Acer5920G/EFI-Installer/Extras/machine-kind.sh"; do
    [ -f "$mk" ] || continue
    if [ "$(id -u)" = 0 ] && [ "$mk" != "$CBL_DIR/Extras/machine-kind.sh" ] && ! rootsafe "$mk"; then
        echo "skipped machine-kind.sh: not root-owned" >&2; continue
    fi
    TOP="${mk%/Extras/machine-kind.sh}"
    if [ "$(id -u)" = 0 ] && [ "$mk" != "$CBL_DIR/Extras/machine-kind.sh" ]; then
        mkc=$(privcopy "$mk") || { echo "skipped machine-kind.sh: changed while checked" >&2; continue; }
        . "$mkc" > /dev/null 2>&1
    else
        . "$mk" > /dev/null 2>&1
    fi
    break
done
if [ -z "$MACHINE" ]; then
    if cc_kgrep -q SMC5920G > /dev/null || { [ $? = 2 ] && cc_limit 30 ioreg -r -c SMC5920G 2>/dev/null | grep -q SMC5920G; }; then MACHINE=acer
    elif ioreg -lp IODeviceTree -d 3 2>/dev/null | grep '"firmware-vendor"' | tr 'A-F' 'a-f' | grep -q '4100700070006c006500'; then MACHINE=mac
    else MACHINE=pc; fi
fi
M5920=""; [ "$MACHINE" = acer ] && case "$MODEL" in ''|a5920*) M5920=1 ;; esac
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
	[ -n "${THIS_EGG:-}" ] && n=$THIS_EGG
	[ "${1:-}" = lower ] && case $n in Lappy) ;; *) n="this ${n#This }" ;; esac
	echo "$n"
}
case "$MACHINE" in acer) THIS_KIND=laptop ;; mac) THIS_KIND=mac ;; *) THIS_KIND=hack ;; esac; THIS_EGG=""
THIS=$(this_name); this=$(this_name lower)
echo
[ "${EFI5920G_MEDIAKEYS:-}" = only ] || echo "Collecting logs from $THIS into ${NAME}…"
echo
cd "$OUT" || fail "cannot open $OUT"
cc_traps "$OUT" '[ -n "$PRIV" ] && rm -rf "$PRIV"; if [ "$(id -u)" = 0 ] && [ -d "$OUT" ]; then CBO="${SUDO_UID:-$(stat -f %u /dev/console 2>/dev/null)}"; case "$CBO" in [1-9]*) chown -R "$CBO" "$OUT" 2>/dev/null ;; esac; fi'; cc_header collect-boot-logs "cp49a (31 Dec 2026, block 1.53)"   # cp1 (keeps the PRIV clean-up); cp10b: a stopped root run hands the folder back
if [ "$ONLY" = vacuumtube ]; then      # 'step' with single quotes: Collect All counts the step lines with double quotes
	STOT=2
	step 'Reading what VacuumTube did: its log, crashes, settings and playback…'
	cc_vtonly
	step 'Removing private details (video names, links, addresses)…'
	cc_onlyend "$OUT"
fi

SUDO=""
if [ "${EFI5920G_MEDIAKEYS:-}" != only ]; then      # 1529j: the media key test on its own needs no password
if [ -n "$GUI" ]; then      # 1529v3b: no prompt; the app starts this as root, else sudo only if it needs no password
    if [ "$(id -u)" = 0 ] || sudo -n -v 2>/dev/null; then SUDO="sudo"
    else note "no administrator rights: dmesg and unmounted EFI partitions are skipped"; fi
else
echo "Your administrator password is needed once, to read the startup messages and the EFI partition."
echo "Press Return at the prompt without typing it to continue without those parts."
if sudo -v; then
    SUDO="sudo"
else
    note "no administrator rights: dmesg and unmounted EFI partitions are skipped"
fi
fi
echo
fi

# copy a file that may need root to read: grab <source> <destination>
grab() {
    if cat "$1" > "$2" 2>/dev/null; then
        return 0
    fi
    if [ -n "$SUDO" ] && $SUDO cat "$1" > "$2" 2>/dev/null; then
        return 0
    fi
    rm -f "$2"
    return 1
}

# 1529j (27 Nov 2026, owner: the light-up media keys on the right "still do scrolling"; "I can't produce a test ...
# put a way of testing that in the next collect logs"). The 5920G trackpad plugin logs every change of the pad's
# extended buttons ("5920G ext buttons 00 -> 08 (packet ...)"); the media strip and the 4-way scroll button both
# arrive there, and so far every logged touch looks like the scroll button. This asks for one touch at a time and
# keeps what the pad reported for each, so the two can be told apart: media-keys.txt in the bundle.
# Runs once (the result is kept in ~/Library/Logs/5920G-media-keys.txt and collected every time after that), only in a
# Terminal window, on 10.6 - 10.11 with the 5920G plugin. EFI5920G_MEDIAKEYS=1 runs it again, =0 never, =only runs
# just this test, again, and puts the result on the Desktop (collect-mediakeys-test.command, the pane's "Media keys test").
media_key_test() {
    local klogf off new k i label t0 waited keep="$UHOME/Library/Logs/5920G-media-keys.txt" only=""
    [ "${EFI5920G_MEDIAKEYS:-}" = only ] && only=1
    mk_no() { [ -n "$only" ] && echo "The media key test did not run: $1"; return 0; }
    # 3 Dec (on request): no longer part of a log collection; only the
    # pane's "Media keys test" (=only) or EFI5920G_MEDIAKEYS=1 runs it
    [ -n "$only" ] || [ "${EFI5920G_MEDIAKEYS:-}" = 1 ] || return 0
    [ -n "$GUI" ] || { [ -t 0 ] && [ -t 1 ]; } || { mk_no "it needs a Terminal window (it asks for touches one at a time)."; return 0; }
    k=$(uname -r | LC_ALL=C cut -d. -f1)
    [ "$k" -ge 10 ] 2>/dev/null && [ "$k" -le 15 ] || { mk_no "it is for Mac OS X 10.6 - 10.11 (the 5920G trackpad plugin)."; return 0; }
    [ -f "$keep" ] && [ -z "$only" ] && [ "${EFI5920G_MEDIAKEYS:-}" != 1 ] && return 0
    klogf=/var/log/kernel.log; [ -f "$klogf" ] || klogf=/var/log/system.log
    kcat() { cat "$klogf" 2>/dev/null || { [ -n "$SUDO" ] && $SUDO cat "$klogf" 2>/dev/null; }; }
    kcat | grep -a -q '5920G ext caps' || {        # another trackpad plugin, or its lines are not in this log
        mk_no "the 5920G trackpad plugin's lines are not in $klogf (another trackpad driver, or the log was rotated since the start-up: restart and try again)."; return 0; }
    echo "Testing the media keys (about a minute, this one time). The trackpad reports each touch to the system log; this asks"
    echo "for one touch at a time and writes down what arrived. Touch briefly, once, when asked. Nothing is changed."
    printf 'Press Return to start (it starts by itself in 20 s), or type s and Return to skip it: '
    k=""
    if [ -n "$GUI" ]; then
        for t0 in 5 4 3 2 1; do echo "Starting in $t0 seconds…"; sleep 1; done
    else read -r -t 20 k; fi
    echo
    case "$k" in s|S|skip) echo "Skipped the media key test. Collect Logs runs it any time (Media Keys Test)."; echo; return 0 ;; esac
    {
        echo "5920G media key test - $(date)"
        echo "system: $(sw_vers -productVersion 2>/dev/null), kernel log: $klogf"
        ioreg -l -w0 2>/dev/null | grep -o -E '"ExtButton[A-Za-z]*" ?= ?[0-9]+' | tr -d ' ' | sort -u | tr '\n' ' '
        echo
    } > media-keys.txt
    # 1529l: the test arms the plugin's touch log itself (28 Nov 01:30, 10.11.6: the plugin had used its lines at
    # 01:26 and nothing armed it before the test, so the test has no packet lines; and the old note looked for an
    # ExtButtonLog property that only exists once it has been set). Same call as AspireSMC's mon_set_tp_log().
    if /usr/bin/python - <<'PYARM' 2>/dev/null
import ctypes, ctypes.util, sys
iok = ctypes.CDLL(ctypes.util.find_library('IOKit'))
cf = ctypes.CDLL(ctypes.util.find_library('CoreFoundation'))
iok.IOServiceMatching.restype = ctypes.c_void_p
iok.IOServiceMatching.argtypes = [ctypes.c_char_p]
iok.IOServiceGetMatchingService.restype = ctypes.c_uint
iok.IOServiceGetMatchingService.argtypes = [ctypes.c_uint, ctypes.c_void_p]
iok.IORegistryEntrySetCFProperty.argtypes = [ctypes.c_uint, ctypes.c_void_p, ctypes.c_void_p]
cf.CFStringCreateWithCString.restype = ctypes.c_void_p
cf.CFStringCreateWithCString.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_uint]
cf.CFNumberCreate.restype = ctypes.c_void_p
cf.CFNumberCreate.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p]
e = iok.IOServiceGetMatchingService(0, iok.IOServiceMatching(b'ApplePS2SynapticsTouchPad'))
n = ctypes.c_int(200)
k = cf.CFStringCreateWithCString(None, b'ExtButtonLog', 0x08000100)
v = cf.CFNumberCreate(None, 3, ctypes.byref(n))
sys.exit(0 if e and k and v and iok.IORegistryEntrySetCFProperty(e, k, v) == 0 else 1)
PYARM
    then echo "touch log armed for 200 touches" >> media-keys.txt
    else
        k="The trackpad's touch log could not be armed from here (no Python 2.6, or a trackpad plugin older than 27 Nov evening): after the plugin's first lines of a start-up the test may show nothing. Restart and run the test first thing, or open AspireSMC's pane before it."
        echo "$k"; echo "note: $k" >> media-keys.txt
    fi
    i=0
    for label in "the TOP key of the light-up media strip on the right" \
                 "the SECOND key of the media strip (from the top)" \
                 "the THIRD key of the media strip" \
                 "the FOURTH key of the media strip (if there are only three, just wait)" \
                 "the media strip again: slide one finger slowly from its top to its bottom" \
                 "the 4-way scroll button between the trackpad buttons: UP" \
                 "the 4-way scroll button: DOWN" \
                 "the 4-way scroll button: LEFT" \
                 "the 4-way scroll button: RIGHT"; do
        i=$((i + 1))
        logger -t AspireSMC-keytest "step $i: $label" 2>/dev/null
        off=$(kcat | LC_ALL=C wc -c | tr -d ' ')
        printf '  %d of 9: touch %s… ' "$i" "$label"
        [ -n "$GUI" ] && printf '\n@@STEP %d/9 Touch %s…\n' "$i" "$label"
        waited=0; new=""
        while [ $waited -lt 12 ]; do
            sleep 1; waited=$((waited + 1))
            [ -n "$GUI" ] && echo "   $((12 - waited)) s left"
            new=$(kcat | LC_ALL=C tail -c +$((off + 1)) | grep -a '5920G \(ext buttons\|touch\)')
            [ -n "$new" ] && break
        done
        if [ -n "$new" ]; then
            sleep 2                                   # the rest of this touch
            new=$(kcat | LC_ALL=C tail -c +$((off + 1)) | grep -a -E '5920G (ext buttons|touch)|last message repeated')
            echo "seen ($(echo "$new" | grep -a -c 'ext buttons') changes)"
        else
            echo "nothing arrived in 12 seconds"
        fi
        {
            echo
            echo "== $i: $label"
            if [ -n "$new" ]; then echo "$new" | sed -e 's/^\([A-Z][a-z][a-z] [ 0-9][0-9] [0-9:]*\) [^ ]* kernel\[0\]: VoodooPS2Trackpad: /\1 /' | LC_ALL=C cut -c1-160
            else echo "(nothing from the trackpad in 12 s)"; fi
        } >> media-keys.txt
        sleep 1
    done
    mkdir -p "$UHOME/Library/Logs" 2>/dev/null && cp media-keys.txt "$keep" 2>/dev/null
    echo "Saved the media key test as media-keys.txt in the log bundle."
    echo
}
media_key_test
if [ "${EFI5920G_MEDIAKEYS:-}" = only ]; then      # the test on its own: result to the Desktop, no bundle
    if [ -f media-keys.txt ]; then
        k="$BASE/5920G-media-keys-$(date +%Y%m%d-%H%M%S).txt"
        cp media-keys.txt "$k" && echo "Saved the media key test to $k. The next log collection includes it too."
    fi
    cd "$BASE" && rm -rf "$OUT"
    if [ -n "$GUI" ]; then
        [ -f "$k" ] && [ "${k#$BASE/}" != "$k" ] && echo "@@DONE $k" || echo "@@FAIL the media key test did not run (see above)"
    fi
    exit 0
fi
[ -f media-keys.txt ] || { [ -f "$UHOME/Library/Logs/5920G-media-keys.txt" ] && cp "$UHOME/Library/Logs/5920G-media-keys.txt" media-keys.txt 2>/dev/null; }

# v5: the first line of every boot (awk, BWK / mawk / gawk)
BOOTSTARTS_AWK='# bootstarts.awk: first line of every boot in a kernel.log / system.log (collect-boot-logs v5). A boot starts at its
# "Darwin Kernel Version" banner; when the message buffer had already wrapped before syslogd read it (10.6 Release
# boots), the banner is gone and the boot starts at the first line of the run of "localhost kernel" lines (the host
# name is set later in the boot) that holds its "BSD root:" line.
{ L[NR] = $0 }
END {
	prev = 0; banner = 0; nb = 0
	for (i = 1; i <= NR; i++) {
		if (index(L[i], "Darwin Kernel Version")) {
			if (banner > prev && !rooted) { S[++nb] = banner; prev = banner }   # a boot that never got to its root disk
			banner = i; rooted = 0
		}
		if (index(L[i], "BSD root: ") && index(L[i], "kernel")) {
			if (banner > prev) s = banner
			else {
				s = i
				while (s - 1 > prev && (index(L[s - 1], " localhost kernel") || index(L[s - 1], ": --- last message repeated"))) s--
			}
			if (s > prev) { S[++nb] = s; prev = s }
			rooted = 1
		}
	}
	if (banner > prev && !rooted) S[++nb] = banner
	for (k = nb; k >= 1; k--) print S[k]
}'
# v5: every PCI / USB / ACPI device of an "ioreg -l -w0" tree with its driver
DEVICES_AWK='# devices.awk: every PCI / USB / ACPI device in an "ioreg -l -w0" tree with the driver(s) bound to it (collect-boot-logs v5)
# BWK awk / mawk / gawk; no gawk extensions
function hx(s, n,   r, i) { r = ""; for (i = 1; i + 1 <= n * 2; i += 2) r = substr(s, i, 2) r; return r }
function prop(l, k,   p) { p = index(l, "\"" k "\" = "); if (!p) return ""; return substr(l, p + length(k) + 5) }
function strip(v) { gsub(/^<"?|"?>$/, "", v); gsub(/^"|"$/, "", v); return v }
function flush(d,   kind, out, drv, k) {
	kind = wk[d]
	drv = substr(wkids[d], 3)
	if (kind == "pci") {
		k = (drv == "" || drv == "IOPCIDevice") ? "NO DRIVER" : drv
		out = sprintf("%-8s %s:%s [%s:%s] class %s  %-16s busy %6s ms  %s", wv[d, "loc"], wv[d, "ven"], wv[d, "dev"],
			wv[d, "sven"], wv[d, "sdev"], wv[d, "cls"], wname[d], wbusy[d], k)
		pci[++npci] = out
		if (k == "NO DRIVER") nodrv[++nnod] = "PCI " wv[d, "loc"] " " wv[d, "ven"] ":" wv[d, "dev"] " " wname[d] " (class " wv[d, "cls"] ")"
	} else if (kind == "usb") {
		drv = substr(wdesc[d], 3)
		k = drv == "" ? "NO DRIVER" : drv
		out = sprintf("%-34s %s:%s %-5s loc %s  busy %6s ms  %s", substr(wv[d, "prod"] == "" ? wname[d] : wv[d, "prod"], 1, 34),
			wv[d, "ven"], wv[d, "dev"], wv[d, "spd"], wv[d, "loc"], wbusy[d], k)
		usb[++nusb] = out
		if (k == "NO DRIVER") nodrv[++nnod] = "USB " wv[d, "ven"] ":" wv[d, "dev"] " " wv[d, "prod"] " (" wname[d] ")"
	} else if (kind == "acpi") {
		out = sprintf("%-14s %-12s %s", wname[d], wv[d, "hid"], drv == "" ? "-" : drv)
		acpi[++nacpi] = out
	}
}
function pop(c) { while (top > 0 && wcol[top] >= c) { flush(top); delete wkids[top]; delete wdesc[top]; top-- } }
function addcls(list, c) { return index(list ", ", ", " c ", ") ? list : list ", " c }
BEGIN { top = 0; cur = 0 }
/\+-o / {
	c = index($0, "+-o")
	pop(c)
	nm = substr($0, c + 4); sub(/  <class .*/, "", nm)
	cl = $0; sub(/.*<class /, "", cl); sub(/,.*/, "", cl)
	bz = ""; if (match($0, /busy [0-9]+ \([0-9]+ ms\)/)) { bz = substr($0, RSTART, RLENGTH); sub(/.*\(/, "", bz); sub(/ ms\)/, "", bz) }
	for (d = 1; d <= top; d++) {
		if (c == wcol[d] + 2 && cl != "IOPCIDevice") wkids[d] = addcls(wkids[d], cl)
		if (wk[d] == "usb" && c <= wcol[d] + 10 && cl !~ /^IOUSBInterface$|^IOUSB(Root)?(Hub)?Device$|^IOUSBHostDevice$|^IOUSBHostInterface$|UserClient|^IOUSBDevice$/) wdesc[d] = addcls(wdesc[d], cl)
	}
	kind = ""
	if (cl == "IOPCIDevice") kind = "pci"
	else if (cl ~ /^IOUSB(Root)?(Hub)?Device$/ || cl == "IOUSBHostDevice" || cl ~ /^AppleUSB.*HubDevice$/) kind = "usb"
	else if (cl == "IOACPIPlatformDevice") kind = "acpi"
	cur = 0
	if (kind != "") {
		top++; wcol[top] = c; wk[top] = kind; wname[top] = nm; wbusy[top] = bz; wkids[top] = ""; wdesc[top] = ""
		wv[top, "loc"] = wv[top, "ven"] = wv[top, "dev"] = wv[top, "sven"] = wv[top, "sdev"] = wv[top, "cls"] = ""
		wv[top, "prod"] = wv[top, "spd"] = wv[top, "hid"] = ""
		cur = top
	}
	next
}
cur > 0 && /" = / {
	if (wk[cur] == "pci") {
		if ((v = prop($0, "pcidebug")) != "") wv[cur, "loc"] = strip(v)
		else if ((v = prop($0, "vendor-id")) != "") wv[cur, "ven"] = hx(strip(v), 2)
		else if ((v = prop($0, "device-id")) != "") wv[cur, "dev"] = hx(strip(v), 2)
		else if ((v = prop($0, "subsystem-vendor-id")) != "") wv[cur, "sven"] = hx(strip(v), 2)
		else if ((v = prop($0, "subsystem-id")) != "") wv[cur, "sdev"] = hx(strip(v), 2)
		else if ((v = prop($0, "class-code")) != "") wv[cur, "cls"] = hx(strip(v), 3)
	} else if (wk[cur] == "usb") {
		if ((v = prop($0, "USB Product Name")) != "") wv[cur, "prod"] = strip(v)
		else if ((v = prop($0, "idVendor")) != "") wv[cur, "ven"] = sprintf("%04x", v + 0)
		else if ((v = prop($0, "idProduct")) != "") wv[cur, "dev"] = sprintf("%04x", v + 0)
		else if ((v = prop($0, "locationID")) != "") wv[cur, "loc"] = sprintf("%04x%04x", int((v + 0) / 65536), (v + 0) % 65536)   # 1529f: %08x gave 00000000 from 0x80000000 up in the awk of 10.11
		else if ((v = prop($0, "Device Speed")) != "") { v += 0; wv[cur, "spd"] = v == 0 ? "low" : v == 1 ? "full" : v == 2 ? "high" : v == 3 ? "super" : v }
	} else if (wk[cur] == "acpi") {
		if ((v = prop($0, "name")) != "" && wv[cur, "hid"] == "") wv[cur, "hid"] = strip(v)
	}
}
END {
	pop(0)
	printf "== devices without a driver (%d)\n", nnod
	for (i = 1; i <= nnod; i++) print "  " nodrv[i]
	if (!nnod) print "  none"
	printf "\n== PCI (%d): bus:dev:fn vendor:device [subsystem] class, name, time the registry entry was busy, driver\n", npci
	for (i = 1; i <= npci; i++) print "  " pci[i]
	printf "\n== USB (%d): product, vendor:product, speed, location, busy, drivers below it\n", nusb
	for (i = 1; i <= nusb; i++) print "  " usb[i]
	printf "\n== ACPI devices (%d): name, _HID / name, driver\n", nacpi
	for (i = 1; i <= nacpi; i++) print "  " acpi[i]
}'

# keep_end <cat, bzcat or gzcat> <copied log> <new name>: a log over 1 MB (unpacked) becomes its last 1 MB of whole lines
keep_end() {
    [ -f "$2" ] || return 0
    [ "$("$1" "$2" 2>/dev/null | LC_ALL=C wc -c | tr -d ' ')" -gt 1000000 ] || return 0
    { echo "(only the last 1 MB of this log is kept here)"; "$1" "$2" 2>/dev/null | tail -c 1000000 | LC_ALL=C sed 1d; } > .ke.txt
    [ "$(LC_ALL=C wc -c < .ke.txt | tr -d ' ')" -gt 1000 ] || { rm -f .ke.txt; return 0; }
    [ "$2" = "$3" ] || rm -f "$2"
    mv -f .ke.txt "$3"
}
# split_boots <kernel.log copy> <output dir>: last $BOOTS boots, boot-1.txt = newest.
# The rotated kernel.log.0.bz2 is put in front when there is one, so older boots are found too.
ulog2syslog() {      # 1529i: "log show --style syslog" lines (2026-11-27 15:00:18.123456+1100 host proc[1]: ...) in the old form
    LC_ALL=C awk 'BEGIN { split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", M, " ") }
        /^Timestamp / || /^Filtering the log data/ { next }
        /^[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9] [0-9][0-9]:[0-9][0-9]:[0-9][0-9]/ {
            d = substr($1, 9, 2) + 0; rest = $0; sub(/^[^ ]+ [^ ]+ +/, "", rest)
            printf "%s %2d %s %s\n", M[substr($1, 6, 2) + 0], d, substr($2, 1, 8), rest; next }
        { print }'
}
split_boots() {
    src=$1
    dst=$2
    all="$dst/.all.txt"
    mkdir -p "$dst"
    : > "$all"
    if [ -f "$src.0.bz2" ]; then
        bzcat "$src.0.bz2" >> "$all" 2>/dev/null
    elif [ -f "$src.0.gz" ]; then
        gzcat "$src.0.gz" >> "$all" 2>/dev/null
    fi
    cat "$src" >> "$all" 2>/dev/null
    # boot start lines, newest first; each boot runs to the line before the next start
    total=$(LC_ALL=C wc -l < "$all" | tr -d ' ')
    starts=$(LC_ALL=C awk "$BOOTSTARTS_AWK" "$all" | head -n "$BOOTS")
    end=$((total + 1))
    k=0
    for st in $starts; do
        k=$((k + 1))
        LC_ALL=C sed -n "${st},$((end - 1))p" "$all" > "$dst/boot-$k.txt"
        end=$st
    done
    rm -f "$all"
}

# ---------------------------------------------------------------- system
step "Reading the system and its start-up arguments…"
{
    echo "collected: $(date)"
    echo
    sw_vers 2>&1
    echo
    uname -a 2>&1
    echo
    echo "kern.bootargs: $(sysctl -n kern.bootargs 2>&1)"
    echo "nvram boot-args: $(nvram boot-args 2>&1)"
    echo "hw.model: $(sysctl -n hw.model 2>&1)"
    echo "hw.memsize: $(sysctl -n hw.memsize 2>&1)"
    echo "uptime: $(uptime 2>&1)"
    echo
    echo "kern.boottime: $(sysctl -n kern.boottime 2>&1)"
} > system.txt

sysctl hw machdep.cpu > sysctl-cpu.txt 2>&1
pmset -g > pmset.txt 2>&1
{ echo; echo "== pmset -g ps (27 Nov: the battery as OS X's power manager shows it)"; pmset -g ps 2>&1; } >> pmset.txt
nvram -p > nvram.txt 2>&1

# ---------------------------------------------------------------- kernel messages
step "Reading the kernel messages…"
if [ -n "$SUDO" ]; then
    $SUDO dmesg > dmesg.txt 2>&1
else
    dmesg > dmesg.txt 2>&1
fi
if [ ! -s dmesg.txt ]; then
    note "dmesg.txt is empty"
fi

# ---------------------------------------------------------------- registry
step "Reading the I/O Registry (three planes, a few seconds)…"
ioreg -l -w0 > ioreg.txt 2>&1
if [ -n "$QUICK" ]; then note "quick: ioreg-acpi.txt and ioreg-devicetree.txt skipped"
else
ioreg -l -w0 -p IOACPIPlane > ioreg-acpi.txt 2>&1
ioreg -l -w0 -p IODeviceTree > ioreg-devicetree.txt 2>&1
fi
ioreg -n RP01 -r -d1 -w0 > rp01.txt 2>&1
ioreg -l -w0 -p IOUSB > ioreg-usb.txt 2>&1

step "Listing the loaded drivers…"
if [ "$CC_DARWIN" -ge 20 ]; then cc_limit 120 kmutil showloaded --list-only; else cc_kgrep "" ; fi > kextstat.txt 2>&1   # cp10r: bounded; kextstat is the kmutil shim on 11+
# cp21a: the times and the names of the extensions folder too (a cache older than the folder is rebuilt at the next start)
sle_state() {    # sle_state <volume root, "" = this system>
    local k="$1/System/Library/Extensions"
    echo; echo "== $k"; stat -f 'contents changed %Sm, attributes changed %Sc' "$k" 2>&1
    echo "md5 of its list of names: $(ls "$k" 2>/dev/null | md5)"
    echo "its 5 newest entries:"; ls -ltT "$k" 2>/dev/null | sed 1d | head -n 5
}
{ ls -laR /System/Library/Caches/com.apple.kext.caches; sle_state ""; } > kext-caches.txt 2>&1
# 1529q: 10.4 / 10.5 - every kext in /System/Library/Extensions with CFBundleVersion and OSBundleCompatibleVersion (the
# family versions our Darwin 8 / 9 kexts may request, and leftovers that are not Apple's), plus the stale caches
# cp41a (Tiger in a virtual machine: 157 s for 349 kexts): kextlist <Extensions folder> <1 = with the compatible version> reads them all
# in one go, the outermost keys only (a driver's own settings have the same names); a file that is not text goes to defaults
kextlist() {
	perl -e '
		my ($r, $c) = (shift, shift); open STDERR, ">/dev/null";
		for my $k (@ARGV) {
			my $f = "$k/Contents/Info.plist"; next unless -f $f; my %v; my $s = "";
			if (open F, "<", $f) { local $/; $s = <F>; close F }
			$s = "" unless defined $s; $s =~ s/<!--.*?-->//gs;
			if ($s =~ /<dict/) { my ($d, $n) = (0, "");
				while ($s =~ /<(dict|array)\s*>|<\/(dict|array)\s*>|<key>([^<]*)<\/key>|<string>([^<]*)<\/string>/g) {
					if (defined $1) { $d++; $n = "" } elsif (defined $2) { $d-- }
					elsif (defined $3) { $n = $3 if $d == 1 }
					elsif ($d == 1 && $n ne "") { $v{$n} = $4 unless exists $v{$n}; $n = "" } } }
			else { for my $n ("CFBundleIdentifier", "CFBundleVersion", "OSBundleCompatibleVersion") {
				if (open P, "-|", "defaults", "read", "$k/Contents/Info", $n) { my $l = <P>; close P; if (defined $l) { chomp $l; $v{$n} = $l } } } }
			for (values %v) { s/&amp;/&/g; s/\s+/ /g }
			my @a = map { defined $v{$_} ? $v{$_} : "" } ("CFBundleIdentifier", "CFBundleVersion", "OSBundleCompatibleVersion");
			print substr($k, length($r) + 1), " | $a[0] | $a[1]", ($c ? " | compat $a[2]" : ""), "\n";
		}' "$1" "$2" "$1"/*.kext "$1"/*.kext/Contents/PlugIns/*.kext
}
if [ "$(uname -r | LC_ALL=C cut -d. -f1)" -le 9 ]; then
	{
		echo "== /System/Library/Extensions: bundle id, CFBundleVersion, OSBundleCompatibleVersion"
		kextlist /System/Library/Extensions 1
		echo "== /System/Library/Extensions.mkext and kextcache files"
		ls -la /System/Library/Extensions.mkext /System/Library/Extensions.kextcache /System/Library/Caches/com.apple.kernelcaches 2>&1
	} > sle-versions.txt 2>&1
fi

# ---------------------------------------------------------------- logs
step "Copying the kernel log, the system log and panic reports…"
for f in /var/log/kernel.log /var/log/system.log; do
    b=$(basename "$f")
    [ "$f" = /var/log/kernel.log ] && [ "$(uname -r | LC_ALL=C cut -d. -f1)" -ge 12 ] && continue    # v4: 10.8+ has no kernel.log
    [ "$f" = /var/log/kernel.log ] && [ "$(uname -r | LC_ALL=C cut -d. -f1)" -le 8 ] && continue     # nor 10.4 (system.log)
    grab "$f" "logs/$b" || note "could not read $f"
    # the newest rotated copy too (10.6: .0.bz2, 10.5: .0.gz)
    for r in "$f.0.bz2" "$f.0.gz" "$f.0"; do
        if [ -e "$r" ]; then
            grab "$r" "logs/$(basename "$r")"
        fi
    done
done

# cp39a (Tiger's Wi-Fi thread): every start of 10.4 in one line, from all of system.log; boot.efi takes the mkext only when it is 1 s newer than the folder
# tigerstarts <system.log>...: one line for each start of 10.4 (the Wi-Fi thread, 31 Dec)
tigerstarts() {
	cat "$@" 2> /dev/null | LC_ALL=C awk '
	function out() { if (t != "") printf "%s  free pages %s  drivers from: %s  Wi-Fi chip: %s, its address: %s  journal of the start disk replayed: %s%s\n", t, pg, (fo ? "the folder" : "the mkext"), (wl ? "answered" : "no line"), (ea ? "read" : "no line"), (jr ? "yes (the stop before was not clean)" : "no"), (de ? "" : "  THE START ENDS BEFORE THE DESKTOP") }
	/kernel\[0\]: vm_page_bootstrap: / { out(); t = $1 " " $2 " " $3; pg = $(NF - 2); fo = wl = ea = jr = rt = de = 0; next }
	/Skipping duplicate extension/ { fo = 1 }
	/kernel\[0\]: wl0: / { wl = 1 }
	/AirPort_Brcm43xx: Ethernet address/ { ea = 1 }
	/kernel\[0\]: BSD root: / { rt = 1 }
	/Jettisoning kernel linker/ { rt = 0 }
	rt && /replay_journal/ { jr = 1 }
	/WindowServer\[|loginwindow\[/ { de = 1 }
	END { out() }'
}
mkexttime() { local a b; a=$(stat -f %m "$1/System/Library/Extensions" 2>/dev/null); b=$(stat -f %m "$1/System/Library/Extensions.mkext" 2>/dev/null)
	ls -ldT "$1/System/Library/Extensions" "$1/System/Library/Extensions.mkext" 2>&1; [ -n "$a" ] && [ -n "$b" ] && echo "Extensions.mkext is $((b - a)) s newer than the folder (boot.efi takes it only at 1 s)"; }
if [ "$(uname -r | LC_ALL=C cut -d. -f1)" = 8 ]; then
	for i in 7 6 5 4 3 2 1 0; do [ -f /var/log/system.log.$i.gz ] && { gzcat /var/log/system.log.$i.gz 2>/dev/null || $SUDO gzcat /var/log/system.log.$i.gz 2>/dev/null; }; done | tail -n 60000 > logs/system-older.log; [ -s logs/system-older.log ] || rm -f logs/system-older.log
	{ tigerstarts logs/system-older.log logs/system.log; echo; mkexttime ""; } > tiger-starts.txt 2>&1
fi
p=0
# cp36a (AspireSMC thread): SMC5920G-Leopard 1.6.18 writes how far a sleep got into a 4096-byte file, the rest NUL bytes
sleeptrace() { local f="$1/private/var/log/smc5920g-sleep.log"; [ -f "$f" ] && grab "$f" "$2.nul" && LC_ALL=C tr -d '\000' < "$2.nul" > "$2"; rm -f "$2.nul"; }
sleeptrace "" logs/smc5920g-sleep.log
grab /Library/Logs/panic.log logs/panic.log && p=$((p + 1))        # 10.4: every panic in one file
for dir in /Library/Logs/DiagnosticReports /Library/Logs/PanicReporter "$UHOME/Library/Logs/DiagnosticReports"; do
    if [ -d "$dir" ]; then
        for f in "$dir"/*.panic "$dir"/Kernel_*; do
            if [ -f "$f" ]; then
                if grab "$f" "logs/$(basename "$f")"; then
                    p=$((p + 1))
                fi
            fi
        done
    fi
done
echo "panic reports copied: $p" >> system.txt
PANICS=$p
if [ -f logs/kernel.log ]; then
    split_boots logs/kernel.log boots
elif [ -f logs/system.log ]; then
    split_boots logs/system.log boots        # 10.4: the kernel's lines are in system.log
fi
# 10.12+: no kernel.log - the unified log's kernel lines of this boot, and of the 40 minutes before it (the boot that
# panicked, froze or did not wake again: its lines are only there)
if [ -x /usr/bin/log ]; then
    step "Reading the kernel lines of this start-up and the one before…"
    cc_limit 240 /usr/bin/log show --last boot --style syslog --predicate 'process == "kernel"' 2>/dev/null | tail -n 40000 > logs/kernel-this-boot.txt
    [ -s logs/kernel-this-boot.txt ] || rm -f logs/kernel-this-boot.txt
    bt=$(sysctl -n kern.boottime 2>/dev/null | sed -n 's/^[^0-9]*sec = \([0-9]*\).*/\1/p')
    if [ -n "$bt" ]; then
        from=$(date -r $((bt - 2400)) '+%Y-%m-%d %H:%M:%S' 2>/dev/null)
        to=$(date -r "$bt" '+%Y-%m-%d %H:%M:%S' 2>/dev/null)
        if [ -n "$from" ] && [ -n "$to" ]; then
            cc_limit 240 /usr/bin/log show --start "$from" --end "$to" --style syslog --predicate 'process == "kernel" OR eventMessage CONTAINS "SMC5920G" OR eventMessage CONTAINS "AspireSMC"' 2>/dev/null | tail -n 20000 > logs/kernel-boot-before.txt
            [ -s logs/kernel-boot-before.txt ] || rm -f logs/kernel-boot-before.txt
        fi
    fi
    # 1529i: 10.12 and later keep the kernel's lines in the unified log only, so there was no boots/ folder and every
    # hint read from boots/boot-1.txt (sleep / wake, Bluetooth resets, start-up times, kext failures) was skipped.
    # The two files above become boot-1 (this boot) and boot-2 (the 40 minutes before it), with the old syslog
    # time stamp ("Nov 27 15:00:18 host kernel[0]: ...") those hints cut their times from.
    if [ ! -f boots/boot-1.txt ] && [ -s logs/kernel-this-boot.txt ]; then
        mkdir -p boots
        ulog2syslog < logs/kernel-this-boot.txt > boots/boot-1.txt
        [ -s logs/kernel-boot-before.txt ] && ulog2syslog < logs/kernel-boot-before.txt > boots/boot-2.txt
    fi
fi

# ---------------------------------------------------------------- radios, Bluetooth, sleep / wake (v3, 19 Nov)
# Run the collector right after a wake that left Bluetooth or WiFi dead, WITHOUT restarting first: this section is
# the state at that moment (EC radio bits, USB module, HCI controller, SMC5920G's own account of the wake).
# 1529v3d (review A2 / 8 / 14): USB power per controller and device, over-current lines, IOUSBFamily plug-in versions
step "Reading USB power and the USB plug-ins…"
{
    echo "== controller power properties (ioreg.txt: AAPL,current-* / max-port-current-in-sleep, per EHCI / UHCI node)"
    awk '/\+-o / { n = $0; sub(/^[ |]*\+-o /, "", n); c = n; sub(/.*  <class /, "", c); sub(/,.*/, "", c); sub(/  <class .*/, "", n); n = n " (" c ")" }
         /"(AAPL,current-available|AAPL,current-extra|AAPL,current-in-sleep|AAPL,max-port-current-in-sleep|AAPL,current-extra-in-sleep)" = / {
             k = $0; sub(/^[ |]*/, "", k); if (n != last) { print n; last = n } print "    " k }' ioreg.txt
    echo
    echo "== USB devices: Bus Power Available / Low Power Displayed (ioreg-usb.txt)"
    awk '/\+-o / { n = $0; sub(/^[ |]*\+-o /, "", n); sub(/  <class .*/, "", n) }
         /"(Bus Power Available|Low Power Displayed)" = / { k = $0; sub(/^[ |]*/, "", k); if (n != last) { printf "\n  %s:", n; last = n } printf "  %s", k }
         END { print "" }' ioreg-usb.txt
    echo
    echo "== over-current / not enough power lines (logs/system.log, logs/kernel.log)"
    grep -a -h -i -E 'over-?current|needs more power|not enough power|exceeds.*power|overcurrent' logs/system.log logs/kernel.log 2>/dev/null | tail -n 60 | LC_ALL=C cut -c1-220
    echo
    echo "== EHCI / UHCI PORTSC over-current bits: not readable (no shipped tool reads the controllers' port registers)"
    echo
    echo "== IOUSBFamily and its plug-ins (version side by side; a mix of releases is flagged)"
    U=/System/Library/Extensions/IOUSBFamily.kext
    fv=$(defaults read "$U/Contents/Info" CFBundleVersion 2>/dev/null)
    fm=$(stat -f %m "$U/Contents/Info.plist" 2>/dev/null)
    printf '  %-40s %s\n' IOUSBFamily "${fv:-?}"
    mix=""
    for k in "$U"/Contents/PlugIns/*.kext; do
        [ -d "$k" ] || continue
        v=$(defaults read "$k/Contents/Info" CFBundleVersion 2>/dev/null)
        printf '  %-40s %s  %s\n' "$(basename "$k" .kext)" "${v:-?}" "$(stat -f '%Sm' -t '%Y-%m-%d' "$k/Contents/Info.plist" 2>/dev/null)"
        # Apple's own releases mix plug-in versions (10.5.8: family 3.4.9, EHCI 3.4.6, UHCI 3.3.5), so a mix is a plug-in
        # written more than a day apart from the family (another installer or a kext copy put it there)
        km=$(stat -f %m "$k/Contents/Info.plist" 2>/dev/null || echo 0)
        [ -n "$fm" ] && [ $((km - fm)) -gt 86400 -o $((fm - km)) -gt 86400 ] && mix="$mix $(basename "$k" .kext)=$v"
    done
    for k in /System/Library/Extensions/AppleUSB*.kext; do
        [ -d "$k" ] && printf '  %-40s %s  (outside IOUSBFamily)\n' "$(basename "$k" .kext)" "$(defaults read "$k/Contents/Info" CFBundleVersion 2>/dev/null)"
    done
    if [ -n "$mix" ]; then echo "MIX: plug-ins written more than a day apart from IOUSBFamily $fv:$mix (dates above)"
    else echo "no mix: every plug-in was written with IOUSBFamily ${fv:-?} (versions may differ by Apple's design)"; fi
} > usb-power.txt 2>&1

step "Reading the radios, Bluetooth and the sleep and wake state…"
cc_limit 120 cc_hibernate; cc_limit 180 cc_newer_kexts "" > kexts-newer-than-system.txt 2>&1; cc_limit 150 cc_vtd; cc_bootsec "$SUDO"   # cp10d: each under a time limit (17 Dec 10.9.5 runs stopped in this step); cp1/cp3/cp7: hibernate.txt, non-stock kexts, vtd-vtx.txt
cc_limit 300 cc_patchstate; cc_limit 120 cc_nvweb; cc_limit 150 cc_devpicks; cc_limit 180 cc_extra_apps_log; cd "$OUT" || fail "cannot open $OUT"   # cp10e: back in the bundle whatever a helper did; cp10: + installers/install-extra-apps.log; cp9: root-patches/ (legacypatch read-only verbs, SIP, snapshots, KDKs), nvidia-webdriver.txt, devices.txt (card picks vs cards found)
mkdir -p radio
{
    echo "== SMC5920G radio / wake properties (ioreg) =="
    grep -E '"(smc5920g-version|wlan-radio|bt-radio|wlan-hw-radio|wlan-hw-radio-fixes|radio-gates|bt-wake|bt-state|bt-wake-cycle|bt-radio-cycles|wlan-radio-cycles|wlan-led-[a-z-]*|wake-count|last-sleep|sleep-stage|tsc-skew-wake)" = ' ioreg.txt | sed 's/^[ |]*//' |
        # 2 Dec (A15: "tsc-skew-wake" = 4294967284 is -12): ioreg prints OSNumbers unsigned; the skew is signed
        awk '/^"tsc-skew-wake" = [0-9]+$/ { v = $3; if (length(v) == 20 && substr(v, 1, 14) == "18446744073709") v = substr(v, 15) - 551616; else if (length(v) == 10 && v >= 2147483648) v -= 4294967296; print "\"tsc-skew-wake\" = " sprintf("%.0f", v) " (signed)"; next } { print }'
    echo
    echo "== Bluetooth on USB (ioreg-usb.txt: device class 224 / Broadcom / Acer Module) =="
    grep -n -i -E 'Acer Module|Bluetooth|BCM20|"bDeviceClass" = 224' ioreg-usb.txt | LC_ALL=C cut -c1-160
    echo
    echo "== Bluetooth HCI controller objects =="
    ioreg -l -w0 -r -c IOBluetoothHCIController 2>&1 | grep -E '\+-o|HCI|Power|Address|Version|IOClass' | LC_ALL=C cut -c1-200 | head -n 60
    echo
    echo "== Bluetooth kexts loaded =="
    grep -i -E 'bluetooth|brcm|broadcom' kextstat.txt
    echo
    echo "== com.apple.Bluetooth preferences (power state, assistant) =="
    defaults read /Library/Preferences/com.apple.Bluetooth 2>&1 | grep -E 'ControllerPowerState|BluetoothAutoSeek|HIDDevices|BluetoothVersionNumber' 
    echo
    echo "== blued / launchd =="
    ps axo pid,etime,command | grep -i -E '[b]lued|[a]cer-wifi-sync|[A]cer5920G|5920G Monitor' | LC_ALL=C cut -c1-160
    launchctl list 2>/dev/null | grep -i -E 'acer|5920|blued'
    if [ -n "$SUDO" ]; then
        $SUDO launchctl list 2>/dev/null | grep -i -E 'acer|5920|blued'
    fi
    echo
    echo "== AirPort =="
    for i in en0 en1 en2; do
        networksetup -getairportpower $i 2>/dev/null | grep -v -i 'not a Wi-Fi\|not an AirPort\|Error'
    done
    AP=/System/Library/PrivateFrameworks/Apple80211.framework/Versions/Current/Resources/airport
    if [ -x "$AP" ]; then
        "$AP" -I 2>&1 | head -n 20
    fi
    ifconfig -a 2>&1 | grep -E '^[a-z]|status|ether'
    # 1530d: counts only, never the names
    echo
    echo "== Wi-Fi networks (counts only) =="
    kn=""
    for e in $(networksetup -listallhardwareports 2>/dev/null | awk '/^Hardware Port: (Wi-Fi|AirPort)/ { w = 1; next } w && /^Device:/ { print $2; w = 0 }'); do
        kn=$(networksetup -listpreferredwirelessnetworks "$e" 2>/dev/null | grep -c '^	')
    done
    if [ -z "$kn" ]; then
        kn=$(defaults read /Library/Preferences/SystemConfiguration/com.apple.airport.preferences 2>/dev/null | grep -c -E '^ *"?(SSIDString|SSID_STR)"? = ')
    fi
    echo "remembered networks: ${kn:-?}"
    if [ -x "$AP" ]; then
        sc=$("$AP" -s 2>/dev/null | sed 1d | grep -c .)
        echo "networks seen in the last scan: ${sc:-0}"
    else
        echo "networks seen in the last scan: ? (no airport tool on this system)"
    fi
    echo
    echo "== acer-wifi-sync =="
    W="/Library/Application Support/Acer5920G/acer-wifi-sync.py"
    if [ -f "$W" ] && { [ "$(id -u)" = 0 ] || [ -n "$SUDO" ]; } && ! rootsafe "$W"; then
        echo "skipped acer-wifi-sync.py: not root-owned"
    elif [ -f "$W" ] && [ -x /usr/bin/python ]; then
        if [ -n "$SUDO" ]; then
            $SUDO /usr/bin/python "$W" status 2>&1 | head -n 30
        fi
        WR="$W"; [ "$(id -u)" = 0 ] && WR=$(privcopy "$W")
        if [ -n "$WR" ]; then /usr/bin/python "$WR" trace 2>&1 | head -n 60; else echo "skipped acer-wifi-sync.py: changed while checked"; fi
    else
        echo "not installed here (or no /usr/bin/python)"
    fi
    echo
    echo "== installed extras =="
    ls -la "/Library/Application Support/Acer5920G" 2>&1 | head -n 60
} > radio/state.txt 2>&1
grab /var/log/acer-wifi-sync.log radio/acer-wifi-sync.log
# sleep / wake / radio lines of every boot still in kernel.log, in order, and what user space logged about them
: > radio/kernel-wake-lines.txt
for f in logs/kernel.log logs/system.log; do      # cp21a: 10.8+ has the kernel's lines in system.log only
    if [ -f "$f" ]; then
        echo "== $f"
        LC_ALL=C grep -a -n -E 'kernel(\[0\])?: ' "$f" | LC_ALL=C grep -a -E 'Wake reason|System Sleep|System Wake|System SafeSleep|hibernate|Previous Sleep Cause|SMC5920G: (wake|sleep|lid|SATA PCS|Bluetooth|WLAN|radio|started|HPET decode)|radio button gates|Acer Module|[Bb]luetooth|HCI|AirPort|caused a wake|USBF:|USB \(|Darwin Kernel Version' | LC_ALL=C cut -c1-300 | tail -n 3000
    fi
done >> radio/kernel-wake-lines.txt
if [ -f logs/system.log ]; then
    grep -a -n -i -E 'blued|bluetooth|acer-wifi-sync|Acer5920G|5920G Monitor|hot key|lock \(|airportd|configd.*(sleep|wake)|loginwindow.*(sleep|wake)|SystemUIServer.*(bluetooth|airport)' logs/system.log | LC_ALL=C cut -c1-260 | tail -n 600 > radio/system-wake-lines.txt
fi
# 10.12+: kernel.log / system.log are gone; the unified log has the same lines
if [ -x /usr/bin/log ]; then
    cc_limit 240 /usr/bin/log show --last 6h --style syslog --predicate 'sender == "SMC5920G" OR eventMessage CONTAINS "SMC5920G" OR eventMessage CONTAINS "Wake reason" OR eventMessage CONTAINS[c] "bluetooth" OR process == "bluetoothd" OR eventMessage CONTAINS "acer-wifi-sync"' 2>/dev/null | LC_ALL=C cut -c1-300 | tail -n 3000 > radio/unified-log-6h.txt
    [ -s radio/unified-log-6h.txt ] || rm -f radio/unified-log-6h.txt
fi
pmset -g log 2>/dev/null > .pmlog; tail -n 400 .pmlog > radio/pmset-log.txt
# cp19a: the sleep, wake and start lines of the whole log, which can be far longer than 400 lines
LC_ALL=C awk '/^[0-9]/ { i = index($0, "\t"); if (i && substr($0, 1, i) ~ / (Sleep|Wake|DarkWake|Start) *\t$/) print }' .pmlog | tail -n 300 > radio/pmset-sleeps.txt; rm -f .pmlog
[ -s radio/pmset-sleeps.txt ] || rm -f radio/pmset-sleeps.txt
[ -s radio/pmset-log.txt ] || rm -f radio/pmset-log.txt
# cp29a: an app may name what keeps the laptop awake after a song, a video or somebody's device (pmset's list and its history, 10.5 to 26)
nonames() { if [ -f "$1" ]; then LC_ALL=C sed -E -e 's/named: .*/named: (left out)/' -e 's/^(.*[[:space:]]Assertions[[:space:]][^"]*)".*/\1(name left out)/' -e 's/(AssertName[" ]*[=:]).*/\1 (left out)/' -e '/^[[:space:]]+(Details|Localized)/d' "$1" > "$1.t" && mv -f "$1.t" "$1" || { echo "(left out: it could not be cleaned)" > "$1"; rm -f "$1.t"; }; fi; }
# cp29a: the network part of the hardware report without names, domains, servers and addresses (ifconfig has the addresses, shortened)
netfacts() { echo; echo "Network (kinds and link only):"; echo; cc_limit 120 system_profiler SPNetworkDataType 2>/dev/null < /dev/null | LC_ALL=C grep -E '^ *(Type|Hardware|BSD Device Name|Configuration Method|Media Options|Media Subtype|Has IP Assigned): |^ *(Ethernet|AirPort|Wi-Fi|IPv4|IPv6):$'; }
pmset -g assertions > radio/pmset-assertions.txt 2>&1
pmset -g everything > radio/pmset-everything.txt 2>&1
ioreg -l -w0 -p IOPower > radio/ioreg-power.txt 2>&1
cc_limit 600 system_profiler SPBluetoothDataType SPUSBDataType SPAirPortDataType SPPowerDataType > radio/system-profiler.txt 2>&1; netfacts >> radio/system-profiler.txt 2>&1

# ---------------------------------------------------------------- more of this system (v3)
step "Collecting the hardware report, crash reports and installer logs…"
cc_limit 600 system_profiler SPHardwareDataType SPSoftwareDataType SPDisplaysDataType SPAudioDataType SPSerialATADataType SPParallelATADataType SPCardReaderDataType SPMemoryDataType $XEXT > system-profiler.txt 2>&1
[ -n "$QUICK" ] && note "quick: the extensions list (SPExtensionsDataType) skipped from system-profiler.txt"
{ df -h; echo; mount; } > disks.txt 2>&1
# 1530d: what fills each system's disk (du -sxk, largest first, MB), 60 s at most per volume; under 5 GB free -> hints
dvol() {      # dvol <volume root> <label>
	r=${1%/}; t=.du$3.txt; lb=$2; vr=$1
	set --
	for p in "$r/private/var/vm" "$r/private/var/folders" "$r/Library/Caches" "$r/System/Library/Caches" "$r/.Spotlight-V100" \
	         "$r/.fseventsd" "$r/Library/Logs" "$r/private/var/log" "$r"/Users/*/Library/Caches "$r"/Users/*/Library/Logs \
	         "$r"/Users/*/.Trash "$r/Library/Updates" "$r/Library/Application Support/Acer5920G" \
	         "$r/Library/Application Support/Acer5920G/EFI-Installer"; do
		{ [ -e "$p" ] || { [ -n "$SUDO" ] && $SUDO test -e "$p"; }; } && set -- "$@" "$p"
	done
	echo; echo "== $lb: largest folders (MB)"
	[ $# -gt 0 ] || { echo "   none of the folders found"; return 0; }
	$SUDO du -sxk "$@" > "$t" 2>/dev/null &
	pid=$!; n=0
	while kill -0 $pid 2>/dev/null && [ $n -lt 60 ]; do sleep 1; n=$((n + 1)); done
	if kill -0 $pid 2>/dev/null; then
		kill $pid 2>/dev/null || $SUDO kill $pid 2>/dev/null; wait $pid 2>/dev/null
		echo "   (stopped after 60 s: the list below is the part du finished)"
	fi
	wait $pid 2>/dev/null
	sort -rn "$t" | awk -F'\t' '{ printf "%9.1f  %s\n", $1 / 1024, $2 }'
	rm -f "$t"
	f=$(df -k "$vr" 2>/dev/null | awk 'NR == 2 { printf "%.1f", $4 / 1048576 }')
	echo "   free: ${f:-?} GB"
	[ -n "$f" ] && awk -v f="$f" 'BEGIN { exit !(f < 5) }' && echo "$lb volume has only $f GB free" >> .lowdisk.txt
	return 0
}
: > .lowdisk.txt
# cp21a (El Capitan 24 Dec: 130 s here): every volume at the same time, 60 s for all of them together
tk() { [ -d "$OUT" ] && echo "part: $1 ($(date +%H:%M:%S))" >> "$OUT/collector.txt" 2>/dev/null; return 0; }
tk "hardware report done"
DVN=1; DVP=""
dvol / "$(os_name "$(sw_vers -productVersion 2>/dev/null)") (this system)" 1 > .dv1.txt 2>&1 &
DVP=$!
	for v in "$VOLUMES"/*; do
		[ -f "$v/System/Library/CoreServices/SystemVersion.plist" ] || continue
		[ "$v" -ef / ] && continue
		[ -e "$v/System/Installation/Packages" ] && continue
		DVN=$((DVN + 1))
		dvol "$v" "$(os_name "$(defaults read "$v/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null)") ($(basename "$v"))" $DVN > .dv$DVN.txt 2>&1 &
		DVP="$DVP $!"
	done
wait $DVP
n=1; while [ $n -le $DVN ]; do cat .dv$n.txt; rm -f ".dv$n.txt"; n=$((n + 1)); done >> disks.txt 2>&1
tk "folder sizes done"
sysctl kern.version kern.boottime kern.sleeptime kern.waketime kern.hibernatemode kern.bootargs vm.swapusage > sysctl-kern.txt 2>&1
# 19 Nov: display.txt - what About This Mac's "13-inch" comes from (the panel's EDID says 33 x 21 cm = 15.4")
{
	echo "== CoreGraphics: screen size (mm), pixels, ids, modes"
	cc_display_modes   # cp1
	ioreg -lw0 -r -c IODisplayConnect 2>/dev/null | grep -i "override-no-connect\|DisplayProductName" | LC_ALL=C cut -c1-200
	echo "== display overrides for the panel's vendor (4ca3)"
	ls -la /System/Library/Displays/Overrides/DisplayVendorID-4ca3 /System/Library/Displays/Contents/Resources/Overrides/DisplayVendorID-4ca3 2>&1
	echo "== IODisplay"
	ioreg -lw0 -r -c AppleBacklightDisplay 2>/dev/null | grep -i "ImageSize\|IODisplayAttributes\|DisplayProductID\|DisplayVendorID\|IODisplayPrefsKey\|AppleDisplayType\|IODisplayEDID"
	ioreg -lw0 -r -c AppleDisplay 2>/dev/null | grep -i "ImageSize\|DisplayProductID\|DisplayVendorID"
	# 21 Nov (on request): the profile WindowServer uses and its
	# blue colorant (the EDID's blue 0.155 / 0.155 turned every blue purple), and whether the override carries the EDID
	echo "== display override: IODisplayEDID (21 Nov sRGB description)"
	for f in /System/Library/Displays/Overrides/DisplayVendorID-4ca3/DisplayProductID-3945 \
	         /System/Library/Displays/Contents/Resources/Overrides/DisplayVendorID-4ca3/DisplayProductID-3945 \
	         /Library/Displays/Contents/Resources/Overrides/DisplayVendorID-4ca3/DisplayProductID-3945; do
		[ -f "$f" ] && echo "$f: $(grep -c IODisplayEDID "$f") IODisplayEDID key(s)"
	done
	echo "== colour profile in use for the main display"
	if [ -x /usr/bin/python ]; then
		/usr/bin/python -c 'import Quartz, struct
d = Quartz.CGMainDisplayID(); cs = Quartz.CGDisplayCopyColorSpace(d)
f = getattr(Quartz, "CGColorSpaceCopyICCData", None) or getattr(Quartz, "CGColorSpaceCopyICCProfile", None)
b = f(cs) if f else None
if b is None: b = ""
else:
    r = b.bytes()
    b = r.tobytes() if hasattr(r, "tobytes") else str(r)
if len(b) < 132:
    print("no ICC data from CoreGraphics")
else:
    n = struct.unpack(">I", b[128:132])[0]; t = {}
    for i in range(min(n, 80)):
        sig, off, ln = struct.unpack(">4sII", b[132 + 12 * i:144 + 12 * i]); t[sig] = b[off:off + ln]
    desc = t.get(b"desc", b"")
    name = desc[12:12 + struct.unpack(">I", desc[8:12])[0]].rstrip(b"\0") if desc[:4] == b"desc" else desc[:60]
    def xy(k):
        v = t.get(k, b"")
        if len(v) < 20: return "?"
        X, Y, Z = [struct.unpack(">i", v[8 + 4 * j:12 + 4 * j])[0] / 65536.0 for j in range(3)]
        s = X + Y + Z
        return "%.3f / %.3f" % (X / s, Y / s) if s else "?"
    print("%s (%d bytes): red %s, green %s, blue %s (PCS; sRGB blue 0.156 / 0.066, the old EDID blue 0.167 / 0.191 = purple), vcgt %s" % (name, len(b), xy(b"rXYZ"), xy(b"gXYZ"), xy(b"bXYZ"), b"vcgt" in t))' 2>/dev/null \
			|| echo "colour profile: this system's Python can't read it from CoreGraphics (Python 2.5 on 10.5 or no ICC call); see the ColorSync folder below"
	fi
	ls -la /Library/ColorSync/Profiles/Displays 2>/dev/null | head -n 12
	echo "== system_profiler"
	cc_limit 240 system_profiler SPDisplaysDataType 2>&1
} > display.txt 2>&1
# 19 Nov 14:20: cpu-pm.txt - which C-states the platform plug-in hands to AppleIntelCPUPowerManagement. The plug-in
# reads CStateOverride / CStateDemotionDict from its per-model plist and can switch single C-states off.
{
	R=/System/Library/Extensions/IOPlatformPluginFamily.kext/Contents/PlugIns/ACPI_SMC_PlatformPlugin.kext/Contents
	for f in "$R/Resources/MacBookPro4_1.plist" "$R/Resources/MacBookPro5_1.plist"; do
		echo "== $f"; if [ -f "$f" ]; then cat "$f"; else echo "missing"; fi
	done
	echo "== Info.plist keys with CState"; grep -n -i -A3 "cstate" "$R/Info.plist" 2>/dev/null | head -n 60
	echo "== ioreg ACPI_SMC_PlatformPlugin"; ioreg -rc ACPI_SMC_PlatformPlugin -l -w 0 2>/dev/null | head -n 120
	echo "== ioreg AppleLPC"; ioreg -rc AppleLPC -l -w 0 2>/dev/null | head -n 40
	echo "== ioreg AppleIntelCPUPowerManagement"; ioreg -rc AppleIntelCPUPowerManagement -l -w 0 2>/dev/null | head -n 60
	echo "== ioreg AppleACPICPU (first)"; ioreg -rc AppleACPICPU -l -w 0 2>/dev/null | head -n 60
} > cpu-pm.txt 2>&1
# 19 Nov 17:25: audio.txt - for the native AppleHDA variants (config-applehda-108): does this system's AppleHDA carry
# the byte patterns AppleALC patches (checked so far against 10.9.5's 2.6.3f4; 13F1911 has 2.6.3f7), and what loaded.
{
	H=/System/Library/Extensions/AppleHDA.kext/Contents/MacOS/AppleHDA
	echo "== AppleHDA"; ls -l "$H" 2>&1; /usr/bin/shasum "$H" 2>/dev/null
	if [ -x /usr/bin/python ]; then
		/usr/bin/python -c 'import sys,binascii
d=open(sys.argv[1],"rb").read()
for k in ("8b19d411","8319d411","8419d411"): sys.stdout.write("%s x%d\n" % (k, d.count(binascii.unhexlify(k))))' "$H" 2>&1
	fi
	echo "== loaded"; cc_kgrep -i -E "HDA|ALC|Lilu|IOAudio|DspFunc"
	echo "== HDEF"; ioreg -rn HDEF -l -w 0 2>/dev/null | grep -i -E "layout|IOHDACodec|IOAudioEngine|PinConfig|AppleHDA|VoodooHDA|class" | head -n 60
	echo "== log"; grep -i -E "AppleALC|AppleHDA|Sound assertion|VoodooHDA|HDEF" /var/log/system.log 2>/dev/null | tail -n 60
	# 19 Nov 22:40: every widget of the sound chip as it is now (pins, routing, amplifiers), read through AppleALC's verb
	# client by the menu bar app - shows whether the subwoofer pin (0x16) really got switched on. AppleHDA only.
	echo "== codec (AspireSMC --codec-dump)"
	for A in "/Applications/AspireSMC.app" "$UHOME/Applications/AspireSMC.app"; do
		[ -x "$A/Contents/MacOS/Acer5920GMonitor" ] || continue
		if [ "$(id -u)" = 0 ] && ! rootsafe "$A/Contents/MacOS/Acer5920GMonitor"; then
			echo "skipped ${A#$UHOME/}: not root-owned"; continue
		fi
		AX="$A/Contents/MacOS/Acer5920GMonitor"
		if [ "$(id -u)" = 0 ]; then AX=$(privcopy "$AX") || { echo "skipped AspireSMC: changed while checked"; continue; }; fi
		"$AX" --codec-dump 2>&1; break
	done
	echo "== AspireSMC preferences"; udefaults read org.acer5920g.monitor 2>&1 | head -n 40
	echo "== Bluetooth audio and AirPods: bluetooth.txt"
} > audio.txt 2>&1
# 19 Nov 14:00: webcam.txt - owner: QuickTime records only at Medium, Photo Booth spins, FaceTime no picture.
# Descriptors, current PROBE / COMMIT, what the camera answers to every frame size / rate (PROBE only, nothing is
# committed, skipped while an application streams) and the auto-kick agent's log of earlier attempts.
{
	UP=""
	for d in "$(dirname "$0")/Extras/webcam" "$(dirname "$0")/webcam" "$(dirname "$0")/../Extras/webcam" \
	         "$UHOME/Library/Application Support/Aspire5920G" "$UHOME/Library/Application Support/Acer5920G" \
	         "/Library/Application Support/Acer5920G/webcam" "/Library/Application Support/Acer5920G"; do
		[ -z "$UP" ] && [ -f "$d/uvc-probe.py" ] || continue
		if [ "$(id -u)" = 0 ] && ! rootsafe "$d/uvc-probe.py"; then echo "skipped uvc-probe.py: not root-owned"; continue; fi
		UP="$d/uvc-probe.py"
	done
	# 21 Nov: UVC5920G (EFI) edits the host's copy of the camera's descriptors: 640x480 hidden, so apps use 352x288
	uvcp=$(ioreg -l -w0 -r -c IOUSBDevice 2>/dev/null | sed -n 's/.*"uvc5920g" = "\(.*\)"/\1/p' | head -n 1)
	echo "== UVC5920G (descriptor edit): ${uvcp:-no edit on this start}"
	# 26 Nov: it edits the camera's descriptors once at start and then lets itself unload, so kextstat not listing it
	# is normal when the edit line above is there
	cc_kgrep -i UVC5920G; CC_KR=$?      # cp10u: 2 = kextstat timed out (note printed, no verdict)
	if [ "$CC_KR" != 1 ]; then :
	elif [ -n "$uvcp" ]; then echo "   UVC5920G did its edit at start and then unloaded (normal)"
	else echo "   UVC5920G not loaded (10.11+, uvc5920g=off, or not in this config)"; fi
	echo "== UVC5920GCtl (UVC5920G 1.4.0+ control service)"; ioreg -r -c UVC5920GCtl -l 2>/dev/null | grep . || echo "   (none: UVC5920G older than 1.4.0 or not loaded)"
	sysctl -n kern.bootargs 2>/dev/null | tr ' ' '\n' | grep '^uvc5920g=' | sed 's/^/   boot-arg /'
	if [ -n "$UP" ] && [ "$(id -u)" = 0 ]; then
		UP=$(privcopy "$UP") || { echo "skipped uvc-probe.py: changed while checked"; UP=""; }
	fi
	echo "== uvc-probe: ${UP:-not found}"
	if [ -n "$UP" ] && [ -x /usr/bin/python ]; then
		/usr/bin/python "$UP" --survey 2>&1 | head -n 200
	else
		echo "no /usr/bin/python (10.6 - 12.2 have it) or no uvc-probe.py"
	fi
	echo "== auto-kick agent"
	launchctl list 2>/dev/null | grep -i uvc
	for l in "$UHOME/Library/Logs/uvc-autokick.log" "$UHOME/Library/Logs/uvc-autokick.err"; do
		if [ -f "$l" ]; then echo "-- $l (last 150 lines)"; tail -n 150 "$l"; fi
	done
	# 3 Dec 1529w (patterns 4): Photo Booth can restore a saved camera format that the edited descriptors no longer list
	echo "== Photo Booth preferences"
	udefaults read com.apple.PhotoBooth 2>&1 | head -n 60
	[ -d /Library/Extensions/UVC5920G.kext ] && echo "== /Library/Extensions/UVC5920G.kext (10.9 copy): $(defaults read /Library/Extensions/UVC5920G.kext/Contents/Info CFBundleShortVersionString 2>/dev/null)"
	echo "== VDCAssistant / camera lines of this boot"
	grep -i -E "VDCAssistant|USBVideo|UVC|CMIO|Photo Booth|avconferenced|QTKitServer" /var/log/system.log 2>/dev/null | grep -v -i python | tail -n 60
} > webcam.txt 2>&1
# 1530c: the camera programs' own crash / hang reports, the 3 newest of each, copied to crash/ (read as the logged-in
# user: Collect Logs runs as root) and one line each in webcam.txt (date, program, exception, reason)
ucat() { if [ "$UHOME" != "$HOME" ]; then sudo -H -u "$CU" cat "$1" 2>/dev/null; else cat "$1" 2>/dev/null; fi; }
echo "== Camera app crash reports" >> webcam.txt
: > .ccr.txt
for a in "Photo Booth" FaceTime VDCAssistant AppleCameraAssistant; do
	for dir in "$UHOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports "$UHOME/Library/Logs/CrashReporter"; do
		[ -d "$dir" ] && ls -t "$dir" 2>/dev/null | grep -E "^${a}_.*\.(crash|hang|spin)\$" | sed "s#^#$dir/#"
	done > .ccr1.txt
	while IFS= read -r f; do echo "$(stat -f %m "$f" 2>/dev/null || echo 0) $f"; done < .ccr1.txt | sort -rn | head -n 3 | LC_ALL=C cut -d' ' -f2- >> .ccr.txt
done
rm -f .ccr1.txt
if [ -s .ccr.txt ]; then
	mkdir -p crash
	while IFS= read -r f; do
		b=$(basename "$f")
		ucat "$f" > "crash/$b"; [ -s "crash/$b" ] || grab "$f" "crash/$b" || { rm -f "crash/$b"; continue; }
		LC_ALL=C awk -v d="$(echo "$b" | sed 's/^[^_]*_\([0-9][0-9-]*[0-9]\).*/\1/')" -v n="${b%%_*}" '
			/^Exception Type:/ && t == "" { t = $0 }
			/^Exception Codes:/ && r == "" { r = $0 }
			/^Crashed Thread:/ && c == "" { c = $0 }
			a == 1 && i == "" && NF { i = $0; a = 2 }
			/^Application Specific Information:/ && a == 0 { a = 1 }
			END { x = (r != "") ? r : ((c != "") ? c : i); if (t == "") t = "Exception Type: - (hang / spin report)"
			      print "   " d "  " n "  " t "  " substr(x, 1, 160) }' "crash/$b" >> webcam.txt
	done < .ccr.txt
	rmdir crash 2>/dev/null
else
	echo "   none in either DiagnosticReports folder" >> webcam.txt
fi
rm -f .ccr.txt
# ---------------------------------------------------------------- every device (v5)
step "Listing every device: PCI, USB, ACPI, disks, network, input, battery…"
{
	echo "Every device the I/O Registry has, with the driver bound to it. NO DRIVER: nothing in this OS X uses it."
	echo "busy = how long the device's registry entry was busy (matching and starting drivers) since start-up."
	echo
	awk "$DEVICES_AWK" ioreg.txt 2>&1
	echo
	echo "== disks (diskutil info)"
	for dk in $(diskutil list 2>/dev/null | awk '/^\/dev\/disk[0-9]+/ { d = $1; sub(/^\/dev\//, "", d); sub(/[^a-z0-9].*$/, "", d); print d }'); do
		echo "-- $dk"
		diskutil info "$dk" 2>/dev/null | grep -E 'Device / Media Name|Media Name|Protocol|SMART Status|Solid State|Total Size|Disk Size|Internal|Removable Media|Ejectable|Device Location' | sed 's/^ *//'
	done
	echo
	echo "== network ports"
	networksetup -listallhardwareports 2>/dev/null | grep -E 'Hardware Port|Device|Ethernet Address'
	for i in $(ifconfig -l 2>/dev/null); do
		case $i in en*|fw*) echo "-- $i: $(ifconfig "$i" 2>/dev/null | grep -E 'status:|media:|inet ' | sed 's/^[[:space:]]*//' | tr '\n' ';')" ;; esac
	done
	echo
	echo "== input devices (keyboard, trackpad, HID)"
	grep -E '<class (ApplePS2[A-Za-z]*|VoodooPS2[A-Za-z]*|AppleUSB[A-Za-z]*Keyboard[A-Za-z]*|IOUSBHIDDriver|IOHIDInterface|AppleHIDKeyboardEventDriver[A-Za-z]*|IOHIDEventService[A-Za-z]*|AppleMultitouch[A-Za-z]*|IOBluetoothHIDDriver[A-Za-z]*|AppleBluetoothHIDKeyboard|BNBMouseDevice|BNBTrackpadDevice|AppleHSBluetoothDevice)' ioreg.txt | sed 's/^[ |]*+-o //; s/, id 0x[0-9a-f]*//; s/, busy [0-9]* (\([0-9]*\) ms)/ busy \1 ms/; s/, retain [0-9]*//' | LC_ALL=C cut -c1-140 | sort | uniq -c
	echo
	echo "== battery and AC (AppleSmartBattery)"
	ioreg -r -c AppleSmartBattery -l -w0 2>/dev/null | grep -E '"(DesignCapacity|MaxCapacity|CurrentCapacity|CycleCount|DesignCycleCount9C|Voltage|Amperage|InstantAmperage|IsCharging|ExternalConnected|ExternalChargeCapable|FullyCharged|Temperature|DeviceName|Manufacturer|PermanentFailureStatus|TimeRemaining|AvgTimeToEmpty)" = ' | sed 's/^[ |]*//'
	echo
	echo "== graphics"
	cc_limit 240 system_profiler SPDisplaysDataType 2>/dev/null | grep -E 'Chipset Model|Type:|Bus:|VRAM|Vendor|Device ID|Revision ID|ROM Revision|Resolution|Pixel Depth|Main Display|Mirror|Online|Built-In|Connection Type|Display Type|Quartz Extreme|Core Image' | sed 's/^ *//'
	echo
	echo "== kexts that did not load or link in this boot"
	# 1529v (log pass F6): in the boot log only the kernel's / kextd's / kextcache's lines (mapspushd "Failed to load
	# announcements document", VacuumTube "failed to load: Connection closed" were counted); dmesg is the kernel's own
	for f in dmesg.txt boots/boot-1.txt; do
		[ -f "$f" ] || continue
		if [ "$f" = dmesg.txt ]; then cat "$f"; else grep -a -E 'kernel\[0\]|kernel:|kextd|kextcache' "$f"; fi |
			grep -a -i -E 'failed to load|link failed|Relocation failed|not loadable|Can.t load kext|dependency .* (not found|failed)|library kext .* not found|could not be loaded|0xdc00[0-9a-f]{4}' | grep -a -v -E 'CoreData|coreduetd|\.omo|fseventsd|mapspushd|announcements' | LC_ALL=C cut -c1-220
	done | sort | uniq -c | sort -rn | head -n 40
	echo
	# 1529v (log pass F5, 10.8.5: 93,989 "decmpfs ... compressed file of unregistered type 7/8" lines): who has files open
	# on the other volumes (an older release reading a newer one's LZVN-compressed files)
	if grep -a -q 'decmpfs.*unregistered type' /var/log/system.log 2>/dev/null; then
		echo "== open files on /Volumes (decmpfs: unregistered compression type in system.log)"
		limited 30 $SUDO lsof -l -n +c 0 2>/dev/null | grep ' /Volumes/' | head -n 50
		echo
	fi
	# 1529v (log pass F8, 10.9.5: "launchctl: Dubious ownership ... SIMBL.Agent.plist" every 20 s): who runs launchctl
	if grep -a -q 'launchctl.*Dubious ownership' /var/log/system.log 2>/dev/null; then
		echo "== launchctl and its parent (5 samples, 4 s apart; Dubious ownership lines in system.log)"
		for i in 1 2 3 4 5; do
			ps -axo pid=,ppid=,command= 2>/dev/null | awk '$3 ~ /launchctl$/' | while read -r lp lpp lc; do
				echo "$(date '+%H:%M:%S') launchctl pid $lp: $lc | parent $lpp: $(ps -o command= -p "$lpp" 2>/dev/null)"
			done
			[ $i = 5 ] || sleep 4
		done
		echo
	fi
	echo "== third-party kexts: kexts-third-party.txt"
} > devices.txt 2>&1

# ---------------------------------------------------------------- sound, more of it (v5)
{
	echo "== outputs and inputs (system_profiler, every device)"
	cc_limit 240 system_profiler SPAudioDataType 2>&1
	echo "== volume (output 0-100, input, alert, muted)"
	osascript -e 'get volume settings' 2>&1
	echo "== audio engines (state 1 = running, sample rate, channels, users)"
	ioreg -r -c IOAudioEngine -l -w0 2>/dev/null | grep -E '<class |"IOAudioEngine(Description|State|GlobalUniqueID|NumActiveUsers|OutputSampleLatency|InputSampleLatency|NumSampleFramesPerBuffer|Direction)" = |"IOAudioSampleRate" = |"IOAudioStreamFormat" = ' | sed 's/^[ |]*//' | LC_ALL=C cut -c1-200
	echo "== audio controls (volume in dB / steps, mute, output / input selector: ispk speaker, hdpn headphones, imic mic, ...)"
	ioreg -r -c IOAudioControl -l -w0 2>/dev/null | grep -E '<class |"IOAudioControl(Type|SubType|Usage|ChannelName|Value|ChannelID)" = |"IOAudioLevelControl(MinValue|MaxValue|MinDB|MaxDB)" = |"IOAudioSelectorControlAvailableSelections" = ' | sed 's/^[ |]*//; s/, id 0x[0-9a-f]*,.*>/>/' | LC_ALL=C cut -c1-220 | head -n 260
	echo "== VoodooHDA (when it is the driver)"
	cc_kgrep -q -i voodoohda; CC_KR=$?
	if [ "$CC_KR" = 2 ]; then echo "unknown (kextstat timed out)"
	elif [ "$CC_KR" = 0 ]; then
		ioreg -r -c VoodooHDADevice -l -w0 2>/dev/null | grep -v -E '"IOInterrupt|IODeviceMemory' | head -n 120
		defaults read /Library/Preferences/org.voodoo.VoodooHDA 2>&1 | head -n 40
	else
		echo "not loaded"
	fi
	echo "== coreaudiod, HAL, AppleHDA and sound lines of this boot"
	if [ -f logs/system.log ]; then
		grep -a -i -E 'coreaudiod|HALC|HALS_|AudioComponent|AppleHDA|IOAudio|AudioDevice|Sound assertion|VoodooHDA|AppleALC|audio' logs/system.log | grep -v -E 'Sandbox: coreaudiod.*Plug-Ins/Components' | LC_ALL=C cut -c1-250 | tail -n 200
	fi
	if [ -x /usr/bin/log ]; then
		cc_limit 240 /usr/bin/log show --last 6h --style syslog --predicate 'process == "coreaudiod" OR eventMessage CONTAINS "AppleHDA" OR eventMessage CONTAINS "AppleALC" OR eventMessage CONTAINS "AspireSMC: audio" OR eventMessage CONTAINS "AspireSMC: subwoofer"' 2>/dev/null | LC_ALL=C cut -c1-250 | tail -n 400
	fi
	echo "== AspireSMC audio, subwoofer and AirPods lines"
	grep -a -h -E 'AspireSMC: (audio|subwoofer|AirPods|volume)' logs/system.log 2>/dev/null | LC_ALL=C cut -c1-400 | sed 's/[.][.]:[0-9A-F][0-9A-F]:[0-9A-F][0-9A-F]/(address)/g' | tail -n 600
} >> audio.txt 2>&1

# ---------------------------------------------------------------- Bluetooth and AirPods (v5)
step "Reading Bluetooth and AirPods…"
{
	echo "== controller and every paired device (system_profiler)"
	cc_limit 240 system_profiler SPBluetoothDataType 2>&1
	echo "== AirPods as AspireSMC last read them (its PodsState)"
	ps=$(udefaults read org.acer5920g.monitor PodsState 2>/dev/null)
	if [ -n "$ps" ]; then
		echo "raw: $ps"
		now=$(( $(date +%s) - 978307200 ))
		echo "$ps" | awk -v now="$now" 'BEGIN { FS = ";" }
		function pc(v) { return v < 0 ? "-" : v "%" }
		function ear(v) { return v == 0 ? "in ear" : v == 1 ? "out of ear" : v == 2 ? "in the case" : "unknown" }
		function oo(v) { return v == 1 ? "on" : v == 2 ? "off" : "unknown" }
		{ for (i = 1; i <= NF; i++) { k = $i; sub(/=.*/, "", k); v = $i; sub(/^[^=]*=/, "", v); V[k] = v } }
		END {
			l = V["link"]
			printf "link: %s\n", (l == -1 ? "no IOBluetooth" : (l == 0 ? "no AirPods connected" : (l == 1 ? "opening" : (l == 2 ? "talking to the AirPods" : (l == 3 ? "open failed, retrying" : (l == 4 ? "connected, not paired on this system" : (l == 5 ? "another device has them" : l)))))))
			if (V["t"] != "") printf "read: %d s ago\n", now - V["t"]
			if (V["b"] == "") exit
			printf "name: %s  model: %s  firmware: %s  last error: %s\n", V["name"], V["model"], V["fw"], V["err"]
			split(V["b"], b, ","); split(V["c"], c, ","); split(V["e"], e, ",")
			printf "battery: left %s%s, right %s%s, case %s%s\n", pc(b[1]), (c[1] == 1 ? " charging" : ""), pc(b[2]), (c[2] == 1 ? " charging" : ""), pc(b[3]), (c[3] == 1 ? " charging" : "")
			printf "ears: primary %s, secondary %s\n", ear(e[1]), ear(e[2])
			m = V["m"]; printf "listening mode: %s\n", (m == 1 ? "off" : (m == 2 ? "noise cancellation" : (m == 3 ? "transparency" : (m == 4 ? "adaptive" : "unknown"))))
			printf "conversation awareness: %s, adaptive strength: %s, allow off: %s, one bud ANC: %s, volume swipe: %s, adaptive volume: %s, tone volume: %s\n", oo(V["ca"]), (V["st"] < 0 ? "-" : V["st"]), oo(V["off"]), oo(V["one"]), oo(V["sw"]), oo(V["av"]), (V["tone"] < 0 ? "-" : V["tone"])
		}'
	else
		echo "no PodsState (AspireSMC not installed or never saw AirPods)"
	fi
	echo "== known devices (names, class, vendor / product; no keys)"
	defaults read /Library/Preferences/com.apple.Bluetooth DeviceCache 2>/dev/null | grep -i -E '^ *"?[0-9a-f]{2}-[0-9a-f]{2}-|^ *(Name|displayName|ClassOfDevice|VendorID|ProductID|BatteryPercent[A-Za-z]*|Manufacturer|LMPVersion|LastInquiryUpdate|LastNameUpdate|PageScanMode) = ' | head -n 120
	echo "== paired devices"; defaults read /Library/Preferences/com.apple.Bluetooth PairedDevices 2>&1 | head -n 20
	echo "== controller power and settings"; defaults read /Library/Preferences/com.apple.Bluetooth 2>/dev/null | grep -E 'ControllerPowerState|BluetoothAutoSeek|DaemonControllersConfigurationKey|BluetoothVersionNumber' 
	echo "== Bluetooth audio settings (BluetoothAudioAgent)"
	udefaults read com.apple.BluetoothAudioAgent 2>&1 | head -n 20
	defaults read /Library/Preferences/com.apple.BluetoothAudioAgent 2>&1 | head -n 20
	echo "== HCI controller and the USB module (Acer Module / BCM2045)"
	grep -E '<class (IOBluetooth[A-Za-z]*|BroadcomBluetooth[A-Za-z]*|AppleUSBBluetooth[A-Za-z]*|CSRBluetooth[A-Za-z]*)' ioreg.txt | sed 's/^[ |]*+-o //; s/, id 0x[0-9a-f]*//' | LC_ALL=C cut -c1-160
	echo "== resets and suspend / resume of the Bluetooth module in this boot"
	grep -a -c '\[DoDeviceReset\] --' boots/boot-1.txt 2>/dev/null | sed 's/^/resets: /'
	grep -a -E 'DoDeviceReset|HubReset -- exit|ReEnumerateDevice|ClearPipeStall|SuspendDevice|kIOReturnNotResponding|Bluetooth radio' boots/boot-1.txt 2>/dev/null | LC_ALL=C cut -c1-200 | tail -n 40
	echo "== Bluetooth, audio over Bluetooth (A2DP / AVRCP / HFP) and AirPods lines of this boot"
	grep -a -i -E 'blued|bluetoothaudiod|BluetoothAudioAgent|AVRCP|A2DP|HFP|SCO|AirPods|IOBluetooth|Bluetooth' logs/system.log 2>/dev/null | grep -v -E 'IOBluetoothHostControllerUSBTransport\]\[(start|SuspendDevice)' | LC_ALL=C cut -c1-250 | tail -n 300
	if [ -x /usr/bin/log ]; then
		cc_limit 240 /usr/bin/log show --last 6h --style syslog --predicate 'process == "bluetoothd" OR process == "bluetoothaudiod" OR process == "blued" OR eventMessage CONTAINS "AirPods"' 2>/dev/null | LC_ALL=C cut -c1-250 | tail -n 600
	fi
} > bluetooth.txt 2>&1
cc_eco; cd "$OUT" || fail "cannot open $OUT"      # cp45a: ecosystem.txt

# newest 30 crash / hang reports of any process (panics are copied above). 32 (21 Nov 06:15 logs): "Photo Booth_...crash"
# was never copied - the name has a space and the old for-loop split it; and the 25 came from the first folder only
c=0
for dir in /Library/Logs/DiagnosticReports "$UHOME/Library/Logs/DiagnosticReports" /Library/Logs/CrashReporter "$UHOME/Library/Logs/CrashReporter"; do
    [ -d "$dir" ] && ls -t "$dir" 2>/dev/null | grep -E '\.(crash|crash[.]log|hang|spin|diag|ips)$' | head -n 40 | sed "s#^#$dir/#"
done > .cr.txt
while IFS= read -r f; do
    [ -f "$f" ] && echo "$(stat -f %m "$f" 2>/dev/null || echo 0) $f"
done < .cr.txt | sort -rn | head -n 30 | LC_ALL=C cut -d' ' -f2- > .cr2.txt
while IFS= read -r f; do
    grab "$f" "logs/$(basename "$f")" && c=$((c + 1))
done < .cr2.txt
rm -f .cr.txt .cr2.txt
echo "crash / hang reports copied: $c" >> system.txt
tk "display, sound, camera and crash reports done"
cc_limit 150 cc_crashlist   # cp10v: crashes/all-reports.txt, every process, 7 days
for f in /var/log/install.log /var/log/kernel.log.1.bz2 /var/log/system.log.1.bz2 /var/log/windowserver.log /var/log/windowserver_last.log /var/log/fsck_hfs.log /var/log/appfirewall.log /var/log/kextd.log "$UHOME/Library/Logs/5920G-make-installer-usb.log" "$UHOME/Library/Logs/5920G-install-efi.log" "$UHOME/Library/Logs/5920G-install-all-extras.log"; do
    if [ -f "$f" ]; then
        grab "$f" "logs/$(basename "$f")"
    fi
done

# ---------------------------------------------------------------- AspireSMC, SMC5920G, installers, extras (v4)
step "Reading the versions of OpenCore, the laptop profile, the drivers and AspireSMC…"
key() {          # bundle key (PlistBuddy 10.5+, defaults on 10.4)
    if [ -x /usr/libexec/PlistBuddy ]; then /usr/libexec/PlistBuddy -c "Print :$2" "$1/Contents/Info.plist" 2>/dev/null
    else defaults read "$1/Contents/Info" "$2" 2>/dev/null; fi
}
bundle() {       # one line per bundle: path, version, binary checksum, architectures
    b=$1
    [ -d "$b" ] || return 0
    e="$b/Contents/MacOS/$(key "$b" CFBundleExecutable)"
    printf '  %-62s %-8s %s  %s\n' "$b" "$(key "$b" CFBundleShortVersionString)" "$(md5 -q "$e" 2>/dev/null | LC_ALL=C cut -c1-12)" \
        "$(file -b "$e" 2>/dev/null | sed 's/Mach-O //g' | tr '\n' ' ' | LC_ALL=C cut -c1-90)"
}
grep -v 'com\.apple\.' kextstat.txt > kexts-third-party.txt
{
    echo "collected: $(date)"
    echo "system: $(sw_vers -productName 2>/dev/null) $(sw_vers -productVersion 2>/dev/null) ($(sw_vers -buildVersion 2>/dev/null)), Darwin $(uname -r), $(uname -m)"
    echo "kernel: $(sysctl -n kern.version 2>/dev/null | head -n 1)"
    echo "SMBIOS: $(sysctl -n hw.model 2>/dev/null)   CPU: $(sysctl -n machdep.cpu.brand_string 2>/dev/null)   RAM: $(( $(sysctl -n hw.memsize 2>/dev/null || echo 0) / 1048576 )) MB"
    echo "boot-args: $(sysctl -n kern.bootargs 2>/dev/null)"
    for v in acer5920g-config acer5920g-opencore acer5920g-model 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version csr-active-config; do
        echo "nvram $v: $(nvram "$v" 2>/dev/null | LC_ALL=C cut -f2- | LC_ALL=C cut -c1-120)"
    done
    [ -x /usr/bin/csrutil ] && echo "SIP: $(csrutil status 2>/dev/null | head -n 1)"
    echo "uptime: $(uptime 2>/dev/null)"
    echo
    echo "== kexts of this EFI (loaded, with versions)"
    grep -i -E 'SMC5920G|VirtualSMC|FakeSMC|Lilu|AppleALC|VoodooHDA|VoodooPS2|VoodooSDHC|ACPIBattery|ACPIBacklight|NullCPU|Sinetek|AirPort|Brcm|IO80211|USBInjectAll|CPUFriend|Whatever|NVIDIA|GeForce|AppleHDA' kextstat.txt | awk '{ $1=$2=$3=$4=$5=""; print }' | sed 's/^ *//' | LC_ALL=C cut -c1-110
    echo
    echo "== AspireSMC and the installers (path, version, binary md5, architectures)"
    for b in /Applications/AspireSMC.app "$UHOME/Applications/AspireSMC.app" /Library/PreferencePanes/AspireSMC.prefPane \
             "$UHOME/Library/PreferencePanes/AspireSMC.prefPane" "/Applications/Acer5920G Monitor.app" /Library/PreferencePanes/Acer5920G.prefPane \
             "/Library/Application Support/Acer5920G/EFI-Installer/Install Acer EFI.app" \
             "/Library/Application Support/Acer5920G/EFI-Installer/USB Installer Maker.app" \
             /Library/PreferencePanes/VoodooHDA.prefPane; do
        bundle "$b"
    done
    echo "  running: $(ps -axo pid=,comm= 2>/dev/null | grep -i -E 'Acer5920GMonitor|System Preferences|InstallAcerEFI|USBInstallerMaker' | sed 's/^ *//' | tr '\n' ';' | LC_ALL=C cut -c1-300)"
    [ -f "/Library/Application Support/Acer5920G/EFI-Installer/EFI/OC/config.plist" ] && \
        echo "  installed EFI copy: config.plist $(md5 -q "/Library/Application Support/Acer5920G/EFI-Installer/EFI/OC/config.plist" 2>/dev/null | LC_ALL=C cut -c1-12)"
} > versions.txt 2>&1

step "Reading AspireSMC: sensors, settings, log lines and crash reports…"
mkdir -p aspiresmc
ioreg -l -w0 -r -c SMC5920G > aspiresmc/smc5920g-ioreg.txt 2>&1
[ -s aspiresmc/smc5920g-ioreg.txt ] || echo "SMC5920G is not loaded in this system" > aspiresmc/smc5920g-ioreg.txt
{
    echo "== VirtualSMC / FakeSMC"; ioreg -l -w0 -r -c VirtualSMC 2>/dev/null | head -n 80; ioreg -l -w0 -r -c FakeSMC 2>/dev/null | head -n 80
    echo "== AppleSMC"; ioreg -l -w0 -r -c AppleSMC 2>/dev/null | head -n 60
    echo "== battery"; ioreg -l -w0 -r -c AppleSmartBattery 2>/dev/null | head -n 80
    echo "== backlight"; ioreg -l -w0 -r -c AppleBacklightDisplay 2>/dev/null | grep -i -E 'brightness|IODisplayParameters' | LC_ALL=C cut -c1-300 | head -n 20
} > aspiresmc/smc-battery-backlight.txt 2>&1
for d in org.acer5920g.monitor as.acer5920g.prefpane org.acer5920g.installer org.acer5920g.usbmaker; do
    echo "== $d"; udefaults read "$d" 2>/dev/null | head -n 80
done > aspiresmc/settings.txt 2>&1
{
    for f in logs/system.log logs/kernel.log; do
        [ -f "$f" ] && grep -a -i -E 'AspireSMC|Acer5920G|SMC5920G|5920G Monitor|AcerPods|InstallAcerEFI|USBInstallerMaker|System Preferences.*(crash|exception|AspireSMC)' "$f" | LC_ALL=C cut -c1-600 | tail -n 1500
    done
    if [ -x /usr/bin/log ]; then
        cc_limit 240 /usr/bin/log show --last 1d --style syslog --predicate 'eventMessage CONTAINS "AspireSMC" OR eventMessage CONTAINS "SMC5920G" OR process == "Acer5920GMonitor" OR process == "InstallAcerEFI" OR process == "USBInstallerMaker" OR (process == "System Preferences" AND eventMessage CONTAINS[c] "pane")' 2>/dev/null | LC_ALL=C cut -c1-300 | tail -n 3000
    fi
} > aspiresmc/log-lines.txt 2>&1
# cp22a: Touch Assist in AspireSMC (macOS 26, laptops with a touchscreen, acer-touch/tcha1): how touches went, never text, names, apps
# or positions. Lists, filter and report are the XPS collector's (cp15, cp17f): a line that is not exactly in this form is left out.
TLR='AXButton|AXCheckBox|AXRadioButton|AXSegment|AXPopUpButton|AXMenuButton|AXMenuItem|AXMenuBarItem|AXMenuBar|AXMenu|AXLink|AXSlider|AXIncrementor|AXStepper|AXComboBox|AXDisclosureTriangle|AXTextField|AXSecureTextField|AXTextArea|AXSearchField|AXStaticText|AXImage|AXGroup|AXRadioGroup|AXTabGroup|AXRow|AXColumn|AXCell|AXTable|AXOutline|AXList|AXBrowser|AXGrid|AXScrollArea|AXScrollBar|AXSplitter|AXSplitGroup|AXToolbar|AXWindow|AXSheet|AXDrawer|AXPopover|AXColorWell|AXDateField|AXTimeField|AXHandle|AXValueIndicator|AXLevelIndicator|AXProgressIndicator|AXBusyIndicator|AXHeading|AXWebArea|AXDockItem|AXApplication|AXLayoutArea|AXLayoutItem|AXRuler|AXUnknown'
TLRE='^20[0-9]{2}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2} v1 type=(tap|drag|hold|multi|lost)( (ms|fingers|move|wait|dx|dy|lag|answer|ox|oy|off|snap|mx|my|moff)=-?[0-9]{1,9}| contact=[0-9]{1,5}x[0-9]{1,5}| size=[0-9]{1,5}x[0-9]{1,5}| area=[TMB][LCR]| edge=(no|top|bottom|left|right)| act=(click|drag|right|none|cut|scroll|stop|tile|button|lookup|keyboard|\?)| dim=[0-7]| pick=(red|yellow|green|left|right|fill|none)| got=(no|done|late|covered|soon)| far3=[0-9]{1,3}| why=(-|moved|long|notext|behind|off)| on=(control|content|gap|unknown|late)| role=(-|AXButton|AXCheckBox|AXRadioButton|AXSegment|AXPopUpButton|AXMenuButton|AXMenuItem|AXMenuBarItem|AXMenuBar|AXMenu|AXLink|AXSlider|AXIncrementor|AXStepper|AXComboBox|AXDisclosureTriangle|AXTextField|AXSecureTextField|AXTextArea|AXSearchField|AXStaticText|AXImage|AXGroup|AXRadioGroup|AXTabGroup|AXRow|AXColumn|AXCell|AXTable|AXOutline|AXList|AXBrowser|AXGrid|AXScrollArea|AXScrollBar|AXSplitter|AXSplitGroup|AXToolbar|AXWindow|AXSheet|AXDrawer|AXPopover|AXColorWell|AXDateField|AXTimeField|AXHandle|AXValueIndicator|AXLevelIndicator|AXProgressIndicator|AXBusyIndicator|AXHeading|AXWebArea|AXDockItem|AXApplication|AXLayoutArea|AXLayoutItem|AXRuler|AXUnknown)| go=(dock|menubar|notifications|controls|spotlight|close|photos|divider) went=(asked|done|other)| style=(ipad|named|window|mac|unread)| again=(miss|same|double|other|nothing)| gap=[0-9]\.[0-9])+$'
TLNC='^20[0-9]{2}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2} v1 noclick moves=[0-9]{1,9} presses=[0-9]{1,9} far=[0-9]{1,9} slow=[0-9]{1,9} sec=[0-9]{1,2} row=[0-9]{1,2}( guard=out)?$'   # cp17f
for f in "$UHOME/Library/Logs/AspireSMC/touch-2.log" "$UHOME/Library/Logs/AspireSMC/touch.log"; do
	[ -f "$f" ] && [ ! -L "$f" ] && LC_ALL=C sed -E -e "s/ role=($TLR)( |\$)/ rolE=\1\2/" -e 's/ role=[^ ]*/ role=-/' -e 's/ rolE=/ role=/' "$f" | LC_ALL=C grep -a -E -e "$TLRE" -e "$TLNC"
done > touchscreen-use.txt 2>/dev/null
if [ -s touchscreen-use.txt ]; then LC_ALL=C awk '
function pct(a, b) { return b ? int(100 * a / b + .5) "%" : "-" }
function bucket(s) { return s < 16 ? 1 : s < 24 ? 2 : s < 36 ? 3 : s < 48 ? 4 : 5 }
$3 != "v1" { next }
$4 == "noclick" { ncl++; if ($NF == "guard=out") nog++; next }
{
	split("", k)
	for (i = 4; i <= NF; i++) { p = index($i, "="); if (p) k[substr($i, 1, p - 1)] = substr($i, p + 1) }
	n++; t[k["type"]]++; if (first == "") first = $1; last = $1
	if (k["on"] == "late" || k["on"] == "unknown") noans++
	if (("answer" in k) && k["on"] != "unknown") { ans += k["answer"]; nans++; if (k["answer"] + 0 > 80) slow++ }
	split(k["contact"], c, "x"); if (c[1] + 0 > 0) { cw += c[1]; ch += c[2]; cn++ }
	if (k["type"] == "drag") {
		if (k["on"] == "content" || k["on"] == "gap") {
			dn++; if (k["wait"] + 0 < 150) dq++
			dx = k["dx"] + 0; dy = k["dy"] + 0; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy
			if (k["wait"] + 0 < 150 && dy > 2 * dx) dv++
		}
		if (k["act"] == "none") flick++
		next
	}
	if (k["type"] != "tap") next
	taps++
	if (k["act"] == "click") { lag += k["lag"]; nl++ }
	if (k["act"] == "none") dead++
	if (k["snap"] == "1") snap++
	if (k["on"] == "gap" && !("size" in k)) nothing++
	if ("size" in k) {
		split(k["size"], s, "x"); small = s[1] + 0 < s[2] + 0 ? s[1] + 0 : s[2] + 0      # cp16: inside, or awk makes the element
		b = bucket(small); hit[b]++
		if (k["again"] == "miss") { miss[b]++; misses++; mr[k["role"]]++
			mx += k["mx"]; my += k["my"]; mo[int(k["moff"] / 6)]++ }
		if (k["again"] == "same") { same[b]++; sames++ }
		if (k["on"] == "control" && ("area" in k) && s[1] + 0 <= 60 && s[2] + 0 <= 60) {
			a = k["area"]; an[a]++; ax[a] += k["ox"]; ay[a] += k["oy"]; tn++; tx += k["ox"]; ty += k["oy"]
			txx += k["ox"] * k["ox"]; tyy += k["oy"] * k["oy"]
		}
	}
	if (k["again"] == "nothing") nones++
	if (k["again"] == "other") others++
}
END {
	if (ncl) printf "Taps that brought no click: %d; click tap taken out after %d of them\n", ncl, nog
	if (!n) { print "The touch log is empty."; exit }
	printf "Touches: %d (%s to %s): %d taps, %d drags, %d holds, %d with more fingers, %d lost\n", n, first, last, t["tap"], t["drag"], t["hold"], t["multi"], t["lost"]
	printf "Likely misses (nothing hit, then a control close by within 2.5 s): %d, %s of taps\n", misses, pct(misses, taps)
	printf "Same control tapped again after 0.45 to 2.5 s: %d; another control close by: %d; same empty spot again: %d\n", sames, others, nones
	printf "Taps moved onto a control: %d; taps on nothing: %d; taps that never became a click: %d\n", snap, nothing, dead
	if (nl) printf "Lift to click: %d ms on average\n", lag / nl
	if (nans) printf "Hit test answer: %d ms on average, over 80 ms for %s; no answer for %d touches\n", ans / nans, pct(slow, nans), noans
	if (cn) printf "Finger contact: %.0f x %.0f on average (the panel own units)\n", cw / cn, ch / cn
	split("under 16,16 to 23,24 to 35,36 to 47,48 and up", nm, ",")
	print "\nBy the shorter side of the control (pt):      taps  misses  tapped again"
	for (b = 1; b <= 5; b++) printf "  %-42s %5d  %6d  %12d\n", nm[b], hit[b], miss[b], same[b]
	if (misses) {
		printf "\nMissed by (pt from the edge):"; for (i = 0; i < 9; i++) if (mo[i]) printf "  %d-%d: %d", i * 6, i * 6 + 5, mo[i]
		printf "\nMissed kinds:"; for (r in mr) printf "  %s %d", substr(r, 3), mr[r]; print ""
	}
	print "\nWhere taps land on small controls (pt from the middle, right and down are +; 30 or more taps count):"
	split("TL TC TR ML MC MR BL BC BR", ar, " ")
	for (i = 1; i <= 9; i++) { a = ar[i]; if (an[a]) printf "  %s: %4d taps, %+.1f %+.1f%s\n", a, an[a], ax[a] / an[a], ay[a] / an[a], (an[a] < 30 ? "  (too few)" : "") }
	if (tn) { x = tx / tn; y = ty / tn; sx = txx / tn - x * x; sy = tyy / tn - y * y
		printf "  all: %3d taps, %+.1f %+.1f, spread %.1f %.1f\n", tn, x, y, sqrt(sx > 0 ? sx : 0), sqrt(sy > 0 ? sy : 0) }
	if (dn) printf "\nDrags that began on content or background: %d; %s moved within 150 ms (a scroll on a touch MacBook Pro), %s straight up or down\n", dn, pct(dq, dn), pct(dv, dn)
	if (flick) printf "Quick flicks with no press at all: %d\n", flick
	print "\nEnough to tune from: " (taps >= 300 && tn >= 100 ? "yes" : "not yet") " (300 taps and 100 on small controls)"
}' touchscreen-use.txt > touchscreen-report.txt 2>&1
else rm -f touchscreen-use.txt; fi
if [ "$(uname -r | LC_ALL=C cut -d. -f1)" -ge 25 ] && { [ -s touchscreen-use.txt ] || ioreg -r -c VoodooI2CTouchscreenHIDEventDriver -d 1 2>/dev/null | grep -q '+-o'; }; then
	{ echo "== touch settings (org.acer5920g.monitor; a switch not listed is at its default)"
	  if [ "$(id -u)" = 0 ] && [ -n "$CU" ] && [ "$CU" != root ]; then sudo -H -u "$CU" defaults read org.acer5920g.monitor 2>/dev/null; else defaults read org.acer5920g.monitor 2>/dev/null; fi |
		LC_ALL=C sed -n -E 's/^ *"?(Touch[A-Za-z]{1,30})"? = "?(-?[0-9]{1,6})"?;$/\1 = \2/p' > .tset; if [ -s .tset ]; then cat .tset; else echo "(none changed: all at their defaults)"; fi; rm -f .tset
	  echo; echo "== menu app, last day (newest 200)"; LC_ALL=C grep -a -h -E 'AspireSMC: touch (assist|log): ' aspiresmc/log-lines.txt 2>/dev/null | tail -n 200 | grep . || echo "(no line)"
	  echo; echo "== touchscreen and its driver"; ioreg -r -c VoodooI2CTouchscreenHIDEventDriver -d 1 -w0 2>/dev/null | LC_ALL=C grep -a -E '\+-o|"(Product|Transport|VendorID|ProductID|IOClass)"' | grep . || echo "(VoodooI2C is not driving a touchscreen)"
	  [ -s touchscreen-use.txt ] || { echo; echo "(no touch log yet, or it is switched off)"; }
	} > touchscreen-settings.txt 2>&1
fi
# every crash report of the menu bar app, the installers, and System Preferences with the pane in it (10.4 / 10.5:
# CrashReporter folders, one file per program)
cn=0
for dir in "$UHOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports "$UHOME/Library/Logs/CrashReporter" /Library/Logs/CrashReporter; do
    [ -d "$dir" ] || continue
    for f in "$dir"/*; do
        [ -f "$f" ] || continue
        case "$(basename "$f")" in
            Acer5920GMonitor*|AspireSMC*|InstallAcerEFI*|USBInstallerMaker*|"Acer5920G Monitor"*) grab "$f" "aspiresmc/$(basename "$f")" && cn=$((cn + 1)) ;;
            System\ Preferences*|SystemPreferences*|legacyLoader*)
                if grep -q -E 'Acer5920G|AspireSMC' "$f" 2>/dev/null; then grab "$f" "aspiresmc/$(basename "$f")" && cn=$((cn + 1)); fi ;;
        esac
    done
done
echo "AspireSMC / pane crash reports copied: $cn" >> system.txt

step "Reading the extras: login items, agents, sleep settings, webcam, colour and display name…"
{
    echo "== launchd jobs (Acer, NVRAM hook, webcam)"
    ls -la "$UHOME/Library/LaunchAgents" /Library/LaunchAgents /Library/LaunchDaemons 2>/dev/null | grep -i -E 'acer|5920|nvramhook|uvc|^/|:$'
    launchctl list 2>/dev/null | grep -i -E 'acer|5920|nvramhook|uvc'
    [ -n "$SUDO" ] && $SUDO launchctl list 2>/dev/null | grep -i -E 'acer|5920|nvramhook'
    # 1529l: everything that can start AspireSMC (28 Nov, 10.9.5: the copy in the unzipped folder on the Desktop starts
    # within a second of the installed one, at login and in mid-session, and nothing collected so far says what starts it)
    echo "== what can start AspireSMC"
    echo "-- running copies (pid, parent, started, command)"
    ps -axo pid=,ppid=,lstart=,command= 2>/dev/null | grep -i -E 'Acer5920GMonitor|AspireSMC' | grep -v grep | LC_ALL=C cut -c1-300
    echo "-- launchd jobs of this login"
    launchctl list 2>/dev/null | grep -i -E 'acer|aspire|5920'
    echo "-- launchd files that name it"
    grep -l -i -E 'Acer5920GMonitor|AspireSMC' "$HOME"/Library/LaunchAgents/*.plist /Library/LaunchAgents/*.plist /Library/LaunchDaemons/*.plist 2>/dev/null | while IFS= read -r f; do
        echo "$f"; grep -i -E -A1 'Acer5920GMonitor|AspireSMC\.app' "$f" 2>/dev/null | grep -i '<string>' | LC_ALL=C cut -c1-200
    done
    echo "-- reopened at login (loginwindow's list of what was running at the last logout)"
    for f in "$HOME"/Library/Preferences/ByHost/com.apple.loginwindow.*.plist; do
        [ -f "$f" ] && [ -x /usr/libexec/PlistBuddy ] && /usr/libexec/PlistBuddy -c "Print :TALAppsToRelaunchAtLogin" "$f" 2>/dev/null | grep -i -E 'Path = .*(AspireSMC|Acer5920G)'
    done
    echo "-- login items (System Preferences > Users & Groups)"
    [ "$(uname -r | LC_ALL=C cut -d. -f1)" -le 17 ] && osascript -e 'tell application "System Events" to get the path of every login item' 2>/dev/null | tr ',' '\n' | grep -i -E 'AspireSMC|Acer5920G'
    echo "-- copies Launch Services knows (the one it opens for org.acer5920g.monitor is its newest registration)"
    for k in /System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister \
             /System/Library/Frameworks/ApplicationServices.framework/Frameworks/LaunchServices.framework/Support/lsregister; do
        [ -x "$k" ] && { "$k" -dump 2>/dev/null | grep -i -E '^[[:space:]]*path:.*(AspireSMC|Acer5920GMonitor)\.app' | sed 's/^[[:space:]]*//' | sort | uniq -c | LC_ALL=C cut -c1-240; break; }
    done
    echo "-- copies on the disks (Spotlight)"
    limited 15 mdfind "kMDItemCFBundleIdentifier == 'org.acer5920g.monitor'" | head -n 20
    echo "== login items (10.4 and the System Preferences list)"
    udefaults read loginwindow AutoLaunchedApplicationDictionary 2>/dev/null | grep -i -B1 -A1 'aspire\|acer'
    echo "== logout hook"; [ -n "$SUDO" ] && $SUDO defaults read com.apple.loginwindow LogoutHook 2>&1
    # 1529m: Spotlight, own volume only (org.acer5920g.spotlight): which volumes are indexed, and what the job did
    echo "== Spotlight indexing per volume, and the own-volume job's log"
    limited 15 mdutil -a -s | head -n 40
    ls -la /Library/LaunchDaemons/org.acer5920g.spotlight.plist /.acer5920g-spotlight-off /Volumes/*/.acer5920g-spotlight-off 2>/dev/null
    [ -f /Library/Logs/Acer5920G/spotlight.log ] && tail -n 30 /Library/Logs/Acer5920G/spotlight.log
    # 1529v3d (Leopard 10 Dec: 10.5 indexing /Volumes/Snow Leopard): each volume's index stores (10.5 Store-V1, 10.6+
    # Store-V2), their size and date, so a first index can be told from one rebuilt at every start
    echo "-- index stores per volume (.Spotlight-V100)"
    for v in / /Volumes/*; do
        [ -d "$v/.Spotlight-V100" ] || continue
        echo "$v:"; ls -la "$v/.Spotlight-V100" 2>/dev/null | sed 1d | sed 's/^/   /'
        for d in "$v"/.Spotlight-V100/Store-V*/*; do [ -d "$d" ] && echo "   $(du -sk "$d" 2>/dev/null | cut -f1) KB  $(stat -f '%Sm' "$d" 2>/dev/null)  ${d#$v/}"; done
    done
    echo "== NVRAM hook (OpenCore Launchd.command)"
    ls -la /Library/PrivilegedHelperTools 2>/dev/null | grep -i nvramhook
    [ -f /var/log/org.acidanthera.nvramhook.launchd/launchd.log ] && tail -n 60 /var/log/org.acidanthera.nvramhook.launchd/launchd.log
    echo "== sleep settings (setup-sleep sets hibernatemode 0, womp 0, ring 0, acwake 0, lidwake 1, autorestart 0, sms 0, ttyskeepawake 1, halfdim 1; 10.8+: standby / autopoweroff / powernap / tcpkeepalive / proximitywake / darkwakes 0)"
    pmset -g custom 2>/dev/null | grep -E 'Power|hibernatemode|womp|ring|acwake|lidwake|autorestart|sms|ttyskeepawake|halfdim|standby|autopoweroff|powernap|tcpkeepalive|proximitywake|darkwakes|sleep'
    ls -la /var/vm/sleepimage 2>&1
    echo "== battery check at start-up (setup-sleep: restarts powerd once if OS X missed the battery)"
    ls -la /Library/LaunchDaemons/org.acer5920g.battery-check.plist 2>&1
    tail -n 20 /Library/Logs/Acer5920G/battery-check.log 2>/dev/null || echo "no log yet (it has not run since it was installed)"
    echo "== WiFi button sync daemon (Install Extras puts it on 10.6 / 10.7 only)"
    case "$(uname -r | LC_ALL=C cut -d. -f1)" in
        10|11) ls -la /Library/LaunchDaemons/org.acer5920g.wifisync.plist "/Library/Application Support/Acer5920G/acer-wifi-sync.py" 2>&1 ;;
        *) ls -la /Library/LaunchDaemons/org.acer5920g.wifisync.plist "/Library/Application Support/Acer5920G/acer-wifi-sync.py" 2>/dev/null || echo "not installed (right for this OS X)" ;;
    esac
    echo "== webcam auto-kick"; ls -la "$UHOME/Library/LaunchAgents/com.aspire5920g.uvc-autokick.plist" 2>&1
    echo "== colour profiles"; ls -la "$UHOME/Library/ColorSync/Profiles" 2>/dev/null | grep -i acer
    echo "== display name override"
    ls -laR /System/Library/Displays/Overrides/DisplayVendorID-4ca3 /System/Library/Displays/Contents/Resources/Overrides/DisplayVendorID-4ca3 \
        /Library/Displays/Contents/Resources/Overrides/DisplayVendorID-4ca3 2>/dev/null
    echo "== Bluetooth Setup Assistant at login"
    defaults read /Library/Preferences/com.apple.Bluetooth 2>/dev/null | grep -E 'BluetoothAutoSeek'
    echo "== launch keys (symbolic hot keys 32, 73, 160)"
    udefaults read com.apple.symbolichotkeys AppleSymbolicHotKeys 2>/dev/null | grep -A8 -E '^ *(32|73|160) = ' | head -n 40
    echo "== /Library/Application Support/Acer5920G"
    ls -la "/Library/Application Support/Acer5920G" "/Library/Application Support/Acer5920G/EFI-Installer" 2>&1 | head -n 80
} > extras.txt 2>&1

step "Copying the logs of the last Install Acer EFI, Extras and USB Installer Maker runs…"
mkdir -p installers
for f in /Library/Logs/Acer5920G/*; do
    [ -f "$f" ] && grab "$f" "installers/$(basename "$f")"
done
for f in $(ls -t /tmp/acer-efi-*.out /tmp/acer-usb-*.out 2>/dev/null | head -n 6); do
    grab "$f" "installers/$(basename "$f")"
done
grab "$HOME/5920G-EFI-backups/install-log.txt" installers/install-efi-log.txt
cc_lsu installers/legacy-software-update   # cp1: Legacy Software Update records
# 1529z: the extras' STEP lines (install-acer-extras / install-all-extras), FAILs first.
# 10 Dec: oldest run first (the source logs' own times; the copies lose them), written beside the folder so the
# summary never reads itself, and a step counts as failed only when its latest run failed.
ss="installers/.steps-summary.$$"
for f in $(ls -tr /Library/Logs/Acer5920G/* /tmp/acer-efi-*.out /tmp/acer-usb-*.out 2>/dev/null); do
    c="installers/$(basename "$f")"
    case "$c" in *steps-summary*) continue ;; esac   # an older summary's FAIL lines are not a run
    [ -f "$c" ] && grep -a -E '^STEP .* (OK|FAIL) rc=[0-9]+$' "$c" > /dev/null 2>&1 || continue
    echo "== $(basename "$c"): $(grep -a -c ' FAIL rc=' "$c") failed, $(grep -a -c ' OK rc=0' "$c") ok"
    grep -a -E '^STEP .* (OK|FAIL) rc=[0-9]+$' "$c" | sed 's/^/@/'
done > "$ss" 2>/dev/null
awk '/^@STEP / { l = substr($0, 2); s = l; sub(/ (OK|FAIL) rc=[0-9]+$/, "", s); if (s ~ /^STEP Wi-Fi \/ Bluetooth coexistence/) s = "STEP Wi-Fi / Bluetooth coexistence"; last[s] = l; next } { print }
     END { n = 0; for (s in last) if (last[s] ~ / FAIL rc=/) { if (!n++) print "== still failing (latest run of the step):"; print last[s] }
           if (!n) print "== every step passed in its latest run" }' "$ss" > installers/steps-summary.txt 2>/dev/null
rm -f "$ss"
grep -q '^== .*: [0-9]* failed' installers/steps-summary.txt 2>/dev/null || rm -f installers/steps-summary.txt

# 1529z: menu extras (10.9.5, 3 Dec: some were missing from the menu bar): what SystemUIServer is told to load, what
# is on disk, and its "(not loaded)" / "Cannot find executable" lines
{
    # 1530 (10 Dec 08:58: "menuExtras does not exist" was root's domain, Collect Logs runs as root): the user's own
    echo "== com.apple.systemuiserver menuExtras (the user at the screen)"
    udefaults read com.apple.systemuiserver menuExtras 2>&1
    echo "== /System/Library/CoreServices/Menu Extras"
    # 1530: a bundle with no Contents/MacOS folder at all is built into SystemUIServer (10.5+: Clock, Volume; 10.9+: Battery,
    # PPP); every 10.9 / 10.11 log had those, with a complete menu bar. MISSING = the folder is there but not the program.
    for m in "/System/Library/CoreServices/Menu Extras"/*.menu; do
        [ -d "$m" ] || continue
        x=$(defaults read "$m/Contents/Info" CFBundleExecutable 2>/dev/null)
        if [ -n "$x" ] && [ -f "$m/Contents/MacOS/$x" ]; then echo "ok       ${m##*/}"
        elif [ ! -d "$m/Contents/MacOS" ] || [ -z "$(ls -A "$m/Contents/MacOS" 2>/dev/null)" ]; then echo "built-in ${m##*/} (in SystemUIServer)"   # 1530 (pass D): an empty MacOS folder too
        else echo "MISSING  ${m##*/} (executable ${x:-?})"; fi
    done
    echo "== SystemUIServer lines"
    grep -a -h -i 'SystemUIServer' /var/log/system.log 2>/dev/null | grep -a -i -E 'not loaded|Cannot find executable|menu ?extra|Failed' | tail -n 40
} > menu-extras.txt 2>&1

# 1529z: ethernet-test.txt, each check PASS / FAIL (no admin rights needed; at most about 25 s)
{
    pf() { if [ "$2" = 0 ]; then echo "PASS  $1${3:+: $3}"; else echo "FAIL  $1${3:+: $3}"; fi; }
    # cp16j (8730G: BCM5701Enet on 14e4:1684 was a FAIL): any driver attached to a PCI Ethernet device passes, Wi-Fi drivers aside
    wd=" $(ioreg -r -c IO80211Controller -d1 -w0 2>/dev/null | awk '/^\+-o/ {printf "%s ", $2}')"
    ed=$(ioreg -r -c IOEthernetController -d1 -w0 2>/dev/null | awk -v wd="$wd" '/^\+-o/ {n=$2} /"IOProviderClass" = "IOPCIDevice"/ && n != "" && index(wd, " " n " ") == 0 && n !~ /AirPort|80211|[Ww]lan|[Ww][Ii][Ff]i|itlwm/ {printf "%s ", n; n=""}')
    if [ -n "$ed" ]; then pf "Ethernet driver loaded" 0 "attached: $ed"
    elif [ "${CC_KTO:-0}" = 1 ]; then echo "INFO  Ethernet driver loaded: unknown (kextstat timed out)"
    else e=$(cc_kgrep -E 'BCM5722D|BCM5787|IONetworkingFamily' | awk '{print $6, $7}' | tr '\n' ' ')
    echo "$e" | grep -q -E 'BCM5722D|BCM5787'; pf "Ethernet driver loaded" $? "$e"; fi
    fl=$(launchctl list 2>/dev/null | grep org.acer5920g.familyload)
    if [ -f /Library/LaunchDaemons/org.acer5920g.familyload.plist ]; then pf "familyload job" 0 "${fl:-installed, not listed}; $(tail -n 1 /Library/Logs/Acer5920G/familyload.log 2>/dev/null)"
    else echo "INFO  familyload job not installed (10.7 - 10.11 only)"; fi
    i=$(ioreg -r -c IOEthernetInterface -d1 -w0 2>/dev/null | grep -E '"(BSD Name|IOBuiltin|IOPrimaryInterface)"' | tr -d ' |' | tr '\n' ' ')
    echo "$i" | grep -q '"BSDName"="en0"' && echo "$i" | grep -q '"IOBuiltin"=Yes'; pf "en0 built in" $? "$i"
    # 1529v3 (10.5, 10 Dec: the test took the Wi-Fi en1): the built-in wired interface, i.e. not an IO80211Interface (Wi-Fi)
    wl=" $(ioreg -r -c IO80211Interface -d1 -w0 2>/dev/null | awk -F'"' '/"BSD Name"/ {printf "%s ", $4}')"
    nic=$(ioreg -r -c IOEthernetInterface -d1 -w0 2>/dev/null | awk -F'"' -v wl="$wl" '/^\+-o/ {n=""; b=0} /"BSD Name"/ {n=$4}
        /"IOBuiltin" = Yes/ {b=1} b && n != "" && index(wl, " " n " ") == 0 {print n; exit}')
    # 1529v3d (B2): networksetup's own Ethernet port first (10.5+: "Ethernet" / "Built-in Ethernet"), the ioreg pick above
    # only when it lists none
    ns=$(networksetup -listallhardwareports 2>/dev/null | awk '/^Hardware Port:/ {p=$0} /^Device:/ && p ~ /Ethernet/ && p !~ /FireWire|Thunderbolt|Bluetooth|USB|Bridge/ {print $2; exit}')
    nic=${ns:-${nic:-en0}}
    src=ioreg; [ -n "$ns" ] && src=networksetup; echo "INFO  wired interface: $nic (from $src)"
    # 1529v3d: 10.5's ifconfig prints "media: ... status: active" on one line; take the word after "status:"
    st=$(ifconfig "$nic" 2>/dev/null | sed -n 's/.*status: *\([a-z]*\).*/\1/p' | head -n 1)
    md=$(ifconfig "$nic" 2>/dev/null | sed -n '/media:/ {s/.*media: *//; s/ *status:.*//; p;}' | head -n 1)
    [ "$st" = active ]; pf "link on $nic" $? "${st:-no status}"
    echo "INFO  media on $nic: ${md:-none}"
    ip=$(ipconfig getifaddr "$nic" 2>/dev/null)
    [ -n "$ip" ]; pf "DHCP address on $nic" $? "$ip"
    gw=$(netstat -rn 2>/dev/null | awk -v n="$nic" '$1 == "default" && $NF == n {print $2; exit}')
    if [ -n "$gw" ]; then ping -c 2 -t 3 "$gw" > /dev/null 2>&1; pf "ping gateway $gw" $?
    else pf "default route over $nic" 1; fi
    ping -c 2 -t 3 1.1.1.1 > /dev/null 2>&1; pf "ping 1.1.1.1" $?
    c=$(curl -s -o /dev/null -m 8 -w '%{http_code}' http://captive.apple.com/hotspot-detect.html 2>/dev/null)
    [ "$c" = 200 ]; pf "web (captive.apple.com)" $? "HTTP ${c:-none}"
    # 1529v: BCM5722D-5920G 2.5.8 link counters (losses under 3 s are held and never reach OS X) + its kernel lines
    echo "-- BCM5722D link counters (ioreg) --"
    grep -E '"(Link changes found by the timer|Link losses reported|Link losses under 3 s \(not reported\)|Link poll ticks|PHY snapshot)"' ioreg.txt 2>/dev/null | tr -s ' |' ' ' | LC_ALL=C cut -c1-300
    echo "-- BCM5722D link lines (dmesg) --"
    grep -a -E 'BCM5722D.*(link|Link)|no link for' dmesg.txt 2>/dev/null | tail -n 40
} > ethernet-test.txt 2>&1
ls -la "$HOME/5920G-EFI-backups" > installers/backups-listing.txt 2>&1
for f in "$HOME"/Library/Logs/5920G-*.log "$HOME"/Library/Logs/uvc-autokick.log; do
    [ -f "$f" ] && grab "$f" "installers/$(basename "$f")"
done
rmdir installers 2>/dev/null

# ---------------------------------------------------------------- kernel binary
step "Copying the kernel (for panic addresses)…"
if [ "${PANICS:-0}" -eq 0 ] && [ "$EFI5920G_KERNELS" != 1 ]; then
    ls -la /mach_kernel /System/Library/Kernels/kernel 2>/dev/null > kernel-listing.txt   # v5: no panic to resolve
elif [ -f /mach_kernel ]; then
    grab /mach_kernel mach_kernel || note "could not copy /mach_kernel"
else
    note "/mach_kernel not found"
fi

# ---------------------------------------------------------------- other installed systems
step "Collecting the other Mac OS X systems on mounted volumes…"
osn=0
[ "${EFI5920G_LOG_INCLUDE_OTHER:-1}" = 0 ] && { VOLUMES=/var/empty/no-volumes; note "other systems' logs left out (EFI5920G_LOG_INCLUDE_OTHER=0)"; }
: > other-systems/summary.txt
[ "${EFI5920G_LOG_INCLUDE_OTHER:-1}" = 0 ] && echo "left out: EFI5920G_LOG_INCLUDE_OTHER=0 (Quick or the app's choice)" >> other-systems/summary.txt
for v in "$VOLUMES"/*; do
    [ -e "$v" ] || continue
    sv="$v/System/Library/CoreServices/SystemVersion.plist"
    if [ ! -f "$sv" ]; then
        echo "$(basename "$v"): skipped, no Mac OS X system on it" >> other-systems/summary.txt
        continue
    fi
    if [ "$v" -ef / ]; then
        echo "$(basename "$v"): skipped, the system running now" >> other-systems/summary.txt
        continue                     # the system that is running now
    fi
    # 21 Nov 04:05: installer volumes (a BaseSystem, an install stick, images USB Installer Maker has open) are not
    # installed systems: they have no logs of their own
    inst=""
    { [ -e "$v/System/Installation/Packages" ] || [ -L "$v/System/Installation/Packages" ]; } && inst=1
    diskutil info "$v" 2>/dev/null | grep -q 'Protocol: *Disk Image' && inst=1
    for a in "$v"/Install*.app; do [ -d "$a" ] && inst=1; done
    [ -n "$inst" ] && { echo "$(basename "$v"): skipped, an installer or disk image" >> other-systems/summary.txt; continue; }
    vname=$(basename "$v")
    echo "$vname: collected" >> other-systems/summary.txt
    safe=$(echo "$vname" | tr -c 'A-Za-z0-9._\n-' '_')
    d="other-systems/$safe"
    mkdir -p "$d/logs"
    # 1529f: that system's installer and extras logs too (27 Nov: a failed extras run on Mavericks could not be read
    # from a bundle made on El Capitan)
    for f in "$v"/Library/Logs/Acer5920G/* "$v"/Users/*/Library/Logs/5920G-*.log; do
        [ -f "$f" ] && mkdir -p "$d/installers" && grab "$f" "$d/installers/$(basename "$f")"
    done
    f="$v/private/var/log/install-extra-apps.log"   # cp14: the Extra Apps log's second place (see cc_extra_apps_log)
    [ -f "$f" ] && [ ! -L "$f" ] && mkdir -p "$d/installers" && grab "$f" "$d/installers/install-extra-apps-varlog.log"
    osn=$((osn + 1))
    ver=$(defaults read "$v/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null)
    bld=$(defaults read "$v/System/Library/CoreServices/SystemVersion" ProductBuildVersion 2>/dev/null)
    echo "     $vname: $(os_name "${ver:-?}") (${bld:-?})"
    {
        echo "volume: $v"
        echo "version: ${ver:-?} (${bld:-?})"
    } > "$d/version.txt"
    cc_newer_kexts "$v" > "$d/kexts-newer-than-system.txt" 2>&1   # cp3 (kext sweep thread): mixed-version kexts

    lg="$v/private/var/log"
    for f in kernel.log system.log install.log; do
        grab "$lg/$f" "$d/logs/$f" || echo "not read: $lg/$f" >> "$d/version.txt"
        for r in "$lg/$f.0.bz2" "$lg/$f.0.gz"; do
            if [ -e "$r" ]; then
                grab "$r" "$d/logs/$(basename "$r")"
            fi
        done
    done
    for dir in "$v/Library/Logs/DiagnosticReports" "$v/Library/Logs/PanicReporter"; do
        if [ -d "$dir" ]; then
            for f in "$dir"/*.panic "$dir"/Kernel_*; do
                if [ -f "$f" ]; then
                    grab "$f" "$d/logs/$(basename "$f")"
                fi
            done
        fi
    done

    # 1529k: that system's crash reports of our own programs and of the camera (27 Nov: Photo Booth quit on Mavericks,
    # and its report could not be read from a bundle made on El Capitan). The 6 newest of each folder.
    for dir in "$v/Library/Logs/DiagnosticReports" "$v"/Users/*/Library/Logs/DiagnosticReports "$v/Library/Logs/CrashReporter" "$v"/Users/*/Library/Logs/CrashReporter; do
        { ls -t "$dir" 2>/dev/null || { [ -n "$SUDO" ] && $SUDO ls -t "$dir" 2>/dev/null; }; } |
            grep -E '^(Acer5920GMonitor|AspireSMC|InstallAcerEFI|USBInstallerMaker|Photo Booth|VDCAssistant|AppleCameraAssistant)' | head -n 6 | sed "s#^#$dir/#"
    done > .ocr.txt
    while IFS= read -r f; do
        mkdir -p "$d/crashes" && grab "$f" "$d/crashes/$(basename "$f")"
    done < .ocr.txt
    rm -f .ocr.txt
    # cp20c (24 Dec: El Capitan froze, the logs were collected on Lion, El Capitan's WindowServer .spin was not taken): the 4 newest hang
    # / spin and 4 newest crash reports of any program there. The host name in the file name and home folder names are taken out here,
    # because that system's names can differ from this one's.
    for k in 'hang|spin' 'crash|ips|crash[.]log'; do
        # cp26a (Leopard's crash reports did not come along, 25 Dec): 10.4 and 10.5 keep theirs in CrashReporter
        for dir in "$v/Library/Logs/DiagnosticReports" "$v"/Users/*/Library/Logs/DiagnosticReports "$v/Library/Logs/CrashReporter" "$v"/Users/*/Library/Logs/CrashReporter; do
            [ -d "$dir" ] && [ ! -L "$dir" ] || continue
            { ls -t "$dir" 2>/dev/null || { [ -n "$SUDO" ] && $SUDO ls -t "$dir" 2>/dev/null; }; } | grep -E "\\.($k)\$" | head -n 4 | while IFS= read -r f; do
                [ -f "$dir/$f" ] && [ ! -L "$dir/$f" ] && echo "$(stat -f %m "$dir/$f" 2>/dev/null || echo 0) $dir/$f"; done
        done | sort -rn | head -n 4 | LC_ALL=C cut -d' ' -f2-
    done > .ocr.txt
    while IFS= read -r f; do
        n=$(basename "$f" | LC_ALL=C sed -E 's/(_[0-9]{4}-[0-9]{2}-[0-9]{2}-[0-9]{6}(-[0-9]+)?)_[^.]*[.]/\1./')
        { [ -e "$d/crashes/$n" ] || [ -e "$d/crashes/$(basename "$f")" ]; } && continue      # taken above already
        mkdir -p "$d/crashes" && grab "$f" .ocr1 && LC_ALL=C sed -E -e 's#/Users/[^/ "]+/#/Users/<user>/#g' -e 's/^(Host Name: *).*/\1(name removed)/' .ocr1 > "$d/crashes/$n"
    done < .ocr.txt
    rm -f .ocr.txt .ocr1
    rmdir "$d/crashes" 2>/dev/null

    # 27 Nov (3.3): that system's own Install Acer EFI / extras / USB Installer Maker runs and its users' 5920G logs
    # (Share Pairing, install-efi): an install made from that system keeps its Summary there, not on this one
    if [ -d "$v/Library/Logs/Acer5920G" ]; then
        mkdir -p "$d/installers"
        ls -t "$v/Library/Logs/Acer5920G" 2>/dev/null | head -n 8 | while read -r f; do
            [ -f "$v/Library/Logs/Acer5920G/$f" ] && grab "$v/Library/Logs/Acer5920G/$f" "$d/installers/$f"
        done
        # 1530 (Lion 10 Dec: 16 newer files, so kcheal.log was not among the 8): these three always come along
        for f in kcheal.log spotlight.log familyload.log; do
            [ -f "$v/Library/Logs/Acer5920G/$f" ] && [ ! -f "$d/installers/$f" ] && grab "$v/Library/Logs/Acer5920G/$f" "$d/installers/$f"
        done
    fi
    for f in "$v"/Users/*/Library/Logs/5920G-*.log; do
        [ -f "$f" ] || continue
        mkdir -p "$d/installers"
        u=$(echo "$f" | sed 's|.*/Users/\([^/]*\)/.*|\1|')
        grab "$f" "$d/installers/$u-$(basename "$f")"
    done

    if [ -f "$d/logs/kernel.log" ]; then
        split_boots "$d/logs/kernel.log" "$d/boots"
    elif [ -f "$d/logs/system.log" ]; then
        split_boots "$d/logs/system.log" "$d/boots"      # 1529i: 10.8 - 10.11 have no kernel.log, its lines are here
    fi
    # 1529s: GeForce power manager (AGPM-5920G LogControl 1): G-state changes in one file
    # cp21a (24 Dec: the privacy step took 183 to 327 s, mostly these logs): boots/ has the newest starts in full, so
    # of the logs themselves the last 1 MB is enough
    cat "$d/logs/kernel.log" "$d/logs/system.log" 2>/dev/null | grep -i 'AGPM' | tail -n 2000 > "$d/agpm.txt" 2>/dev/null
    for f in kernel.log system.log install.log; do
        keep_end cat "$d/logs/$f" "$d/logs/$f"
        keep_end bzcat "$d/logs/$f.0.bz2" "$d/logs/$f.0"
        keep_end gzcat "$d/logs/$f.0.gz" "$d/logs/$f.0"
    done
    { ls -laR "$v/System/Library/Caches/com.apple.kext.caches"; sle_state "$v"; } > "$d/kext-caches.txt" 2>&1
    # v5: that system's kernel and kernel caches (13 - 28 MB each) only when one of its panics needs them
    if ls "$d/logs" 2>/dev/null | grep -q -E '\.panic$|^Kernel_' || [ "$EFI5920G_KERNELS" = 1 ]; then
        if [ -f "$v/mach_kernel" ]; then
            grab "$v/mach_kernel" "$d/mach_kernel" || echo "not read: $v/mach_kernel" >> "$d/version.txt"
        fi
        for f in "$v/System/Library/Caches/com.apple.kext.caches/Startup"/kernelcache*; do
            if [ -f "$f" ]; then
                grab "$f" "$d/$(basename "$f")"
            fi
        done
    fi
    ls -la "$v/System/Library/Extensions" > "$d/extensions-SLE.txt" 2>&1
    ls -la "$v/Library/Extensions" > "$d/extensions-LE.txt" 2>&1
    grab "$v/Library/Preferences/SystemConfiguration/com.apple.Boot.plist" "$d/com.apple.Boot.plist"
    # 1529z: 10.4 / 10.5 (Darwin 8 / 9) that die before any log is written: the evidence is on their volume. The
    # mkext (ls + md5, the file itself only under 40 MB), panic.log, the boot-args of Boot.plist, every kext with its
    # version; the OpenCore logs that started it are listed after the EFI partitions (leopard-oc-logs.txt)
    case "$ver" in 10.4*|10.5*)
        {
            echo "== $vname: $(os_name "$ver") ($bld)"
            for f in "$v/System/Library/Extensions.mkext" "$v/System/Library/Extensions.kextcache"; do
                [ -f "$f" ] && echo "$(ls -la "$f")  md5 $(md5 -q "$f" 2>/dev/null)"
            done
            echo "boot-args (Boot.plist Kernel Flags): $(defaults read "$v/Library/Preferences/SystemConfiguration/com.apple.Boot" 'Kernel Flags' 2>/dev/null)"
            echo "== kexts: bundle | id | CFBundleVersion"
            kextlist "$v/System/Library/Extensions" ""
            echo; mkexttime "$v"; case "$ver" in 10.4*) tigerstarts "$d/logs/system.log" ;; esac
        } > "$d/leopard-evidence.txt" 2>&1
        f="$v/System/Library/Extensions.mkext"
        [ -f "$f" ] && [ "$(wc -c < "$f" | tr -d ' ')" -lt 8388608 ] && grab "$f" "$d/Extensions.mkext"
        grab "$v/Library/Logs/panic.log" "$d/logs/panic.log"
        sleeptrace "$v" "$d/logs/smc5920g-sleep.log"
        echo "$vname" >> leopard-volumes.txt
        ;;
    esac
done
if [ "$osn" -eq 0 ]; then
    echo "     none found"
fi
echo "other systems collected: $osn" >> system.txt
if [ "$osn" = 0 ]; then      # cp10c: never an empty folder without a reason
    echo "No other system was collected. Systems on partitions that are not mounted are not read: mount them (Disk Utility) and collect again. Partitions of Mac OS X type that are not mounted now:" >> other-systems/summary.txt
    diskutil list 2>/dev/null | awk '$2 ~ /^(Apple_HFS|Apple_HFSX|APFS_Volume|Apple_APFS)$/ { print $NF }' | while IFS= read -r dv; do
        mount | grep -q "^/dev/$dv " || echo "  $dv: $(diskutil info "$dv" 2>/dev/null | sed -n 's/^ *Volume Name: *//p' | head -n 1)" >> other-systems/summary.txt
    done
fi

# cp45a (the owner, 31 Dec: every Apple feature, first those being fixed): airpods.txt, each drop and their own volume, on this system and the others
{
	echo "== which Bluetooth sound programs run"; ps -axo pid,etime,command 2>/dev/null | LC_ALL=C grep -E '[A]VRCPAgent|[b]luetoothaudiod|[B]luetoothAudioAgent|[b]lued' | LC_ALL=C cut -c1-160 || echo "(none)"
	echo; echo "== AspireSMC's own AirPods settings"
	udefaults read org.acer5920g.monitor 2>/dev/null > .pods; for k in PodsFullVol PodsOwnSeen PodsSysTries PodsVolHere PodsVolKeep PodsVolLimit PodsKicks PodsWasOut PodsBackOut PodsAuto PodsHandoff PodsHoldUntil PodsKeepMic PodsBitpoolCap PodsUnworn PodsHistory PodsSeen PodsCharges PodsWorn PodsStem PodsEarPause PodsDiscPause PodsEarRoute PodsWakeConnect PodsLegacySound PodsLegacyStereo PodsLegacyHeadset PodsLegacyHeadphones PodsLegacyAudio PodsCmdAck; do
		v=$(LC_ALL=C awk -v k="$k" '{ a = $1; gsub(/"/, "", a) } a == k && $2 == "=" { sub(/^[^=]*= /, ""); sub(/;$/, ""); print substr($0, 1, 300); exit }' .pods); echo "$k: ${v:-not set}"; done
	echo; echo "== the system's Bluetooth sound settings (from 10.9 on)"
	for f in /Library/Preferences/bluetoothaudiod /var/root/Library/Preferences/bluetoothaudiod; do [ "$(id -u)" = 0 ] || [ "${f#/var}" = "$f" ] || continue; echo "$f:"; defaults read "$f" 2>/dev/null | head -n 40 | LC_ALL=C grep . || echo "  (none)"; done
	echo; echo "== this system"
	if [ -x /usr/bin/log ]; then cc_limit 150 /usr/bin/log show --last 24h --style syslog --predicate 'eventMessage CONTAINS "SMC: AirPods: "' > .pods 2>/dev/null; cc_pods .pods
	elif [ -f logs/system.log ]; then for f in 5 4 3 2 1 0; do for g in /var/log/system.log.$f.bz2 /var/log/system.log.$f.gz; do [ -f "$g" ] && case "$g" in *.bz2) bzcat "$g" ;; *) gzip -dc "$g" ;; esac 2>/dev/null | LC_ALL=C grep -a 'SMC: AirPods: '; done; done > .pods; LC_ALL=C grep -a 'SMC: AirPods: ' logs/system.log >> .pods; cc_pods .pods; else echo "(no system.log)"; fi
	rm -f .pods; for f in other-systems/*/logs/system.log other-systems/*/logs/system.log.0; do
		[ -f "$f" ] && LC_ALL=C grep -a -q 'SMC: AirPods: ' "$f" || continue
		p=${f#other-systems/}; echo; echo "== ${p%%/*}, ${f##*/}"; cc_pods "$f"
	done
} > airpods.txt 2>&1

# ---------------------------------------------------------------- EFI partitions
step "Copying the OpenCore logs and config.plist from the EFI partitions…"
diskutil list > diskutil-list.txt 2>&1
ESPS=$(awk '$2 == "EFI" { print $NF }' diskutil-list.txt)
# cp10c (reviewer 17 Dec, 10.9.5 bundle with an empty esp/): an MBR disk (OpenDuet) keeps OpenCore on a FAT partition,
# not one of type EFI; esp_copy skips any that holds no EFI folder
ESPS="$ESPS $(awk '$2 ~ /^(DOS_FAT_(12|16|32)|Windows_FAT_(16|32)|MS-DOS)$/ { print $NF }' diskutil-list.txt)"
echo "EFI and FAT partitions found: $(echo $ESPS) (administrator rights: $([ -n "$SUDO" ] && echo yes || echo no))" > esp/summary.txt
if [ -z "$(echo $ESPS)" ]; then
    note "no EFI or FAT partition listed by diskutil"
    echo "none: diskutil list shows no EFI or FAT partition (diskutil-list.txt); OpenCore's own log of this start is in nvram.txt only if OpenCore wrote one" >> esp/summary.txt
fi

esp_copy() {
    # esp_copy <mount point> <partition id>
    mp=$1
    dst="esp/$2"
    mkdir -p "$dst"
    if [ -n "$SUDO" ]; then
        list=$($SUDO ls "$mp" 2>/dev/null)
    else
        list=$(ls "$mp" 2>/dev/null)
    fi
    n=0
    for f in $(echo "$list" | grep '^opencore-.*\.txt$' | sort -r | head -n "$NEWEST_OC_LOGS"); do
        if grab "$mp/$f" "$dst/$f"; then
            n=$((n + 1))
        fi
    done
    cc_oc_this_boot "$dst" "$dst/this-boot"   # cp1: this start-up's log marked (the newest 12 stay for the other systems)
    c="no"
    if grab "$mp/EFI/OC/config.plist" "$dst/config.plist"; then
        c="yes"
    fi
    grab "$mp/NVRAM/nvram.plist" "$dst/nvram.plist" || grab "$mp/nvram.plist" "$dst/nvram.plist"     # v4: emulated NVRAM
    # cp27a: the hibernation record (its thread, 30 Dec): names, sizes and dates; of hibernate.rec only RADY / USED (bytes 8 to 11)
    { $SUDO ls -ln "$mp/NVRAM" 2>/dev/null | LC_ALL=C grep -v '^total'
      case "$({ dd if="$mp/NVRAM/hibernate.rec" bs=1 skip=8 count=4 2>/dev/null || { [ -n "$SUDO" ] && $SUDO dd if="$mp/NVRAM/hibernate.rec" bs=1 skip=8 count=4 2>/dev/null; }; } | LC_ALL=C tr -cd 'A-Z')" in
          RADY) echo "hibernate.rec: ready for the next start" ;; USED) echo "hibernate.rec: used" ;; esac
      for f in nvram.plist nvram.fallback nvram.used; do
          x=$({ cat "$mp/NVRAM/$f" 2>/dev/null || { [ -n "$SUDO" ] && $SUDO cat "$mp/NVRAM/$f" 2>/dev/null; }; } | LC_ALL=C grep -a -o -E '<key>(boot-image|IOHibernateRTCVariables|Boot0082|BootNext)</key>' | sed 's/<[^>]*>//g' | sort -u | tr '\n' ' ')
          [ -n "$x" ] && echo "$f holds: $x(names only)"
      done; } > "$dst/hibernate-record.txt" 2>/dev/null
    [ -s "$dst/hibernate-record.txt" ] || rm -f "$dst/hibernate-record.txt"
    # 1529f: the emulated NVRAM file also holds what airportd keeps for Recovery (the Wi-Fi network and its key) and
    # the Find My Mac token: their values stay out of the bundle
    [ "$n" -gt 0 ] && cc_limit 60 cc_oc_hib "$dst" "" "$dst/config.plist"   # cp10w: names those that show a hibernation
    if [ -f "$dst/nvram.plist" ]; then
        # cp27a: also what hibernation keeps there; a key and its value on one line are split first, and a copy that could not be cleaned goes
        LC_ALL=C awk '{ gsub(/<key>/, "\n<key>"); gsub(/<\/key>/, "</key>\n"); print }' "$dst/nvram.plist" | sed '/^[[:space:]]*$/d' |
        LC_ALL=C awk '/<key>(current-network|preferred-networks|fmm-mobileme-token-FMM|boot-image[A-Za-z0-9_-]*|boot-signature|boot-switch-vars|IOHibernateRTCVariables)<\/key>/ { print; print "<string>removed by collect-boot-logs</string>"; s = 1; next } s { if (/<\/(data|string)>|<(data|string)\/>/) s = 0; next } { print }' > "$dst/.nvram.tmp" && [ -s "$dst/.nvram.tmp" ] && mv "$dst/.nvram.tmp" "$dst/nvram.plist" || rm -f "$dst/nvram.plist" "$dst/.nvram.tmp"
    fi
    if [ -n "$SUDO" ]; then
        $SUDO ls -laR "$mp/EFI" > "$dst/efi-listing.txt" 2>/dev/null
    else
        ls -laR "$mp/EFI" > "$dst/efi-listing.txt" 2>/dev/null
    fi
    [ -s "$dst/efi-listing.txt" ] || rm -f "$dst/efi-listing.txt"
    # cp19a: which OpenCore build is on the disk now (REL / DBG); the one that runs can be older
    { cat "$mp/EFI/OC/OpenCore.efi" 2>/dev/null || { [ -n "$SUDO" ] && $SUDO cat "$mp/EFI/OC/OpenCore.efi" 2>/dev/null; }; } | LC_ALL=C grep -a -o -E '(REL|DBG)-XXX-YYYY' | head -n 1 | LC_ALL=C cut -c1-3 > "$dst/opencore-build.txt"
	# cp41a: the pane's More Logging switch leaves the configuration from before its last change here (this-start.txt says on or off)
	$SUDO test -f "$mp/EFI/OC/config-before-logging.plist" && echo "The More Logging switch of the AspireSMC pane changed this configuration (config-before-logging.plist, $($SUDO stat -f %Sm "$mp/EFI/OC/config-before-logging.plist" 2>/dev/null))" > "$dst/more-logging.txt"
    [ -s "$dst/opencore-build.txt" ] || rm -f "$dst/opencore-build.txt"
    # 1530: md5 of the trackpad and webcam programs OpenCore injects from here (quick-look.txt names the one loaded)
    for f in "$mp"/EFI/OC/Kexts/VoodooPS2*.kext/Contents/PlugIns/VoodooPS2Trackpad.kext/Contents/MacOS/VoodooPS2Trackpad \
             "$mp"/EFI/OC/Kexts/UVC5920G*.kext/Contents/MacOS/UVC5920G* \
             "$mp"/EFI/OC/Drivers/HibernateGuard.efi "$mp"/EFI/OC/Tools/NoCaches.efi; do      # cp27b
        [ -f "$f" ] || continue
        s=$(md5 -q "$f" 2>/dev/null); [ -z "$s" ] && [ -n "$SUDO" ] && s=$($SUDO md5 -q "$f" 2>/dev/null)
        [ -n "$s" ] && echo "$s  ${f#$mp/}" >> "$dst/kext-md5.txt"
    done
    # 32: the report 5920G-installer-diag.sh (on every installer stick) leaves on the stick's EFI partition
    for f in $(echo "$list" | grep -E '^(panic-.*\.txt|.*\.log|5920G-installer-diag-.*\.txt)$' | head -n 10); do
        grab "$mp/$f" "$dst/$f"
    done
    cc_limit 180 cc_lapdump "$mp" "$dst/laptop-dump" "$SUDO"   # cp12c: hardware dumps of LaptopDump
    echo "$2: $n OpenCore log(s), config.plist: $c" >> esp/summary.txt
    echo "     $2: $n OpenCore log(s), config.plist: $c"
    if [ "$n" -eq 0 ] && [ "$c" = "no" ]; then
        rmdir "$dst" 2>/dev/null
    fi
}

for id in $ESPS; do
    dev="/dev/$id"
    cur=$(mount | awk -v d="$dev" '$1 == d { sub(/^[^ ]+ on /, ""); sub(/ \(.*$/, ""); print; exit }')
    if [ -n "$cur" ]; then
        esp_copy "$cur" "$id"
        continue
    fi
    if [ -z "$SUDO" ]; then
        echo "$id: not mounted, skipped (no administrator rights)" >> esp/summary.txt
        continue
    fi
    mp="/Volumes/5920G-ESP-$id"
    $SUDO mkdir -p "$mp"
    if $SUDO mount -t msdos -o rdonly "$dev" "$mp" 2>/dev/null; then
        esp_copy "$mp" "$id"
        $SUDO umount "$mp" 2>/dev/null || $SUDO diskutil unmount "$mp" > /dev/null 2>&1
    else
        echo "$id: could not be mounted" >> esp/summary.txt
        echo "     $id: could not be mounted"
    fi
    $SUDO rmdir "$mp" 2>/dev/null
done

# v3: any other mounted volume that carries OpenCore (installer sticks made by make-installer-usb, a stick's
# FAT partition that diskutil does not call "EFI")
for v in "$VOLUMES"/*; do
    if [ -f "$v/EFI/OC/config.plist" ]; then
        vdev=$(mount | awk -v m="$v" '{ d = $1; sub(/^[^ ]+ on /, ""); sub(/ \(.*$/, ""); if ($0 == m) { print d; exit } }')
        vid=$(basename "${vdev:-unknown}")
        if [ ! -f "esp/$vid/config.plist" ]; then
            esp_copy "$v" "$vid"
            echo "$vid = $v" >> esp/summary.txt
        fi
    fi
done

# 1529z: the OpenCore logs (all EFI partitions) that name a 10.4 / 10.5 volume of this disk set
if [ -f leopard-volumes.txt ]; then
    while IFS= read -r vn; do
        echo "== OpenCore logs naming $vn"
        grep -l -F "$vn" esp/*/opencore-*.txt 2>/dev/null
    done < leopard-volumes.txt > leopard-oc-logs.txt
    rm -f leopard-volumes.txt
fi
# ---------------------------------------------------------------- hints (v5): what is worth a look, by rule
if [ -f "$CBL_DIR/tests/compat.sh" ] && [ -z "${EFI5920G_LOG_QUICK:-}" ] && [ "$CC_DARWIN" -ge 9 ] && [ "$CC_DARWIN" -le 19 ] && [ "${EFI5920G_MEDIAKEYS:-}" != only ]; then      # cp27a
    echo "Checking what works on ${THIS:-this computer}: graphics, sound, network, disk, battery, sleep…"
    mkdir -p what-works; cc_limit 180 /bin/bash "$CBL_DIR/tests/compat.sh" "$OUT/what-works" > what-works/checks.tsv 2>&1 < /dev/null
    { echo "What works on this system, read from OS X itself (the drawing tests are in the performance report)"
      for k in "FAILS:FAILS" "not tested:NOT TESTED" "works:WORKS"; do
          LC_ALL=C awk -F'\t' -v k="${k%%:*}" -v t="${k#*:}" '$1 == "CHECK" && $3 == k { if (!n++) print "\n" t; printf "  %s: %s\n", $2, $4 } END { if (n) print "  (" n ")" }' what-works/checks.tsv
      done; grep '^(stopped' what-works/checks.tsv; } > what-works.txt
fi
step "Looking for things worth a look (hints.txt)…"
: > hints.txt
hint() { echo "- $1" >> hints.txt; }
# cp28a (acer-hib6c): the everyday hibernation job, and the boot-arg that floods the kernel log at every sleep (8730G, 29 Dec)
for d in hibernate-job/*/; do [ -f "$d/state" ] || continue
    { echo "== its jobs in launchd (process, last exit code, name)"; launchctl list 2>/dev/null | grep -E 'daily-hibernate|no-hibernate-record' || echo "(not running)"; } >> "$d/files.txt"
    grep -q '^proved=0' "$d/state" && hint "a hibernation did not come back on this system, so it is on plain sleep now (its image file is removed on purpose); see hibernate-job/"
    n=$(tail -n 40 "$d/log.txt" 2>/dev/null | grep -c 'was unmounted while the record was written'); grep -q '^armed=0' "$d/state" && [ "$n" -ge 3 ] && hint "hibernation is on but not ready: its record could not be written to the EFI partition ($n failed tries at the end of its log), so this laptop would not hibernate by itself at low battery; see hibernate-job/"
done
case " $(sysctl -n kern.bootargs 2>/dev/null || nvram boot-args 2>/dev/null) " in *[!0-9a-z]pci=0x41[!0-9a-z]*) hint "the start-up setting pci=0x41 (a debug setting) is on: at every sleep it writes so much that the kernel drops other lines$(grep -a -h -c 'exceeded 500 log message' dmesg.txt 2>/dev/null | awk '$1 { print " (" $1 " times in dmesg.txt)" }')" ;; esac
# cp4 (deep pass 2, 10.9.5 bundle 1211-200107): a Safe Mode start says so first; its expected effects (no sound driver,
# DSMOS wait, kext link failures) are not reported as faults below
info() { echo "  $1" >> hints.txt; }
NC=$(sed -n 's/^NOTE: //p' network-counters.txt 2>/dev/null | head -n 1); [ -n "$NC" ] && hint "$NC"      # cp23a
SAFE=""; cc_safe_boot && { SAFE=1; hint "$CC_SAFE_TEXT"; info "(the no-driver, DSMOS and kext-failure hints are left out for this Safe Mode start; devices.txt still lists them)"; }
# 1530d: low free space, found while disks.txt was written
if [ -s .lowdisk.txt ]; then while IFS= read -r l; do hint "$l"; done < .lowdisk.txt; fi
rm -f .lowdisk.txt
# 1529v (log pass O5): kext_kinds < failure lines -> how many different kexts (the first bundle id of each line, after the
# uniq -c count and the syslog date / host; a line without one counts as itself). HP: 30 lines were 1 kext.
kext_kinds() {
	awk 'NF { s = $0; sub(/^ *[0-9]+ /, "", s); sub(/^[A-Z][a-z][a-z] +[0-9]+ [0-9:]+ [^ ]+ /, "", s)
		# 1530 pass E: one kext = one kind (115742 counted KQueueScanContinuePatch 5 times: path, kextd, kernel lines)
		if (match(s, /\/[^\/ ]+\.kext/)) n = substr(s, RSTART + 1, RLENGTH - 6)
		else if (match(s, /[Kk]ext [A-Za-z0-9_-]+(\.[A-Za-z0-9_-]+)+/)) { n = substr(s, RSTART + 5, RLENGTH - 5); sub(/.*\./, "", n) }
		else n = s
		k[n] = 1 }
		END { n = 0; for (i in k) n++; print n }'
}
info() { echo "  $1" >> hints.txt; }
# 35 (25 Nov 2026): heat / SMC5920G 1.5.18 thermal guard, an installer config on an installed system, and the
# temperature logs "5920G-installer-diag.sh watch" leaves on an installer stick
cfgv=$(nvram acer5920g-config 2>/dev/null | LC_ALL=C cut -f2- | sed 's/%00//g')
case "$cfgv" in
	*installer*) nl=""   # cp16j: only what really isn't loaded (the 8730G's installer config has AppleALC); an unreadable list names nothing
		cc_kgrep -q . && [ "${CC_KTO:-0}" != 1 ] && {
			cc_kgrep -q -i -e AppleALC -e VoodooHDA || nl="$nl AppleALC (speakers: AirPlay only),"; cc_kgrep -q ACPIBacklight || nl="$nl ACPIBacklight (no brightness),"
			grep -q '^PASS  Ethernet driver loaded' ethernet-test.txt 2>/dev/null || nl="$nl an Ethernet driver,"; }
		hint "This installed system was started with an INSTALLER config ($cfgv): prelinked / Mkext injection.${nl:+ Not loaded at this start:${nl%,}.} From SMC5920G 1.5.18 it also means cool mode (smc5920g-cool=88: the CPU is slowed from 88 C). For everyday use: Install Acer EFI > installed system." ;;
esac
g35=aspiresmc/smc5920g-ioreg.txt
if [ -s "$g35" ]; then
	pk35=$(sed -n 's/.*"guard-peak" = \([0-9][0-9]*\).*/\1/p' "$g35" | head -n 1)
	ec35=$(sed -n 's/.*"ec-cpu-temp" = \([0-9][0-9]*\).*/\1/p' "$g35" | head -n 1)
	ev35=$(sed -n 's/.*"guard-events" = \([0-9][0-9]*\).*/\1/p' "$g35" | head -n 1)
	hot35=${pk35:-${ec35:-0}}
	if [ "${hot35:-0}" -ge 95 ] 2>/dev/null; then
		t35=""; [ "${ev35:-0}" -gt 0 ] 2>/dev/null && t35=", the thermal guard throttled the CPU $ev35 time(s)"
		hint "CPU at $hot35 C on the EC's sensor (the firmware cuts the power at about 105 C)$t35: the cooling is not keeping up. Blow out the fan and the heatsink fins, renew the thermal paste on CPU and GPU; until then AspireSMC > fan minimum level 3 - 4."
	fi
fi
for f35 in /Volumes/*/5920G-installer-temps-*.txt; do
	[ -f "$f35" ] || continue
	mkdir -p installers && cp "$f35" installers/ 2>/dev/null && info "installer temperature log: installers/$(basename "$f35") (its last line = the last 10 s before the power went)"
done
# 1529u (on request; sleep-1529u.md): name what holds idle sleep off
# cp19a (8730G, 24 Dec): only the file server's own holds; that log's one hold was Disk Utility's, for 7 seconds
dh=""; [ -s radio/pmset-log.txt ] && dh=$(LC_ALL=C grep 'DenySystemSleep' radio/pmset-log.txt | sed -n 's/.*PID [0-9]*(\([^)]*\)).*/\1/p' | sort -u)
if echo "$dh" | grep -q -i -E '^(smbd|AppleFileServer|afp.*)$'; then
	hint "A file-sharing client (smbd / AFP) took a DenySystemSleep hold: while anything is connected to ${this}'s shared folders it never sleeps on mains. Disconnect the other computer, or switch File Sharing off when it is not needed."
fi
dh=$(echo "$dh" | grep -v -i -E '^(smbd|AppleFileServer|afp.*)$' | grep . | head -n 5 | tr '\n' ',' | sed 's/,$//; s/,/, /g')
[ -n "$dh" ] && info "programs that blocked sleep for a while (DenySystemSleep, times in radio/pmset-log.txt): $dh"
if grep -q -E 'collabd|com\.apple\.server|servermgrd' radio/pmset-assertions.txt radio/pmset-log.txt 2>/dev/null; then
	hint "OS X Server services (File Sharing / Wiki / collabd) hold sleep off. If you do not use them, switch them off in Server.app; idle sleep then works."
fi
if grep -q -i -E 'prl_|Parallels' radio/pmset-assertions.txt 2>/dev/null || cc_kgrep -q 'com.parallels' > /dev/null; then
	info "Parallels kexts are loaded; its service can keep the machine from idle sleep. If idle sleep fails, quit Parallels Desktop / unload its service and try again."
fi
# cp29a: only now, the lines above look for Apple's own server names in them
for f in radio/pmset-assertions.txt radio/pmset-everything.txt radio/pmset-log.txt hibernate.txt what-works/power-settings.txt; do nonames "$f"; done
if [ -s radio/pmset-assertions.txt ]; then
	grep -E 'PreventUserIdleSystemSleep|PreventSystemSleep|NoIdleSleep|DenySystemSleep' radio/pmset-assertions.txt | grep -E 'pid|named' | head -n 8 | while IFS= read -r l35; do info "sleep hold: $l35"; done
fi
# the OpenCore build that started this boot
ocv=$(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null | awk '{ print $2 }')
case "$ocv" in
	*) ;;
esac
# 2.9.4: a kernel cache without the families the 5920G kexts link against (Mkext / installed-mkext configs, 10.7 - 10.11)
oc_about() {      # oc_about <log>: sets OCWHO ("EFI partition disk1s1, started "Install macOS Sierra", kernel 16.7.0") and OCMINE (1 = this start's kernel)
	local e k
	e=$(echo "$1" | LC_ALL=C cut -d/ -f2)
	k=$(tr -d '\000' < "$1" | sed -n 's/.*OCAK: Read kernel version \([0-9.]*\).*/\1/p' | head -n 1)
	OCWHO="EFI partition $e$(tr -d '\000' < "$1" | sed -n 's/.*OCB: Should boot from [0-9]*\. \(.*\) (T:.*/, started \"\1\"/p' | tail -n 1)${k:+, kernel $k}"
	OCMINE=""; [ -n "$k" ] && [ "${k%%.*}" = "$(uname -r | LC_ALL=C cut -d. -f1)" ] && OCMINE=1
	# cp4 (deep pass 2, bundle 1215-211440): the stick's start 3 min earlier booted "Install OS X Mavericks" with the same
	# 13.4.0 kernel and was called this start ("Mavericks"); a log whose picker choice names another volume is not this start
	local p r
	p=$(tr -d '\000' < "$1" | sed -n 's/.*OCB: Should boot from [0-9]*\. \(.*\) (T:.*/\1/p' | tail -n 1); r=$(cc_root_name)
	[ -n "$p" ] && [ -n "$r" ] && [ "$p" != "$r" ] && OCMINE=""
}
# 1530 (10 Dec 08:58: a Release start quoted a Debug log of 9 Dec): only a log from this start counts. The time in its
# name (opencore-YYYY-MM-DD-HHMMSS.txt) is the firmware clock: UTC (here: 11 h behind the boot time), or local time
# with Windows; either must be from 15 min before kern.boottime to 2 min after it.
BTS=$(sysctl -n kern.boottime 2>/dev/null | sed -n 's/^[^0-9]*sec = \([0-9]*\).*/\1/p')
olog=$(ls esp/*/opencore-*.txt 2>/dev/null | awk -F/ -v bt="${BTS:-0}" -v tz="$(date +%z)" '
	function ep(y, m, d, H, M, S,   e, yoe, doy) {      # days from civil (proleptic Gregorian), then seconds
		y -= (m <= 2); e = int(y / 400); yoe = y - e * 400
		doy = int((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5) + d - 1
		return ((e * 146097 + yoe * 365 + int(yoe / 4) - int(yoe / 100) + doy - 719468) * 86400) + H * 3600 + M * 60 + S
	}
	BEGIN { o = (substr(tz, 2, 2) * 3600 + substr(tz, 4, 2) * 60) * (substr(tz, 1, 1) == "-" ? -1 : 1) }
	{ n = $NF; if (length(n) != 30 || n !~ /^opencore-[0-9-]*\.txt$/ || bt < 1) next
	  t = ep(substr(n, 10, 4), substr(n, 15, 2) + 0, substr(n, 18, 2) + 0, substr(n, 21, 2) + 0, substr(n, 23, 2) + 0, substr(n, 25, 2) + 0)
	  if ((t >= bt - 900 && t <= bt + 120) || (t - o >= bt - 900 && t - o <= bt + 120)) print n "\t" $0 }' | sort | tail -n 1 | LC_ALL=C cut -f2)
[ -n "$olog" ] && oc_about "$olog"
if [ -n "$olog" ] && [ -z "$OCMINE" ] && grep -a -q "Dependency com.apple.iokit.\(IOGraphicsFamily\|IONetworkingFamily\|IOAudioFamily\) was not found" "$olog"; then
	info "an OpenCore log of another start (${olog##*/}: $OCWHO) says a kext could not be linked because a library family was not in that system's kernel cache; it is not about the system running now."
elif [ -n "$olog" ] && grep -a -q "Dependency com.apple.iokit.\(IOGraphicsFamily\|IONetworkingFamily\|IOAudioFamily\) was not found" "$olog"; then
	hint "OpenCore could not link the brightness / Ethernet / sound kexts into this system's kernel cache (${olog##*/}, $OCWHO: a library family is not in it). Boot it once with the main (cacheless) config and run rebuild-kernel-cache.command (Extras), then the Mkext config has them."
fi
case $ocv in
	DBG-*) kd=$(df / 2>/dev/null | awk 'NR == 2 { d = $1; sub(/^\/dev\//, "", d); sub(/s[0-9]+$/, "", d); print d }')   # cp19a: the everyday build may already be on the disk
	if [ "$(cat "esp/${kd:-none}s1/opencore-build.txt" 2>/dev/null)" = REL ]; then
		info "This start used OpenCore's Debug build ($ocv), but the EFI partition of the startup disk already has the everyday (Release) build: the next start from that disk uses it."
	else hint "OpenCore is the Debug build ($ocv): startup text plus a log file make every start about 40 s longer (each screen line of its log costs ~33 ms here). Done testing? Install Acer EFI > Startup: Everyday (Release)."; fi ;;
esac
# OpenCore's own time: this boot's log ($olog above: by the time in its name, not ls -t - the copies here all carry the
# time they were copied: 21 Nov 03:22 log). First column = seconds since start.
ocl=$olog
# cp41a: and on a Debug start, that one should be there
[ -z "$ocl" ] && case "$ocv" in
	DBG-*) info "No OpenCore log from this start, although it was the Debug build: see NO-LOG-THIS-BOOT.txt in the esp folder." ;;
	*) info "No OpenCore log from this boot (Release OpenCore writes none)." ;; esac
if [ -n "$ocl" ]; then
	ocs=$(tr -d '\000' < "$ocl" | awk -v f="$(basename "$ocl")" '
		function sec(x,   a) { split(x, a, ":"); return a[1] + a[2] / 1000 }
		NF && $1 ~ /^[0-9]+:[0-9][0-9][0-9]$/ { t = sec($1); n++ }
		# cp17a: a tool started from the picker (Hardware dump: 44.7 s) comes back to the menu: its time is not the start
		/OCB: Showing menu/ { if (!m) m = t; if (c) { tl += t - c; c = 0 }; if (!b) b = t }
		/OCB: Should boot from/ { if (c) { tl += t - c; b = t }; if (b) pk += t - b; b = 0; c = t }
		END {
			if (!n) exit
			printf "OpenCore ran %d s before it started the kernel (%s, %d log lines)", t, f, n
			if (m && c) { printf ": %d s to the picker, %d s in it, ", m, pk; if (tl) printf "%d s in tools started from it, ", tl; printf "%d s after the choice", t - c }
		}')
	if [ -n "$ocs" ]; then
		oc_about "$ocl"
		if [ -n "$OCMINE" ]; then info "$ocs [$OCWHO]"; else info "$ocs [NOT this start: $OCWHO]"; fi
	fi
fi
# start-up time of this boot (kernel banner / first line -> DSMOS -> login window -> login)
if [ -f boots/boot-1.txt ]; then
	awk 'function t(l,   a, x) { split(substr(l, 8, 8), a, ":"); x = a[1] * 3600 + a[2] * 60 + a[3]; if (x < s0) x += 86400; return x }
		NR == 1 { s0 = 0; s0 = t($0) }
		/Waiting for DSMOS/ && !w { w = t($0) }
		/DSMOS has arrived/ && !d { d = t($0) }
		/Login Window Application Started|loginwindow.*Login Window Started/ && !lw { lw = t($0) }
		/USER_PROCESS: [0-9]+ console/ && !u { u = t($0) }
		END {
			if (lw) printf "start-up: kernel to login window %d s", lw - s0
			else printf "start-up: kernel to login window unknown"      # 1529v (F6): Lion had no login window line
			if (w && d) printf ", waiting for DSMOS %d s", d - w
			if (u) printf ", kernel to logged in %d s", u - s0
			printf "\n"
			if (lw && lw - s0 > 30) print "SLOW"
		}' boots/boot-1.txt > .st.txt 2>/dev/null
	if [ -s .st.txt ]; then
		info "$(head -n 1 .st.txt)"
		[ "$MACHINE" != mac ] && [ -z "$SAFE" ] && grep -q SLOW .st.txt && hint "Start-up took over 30 s from the kernel to the login window; the long wait is DSMOS (the kexts after it load one by one in Cacheless mode, see devices.txt busy times)."
	fi
	rm -f .st.txt
fi
# startup disk space
df -k / 2>/dev/null | awk 'NR == 2 { a = $4; c = $5; sub(/%/, "", c); printf "%d %d\n", a / 1024, c }' > .df.txt
if [ -s .df.txt ]; then
	read dfm dfc < .df.txt
	if [ "$dfm" -lt 5120 ] || [ "$dfc" -ge 90 ]; then
		hint "The startup disk has $dfm MB free ($dfc % used): OS X slows down below ~10 % free (swap, caches, Spotlight); USB Installer Maker needs 6 - 12 GB for a download."
	fi
fi
rm -f .df.txt
df -k 2>/dev/null | awk 'NR > 1 && $1 ~ /^\/dev\// { c = $5; sub(/%/, "", c); if (c + 0 >= 95) { m = $0; sub(/.*% +/, "", m); printf "%d %s\n", c, m } }' | while read -r pct vol; do
	[ "$vol" = / ] && continue
	# 21 Nov 04:05: the installer images USB Installer Maker had open (read-only, always ~97 % full) are not worth a hint
	diskutil info "$vol" 2>/dev/null | grep -q -E 'Protocol: *Disk Image|Read-Only Volume: *Yes' && continue
	mount 2>/dev/null | grep -F " on $vol (" | grep -q 'read-only' && continue      # cp41a: 10.4's diskutil has no such line (a CD is always full)
	hint "$vol is $pct % full."
done
# devices without a driver (devices.txt); the known ones of this laptop are named
# 1529v (log pass O7): not on a real Mac (what it leaves without a driver is Apple's choice: MCP89 10de:0d6x, UHCI 8086:1c2x)
[ "$MACHINE" != mac ] && [ -z "$SAFE" ] && sed -n '/^== devices without a driver/,/^$/p' devices.txt 2>/dev/null | grep '^  [PU]' | awk '!s[$0]++' | while read -r line; do
	case "$line" in
		*MCHC*|*"class 060000"*) ;;                                                     # host bridge: no driver on real Macs either
		*1180:0843*|*1180:0592*|*1180:0852*) ;;                        # Ricoh Memory Stick / xD functions: no OS X driver
		*14e4:4315*) if [ -n "$M5920" ]; then info "second WiFi card (DW1395, BCM4315, RP02): no OS X driver; the BCM4311 in RP04 is the one in use"; else hint "No driver: $line"; fi ;;
		*8086:283e*) if [ -n "$M5920" ]; then info "SMBus controller (SBUS): no driver (AppleSMBusPCI); the battery comes from SMC5920G / SMCBatteryManager, nothing is missing"; else hint "No driver: $line"; fi ;;
		*8086:9d*|*8086:19*)       # 1529v (O5): Kaby / Whiskey Lake PCH and CPU functions (LPC, SMBus, thermal, ISH, PMC): none has an OS X driver
			case "$line" in *"class 04"*) hint "No driver: $line" ;; esac ;;      # (but the sound controller is a real miss)
		*05ac:8005*|*"Root Hub Simulation"*) ;;                         # 1529f: the USB controllers' own root hubs
		*) hint "No driver: $line" ;;
	esac
done
# kexts that did not load
nk=$(sed -n '/^== kexts that did not load/,/^$/p' devices.txt 2>/dev/null | sed 1d | kext_kinds)     # 1529v (O5): kexts, not lines
[ -z "$SAFE" ] && [ "${nk:-0}" -gt 0 ] && hint "$nk kind(s) of kext load / link failure in this boot: devices.txt, \"kexts that did not load\"."
# Bluetooth module resets, WiFi switch, sleep / wake (this boot)
if [ -f boots/boot-1.txt ]; then
	n=$(grep -a -c '\[DoDeviceReset\] --' boots/boot-1.txt)
	if [ "$n" -gt 0 ]; then
		# 21 Nov: after a wake that is SMC5920G's own power-cycle of the module (planned): say whether it came back
		nw=$(grep -a -c 'SMC5920G: .*power-cycl' boots/boot-1.txt)
		back=$(grep -a 'SMC5920G: wake #[0-9]* step [0-9]*: Bluetooth module and controller present' boots/boot-1.txt | tail -n 1 | LC_ALL=C cut -c8-15)
		if [ "$nw" -gt 0 ] && [ -n "$back" ]; then
			info "Bluetooth after wake: Apple's driver lost the module $n time(s) ($(grep -a '\[DoDeviceReset\] --' boots/boot-1.txt | LC_ALL=C cut -c8-15 | tr '\n' ' ')); SMC5920G power-cycled it and it was back at $back (bluetooth.txt)"
		else
			hint "The Bluetooth module stopped answering and was reset $n time(s) in this boot (at $(grep -a '\[DoDeviceReset\] --' boots/boot-1.txt | LC_ALL=C cut -c8-15 | tr '\n' ' '))$([ -z "$back" ] && [ "$nw" -gt 0 ] && echo ': SMC5920G power-cycled it, no sign it came back') - bluetooth.txt."
		fi
	fi
	n=$(grep -a -c 'WLAN card hardware radio: off' boots/boot-1.txt)
	[ "$n" -gt 0 ] && info "the wireless switch held the WiFi radio off $n time(s) in this boot (button presses, or the EC after a wake)"
	sl=$(grep -a -c 'System Sleep' boots/boot-1.txt); wk=$(grep -a -c 'System Wake' boots/boot-1.txt)
	[ "$sl" -gt 0 ] && info "sleep / wake in this boot: $sl sleep(s), $wk wake(s); reasons: $(grep -a 'Wake reason' boots/boot-1.txt | sed 's/.*Wake reason = //' | sort | uniq -c | tr -s ' ' | tr '\n' ';')"
	[ "$sl" -gt "$wk" ] && hint "This boot slept $sl time(s) but woke $wk time(s): the last sleep did not wake (wake-diag.command after the next one)."
	grep -a -q -i 'Sleep Wake failure\|Sleep/Wake failure' boots/boot-1.txt && hint "OS X logged a sleep / wake failure in this boot."
fi
# 32 (21 Nov 06:04 / 06:22: two kernel panics, neither left a report - with emulated NVRAM the panic text is gone after
# the restart): a boot whose successor logged an unclean shutdown ended in a panic, a freeze or a power loss
for k in 2 3 4 5 6; do
	b=boots/boot-$k.txt; nb=boots/boot-$((k - 1)).txt
	[ -f "$b" ] && [ -f "$nb" ] || continue
	grep -a -q -i 'after an unclean shutdown' "$nb" || continue
	# 1529f: locationd also says that after an ordinary restart on 10.11; a boot whose last lines show the logout
	# or the shutdown command ended properly
	tail -n 250 "$b" | grep -a -q -E 'SHUTDOWN_TIME|shutdown(\[[0-9]+\])?: (reboot|halt|power ?off) by|sessionlogoutd|DEAD_PROCESS: [0-9]+ console' && continue
	st=$(head -n 1 "$b" | LC_ALL=C cut -c1-15)
	en=$(grep -a -E '^[A-Z][a-z][a-z] [ 0-9][0-9] [0-9][0-9]:' "$b" | grep -v -E ' localhost |last message repeated' | tail -n 1 | LC_ALL=C cut -c1-15)
	# 27 Nov (26 Nov 19:00 boot: on battery from 2796 mAh, last line 20:25, nothing on screen): on battery at its start,
	# the charge it had and the time it ran say whether the battery ran flat
	flat=""; what="a panic, a freeze or a power loss"
	# cp10z (rootfix1 thread, 19 Dec bundle -183813): three starts read as panics or a flat battery had ended asleep or
	# 28 s after a wake. "sleeps wakes AC-after-the-last-wake seconds-from-the-last-wake-to-the-end|time of the last sleep"
	# cp12 (B3): the day counts too (a gap is the same day, or the next with a wrapped clock; else -1), and "went to sleep"
	# only when the last line is within 5 minutes of that sleep. Fifth number: seconds from the last sleep to the end
	sw=$(echo "$en" | LC_ALL=C awk 'function t(x) { split(substr(x, 8, 8), a, ":"); return a[1] * 3600 + a[2] * 60 + a[3] }
		function gap(x, dx) { if (ed == dx) return (e >= x) ? e - x : -1; return ((ed == dx + 1 || ed == 1) && e < x) ? e - x + 86400 : -1 }
		NR == FNR { e = t($0); ed = substr($0, 5, 2) + 0; next } /SMC5920G: sleep #[0-9]+: polling stopped/ { s++; st = substr($0, 1, 15); sd = substr($0, 5, 2) + 0 }
		/SMC5920G: wake #[0-9]+: drivers awake/ { w++; wt = t($0); wd = substr($0, 5, 2) + 0; ac = 0 } /SMC5920G: EC power after wake/ { ac = ($0 ~ /\(AC 1\)/) }
		END { print s + 0, w + 0, ac + 0, (w ? gap(wt, wd) : -1), (s ? gap(t(st), sd) : -1) "|" st }' - "$b")
	wst=${sw#*|}; set -- ${sw%%|*}
	if [ "${1:-0}" -gt "${2:-0}" ]; then
		if [ "${5:--1}" -ge 0 ] && [ "$5" -le 300 ]; then what="it went to sleep at $wst and no wake was logged, so it stopped during the sleep or the wake (a freeze or a power loss)"; fi
	elif [ "${2:-0}" -gt 0 ] && [ "${4:--1}" -ge 0 ] && [ "$4" -le 300 ]; then what="it stopped $4 s after a wake (a panic, a freeze or a power loss)"; fi
	ec=""; [ "${1:-0}" = 0 ] && [ "${3:-0}" = 0 ] && ec=$(grep -a 'SMC5920G: EC power at start:' "$b" | head -n 1)      # the battery estimate only fits a start that never slept
	case "$ec" in *"(AC 0)"*)
		ma=$(echo "$ec" | sed -n 's/.*current -\([0-9][0-9]*\) mA.*/\1/p')
		rm=$(echo "$ec" | sed -n 's/.*remaining \([0-9][0-9]*\) of [0-9]* mAh.*/\1/p')
		ran=$(echo "$st $en" | awk '{ split($3, a, ":"); split($6, b, ":"); s = a[1] * 3600 + a[2] * 60 + a[3]; e = b[1] * 3600 + b[2] * 60 + b[3]
			if (e < s) e += 86400; print int((e - s) / 60) }')
		if [ -n "$ma" ] && [ "${ma:-0}" -gt 0 ] && [ -n "$rm" ] && [ -n "$ran" ]; then
			est=$((rm * 60 / ma))
			lb=$(grep -a 'AspireSMC: battery: [0-9]* % on battery' "$b" | tail -n 1 | sed 's/.*AspireSMC: battery: //')
			if [ "$ran" -ge $((est * 7 / 10)) ]; then
				flat=" It ran on battery: $rm mAh at its start at $ma mA is about $est min (less work draws less), and it ran $ran min - most likely the battery ran flat${lb:+ (AspireSMC's last battery line: $lb)}. AspireSMC 3.2 puts this laptop to sleep at 5 % instead (BatterySleepAt)."
			else
				flat=" It was on battery ($rm mAh at its start, about $est min at $ma mA) and ran $ran min${lb:+; AspireSMC's last battery line: $lb}."
			fi
		fi ;;
	esac
	hint "The boot of $st ended without a shutdown (its last line: $en): $what.$flat A panic's text is not kept on this laptop (emulated NVRAM): a photo of the screen is the only copy."
done
# 1529z (audit A): 10.9's "Cannot find executable ... Battery/Clock/Volume.menu (not loaded)" is logged at every login,
# also when the menu bar is complete (those extras are built into SystemUIServer there): no hint for it. A hint only
# when a menu extra's program file is really missing on disk (menu-extras.txt), and then the Combo update is the fix.
# 1530 (pass D): on Darwin 13+ Battery / Clock / Volume / PPP are always built into SystemUIServer: never a Combo hint
mx=""; [ -f menu-extras.txt ] && mx=$(grep '^MISSING' menu-extras.txt | awk '{print $2}')
[ "$(uname -r | cut -d. -f1)" -ge 13 ] && mx=$(echo "$mx" | grep -v -x -E '(Battery|Clock|Volume|PPP)\.menu')
[ -n "$mx" ] && hint "Menu extras with no program file on disk ($(echo "$mx" | tr '\n' ' ')): this release's Combo update ($(sw_vers -productVersion 2>/dev/null)) puts them back."
# 1530: the battery menu is the user's choice (Energy Saver > Show battery status in menu bar), not a missing file
if grep -q 'Menu Extras/' menu-extras.txt 2>/dev/null && ! grep -q 'Menu Extras/Battery.menu' menu-extras.txt \
   && ioreg -rc AppleSmartBattery 2>/dev/null | grep -q '"BatteryInstalled" = Yes'; then
	hint "The battery menu is switched off for this user: System Preferences > Energy Saver > Show battery status in menu bar puts it back."
fi
# 27 Nov (10.11 logs: pmset -g ps "drawing from 'AC Power'" and no battery, on battery): the power manager missed it
if ioreg -rc AppleSmartBattery 2>/dev/null | grep -q '"BatteryInstalled" = Yes' && ! pmset -g ps 2>/dev/null | grep -q InternalBattery; then
	hint "The battery driver is there, but OS X's power manager does not show the battery (pmset -g ps has none: no battery in the menu bar or Energy Saver). It came after powerd started. SMC5920G 1.5.27 brings it up earlier; the battery check at start-up (Install Extras, sleep settings) restarts powerd once when it is missed. Now: sudo killall powerd (it starts again by itself)."
fi
# AspireSMC: a second copy started, crashes of our apps
n=$(grep -c 'another AspireSMC is already running' aspiresmc/log-lines.txt 2>/dev/null)
if [ "${n:-0}" -gt 0 ]; then
	# 21 Nov: each one quit at once (one AspireSMC per login); which copy, and who started it
	w=$(grep 'another AspireSMC is already running' aspiresmc/log-lines.txt | sed -n 's/.*this copy quits (\([^,]*\),.*/\1/p' | sort | uniq -c | sed 's/^ *//' | tr '\n' ';')
	info "a second AspireSMC started and quit at once $n time(s) (harmless: one AspireSMC per login; usually a copy in an unzipped EFI folder that Launch Services opened while the installer or the pane ran)${w:+; copies: $w}"
fi
for f in aspiresmc/*.crash aspiresmc/*.hang aspiresmc/*.spin aspiresmc/*.ips; do
	[ -f "$f" ] && hint "Crash / hang report: $f"
done
# 32 (21 Nov 05:40 logs: started from the stick, stick taken out, Install Extras -> "Cannot access device node!": the
# install removed the working hook and stopped): emulated NVRAM (an nvram.plist on an EFI partition) with nothing that
# saves it at shutdown - Startup Disk choices and boot-args changes are lost at the next restart
if ls esp/*/nvram.plist >/dev/null 2>&1; then
	nh=""
	if [ ! -f /Library/PrivilegedHelperTools/org.acidanthera.nvramhook.helper ]; then
		nh="it is not installed"
	elif [ "$(uname -r | LC_ALL=C cut -d. -f1)" -lt 14 ]; then
		[ -n "$SUDO" ] && ! $SUDO defaults read com.apple.loginwindow LogoutHook 2>/dev/null | grep -q nvramhook && nh="the logout hook is not set"
	else
		ls /Library/LaunchDaemons 2>/dev/null | grep -q nvramhook || nh="its daemon is not installed"
	fi
	nl=$(tail -n 1 /var/log/org.acidanthera.nvramhook.launchd/launchd.log 2>/dev/null | LC_ALL=C cut -c1-160)
	[ -n "$nh" ] && hint "NVRAM is not saved at shutdown ($nh${nl:+; its log ends: $nl}): Startup Disk choices are lost at restart. Install Acer EFI > Extras puts it back."
fi
# battery health
ioreg -r -c AppleSmartBattery -w0 2>/dev/null | awk '/"MaxCapacity" = / { m = $NF } /"DesignCapacity" = / { d = $NF } /"CycleCount" = / { c = $NF } END { if (d > 0 && m > 0) printf "%d %d %d\n", m * 100 / d, c, m }' > .bh.txt
if [ -s .bh.txt ]; then
	read bhp bhc bhm < .bh.txt
	info "battery: $bhm mAh full charge, $bhp % of its design capacity, $bhc cycles"
	[ "$bhp" -lt 70 ] && hint "The battery holds $bhp % of its design capacity: a battery-life complaint is the battery, not power management."
fi
rm -f .bh.txt
# memory and load at collection time
sw=$(sysctl -n vm.swapusage 2>/dev/null | sed -n 's/.*used = \([0-9.]*\)M.*/\1/p' | LC_ALL=C cut -d. -f1)
[ -n "$sw" ] && [ "$sw" -gt 256 ] && hint "$sw MB of swap is in use: memory is short (Activity Monitor > Memory)."
ld=$(sysctl -n vm.loadavg 2>/dev/null | awk '{ printf "%d", $2 }')
[ -n "$ld" ] && [ "$ld" -ge 3 ] && info "load average $(sysctl -n vm.loadavg 2>/dev/null) while collecting; busiest: $(ps -Arco pcpu,comm 2>/dev/null | sed -n '2,4p' | tr -s ' ' | tr '\n' ';')"
# cp21a (8730G on 10.9.5, 24 Dec: "failed to inflate in one pass: -3" for SystemUIServer, then the menu bar was killed 5
# times): was it one bad read, or is the file on the disk damaged? Each file the kernel named, and the three programs of
# every login, are read again in full (that unpacks them) and their signature is checked. Reads only.
df_lines() {     # the kernel's lines, oldest first: the rotated log, then the log
	for f in logs/kernel.log logs/system.log; do
		[ -f "$f.0.bz2" ] && bzcat "$f.0.bz2" 2>/dev/null
		[ -f "$f.0.gz" ] && gzcat "$f.0.gz" 2>/dev/null
		[ -f "$f" ] && cat "$f"
	done | LC_ALL=C grep -a -E 'kernel(\[0\])?: ' | LC_ALL=C grep -a -E 'failed to inflate|chunkingDecompressor|decmpfs_pagein_compressed|rejecting invalid page|disk[0-9]+(s[0-9]+)?: I/O error'
}
df_lines > .dfl.txt
LC_ALL=C sed -n 's/.*chunkingDecompressor \(\/.*\): error.*/\1/p' .dfl.txt | grep -E '^/(System|usr|Library|Applications)/' | grep -v '/\.\./' | sort -u | head -n 5 > .dff.txt
{
	echo "Files the system could not unpack, and the programs of every login, read again at $(date '+%b %e %H:%M:%S')"
	echo "this start: $(sysctl -n kern.boottime 2>/dev/null)"
	echo "startup disk:$(diskutil info / 2>/dev/null | sed -n 's/^ *SMART Status:  */ SMART /p')"
	echo "disk I/O errors in the log: $(grep -c 'I/O error' .dfl.txt)"
	echo; echo "== lines about unpacking (newest 40)"
	LC_ALL=C grep -E 'inflate|chunkingDecompressor|decmpfs_pagein' .dfl.txt | tail -n 40 | grep . || echo "(none)"
	echo; echo "== programs stopped because a page did not match its signature (times, program)"
	LC_ALL=C sed -n 's/.*process [0-9]*\[\([^]]*\)\]: rejecting invalid page.*/\1/p' .dfl.txt | sort | uniq -c | grep . || echo "(none)"
	for f in SystemUIServer Finder Dock; do echo "/System/Library/CoreServices/$f.app/Contents/MacOS/$f"; done | cat - .dff.txt | awk '!s[$0]++' > .dfa.txt
	while IFS= read -r f; do
		echo; echo "== $f"; [ -f "$f" ] || { echo "not there"; continue; }
		ls -lT "$f" 2>/dev/null; bad=""
		for n in 1 2; do
			m=$(cc_limit 60 md5 -q "$f" < /dev/null 2>&1); r=$?
			echo "read $n: $m"
			case "$m" in *[!0-9a-f]*|"") bad="can't be read in full"; [ "$r" = 124 ] && bad="" ;; esac
			[ "$n" = 2 ] && [ -z "$bad" ] && [ "$m" != "$m1" ] && bad="reads differently each time"
			m1=$m
		done
		if [ -x /usr/bin/codesign ]; then
			m=$(cc_limit 60 codesign -v "$f" < /dev/null 2>&1); r=$?
			echo "signature: $([ "$r" = 0 ] && echo valid || echo "codesign answered $r") $m"
			case "$m" in *"invalid signature"*|*"signature have been modified"*|*"Input/output error"*) [ -n "$bad" ] || bad="doesn't match its signature" ;; esac
		else r=0; echo "signature: (no codesign before 10.5)"; fi
		w=good; [ -n "$bad" ] && w=bad; [ -z "$bad" ] && [ "$r" != 0 ] && w=unsure
		echo "result: $w${bad:+ ($bad)}"; echo "$w|$bad|$f" >> .dfr.txt
	done < .dfa.txt
} > damaged-files.txt 2>&1
if [ -s .dfr.txt ]; then while IFS='|' read -r w bad f; do
	n=$(grep -c -F "chunkingDecompressor $f: error" .dfl.txt)
	l=$(grep -F "chunkingDecompressor $f: error" .dfl.txt | tail -n 1 | LC_ALL=C cut -c1-15)
	if [ "$w" = bad ]; then hint "$f $bad${l:+ (the system could not unpack it at $l either)}. If damaged-files.txt says the same after a restart, the file on the disk is damaged; until then keep a copy of anything important on this disk."
	elif [ "$n" -gt 0 ] && [ "$w" = good ]; then hint "The system could not unpack $f ($n time(s), last $l), but it now reads in full and matches its signature: a bad read, not a damaged file. If it happens again, check the disk and the memory."
	elif [ "$n" -gt 0 ]; then hint "The system could not unpack $f ($n time(s), last $l). It reads in full now, but its signature could not be checked: see damaged-files.txt."; fi
done < .dfr.txt; fi
rm -f .dfl.txt .dff.txt .dfa.txt .dfr.txt
# cp21a: SMC8730G 1.6.8 keeps in the chipset how far the last sleep got, also over a forced power-off
for f in logs/smc5920g-sleep.log other-systems/*/logs/smc5920g-sleep.log; do      # cp36a: first character "=" = that sleep did not come back
	[ "$(LC_ALL=C head -c 1 "$f" 2>/dev/null)" = "=" ] && hint "Leopard's last sleep did not come back, see $f. It got as far as: $(grep . "$f" | tail -n 1 | LC_ALL=C cut -c1-200)"; done
l=$(LC_ALL=C grep -a 'sleep trace of the last start: ' boots/boot-1.txt 2>/dev/null | tail -n 1 | LC_ALL=C sed 's/.*sleep trace of the last start: //')
if [ -n "$l" ]; then
	what=""
	if grep -a -q -i -E 'after an unclean shutdown|replay_journal' boots/boot-1.txt; then
		case "$l" in
			"stage 0 "*) what="that start never slept" ;;
			"stage "[12348]" "*) what="its last sleep did not end cleanly" ;;
			"stage "[567]" "*) what="Mac OS X was awake when it stopped, so sleep is not the cause" ;;
		esac
	fi
	if [ "$what" = "its last sleep did not end cleanly" ]; then hint "The start before this one: $what ($l)."
	else info "sleep trace of the last start: $l${what:+: $what}"; fi
fi
# startup disk health
diskutil info / 2>/dev/null | grep -q 'SMART Status: *Failing' && hint "The startup disk reports SMART status Failing: back it up now."
# other systems: kexts that failed in their newest boot
for b in other-systems/*/boots/boot-1.txt; do
	[ -f "$b" ] || continue
	# 1529v (F6): the kernel's / kextd's lines only (VacuumTube's "failed to load: Connection closed" were 6 here), by kext
	n=$(grep -a -E 'kernel\[0\]|kernel:|kextd|kextcache' "$b" | grep -a -i -E 'link failed|Relocation failed|failed to load' | grep -a -v -E 'CoreData|coreduetd|\.omo|mapspushd|announcements' | kext_kinds)
	[ "$n" -gt 0 ] && info "$(echo "$b" | LC_ALL=C cut -d/ -f2): $n kext(s) failed to load / link in its newest boot ($(head -n 1 "$b" | LC_ALL=C cut -c1-15))"
done
# 1530 (log pass C: El Capitan 10 Dec, three sessions cut by the power button left no SHUTDOWN_TIME): a start that
# replayed a disk journal follows a session that did not shut down cleanly
# cp19a (8730G, 24 Dec): only up to the start-up disk's mount; later ones are other disks (a USB stick pulled out while mounted)
for f in logs/system.log other-systems/*/logs/system.log; do
	[ -f "$f" ] || continue
	j=$(awk '/BOOT_TIME/ { b = $1 " " $2 " " $3; r = 0 } / on device root_device/ { r = 1 } /replay_journal/ && !r && b != "" && !(b in s) { s[b] = 1; n++; l = l " " b } END { if (n) print n ":" l }' "$f")
	[ -n "$j" ] && hint "$(echo "$f" | sed 's#^logs/.*#this system#; s#^other-systems/\([^/]*\)/.*#\1#; s#system.log##'): ${j%%:*} start(s) replayed a disk journal, so the session before each ended without a clean shut down (power button, hang or crash):${j#*:}"
done
# cp19a (8730G, 24 Dec 08:41: "Idle Sleep", then a new start three hours later, and nobody saw it): the order of the power
# log's own lines, because its dates follow the region and system.log can be in another time zone
if [ -s radio/pmset-sleeps.txt ] && ! grep -q 'and no wake was logged' hints.txt; then
	# cp35a: only sleeps since the last Install Acer EFI. The date's order (day or month first) follows the region: read from the dates themselves
	v=$(LC_ALL=C sed -n -E 's/^(20[0-9][0-9]-[0-9][0-9]-[0-9][0-9] [0-9:]{8}) start: target .*/\1/p' installers/install-efi-log.txt 2>/dev/null | tail -n 1)
	j=$(LC_ALL=C awk -v since="$v" 'function key(t,  a, y, m, d, h) { if (split(t, a, /[^0-9]+/) < 5) return ""; if (a[1] > 31) { y = a[1]; m = a[2]; d = a[3] } else { y = a[3]; if (us) { m = a[1]; d = a[2] } else { m = a[2]; d = a[1] } } if (y < 100) y += 2000
			h = a[4] + 0; if (t ~ /[pP]\.?[mM]/ && h < 12) h += 12; if (t ~ /[aA]\.?[mM]/ && h == 12) h = 0; return sprintf("%04d%02d%02d%02d%02d", y, m, d, h, a[5]) }
		/^[0-9]/ { i = index($0, "\t"); if (!i) next; if (split($0, q, /[^0-9]+/) && q[1] <= 12 && q[2] > 12) us = 1; p = substr($0, 1, i - 1); sub(/ +$/, "", p); n = split(p, w, " "); k = w[n]
		if (k == "Sleep") { t = p; sub(/ +Sleep$/, "", t); if (t !~ / [AP]M$/) sub(/ [A-Z]+$/, "", t) }
		else if (k == "Wake" || k == "DarkWake") t = ""
		else if (k == "Start") { if (t != "") z[++nz] = t; t = "" } }
		END { gsub(/[^0-9]/, "", since); since = substr(since, 1, 12); for (i = 1; i <= nz; i++) if (since == "" || (p = key(z[i])) == "" || p >= since) { c++; l = l (l == "" ? "" : "; ") z[i] } if (c) print c ":" l }' radio/pmset-sleeps.txt)
	[ -n "$j" ] && hint "${j%%:*} sleep(s)${v:+ since the last Install Acer EFI ($v)} with no wake after them, the next thing in the power log is a new start: went to sleep at ${j#*:}. It did not wake up (a freeze or a power loss during the sleep or the wake), or it was switched off while asleep (radio/pmset-sleeps.txt)."
fi
[ -s hints.txt ] || echo "- nothing stood out" > hints.txt

# ---------------------------------------------------------------- quick look
# 1530 (log pass 10 Dec: tp45 / UVC a444590f could not be checked): kext_md5 <bundle id> <program name> = where the
# loaded copy came from and its md5. OpenCore's Kernel > Add (enabled, this Darwin in Min/MaxKernel) wins over a disk
# copy; its md5 is the EFI copy's (esp/*/kext-md5.txt, the EFI partition of the startup disk first).
kext_md5() {
	cc_kgrep -q " $1 (" > /dev/null; case $? in 0) ;; 2) echo "unknown (kextstat timed out)"; return 0 ;; *) echo "not loaded"; return 0 ;; esac
	kd=$(df / 2>/dev/null | awk 'NR == 2 { d = $1; sub(/^\/dev\//, "", d); sub(/s[0-9]+$/, "", d); print d }')
	for kc in esp/${kd:-none}s1/config.plist esp/*/config.plist; do
		[ -f "$kc" ] || continue
		kp=$(awk -v bin="$2" -v dv="$(uname -r)" '
			function vc(a, b,   x, y, i) { split(a, x, "."); split(b, y, "."); for (i = 1; i <= 3; i++) { if (x[i] + 0 < y[i] + 0) return -1; if (x[i] + 0 > y[i] + 0) return 1 } return 0 }
			/<dict>/ { split("", v); k = ""; next }
			/<key>/ { k = $0; sub(/.*<key>/, "", k); sub(/<\/key>.*/, "", k); next }
			k != "" && /<string>/ { s = $0; sub(/.*<string>/, "", s); sub(/<\/string>.*/, "", s); v[k] = s; k = ""; next }
			k != "" && /<true\/>/ { v[k] = "true"; k = ""; next }
			k != "" && /<(false\/|string\/|data)/ { k = ""; next }
			/<\/dict>/ { e = v["ExecutablePath"]; sub(/.*\//, "", e)
				if (v["BundlePath"] != "" && v["Identifier"] == "" && v["Enabled"] == "true" && e == bin \
				    && (v["MinKernel"] == "" || vc(dv, v["MinKernel"]) >= 0) && (v["MaxKernel"] == "" || vc(dv, v["MaxKernel"]) <= 0)) {
					print v["BundlePath"] "/" v["ExecutablePath"]; exit }
				split("", v) }' "$kc")
		[ -n "$kp" ] || continue
		km=$(grep -F "  EFI/OC/Kexts/$kp" "${kc%/config.plist}/kext-md5.txt" 2>/dev/null | head -n 1 | awk '{ print $1 }')
		echo "injected by OpenCore (md5 from the EFI copy: ${km:-not readable}, ${kc#esp/}: EFI/OC/Kexts/$kp)"
		return 0
	done
	for kf in $(find /Library/Extensions /System/Library/Extensions -maxdepth 7 -type f -path "*/Contents/MacOS/$2" 2>/dev/null | tr ' ' '\001'); do
		kf=$(echo "$kf" | tr '\001' ' ')
		grep -q "<string>$1</string>" "${kf%/MacOS/*}/Info.plist" 2>/dev/null || continue
		echo "$(md5 -q "$kf" 2>/dev/null) on disk ($kf)"
		return 0
	done
	echo "not on disk"
}
{
    echo "== hints (hints.txt: worth a look) =="
    cat hints.txt
    echo
    echo "== Ethernet test (ethernet-test.txt) =="
    cat ethernet-test.txt 2>/dev/null
    echo
    [ -f installers/steps-summary.txt ] && { echo "== extras steps (installers/steps-summary.txt) =="; cat installers/steps-summary.txt; echo; }
    echo "== versions (versions.txt) =="
    head -n 12 versions.txt
    grep -E '^  /' versions.txt
    echo
    # 1529v2 (owner 9 Dec: Tap to click had switched itself off, taking two-finger scrolling and gestures with it):
    # what System Preferences last sent the trackpad driver, from its "5920G pane settings" record
    LC_ALL=C sed -n 's/.*"5920G pane settings" = {\(.*\)}.*/\1/p' ioreg.txt | head -n 1 | awk -F, '
        { for (i = 1; i <= NF; i++) { split($i, a, "="); gsub(/"/, "", a[1]); v[a[1]] = a[2] } }
        function oo(x) { return x == "" ? "?" : (x + 0 ? "on" : "off") }
        END { if (!NR) { print "Trackpad prefs: no record from System Preferences (5920G pane settings not in ioreg)"; exit }
              printf "Trackpad prefs: Tap to click %s, scroll %s, swipes 3-finger horiz %s / vert %s, 4-finger horiz %s / vert %s, right-edge %s (updates %s)\n",
                  oo(v["Clicking"]), oo(v["TrackpadScroll"]), v["TrackpadThreeFingerHorizSwipeGesture"], v["TrackpadThreeFingerVertSwipeGesture"],
                  v["TrackpadFourFingerHorizSwipeGesture"], v["TrackpadFourFingerVertSwipeGesture"], v["TrackpadTwoFingerFromRightEdgeSwipeGesture"], v["Updates"] }'
    # 1529v3d (review 10): the trackpad driver's own byte timing record (rate, why, slow seconds, resyncs, probes)
    LC_ALL=C sed -n 's/.*"5920G byte timing" = {\(.*\)}.*/\1/p' ioreg.txt | head -n 1 | tr -d '"' | sed 's/^/Trackpad timing: /; s/,/, /g'
    echo "Trackpad program (VoodooPS2Trackpad): $(kext_md5 org.rehabman.voodoo.driver.PS2Trackpad VoodooPS2Trackpad)"
    w=$(kext_md5 as.acer5920g.UVC5920G UVC5920G); [ "$w" = "not on disk" ] && w=$(kext_md5 as.acer5920g.UVC5920G UVC5920GLeopard)
    echo "Webcam program (UVC5920G): $w"
    echo
    echo "== radios / Bluetooth (radio/state.txt has the rest) =="
    grep -E '"(smc5920g-version|bt-wake|bt-state|radio-gates|wlan-hw-radio|bt-radio-cycles)" = ' ioreg.txt | sed 's/^[ |]*//'
    grep -E '"ec-us-max-call" = ' ioreg.txt | sed 's/^[ |]*//' | head -n 1     # 1529v3b: SMC5920G 1.5.41's slowest EC call
    if [ -f radio/kernel-wake-lines.txt ]; then
        grep -E 'SMC5920G: (wake #[0-9]+( step [0-9])?: Bluetooth|Bluetooth)|radio button gates' radio/kernel-wake-lines.txt | tail -n 20
    fi
    echo
    echo "== root ports (SSDT-RP01 v3) =="
    grep -E '"rp-window-fix"|"rp01-slot"|"IOPCIHotPlug"|"IOPCIConfigured"|"IOPCIOnline"' rp01.txt
    echo
    # 1529v: the kernel cache repair job removes itself after 2 rebuilds; its result stays in kcheal.log (every system)
    for k in installers/kcheal.log other-systems/*/installers/kcheal.log; do
        # 1529v3d (Lion 10 Dec: the last line was kextcache's JMicronATA warning): the job's own last line
        [ -f "$k" ] && { echo "== $k (last result) =="; r=$(grep -a ' kcheal ' "$k" | tail -n 1); echo "${r:-$(tail -n 1 "$k")}"; echo; }
    done
    # 1530d: HFS compression lines and kernel log rate limiting, this boot of each system.log; our files stored compressed
    echo "== decmpfs / rate-limited kernel log (this boot of each system.log) =="
    for l in logs/system.log other-systems/*/logs/system.log; do
        [ -f "$l" ] || continue
        LC_ALL=C awk -v l="$l" '/Darwin Kernel Version|BOOT_TIME/ { d = 0; r = 0 } /decmpfs/ { d++ } tolower($0) ~ /rate limit|suppressed/ { r++ }
            END { printf "%s: %d decmpfs lines, %d rate-limit lines\n", l, d, r }' "$l"
    done
    case "$(uname -r)" in
        [0-9].*) echo "our files stored HFS-compressed: (not on Mac OS X 10.4 / 10.5)" ;;
        *)  { for k in /Applications/AspireSMC.app "/Library/Application Support/Acer5920G"; do
                  [ -d "$k" ] && { echo "$k:"; ls -lOR "$k" 2>/dev/null; }
              done
              for k in /System/Library/Extensions/*5920G* /System/Library/Extensions/Aspire* /System/Library/Extensions/VoodooHDA* \
                       /System/Library/Extensions/VoodooPS2* /System/Library/Extensions/VoodooSDHC* /System/Library/Extensions/AppleLPC-ICH* \
                       /System/Library/Extensions/AppleSMBus-ICH8M* /System/Library/Extensions/ICH8M-AHCI* /System/Library/Extensions/ATAPortInjector* \
                       /System/Library/Extensions/ACPIBacklight* /System/Library/Extensions/PLimitSync* /Library/Extensions/*5920G*; do
                  [ -d "$k" ] && { echo "$k:"; ls -lOR "$k" 2>/dev/null; }
              done; } | LC_ALL=C awk '/:$/ { d = substr($0, 1, length($0) - 1); next }
                  / compressed / { n++; if (n <= 20) { for (i = 1; i <= 9; i++) sub(/^[^ ]+ +/, ""); print "   " d "/" $0 } }
                  END { print "our files stored HFS-compressed: " n + 0 }' ;;
    esac
    echo
    echo "== kernel messages worth a look =="
    grep -n -i -E 'PCI configuration|_BQC|halted|trouble accessing|UnrecoverableError|overcurrent|hotpInt|disabling link|panic|not found and kextd|failed to load|ACPI Error|ACPI Exception' dmesg.txt | LC_ALL=C cut -c1-220
    for b in boots/boot-*.txt other-systems/*/boots/boot-*.txt; do
        if [ -f "$b" ]; then
            echo
            echo "== $b: $(head -n 1 "$b" | LC_ALL=C cut -c1-15), $(wc -l < "$b" | tr -d ' ') lines =="
            grep -a -i -E 'PCI configuration changed|_BQC|halted|trouble accessing|UnrecoverableError|link failed|failed to load|Relocation failed|DSMOS has arrived|Waiting for DSMOS|panic|AppleIntelCPUPowerManagementClient: ready|shutdown|Previous Shutdown Cause' "$b" | LC_ALL=C cut -c1-200 | head -n 25
        fi
    done
} > quick-look.txt 2>&1

if [ -n "$NOTES" ]; then
    echo "notes:$NOTES" >> system.txt
fi

# ---------------------------------------------------------------- typed keys out (1529v)
# VoodooPS2's LogScanCodes / key logging writes one "sending key <code>=<code>" line per keystroke (4 Dec, 10.9.5:
# 217 of them, passwords included). Every copied log loses those lines (rotated .bz2 / .gz copies are unpacked to text
# first); the count goes into quick-look.txt and system.txt.
step "Removing typed keys and private details from the copied logs…"
# cp1: typed keys and private details: cc_privacy (collect-common), the engine that was here, shared by every
# collector; PF = the first file that still holds one (then no zip, below)
cc_ddc   # cp16f: displays/ddc.txt, late in the run
# cp35a: the kernel of macOS 14 and later names the iCloud folders it loads ("on ino 123 (name) old flags")
LC_ALL=C grep -r -l -a -E ' ino [0-9]+ [(]' . 2>/dev/null | while IFS= read -r f; do LC_ALL=C perl -i -pe 's/( ino \d+ )\(.*(\) old flags \()/$1(name left out$2/; s/( ino \d+ )\((?!name left out|dir-stats key )(?:.*\)|.*)/$1(name left out)/' "$f"; done
cc_kindfile      # cp40a: this-start.txt: Troubleshoot or Release
PF=""; cc_privacy || PF=${CC_PF:-./privacy.txt}

# ---------------------------------------------------------------- zip
# 1529v3b: run as root (the Collect Logs app with the admin password): the result belongs to the user, not root
own_out() {
    [ "$(id -u)" = 0 ] || return 0
    if [ -n "${SUDO_UID:-}" ]; then OWN="$SUDO_UID:${SUDO_GID:-20}"; else OWN="$(stat -f %u /dev/console 2>/dev/null):$(stat -f %g /dev/console 2>/dev/null)"; fi
    case "$OWN" in [1-9]*:[0-9]*) chown -R "$OWN" "$OUT" 2>/dev/null; [ -f "$BASE/$NAME.zip" ] && chown "$OWN" "$BASE/$NAME.zip" 2>/dev/null ;; esac
    return 0
}
cc_esp_prune   # cp10: old OpenCore logs on the EFI partitions (the newest 3 stay; owner 16 Dec)
cd "$BASE" || fail "cannot open $BASE"
step "Zipping the logs…"
if [ -n "$PF" ]; then
    own_out
    echo "Privacy check failed: ${PF#./} still holds a private detail (MAC, serial, network or computer name); it was not zipped."
    echo "The folder $OUT stays as it is. Do not send it; send the folder name and this line instead."
    fail "Privacy check failed: ${PF#./} still holds a private detail (MAC, serial, network or computer name); it was not zipped."
fi
if zip -qr "$NAME.zip" "$NAME" 2>/dev/null; then
    RESULT="$BASE/$NAME.zip"
else
    RESULT="$OUT (the zip could not be made, so send the folder)"
fi

echo
cat "$OUT/quick-look.txt"
echo
if [ -n "$NOTES" ]; then
    echo "Notes:$NOTES"
fi
echo
own_out
cc_finish "$BASE/$NAME.zip" "$OUT" "$BASE"   # cp10: only the zip stays; 3 of each result kind on every system
echo "Saved the logs to $RESULT. Look through it before you share it."
if [ -n "$GUI" ]; then
    [ -f "$BASE/$NAME.zip" ] && echo "@@DONE $BASE/$NAME.zip" || echo "@@FAIL the zip could not be made; the folder is $OUT"
else open "$BASE" 2>/dev/null; fi
exit 0
