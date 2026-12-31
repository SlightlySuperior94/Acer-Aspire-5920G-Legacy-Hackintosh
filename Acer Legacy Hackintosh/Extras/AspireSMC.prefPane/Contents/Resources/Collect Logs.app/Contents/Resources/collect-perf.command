#!/bin/bash
# collect-perf.command - performance probe (made for the Acer Aspire 5920G family), Mac OS X 10.6 - 10.11 (bash 3.2, no admin password).
#
# What it measures, once per second, from SMC5920G 1.3.2 (EFI 14 Nov or later):
#   per core: C0 residency (busy, per mille), average clock while running (APERF/MPERF), bus ratio, temperature
#   thermal throttling (TCC) and PROCHOT seconds, GPU core / shader / memory clock
#   SMC5920G 1.4.0 (14 Nov 15:00): fan RPM and EC fan levels (firmware / held), seconds in IDA per core, CPU MSRs
# and around it: top processes (kernel_task, WindowServer, mds ...), memory / swap / page-outs, disk and network totals.
#
# Phases (about 3 minutes):
#   1  idle            20 s   leave the machine alone
#   2  CPU test, 2 cores  30 s   two perl workers (fixed work, score = work per second)
#   3  CPU test, 1 core   20 s   one worker (single-core clock, IDA 2.7 GHz if the other core sleeps)
#   4  your workload   60 s   start what usually maxes the CPU (browser page, The Sims, a file copy), then press Enter
# Output: ~/Desktop/5920G-perf-<date>.txt. Nothing on the system is changed.

export PATH="/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
STAMP=$(date +%Y%m%d-%H%M%S)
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
{ DL="$HOME/Downloads"; [ "$(uname -r | LC_ALL=C cut -d. -f1)" != 8 ] || DL=/Users/Shared      # cp42a: 10.4 has no Downloads folder
mkdir -p "$DL" 2>/dev/null && [ -w "$DL" ] || DL="$HOME/Desktop"; }   # owner 17 Dec: logs to Downloads (Desktop can be iCloud)
cc_machine
OUT="${EFI5920G_LOG_DEST:-${EFI5920G_OUT:-$DL}}/$CC_MN-perf-$STAMP.txt"
# 1529v3b (Collect Logs app): EFI5920G_GUI=1 = "@@STEP n/10" lines, one "@@DONE <file>" / "@@FAIL <reason>", no read (phase 4
# starts after a 20 s countdown); EFI5920G_LOG_QUICK=1 skips the settle wait, the 120 s idle depth and phase 4. Unset: as before.
GUI=""; [ "${EFI5920G_GUI:-}" = 1 ] && GUI=1
QUICK=""; [ "${EFI5920G_LOG_QUICK:-}" = 1 ] && QUICK=1
PN=10      # Collect All reads this number
st() { [ -n "$GUI" ] && echo "@@STEP $1/$PN $2"; return 0; }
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
TMP=$(mktemp -d /tmp/5920g-perf.XXXXXX) || { echo "Could not start: no temporary folder could be made in /tmp. Free some disk space, then try again."; [ -n "$GUI" ] && echo "@@FAIL cannot create a temporary folder"; exit 1; }
WORKERS=""
# 1530 (10 Dec 085539 / 085636: two runs overlapped 51 s after boot): one run at a time. mkdir is atomic; the lock holds the
# pid; a lock whose pid is gone is taken over; ours is removed on exit.
LOCK=/tmp/acer5920g-perf.lock; LOCKED=""
GW=""; TD=""; ASKED=""; HOT=""
cleanup() { for p in $WORKERS; do kill "$p" 2>/dev/null; done; [ -n "$GW" ] && cc_killtree "$GW"; [ -n "$TD" ] && rm -rf "$TD"; rm -rf "$TMP"; [ -n "$LOCKED" ] && rm -rf "$LOCK"; LOCKED=""; cc_cleanup; }
trap cleanup EXIT
busy() { echo "$1"; [ -n "$GUI" ] && echo "@@FAIL $1"; exit 1; }
if ! mkdir "$LOCK" 2>/dev/null; then
    lp=$(cat "$LOCK/pid" 2>/dev/null); [ -z "$lp" ] && { sleep 1; lp=$(cat "$LOCK/pid" 2>/dev/null); }
    if [ -n "$lp" ] && ps -p "$lp" > /dev/null 2>&1; then busy "A performance run is already going."; fi
    rm -rf "$LOCK"; mkdir "$LOCK" 2>/dev/null || busy "A performance run is already going."
fi
LOCKED=1; echo $$ > "$LOCK/pid"
# no other collector at the same time (collect-all-logs runs this one before collect-boot-logs, so its own run passes)
# cp27a (on request): the app starts us with sh -c "<text>", and that text names
# every collector, so this always found one. Only a shell that runs such a file counts: its first word after the options is the path.
other=$(ps -axww -o pid,command 2>/dev/null | LC_ALL=C awk -v me=$$ '$1 != me {
    s = $0; sub(/^ *[0-9]+ +/, "", s)
    if (s ~ /^([^ ]*\/)?-?(ba)?sh +([^-;&|"\047][^;&|"\047]*)?collect-(boot-logs|radio-diag|trackpad-test|mediakeys-test)[.]command( |$)/) {
        sub(/.*collect-/, "collect-", s); sub(/[.]command.*/, "", s); print s; exit } }')
[ -n "$other" ] && busy "Another log collector ($other) is running. Wait until it finishes, then try again."
# 1529v3 (10 Dec: 3 of 5 perf files ended at "busiest now", the window closed during the silent settle wait): a stop or a
# closed Terminal window (HUP) says so in the file, with the phase it was in
PHASE="start"
# 1529v3d (review 13): a stop also writes what the finished phases measured (guard lines + raw samples) before it exits
stopped() {
    trap '' INT TERM HUP      # cp12 (B2)
    # Collect Logs: the unchecked report goes. cp14b (B1): before the message, whose reader can be gone (SIGPIPE ended us here)
    [ -n "$GUI" ] && { cleanup; echo "@@FAIL stopped during $PHASE"; exit 1; }
    [ -n "${CC_ONE:-}" ] || { echo; echo "Stopped before anything was measured."; exit 1; }
    for p in $WORKERS; do kill "$p" 2>/dev/null; done
    [ -z "${CC_PFD:-}" ] || { echo; echo "Stopped during the check for private details, so the result was not kept."; exit 1; }      # cp13 (F4): no second check
    { echo "STOPPED during: $PHASE (window closed or Ctrl-C; nothing after this line was measured)"
      [ -s "$TMP/guard.txt" ] && { echo "Guard / PLimit per finished phase:"; cat "$TMP/guard.txt"; }
      [ -s "$TMP/samples.txt" ] && { echo "Raw samples so far: phase sec busy0 mhz0 ratio0 busy1 mhz1 ratio1 temp0 temp1 tcc-sec prochot-sec gpu-core gpu-shader gpu-mem fan-rpm fan-auto fan-held ida0 ida1 gpu-temp gpu-throttle-worst gpu-throttle-worst-mhz"; cat "$TMP/samples.txt"; }
    } >> "$OUT" 2>/dev/null
    echo; echo "Stopped. Checking what was measured so far for private details…"
    if cc_onedone; then echo "What was measured so far is in ${CC_ONEF##*/}."; else echo "A private detail could not be removed, so the result was not kept."; fi
    exit 1
}
trap stopped INT TERM HUP

say() { echo "$*"; echo "$*" >> "$OUT"; }
line() { say "------------------------------------------------------------------------"; }

# one sample line: phase sec busy0 mhz0 ratio0 busy1 mhz1 ratio1 temp0 temp1 tcc prochot gcore gshader gmem
#                  fanrpm fanauto fanheld ida0 ida1 gputemp gputhrottle gputhrottlemhz (-1 when the SMC5920G build has no such value)
sample() {
    ioreg -rc SMC5920G -d 1 2>/dev/null | awk -v ph="$1" -v s="$2" '
        function h2d(h,   i, n) { n = 0; h = tolower(h); for (i = 1; i <= length(h); i++) n = n * 16 + index("0123456789abcdef", substr(h, i, 1)) - 1; return n }
        function num(k) { return (k in v) ? v[k] : -1 }
        /^ *"[a-z0-9-]+" = [0-9]+$/ { k = $1; gsub(/"/, "", k); v[k] = $3 }
        /"cpu-temps" = </ { d = $0; sub(/.*</, "", d); sub(/>.*/, "", d); t0 = h2d(substr(d, 1, 2)); t1 = h2d(substr(d, 9, 2)) }
        END { if (!("cpu0-ratio-x10" in v)) exit 1
              printf "%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", ph, s, num("cpu0-busy"), num("cpu0-mhz"), num("cpu0-ratio-x10"),
                     num("cpu1-busy"), num("cpu1-mhz"), num("cpu1-ratio-x10"), t0, t1, num("cpu-tcc-sec"), num("cpu-prochot-sec"),
                     num("gpu-core-mhz"), num("gpu-shader-mhz"), num("gpu-mem-mhz"),
                     num("fan-rpm"), num("fan-level-auto"), num("fan-level-held"), num("cpu0-ida-sec"), num("cpu1-ida-sec"),
                     num("gpu-temp"), num("gpu-throttle-worst"), num("gpu-throttle-worst-mhz") }'
}

run_phase() {      # run_phase <name> <seconds>; cp27a: a load ends early at 97 C (processor) or 100 C (graphics chip)
    local ph=$1 n=$2 i=0 l t
    while [ $i -lt $n ]; do
        if l=$(sample "$ph" $i); then
            echo "$l" >> "$TMP/samples.txt"; set -- $l
            t=$9; [ "${10}" -gt "$t" ] && t=${10}
            if [ -n "$WORKERS$GW" ] && { [ "$t" -ge 97 ] || [ "${21}" -ge 100 ]; }; then
                for p in $WORKERS; do kill "$p" 2>/dev/null; done; [ -n "$GW" ] && cc_killtree "$GW"; GW=""
                HOT="$HOT $ph "; say "phase $ph stopped after $i s: processor $t C, graphics chip ${21} C"; break
            fi
        fi
        i=$((i + 1))
        printf '\r  %s: %2d / %d s' "$ph" $i $n
        sleep 1
    done
    printf '\r%60s\r' ''
    batt "$ph"
    guardline "$ph"
}

# 1529v3d (review 6): one line per phase with SMC5920G's thermal guard and the last PLimit it sent, plus the P-state
# MSRs it publishes (0x19A / 0x19C are shown only if a build publishes them)
guardline() {
    ioreg -rc SMC5920G -d 1 2>/dev/null | awk -v ph="$1" '
        /^ *"(guard-stage|guard-odcm|guard-temp|plimit-sent|plimit-now|plimit-target|msr-199-perf-ctl|msr-198-perf-status|msr-19a[a-z-]*|msr-19c[a-z-]*)" = / {
            k = $1; gsub(/"/, "", k); l = l " " k "=" $3 }
        END { if (l != "") printf "guard %s:%s\n", ph, l }' | tee -a "$TMP/guard.txt" >> "$OUT"
}

# 19 Nov 18:50 (owner: battery life): one line per phase from the battery gauge. On battery Amperage is the discharge
# current, so mA x mV = the whole machine's power draw; on AC it is not a draw figure.
# 27 Nov (26 Nov 08:13 log: "-2147483648 mA", "2147483.6 W"): the gauge writes a negative current as a 64-bit
# two's-complement number (18446744073709548884 = -2732 mA) that awk's doubles cannot hold to the last digit, so the
# value comes from its last 9 digits; InstantAmperage is 16-bit (63350 = -2186 mA). On battery: the time left at
# that draw.
batt() {
    ioreg -rc AppleSmartBattery 2>/dev/null | awk -v ph="$1" '
        function s64(x,   k) { if (length(x) < 19) return x + 0; k = 709551616 - substr(x, length(x) - 8); if (k < 0) k += 1000000000; return -k }
        function amp(x) { x = s64(x); return (x > 32767 && x < 65536) ? x - 65536 : x }
        /"ExternalConnected" = / { ac = $NF } /"Voltage" = / { v = $NF } /"CurrentCapacity" = / { c = $NF }
        /"MaxCapacity" = / { m = $NF } /"InstantAmperage" = / { ia = $NF } /"Amperage" = / && !/Instant|Legacy/ { a = $NF }
        END { if (v == "") exit; a = amp(a); ia = amp(ia)
              w = (a < 0 ? -a : a) * v / 1000000; left = ""
              if (ac != "Yes" && a < -50) { mins = int(c * 60 / -a); left = sprintf("  about %d:%02d left at this draw", mins / 60, mins % 60) }
              printf "  %-5s %s  %5d mA (instant %5d)  %5d mV  %4.1f W  %d / %d mAh%s\n", ph, (ac == "Yes" ? "AC     " : "battery"), a, ia, v, w, c, m, left }' >> "$TMP/batt.txt"
}

perl_worker() {    # perl_worker <seconds> <outfile>: fixed chunks of integer work until the time is up, prints chunks done
    perl -MTime::HiRes=time -e 'my $t = time; my $e = $t + $ARGV[0]; my ($n, $x) = (0, 0);
        $SIG{TERM} = sub { printf "%d\n", $n * $ARGV[0] / (time - $t + .001); exit };      # stopped by heat: what it would have reached
        while (time < $e) { for my $i (1 .. 200000) { $x = ($x + $i * 7) % 1000003 } $n++ } print "$n\n"' "$1" > "$2" &
    WORKERS="$WORKERS $!"
}

topsnap() {        # topsnap <label> <interval>: second sample of top (the first has no CPU deltas)
    {
        echo "== top: $1"
        top -l 2 -s "$2" -o cpu -n 14 -stats pid,command,cpu,time,threads 2>/dev/null | awk 'f >= 2; /^Processes:/ {f++}'
    } >> "$TMP/top.txt" 2>&1
}

sysstate() {       # sysstate <label>
    {
        echo "== $1"
        sysctl vm.swapusage vm.loadavg 2>/dev/null
        vm_stat 2>/dev/null | egrep "Pages (free|active|inactive|wired|paged out)|Pageouts|Pageins|page(ins|outs)"
        netstat -ib 2>/dev/null | awk 'NR == 1 { print; next } $1 ~ /^en[0-9]/ && $3 ~ /Link/ {
            if ($4 ~ /^[0-9a-fA-F]+(:[0-9a-fA-F]+)+$/) $4 = "REDACTED"; print }'   # 1530: no MAC addresses in the report
        iostat -d -K 2>/dev/null | head -3
    } >> "$TMP/state.txt" 2>&1
}

# cp13 (F3): written as NOT-CHECKED-<name> ($OUT) until cc_onedone has checked it
cc_onefile "$OUT" || { echo "Could not start: $OUT cannot be written. Check that the folder is there and not locked, then try again."; [ -n "$GUI" ] && echo "@@FAIL cannot write $OUT"; exit 1; }
trap stopped INT TERM HUP; OUT=$CC_ONE
# 1529v (log pass O6): what this machine is (Extras/machine-kind.sh); the SMC5920G advice and title only on the 5920G family
HERE=$(cd "$(dirname "$0")" && pwd); TOP="$HERE"; MACHINE=""
for mk in "$HERE/Extras/machine-kind.sh" "$HERE/extras/machine-kind.sh"; do [ -f "$mk" ] && { . "$mk" > /dev/null 2>&1; break; }; done
[ -n "$MACHINE" ] || { if cc_kgrep -q SMC5920G > /dev/null || { [ $? = 2 ] && cc_limit 30 ioreg -r -c SMC5920G 2>/dev/null | grep -q SMC5920G; }; then MACHINE=acer; else MACHINE=pc; fi; }
case "$MACHINE" in acer) THIS_KIND=laptop ;; mac) THIS_KIND=mac ;; *) THIS_KIND=hack ;; esac; THIS_EGG=""; this=$(this_name lower)
echo "Measuring how $this performs, for 5 to 10 minutes. The report goes to ${CC_ONEF##*/}…"
if [ "$MACHINE" = acer ]; then say "$CC_MD performance probe - $(date)"
else say "Performance probe - $(sysctl -n hw.model 2>/dev/null)${MODEL_NAME:+ ($MODEL_NAME)} - $(date)"; fi
say "$(sw_vers -productName 2>/dev/null) $(sw_vers -productVersion 2>/dev/null) ($(sw_vers -buildVersion 2>/dev/null)), $(sysctl -n hw.model 2>/dev/null), $(($(sysctl -n hw.memsize 2>/dev/null) / 1048576)) MB"
say "boot-args: $(sysctl -n kern.bootargs 2>/dev/null)"
say "uptime: $(uptime | sed 's/^ *//')"
if [ "${CC_KTO:-0}" = 1 ]; then say "kexts: (kextstat timed out)"
else say "kexts: $(cc_kgrep -E 'SMC5920G|IOPCIFamily|AppleACPIPlatform |VoodooHDA|GeForce |NVDAResman' | awk '{printf "%s %s  ", $6, $7}')"; fi
if ! sample check 0 > /dev/null; then
    if [ "$MACHINE" = acer ]; then say "SMC5920G 1.3.2 telemetry not found (ioreg has no cpu0-ratio-x10): install the EFI of 14 Nov or later."
    else say "No SMC5920G on this machine (MacintoshSMC / LegacySMC): CPU-ratio phases skipped."; fi
    say "Continuing with the process, memory and disk part only."
    NOSMC=1
else
    say "SMC5920G: $(ioreg -rc SMC5920G -d 1 | awk '/"cpu-nominal-khz"|"cpu-aperf-mperf"|"gpu-bar0"|"platform-id-max-ratio-x10"|"fan-control"|"ida-disengage-cleared"|"tsc-hpet-khz"|"tsc-skew-boot"|"tsc-skew-wake"|"wake-count"/ {printf "%s %s %s  ", $1, $2, $3}')"
    # 1.5.0: sleep / wake trace (previous boot's record) and trace state
    ioreg -rc SMC5920G -d 1 2>/dev/null | awk '/"last-sleep" = |"sleep-trace" = |"sleep-wake-interest" = |"wake-watchdog-sec" = / { sub(/^ *\|* */, ""); print }' | while read -r l; do say "  $l"; done
    # 1.4.0 MSR snapshot taken at kext start (decimal in ioreg; hex here when bc is there)
    ioreg -rc SMC5920G -d 1 2>/dev/null | awk '/"msr-[0-9a-f]+-[a-z0-9-]+" = [0-9]+$/ { k = $1; gsub(/"/, "", k); print k, $3 }' | while read -r k v; do
        h=$(echo "obase=16; $v" | bc 2>/dev/null)
        say "  $k = $v${h:+ (0x$h)}"
    done
    ioreg -rc SMC5920G -d 1 2>/dev/null | awk '/"msr-boot" = </ { sub(/^ *\|* */, ""); print }' | while read -r l; do say "  $l"; done
fi
line
echo
# 19 Nov 13:30: the 13:00 run started 46 s after boot with load 6.9: "idle" was 30 % busy and in the one-core phase the
# other core was 55 % busy, so IDA (needs the second core asleep) could not show either way. Wait for a quiet system.
# 19 Nov 14:20 owner: the wait took forever and the screen saver would start. No wait: the load is recorded instead.
# 1530 (10 Dec 085539: started 51 s after boot): nothing is measured before 5 minutes of uptime (kern.boottime, 10.4+).
# 1530 pass E (perf 115612: "uptime was 1796864172 s"): the sed needs the first "sec =", not the greedy last one (usec)
BT=$(sysctl -n kern.boottime 2>/dev/null | sed -E 's/^[^0-9]*sec = ([0-9]+).*/\1/')
# 1530 (pass D, 105621: measured 19 s after a 16-minute sleep): from the later of start-up and the last wake (10.7+)
WT=$(sysctl -n kern.waketime 2>/dev/null | sed -E 's/^[^0-9]*sec = ([0-9]+).*/\1/'); SW="start-up"
case "$WT" in ''|*[!0-9]*) ;; *) case "$BT" in ''|*[!0-9]*) ;; *) [ "$WT" -gt "$BT" ] && { BT=$WT; SW="wake"; } ;; esac ;; esac
case "$BT" in ''|*[!0-9]*) UPS=300 ;; *) UPS=$(( $(date +%s) - BT )) ;; esac
UW=0
# cp27a (on request): start-up and settling waits count together. The app
# passes a folder of its own (EFI5920G_LOG_ASK), shows the @@ASK text and answers with an empty file settle.go in it; in Terminal it is Return.
# Without an answer the wait goes on as before and the test starts by itself.
ASKD=""; case "${EFI5920G_LOG_ASK:-}" in /*) [ -d "$EFI5920G_LOG_ASK" ] && ASKD=$EFI5920G_LOG_ASK ;; esac
WAITED=0; GO=""
go_on() {      # go_on <seconds it waits at most from now>: 0 = the person wants to go on
    [ -n "$GO" ] && return 0
    [ "$WAITED" -ge 90 ] || return 1
    if [ -n "$GUI" ]; then
        [ -n "$ASKD" ] || return 1
        if [ -z "$ASKED" ]; then
            ASKED=1; echo "@@ASK settle $1 $(this_name) is still busy after $WAITED seconds$(who_busy). Continue now, or wait until it is quiet? The readings at rest are only exact when it is quiet."
        fi
        [ -f "$ASKD/settle.go" ] || return 1
    elif [ -t 0 ]; then
        [ -n "$ASKED" ] || { ASKED=1; echo "Still busy after $WAITED seconds$(who_busy). Press Return to go on now, or just wait ($1 seconds at most)."; }
        read -t 1 -r x || return 1
    else return 1; fi
    GO=1; say "wait: not quiet, went on after $WAITED s because you chose to$(who_busy)"
}
who_busy() { ps -Arco pcpu,comm 2>/dev/null | awk 'NR == 2 { c = $1; $1 = ""; sub(/^ /, ""); printf " (busiest: %s, %s %%)", $0, c }'; }
ask_end() { [ -n "$ASKED" ] && [ -n "$GUI" ] && echo "@@ASKEND settle"; ASKED=""; return 0; }
if [ "$UPS" -lt 300 ]; then
	PHASE="waiting for start-up to settle"; st 1 "Waiting for start-up to settle…"
	left=$((300 - UPS))
	while [ $left -gt 0 ]; do
		echo "Waiting for start-up to settle: $left s left…"
		s=5; [ $left -lt 5 ] && s=$left
		sleep $s; left=$((left - s)); UW=$((UW + s)); WAITED=$UW
		go_on $((left + 180)) && break
	done
fi
say "machine: $CC_MD ($CC_MW)"
say "this start: $(cc_kind)"
say "start-up wait: $UW s ($UPS s since $SW at launch)"
say "load at start: $(sysctl -n vm.loadavg 2>/dev/null)  (the settle step below waits for the CPU to be 85 % idle)"
# 2.8.1 (21 Nov 02:35 run: load 8, "idle" 100 % busy - a YouTube app was playing): who is busy right now
say "busiest now: $(ps -Arco pcpu,comm 2>/dev/null | sed -n '2,5p' | awk '{ c = $1; $1 = ""; sub(/^ /, ""); printf "%s %s%%; ", $0, c }')"
DRAWS=$(ps -axo comm= 2>/dev/null | LC_ALL=C sed -n -E 's#^.*/(VacuumTube[A-Za-z -]*|Safari|Google Chrome|Chromium|firefox|Firefox|Opera|TenFourFox|Interweb|VLC|MPlayerX|QuickTime Player|iTunes|Music|TV|Plex|DVD Player|Photo Booth|FaceTime|ScreensharingAgent)$#\1#p' | sort -u | awk '{ s = s (s == "" ? "" : ", ") $0 } END { print s }')
say "open now: ${DRAWS:-no browser or player}${DRAWS:+ (a playing video or screen sharing makes the graphics figures too low)}"
# 3 Dec 1529t (audit P2: perf-040729 idle phase began at load 6.35, fontd 29 %): wait up to 3 minutes for the system to
# settle before the idle phase, so idle figures compare across releases. cp5 (deep pass 2 s9: the load average stayed
# above 1.0 in 10 of 12 captures, e.g. 1.05 at 95.6 % idle on 10.9.5, so every run sat the whole 180 s): settled = CPU
# idle 85 % or more in two 5-second samples in a row (top -l 2, 10.4 up), with a line every 15 s while it waits.
cpu_idle() { top -l 2 -s 5 -n 0 2>/dev/null | awk '/^CPU usage/ { for (i = 2; i <= NF; i++) if ($i ~ /^idle/) { v = $(i - 1); sub(/%/, "", v); x = v } } END { print (x == "" ? -1 : int(x)) }'; }
st 1 "Waiting for the system to settle (up to 3 minutes)…"
w=0; wt=0; ok=0; idl=-1; [ -n "$GO" ] && w=36; [ -n "$QUICK" ] && { w=36; say "quick: settle wait skipped"; }
[ -z "$QUICK" ] && { PHASE="waiting for the CPU to settle"; echo "Waiting for the system to settle (up to 3 minutes; the test carries on by itself)…"; }
while [ $w -lt 36 ]; do
	idl=$(cpu_idle)                                  # takes about 5 s
	[ "$idl" -lt 0 ] && { sleep 5; idl=-1; }         # no top output: keep the old pace
	if [ "$idl" -ge 85 ]; then ok=$((ok + 1)); else ok=0; fi
	w=$((w + 1)); wt=$((wt + 5))
	[ $ok -ge 2 ] && break
	WAITED=$((UW + wt)); go_on $((180 - w * 5)) && break
	[ $((w % 3)) -eq 0 ] && echo "Still settling: CPU ${idl} % idle (85 % twice in a row needed), $((180 - w * 5)) seconds at most to go…"
done
ask_end
[ -z "$QUICK$GO" ] && [ $ok -lt 2 ] && say "settle: CPU idle never reached 85 % twice in a row in 180 s (last ${idl} %): the idle and one-core phases are not clean"
if [ -n "$QUICK" ]; then say "load before idle phase: $(sysctl -n vm.loadavg 2>/dev/null)"; else say "load before idle phase: $(sysctl -n vm.loadavg 2>/dev/null), CPU idle ${idl} % (waited $wt s)"; fi
# cp27a: the drawing, memory and disk tests of the 29 Dec handover (tests/gltest.py, clip.bin, hwtest.py), with OS X's own Python 2 (10.5 - 10.15).
# The app's copy of them is root's, so the logged-in user gets a root-owned copy he can only read; they never run as root.
CU=$(stat -f %Su /dev/console 2>/dev/null); PY=""; PYWHY="the test files are not in this copy"
asuser() { if [ "$(id -u)" = 0 ]; then [ -n "$CU" ] && [ "$CU" != root ] || return 1; sudo -H -u "$CU" "$@"; else "$@"; fi; }
if [ -f "$HERE/tests/gltest.py" ] && [ -f "$HERE/tests/clip.bin" ] && [ -f "$HERE/tests/hwtest.py" ]; then
    if [ "$CC_DARWIN" -lt 9 ] || [ "$CC_DARWIN" -gt 19 ] || [ ! -x /usr/bin/python ]; then PYWHY="they need OS X 10.5 to macOS 10.15 with its own Python"
    elif TD=$(mktemp -d /tmp/acer-helpers.XXXXXX) && chmod 755 "$TD" && cp "$HERE/tests/gltest.py" "$HERE/tests/clip.bin" "$HERE/tests/hwtest.py" "$TD/" && chmod 644 "$TD/gltest.py" "$TD/clip.bin" "$TD/hwtest.py" && mkdir "$TD/w"; then
        [ "$(id -u)" = 0 ] && [ -n "$CU" ] && chown "$CU" "$TD/w" 2>/dev/null
        if cc_limit 20 asuser /usr/bin/python -c 'import ctypes' > /dev/null 2>&1 < /dev/null; then PY=/usr/bin/python; else PYWHY="nobody is logged in, or Python does not start"; fi
    fi
fi
glt() { asuser "$PY" "$TD/gltest.py" "$@"; }
gpu_worker() { ( cc_limit $(($1 + 20)) glt load "$1" ) > "$2" 2>&1 < /dev/null & GW=$!; }      # nothing shows on the screen
st 2 "Measuring idle for 20 seconds. Please leave $this alone…"
PHASE="phase 1 (idle)"; echo "Part 1 of 7: measuring idle for 20 seconds. Please leave $this alone…"
sysstate "start"
topsnap "idle" 5 &
run_phase idle 20
wait
# 1529x: idle depth. SMC5920G once a second for 120 s; seconds with both cores under 10 % busy (cpu0/1-busy < 100 per
# mille) are idle samples; their median tsc-running-pct says how deep the cores slept: < 60 ok (deep C-states),
# >= 97 over 30+ idle samples none (the cores never left C0/C1), else n/a. Skipped without SMC5920G.
st 3 "Measuring how deeply the CPU sleeps, for 2 minutes. Please still leave $this alone…"
[ -n "$QUICK" ] && say "quick: idle depth (120 s) skipped"
if [ -z "$QUICK" ] && ioreg -rc SMC5920G -d 1 2>/dev/null | grep -q '"tsc-running-pct"'; then
    echo "Measuring how deeply the CPU sleeps, for 2 more minutes. Please still leave $this alone…"
    i=0; : > "$TMP/idle-depth.txt"
    while [ $i -lt 120 ]; do
        ioreg -rc SMC5920G -d 1 2>/dev/null | awk '/"cpu0-busy"/ {a=$NF} /"cpu1-busy"/ {b=$NF} /"tsc-running-pct"/ {t=$NF}
            END { if (a != "" && b != "" && t != "" && a < 100 && b < 100) print t }' >> "$TMP/idle-depth.txt"
        sleep 1; i=$((i + 1))
    done
    n=$(wc -l < "$TMP/idle-depth.txt" | tr -d ' ')
    m=$(sort -n "$TMP/idle-depth.txt" | awk '{ v[NR] = $1 } END { if (NR) print v[int((NR + 1) / 2)] }')
    if [ -n "$m" ] && [ "$m" -lt 60 ]; then v=ok
    elif [ -n "$m" ] && [ "$m" -ge 97 ] && [ "$n" -ge 30 ]; then v=none
    else v=n/a; fi
    run_phase rest 5
    say "idle depth: $n idle samples of 120, median tsc-running-pct ${m:-none}: $v"
fi

st 4 "Testing the CPU on both cores for 30 seconds…"
PHASE="phase 2 (both cores)"; echo "Part 2 of 7: testing the CPU on both cores for 30 seconds…"
perl_worker 30 "$TMP/w2a"; perl_worker 30 "$TMP/w2b"
run_phase cpu2 30
wait; WORKERS=""

st 5 "Testing the CPU on one core for 20 seconds…"
PHASE="phase 3 (one core)"; echo "Part 3 of 7: testing the CPU on one core for 20 seconds…"
perl_worker 20 "$TMP/w1"
run_phase cpu1 20
wait; WORKERS=""

# 19 Nov 21:40 (owner: games should perform well): a graphics load, so the report shows whether the GeForce reaches its
# full clocks (the CPU phases leave it in its lowest state: 168 / 337 / 100 MHz core / shader / memory on 10.9). The system's own screen saver is the load: 15 s.
SS=/System/Library/Frameworks/ScreenSaver.framework/Resources/ScreenSaverEngine.app/Contents/MacOS/ScreenSaverEngine
[ -x "$SS" ] || SS=/System/Library/CoreServices/ScreenSaverEngine.app/Contents/MacOS/ScreenSaverEngine
PHASE="graphics"
if [ -n "$PY" ] && [ "$1" != nogpu ]; then
    st 6 "Testing the graphics chip for 20 seconds. Nothing shows on the screen…"
    echo "Part 4 of 7: testing the graphics chip for 20 seconds. Nothing shows on the screen…"
    gpu_worker 20 "$TMP/gl-load"; run_phase gpu 20; wait; GW=""
fi
if grep -q '^BENCH' "$TMP/gl-load" 2>/dev/null; then :
elif [ -x "$SS" ] && [ "$1" != "nogpu" ]; then      # as before cp27a
    st 6 "Testing the graphics for 15 seconds with the screen saver. Please don't touch the mouse or keyboard…"
    echo "Testing the graphics for 15 seconds: the screen saver will show. Please don't touch the mouse or keyboard until it goes away…"
    sleep 2
    "$SS" -module Flurry > /dev/null 2>&1 &     # 27 Nov: Flurry (OpenGL) - the default module barely used the GPU
    SSP=$!
    sleep 2
    run_phase saver 13
    kill $SSP 2> /dev/null
    wait $SSP 2> /dev/null
fi


# cp27a: both cores and the graphics chip together, then how fast it cools down
if [ -z "$NOSMC" ]; then
    st 7 "Testing the processor and the graphics chip together for 30 seconds, then cooling down for 30. The fan gets loud…"
    PHASE="full load"; echo "Part 5 of 7: processor and graphics chip together for 30 seconds, then cooling down for 30. The fan gets loud…"
    perl_worker 30 "$TMP/w3a"; perl_worker 30 "$TMP/w3b"; [ -n "$PY" ] && [ "$1" != nogpu ] && gpu_worker 30 "$TMP/gl-all"
    run_phase all 30; wait; WORKERS=""; GW=""
    PHASE="cooling down"; run_phase cool 30
fi

# cp27a: what the graphics chip can do and how fast graphics, memory and disk are. Every check is a program of its own with a time
# limit, so a driver that hangs costs one check.
: > "$TMP/checks"; : > "$TMP/speeds"
st 8 "Testing what the graphics can do, and the speed of graphics, memory and disk. Nothing shows on the screen…"
if [ -n "$PY" ] && [ "$1" != nogpu ] && [ -z "$QUICK" ]; then
    PHASE="graphics checks"; echo "Part 6 of 7: testing what the graphics can do, and the speed of graphics, memory and disk…"
    cc_limit 40 glt info > "$TMP/gl-info" 2>&1 < /dev/null
    if grep -q '^renderer: ' "$TMP/gl-info"; then cc_limit 20 glt names > "$TMP/gl-names" 2>/dev/null < /dev/null
    else : > "$TMP/gl-names"; printf 'CHECK\tGraphics drawing tests\tnot tested\tOpenGL did not start here: %s\n' "$(tail -n 1 "$TMP/gl-info" | cut -c1-200)" >> "$TMP/checks"; fi
    i=0; n=$(grep -c "$(printf '\t')" "$TMP/gl-names")
    while IFS="$(printf '\t')" read -r id what; do
        [ -n "$what" ] || continue
        i=$((i + 1)); [ $((i % 6)) = 1 ] && echo "Graphics check $i of $n…"
        cc_limit 45 glt check "$id" > "$TMP/one" 2>&1 < /dev/null; r=$?
        if grep -q '^CHECK' "$TMP/one"; then grep '^CHECK' "$TMP/one" >> "$TMP/checks"
        elif [ $r = 124 ]; then printf 'CHECK\tGraphics: %s [%s]\tFAILS\tit hung and was stopped after 45 s\n' "$what" "$id" >> "$TMP/checks"
        else printf 'CHECK\tGraphics: %s [%s]\tFAILS\tthe test crashed (code %s)\n' "$what" "$id" $r >> "$TMP/checks"; fi
    done < "$TMP/gl-names"
    PHASE="speeds"; echo "Measuring the speed of graphics, memory and disk…"
    [ -s "$TMP/gl-names" ] && for b in fill texture shader triangles upload readback; do cc_limit 30 glt bench $b < /dev/null; done >> "$TMP/speeds" 2>&1
    cc_limit 60 asuser "$PY" "$TD/hwtest.py" memory 256 >> "$TMP/speeds" 2>&1 < /dev/null
    if [ "$(df -k / 2>/dev/null | awk 'NR == 2 { print int($4 / 1024) }')" -ge 1000 ] 2>/dev/null; then cc_limit 60 asuser "$PY" "$TD/hwtest.py" disk "$TD/w" 256 >> "$TMP/speeds" 2>&1 < /dev/null
    else printf 'CHECK\tDisk\tnot tested\tless than 1 GB free on the start-up disk\n' >> "$TMP/checks"; fi
    grep '^CHECK' "$TMP/speeds" >> "$TMP/checks"
elif [ "$1" != nogpu ]; then say "graphics checks: left out ($([ -n "$QUICK" ] && echo "quick" || echo "$PYWHY"))"; fi

echo
PHASE="phase 4 (workload)"; echo "Part 7 of 7: measuring your own workload for 60 seconds."
echo "Start what usually keeps the CPU busiest (a heavy web page or video, The Sims, a big file copy, Word)."
st 9 "Start what usually keeps the CPU busiest (a web page, a game, a file copy). Measuring starts in 20 seconds and takes 60…"
if [ -n "$QUICK" ]; then a=s; say "quick: phase 4 (workload) skipped"
elif [ -n "$GUI" ]; then
    a=""; what="not given (Collect Logs app)"
    for i in 20 15 10 5; do echo "Measuring starts in $i seconds…"; sleep 5; done
else
printf 'Press Enter when it is running (or type s and Enter to skip): '
read -r a
fi
if [ "$a" != s ] && [ "$a" != S ]; then
    [ -n "$GUI" ] || { printf 'What is running? (one line, for the report): '; read -r what; }
    say "workload: ${what:-not given}"
    sysstate "workload start"
    (topsnap "workload 1" 10; topsnap "workload 2" 10; topsnap "workload 3" 10) &
    run_phase work 60
    wait
    sysstate "workload end"
else
    say "workload: skipped"
fi
sysstate "end"

# ---------------------------------------------------------------- report
st 10 "Writing the report…"
if [ -z "$NOSMC" ] && [ -s "$TMP/samples.txt" ]; then      # cp27a: a verdict for each phase, by the measure of the 29 Dec handover
    LC_ALL=C awk -v nom="$(ioreg -rc SMC5920G -d 1 2>/dev/null | awk '/"cpu-nominal-khz" = / { print int($NF / 1000); exit }')" -v hot="$HOT" -v drawing="$DRAWS" -v cool="$(ioreg -rc SMC5920G -d 1 2>/dev/null | awk '/"cool-mode" = / { print $NF + 0; exit }')" '
        { p = $1; n[p]++; b[p] += $3 + $6; q = ($5 > $8) ? $5 : $8; if (q > 0 && (!(p in rl) || q < rl[p])) rl[p] = q; if (q > rh[p]) rh[p] = q; if ($4 > 0) { m[p] += $4; c[p]++ } if ($7 > 0) { m[p] += $7; c[p]++ }
          if ($4 > mx[p]) mx[p] = $4; if ($7 > mx[p]) mx[p] = $7
          t = ($9 > $10) ? $9 : $10; if (t > tx[p]) tx[p] = t; tl[p] = t
          if ($13 > 0) { gs[p] += $13; gc[p]++; if ($13 > gm) gm = $13; k = $13 "/" $14 "/" $15; if (index(" " g[p] " ", " " k " ") == 0) g[p] = g[p] (g[p] == "" ? "" : " ") k }
          if ($16 > fx[p]) fx[p] = $16; if ($21 > gt[p]) gt[p] = $21
          if ($22 >= 0 && (!(p in th) || $22 != th[p])) th[p] = $22
          if ($19 >= 0) { if (!(p in i0)) i0[p] = $19 + $20; i1[p] = $19 + $20 } }
        function ck(a, b, d) { printf "CHECK\t%s\t%s\t%s\n", a, b, d }
        function clk(p) { return c[p] ? m[p] / c[p] : 0 }
        function wf(x) { return x ? "works" : "FAILS" }
        function held(x, t) { return !x && cool > 0 && t >= cool }      # slowed by cool mode, which the owner chooses
        function hw(x, t) { return held(x, t) ? "not tested" : wf(x) }
        function hs(x, t) { return held(x, t) ? sprintf("; cool mode is set to %d C and slowed it on purpose", cool) : "" }
        END {
          if (!nom) nom = 2500
          if (index(hot, " cpu2 ")) ck("Processor speed", "FAILS", sprintf("stopped after %d s at %d C: check the fan and the cooler", n["cpu2"], tx["cpu2"]))
          else if (n["cpu2"]) ck("Processor speed", hw(clk("cpu2") >= nom * .95, tx["cpu2"]), sprintf("both cores busy at %d MHz of %d, up to %d C%s", clk("cpu2"), nom, tx["cpu2"], hs(clk("cpu2") >= nom * .95, tx["cpu2"])))
          w = (tx["cpu1"] > tx["cpu2"]) ? tx["cpu1"] : tx["cpu2"]      # cool mode gives the speed back in steps, so the phase before counts too
          if (index(hot, " cpu1 ")) ck("Processor speed-up on one core (IDA)", "not tested", "cut short by heat")
          else if (n["cpu1"]) ck("Processor speed-up on one core (IDA)", hw(mx["cpu1"] > nom * 1.02, w), sprintf("up to %d MHz, %d s above the normal speed%s", mx["cpu1"], i1["cpu1"] - i0["cpu1"], hs(mx["cpu1"] > nom * 1.02, w)))
          if (("idle" in rl) && ("cpu2" in rh)) ck("Processor slows down at rest", (rl["idle"] < rh["cpu2"]) ? "works" : (b["idle"] / n["idle"] > 300) ? "not tested" : "FAILS", sprintf("ratio %.1f at rest, %.1f busy", rl["idle"] / 10, rh["cpu2"] / 10))
          if (index(hot, " all ")) ck("Speed under full load (heat)", "FAILS", sprintf("stopped after %d s, processor %d C, graphics chip %d C: check the fan and the cooler", n["all"], tx["all"], gt["all"]))
          else if (n["all"]) ck("Speed under full load (heat)", hw(clk("all") >= nom * .9, tx["all"]), sprintf("%d MHz of %d with the graphics chip busy too, processor up to %d C, graphics chip %d C, fan up to %d RPM%s", clk("all"), nom, tx["all"], gt["all"], fx["all"], hs(clk("all") >= nom * .9, tx["all"])))
          if (n["all"] && n["cool"]) ck("Cooling", wf(tl["cool"] <= tx["all"] - 10), sprintf("%d C under load, %d C after %d s", tx["all"], tl["cool"], n["cool"]))
          if (gm && gc["gpu"]) ck("Graphics chip speeds up under load", wf(gs["gpu"] / gc["gpu"] >= gm * .85), sprintf("average %d MHz under load, highest seen %d (%s)%s", gs["gpu"] / gc["gpu"], gm, g["gpu"], ("gpu" in th) ? ", throttle reading " th["gpu"] : ""))
          # at rest: judged after the two minutes of rest, since SMC8730G steps down one level every 10 s on purpose
          r = n["rest"] ? "rest" : "idle"
          if (gm && gc[r]) {
              x = gs[r] / gc[r]; d = sprintf("average %d MHz at rest, highest seen %d (%s)", x, gm, g[r])
              if (x < gm * .85) ck("Graphics chip slows down at rest", "works", d)
              else if (drawing != "") ck("Graphics chip slows down at rest", "not tested", "it was not at rest, open: " drawing "; " d)
              else if (b[r] / n[r] > 300) ck("Graphics chip slows down at rest", "not tested", sprintf("it was not at rest, the cores were %d %% busy; %s", b[r] / n[r] / 20, d))
              else if (r == "idle") ck("Graphics chip slows down at rest", "not tested", "the two minutes of rest were left out; " d)
              else ck("Graphics chip slows down at rest", "FAILS", d) }
        }' "$TMP/samples.txt" >> "$TMP/checks"
fi
if [ -s "$TMP/checks" ]; then
    line; say "WHAT WORKS (each check read back or measured; nothing here is a guess from a name)"
    for k in "FAILS:FAILS" "not supported:NOT SUPPORTED by this chip, its driver or this OS X" "not tested:NOT TESTED" "works:WORKS"; do
        LC_ALL=C awk -F'\t' -v k="${k%%:*}" -v t="${k#*:}" '$1 == "CHECK" && $3 == k { if (!n++) print t; printf "  %s: %s\n", $2, $4 } END { if (n) print "  (" n ")" }' "$TMP/checks"
    done >> "$OUT"
    LC_ALL=C awk -F'\t' '$1 == "CHECK" { n[$3]++ } END { printf "Checks: %d work, %d fail, %d not supported, %d not tested.\n", n["works"], n["FAILS"], n["not supported"], n["not tested"] }' "$TMP/checks"
fi
if cat "$TMP/gl-load" "$TMP/speeds" 2>/dev/null | grep -q '^BENCH'; then
    line; say "SPEEDS"
    cat "$TMP/gl-load" "$TMP/speeds" 2>/dev/null | LC_ALL=C awk -F'\t' '$1 == "BENCH" { printf "  %-28s %8s %s\n", $2, $3, $4 }' >> "$OUT"
fi
[ -s "$TMP/gl-info" ] && { line; say "OpenGL:"; cut -c1-6000 "$TMP/gl-info" >> "$OUT"; }
line
say "CPU test score (perl integer loop, chunks of 200k iterations per second; higher is better):"
s2a=$(cat "$TMP/w2a" 2>/dev/null); s2b=$(cat "$TMP/w2b" 2>/dev/null); s1=$(cat "$TMP/w1" 2>/dev/null)
say "  two cores: worker A $s2a, worker B $s2b in 30 s -> $(awk -v a="${s2a:-0}" -v b="${s2b:-0}" 'BEGIN {printf "%.1f", (a + b) / 30}') per s"
say "  one core:  $s1 in 20 s -> $(awk -v a="${s1:-0}" 'BEGIN {printf "%.1f", a / 20}') per s"
if [ -s "$TMP/batt.txt" ]; then
    line
    say "Battery gauge at the end of each phase (W = whole-machine draw, meaningful only on battery; unplug for a battery-life reading):"
    while IFS= read -r l; do say "$l"; done < "$TMP/batt.txt"
fi
if [ -z "$NOSMC" ] && [ -s "$TMP/samples.txt" ]; then
    line
    say "Per phase (busy = % of the second in C0; MHz = average clock while running; ratio = bus ratio at the sample):"
    awk '
        { p = $1; n[p]++; if (!(p in first)) { first[p] = NR; order[++np] = p }
          b0[p] += $3; b1[p] += $6
          if ($4 > 0) { m0[p] += $4; c0[p]++ } if ($7 > 0) { m1[p] += $7; c1[p]++ }
          if ($4 > mx[p]) mx[p] = $4; if ($7 > mx[p]) mx[p] = $7
          if ($5 > rmax[p]) rmax[p] = $5; if ($8 > rmax[p]) rmax[p] = $8
          if (!(p in rmin) || $5 < rmin[p]) rmin[p] = $5; if ($8 < rmin[p]) rmin[p] = $8
          t = ($9 > $10) ? $9 : $10; if (t > tmax[p]) tmax[p] = t
          if (!(p in tcc0)) { tcc0[p] = $11; hot0[p] = $12 } tcc1[p] = $11; hot1[p] = $12
          if ($13 > 0) { g[p] = g[p] (index(g[p], " " $13 "/" $14 "/" $15 " ") ? "" : " " $13 "/" $14 "/" $15 " ") }
          # 1529l: a sample that reads 0 RPM while the EC holds a fan level is a tach read that failed (28 Nov 01:55:
          # 22 of them at level 4 with steady temperatures made "fan RPM 353"); such samples are counted, not averaged
          if (NF >= 20 && $16 == 0 && $18 > 0) fz[p]++
          else if (NF >= 20 && $16 >= 0) { fs[p] += $16; fc[p]++; if ($16 > fm[p]) fm[p] = $16; lv[p] = $17 "/" $18 }
          if (NF >= 20 && $19 >= 0) { if (!(p in ida0)) ida0[p] = $19 + $20; ida1[p] = $19 + $20 } }
        END {
          printf "  %-6s %4s %12s %16s %10s %6s %8s %14s %5s %s\n", "phase", "s", "busy c0/c1 %", "MHz c0/c1 (max)", "ratio", "maxC", "TCC/HOT", "fan RPM (max)", "IDA s", "GPU core/shader/mem MHz"
          for (i = 1; i <= np; i++) { p = order[i]
            printf "  %-6s %4d %5.0f / %4.0f %6.0f/%5.0f (%4d) %4.1f-%4.1f %6d %4d/%3d %6s (%5s) %5s %s\n", p, n[p], b0[p] / n[p] / 10, b1[p] / n[p] / 10,
                   c0[p] ? m0[p] / c0[p] : 0, c1[p] ? m1[p] / c1[p] : 0, mx[p], rmin[p] / 10, rmax[p] / 10, tmax[p],
                   tcc1[p] - tcc0[p], hot1[p] - hot0[p], fc[p] ? sprintf("%d", fs[p] / fc[p]) : "-", fc[p] ? sprintf("%d", fm[p]) : "-",
                   (p in ida0) ? sprintf("%d", ida1[p] - ida0[p]) : "-", g[p] (fz[p] ? sprintf(" [fan tach read 0 in %d samples: left out]", fz[p]) : "") } }' "$TMP/samples.txt" | tee -a "$OUT"
    line
    say "Reading it:"
    say "  CPU test with busy ~100 % and MHz ~2500 (2700 on one core with IDA): the CPU delivers its full speed."
    say "  IDA s = seconds a core ran above 12.5x (Intel Dynamic Acceleration); expected > 0 in the one-core phase."
    say "  fan RPM: from the EC tach; the EC picks the level from the CPU / GPU temperature (0 = fan off)."
    say "  MHz well below 2500 while busy, or TCC/HOT seconds > 0: the CPU is held back (P-state limit or heat)."
    say "  High busy in 'idle' or a large kernel_task share below: something in the system uses the CPU."
    say "  gpu: the graphics chip drawing alone; all: with both processor cores; cool: at rest again after it; saver: the screen saver (when the tests can't run)."
    say "  gpu: GPU core/shader/mem MHz above 168/337/100 (the lowest state on 10.9) = the GeForce left its lowest clocks."
    say "       Still at 168/337/100 under 'gpu' or 'all': the power control does not raise the clocks (under 'saver' the load is too light)."
    say "  Battery lines: W = the whole laptop's draw on battery; 'left' = the charge now divided by that draw."
fi
line
say "Top processes (second sample of each snapshot):"
cat "$TMP/top.txt" >> "$OUT" 2>/dev/null
line
say "Memory, swap, network and disk:"
cat "$TMP/state.txt" >> "$OUT" 2>/dev/null
if [ -s "$TMP/samples.txt" ]; then
    line
    say "Raw samples: phase sec busy0 mhz0 ratio0 busy1 mhz1 ratio1 temp0 temp1 tcc-sec prochot-sec gpu-core gpu-shader gpu-mem fan-rpm fan-auto fan-held ida0 ida1 gpu-temp gpu-throttle-worst gpu-throttle-worst-mhz"
    cat "$TMP/samples.txt" >> "$OUT"
fi
echo
# cp2: the shared privacy pass (serials, MACs, Wi-Fi / device / host / user names, IPs); no file when it fails
if ! cc_onedone; then echo "A private detail could not be removed, so the result was not kept."; [ -n "$GUI" ] && echo "@@FAIL a private detail could not be removed, so the result was not kept"; exit 1; fi
OUT=$CC_ONEF
echo "Saved the performance report to $OUT. Put it in the NEW LOGS folder."
# 1529v3b: run as root (the Collect Logs app with the admin password): the result belongs to the user, not root
if [ "$(id -u)" = 0 ]; then
    if [ -n "${SUDO_UID:-}" ]; then OWN="$SUDO_UID:${SUDO_GID:-20}"; else OWN="$(stat -f %u /dev/console 2>/dev/null):$(stat -f %g /dev/console 2>/dev/null)"; fi
    case "$OWN" in [1-9]*:[0-9]*) chown -R "$OWN" "$OUT" 2>/dev/null ;; esac
fi
[ -n "$GUI" ] && echo "@@DONE $OUT"
exit 0
