#!/bin/bash
# collect-all-logs.command - Acer Aspire 5920G: the performance report, then the boot logs, in one Terminal window.
# cp8 (on request): then the Wi-Fi & Bluetooth report too, when
# collect-radio-diag.command is next to it (the two guided tests wait for touches, so they stay separate).
# Same two collectors as on their own (collect-perf.command: about 3 minutes, asks you to press Enter before its last
# phase; collect-boot-logs.command: asks for the administrator password once). Both results go to the Desktop.
# Started by the AspireSMC pane ("Collect Logs...") and the menu bar app (Collect Logs > Both); works from any
# folder that has the two collectors next to it (the app's / pane's Resources, the EFI zip, the installed copy in
# /Library/Application Support/Acer5920G).
HERE="$(cd "$(dirname "$0")" && pwd)"
for f in collect-perf.command collect-boot-logs.command; do
    [ -f "$HERE/$f" ] || { echo "Could not start: $f is missing from $HERE. Copy the whole Extras folder again, then try again."; [ "${EFI5920G_GUI:-}" = 1 ] && echo "@@FAIL $f is not next to this script"; exit 1; }
done
# cp10 (on request): when all three have run, the
# performance and Wi-Fi & Bluetooth reports of this run go INTO the boot logs zip (at its top), and the loose copies go.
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

{ DL="$HOME/Downloads"; [ "$(uname -r | LC_ALL=C cut -d. -f1)" != 8 ] || DL=/Users/Shared      # cp42a: 10.4 has no Downloads folder
mkdir -p "$DL" 2>/dev/null && [ -w "$DL" ] || DL="$HOME/Desktop"; }   # owner 17 Dec: logs to Downloads (Desktop can be iCloud)
DEST="${EFI5920G_LOG_DEST:-${EFI5920G_OUT:-$DL}}"
# cp14b (B2): one private folder (700) for the start stamp, the log and the pid: no guessable name in /tmp that another user can link
AT=$(mktemp -d /tmp/acer-all.XXXXXX) || AT=""
STAMPF=""; [ -n "$AT" ] && : > "$AT/start" && STAMPF=$AT/start
trap '[ -n "$AT" ] && rm -rf "$AT"' EXIT      # cp13 (F5): a stopped run leaves no temporary file
merge() {   # merge <report>...: the newest boot logs zip of this run gets these reports; prints what it holds
    [ -n "$STAMPF" ] || return 0
    Z=$(find "$DEST" -maxdepth 1 -type f -name '*-logs-[0-9]*.zip' -newer "$STAMPF" 2>/dev/null | sort | tail -n 1)
    [ -n "$Z" ] || return 0
    for f in "$@"; do
        [ -n "$f" ] && [ -f "$f" ] || continue
        # cp40a: its first line says whether this start was Troubleshoot or Release (the boot logs know)
        [ "${f##*/}" = what-was-collected.txt ] && { unzip -p "$Z" '*/this-start.txt' 2>/dev/null | sed -n 1p; cat "$f"; } > "$f.1" 2>/dev/null && mv -f "$f.1" "$f"
        zip -jq "$Z" "$f" 2>/dev/null && unzip -tq "$Z" >/dev/null 2>&1 && { [ "${f##*/}" = what-was-collected.txt ] || rm -f "$f"; } && echo "added ${f##*/} to ${Z##*/}"
    done
}
# cp27a (the owner 27 Dec): the performance test is asked for, never skipped without a word. EFI5920G_LOG_PERF=1 / 0 = the app's pop-up was
# answered; unset in Terminal = asked here; unset otherwise (an older app) = included, as before.
PERF=1; [ "${EFI5920G_LOG_PERF:-}" = 0 ] && PERF=0
if [ -z "${EFI5920G_LOG_PERF:-}" ] && [ "${EFI5920G_GUI:-}" != 1 ] && [ -t 0 ]; then
    echo "Include the performance test? It is mildly annoying and takes a bit (5 to 10 minutes): the fan gets loud, and the computer should be left alone."
    printf 'Return includes it, N and Return leaves it out: '; read -r a; case "$a" in [nN]*) PERF=0 ;; esac
fi
# part <what> <collected, LEFT OUT or FAILED> [why]: what-was-collected.txt, at the top of the zip and in the last lines. No path: it can hold a name
part() { [ -n "$AT" ] && printf '%-28s %s\n' "$1" "$2${3:+: $(echo "$3" | sed 's,/[^ ]*/,,g' | cut -c1-200)}" >> "$AT/what-was-collected.txt"; return 0; }
# this_run <name pattern> <exit code>: this run's report of a collector that finished (cp13, F2: a report that did not pass
# its check is named NOT-CHECKED-..., so it never matches)
this_run() { [ "$2" = 0 ] && [ -n "$STAMPF" ] && find "$DEST" -maxdepth 1 -type f -name "$1" -newer "$STAMPF" 2>/dev/null | sort | tail -n 1; }
# 1529v3b (Collect Logs app, EFI5920G_GUI=1): the two collectors' "@@STEP" lines are numbered as one run; their own
# @@DONE / @@FAIL become plain lines and this prints the one "@@DONE <boot logs zip>" (the performance report sits next to
# it in the same folder) or "@@FAIL". EFI5920G_LOG_QUICK / _INCLUDE_OTHER / _DEST pass through. Unset: as before.
if [ "${EFI5920G_GUI:-}" = 1 ]; then
    NB=$(grep -c '^ *step "' "$HERE/collect-boot-logs.command"); NR=0; [ -f "$HERE/collect-radio-diag.command" ] && NR=6
    NP=$(sed -n 's/^PN=\([0-9]*\).*/\1/p' "$HERE/collect-perf.command"); NP=${NP:-8}; [ "$PERF" = 1 ] || NP=0
    T=$((NP + NB + NR))
    [ -n "$STAMPF" ] && : > "$AT/log" || { echo "@@FAIL cannot create a temporary file"; exit 1; }; L=$AT/log
    # cp14b (B1): the readers outlive a Stop to the whole group, so the collector can finish its clean-up and last lines
    relay() { trap '' TERM INT HUP; tee -a "$L" | awk -v off="$1" -v T="$T" '
        /^@@STEP / { split($2, a, "/"); $2 = (a[1] + off) "/" T; print; fflush(); next }
        /^@@DONE / { sub(/^@@DONE /, "   result: "); print; fflush(); next }
        /^@@FAIL / { sub(/^@@FAIL /, "   problem: "); print; fflush(); next }
        { print; fflush() }'; }
    # cp13 (F5): in the background with wait, so a Stop sent to this script alone reaches the collector and its clean-up
    one() { ( /bin/bash "$HERE/$1" < /dev/null 2>&1 & c=$!; echo $c > "$AT/pid"; wait $c ) | relay "$2" & J=$!; wait $J; rm -f "$AT/pid"; }
    stop() { trap '' TERM INT HUP; [ -s "$AT/pid" ] && kill -TERM "$(cat "$AT/pid")" 2>/dev/null; wait; echo "@@FAIL stopped"; exit 143; }
    trap stop TERM INT HUP
    why() { tail -n +"$1" "$L" | sed -n 's/^@@FAIL //p' | tail -n 1; }      # why <first line>: the reason a part gave
    WP=""; [ "$PERF" = 1 ] && { one collect-perf.command 0; WP=$(why 1); }
    N1=$(($(wc -l < "$L") + 1)); one collect-boot-logs.command $NP; WB=$(why $N1)
    N2=$(($(wc -l < "$L") + 1)); WR=""; [ "$NR" -gt 0 ] && { one collect-radio-diag.command $((NP + NB)); WR=$(why $N2); }
    P=$(grep '^@@DONE .*-perf-[0-9-]*[.]txt$' "$L" | tail -n 1); B=$(grep '^@@DONE .*-logs-[0-9-]*[.]zip$' "$L" | tail -n 1)
    W=$(grep '^@@DONE .*radio-diag-' "$L" 2>/dev/null | tail -n 1)
    Q=""; [ "${EFI5920G_LOG_QUICK:-}" = 1 ] && Q=" (quick: its slow parts were left out)"
    if [ "$PERF" = 0 ]; then part "Performance report" "LEFT OUT" "you chose to"
    elif [ -n "$P" ]; then part "Performance report" "collected$Q"; else part "Performance report" FAILED "${WP:-it ended without a result}"; echo "@@NOTE The performance report is missing: ${WP:-it ended without a result}"; fi
    if [ -n "$B" ]; then part "Boot logs" "collected$Q"; else part "Boot logs" FAILED "${WB:-they ended without a result}"; fi
    if [ "$NR" = 0 ]; then part "Wi-Fi and Bluetooth report" "LEFT OUT" "it is not in this copy"
    elif [ -n "$W" ]; then part "Wi-Fi and Bluetooth report" collected; else part "Wi-Fi and Bluetooth report" FAILED "${WR:-it ended without a result}"; echo "@@NOTE The Wi-Fi and Bluetooth report is missing: ${WR:-it ended without a result}"; fi
    part "Trackpad and media key tests" "LEFT OUT" "they need you to touch things, so they have their own buttons"
    merge "${P#@@DONE }" "${W#@@DONE }" "$AT/what-was-collected.txt"
    echo; echo "What was collected:"; sed 's/^/  /' "$AT/what-was-collected.txt" 2>/dev/null
    [ -n "$P" ] && echo "performance report: ${P#@@DONE } (now inside the boot logs zip)"
    [ -n "$W" ] && echo "Wi-Fi and Bluetooth report: ${W#@@DONE } (now inside the boot logs zip)"
    if [ -n "$B" ]; then echo "$B"; else echo "@@FAIL the boot logs were not collected (see above)"; fi
    exit 0
fi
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
# cp13 (C4): each collector turns Control-C into its own exit, so without these the next one would start
trap 'echo "Stopped."; exit 130' INT; trap 'exit 143' TERM HUP
echo "Collecting $([ $PERF = 1 ] && echo "the performance report (5 to 10 minutes), then ")the boot logs and the Wi-Fi and Bluetooth report, from $(this_name lower)…"
echo
P=0; [ $PERF = 0 ] || { /bin/bash "$HERE/collect-perf.command"; P=$?; }
echo
/bin/bash "$HERE/collect-boot-logs.command"
B=$?
echo
R=0; [ -f "$HERE/collect-radio-diag.command" ] && { /bin/bash "$HERE/collect-radio-diag.command"; R=$?; echo; }
if [ $PERF = 0 ]; then part "Performance report" "LEFT OUT" "you chose to"; elif [ $P = 0 ]; then part "Performance report" collected; else part "Performance report" FAILED "code $P, see the messages above"; fi
if [ $B = 0 ]; then part "Boot logs" collected; else part "Boot logs" FAILED "code $B, see the messages above"; fi
if [ ! -f "$HERE/collect-radio-diag.command" ]; then part "Wi-Fi and Bluetooth report" "LEFT OUT" "it is not in this copy"; elif [ $R = 0 ]; then part "Wi-Fi and Bluetooth report" collected; else part "Wi-Fi and Bluetooth report" FAILED "code $R, see the messages above"; fi
part "Trackpad and media key tests" "LEFT OUT" "they need you to touch things, so they have their own commands"
PR=""; [ $PERF = 1 ] && PR=$(this_run '*-perf-[0-9]*.txt' $P)
merge "$PR" "$(this_run '*-radio-diag-[0-9]*.txt' $R)" "$AT/what-was-collected.txt"
echo "What was collected:"; sed 's/^/  /' "$AT/what-was-collected.txt" 2>/dev/null; echo
[ $P = 0 ] && [ $B = 0 ] && [ $R = 0 ] && echo "Saved everything in one zip (named after this laptop and the date, with what-was-collected.txt at its top) to ${DEST##*/}." \
    || echo "One collector did not finish (performance report: code $P, boot logs: code $B, Wi-Fi and Bluetooth: code $R). The messages above say why."
exit 0
