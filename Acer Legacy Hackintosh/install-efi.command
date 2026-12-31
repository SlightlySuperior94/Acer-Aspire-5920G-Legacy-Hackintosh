#!/bin/bash
# EFI5920G_BUILD=20261231140740
# install-efi.command - Acer Aspire 5920G OpenCore EFI installer.
# One script for both ends: the Terminal of Mac OS X 10.6.8 on the laptop (bash 3.2, BSD tools only; 10.5-10.7),
# and a current Mac (OS X 10.11 up to macOS 27) for preparing the installer USB sticks.
# Keep it next to EFI/, alt-configs/, LEGACY-BOOT/ and RELEASE/ (the unzipped EFI-5920G-READY.zip) and double-click it,
# or run:  bash install-efi.command
#
# On a current Mac only EXTERNAL disks are offered, so the Mac's own disk cannot be picked by mistake
# (override for a built-in card reader: EFI5920G_ALLOW_INTERNAL=1 bash install-efi.command).
#
# 14 Nov 20:20: a start menu - Quick install (where, which Mac OS X, logging: four short questions, recommended
# settings for the rest), Custom install (every option), Back up an EFI partition, Help. Each menu line is a short
# name; the line under the list explains the highlighted one. Targets are grouped: this Mac's disk (internal) or a USB
# stick / external disk, or any partition.
# Custom install: WHERE (any EFI or FAT32 partition, internal or USB), HOW (replace / update / config only, backup),
# WHAT (which Mac OS X: every release 10.5.5 - 10.11.6 or one of them, or a separate tree - LEOPARD 10.5,
# MOUNTAINLION-ELCAPITAN 10.8 - 10.11, SIERRA-TAHOE 10.12 - 26 with OCLP's kexts; installed system or installer;
# MacBookPro4,1 or 5,1; special configs; OpenDuet boot file and boot sectors).
# Menus are full-screen-style lists in Terminal: Up/Down (or j/k) move, Enter selects, Esc / Left / q goes back,
# a number jumps to that line, PgUp/PgDn/Home/End scroll long lists. Yes/No: Left/Right or y/n, then Enter.
# Installed by install-all-extras.command to /Library/Application Support/Acer5920G/EFI-Installer (the Acer 5920G
# pane's "Install EFI..." button starts that copy).
# Plain numbered menus instead (no cursor keys, e.g. over a serial console): EFI5920G_PLAIN=1 bash install-efi.command
# Preset run (make-installer-usb.command uses it after writing the installers): EFI5920G_PRESET_PART=diskNs1
# [EFI5920G_PRESET_REL=any|10.4|12-15|10.12-26|11-26|10.5|10.8-10.11|10.6...] [EFI5920G_PRESET_KIND=installer|installed|installed-mkext]
# [EFI5920G_SMBIOS_MODE=generate|retain] new serial numbers / the ones of the config on the target (smbios_apply);
# [EFI5920G_PRESET_MODEL=mbp41|mbp51|mb41|mbp31] [EFI5920G_PRESET_VARIANT=<suffix>] [EFI5920G_PRESET_GPU=<card>] [EFI5920G_BIOS=mod|stock] [EFI5920G_PRESET_BUILD=debug|release] [EFI5920G_PRESET_BOOT=full|file]:
# no menus except the build question when not preset; the summary and its confirmation are shown as always.
# 1529q 10.5 test configs (5920G, main config or installed-mkext): EFI5920G_PRESET_VARIANT=leo-bare | leo-plimit-on |
#   leo-off-fakesmc | leo-off-battery | leo-off-voodoohda | leo-off-bcm5787 | leo-off-sdhc | leo-off-ps2 | leo-sensors | leo-sensors-gpu
# 21 Nov: the window installer (Install Acer EFI.app) drives the same preset run: EFI5920G_GUI=1 (no question waits for
# the keyboard), EFI5920G_PLAN_ONLY=1 (summary and checks, nothing written), EFI5920G_PRESET_YES=<whole disk> (confirmed
# in the window), EFI5920G_PROGRESS=<file> ("P <percent> <step>" lines), EFI5920G_PRESET_BACKUP=1 (back up only) and
# EFI5920G_LIST=targets|releases|laptops|info (tab-separated lists, nothing mounted).
# 1530f: EFI5920G_LIST=variants [EFI5920G_PRESET_LAPTOP=<id>] [EFI5920G_PRESET_BUILD=release] = V<TAB>laptop<TAB>release<TAB>
# kind<TAB>hardware variants that install there (see the list modes at the end); variantfile = one lookup (or a batch on stdin).
# 1530e: EFI5920G_LIST=configs (EFI5920G_PRESET_BUILD=debug|release) = one line per row of alt-configs/CATALOG.tsv whose
# file is in that build: C<tab>path<tab>kind<tab>model<tab>group<tab>name<tab>purpose<tab>darwin_min<tab>darwin_max.
# EFI5920G_PRESET_CONFIG=<path> (a catalog path, e.g. alt-configs/config-cool.plist) installs that config as it is: it
# replaces REL / KIND / MODEL / VARIANT; PART, BUILD, BOOT, LAPTOP, GPU, BIOS and SMBIOS_MODE still apply. A path that
# is not a catalog row of that build, or whose file is missing, prints "@@FAIL <reason>" and nothing is copied.
# 14 Nov 22:45: Mac OS X 10.4 Tiger (experimental): the TIGER tree, 32-bit OpenCore with its own 32-bit OpenDuet
# (TIGER/LEGACY-BOOT/boot: 10.4's boot.efi is i386 only); MacBookPro3,1; Mkext for installer and installed system.
# 15 Nov: other laptops - Aspire 5920 (X3100) / 5920G (Radeon) / 5930(G) / 6930(G), Inspiron 1520 / 1525: "Which laptop is
# this EFI for?" (detected from the PCI ids when run on the laptop; EFI5920G_PRESET_LAPTOP=<id> presets it). A profile
# is applied to the copy of the config that is installed (see LAPTOPS below); untested on those models.
# 15 Nov 02:30: boot sectors - every volume of the disk is unmounted before the raw writes on every OS X version
# (forced when Spotlight or Finder hold the installer volume), diskutil's and dd's own reasons are shown and logged, 4K
# sector disks and the disk this Mac started from are named as such. Debug / Release: the target shows which build its
# OpenCore.efi and 'boot' are, a 'boot' of the other build defaults to "Update the boot file", Config only swaps the
# OpenCore binaries when the other build is chosen, and the end of every install says which build is on the target.
# 15 Nov 02:45: a backup folder left root-owned by a run with sudo (sudo keeps HOME) made the boot step fail with
# "Permission denied": it is given back to the user (and a run with sudo hands it back on exit). Laptop detection reads
# the IOService plane like collect-boot-logs (checked on the laptop's 10.6.8 / 10.7.5 dumps) and says what it found.
# 15 Nov 03:30: every similar Acer / Dell laptop (LAPTOPS/models.txt, written by build-unified.py: 41 models and GPU
# variants, Santa Rosa and Montevina): each has its own ready configs per tree in LAPTOPS/<id>/<tree>/ (graphics, LAN,
# chipset, audio; Dell: the TV / DVI outputs that keep the panel dark at boot hidden). The installer picks the laptop's
# config for the chosen release / installer / Mac model and installs it with its tree (Release: made quiet like the
# RELEASE configs); a config with no laptop twin still gets the profile applied on the fly. Detection: host bridge
# id and subsystem id, GPU vendor.
# 26 Nov (on request): MORE-LAPTOPS/ - 114 more laptops (Acer, ASUS, Dell, HP, Lenovo, MSI ...;
# Ivy Bridge 2012 up to Ice Lake 2020), each a complete pre-built OpenCore 1.0.8 Release EFI, every file kept once in
# MORE-LAPTOPS/pool. "Which laptop?" is now Maker > era > model over both lists. A MORE-LAPTOPS model is put together in
# /tmp by MORE-LAPTOPS/assemble-efi.sh (each file checked against its SHA-1) and installed as it is: no tree, no
# profile, no OpenDuet (UEFI laptops); new or kept serial numbers still apply. The model is detected from NVRAM
# acer5920g-model when this Mac started from one of these EFIs (every one of them sets it), and such a machine, being
# no real Mac, is offered its own internal disk on a current macOS too (EFI5920G_PRESET_LAPTOP=<id> for any model).
# Nothing is written before the summary is confirmed. Boot sectors are only touched if you pick that option;
# the old MBR and partition boot sector are saved first, with the commands to put them back.

SRC=$(cd "$(dirname "$0")" && pwd)
DEVDIR=${EFI5920G_DEVDIR:-/dev}          # test hook; always /dev on a real machine
DARWIN=${EFI5920G_DARWIN:-$(uname -r | cut -d. -f1)}
MODERN=""
[ "$DARWIN" -ge 15 ] 2>/dev/null && MODERN=1     # OS X 10.11+: sudo for EFI mounts, external disks only
BK="$HOME/5920G-EFI-backups"
PB=/usr/libexec/PlistBuddy
NVGUID=7C436110-AB2A-4BBB-A880-FE41995C9F82
TREES="TIGER LEOPARD MOUNTAINLION-ELCAPITAN SIERRA-TAHOE"
HW5920G="native-applehda voodoohda-108"   # 1530f: the 5920G's hardware variants (R / L lines, EFI5920G_LIST=variants)     # separate EFI trees next to EFI/ (each only its releases' kexts)
WE_MOUNTED=""
SUDO_OK=""
SUDON="sudo -n"     # never asks; 10.4 / 10.5 sudo has no -n: need_sudo makes it plain sudo there once the password is given
CPX=""
# instmp1: this run's private folder: root must not write to names in /tmp that another user could make first.
RUNTMP=$(umask 077; mktemp -d /tmp/5920g-run.XXXXXX 2>/dev/null) || RUNTMP=""
if [ -z "$RUNTMP" ] || [ ! -d "$RUNTMP" ]; then
    # the window app's lists write no files: they go on, and any write below /dev/null fails
    [ -n "$EFI5920G_LIST" ] || { echo "ERROR: no temporary folder could be made in /tmp: the startup disk may be full. Free some space, then try again."; exit 1; }
    RUNTMP=/dev/null
fi
trap '[ "$RUNTMP" = /dev/null ] || rm -rf "$RUNTMP"' EXIT        # on_exit takes over below
cp -X /dev/null "$RUNTMP/cpx" 2>/dev/null && CPX="-X"      # -X: no xattrs / resource forks (no ._ files on FAT)
rm -f "$RUNTMP/cpx" 2>/dev/null
export COPYFILE_DISABLE=1

# 23 Dec: Mac OS X 10.4 has no PlistBuddy: the same commands, as far as this script uses them, in the system's perl.
# Written to this run's private folder; XML plists only, in the one-tab-per-level layout the awk readers here expect.
if [ ! -x "$PB" ] && [ -x /usr/bin/perl ] && [ "$RUNTMP" != /dev/null ]; then
    cat > "$RUNTMP/plistbuddy" <<'EOF'
#!/usr/bin/perl
# a node is [type, value]: dict = list of [key, node], array = list of nodes, everything else = its text in the file
use MIME::Base64;
sub bad { print STDERR "$_[0]\n"; exit 1 }
sub dec { my $v = shift; $v =~ s/&lt;/</g; $v =~ s/&gt;/>/g; $v =~ s/&quot;/"/g; $v =~ s/&apos;/'/g;
    $v =~ s/&#(\d+);/chr $1/ge; $v =~ s/&amp;/&/g; $v }
sub enc { my $v = shift; $v =~ s/&/&amp;/g; $v =~ s/</&lt;/g; $v =~ s/>/&gt;/g; $v }
sub node {
    $s =~ /\G\s*<([a-z]+)\s*(\/?)>/gc or bad("not an XML plist");
    my ($t, $e, @v) = ($1, $2);
    if ($t eq 'dict') {
        until ($e || $s =~ /\G\s*<\/dict>/gc) {
            $s =~ /\G\s*<key>([^<]*)<\/key>/gc or bad("not an XML plist");
            my $k = $1; push @v, [$k, node()];
        }
        return [$t, \@v];
    }
    if ($t eq 'array') { until ($e || $s =~ /\G\s*<\/array>/gc) { push @v, node() } return [$t, \@v] }
    return ['bool', $t] if $t eq 'true' || $t eq 'false';
    return [$t, ''] if $e;
    $s =~ /\G([^<]*)<\/$t>/gc or bad("not an XML plist");
    [$t, $1];
}
sub load {
    open(F, '<', $_[0]) && binmode(F) or bad("cannot read $_[0]");
    local $/; $s = <F>; close F; $s =~ s/<!--.*?-->//gs;
    $s =~ /^.*?<plist[^>]*>/gcs or bad("not an XML plist");
    node();
}
sub xml {
    my ($n, $i) = @_; my ($t, $v) = @$n;
    return "$i<$v/>\n" if $t eq 'bool';
    if ($t eq 'dict' || $t eq 'array') {
        return "$i<$t/>\n" unless @$v;
        return "$i<$t>\n" . join('', map { $t eq 'array' ? xml($_, "$i\t") : "$i\t<key>$$_[0]</key>\n" . xml($$_[1], "$i\t") } @$v) . "$i</$t>\n";
    }
    if ($t eq 'data') { $v =~ s/\s+//g; $v =~ s/(.{1,68})/$i$1\n/g; return "$i<data>\n$v$i</data>\n" }
    "$i<$t>$v</$t>\n";
}
sub doc { qq{<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0">\n} . xml($_[0], '') . "</plist>\n" }
sub show {
    my ($n, $i) = @_; my ($t, $v) = @$n;
    return "Dict {\n" . join('', map { "$i    " . dec($$_[0]) . " = " . show($$_[1], "$i    ") } @$v) . "$i}\n" if $t eq 'dict';
    return "Array {\n" . join('', map { "$i    " . show($_, "$i    ") } @$v) . "$i}\n" if $t eq 'array';
    ($t eq 'data' ? decode_base64($v) : dec($v)) . "\n";
}
sub find {      # find container, key: its place in the container, undef when it is not there
    my ($n, $k) = @_; my $v = $$n[1];
    if ($$n[0] eq 'array') { return $k =~ /^\d+$/ && $k < @$v ? $k : undef }
    return undef unless $$n[0] eq 'dict';
    for (my $i = 0; $i < @$v; $i++) { return $i if dec($$v[$i][0]) eq $k }
    undef;
}
sub at { my ($n, $i) = @_; $$n[0] eq 'dict' ? $$n[1][$i][1] : $$n[1][$i] }
sub walk {      # walk path, make: the container, the last key and its place
    my ($p, $make) = @_; $p =~ s/^://; my @k = split /:/, $p, -1; my $l = pop @k; my $n = $root;
    foreach my $k (@k) {
        my $i = find($n, $k);
        if (!defined $i) { $make && $$n[0] eq 'dict' or bad("Entry, \"$_[0]\", Does Not Exist"); put($n, $k, ['dict', []]); $i = find($n, $k) }
        $n = at($n, $i);
    }
    ($n, $l, find($n, $l));
}
sub get { return $root if $_[0] eq '' || $_[0] eq ':'; my ($n, $l, $i) = walk($_[0]); defined $i or bad("Entry, \"$_[0]\", Does Not Exist"); at($n, $i) }
sub put {       # put container, key, node: a new entry
    my ($n, $k, $new) = @_; my $v = $$n[1];
    if ($$n[0] eq 'dict') { defined find($n, $k) and bad("Entry Already Exists"); push @$v, [enc($k), $new] }
    elsif ($$n[0] eq 'array' && $k =~ /^\d*$/) { $k = @$v if $k eq '' || $k > @$v; splice @$v, $k, 0, $new }
    else { bad("the parent holds no entries") }
}
sub make {
    my ($t, $v) = @_; $v =~ s/^(['"])(.*)\1$/$2/s;
    return [$t, []] if $t eq 'dict' || $t eq 'array';
    return [$t, $v =~ /^(true|yes|1)$/i ? 'true' : 'false'] if $t eq 'bool';
    if ($t eq 'integer' || $t eq 'real') { $v = 0 if $v eq ''; $v =~ /^[-+]?[\d.]+$/ or bad("Unrecognized Integer Format"); return [$t, $v] }
    return [$t, encode_base64($v, '')] if $t eq 'data';
    $t eq 'string' or $t eq 'date' or bad("Unrecognized Type: $t");
    [$t, enc($v)];
}
while (@ARGV > 1) { my $o = shift; if ($o eq '-x') { $x = 1 } elsif ($o eq '-c') { $c = shift } else { bad("unknown option $o") } }
binmode STDOUT; $root = load($f = $ARGV[0]);
($op, $a, $b) = split / +/, $c, 3; $a = '' unless defined $a; $b = '' unless defined $b;
if ($op eq 'Print') { my $n = get($a); print $x ? doc($n) : show($n, ''); exit 0 }
if ($op eq 'Set') { my $n = get($a); ref $$n[1] and bad("Cannot Perform Set On Containers"); @$n = @{make($$n[0], $b)} }
elsif ($op eq 'Add') { my ($t, $v) = split / /, $b, 2; my ($n, $k) = walk($a, 1); put($n, $k, make($t, defined $v ? $v : '')) }
elsif ($op eq 'Copy') { my $o = get($a); my ($n, $k) = walk($b, 1); put($n, $k, $o) }
elsif ($op eq 'Delete') { my ($n, $k, $i) = walk($a); defined $i or bad("Entry, \"$a\", Does Not Exist"); splice @{$$n[1]}, $i, 1 }
elsif ($op eq 'Import') {
    open(F, '<', $b) && binmode(F) or bad("cannot read $b"); { local $/; $b = <F>; } close F;
    my ($n, $k, $i) = walk($a, 1); my $new = ['data', encode_base64(defined $b ? $b : '', '')];
    if (defined $i) { @{at($n, $i)} = @$new } else { put($n, $k, $new) }
} elsif ($op eq 'Merge') {
    my $n = get($b); my $m = load($a); $$m[0] eq $$n[0] && ref $$m[1] or bad("the two are not of one kind");
    foreach (@{$$m[1]}) { $$n[0] eq 'dict' && defined find($n, dec($$_[0])) or push @{$$n[1]}, $_ }
} else { bad("Unrecognized Command") }
# a full disk never leaves half a config: the new file takes the old one's place only when all of it is written
open(F, '>', "$f.new") && binmode(F) && print(F doc($root)) && close(F) && rename("$f.new", $f) or do { unlink "$f.new"; bad("cannot write $f") };
EOF
    chmod 700 "$RUNTMP/plistbuddy" && "$RUNTMP/plistbuddy" -h /dev/null 2>&1 | grep 'unknown option' > /dev/null && PB="$RUNTMP/plistbuddy"
fi

osname() {         # s9: Apple's name for a release: Mac OS X to 10.7, OS X 10.8 - 10.11, macOS 10.12 and later
	case "$1" in 10.[0-7]|10.[0-7].*) echo "Mac OS X $1" ;; 10.[89]|10.[89].*|10.1[01]|10.1[01].*) echo "OS X $1" ;;
	''|Darwin*) echo "Mac OS X${1:+ }$1" ;; *) echo "macOS $1" ;; esac; }
line() { echo; }     # 1530: a blank line between blocks (no ---- banners)
die()  { echo; echo "ERROR: $*"; echo; exit 1; }
log()  { { mkdir -p "$BK" && echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$BK/install-log.txt"; } 2>/dev/null; }

# 1530 (owner: never "this Mac" for a hackintosh; as menubar/mon_names.h): what this machine is called in user text
# >>> tiger-ioreg 1 (tigertools-1): the same block in every script that runs on 10.4; edit only tools/tiger-ioreg.sh
# 10.4's ioreg has no -r, -d, -k and its nvram takes bare names only. There these two answer the newer way; elsewhere nothing changes.
if [ "`uname -r | cut -d. -f1`" = 8 ]; then
ioreg() {
	local o r= l= d= k= p=IOService c= n= OPTIND=1 OPTARG=
	while getopts abc:d:fik:ln:p:rStw:x o 2>/dev/null; do case $o in
		r) r=1 ;; l) l=-l ;; d) d=$OPTARG ;; k) k=$OPTARG ;; p) p=$OPTARG ;; c) c=$OPTARG ;; n) n=$OPTARG ;; a) return 1 ;; esac; done
	[ -n "$r$d$k" ] || { command ioreg -w 0 -p "$p" $l ${c:+-c "$c"} ${n:+-n "$n"}; return; }
	{	# first which objects match (10.4 shows the properties of those only), then the tree itself
		if [ -n "$k" ]; then command ioreg -w 0 -p "$p" -l
		elif [ -n "$c" ]; then command ioreg -w 0 -p "$p" -c "$c"
		elif [ -n "$n" ]; then command ioreg -w 0 -p "$p" -n "$n"; fi
		echo '@@'
		if [ -n "$l" ]; then command ioreg -w 0 -p "$p" -l
		elif [ -n "$c" ]; then command ioreg -w 0 -p "$p" -c "$c"
		elif [ -n "$n" ]; then command ioreg -w 0 -p "$p" -n "$n"
		else command ioreg -w 0 -p "$p"; fi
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
	command nvram "$@"
}
head() { # head -c N [file]: 10.4's own knows only lines
	[ "$1" = -c ] || { command head "$@"; return; }
	perl -e 'my ($n, $f) = @ARGV; if (defined $f) { open(STDIN, "<", $f) or exit 1; } binmode STDIN; binmode STDOUT;
		while ($n > 0) { my $r = sysread(STDIN, my $b, $n > 65536 ? 65536 : $n); last unless $r; print $b; $n -= $r; }' "$2" ${3:+"$3"}
}
fi
# <<< tiger-ioreg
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
THIS="This Laptop"; this="this laptop"     # set from this_name once the script runs for real (not for EFI5920G_LIST)

bk_ok() {   # $BK must be writable: a run with sudo (sudo keeps HOME) leaves it, and what is in it, owned by root
    local u
    if mkdir -p "$BK" 2>/dev/null && touch "$BK/.w$$" 2>/dev/null && rm -f "$BK/.w$$" && { [ ! -e "$BK/install-log.txt" ] || [ -w "$BK/install-log.txt" ]; }; then
        return 0
    fi
    u=$(id -un)
    echo "The backup folder $BK belongs to the administrator after an earlier run: giving it back to ${u}…"
    need_sudo || return 1
    sudo mkdir -p "$BK" && sudo chown -R "$(id -u):$(id -g)" "$BK" && touch "$BK/.w$$" 2>/dev/null && rm -f "$BK/.w$$" \
        || { echo "Could not write to $BK, even with administrator rights. Check its permissions (Finder > Get Info), then try again."; return 1; }
    return 0
}

# pick "Title" default "option 1" "option 2" ...   -> PICK = 1..n, or 0 for back
# An option may be "Name|explanation": the list shows the name, the explanation is shown for the highlighted line
# (cursor menus) or under the name (numbered menus).
pick_plain() {
    local title=$1 def=$2 i=1 a n
    shift 2
    n=$#
    echo
    echo "$title"
    for a in "$@"; do
        printf '  %2d) %s\n' "$i" "${a%%|*}"
        case $a in *'|'*) printf '        %s\n' "${a#*|}" ;; esac
        i=$((i + 1))
    done
    printf '   0) %s\n' "${BACKLBL:-Back}"
    while :; do
        if [ -n "$def" ]; then printf 'Choice [Enter = %s]: ' "$def"; else printf 'Choice: '; fi
        read -r a || exit 1
        [ -z "$a" ] && a=$def
        case $a in
            ''|*[!0-9]*) continue ;;
        esac
        if [ "$a" -ge 0 ] && [ "$a" -le "$n" ]; then
            PICK=$a
            return 0
        fi
    done
}

yesno_plain() {      # yesno "Question" -> 0 for yes
    local a
    printf '%s Type y for yes, or press Return for no: ' "$1"
    read -r a || exit 1
    case $a in y|Y|yes|YES|Yes) return 0 ;; esac
    return 1
}

# ---------------------------------------------------------------- menus
# Cursor-key menus when stdin and stdout are a terminal that tput knows; numbered menus otherwise.
# bash 3.2 (Mac OS X 10.5 - macOS 27): read -s -n 1 and integer -t only, no associative arrays.
TUI=""
if [ -t 0 ] && [ -t 1 ] && [ -z "$EFI5920G_PLAIN" ] && [ "${TERM:-dumb}" != dumb ] && tput cols >/dev/null 2>&1; then
    TUI=1
    ESC=$(printf '\033')
    T_REV=$(tput rev 2>/dev/null);  [ -n "$T_REV" ] || T_REV="${ESC}[7m"
    T_BOLD=$(tput bold 2>/dev/null); [ -n "$T_BOLD" ] || T_BOLD="${ESC}[1m"
    T_OFF=$(tput sgr0 2>/dev/null);  [ -n "$T_OFF" ] || T_OFF="${ESC}[0m"
    T_HIDE=$(tput civis 2>/dev/null)
    T_SHOW=$(tput cnorm 2>/dev/null)
fi

trunc() {       # trunc "text" width: one screen line, never wraps (the menus redraw by moving the cursor up)
    local s=$1 m=$2
    [ "$m" -lt 4 ] && m=4
    if [ ${#s} -gt "$m" ]; then printf '%s…' "${s:0:$((m - 1))}"; else printf '%s' "$s"; fi
}

wrap2() {       # wrap2 "text" width -> W1, W2: two screen lines, broken at a space where there is one
    local t=$1 m=$2 c
    if [ ${#t} -le "$m" ]; then W1=$t; W2=""; return 0; fi
    c=$m
    while [ $c -gt $((m / 2)) ] && [ "${t:$c:1}" != " " ]; do c=$((c - 1)); done
    [ "${t:$c:1}" = " " ] || c=$m
    W1=${t:0:$c}
    W2=${t:$c}
    W2=${W2# }
}

readkey() {     # KEY = up down left right pgup pgdn home end enter space esc back digit char other; KEYCH = the character
    local k="" k2="" k3="" k4=""
    KEYCH=""
    IFS= read -rsn1 k || exit 1
    case "$k" in
        "$ESC")
            IFS= read -rsn1 -t 1 k2
            case "$k2" in
                "["|O)
                    IFS= read -rsn1 -t 1 k3
                    case "$k3" in
                        A) KEY=up ;; B) KEY=down ;; C) KEY=right ;; D) KEY=left ;; H) KEY=home ;; F) KEY=end ;;
                        1|4|5|6)
                            IFS= read -rsn1 -t 1 k4
                            case "$k3" in 1) KEY=home ;; 4) KEY=end ;; 5) KEY=pgup ;; 6) KEY=pgdn ;; esac ;;
                        *) KEY=other ;;
                    esac ;;
                *) KEY=esc ;;
            esac ;;
        "") KEY=enter ;;
        " ") KEY=space ;;
        $(printf '\177')|$(printf '\010')) KEY=back ;;
        [0-9]) KEY=digit; KEYCH=$k ;;
        *) KEY=char; KEYCH=$k ;;
    esac
}

# pick_tui "Title" default "option 1" ... -> PICK = 1..n, or 0 for back (same contract as pick_plain)
pick_tui() {
    local title=$1 def=$2 n i sel top h w rows cols drawn=0 lbl num d2 v
    shift 2
    n=$#
    local -a it hn
    for v in "$@"; do
        it[${#it[@]}]=${v%%|*}
        case $v in *'|'*) hn[${#hn[@]}]=${v#*|} ;; *) hn[${#hn[@]}]="" ;; esac
    done
    local N=$((n + 1))                      # line N is "Back"
    sel=1
    case "$def" in ''|*[!0-9]*) ;; *) [ "$def" -ge 1 ] && [ "$def" -le "$n" ] && sel=$def ;; esac
    rows=$(tput lines 2>/dev/null); cols=$(tput cols 2>/dev/null)
    case "$rows" in ''|*[!0-9]*) rows=24 ;; esac
    case "$cols" in ''|*[!0-9]*) cols=80 ;; esac
    h=$((rows - 9)); [ $h -lt 4 ] && h=4; [ $h -gt $N ] && h=$N
    w=$((cols - 9)); [ $w -lt 20 ] && w=20
    top=1
    printf '%s' "$T_HIDE"
    echo
    while :; do
        [ $sel -lt $top ] && top=$sel
        [ $sel -ge $((top + h)) ] && top=$((sel - h + 1))
        [ $drawn -gt 0 ] && printf '\033[%dA' "$drawn"
        drawn=0
        printf '\r\033[K%s%s%s\n' "$T_BOLD" "$(trunc "$title" $((cols - 2)))" "$T_OFF"; drawn=$((drawn + 1))
        if [ $top -gt 1 ]; then printf '\r\033[K      ^ %d more\n' $((top - 1)); else printf '\r\033[K\n'; fi; drawn=$((drawn + 1))
        i=$top
        while [ $i -lt $((top + h)) ]; do
            if [ $i -eq $N ]; then num="  "; lbl="<- ${BACKLBL:-Back}"; else num=$(printf '%2d' $i); lbl=$(trunc "${it[$((i - 1))]}" $w); fi
            if [ $i -eq $sel ]; then
                printf '\r\033[K %s> %s  %s %s\n' "$T_REV" "$num" "$lbl" "$T_OFF"
            else
                printf '\r\033[K   %s  %s\n' "$num" "$lbl"
            fi
            drawn=$((drawn + 1)); i=$((i + 1))
        done
        if [ $((top + h - 1)) -lt $N ]; then printf '\r\033[K      v %d more\n' $((N - top - h + 1)); else printf '\r\033[K\n'; fi; drawn=$((drawn + 1))
        # the explanation of the highlighted line, or its full text if the list had to shorten it (two lines)
        if [ $sel -eq $N ]; then lbl=""; else lbl=${hn[$((sel - 1))]}; [ -n "$lbl" ] || lbl=${it[$((sel - 1))]}; fi
        if [ -n "${hn[$((sel - 1))]}" ] && [ $sel -ne $N ] || [ ${#lbl} -gt $w ]; then
            wrap2 "$lbl" $((cols - 4))
            printf '\r\033[K   %s\n' "$W1"
            printf '\r\033[K   %s\n' "$(trunc "$W2" $((cols - 4)))"
        else
            printf '\r\033[K\n\r\033[K\n'
        fi
        drawn=$((drawn + 2))
        printf '\r\033[K   %s%s%s\n' "$T_BOLD" "$(trunc "Up/Down move   Enter select   Esc/Left back   number = jump" $((cols - 4)))" "$T_OFF"; drawn=$((drawn + 1))
        readkey
        case $KEY in
            up)    if [ $sel -gt 1 ]; then sel=$((sel - 1)); else sel=$N; fi ;;
            down)  if [ $sel -lt $N ]; then sel=$((sel + 1)); else sel=1; fi ;;
            pgup)  sel=$((sel - h)); [ $sel -lt 1 ] && sel=1 ;;
            pgdn)  sel=$((sel + h)); [ $sel -gt $N ] && sel=$N ;;
            home)  sel=1 ;;
            end)   sel=$N ;;
            enter|right|space) break ;;
            left|esc|back) sel=$N; break ;;
            digit)
                v=$KEYCH; d2=""
                if [ $n -ge 10 ]; then IFS= read -rsn1 -t 1 d2; case "$d2" in [0-9]) v=$v$d2 ;; *) d2="" ;; esac; fi
                v=$((10#$v))
                if [ $v -eq 0 ]; then sel=$N; elif [ $v -le $n ]; then sel=$v; fi ;;
            char)
                case "$KEYCH" in
                    k|K) if [ $sel -gt 1 ]; then sel=$((sel - 1)); else sel=$N; fi ;;
                    j|J) if [ $sel -lt $N ]; then sel=$((sel + 1)); else sel=1; fi ;;
                    q|Q) sel=$N; break ;;
                esac ;;
        esac
    done
    printf '%s' "$T_SHOW"
    if [ $sel -eq $N ]; then PICK=0; echo "   ${BACKLBL:-Back}"; else PICK=$sel; echo "   Chosen: $(trunc "${it[$((sel - 1))]}" $w)"; fi
    return 0
}

yesno_tui() {   # yesno_tui "Question" -> 0 for yes; default No
    local q=$1 sel=0 cols
    cols=$(tput cols 2>/dev/null); case "$cols" in ''|*[!0-9]*) cols=80 ;; esac
    echo "$q"
    printf '%s' "$T_HIDE"
    while :; do
        if [ $sel -eq 1 ]; then
            printf '\r\033[K   [ No ]   %s[ Yes ]%s     Left/Right or y/n, Enter' "$T_REV" "$T_OFF"
        else
            printf '\r\033[K   %s[ No ]%s   [ Yes ]     Left/Right or y/n, Enter' "$T_REV" "$T_OFF"
        fi
        readkey
        case $KEY in
            left|right|up|down|space) sel=$((1 - sel)) ;;
            enter) break ;;
            esc|back) sel=0; break ;;
            char) case "$KEYCH" in y|Y) sel=1; break ;; n|N|q|Q) sel=0; break ;; esac ;;
        esac
    done
    printf '%s\r\033[K' "$T_SHOW"
    if [ $sel -eq 1 ]; then echo "   Yes"; return 0; fi
    echo "   No"
    return 1
}

pick()  { if [ -n "$TUI" ]; then pick_tui "$@"; else pick_plain "$@"; fi; }
ask_env() {        # ask_env KEY: 0 yes / 1 no from EFI5920G_ANSWER_<KEY>=yes|no, else 2 (EFI5920G_PRESET_ANYWAY=1 = ANSWER_ANYWAY)
	local k=$1 a=; case "$k" in ''|*[!A-Z_]*) return 2 ;; esac
	eval "a=\${EFI5920G_ANSWER_$k}"; [ "$k" = ANYWAY ] && [ -z "$a" ] && [ "$EFI5920G_PRESET_ANYWAY" = 1 ] && a=yes
	case "$a" in yes|YES|Yes|1) return 0 ;; no|NO|No|0) return 1 ;; esac; return 2; }
ask_preset() {     # ask_preset "Question" KEY: answers from the environment when set (said in the output), else 2
	ask_env "$2"; case $? in 0) echo "$1 Yes (EFI5920G_ANSWER_$2)."; return 0 ;; 1) echo "$1 No (EFI5920G_ANSWER_$2)."; return 1 ;; esac; return 2; }
yesno() { ask_preset "$@"; case $? in 0) return 0 ;; 1) return 1 ;; esac; if [ -n "$TUI" ]; then yesno_tui "$@"; else yesno_plain "$@"; fi; }   # yesno "Question" KEY
# 21 Nov: the window installer (Install Acer EFI.app) runs this script with every answer preset (EFI5920G_PRESET_*,
# see the header) and EFI5920G_GUI=1. Nothing may wait for the keyboard there: a question that is still asked is
# answered Back / No, and that is said in the output. EFI5920G_PROGRESS=file gets "P <percent> <step>" lines.
# 17 Dec (deep2 a): each @@ASK key's default, used when nobody answers (the window app, a stick made from USB Installer
# Maker). Yes: REPLACE_OC (the question itself says "recommended"). No: every other key - ANYWAY, DELETE_OLD_EFI,
# FORMAT_EFI, UNMOUNT_EFI, GO_AHEAD, BOOT_CODE, OLDER_EFI (keep the newer EFI that is on the target).
ask_default() { case $1 in REPLACE_OC) return 0 ;; esac; return 1; }
if [ -n "$EFI5920G_GUI" ]; then
    pick()  { echo "Skipped \"$1\": the installer window gave no answer for it, so it counts as Back."; PICK=0; return 0; }
    # 1530h M2 / 1530i: a question the window can answer: "@@ASK <KEY> <question>" (one line), then the run stops with No;
    # the window asks the owner and runs again with EFI5920G_ANSWER_<KEY>=yes (EFI5920G_PRESET_ANYWAY=1 still = ANYWAY).
    # 17 Dec (deep2 a): a key whose default is Yes goes on with Yes (said in the output, no @@ASK, nothing to re-ask).
    yesno() {
        ask_preset "$@"; case $? in 0) return 0 ;; 1) return 1 ;; esac
        if ask_default "$2"; then echo "$1 Yes: the installer window gave no answer for it, so its default (Yes) is used."; return 0; fi
        echo "@@ASK${2:+ $2} $1"; echo "$1 No: the installer window gave no answer for it, so its default (No) is used."; return 1
    }
fi
# 1530 (deep pass A6): a restart right after an install waited for kextd's own cache rebuild ("delaying reboot", 21 s
# on 10.9.5). Wait here for any kextcache that is running, so the restart is not held: at most 300 s (900 s on
# 10.10 / 10.11); after that carry on, the cache job retries at the next start.
kc_settle() {
    local t=300 w=0 mn
    mn=$(sw_vers -productVersion 2>/dev/null | cut -d. -f2); case "$mn" in 10|11) t=900 ;; esac
    sleep 3      # kextd starts its rebuild a moment after the last change
    while ps -axco command 2>/dev/null | grep -q -x kextcache; do
        [ $w -ge $t ] && { echo "  The kernel cache is still being rebuilt after $t s: carrying on (it is finished at the next start)."; return 0; }
        [ $((w % 30)) = 0 ] && echo "  Waiting for the kernel cache rebuild to finish ($w s)…"
        sleep 5; w=$((w + 5))
    done
    if [ $w -gt 0 ]; then echo "  The kernel cache is up to date (waited $w s): you can restart."; else echo "  The kernel cache is up to date: you can restart."; fi
    return 0
}
prog() { [ -n "$EFI5920G_PROGRESS" ] && echo "P $1 $2" >> "$EFI5920G_PROGRESS" 2>/dev/null; return 0; }

need_sudo() {
    [ -n "$SUDO_OK" ] && return 0
    [ "$(id -u)" = 0 ] && { SUDO_OK=1; return 0; }
    echo
    echo "The next step needs administrator rights: type your login password when asked (it is not shown)."
    sudo -v || return 1
    SUDO_OK=1
    [ "$DARWIN" -le 9 ] 2>/dev/null && SUDON=sudo
    return 0
}

dinfo() { diskutil info "$1" 2>/dev/null | sed -n "s|^ *$2: *||p" | head -1; }
# sd1 (10 Dec, SD-CARD-SPEC 2): a card in a built-in SDHCI / PCIe reader or an Apple SDXC slot. Those say Internal and
# Removable, so they count as external targets here. diskutil's protocol first, then the driver above the media in ioreg.
sd_disk() {
    case "$(dinfo "$1" 'Protocol')" in SD*|Secure\ Digital*) return 0 ;; esac
    ioreg -w0 -t -l -c IOMedia 2>/dev/null | awk -v b="\"BSD Name\" = \"$1\"" '/[+]-o /{o=$0} index($0, b){print o; exit}' \
    | grep -q -E 'IOSDHCIBlockDevice|VoodooSDHC|AppleSDXC|RealtekSDXC|RealtekCardReader|Sinetek_rtsx|SDDisk'
}
mount_point() { mount | sed -n "s|^/dev/$1 on \(.*\) (.*|\1|p" | head -1; }
fsize() { wc -c < "$1" | tr -d ' '; }
kb()    { if [ -e "$1" ]; then du -sk "$1" 2>/dev/null | awk '{print $1 + 0}'; else echo 0; fi; }
freekb(){ df -k "$1" 2>/dev/null | awk 'NR==2{print $4 + 0} END{if (NR < 2) print 0}'; }

cfginfo() {    # one-line description of a config.plist
    local f=$1 m a t k
    [ -f "$f" ] || { echo "(missing)"; return; }
    [ -x "$PB" ] || { echo "$(fsize "$f") bytes"; return; }
    m=$("$PB" -c "Print :PlatformInfo:Generic:SystemProductName" "$f" 2>/dev/null)
    a=$("$PB" -c "Print :NVRAM:Add:$NVGUID:boot-args" "$f" 2>/dev/null)
    t=$("$PB" -c "Print :Misc:Debug:Target" "$f" 2>/dev/null)
    k=$("$PB" -c "Print :Kernel:Scheme:KernelCache" "$f" 2>/dev/null)
    echo "${m:-?} | kernel cache: ${k:-?} | boot-args: ${a:-?} | log target: ${t:-?}"
}

check_source() {
    local f
    for f in EFI/BOOT/BOOTx64.efi EFI/OC/OpenCore.efi EFI/OC/config.plist; do
        [ -f "$SRC/$f" ] || die "$f is missing from $SRC: the EFI files are not next to the installer. Copy the whole package from its disk image or zip and start the installer from that folder."
    done
}

# ---------------------------------------------------------------- BUILD
# EFI/ is the DEBUG build of OpenCore (a log file on the EFI partition every boot, verbose boot). RELEASE/ holds only the
# files that differ in the RELEASE build: the OpenCore binaries, OpenDuet's boot file and the quiet configs. Choosing
# Release puts a complete tree together in a temporary folder (copy of EFI/ with RELEASE/ laid over it) and the rest of
# the script installs from there. set_build starts from the original folder every time (the start menu can run
# several installs in a row).
ORIGSRC=$SRC
BUILDNAME="Debug (log file every boot, verbose)"
BUILD=debug
RELTMP=""
have_release() { [ -f "$ORIGSRC/RELEASE/EFI/OC/OpenCore.efi" ] && [ -f "$ORIGSRC/RELEASE/EFI/OC/config.plist" ]; }

set_build() {   # set_build debug|release -> SRC, BUILDNAME
    [ -n "$RELTMP" ] && rm -rf "$RELTMP"
    RELTMP=""
    SRC=$ORIGSRC
    BUILDNAME="Debug (log file every boot, verbose)"
    BUILD=debug
    [ "$1" = release ] && have_release || return 0
    RELTMP=$(mktemp -d /tmp/5920g-release.XXXXXX) || die "Could not make a temporary folder in /tmp for the Release build: the startup disk may be full. Free some space, then try again."
    echo "Putting the Release build together…"
    cp -R $CPX "$ORIGSRC/EFI" "$RELTMP/" || die "Could not copy EFI to $RELTMP for the Release build: the startup disk may be full. Free some space, then try again."
    mkdir "$RELTMP/LEGACY-BOOT" "$RELTMP/alt-configs" || die "Could not write to $RELTMP for the Release build: the startup disk may be full. Free some space, then try again."
    (cd "$ORIGSRC/RELEASE" && tar cf - EFI LEGACY-BOOT alt-configs) | (cd "$RELTMP" && tar xf -) || die "Could not copy the RELEASE files to $RELTMP: the startup disk may be full, or the RELEASE folder is incomplete. Copy the whole package again from its disk image or zip, then try again."
    cmp -s "$ORIGSRC/RELEASE/EFI/OC/OpenCore.efi" "$RELTMP/EFI/OC/OpenCore.efi" && cmp -s "$ORIGSRC/RELEASE/EFI/OC/config.plist" "$RELTMP/EFI/OC/config.plist" \
        && cmp -s "$ORIGSRC/RELEASE/EFI/BOOT/BOOTx64.efi" "$RELTMP/EFI/BOOT/BOOTx64.efi" && cmp -s "$ORIGSRC/RELEASE/LEGACY-BOOT/boot" "$RELTMP/LEGACY-BOOT/boot" \
        || die "The Release build in $RELTMP is incomplete: some RELEASE files did not copy. Copy the whole package again from its disk image or zip, then try again."
    for t in $TREES; do      # the separate trees (10.5, 10.8 - 10.11, 10.12 - 26), same overlay
        [ -d "$ORIGSRC/$t/EFI" ] && [ -d "$ORIGSRC/RELEASE/$t/EFI" ] || continue
        cp -R $CPX "$ORIGSRC/$t" "$RELTMP/" || die "Could not copy $t to $RELTMP for the Release build: the startup disk may be full. Free some space, then try again."
        (cd "$ORIGSRC/RELEASE/$t" && tar cf - .) | (cd "$RELTMP/$t" && tar xf -) || die "Could not copy the RELEASE $t files to $RELTMP: the startup disk may be full, or the RELEASE folder is incomplete. Copy the whole package again from its disk image or zip, then try again."
        cmp -s "$ORIGSRC/RELEASE/$t/EFI/OC/OpenCore.efi" "$RELTMP/$t/EFI/OC/OpenCore.efi" \
            && cmp -s "$ORIGSRC/RELEASE/$t/EFI/OC/config.plist" "$RELTMP/$t/EFI/OC/config.plist" \
            || die "The Release build of $t in $RELTMP is incomplete: some RELEASE files did not copy. Copy the whole package again from its disk image or zip, then try again."
    done
    SRC=$RELTMP
    BUILDNAME="Release (no logging, quiet boot)"
    BUILD=release
}

# 1530e: the alt-config catalog (tools/altconfig-catalog.tsv, shipped as alt-configs/CATALOG.tsv; the RELEASE copy has
# no build=debug rows). Columns: path kind model group name purpose darwin_min darwin_max build(both|debug).
cat_rows() {    # cat_rows catalog debug|release: columns 1-8 of every row of that build (no comments, blank lines or CRs)
    [ -f "$1" ] || return 0
    awk -F '\t' -v b="$2" '{ sub(/\r$/, "") } /^#/ || NF < 2 { next } b == "release" && $9 == "debug" { next }
        { print $1 "\t" $2 "\t" $3 "\t" $4 "\t" $5 "\t" $6 "\t" $7 "\t" $8 }' "$1"
}
cat_safe() { case $1 in ''|/*|*..*) return 1 ;; esac; return 0; }    # a path inside the package, nothing else
cat_here() {    # cat_here catalog build [base]: the rows whose file is in base (default $SRC, the build being installed)
    local l p b=${3:-$SRC}
    cat_rows "$1" "$2" | while IFS= read -r l; do
        p=${l%%	*}
        cat_safe "$p" && [ -f "$b/$p" ] && echo "$l"
    done
}

cat_lap() {      # 11 Dec: a laptop other than the 5920G with its own range-gated catalog (LAPTOPS/<id>/CATALOG.tsv)
    [ -n "$LAPTOP" ] && [ "$LAPTOP" != a5920g ] && [ -f "$ORIGSRC/LAPTOPS/$LAPTOP/CATALOG.tsv" ]
}
cat_file() { if cat_lap; then echo "$ORIGSRC/LAPTOPS/$LAPTOP/CATALOG.tsv"; else echo "$SRC/alt-configs/CATALOG.tsv"; fi; }
cat_base() { if cat_lap; then echo "$ORIGSRC"; else echo "$SRC"; fi; }

oc_build() {     # oc_build file oc|boot: which build of this folder a file on a target is: Debug, Release, none or other
    local t f
    [ -f "$1" ] || { echo none; return 0; }
    f=EFI/OC/OpenCore.efi
    [ "$2" = boot ] && f=LEGACY-BOOT/boot
    for t in "" $TREES; do
        cmp -s "$1" "$ORIGSRC${t:+/$t}/$f" && { echo Debug; return 0; }
        cmp -s "$1" "$ORIGSRC/RELEASE${t:+/$t}/$f" && { echo Release; return 0; }
    done
    echo other
}

build_word() { if [ "$BUILD" = release ]; then echo Release; else echo Debug; fi; }

build_line() {   # build_line file oc|boot: "Debug build" / "Release build" / "not from this folder (older or other OpenCore)"
    local b
    b=$(oc_build "$1" "$2")
    case $b in
        Debug|Release) echo "$b build" ;;
        none) echo "none" ;;
        *) echo "not from this folder (an older or another build)" ;;
    esac
}

choose_build() {
    if ! have_release; then set_build debug; return 0; fi
    pick "Logging: which OpenCore build?" 1 \
        "Debug|A log file on the EFI partition every boot and verbose boot text: for testing and for collect-boot-logs" \
        "Release|No log files and no debug text, the Apple logo while starting: for everyday use"
    case $PICK in
        0) return 1 ;;
        2) set_build release ;;
        *) set_build debug ;;
    esac
    return 0
}

# ---------------------------------------------------------------- WHERE
SYSDISK=$(df / 2>/dev/null | awk 'NR==2{print $1}' | sed -n 's|^/dev/\(disk[0-9]*\).*|\1|p')    # disk0s2 -> disk0, disk3s1s1 -> disk3
SYSSTORE=$(diskutil info "$SYSDISK" 2>/dev/null | sed -n 's|^ *APFS Physical Store: *\(disk[0-9]*\).*|\1|p' | head -1)
[ -n "$SYSSTORE" ] && SYSDISK=$SYSSTORE      # APFS: the physical disk under the synthesized container

list_disks() {
    if [ -n "$MODERN" ] && [ -z "$EFI5920G_ALLOW_INTERNAL" ]; then
        # 10.11+ has "list external physical" (older: an error, so the plain list, filtered by is_internal). On a PC
        # it can leave out a USB disk that 10.11 files as internal; such a machine takes the other branch (HACK, 1529g).
        diskutil list external physical 2>/dev/null || diskutil list 2>/dev/null
    else
        diskutil list 2>/dev/null
    fi
}

is_internal() {     # only meaningful on a current Mac (where internal disks are never offered)
    [ -n "$MODERN" ] && [ -z "$EFI5920G_ALLOW_INTERNAL" ] || return 1
    [ "$(disk_place "$1")" = external ] && return 1
    return 0
}

other_volumes() {   # names of the other volumes on a disk (tells the 10.6 stick from the 10.7 one)
    diskutil list "$1" 2>/dev/null | awk '$1 ~ /^[0-9]+:$/ && $2 ~ /Apple_HFS|Apple_Boot|Apple_APFS|Microsoft|Linux/ {
        n = ""; for (i = 3; i <= NF - 3; i++) n = n (n == "" ? "" : " ") $i
        if (n != "") printf "%s\"%s\"", (c++ ? ", " : ""), n }'
}

disk_place() {       # internal / external for a whole disk (10.5 - 10.7 "Internal:", 10.11+ "Device Location:")
    # 1529g: the bus first. 10.11 on the 5920G says "Device Location: Internal" for a USB disk (no USB port map), so a
    # stick counted as an internal disk and "a USB stick" found nothing.
    case "$(dinfo "$1" 'Protocol')" in USB*|FireWire*|Thunderbolt*) echo external; return 0 ;; esac
    sd_disk "$1" && { echo external; return 0; }      # sd1: a built-in card reader is a removable target, like a stick
    case "$(dinfo "$1" 'Internal')" in Yes*) echo internal; return 0 ;; No*) echo external; return 0 ;; esac
    case "$(dinfo "$1" 'Device Location')" in Internal*) echo internal; return 0 ;; External*) echo external; return 0 ;; esac
    case "$(dinfo "$1" 'Protocol')" in USB*|FireWire*|Thunderbolt*) echo external ;; *) echo internal ;; esac
}

scan_targets() {      # fills T_ID[] and T_DESC[] ("name|details") for the partitions WHERE allows
    local l id part whole size name desc raw size2 vols place kind
    T_ID=()
    T_DESC=()
    raw=$(list_disks | awk '$1 ~ /^[0-9]+:$/ && ($2 == "EFI" || $2 ~ /FAT_32/) {
        n = ""; for (i = 3; i <= NF - 3; i++) n = n (n == "" ? "" : " ") $i
        print $NF "|" $2 "|" $(NF-2) " " $(NF-1) "|" n }')
    while read -r l; do
        [ -n "$l" ] || continue
        id=${l%%|*}
        l=${l#*|}; part=${l%%|*}
        l=${l#*|}; size=${l%%|*}
        name=${l#*|}
        whole=${id%s*}
        is_internal "$whole" && continue
        place=$(disk_place "$whole")
        [ "$WHERE" = any ] || [ "$WHERE" = "$place" ] || continue
        kind=FAT32; [ "$part" = EFI ] && kind=EFI
        size2=$(dinfo "$whole" 'Total Size'); [ -n "$size2" ] || size2=$(dinfo "$whole" 'Disk Size')
        size2=${size2%% [(]*}
        desc=$(printf '%-8s %-5s %9s  %s %s' "$id" "$kind" "$size" "$(dinfo "$whole" 'Device / Media Name')" "$size2")
        [ -n "$name" ] && [ "$name" != EFI ] && desc="$desc, \"$name\""
        if sd_disk "$whole"; then desc="$desc|on $whole (SD card)"; else desc="$desc|on $whole ($place, $(dinfo "$whole" 'Protocol'))"; fi
        # 1529q (owner screenshot 3 Dec 01:45: the line was cut off in the window): "the disk you started from" first,
        # the Recovery HD volumes counted instead of named one by one
        [ "$whole" = "$SYSDISK" ] && desc="$desc, the disk you started from"
        vols=$(other_volumes "$whole")
        nrec=$(printf '%s\n' "$vols" | grep -o '"Recovery HD"' | wc -l | tr -d ' ')
        vols=$(printf '%s' "$vols" | sed -e 's/"Recovery HD", //g' -e 's/, "Recovery HD"//g' -e 's/^"Recovery HD"$//')
        [ "${nrec:-0}" -gt 0 ] && vols="${vols:+$vols + }$nrec Recovery HD"
        [ -n "$vols" ] && desc="$desc, with $vols"
        T_ID[${#T_ID[@]}]=$id
        T_DESC[${#T_DESC[@]}]=$desc
    done <<EOF
$raw
EOF
}

choose_where() {     # WHERE = internal | external | any
    if [ -n "$MODERN" ] && [ -z "$EFI5920G_ALLOW_INTERNAL" ]; then
        WHERE=external                        # a current Mac prepares sticks: its own disks are never offered
        return 0
    fi
    pick "Where should OpenCore go?" 1 \
        "This laptop's disk|The internal hard disk: its EFI partition (GUID disk) or a FAT32 partition" \
        "USB stick or external disk|An installer stick, or a disk in a USB / FireWire case" \
        "Any partition|Every EFI and FAT32 partition $this can see"
    case $PICK in
        0) return 1 ;;
        1) WHERE=internal ;;
        2) WHERE=external ;;
        *) WHERE=any ;;
    esac
    return 0
}

choose_target() {
    local a what
    case $WHERE in internal) what="on this laptop's disk" ;; external) what="on USB / external disks" ;; *) what="" ;; esac
    while :; do
        scan_targets
        [ "${#T_ID[@]}" -eq 0 ] && echo && echo "No EFI or FAT32 partition found${what:+ $what}. Plug in the stick and choose Rescan, or go back."
        pick "Which partition${what:+ $what}?" "" \
             "${T_DESC[@]}" "Rescan|After plugging in a USB stick" "Type an identifier|For example disk1s1"
        [ "$PICK" = 0 ] && return 1
        if [ "$PICK" -le "${#T_ID[@]}" ]; then
            P=${T_ID[$((PICK - 1))]}
        elif [ "$PICK" -eq $((${#T_ID[@]} + 1)) ]; then
            continue
        else
            printf 'Identifier: '
            read -r a || exit 1
            case $a in
                *[!a-z0-9]*) echo "\"$a\" is not a partition identifier. Type one like disk1s1."; continue ;;
                disk[0-9]*s[0-9]*) P=$a ;;
                *) echo "\"$a\" is not a partition identifier. Type one like disk1s1."; continue ;;
            esac
            diskutil info "$P" >/dev/null 2>&1 || { echo "There is no $P: it may have been unplugged. Choose Rescan to see the partitions there are now."; continue; }
            if is_internal "${P%s*}"; then
                echo "${P%s*} is an internal disk: on this macOS only USB and external disks are written. Pick a partition on a stick."
                continue
            fi
            case "$(dinfo "$P" 'Partition Type')$(dinfo "$P" 'File System')$(dinfo "$P" 'File System Personality')" in
                *HFS*|*NTFS*|*Linux*|*APFS*|*[Ee]x[Ff][Aa][Tt]*|*CoreStorage*)     # 1529g: APFS, exFAT and CoreStorage too
                    echo "$P was left alone: it holds another file system, not FAT. Pick an EFI or FAT32 partition."; continue ;;
            esac
        fi
        WHOLE=${P%s*}
        PNUM=${P##*s}
        mount_target && return 0
    done
}

release_target() {   # going back to the start menu: unmount what this script mounted
    if [ -n "$WE_MOUNTED" ] && [ -n "$(mount_point "$WE_MOUNTED")" ]; then
        diskutil unmount "$WE_MOUNTED" >/dev/null 2>&1 || sudo umount "$(mount_point "$WE_MOUNTED")" 2>/dev/null
    fi
    WE_MOUNTED=""
}

offer_unmount() {
    [ -n "$EFI5920G_GUI" ] && return 0     # the window installer: unmounted at the end (release_target), no question
    if [ "$WE_MOUNTED" = "$P" ] && [ -n "$(mount_point "$P")" ]; then
        yesno "Unmount $P?" UNMOUNT_EFI && { diskutil unmount "$P" >/dev/null 2>&1 || sudo umount "$(mount_point "$P")"; }
    fi
    WE_MOUNTED=""
}

set_w() {       # W = "sudo" when the mounted volume is not writable by the user
    W=""
    if ! touch "$MP/.w$$" 2>/dev/null; then
        need_sudo || return 1
        W=sudo
        sudo touch "$MP/.w$$" 2>/dev/null || { echo "Could not write to $MP, even with administrator rights: it may be read-only or need repair. Run First Aid on it in Disk Utility, then try again."; return 1; }
    fi
    $W rm -f "$MP/.w$$"
}

# firstboot2 (16 Dec): FAT32 "EFI" on a partition whose boot sector records where the partition starts (hidden sectors,
# from IOMedia "Base") and the fixed-disk media byte 0xF8. 10.6's newfs_msdos writes hidden 0 and media 0xF0 itself.
fat32_new() {        # fat32_new diskNsM
    local p=$1 base
    base=$(ioreg -lw0 -c IOMedia 2>/dev/null | awk -v b="$1" '
        /\+-o /{ if (n == b && x != "") { print x; d = 1; exit } n = ""; x = ""; next }
        /"BSD Name" = "/{ s = $0; sub(/.*"BSD Name" = "/, "", s); sub(/".*/, "", s); n = s }
        /"Base" = [0-9]/{ s = $0; sub(/.*"Base" = /, "", s); x = s + 0 }
        END { if (!d && n == b && x != "") print x }')
    case $base in ''|*[!0-9]*) base=0 ;; esac
    local fbs
    fbs=$(diskutil info "$p" 2>/dev/null | sed -n 's/^ *Device Block Size: *\([0-9][0-9]*\) Bytes.*/\1/p' | head -1)
    case $fbs in 512|1024|2048|4096) ;; *) fbs=512 ;; esac
    if [ "$base" -gt 0 ] && sudo newfs_msdos -F 32 -o $((base / fbs)) -m 248 -v EFI "$DEVDIR/r$p"; then
        return 0
    fi
    sudo newfs_msdos -F 32 -v EFI "$DEVDIR/r$p"
}

try_mount() {     # sets MP; plain diskutil first, then with sudo (needed for EFI partitions on current macOS), then mount -t msdos
    MP=$(mount_point "$P")
    [ -n "$MP" ] && return 0
    diskutil mount "$P" >/dev/null 2>&1
    MP=$(mount_point "$P")
    if [ -z "$MP" ]; then
        need_sudo || return 1
        sudo diskutil mount "$P" >/dev/null 2>&1
        MP=$(mount_point "$P")
    fi
    if [ -z "$MP" ]; then
        sudo mkdir -p "/Volumes/EFI-$P" && sudo mount -t msdos "$DEVDIR/$P" "/Volumes/EFI-$P" 2>/dev/null
        MP=$(mount_point "$P")
    fi
    [ -n "$MP" ] || return 1
    WE_MOUNTED=$P
    return 0
}

mount_target() {
    try_mount
    # 1529i: "could not be mounted" used to mean "not formatted" at once, and the next question was whether to format it.
    # A partition that is only busy (27 Nov: "mount_msdos: /dev/disk0s1: Resource busy" while the NVRAM saver had it)
    # gets a second try, and one that carries a FAT32 boot sector is never offered for formatting: it holds an EFI.
    if [ -z "$MP" ]; then
        sleep 3
        try_mount
    fi
    if [ -z "$MP" ] && need_sudo &&
       [ "$(sudo dd if="$DEVDIR/r$P" bs=512 count=1 2>/dev/null | dd bs=1 skip=82 count=5 2>/dev/null)" = FAT32 ]; then
        echo
        echo "$P did not mount: it is a FAT32 partition, but it is in use or needs repair. Nothing was formatted."
        echo "Try again in a moment, or run First Aid on it in Disk Utility, or pick another partition."
        return 1
    fi
    if [ -z "$MP" ]; then
        echo
        echo "$P did not mount: it is probably not formatted."
        if yesno "Format $P as FAT32 now? This erases everything on $P." FORMAT_EFI; then
            printf 'Type %s to erase it, or press Return to cancel: ' "$P"
            read -r a || exit 1
            [ "$a" = "$P" ] || { echo "Not formatted. Nothing was changed."; return 1; }
            need_sudo || return 1
            fat32_new "$P" || { echo "$P could not be formatted (newfs_msdos's reason is above). Pick another partition, or erase the disk in Disk Utility."; return 1; }
            log "formatted $P as FAT32"
            try_mount
        fi
        [ -n "$MP" ] || { echo "$P still did not mount. Pick another partition."; return 1; }
    fi
    set_w || return 1
    HAVE_EFI=""; HAVE_OC=""; HAVE_BOOT=""
    [ -d "$MP/EFI" ] && HAVE_EFI=1
    [ -f "$MP/EFI/OC/config.plist" ] && HAVE_OC=1
    [ -f "$MP/boot" ] && HAVE_BOOT=1
    echo
    line
    echo "$P is mounted at $MP ($(($(freekb "$MP") / 1024)) MB free)."
    if [ -n "$HAVE_OC" ]; then
        echo "  OpenCore EFI on it, $(($(kb "$MP/EFI") / 1024)) MB. Config: $(cfginfo "$MP/EFI/OC/config.plist")"
    elif [ -n "$HAVE_EFI" ]; then
        echo "  An EFI folder without OpenCore: $(ls "$MP/EFI" | tr '\n' ' ')"
    else
        echo "  No EFI folder yet."
    fi
    [ -n "$HAVE_OC" ] && echo "  OpenCore.efi: $(build_line "$MP/EFI/OC/OpenCore.efi" oc)"
    if [ -n "$HAVE_BOOT" ]; then echo "  OpenDuet 'boot' file: $(build_line "$MP/boot" boot), $(fsize "$MP/boot") bytes"; else echo "  OpenDuet 'boot' file: none"; fi
    line
    return 0
}

# ---------------------------------------------------------------- HOW
choose_mode() {
    if [ -z "$HAVE_EFI" ]; then
        MODE=replace
        echo "There is no EFI folder on $P yet: this is a fresh install."
        return 0
    fi
    if [ -n "$HAVE_OC" ]; then
        pick "What to do with the EFI folder on $P?" 1 \
             "Replace|Remove EFI/OC and EFI/BOOT, copy the new ones (clean, recommended). Other loaders' folders stay" \
             "Update|Copy over the old files, remove nothing" \
             "Config only|Replace EFI/OC/config.plist, touch nothing else"
    else
        pick "What to do with the EFI folder on $P?" 1 \
             "Replace|Remove EFI/BOOT if there is one, copy OpenCore in. Other loaders' folders (Microsoft, ubuntu and so on) stay" \
             "Update|Copy into the existing EFI folder, remove nothing"
    fi
    case $PICK in
        0) return 1 ;;
        1) MODE=replace ;;
        2) MODE=update ;;
        3) MODE=config ;;
    esac
    return 0
}

choose_backup() {
    BACKUP=none
    [ -z "$HAVE_EFI" ] && return 0
    pick "Back up what is on $P now?" 1 \
         "Back up to $this|Copy it to $BK" \
         "Keep it on $P|As EFI-backup-<date> next to the new EFI (uses space on $P)" \
         "No backup|"
    case $PICK in
        0) return 1 ;;
        1) BACKUP=home ;;
        2) BACKUP=target ;;
        3) BACKUP=none ;;
    esac
    [ "$MODE" = config ] && [ "$BACKUP" = target ] && BACKUP=home
    return 0
}

# ---------------------------------------------------------------- WHAT
# Releases, in menu order. "any" = the universal configs (EFI/OC/config.plist and its twins); the others are
# alt-configs/by-os/<release>-<kind>.plist (the same configs pruned to one release; 10.11 + MacBookPro5,1 also renames
# the USB controllers). 1530d (owner 10 Dec): All releases + Installed system (Mkext) is the default for 10.4 - 10.11.6;
# the cacheless 10.6-10.7 / 10.6-10.9 sets are gone (an old EFI5920G_PRESET_REL with them means "any").
# 10.5 is a separate tree, LEOPARD/ (its own EFI with only the 10.5 i386 drivers; nothing of it is in EFI/).
# 14 Nov 21:00: the same for 10.8 - 10.11 (MOUNTAINLION-ELCAPITAN/: the universal configs limited to Darwin 12 - 15)
# and 10.12 - 26 (SIERRA-TAHOE/: OpenCore Legacy Patcher 3.0.0's MacBookPro4,1 kexts and patches; one config for
# installer and installed system; after installing 11+, OCLP's Post-Install Root Patch).
# 17 Dec (owner: trim the release choices to "Releases for Matching SMBIOS" and wide groups "off the one config", Tiger
# its own selection): the first OSMAIN entries are the main menu; the rest are under "More releases". Every older id
# still works as EFI5920G_PRESET_REL. Why these groups (build/os-groups/OS-GROUPS.md): the by-os configs are the
# universal one pruned to one release (same behaviour), so 10.5 - 10.11 need nothing of their own; Tiger has its own
# 32-bit tree; 10.12 - 26 is one config, and only graphics splits it: Tesla is native to 10.13, gets no acceleration on
# 10.14 / 10.15, and OCLP's root patch (SIP 0x803, AMFI, its kexts: config-oclp-rootpatch) covers 11 - 26.
# Rootless stays the default (project rule): the rootless 10.12 - 26 entry comes before the root-patch one, so apps that
# preselect the first main entry covering the running OS pick the rootless EFI on 11+.
OSMAIN=5
OSREL=(any 10.4 12-15 10.12-26 11-26 10.5 10.8-10.11 dump)     # fewer-setups-1: 10.6 ... 10.11 alone = any (cfgpath)
OSLAB=("Releases for Matching SMBIOS (Leopard - El Capitan)|10.5 - 10.11.6 from one EFI (10.4 too), each with a Mac model it supports; Mkext by default: for a disk with several OS X versions"
       "Mac OS X 10.4 Tiger|10.4.10 - 10.4.11: its own EFI (TIGER folder) with 32-bit OpenCore + OpenDuet, MacBookPro3,1"
       "Sierra - Catalina (10.12 - 10.15)|One rootless EFI (SIERRA-TAHOE folder, OCLP's kexts); graphics accelerated to High Sierra, not on Mojave / Catalina"
       "Sierra - Tahoe (10.12 - 26), rootless|One rootless EFI (SIERRA-TAHOE folder, OCLP's kexts), SIP on, no system patches; on Big Sur and later the graphics are not accelerated"
       "Big Sur - Tahoe (11 - 26) with OCLP root patches, reduced SIP|Optional: the same EFI set up for OCLP's Post-Install Root Patch (graphics, Wi-Fi): SIP partly off (0x803), AMFI allowed"
       "10.5 Leopard only|10.5.5 - 10.5.8: its own EFI (the LEOPARD folder, 10.5 drivers only)"
       "10.8 - 10.11 only|Mountain Lion - El Capitan: their own EFI (MOUNTAINLION-ELCAPITAN folder, only their kexts)"
       "Hardware dump only|Any laptop, BIOS or UEFI: OpenCore with nothing but LaptopDump (no ACPI, kext or device changes); starts no OS")

cfgpath() {     # cfgpath release kind -> config path; kind: installed installer mbp51-installed mbp51-installer
    case $2 in mbp31-*)       # 16 Dec: MacBookPro3,1 twins sit beside the MacBookPro5,1 ones (mbp31_variants.py)
        local p31; p31=$(cfgpath "$1" "mbp51-${2#mbp31-}"); [ -n "$p31" ] && echo "${p31//mbp51/mbp31}"; return 0 ;;
    esac
                # (+ installed-mkext / mbp51-installed-mkext, all releases only: the installed system with KernelCache Mkext)
    if [ "$1" = 10.4 ]; then                   # MacBookPro3,1 only (the Santa Rosa model 10.4.10 shipped on)
        case $2 in
            installed|mbp51-installed) echo "$SRC/TIGER/EFI/OC/config.plist" ;;
            installer|mbp51-installer) echo "$SRC/TIGER/alt-configs/config-installer.plist" ;;
        esac
    elif [ "$1" = 10.5 ]; then
        case $2 in
            installed)       echo "$SRC/LEOPARD/EFI/OC/config.plist" ;;
            installer)       echo "$SRC/LEOPARD/alt-configs/config-installer.plist" ;;
            mbp51-installed) echo "$SRC/LEOPARD/alt-configs/config-mbp51.plist" ;;
            mbp51-installer) echo "$SRC/LEOPARD/alt-configs/config-mbp51-installer.plist" ;;
        esac
    elif [ "$1" = 10.8-10.11 ]; then
        case $2 in
            installed)       echo "$SRC/MOUNTAINLION-ELCAPITAN/EFI/OC/config.plist" ;;
            installer)       echo "$SRC/MOUNTAINLION-ELCAPITAN/alt-configs/config-installer.plist" ;;
            mbp51-installed) echo "$SRC/MOUNTAINLION-ELCAPITAN/alt-configs/config-mbp51.plist" ;;
            mbp51-installer) echo "$SRC/MOUNTAINLION-ELCAPITAN/alt-configs/config-mbp51-installer.plist" ;;
        esac
    elif [ "$1" = 11-26 ]; then                 # 17 Dec: Big Sur - Tahoe = the root-patch config (installer: the plain one)
        case $2 in
            installed)       echo "$SRC/SIERRA-TAHOE/alt-configs/config-oclp-rootpatch.plist" ;;
            mbp51-installed) echo "$SRC/SIERRA-TAHOE/alt-configs/config-mbp51-oclp-rootpatch.plist" ;;
            *)               cfgpath 10.12-26 "$2" ;;
        esac
    elif [ "$1" = 12-15 ]; then                 # 17 Dec: Sierra - Catalina = the rootless config
        cfgpath 10.12-26 "$2"
    elif [ "$1" = 10.12-26 ]; then              # KernelCache Auto: the same config starts the installer
        case $2 in
            installed)       echo "$SRC/SIERRA-TAHOE/EFI/OC/config.plist" ;;
            mbp51-installed) echo "$SRC/SIERRA-TAHOE/alt-configs/config-mbp51.plist" ;;
            # 1529k: the installer's own config (cool mode from 88 C, no ACPIBacklight: 27 Nov, the Sierra stick);
            # a zip without it starts the installer on the installed system's config as before
            installer)       if [ -f "$SRC/SIERRA-TAHOE/alt-configs/config-installer.plist" ]; then echo "$SRC/SIERRA-TAHOE/alt-configs/config-installer.plist"
                             else echo "$SRC/SIERRA-TAHOE/EFI/OC/config.plist"; fi ;;
            mbp51-installer) if [ -f "$SRC/SIERRA-TAHOE/alt-configs/config-mbp51-installer.plist" ]; then echo "$SRC/SIERRA-TAHOE/alt-configs/config-mbp51-installer.plist"
                             else echo "$SRC/SIERRA-TAHOE/alt-configs/config-mbp51.plist"; fi ;;
        esac
    elif [ "$1" = dump ]; then                 # 2.9.4: any laptop - the dump stick
        echo "$SRC/alt-configs/config-dump-only.plist"
    elif [ "$1" = any ]; then
        case $2 in
            installed)       echo "$SRC/EFI/OC/config.plist" ;;
            installer)       echo "$SRC/alt-configs/config-installer.plist" ;;
            mbp51-installed) echo "$SRC/alt-configs/config-mbp51.plist" ;;
            mbp51-installer) echo "$SRC/alt-configs/config-mbp51-installer.plist" ;;
            installed-mkext)       echo "$SRC/alt-configs/config-installed-mkext.plist" ;;        # 2.9.4 TEST
            mbp51-installed-mkext) echo "$SRC/alt-configs/config-mbp51-installed-mkext.plist" ;;
            mbp31-installer) echo "$SRC/alt-configs/config-mbp31-installer.plist" ;;     # 10 Dec: 10.4-only sticks (grey discs want MacBookPro3,1)
        esac
    else
        # fewer-setups-1: one release alone is the all-releases config; 10.11 as MacBookPro5,1 needs the USB names of its own tree
        case $1:$2 in
            10.11:mbp51-*) cfgpath 10.8-10.11 "$2" ;;
            10.[6-9]:*|10.1[01]:*) cfgpath any "$2" ;;
        esac
    fi
}

choose_config() {
    local opts f i n rel lab kind def2 m51 r
    while :; do
        opts=()
        i=0
        while [ $i -lt $OSMAIN ]; do
            opts[$i]=${OSLAB[$i]}
            i=$((i + 1))
        done
        opts[${#opts[@]}]="More releases|One release or tree only, the rootless 10.12 - 26 set, the hardware dump"
        opts[${#opts[@]}]="Special configs|Other setups by kind: rollbacks, hardware, thermal, tests; or any file by its path"
        [ -n "$HAVE_OC" ] && opts[${#opts[@]}]="Keep the current config|The config.plist that is on $P now"
        pick "Which Mac OS X will this EFI start?" 1 "${opts[@]}"
        [ "$PICK" = 0 ] && return 1
        n=${#OSREL[@]}
        if [ "$PICK" -le $OSMAIN ]; then :
        elif [ "$PICK" -eq $((OSMAIN + 1)) ]; then          # 17 Dec: the rest of the list
            opts=(); i=$OSMAIN
            while [ $i -lt $n ]; do opts[${#opts[@]}]=${OSLAB[$i]}; i=$((i + 1)); done
            pick "Which release or tree?" 1 "${opts[@]}"
            [ "$PICK" = 0 ] && continue
            PICK=$((PICK + OSMAIN))
        else
            PICK=$((PICK - OSMAIN - 1 + n))                 # Special = n + 1, Keep = n + 2, as before
        fi
        if [ "$PICK" -eq $((n + 1)) ]; then          # 1530e: the catalog first, the full list as "Other file..."
            catalog_menu; r=$?
            [ $r = 0 ] && break
            [ $r = 1 ] && continue
            local -a opts2 files2
            opts2=(); files2=()
            for f in "$SRC"/alt-configs/*.plist "$SRC"/alt-configs/*/*.plist "$SRC"/TIGER/EFI/OC/config.plist "$SRC"/TIGER/alt-configs/*.plist \
                     "$SRC"/LEOPARD/EFI/OC/config.plist "$SRC"/LEOPARD/alt-configs/*.plist \
                     "$SRC"/MOUNTAINLION-ELCAPITAN/EFI/OC/config.plist "$SRC"/MOUNTAINLION-ELCAPITAN/alt-configs/*.plist \
                     "$SRC"/SIERRA-TAHOE/EFI/OC/config.plist "$SRC"/SIERRA-TAHOE/alt-configs/*.plist \
                     "$ORIGSRC"/LAPTOPS/"$LAPTOP"/*/*.plist; do
                [ -f "$f" ] || continue
                case $f in
                    "$ORIGSRC"/LAPTOPS/*) opts2[${#opts2[@]}]="${f#"$ORIGSRC"/}  ($(lap_name))" ;;
                    "$SRC"/TIGER/*) opts2[${#opts2[@]}]="${f#"$SRC"/}  (10.4 tree, 32-bit)" ;;
                    "$SRC"/LEOPARD/*) opts2[${#opts2[@]}]="${f#"$SRC"/}  (10.5 tree)" ;;
                    "$SRC"/MOUNTAINLION-ELCAPITAN/*) opts2[${#opts2[@]}]="${f#"$SRC"/MOUNTAINLION-ELCAPITAN/}  (10.8 - 10.11 tree)" ;;
                    "$SRC"/SIERRA-TAHOE/*) opts2[${#opts2[@]}]="${f#"$SRC"/SIERRA-TAHOE/}  (10.12 - 26 tree)" ;;
                    *) opts2[${#opts2[@]}]=${f#"$SRC"/alt-configs/} ;;
                esac
                files2[${#files2[@]}]=$f
            done
            [ "${#files2[@]}" -gt 0 ] || { echo "There are no special configs: the alt-configs folder is not next to the installer. Copy the whole package again from its disk image or zip."; continue; }
            pick "Which special config?" "" "${opts2[@]}"
            [ "$PICK" = 0 ] && continue
            CFG=${files2[$((PICK - 1))]}
            break
        fi
        if [ "$PICK" -eq $((n + 2)) ]; then          # keep
            CFG=KEEP
            break
        fi
        rel=${OSREL[$((PICK - 1))]}
        lab=${OSLAB[$((PICK - 1))]}
        lab=${lab%%|*}
        def2=1
        # 3 Dec 2026 (on request): Mkext first
        [ -f "$(cfgpath "$rel" installed-mkext)" ] && def2=3
        [ -n "$MODERN" ] && def2=2                   # a stick written on a current Mac is an installer stick
        if [ "$rel" = 10.12-26 ] || [ "$rel" = 12-15 ] || [ "$rel" = 11-26 ]; then
            kind=installed                           # one config for the installer and the installed system
        else
            choose_kind "$lab" "$def2" "$rel" || continue
        fi
        m51="MacBookPro5,1|10.5.5 and later"
        m41="MacBookPro4,1|Recommended: the same ICH8M chipset, supported by 10.5.2 - 10.11.6"
        case $rel in
            10.11|10.8-10.11) m51="MacBookPro5,1|USB controllers renamed so El Capitan's MacBookPro5,1 port map keeps every port" ;;
            10.12-26|12-15|11-26) m51="MacBookPro5,1|USB controllers renamed (no Apple port map)"
                      m41="MacBookPro4,1|Recommended: the model OCLP's root patches are built for here" ;;
        esac
        if [ "$rel" != 10.4 ]; then              # 10.4: MacBookPro3,1 only
            [ "$(lap_f "$LAPTOP" 4)" = 51 ] && m51="MacBookPro5,1|Recommended for $(lap_name): Montevina, like the MacBookPro5,1"
            case $LAPTOP in a8730g|a8730g-ati) m51="MacBookPro5,2|Recommended for $(lap_name): the 17-inch MacBook Pro of 2009" ;; esac     # a8730g-m52
            m31="MacBookPro3,1|Late 2007 Santa Rosa (ICH8M, GeForce 8600M GT), supported by 10.4.10 - 10.11.6"
            case $rel in
                any|10.6*) m31="MacBookPro3,1|Late 2007 Santa Rosa: 10.6 starts the 32-bit kernel on this model (10.5-style drivers there)" ;;
                10.12-26|12-15|11-26)  m31="MacBookPro3,1|Rootless only (OCLP root patches are built for MacBookPro4,1)" ;;
            esac
            if [ -f "$(cfgpath "$rel" "mbp31-$kind")" ]; then
                pick "$lab: which Mac model should the EFI present?" "$([ "$(lap_f "$LAPTOP" 4)" = 51 ] && echo 2 || echo 1)" \
                    "$m41" "$m51" "$m31"
            else
                pick "$lab: which Mac model should the EFI present?" "$([ "$(lap_f "$LAPTOP" 4)" = 51 ] && echo 2 || echo 1)" \
                    "$m41" "$m51"
            fi
            [ "$PICK" = 0 ] && continue
            [ "$PICK" = 2 ] && kind=mbp51-$kind
            [ "$PICK" = 3 ] && kind=mbp31-$kind
        fi
        CFG=$(cfgpath "$rel" "$kind")
        if [ ! -f "$CFG" ]; then
            echo "${CFG#"$SRC"/} is not in this folder, so that choice cannot be installed. Copy the whole package again from its disk image or zip."
            continue
        fi
        break
    done
    cfg_chosen
}

choose_kind() {      # choose_kind "label" default [release] -> kind = installed | installer | installed-mkext
    if [ -n "$3" ] && [ -f "$(cfgpath "$3" installed-mkext)" ]; then
        pick "$1: installed system or installer?" "$2" \
            "Installed system (cacheless)|On the laptop's disk: kexts linked at boot. Not for 10.7 - 10.9 installers or Recovery" \
            "Installer (USB stick)|Installer stick, the install's second stage, Recovery HD (the installer's kernel cache)" \
            "Installed system (Mkext, default)|On the laptop's disk, started from its kernel cache (the usual choice)"
    else
        pick "$1: installed system or installer?" "$2" \
            "Installed system|On the laptop's disk: kexts linked at boot (audio, brightness slider, Ethernet)" \
            "Installer|Installer stick, the install's second stage, Recovery HD (the installer's kernel cache)"
    fi
    [ "$PICK" = 0 ] && return 1
    kind=installed
    [ "$PICK" = 2 ] && kind=installer
    [ "$PICK" = 3 ] && kind=installed-mkext
    return 0
}

rel_label() {        # 16 Dec preflight-hint: rel_label any|10.5|... -> the menu label ("All releases (10.4 - 10.11.6)")
    local i=0
    while [ $i -lt ${#OSREL[@]} ]; do
        if [ "${OSREL[$i]}" = "$1" ]; then echo "${OSLAB[$i]%%|*}"; return 0; fi
        i=$((i + 1))
    done
    [ "$1" = any ] && { echo "All releases"; return 0; }   # 1530h M1: never the raw tag
    echo "$1"
}

kindname() {         # 2.9.9.12 naming: what the owner sees for a kind (config file names stay as they are)
    case $1 in
        installed-mkext) echo "Installed system" ;;
        installed)       echo "Installed system (cacheless)" ;;
        installer)       echo "Installer (USB stick)" ;;
        mbp31-installer) echo "Installer (USB stick, MacBookPro3,1 for Mac OS X 10.4)" ;;
        *)               echo "$1" ;;
    esac
}

treename() {         # treename TIGER|LEOPARD|MOUNTAINLION-ELCAPITAN|SIERRA-TAHOE|"" -> what the summary calls it
    case $1 in
        TIGER)                  echo "TIGER/EFI (Mac OS X 10.4 only, 32-bit OpenCore + 32-bit OpenDuet)" ;;
        LEOPARD)                echo "LEOPARD/EFI (Mac OS X 10.5 only)" ;;
        MOUNTAINLION-ELCAPITAN) echo "MOUNTAINLION-ELCAPITAN/EFI (OS X 10.8 - 10.11.6 only)" ;;
        SIERRA-TAHOE)           echo "SIERRA-TAHOE/EFI (macOS 10.12 - 26, OCLP kexts)" ;;
        *)                      echo "EFI (Mac OS X 10.6.0 - 10.11.6)" ;;
    esac
}

tree_on_target() {   # the separate tree the config now on the target belongs to (its 10.5 kexts, OCLP kexts or variant tag)
    local c="$MP/EFI/OC/config.plist"
    [ -f "$c" ] || return 0
    if grep -q VoodooPS2-10.6.kext "$c" 2>/dev/null; then       # gpu-keep-4: the main EFI (or the 10.8 - 10.11 one), whatever 10.4 / 10.5 kexts it also has
        grep -q -e '<string>MOUNTAINLION-ELCAPITAN ' -e '<string>LAPTOP [^ ]* MOUNTAINLION-ELCAPITAN ' "$c" 2>/dev/null && echo MOUNTAINLION-ELCAPITAN
    elif grep -q -e '<string>TIGER ' -e SMC5920G-Tiger.kext "$c" 2>/dev/null; then echo TIGER
    elif grep -q -e VoodooPS2-10.5-5920G.kext -e VoodooHDA-5920G-Leopard.kext "$c" 2>/dev/null; then echo LEOPARD
    elif grep -q -e IO80211ElCap.kext -e '<string>SIERRA-TAHOE ' -e '<string>LAPTOP [^ ]* SIERRA-TAHOE ' "$c" 2>/dev/null; then echo SIERRA-TAHOE
    elif grep -q -e '<string>MOUNTAINLION-ELCAPITAN ' -e '<string>LAPTOP [^ ]* MOUNTAINLION-ELCAPITAN ' "$c" 2>/dev/null; then echo MOUNTAINLION-ELCAPITAN
    fi
    return 0
}

lbdir() {            # the OpenDuet files that go with the chosen tree: TIGER has its own (32-bit), the others share LEGACY-BOOT
    if [ -n "$TS" ] && [ "$TS" != "$SRC" ] && [ -f "$TS/LEGACY-BOOT/boot" ]; then echo "$TS/LEGACY-BOOT"; else echo "$SRC/LEGACY-BOOT"; fi
}

cfg_ts() {           # 1530f: TS = the tree folder that goes with CFG (a path); cfg_chosen and EFI5920G_LIST=variants
    local t
    TS=$SRC
    for t in $TREES; do
        case $CFG in "$SRC/$t"/*) TS=$SRC/$t ;; esac
    done
    case $CFG in
        "$ORIGSRC"/LAPTOPS/*)            # a laptop config picked from the special list: its tree folder
            t=${CFG%/*}; t=${t##*/}
            if [ "$t" != EFI ] && [ -d "$SRC/$t/EFI" ]; then TS=$SRC/$t; fi ;;
    esac
    return 0
}

cfg_chosen() {       # CFG is set (a path, or KEEP): the tree that goes with it, names for the summary
    local t
    TS=$SRC; TREENAME=$(treename "")
    if [ "$CFG" = KEEP ]; then
        CFGNAME="the config already on the target"
        if [ "$MODE" = config ]; then echo "Config only with the config already there would change nothing. Pick a config, or Replace."; return 1; fi
        t=$(tree_on_target)
        if [ -n "$t" ] && [ -d "$SRC/$t/EFI" ]; then
            TS=$SRC/$t; TREENAME=$(treename "$t")
            echo "  The config on the target belongs to the $t tree: that tree goes with it."
        fi
    else
        CFGNAME=${CFG#"$SRC"/}
        case $CFG in "$ORIGSRC"/LAPTOPS/*) CFGNAME=${CFG#"$ORIGSRC"/} ;; esac
        cfg_ts
        [ "$TS" != "$SRC" ] && TREENAME=$(treename "${TS##*/}")
        echo "  $CFGNAME: $(cfginfo "$CFG")"

    fi
    return 0
}


# ---------------------------------------------------------------- which laptop (15 Nov: other Santa Rosa / Montevina laptops)
# The EFIs are built and tested on an Acer Aspire 5920G. Similar laptops (LAPTOPS/models.txt, from build-unified.py)
# get their own configs: LAPTOPS/<id>/<tree>/config*.plist, everything they load is in that tree's EFI/OC. A config
# that has no laptop twin (per-release and special configs) gets the profile applied to its installed copy instead
# (model_overlay). NVRAM acer5920g-model names the laptop for the pane and the menu bar app.
#   id | name | family | Mac model (41 / 51) | GPU (nv / ati / x3100) | hint | host bridge | subsystem ids | GPU vendor
# family: a5920 = the 5920 / 5920G board itself (1025:0121, its DSDT: everything applies); sr = other Santa Rosa
#         (GM965 / PM965 + ICH8M); mv = Montevina (GM45 / PM45 + ICH9M)
LAPTOPS=("a5920g|Acer Aspire 5920G|a5920|41|nv|GeForce 8600M GS / GT or 9500M GS: the laptop these EFIs are made on|2a00|1025:0121|10de")
if [ -f "$ORIGSRC/LAPTOPS/models.txt" ]; then
    while IFS= read -r lapl; do
        case $lapl in ''|'#'*) continue ;; esac
        LAPTOPS[${#LAPTOPS[@]}]=$lapl
    done < "$ORIGSRC/LAPTOPS/models.txt"
fi
LAPTOP=a5920g
lap_rec() { local r; for r in "${LAPTOPS[@]}"; do [ "${r%%|*}" = "$1" ] && { echo "$r"; return 0; }; done; return 1; }
lap_f() { echo "$(lap_rec "$1")" | cut -d'|' -f"$2"; }       # lap_f id n

# 26 Nov: MORE-LAPTOPS/models.txt (tools/hplenovo/build-hplenovo.py), tab-separated:
#   id | maker | folder | era | name | Mac model | LaptopSMC 1/0 | CPU generation | year
# MOREID = the chosen MORE-LAPTOPS model ("" = a LAPTOPS one); LAPTOP holds the same id then.
MORE="$ORIGSRC/MORE-LAPTOPS"
MORE_N=0
MOREID=""
MORE_TMP=""
[ -f "$MORE/models.txt" ] && [ -f "$MORE/assemble-efi.sh" ] && MORE_N=$(grep -c . "$MORE/models.txt")
more_rec() { [ "$MORE_N" -gt 0 ] && awk -F '\t' -v id="$1" '$1 == id { print; f = 1; exit } END { exit !f }' "$MORE/models.txt"; }
more_f() { more_rec "$1" | cut -f"$2"; }                     # more_f id n
# 10 Dec: a model's BUILD-NOTES.txt line "<key> <value>" (opencore, releases, smbios: ready EFIs imported as they are)
more_note() { sed -n "s/^$2 //p" "$MORE/$(more_f "$1" 3)/$1/BUILD-NOTES.txt" 2>/dev/null | head -n 1; }
more_oc() { local v; v=$(more_note "$1" opencore); echo "${v:-1.0.8}"; }
lap_name() { if [ -n "$MOREID" ]; then more_f "$MOREID" 5; else lap_f "$LAPTOP" 2; fi; }

# otherefi1 (30 Dec 2026): the 8730G's second disk still had an EFI made for the 5920G. After an install on a disk of this laptop, the
# EFI partitions of its other internal disks are read (read-only, never written): one for another laptop, or from an older
# package, is named, with how to update it. Nothing here can fail the install.
lap_name_id() {      # lap_name_id <id>
    local n
    n=$(lap_f "$1" 2); [ -n "$n" ] || n=$(more_f "$1" 5)
    echo "${n:-$1}"
}
cfg_tag() {          # cfg_tag <config.plist> <NVRAM key>: its text (a <data> or a <string>)
    local v
    v=$(LC_ALL=C awk -v k="<key>$2</key>" 'index($0, k) { on = 1; next }
        on && /<string>/ { gsub(/^.*<string>|<\/string>.*$/, ""); print "s" $0; exit }
        on { t = t $0; if ($0 ~ /<\/data>/) { gsub(/<[^>]*>|[ \t\r]/, "", t); print "d" t; exit } }' "$1" 2>/dev/null)
    case $v in
        d*) echo "${v#d}" | fold -w 64 | openssl base64 -d 2>/dev/null | tr -d '\000\r\n' ;;
        s*) echo "${v#s}" ;;
    esac
}
cfg_lap() {          # cfg_lap <config.plist>: the laptop an EFI of ours was made for; nothing when it is not ours
    local v
    v=$(cfg_tag "$1" acer5920g-model)
    if [ -z "$v" ]; then
        v=$(cfg_tag "$1" acer5920g-config)
        case $v in '') return 0 ;; LAPTOP\ *) v=${v#LAPTOP }; v=${v%% *} ;; *) v=a5920g ;; esac
    fi
    case $v in *[!A-Za-z0-9._-]*) return 0 ;; esac
    echo "$v"
}
other_efis() {
    local d m t l s p why
    [ -z "$THIS_LAP" ] || [ "$THIS_LAP" = "$LAPTOP" ] || return 0      # a disk prepared here for another laptop
    [ "$(disk_place "$WHOLE")" = internal ] || return 0
    p=$(pkg_stamp)
    for d in $(diskutil list 2>/dev/null | awk '$1 ~ /^[0-9]+:$/ && $2 == "EFI" {print $NF}'); do
        [ "$d" != "$P" ] && [ "$(disk_place "${d%s[0-9]*}")" = internal ] || continue
        m=$(mount_point "$d"); t=""
        if [ -z "$m" ]; then
            t=$(mktemp -d /tmp/5920g-otherefi.XXXXXX) || return 0
            $SUDON mount -t msdos -o rdonly,nobrowse "$DEVDIR/$d" "$t" 2>/dev/null ||
                $SUDON mount -t msdos -o rdonly "$DEVDIR/$d" "$t" 2>/dev/null || { rmdir "$t" 2>/dev/null; log "other EFI: $d could not be read"; continue; }
            m=$t
        fi
        l=""; s=""; why=""
        if [ -f "$m/EFI/OC/config.plist" ]; then
            l=$(cfg_lap "$m/EFI/OC/config.plist")
            s=$(MP=$m; efi_stamp)
        fi
        if [ -n "$t" ]; then $SUDON umount "$t" 2>/dev/null || $SUDON diskutil unmount "$d" >/dev/null 2>&1; rmdir "$t" 2>/dev/null; fi
        [ -n "$l" ] || continue
        log "other EFI: $d is for $l, stamp ${s:-none}"
        if [ "$l" != "$LAPTOP" ]; then why=laptop
        elif [ -n "$p" ] && [ -n "$s" ] && [ "$s" \< "$p" ]; then why=older
        else continue; fi
        echo
        if [ "$why" = laptop ]; then
            echo "Another internal disk has an EFI for a different laptop: $d ($(dinfo "${d%s[0-9]*}" 'Device / Media Name')) is set up for the $(lap_name_id "$l"), not for the $(lap_name)."
            echo "Started from that disk, sleep, keys and hibernation may not work, or it may not start at all."
        else
            echo "Another internal disk has an older EFI: $d ($(dinfo "${d%s[0-9]*}" 'Device / Media Name')), built $(stamp_txt "$s")."
        fi
        echo "It was not changed. To update it, install again with $d as the partition and the $(lap_name) as the laptop."
        [ -z "$EFI5920G_GUI" ] || echo "EFI5920G:OTHEREFI=$d|$l|$why"
    done
    return 0
}
nv_model() {         # set by every EFI of this folder but the 5920G's own. tvt6: nvram prints its closing zero byte as %00
    # Apple's own firmware: a real Mac, which keeps the id of a laptop's stick that it once started from
    ioreg -lp IODeviceTree -d 3 2>/dev/null | grep '"firmware-vendor"' | tr 'A-F' 'a-f' | grep -q '4100700070006c006500' ||
        nvram "$NVGUID:acer5920g-model" 2>/dev/null | cut -f2 | tr -d '\r' | sed 's/%00.*//'
}

# lap_table: every laptop, one line each, in the picker's order (maker, CPU generation, year, era, name):
#   maker | generation (8.0 - 8.3, 10.0 - 10.1: the eras of one) | year | era (the processor's name) | name | id |
#   L (LAPTOPS) or M (MORE-LAPTOPS) | hint
# LAPTOPS: the maker is the name's first word, Santa Rosa = 2007 and Montevina = 2008 (Core 2 Duo, generation 0).
lap_table() {
    local r id nm fam mk era yr g
    {
        for r in "${LAPTOPS[@]}"; do
            id=${r%%|*}
            nm=$(echo "$r" | cut -d'|' -f2); fam=$(echo "$r" | cut -d'|' -f3)
            mk=${nm%% *}
            if [ "$fam" = mv ]; then era="Core 2 Duo Montevina"; yr=2008; g=0.1; else era="Core 2 Duo Santa Rosa"; yr=2007; g=0.0; fi
            printf '%s\t%s\t%s\t%s\t%s\t%s\tL\t%s\n' "$mk" "$g" "$yr" "$era" "$nm" "$id" "$(echo "$r" | cut -d'|' -f6)"
        done
        [ "$MORE_N" -gt 0 ] && awk -F '\t' '
        function rank(e, g) {      # the 8th and 10th generations hold several eras: in the order they came out
            if (e ~ /^Kaby Lake R/) return "8.0"; if (e ~ /^Coffee/) return "8.1"; if (e ~ /^Whiskey/) return "8.2"
            if (e ~ /^Amber/) return "8.3"; if (e ~ /^Comet/) return "10.0"; if (e ~ /^Ice/) return "10.1"; return g }
        $1 != "" {
            e = $4; sub(/ *\([0-9]+\)$/, "", e)
            f = M "/" $3 "/" $1 "/BUILD-NOTES.txt"; v = "1.0.8"; rl = ""
            while ((getline l < f) > 0) { if (l ~ /^opencore /) v = substr(l, 10); if (l ~ /^releases /) rl = substr(l, 10) }
            close(f)
            h = $9 ", ready EFI: OpenCore " v ", starts as " $6
            if (rl != "") h = h "; for " rl " only"
            if ($7 == 1 && $2 == "HP") h = h "; LaptopSMC: thermal profile, hot keys"
            else if ($7 == 1) h = h "; LaptopSMC: battery care, keys, keyboard light, performance mode"
            printf "%s\t%s\t%s\t%s\t%s\t%s\tM\t%s\n", $2, rank(e, $8), $9, e, $5, $1, h }' M="$MORE" "$MORE/models.txt"
    } | sort -t "$(printf '\t')" -f -k1,1 -k2,2n -k4,4 -k3,3n -k5,5
}

# 26 Nov: a machine that started from one of these EFIs is one of these laptops, not a real Mac: on a current macOS its
# own internal disk is offered as well, so it can renew its own EFI partition (a real Mac never has acer5920g-model)
THIS_LAP=$(nv_model)
[ -n "$THIS_LAP" ] && { lap_rec "$THIS_LAP" >/dev/null || more_rec "$THIS_LAP" >/dev/null || THIS_LAP=""; }
ALLOW_WHY=""
# 1529g (27 Nov, on request): the 5920G's own configs do
# not set acer5920g-model (only a laptop profile does), so on 10.11 and later the 5920G was taken for a real Mac and its
# own disk was never listed. A machine that OpenCore started is no real Mac either: its config / version variables, or
# an SMC emulator among the loaded kexts, say so.
HACK=""
if [ -n "$MODERN" ] && [ -z "$THIS_LAP" ] && [ -z "$EFI5920G_ALLOW_INTERNAL" ]; then
    this_name >/dev/null      # tvt7: THIS_KIND. A real Mac keeps a stick's variables, and OCLP brings its own and Lilu
    if [ "$THIS_KIND" = mac ]; then :
    elif [ -n "$(nvram "$NVGUID:acer5920g-config" 2>/dev/null)" ] || [ -n "$(nvram "$NVGUID:acer5920g-opencore" 2>/dev/null)" ] ||
       [ -n "$(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null)" ] ||
       kextstat 2>/dev/null | grep -q -E 'as\.vit9696\.(Lilu|VirtualSMC)|FakeSMC|as\.acer5920g\.SMC5920G'; then
        HACK=1
    fi
fi
if [ -n "$MODERN" ] && { [ -n "$THIS_LAP" ] || [ -n "$HACK" ]; } && [ -z "$EFI5920G_ALLOW_INTERNAL" ]; then
    EFI5920G_ALLOW_INTERNAL=1
    ALLOW_WHY=1
fi

# detect_laptop -> DETECTED (an id, or "" when this is not one of them / not the laptop itself): host bridge
# subsystem id and the GPU's vendor from the I/O registry (the real hardware ids, whatever SMBIOS OpenCore shows)
detect_laptop() {
    local ids hb gpu nv
    DETECTED=""
    DETECT_WHY=""
    nv=$(nv_model)          # 26 Nov: this Mac started from one of these EFIs: it says which laptop it is
    { [ -n "$nv" ] && { lap_rec "$nv" >/dev/null || more_rec "$nv" >/dev/null; }; } || nv=""
    # 2 Dec (FIX-LIST A12: the 5920G config went onto an Inspiron 1525): acer5920g-model names the EFI this Mac started
    # from, not the Mac itself, so a wrong EFI would have proposed itself again. The hardware ids now come first, and
    # the NVRAM name is kept only when it is the same board (a variant chosen by hand) or when the ids find nothing.
    # tvt6: the same board is the chipset too (8920G / 8930G share a subsystem id), a GPU that was found decides the
    # variant, and "the ids" are the firmware's own names too: one that is in no list means nothing is assumed.
    if ! command -v ioreg >/dev/null 2>&1; then
        [ -n "$nv" ] && { DETECTED=$nv; DETECT_WHY="NVRAM acer5920g-model: it started from its own EFI"; }
        return 0
    fi
    # The whole IOService plane (what collect-boot-logs saves), one record per IOPCIDevice: a node's properties are the
    # lines after its "+-o" line, up to the next "+-o" (its first child or the next node). Checked against the
    # laptop's own 10.6.8 and 10.7.5 dumps; the "ioreg -r -c IOPCIDevice" form picked the wrong model on the laptop.
    ids=$(ioreg -lw0 -p IOService 2>/dev/null | awk '
        function le(h) { return substr(h, 3, 2) substr(h, 1, 2) }
        # 1530l: field 6 = the real device id, from "compatible" (pci<vendor>,<device>, built from config space), because
        # "device-id" shows what our own EFI injects (the 5920G GPU: 0407 over the real chip) and fooled gpu_detect
        # (Apple lists "pci<subvendor>,<subsystem>" first: when the subvendor is the vendor, the second match is the device)
        function real(   s, k, t, r, n) { s = cp; n = 0
            while ((k = index(s, "\"pci" v ","))) { s = substr(s, k + 9); t = s; sub(/".*/, "", t); n++; if (n == 1 || r == "") r = t; else if (n == 2) r = t }
            if (r == "" || r !~ /^[0-9a-f]+$/) return d; while (length(r) < 4) r = "0" r; return r }
        function out() { if (pci && v != "") print v, d, sv, si, (c == "" ? "-" : c), real() }
        /\+-o / { out(); pci = ($0 ~ /<class IOPCIDevice,/); v = d = c = cp = ""; sv = si = "-"; next }
        !pci { next }
        /"vendor-id" = </ { split($0, a, "<"); v = le(a[2]) }
        /"device-id" = </ { split($0, a, "<"); d = le(a[2]) }
        /"subsystem-vendor-id" = </ { split($0, a, "<"); sv = le(a[2]) }
        /"subsystem-id" = </ { split($0, a, "<"); si = le(a[2]) }
        /"class-code" = </ { split($0, a, "<"); c = substr(a[2], 5, 2) substr(a[2], 3, 2) }
        /"compatible" = </ { cp = $0 }
        END { out() }')
    DETECT_IDS=$ids         # 2 Dec: the Wi-Fi variant is picked from them too (lap_auto_variant)
    hb=$(echo "$ids" | awk '$1 == "8086" && ($2 == "2a00" || $2 == "2a40") { print $2, $3 ":" $4; exit }')
    gpu=$(echo "$ids" | awk '$5 == "0300" && ($1 == "10de" || $1 == "1002") { print $1; exit }')
    [ -n "$gpu" ] || gpu=$(echo "$ids" | awk '$1 == "10de" || $1 == "1002" { print $1; exit }')   # any NVIDIA / ATI function
    [ -n "$gpu" ] || gpu=igpu
    DETECT_WHY="host bridge ${hb:-none}, GPU ${gpu}"
    lap_match "${hb%% *}" "${hb#* }" "$gpu"
    [ -n "$DETECTED" ] || oem_match
    if [ -n "$nv" ] && [ "$nv" != "$DETECTED" ]; then
        if [ -z "$DETECTED$(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:oem-product 2>/dev/null)" ] ||
            { [ -n "$hb" ] && [ "$(lap_f "$DETECTED" 9)" != "$gpu" ] &&
                [ "$(lap_f "$nv" 7)" = "${hb%% *}" ] && in_list "${hb#* }" "$(lap_f "$nv" 8)"; }; then
            DETECTED=$nv; DETECT_WHY="NVRAM acer5920g-model: it started from the EFI for this model ($DETECT_WHY)"
        else
            DETECT_WHY="$DETECT_WHY; it started from the EFI for $nv (not used: the hardware decides)"
        fi
    fi
    # 1529z (an Inspiron 1525 must never be taken for a 5920G): the host bridge's subsystem vendor is the board maker
    # (Acer 1025, Dell 1028, HP 103c, Toshiba 1179, Lenovo 17aa, Sony 104d, Fujitsu 10cf, ASUS 1043); a profile of
    # another maker is dropped and the picker asks instead
    local want="" got
    case "$(echo "$hb" | sed -n 's/^[^ ]* \([0-9a-f]*\):.*/\1/p')" in
        1025) want=Acer ;; 1028) want=Dell ;; 103c) want=HP ;; 1179) want=Toshiba ;; 17aa) want=Lenovo ;;
        104d) want=Sony ;; 10cf) want=Fujitsu ;; 1043) want=ASUS ;;
    esac
    if [ -n "$DETECTED" ] && [ -n "$want" ]; then
        got=$(lap_rec "$DETECTED" 2>/dev/null | cut -d'|' -f2)
        [ -n "$got" ] || got=$(awk -F '\t' -v id="$DETECTED" '$1 == id { print $5; exit }' "$MORE/models.txt" 2>/dev/null)
        case "$got" in "$want "*|"") ;; *)
            DETECT_WHY="$DETECT_WHY; $DETECTED ($got) is not a $want board (host bridge subsystem): not used"
            DETECTED="" ;;
        esac
    fi
    return 0
}

# 2 Dec (on request): a machine whose host bridge no LAPTOPS
# record lists (every MORE-LAPTOPS model, the Arrandale and later ones) is found by the firmware's own SMBIOS names,
# which OpenCore puts in NVRAM (ExposeSensitiveData 0x08: oem-vendor / oem-product / oem-board; 15 in our configs).
# The longest model name contained in vendor + product wins ("Inspiron 1525" over "Inspiron 15"); a name's extra
# models ("Dell Inspiron 1525 / 1526") count with its family word. Nothing found: DETECTED stays "".
oem_match() {
    local g=4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102 ven prod hay best="" blen=0 id nm
    ven=$(nvram "$g:oem-vendor" 2>/dev/null | cut -f2- | tr -d '\r')
    prod=$(nvram "$g:oem-product" 2>/dev/null | cut -f2- | tr -d '\r')
    [ -n "$prod" ] || return 0
    hay=$(printf '%s %s' "$ven" "$prod" | tr 'A-Z' 'a-z' | tr -cd 'a-z0-9')
    # 16 Dec sd-laptops-1: exact firmware keys first (MORE-LAPTOPS/oem-keys.txt). Lenovo's product is the machine
    # type (20L6S2KV1N), HP's board id (198F) is exact, a few firmwares use another name (GL753VD, TM1701, i1402A).
    local kid kpat kk kv brd pre kn
    brd=$(nvram "$g:oem-board" 2>/dev/null | cut -f2- | tr -d '\r' | tr 'a-z' 'A-Z')
    pre=$(printf '%s' "$prod" | cut -c1-4 | tr 'a-z' 'A-Z')
    if [ "$MORE_N" -gt 0 ] && [ -f "$MORE/oem-keys.txt" ]; then
        while IFS='|' read -r kid kpat kk kv; do
            case "$kid" in ''|'#'*) continue ;; esac
            case "$ven" in $kpat) ;; *) continue ;; esac
            kn=$(printf '%s' "$kv" | tr 'A-Z' 'a-z' | tr -cd 'a-z0-9')
            case "$kk" in
                mtm) [ "$pre" = "$kv" ] || continue ;;
                board) [ "$brd" = "$kv" ] || continue ;;
                prod) case $hay in *"$kn"*) ;; *) continue ;; esac ;;
                *) continue ;;
            esac
            DETECTED=$kid
            DETECT_WHY="$DETECT_WHY; firmware SMBIOS \"$ven $prod\" board \"$brd\" -> $kid (exact key $kk $kv)"
            return 0
        done < "$MORE/oem-keys.txt"
    fi
    while IFS='|' read -r id nm; do
        [ -n "$id" ] && [ -n "$nm" ] || continue
        local first fam p n
        first=${nm%% / *}
        fam=$(echo "$first" | awk '{ print $2 }')
        for p in "${first#* }" $(echo "$nm" | awk -F ' / ' '{ for (i = 2; i <= NF; i++) print $i }' | sed "s/^/$fam /" | tr ' ' '_'); do
            n=$(echo "$p" | tr '_' ' ' | tr 'A-Z' 'a-z' | tr -cd 'a-z0-9')
            [ ${#n} -ge 5 ] || continue
            case $hay in *"$n"*) [ ${#n} -gt "$blen" ] && { best=$id; blen=${#n}; } ;; esac
        done
    done <<EOF
$(for r in "${LAPTOPS[@]}"; do echo "$r" | cut -d'|' -f1,2; done
  [ "$MORE_N" -gt 0 ] && awk -F '\t' '{ print $1 "|" $5 }' "$MORE/models.txt")
EOF
    DETECT_WHY="$DETECT_WHY; firmware SMBIOS \"$ven $prod\""
    [ -n "$best" ] && { DETECTED=$best; DETECT_WHY="$DETECT_WHY -> $best"; }
    return 0
}

lap_match() {        # lap_match hostbridge-device subsystem gpu-vendor -> DETECTED: the variant with that GPU vendor, else
    local r f id first=""            # the board's first one (its X3100 properties ride along with the discrete variant)
    DETECTED=""
    [ -n "$1" ] && [ -n "$2" ] || return 0
    for r in "${LAPTOPS[@]}"; do
        id=${r%%|*}
        f=$(echo "$r" | cut -d'|' -f7)
        [ "$f" = "$1" ] || continue
        in_list "$2" "$(echo "$r" | cut -d'|' -f8)" || continue
        [ -n "$first" ] || first=$id
        if [ "$(echo "$r" | cut -d'|' -f9)" = "$3" ]; then DETECTED=$id; return 0; fi
    done
    DETECTED=$first
    return 0
}

choose_laptop() {    # LAPTOP (+ MOREID); EFI5920G_PRESET_LAPTOP answers it. 26 Nov: Maker > era > model
    local tab sub r mk era id src def i n lvl=1 dm="" de="" di="" here="" one=""
    local -a opts keys
    MOREID=""
    if [ -n "$EFI5920G_PRESET_LAPTOP" ]; then
        if lap_rec "$EFI5920G_PRESET_LAPTOP" >/dev/null; then LAPTOP=$EFI5920G_PRESET_LAPTOP; return 0; fi
        if more_rec "$EFI5920G_PRESET_LAPTOP" >/dev/null; then LAPTOP=$EFI5920G_PRESET_LAPTOP; MOREID=$LAPTOP; return 0; fi
        echo "There is no laptop \"$EFI5920G_PRESET_LAPTOP\" in this package (LAPTOPS/models.txt, MORE-LAPTOPS/models.txt). Pick the laptop again, or get a newer package."
        return 1
    fi
    if [ -z "$DETECT_DONE" ]; then
        detect_laptop
        DETECT_DONE=1
        [ -n "$DETECT_WHY" ] && log "laptop detection: ${DETECTED:-none} ($DETECT_WHY)"
    fi
    tab=$(lap_table)
    # 1529z: nothing detected = nothing assumed (it was the 5920G): said, and the picker starts at the top
    r=""; [ -n "$DETECTED" ] && r=$(echo "$tab" | awk -F '\t' -v id="$DETECTED" '$6 == id { print; exit }')
    [ -n "$DETECTED" ] || { echo; echo "$THIS was not identified (${DETECT_WHY:-no hardware ids}): pick the laptop below; nothing is assumed."; }
    dm=$(echo "$r" | cut -f1); de=$(echo "$r" | cut -f4); di=$(echo "$r" | cut -f6)
    if [ -n "$DETECTED" ]; then
        here="   ($this)"
        echo
        echo "$THIS: $(echo "$r" | cut -f5) ($DETECT_WHY)"
    fi
    while :; do
        opts=(); keys=(); def=1; i=0
        case $lvl in
        1)  # makers: how many models, from which era to which
            while IFS= read -r r; do
                [ -n "$r" ] || continue
                i=$((i + 1))
                sub=$(echo "$tab" | awk -F '\t' -v m="$r" '$1 == m')
                n=$(echo "$sub" | grep -c .)
                era=$(echo "$sub" | awk -F '\t' 'NR == 1 { a = $4 } { b = $4; y = y == "" || $3 < y ? $3 : y; z = $3 > z ? $3 : z }
                    END { printf "%s%s, %s", a, (b != a ? " to " b : ""), (z != y ? y " - " z : y) }')
                keys[${#keys[@]}]=$r
                if [ "$r" = "$dm" ]; then opts[${#opts[@]}]="$r$here|$n models: $era"; def=$i
                elif [ "$n" = 1 ]; then opts[${#opts[@]}]="$r|1 model: $era"
                else opts[${#opts[@]}]="$r|$n models: $era"; fi
            done <<EOF
$(echo "$tab" | cut -f1 | uniq)
EOF
            pick "Which laptop is this EFI for? The maker:" "$def" "${opts[@]}"
            [ "$PICK" = 0 ] && return 1
            mk=${keys[$((PICK - 1))]}
            lvl=2 ;;
        2)  # eras of that maker (skipped when it has one)
            while IFS= read -r r; do
                [ -n "$r" ] || continue
                i=$((i + 1))
                n=$(echo "$tab" | awk -F '\t' -v m="$mk" -v e="$r" '$1 == m && $4 == e { n++; y = y == "" || $3 < y ? $3 : y; z = $3 > z ? $3 : z }
                    END { printf "%d model%s, %s", n, (n == 1 ? "" : "s"), (z != y ? y " - " z : y) }')
                keys[${#keys[@]}]=$r
                if [ "$mk" = "$dm" ] && [ "$r" = "$de" ]; then opts[${#opts[@]}]="$r$here|$n"; def=$i
                else opts[${#opts[@]}]="$r|$n"; fi
            done <<EOF
$(echo "$tab" | awk -F '\t' -v m="$mk" '$1 == m { print $4 }' | uniq)
EOF
            if [ "${#keys[@]}" = 1 ]; then era=${keys[0]}; one=1; lvl=3; continue; fi
            one=""
            pick "$mk: which era (the processor generation)?" "$def" "${opts[@]}"
            if [ "$PICK" = 0 ]; then lvl=1; continue; fi
            era=${keys[$((PICK - 1))]}
            lvl=3 ;;
        3)  # the models
            while IFS= read -r r; do
                [ -n "$r" ] || continue
                i=$((i + 1))
                id=$(echo "$r" | cut -f6)
                keys[${#keys[@]}]="$id $(echo "$r" | cut -f7)"
                if [ "$id" = "$di" ]; then opts[${#opts[@]}]="$(echo "$r" | cut -f5)$here|$(echo "$r" | cut -f8)"; def=$i
                else opts[${#opts[@]}]="$(echo "$r" | cut -f5)|$(echo "$r" | cut -f8)"; fi
            done <<EOF
$(echo "$tab" | awk -F '\t' -v m="$mk" -v e="$era" '$1 == m && $4 == e')
EOF
            pick "$mk, $era: which model?" "$def" "${opts[@]}"
            if [ "$PICK" = 0 ]; then if [ -n "$one" ]; then lvl=1; else lvl=2; fi; continue; fi
            r=${keys[$((PICK - 1))]}
            LAPTOP=${r%% *}; src=${r#* }
            break ;;
        esac
    done
    if [ "$src" = M ]; then
        MOREID=$LAPTOP
        echo "  $(lap_name): its ready EFI (MORE-LAPTOPS/$(more_f "$MOREID" 3)/$MOREID, OpenCore $(more_oc "$MOREID"), $(more_f "$MOREID" 6)) is"
        echo "  installed as it is. Untested by us on that model: keep a working way to boot until it has started once."
    elif [ "$LAPTOP" != a5920g ]; then
        echo "  $(lap_name): its own configs (LAPTOPS/$LAPTOP) are installed with the tree. Untested on that model:"
        echo "  keep a working way to boot (another EFI, an installer stick) until it has started once."
    fi
    return 0
}

# 26 Nov: a MORE-LAPTOPS model. Its whole EFI is put together from the pool in /tmp (assemble-efi.sh checks every file's
# SHA-1) and then installed like a tree: TS = that folder, CFG = its config.plist. $1 = quick | custom | preset.
# 16 Dec firstboot (tools/hplenovo/firstboot_more.py): the ready EFIs ship rootless (SIP 0) and keep the model's own
# SIP value as #acer5920g-csr-oclp. Installing on that laptop itself when a system on it is already root-patched by
# OpenCore Legacy Patcher: that value (else OCLP's 03080000) and Secure Boot off, so the patched system still starts.
more_rootpatched() {   # more_rootpatched plist
    local cfg="$1" v f="" t
    [ -n "$THIS_LAP" ] && [ "$THIS_LAP" = "$MOREID" ] || return 0
    for v in / /Volumes/*; do
        [ -f "$v/System/Library/CoreServices/OpenCore-Legacy-Patcher.plist" ] && { f=$v; break; }
    done
    [ -n "$f" ] || return 0
    pb "Delete :NVRAM:Add:$NVGUID:csr-active-config" "$cfg"
    if ! pb "Copy :NVRAM:Add:$NVGUID:#acer5920g-csr-oclp :NVRAM:Add:$NVGUID:csr-active-config" "$cfg"; then
        t=${RUNTMP:-/tmp}/5920g-csr.$$
        printf '\003\010\000\000' > "$t" && pb "Import :NVRAM:Add:$NVGUID:csr-active-config $t" "$cfg"
        rm -f "$t"
    fi
    pb "Set :Misc:Security:SecureBootModel Disabled" "$cfg"
    # rev1 nvdel: listed in Delete too, or OpenCore keeps the SIP value already in NVRAM
    pbget ":NVRAM:Delete:$NVGUID" "$cfg" | grep -q '^ *csr-active-config$' \
        || { pb "Print :NVRAM:Delete:$NVGUID" "$cfg" || pb "Add :NVRAM:Delete:$NVGUID array" "$cfg"; pb "Add :NVRAM:Delete:$NVGUID: string csr-active-config" "$cfg"; }
    echo "  $f has OpenCore Legacy Patcher's root patches: SIP stays relaxed and Secure Boot off, so it keeps starting."
}

more_install() {
    local out
    [ -n "$MORE_TMP" ] && rm -rf "$MORE_TMP"
    MORE_TMP="${RUNTMP:-/tmp}/5920g-more.$$"
    prog 15 "Putting the $(lap_name) EFI together…"
    echo
    echo "Putting the $(lap_name) EFI together from MORE-LAPTOPS…"
    # 16 Dec sd-laptops-2: a laptop with a DEBUG twin (manifest-debug.txt): Debug = DEBUG OpenCore, drivers and kexts
    local mb=release
    if [ -f "$MORE/$(more_f "$MOREID" 3)/$MOREID/manifest-debug.txt" ]; then
        if [ "$EFI5920G_PRESET_BUILD" = debug ]; then
            mb=debug
        elif [ -z "$EFI5920G_PRESET_BUILD" ] && [ "$1" = custom ]; then
            pick "Logging: which build of the $(lap_name) EFI?" 2 \
                "Debug|DEBUG OpenCore, drivers and kexts, a log file on the EFI partition every boot, verbose start: for troubleshooting" \
                "Release|No log files and no debug text, quiet start: for everyday use"
            case $PICK in
                0) return 1 ;;
                1) mb=debug ;;
            esac
        fi
    fi
    if ! out=$(bash "$MORE/assemble-efi.sh" "$MOREID" "$MORE_TMP" "$mb" 2>&1); then
        echo "$out"
        echo "The $(lap_name) EFI could not be put together (the reason is above). Nothing was written. Copy the whole package again from its disk image or zip, then try again."
        return 1
    fi
    echo "  $out (every file checked)"
    TS=$MORE_TMP
    CFG="$MORE_TMP/EFI/OC/config.plist"
    CFGI=$CFG
    LAPOWN=1
    CFGNAME="MORE-LAPTOPS/$(more_f "$MOREID" 3)/$MOREID: $(cfginfo "$CFG")"
    TREENAME="the $(lap_name) EFI (OpenCore $(more_oc "$MOREID"), $(more_f "$MOREID" 6))"
    # 1530e devopts-2: the picked (or found) Wi-Fi / Bluetooth cards into the put-together config, then the kexts
    # only the other options use leave the folder; what is installed and checked is this folder
    devices_switch "$CFG" || return 1
    more_rootpatched "$CFG"
    more_trim "$MORE_TMP"
    more_os_kexts "$MORE_TMP"
    BUILD=release
    BUILDNAME="Release (built for that laptop: no logging, quiet boot)"
    [ "$mb" = debug ] && BUILDNAME="Debug (built for that laptop: DEBUG OpenCore and kexts, log file every boot, verbose)"
    BOOTMODE=none
    # 30 Dec a5750g-efi-1: "bootcode bios" in its BUILD-NOTES = a laptop whose BIOS may not start EFI/BOOT/BOOTx64.efi (the
    # 5750G's InsydeH2O offers UEFI start only when it is unlocked): OpenDuet and the boot sectors go on as well. Its config
    # starts both ways. lbdir finds the files here.
    local lb=$ORIGSRC/RELEASE/LEGACY-BOOT bios=""
    [ -f "$lb/boot" ] || lb=$ORIGSRC/LEGACY-BOOT
    if [ "$(more_note "$MOREID" bootcode)" = bios ] && [ -f "$lb/boot" ]; then
        cp -R "$lb" "$MORE_TMP/LEGACY-BOOT" || { echo "The start-up files for $(lap_name) could not be copied to $MORE_TMP (is this disk full?). Nothing was written."; return 1; }
        bios=1
    fi
    case $1 in
        custom)
            choose_mode   || return 1
            choose_backup || return 1
            [ -z "$bios" ] || choose_boot || return 1 ;;
        *)
            MODE=replace
            BACKUP=none
            [ -n "$HAVE_EFI" ] && BACKUP=home
            if [ -n "$bios" ]; then
                BOOTMODE='file'
                if [ "$EFI5920G_PRESET_BOOT" = full ]; then
                    boot_full_ok && BOOTMODE=full
                elif [ "$1" = quick ] && [ -z "$HAVE_BOOT" ]; then
                    echo
                    echo "$P has no OpenDuet boot file yet: an older BIOS can only start OpenCore from it with the boot code."
                    if yesno "Install the boot code as well (MBR of $WHOLE and boot sector of $P; the old ones are saved)?" MORE_BOOT_CODE; then
                        boot_full_ok && BOOTMODE=full
                    fi
                fi
            fi ;;
    esac
    confirm_and_run
}

# ---------------------------------------------------------------- the profile: an edited copy of the config (CFGI)
pb()    { "$PB" -c "$1" "$2" >/dev/null 2>&1; }
pbget() { "$PB" -c "Print $1" "$2" 2>/dev/null; }
pbn()   { local n=0; while "$PB" -c "Print :$1:$n" "$2" >/dev/null 2>&1; do n=$((n + 1)); done; echo $n; }   # entries of an array
pbset() { pb "Set $1 $3" "$2" || pb "Add $1 $4 $3" "$2"; }                                                  # pbset path file value type
in_list() { case " $2 " in *" $1 "*) return 0 ;; esac; return 1; }

# what is 5920G-only: kexts (BundlePath prefixes), ACPI patches kept (Comment prefixes), ACPI tables kept
OV_KEXT_OFF_ALL="SMC5920G.kext AspireDeviceNames.kext BCM5722D AppleBCM5787MEthernet.kext VoodooHDA-5920G AppleALC-5920G.kext Mic5920G PLimitSync-Leopard.kext VoodooPS2-10.5-5920G.kext"
OV_KEXT_OFF_MV="ICH8M-AHCI-106.kext ATAPortInjector.kext AppleLPC-ICH8M.kext AppleSMBus-ICH8M.kext VoodooSDHC VoodooSDHC-5920G.kext IOSDHCIBlockDevice"
OV_ACPI_KEEP="SSDT-XOSI.aml"

lap_cfg() {          # LAPCFG = the LAPTOPS config that stands for $CFG on $LAPTOP ("" = none); LAPNOTE = what was swapped
    local tf b d alt
    LAPCFG=""; LAPNOTE=""; LAPINST=""
    case $CFG in "$ORIGSRC"/LAPTOPS/*) LAPCFG=$CFG; return 0 ;; esac
    tf=EFI
    [ "$TS" != "$SRC" ] && tf=${TS##*/}
    b=${CFG##*/}
    case $CFG in
        */alt-configs/by-os/*)               # per-release configs: the laptop's universal one for the same kind
            case $b in
                *-mbp51-installed.plist) b=config-mbp51.plist ;;
                *-mbp31-installed.plist) b=config-mbp31.plist ;;
                *-mbp31-installer.plist) b=config-mbp31-installer.plist ;;
                *-mbp51-installer.plist) b=config-mbp51-installer.plist ;;
                *-installed.plist)       b=config.plist ;;
                *-installer.plist)       b=config-installer.plist ;;
            esac
            LAPNOTE="the laptop's config for every release of this tree (there is no per-release one for it)" ;;
    esac
    d="$ORIGSRC/LAPTOPS/$LAPTOP/$tf"
    [ -d "$d" ] || return 0
    if [ -f "$d/$b" ]; then LAPCFG="$d/$b"; return 0; fi
    alt=""
    case $b in
        config-mbp31*) alt=config${b#config-mbp31}; EFI5920G_PRESET_MODEL=${EFI5920G_PRESET_MODEL:-mbp31} ;;   # 16 Dec: mac_apply sets 3,1
        config-mbp51*) alt=config${b#config-mbp51} ;;       # config-mbp51-installer.plist -> config-installer.plist
        config*)       alt=config-mbp51${b#config} ;;       # config-installer.plist -> config-mbp51-installer.plist
    esac
    if [ -n "$alt" ] && [ -f "$d/$alt" ]; then
        LAPCFG="$d/$alt"
        case $LAPTOP in a8730g|a8730g-ati) m51n=MacBookPro5,2 ;; *) m51n=MacBookPro5,1 ;; esac     # a8730g-m52
        if [ "$(lap_f "$LAPTOP" 4)" = 51 ]; then LAPNOTE="$m51n: $(lap_name) is a Montevina laptop"
        else LAPNOTE="MacBookPro4,1: $(lap_name) is a Santa Rosa laptop"; fi
    fi
    # coverage-1 (31 Dec): 10.12 - 26 has one config per laptop, for installed system and installer. The tree has its own
    # installer configs since 1529k, no laptop has one, so a stick got the 5920G's config with a generic profile.
    if [ -z "$LAPCFG" ] && [ "$tf" = SIERRA-TAHOE ]; then
        case $b in config-installer.plist|config-mbp51-installer.plist|config-mbp31-installer.plist)
            for alt in config-mbp51.plist config.plist; do
                [ -f "$d/$alt" ] || continue
                LAPCFG="$d/$alt"; LAPINST=1; LAPNOTE="also starts the installer"
                break
            done ;;
        esac
    fi
    return 0
}

lap_inst() {         # lap_inst plist: what the 10.12 - 26 installer configs change (build-unified.py, st_installer)
    local i=0 n v ba
    n=$(pbn Kernel:Add "$1")
    while [ $i -lt $n ]; do
        v=$(pbget ":Kernel:Add:$i:BundlePath" "$1")
        [ "$v" = ACPIBacklight.kext ] && pb "Set :Kernel:Add:$i:Enabled false" "$1"
        i=$((i + 1))
    done
    ba=$(pbget ":NVRAM:Add:$NVGUID:boot-args" "$1")
    case " $ba " in *" smc5920g-cool="*) ;; *) pb "Set :NVRAM:Add:$NVGUID:boot-args '$ba smc5920g-cool=88'" "$1" ;; esac
    pbget ":NVRAM:Add:$NVGUID:boot-args" "$1" | grep -q smc5920g-cool=
}

release_quiet() {    # release_quiet plist: the RELEASE form of a Debug config (what build-unified.py's release_cfg does)
    local ba a nb=""
    pb "Set :Misc:Debug:AppleDebug false" "$1"
    pb "Set :Misc:Debug:ApplePanic false" "$1"
    pb "Set :Misc:Debug:Target 0" "$1"
    pb "Set :Misc:Debug:DisplayLevel 0" "$1"
    pb "Set :Misc:Debug:SysReport false" "$1"
    ba=$(pbget ":NVRAM:Add:$NVGUID:boot-args" "$1")
    for a in $ba; do
        case $a in -v|keepsyms=*|debug=*|msgbuf=*|io=*|-liludbg*|-vsmcdbg*) ;; *) nb="$nb $a" ;; esac
    done
    pb "Set :NVRAM:Add:$NVGUID:boot-args '${nb# }'" "$1"
    pb "Set :NVRAM:Add:$NVGUID:acer5920g-opencore '1.0.9 RELEASE'" "$1"
    # rootpatch1 (17 Dec): the DEBUG twins (SMC5920G-dbg, RestrictEvents-jsc-dbg, ...) become their RELEASE kexts, which sit
    # beside them in the same Kexts folder (LAPTOPS configs have no RELEASE overlay, so this is their only Release step)
    local i=0 n bp
    n=$(pbn Kernel:Add "$1")
    while [ $i -lt $n ]; do
        bp=$(pbget ":Kernel:Add:$i:BundlePath" "$1")
        case "$bp" in *-dbg.kext) pb "Set :Kernel:Add:$i:BundlePath ${bp%-dbg.kext}.kext" "$1" ;; esac
        i=$((i + 1))
    done
    [ "$(pbget ":Misc:Debug:Target" "$1")" = 0 ] && [ "$(pbget ":NVRAM:Add:$NVGUID:boot-args" "$1")" = "${nb# }" ]
}

# 1530e devopts (10 Dec, on request, for this installer and USB Installer Maker): LAPTOPS/devices.txt lists each laptop's device slots
# (Wi-Fi, Bluetooth, Ethernet, mobile broadband, TV tuner, processor) and their options; the configs carry every
# option's entries (tools/devopts/devopts.py) and LAPTOPS/devopt.awk switches the copy that is installed. Nothing is
# built here. EFI5920G_PRESET_DEVICES="wifi=bcm4311 bt=none" picks; unset (or "detect") on the laptop itself = the
# cards found in it; "standard" = the config as it is (drivers for any card).
# 1530e devopts-2: the ready EFIs (MORE-LAPTOPS) have their own list, MORE-LAPTOPS/devices.txt (Wi-Fi and Bluetooth:
# Intel / Broadcom / none), with ids like "8086:*@0280" (any Intel device of PCI class 0280) and "8087:*" (any USB
# device of that vendor). dev_tab id = the list that has that laptop; dev_awk = devopt.awk, from either folder.
dev_tab() {
    if [ -f "$MORE/devices.txt" ] && awk -F '\t' -v id="$1" '$1 == id { f = 1; exit } END { exit !f }' "$MORE/devices.txt"; then
        echo "$MORE/devices.txt"
    else
        echo "$ORIGSRC/LAPTOPS/devices.txt"
    fi
}
dev_awk() { if [ -f "$ORIGSRC/LAPTOPS/devopt.awk" ]; then echo "$ORIGSRC/LAPTOPS/devopt.awk"; else echo "$MORE/devopt.awk"; fi; }
dev_chk() { echo "${1%/*}/devcheck.awk"; }   # devopts-5g: the check that sits beside that devopt.awk
# hpx1 (10 Dec): a model that ships one AirportItlwm-<OS>.kext per macOS keeps only the builds for the macOS versions on
# the disks this Mac sees (every mounted system or installer, and the running one); the other builds and their Kernel >
# Add entries leave the put-together EFI (the HP x360's ESP is 209.7 MB; all builds are 191 MB)
more_os_kexts() {    # more_os_kexts folder
    local cfg="$1/EFI/OC/config.plist" ds="$DARWIN" v m n i bp mn mx keep d drop=0
    for v in /System/Library/CoreServices/SystemVersion.plist /Volumes/*/System/Library/CoreServices/SystemVersion.plist; do
        [ -f "$v" ] || continue
        m=$(pbget :ProductVersion "$v"); n=${m%%.*}; m=${m#*.}; m=${m%%.*}
        case "$n" in 10) d=$((m + 4)) ;; 1[1-5]) d=$((n + 9)) ;; 2[6-9]) d=$((n - 1)) ;; *) continue ;; esac
        in_list "$d" "$ds" || ds="$ds $d"
    done
    i=$(( $(pbn Kernel:Add "$cfg") - 1 ))
    while [ $i -ge 0 ]; do
        bp=$(pbget ":Kernel:Add:$i:BundlePath" "$cfg")
        case "$bp" in AirportItlwm-*.kext)
            mn=$(pbget ":Kernel:Add:$i:MinKernel" "$cfg"); mn=${mn%%.*}
            mx=$(pbget ":Kernel:Add:$i:MaxKernel" "$cfg"); mx=${mx%%.*}
            keep=""
            for d in $ds; do [ "$d" -ge "${mn:-0}" ] && [ "$d" -le "${mx:-99}" ] && keep=1; done
            if [ -z "$keep" ]; then pb "Delete :Kernel:Add:$i" "$cfg"; rm -rf "$1/EFI/OC/Kexts/$bp"; drop=$((drop + 1)); fi ;;
        esac
        i=$((i - 1))
    done
    [ $drop -gt 0 ] && echo "  Wi-Fi: kept the AirportItlwm builds for Darwin $ds (macOS versions found); $drop others left out."
    return 0
}
more_trim() {        # more_trim folder: from the EFI put together there, the kexts only other device options use
    local cfg="$1/EFI/OC/config.plist" b
    grep -q 'acer5920g-devices' "$cfg" 2>/dev/null || return 0
    # plistlib sorted form: BundlePath, Comment, Enabled in that order inside each Kernel Add entry
    LC_ALL=C awk '
        /<key>BundlePath<\/key>/ { getline; s = $0; sub(/^[^>]*>/, "", s); sub(/<.*$/, "", s); sub(/\/.*$/, "", s); bp = s; tag = 0; next }
        /<key>Comment<\/key>/ { getline; tag = ($0 ~ / \[opt [a-z0-9]+=[a-z0-9,.-]+\]<\/string>/); next }
        /<key>Enabled<\/key>/ { getline; if (bp != "") { if ($0 ~ /<true\/>/) on[bp] = 1; else if (tag) off[bp] = 1 } bp = ""; next }
        END { for (b in off) if (!(b in on)) print b }' "$cfg" | while IFS= read -r b; do
        case $b in *.kext) ;; *) continue ;; esac
        case $b in */*|.*) continue ;; esac
        [ -d "$1/EFI/OC/Kexts/$b" ] && rm -rf "$1/EFI/OC/Kexts/$b"
    done
    return 0
}
# devopts-8730 (23 Dec): Intel Wi-Fi and some Bluetooth drivers for the Aspire 8730G are in the package once, in the
# MORE-LAPTOPS pool. LAPTOPS/pool-kexts.txt names the MORE-LAPTOPS model whose manifest.txt lists a kext's files, so the
# files are the very ones that model gets. pool_trim: only the AirportItlwm builds for the macOS versions found stay on
# (all ten are 160 MB). pool_refs: every pool file is checked before anything is written; copy_xrefs copies them.
pool_man() {         # pool_man A.kext -> that manifest.txt; 1 = not a pool kext, 2 = the pool is not in this package
    local m
    m=$(awk -F '\t' -v k="$1" '$1 == k { print $2; exit }' "$ORIGSRC/LAPTOPS/pool-kexts.txt" 2>/dev/null)
    [ -n "$m" ] || return 1
    [ -f "$MORE/$m/manifest.txt" ] || return 2
    echo "$MORE/$m/manifest.txt"
}
pool_rows() {        # pool_rows A.kext -> "sha1 size Kexts/A.kext/..." for each of its files
    local m
    m=$(pool_man "$1") || return $?
    awk -v p="OC/Kexts/$1/" '{ r = $0; sub(/^[^ ]+ [^ ]+ /, "", r); if (index(r, p) == 1) print $1, $2, substr(r, 4) }' "$m"
}
pool_same() {        # pool_same A.kext: the one on $MP is the pool's (its Info.plist)
    local h s r
    while read -r h s r; do
        [ "$r" = "Kexts/$1/Contents/Info.plist" ] && cmp -s "$MORE/pool/${h:0:2}/$h" "$MP/EFI/OC/$r" && return 0
    done <<EOF
$(pool_rows "$1")
EOF
    return 1
}
pool_sha1() {
    if command -v openssl >/dev/null 2>&1; then openssl dgst -sha1 "$1" 2>/dev/null | sed 's/^.* //'
    else shasum -a 1 "$1" 2>/dev/null | cut -d ' ' -f 1; fi
}
pool_trim() {        # pool_trim config-copy: AirportItlwm entries for macOS versions this Mac does not see go off
    local cfg="$1" ds="$DARWIN" v m n i w bp mn mx d keep on="" off="" kept=""
    [ -z "$MOREID" ] || return 0
    for bp in $(cfg_kexts "$cfg"); do
        pool_man "$bp" >/dev/null
        [ $? != 2 ] || off="$off $bp"
    done
    if [ -n "$off" ]; then                               # the Rescue package has no MORE-LAPTOPS
        case ${EFI5920G_PRESET_DEVICES:-detect} in detect) ;; *)
            echo "  The driver for a card you picked is not in this package (MORE-LAPTOPS is missing), so nothing was installed. Use the full EFI-5920G-READY package."; return 1 ;; esac
        i=$(( $(pbn Kernel:Add "$cfg") - 1 ))
        while [ $i -ge 0 ]; do
            bp=$(pbget ":Kernel:Add:$i:BundlePath" "$cfg")
            if in_list "$bp" "$off"; then pb "Set :Kernel:Add:$i:Enabled false" "$cfg" || return 1; fi
            i=$((i - 1))
        done
        echo "  Not in this package, so left out: the driver for the Intel or Bluetooth card found here. The full EFI-5920G-READY package has it."
        return 0
    fi
    cfg_kexts "$cfg" | grep -q '^AirportItlwm-' || return 0
    # devopts-8730b: this machine's disks count only when the EFI is for this machine and not an installer; otherwise
    # the chosen release's versions stay (each entry has its own Darwin range)
    case "${DETECTED:+$DETECTED=}$LAPTOP/${CFG##*/}" in
        *installer*) w="the installer's macOS release" ;;
        "$LAPTOP=$LAPTOP/"*) w="" ;;
        *) w="the chosen macOS release (this EFI is for another computer)" ;;
    esac
    if [ -n "$w" ]; then
        case ${EFI5920G_PRESET_REL:-any} in 12-15) ds="16 17 18 19" ;; 11-26) ds="20 21 22 23 24 25" ;; *) ds="17 18 19 20 21 22 23 24 25" ;; esac
    else
    for v in /System/Library/CoreServices/SystemVersion.plist /Volumes/*/System/Library/CoreServices/SystemVersion.plist; do
        [ -f "$v" ] || continue
        m=$(pbget :ProductVersion "$v"); n=${m%%.*}; m=${m#*.}; m=${m%%.*}
        case "$n" in 10) d=$((m + 4)) ;; 1[1-5]) d=$((n + 9)) ;; 2[6-9]) d=$((n - 1)) ;; *) continue ;; esac
        in_list "$d" "$ds" || ds="$ds $d"
    done; fi
    i=$(( $(pbn Kernel:Add "$cfg") - 1 ))
    while [ $i -ge 0 ]; do
        bp=$(pbget ":Kernel:Add:$i:BundlePath" "$cfg")
        case "$bp" in AirportItlwm-*.kext)
            mn=$(pbget ":Kernel:Add:$i:MinKernel" "$cfg"); mn=${mn%%.*}
            mx=$(pbget ":Kernel:Add:$i:MaxKernel" "$cfg"); mx=${mx%%.*}
            keep=""
            for d in $ds; do [ "$d" -ge "${mn:-0}" ] && [ "$d" -le "${mx:-99}" ] && keep=1; done
            if [ -n "$keep" ]; then on="$on $i"; m=${bp#AirportItlwm-}; kept="${m%.kext}${kept:+, $kept}"; else off="$off $i"; fi ;;
        esac
        i=$((i - 1))
    done
    if [ -z "$on" ]; then
        echo "  Intel Wi-Fi: no macOS 10.13 or later was found on the disks here, so the driver for every version is copied."
        return 0
    fi
    for i in $off; do
        pb "Set :Kernel:Add:$i:Enabled false" "$cfg" && [ "$(pbget ":Kernel:Add:$i:Enabled" "$cfg")" = false ] ||
            { echo "The Intel Wi-Fi drivers could not be set in the copy of the config: /tmp may be full. Nothing was installed. Free some space, then try again."; return 1; }
    done
    if [ -n "$w" ]; then echo "  Intel Wi-Fi: the drivers for $w ($kept)."
    else echo "  Intel Wi-Fi: the driver for the macOS versions found here ($kept). After adding another macOS version, run this again."; fi
    return 0
}
pool_need() {        # pool_need config A.kext: the Info.plist and the program of each enabled entry of it, "Kexts/A.kext/..."
    LC_ALL=C awk -v w="$2" '
        function val(s) { sub(/^[ \t]*<[a-z]+>/, "", s); sub(/<\/[a-z]+>[ \t]*$/, "", s); return s }
        /^[ \t]*<dict>/ { bp = ""; en = 0; ex = ""; pl = ""; k = ""; next }
        /^[ \t]*<\/dict>/ { t = bp; sub(/\/.*$/, "", t)
            if (en && t == w) { if (pl != "") print "Kexts/" bp "/" pl; if (ex != "") print "Kexts/" bp "/" ex }
            bp = ""; next }
        /^[ \t]*<key>/ { k = val($0); next }
        k == "BundlePath" { bp = val($0) }
        k == "Enabled" { en = ($0 ~ /<true\/>/) }
        k == "ExecutablePath" && /<string>/ { ex = val($0) }
        k == "PlistPath" && /<string>/ { pl = val($0) }
        { k = "" }' "$1" 2>/dev/null
}
pool_whole() {       # pool_whole "files of pool_need": all of them are on $MP
    local r
    [ -n "$1" ] || return 1
    while read -r r; do [ -s "$MP/EFI/OC/$r" ] || return 1; done <<EOF
$1
EOF
    return 0
}
pool_hint() {        # after "not enough room"
    case "$XREFS" in *"|Kexts/AirportItlwm-"*) echo "The Intel Wi-Fi drivers take 16 MB for each macOS version. A narrower choice of macOS versions needs less room." ;; esac
}
pool_refs() {        # pool_refs config: its pool kexts, each file checked, into XREFS; 1 = the package copy is damaged
    local k h s r o p m rows need
    [ -z "$MOREID" ] && [ -f "$ORIGSRC/LAPTOPS/pool-kexts.txt" ] || return 0
    for k in $(cfg_kexts "$1"); do
        pool_man "$k" >/dev/null
        m=$?
        [ $m = 1 ] && continue
        need=$(pool_need "$1" "$k")
        # devopts-8730b: a kept config whose kext is whole on the disk: it stays, except that an Update renews the 8730G's
        # (only that laptop got it from this package) when the package has it
        if [ "$CFG" = KEEP ] && [ "$MODE" != replace ] && pool_whole "$need"; then
            case "$m/$LAPTOP" in 0/a8730g|0/a8730g-ati) ;; *) continue ;; esac
        fi
        if [ $m = 2 ]; then
            echo
            echo "$k, which $CFGNAME needs, is not in this package (MORE-LAPTOPS is missing), so nothing was changed. Use the full EFI-5920G-READY package."
            log "pool_refs: no MORE-LAPTOPS in the package for $k"
            return 1
        fi
        o="$MP/EFI/OC/Kexts/$k"
        rows=$(pool_rows "$k")
        case "$rows
" in *" Kexts/$k/Contents/Info.plist
"*) ;; *) rows="" ;; esac
        while read -r r; do                              # a manifest cut short: the row of the program must be there, whole
            [ -n "$r" ] || continue
            case "$rows
" in *" $r
"*) ;; *) rows="" ;; esac
        done <<EOF
$need
EOF
        while [ -n "$rows" ] && read -r h s r; do
            p="$MORE/pool/${h:0:2}/$h"
            if [ ! -f "$p" ] || [ "$(fsize "$p")" != "$s" ] || [ "$(pool_sha1 "$p")" != "$h" ]; then rows=""; break; fi
        done <<EOF
$rows
EOF
        if [ -z "$rows" ]; then
            echo
            echo "This copy of the package is incomplete or damaged: $k ($CFGNAME needs it) is missing from MORE-LAPTOPS/pool or has changed."
            echo "Copy the whole package again from its disk image or zip into a new folder and run the installer from there. Nothing was changed."
            log "pool_refs: $k is missing or damaged in $MORE"
            return 1
        fi
        if [ "$MODE" = config ] && [ -f "$o/Contents/Info.plist" ] && [ -s "$o/Contents/Info.plist" ] && ! pool_same "$k" &&
           ! cut_off "$(echo "$rows" | awk -v q="Kexts/$k/Contents/Info.plist" -v d="$MORE/pool" '{ if ($3 == q) print d "/" substr($1, 1, 2) "/" $1 }')" "$o/Contents/Info.plist"; then
            continue                                      # another version of it: it stays, as for every other kext
        fi
        while read -r h s r; do
            p="$MORE/pool/${h:0:2}/$h"
            [ "$MODE" = config ] && cmp -s "$p" "$MP/EFI/OC/$r" && continue
            XREFS="$XREFS${XREFS:+
}$p|$r"
        done <<EOF
$rows
EOF
    done
    return 0
}
dev_shows() {        # dev_shows id [config]: "slot opt vvvv:dddd" for every id our own EFI makes a card show as (an option's
                     # "#opt" DeviceProperties with compatible pciVVVV,DDDD: ar9565 shows as 168c:0030, the BCM43225 as 14e4:4353)
    local c=$2
    [ -f "$c" ] || c=${CFGI:-$CFG}
    [ -f "$c" ] || { if [ "$1" = a5920g ]; then c="$ORIGSRC/EFI/OC/config.plist"; else
        for c in "$ORIGSRC/LAPTOPS/$1"/*/config*.plist "$MORE/$1/config.plist"; do [ -f "$c" ] && break; done; fi; }
    [ -f "$c" ] || return 0
    awk '/<key>#opt [a-z0-9]+=[^ <]+ / { k = $0; sub(/.*<key>#opt /, "", k); sub(/ .*/, "", k); want = 0; next }
         k != "" && /<\/dict>/ { k = ""; next }
         k != "" && /<key>compatible<\/key>/ { want = 1; next }
         k != "" && want && /<string>pci[0-9a-fA-F]+,[0-9a-fA-F]+<\/string>/ {
             v = $0; sub(/.*<string>pci/, "", v); sub(/<.*/, "", v); split(v, x, ","); d = tolower(x[2])
             while (length(d) < 4) d = "0" d; s = k; sub(/=.*/, "", s); n = split(substr(k, length(s) + 2), o, ",")
             for (i = 1; i <= n; i++) print s, o[i], tolower(x[1]) ":" d; want = 0 }' "$c"
}
dev_detect() {       # dev_detect id [config]: the options of that laptop whose PCI / USB ids are in this machine, "slot=opt" words
    # 1530l (reviewer): an id our own EFI injects (dev_shows) counts as the option this Mac started with (NVRAM
    # acer5920g-devices), not as the card that id really belongs to: a reinstall keeps the pick instead of dropping it
    local usb t run shows
    t=$(dev_tab "$1")
    [ -f "$t" ] || return 0
    command -v ioreg >/dev/null 2>&1 || return 0
    run=$(nvram 7C436110-AB2A-4BBB-A880-FE41995C9F82:acer5920g-devices 2>/dev/null | cut -f2-)
    [ -n "$run" ] && shows=$(dev_shows "$1" "$2")
    usb=$(ioreg -lw0 -p IOUSB 2>/dev/null | awk '
        function out() { if (v != "" && p != "") printf "%04x:%04x\n", v, p; v = p = "" }
        /\+-o / { out() } /"idVendor" = / { v = $NF } /"idProduct" = / { p = $NF } END { out() }')
    {   echo "$run" | awk '{ for (i = 1; i <= NF; i++) print "R\t" $i }'
        echo "$shows" | awk 'NF == 3 { print "S\t" $1 "=" $2 "\t" $3 }'
        echo "$DETECT_IDS" | awk '$1 != "" { print "I\t" $1 ":" $2; if ($5 != "" && $5 != "-") print "I\t" $1 ":*@" $5 }'
        echo "$usb" | awk '$1 != "" { print "I\t" $1; print "I\t" substr($1, 1, 4) ":*" }'
        awk -F '\t' -v id="$1" '$1 == id && $6 != "" { print "O\t" $2 "\t" $4 "\t" $6 }' "$t"
    } | awk -F '\t' '
        $1 == "R" { ran[$2] = 1; next }
        $1 == "S" { if ($2 in ran) { sh[$3] = $2 } next }
        $1 == "I" { if ($2 in sh) { s = sh[$2]; o = s; sub(/=.*/, "", s); sub(/^[^=]*=/, "", o); have["@" s "=" o] = 1; next } have[$2] = 1; next }
        { if (("@" $2 "=" $3) in have) { cnt[$2]++; if (cnt[$2] == 1) { got[$2] = $3; ord[++m] = $2 } next } }
        { n = split($4, a, ","); for (i = 1; i <= n; i++) if (a[i] in have) { cnt[$2]++; if (cnt[$2] == 1) { got[$2] = $3; ord[++m] = $2 } break } }
        END { for (i = 1; i <= m; i++) if (cnt[ord[i]] == 1) printf "%s=%s ", ord[i], got[ord[i]] }'   # two cards of a kind: left as it is
}
dev_label() {        # dev_label slot opt: that option's name in the table, without what follows in brackets
    awk -F '\t' -v id="$LAPTOP" -v s="$1" -v o="$2" '$1 == id && $2 == s && $4 == o { sub(/ \(.*/, "", $5); print $5; exit }' "$(dev_tab "$LAPTOP")"
}
dev_apple() {        # dev_apple slot opt: " (Apple's own card)" when the card found has Apple's subsystem vendor id
    {   awk -F '\t' -v id="$LAPTOP" -v s="$1" -v o="$2" '$1 == id && $2 == s && $4 == o { print "T", $6 }' "$(dev_tab "$LAPTOP")"
        echo "$DETECT_IDS"
    } | awk '$1 == "T" { ids = "," $2 ","; next } $3 == "106b" && index(ids, "," $1 ":" $2 ",") { f = 1 } END { if (f) printf " (Apple\047s own card)" }'
}
dev_changed() {      # devopts-8730d: a line for each card found here that is not the one picked, or not the
                     # one this Mac was started with (NVRAM acer5920g-devices)
    local w s o was
    [ -n "$DETECTED" ] && [ "$DETECTED" = "$LAPTOP" ] || return 0
    for w in $(dev_detect "$LAPTOP"); do
        s=${w%%=*}; o=${w#*=}
        case ${EFI5920G_PRESET_DEVICES:-detect} in
            detect) was=$(nvram 7C436110-AB2A-4BBB-A880-FE41995C9F82:acer5920g-devices 2>/dev/null | cut -f2-) ;;
            *) was=$DEVPICKS ;;
        esac
        was=$(echo "$was" | awk -v s="$s" '{ for (i = 1; i <= NF; i++) if (index($i, s "=") == 1) print substr($i, length(s) + 2) }')
        case $was in ''|auto|"$o") continue ;; esac
        was=$(dev_label "$s" "$was")
        [ -n "$was" ] || continue
        case ${EFI5920G_PRESET_DEVICES:-detect} in
            detect) echo "  This laptop was set up for: $was. Found now, and used: $(dev_label "$s" "$o")$(dev_apple "$s" "$o")." ;;
            *) echo "  You picked: $was. The card in this laptop is: $(dev_label "$s" "$o")$(dev_apple "$s" "$o")." ;;
        esac
    done
    return 0
}
dev_swapok() {       # devopts-8730d: dev_swapok config opt: the 8730G's 10.12+ configs keep the drivers of Apple's cards on
    [ "$2" != auto ] || return 0
    grep 'AppleAirPortBrcm43224.*\[opt wifi=[^]]*,ar9380[],]' "$1" 2>/dev/null | grep -q "[=,]$2[],]" || return 0
    echo "  Any of Apple's own mini PCIe Wi-Fi cards, or a DW1510, can replace this card later without a new install. On macOS 12 and later they also need the OCLP root patch."
    echo "  For any other Wi-Fi card, run Install Acer EFI again after you change it."
}
dev_factory() {      # devopts-5: dev_factory id = "slot=opt" words for that laptop's factory cards (default 1, not "auto")
    local t
    t=$(dev_tab "$1")
    [ -f "$t" ] && awk -F '\t' -v id="$1" '$1 == id && $7 == "1" && $4 != "auto" { printf "%s=%s ", $2, $4 }' "$t"
}
devices_picks() {    # -> DEVPICKS
    DEVPICKS=""
    [ -f "$(dev_tab "$LAPTOP")" ] && [ -f "$(dev_awk)" ] || return 0
    case ${EFI5920G_PRESET_DEVICES:-detect} in
        standard) ;;
        detect) if [ -n "$DETECTED" ] && [ "$DETECTED" = "$LAPTOP" ]; then DEVPICKS=$(dev_detect "$LAPTOP")
                else DEVPICKS=$(dev_factory "$LAPTOP"); fi ;;
        *) DEVPICKS=$EFI5920G_PRESET_DEVICES ;;
    esac
    DEVPICKS=${DEVPICKS% }
    return 0
}
devices_switch() {   # devices_switch plist: the picked device options into that copy of the config; 1 = could not
    local t w bad="" said=""
    t=$(dev_tab "$LAPTOP")
    devices_picks
    [ -n "$DEVPICKS" ] || return 0
    set -f              # a pick such as wifi=* is a word, not a file name
    for w in $DEVPICKS; do
        awk -F '\t' -v id="$LAPTOP" -v s="${w%%=*}" -v o="${w#*=}" '$1 == id && $2 == s && $4 == o { f = 1 } END { exit !f }' "$t" || bad="$bad $w"
    done
    set +f
    [ -z "$bad" ] || { echo "  $(lap_name) has no device option${bad}, so nothing was installed. Pick another one."; return 1; }
    if ! grep -q 'acer5920g-devices' "$1"; then
        echo "  Devices: ${CFGNAME:-this config} has no device options; it is installed as it is."
        return 0
    fi
    # review 10 Dec: the awk of 10.4-10.15 only warns when the last write fails (disk full) and exits 0, so the copy
    # counts only when it ends in </plist>; exit 3 = the config is not in the form the build wrote (nothing is used)
    LC_ALL=C awk -v picks="$DEVPICKS" -f "$(dev_awk)" pass=1 "$1" pass=2 "$1" > "$1.dev"
    w=$?
    # devopts-5g (on request): the switched copy is used only when devcheck.awk finds every entry of
    # the picked slots on exactly for the chosen card, and no two enabled entries for one kext
    if [ "$w" -eq 0 ] && [ -f "$(dev_chk "$(dev_awk)")" ] && ! LC_ALL=C awk -v picks="$DEVPICKS" -f "$(dev_chk "$(dev_awk)")" "$1.dev" > "$1.chk" 2>&1; then
        rm -f "$1.dev"
        echo "The device options did not come out right in the copy of ${CFGNAME:-the config}, so nothing was installed:"
        sed -n '1,5s/^devcheck: /  /p' "$1.chk"
        rm -f "$1.chk"
        echo "Copy the whole package again from its disk image or zip, then try again. If it happens again, send the logs (Collect Logs)."
        return 1
    fi
    rm -f "$1.chk"
    if [ "$w" -ne 0 ] || [ "$(tail -n 1 "$1.dev" 2>/dev/null)" != "</plist>" ] || ! mv "$1.dev" "$1"; then
        rm -f "$1.dev"
        if [ "$w" -eq 3 ]; then
            echo "The device options could not be set: ${CFGNAME:-the config} is not in the form the build wrote (edited by hand?). Nothing was installed. Copy the whole package again from its disk image or zip, then try again."
        else
            echo "The device options could not be set in the copy of the config: /tmp may be full. Nothing was installed. Free some space, then try again."
        fi
        return 1
    fi
    pool_trim "$1" || return 1                           # devopts-8730
    set -f
    for w in $DEVPICKS; do
        said="$said$(awk -F '\t' -v id="$LAPTOP" -v s="${w%%=*}" -v o="${w#*=}" '$1 == id && $2 == s && $4 == o { printf "; %s: %s", $3, $5 }' "$t")"
        case ${EFI5920G_PRESET_DEVICES:-detect} in detect) said="$said$(dev_apple "${w%%=*}" "${w#*=}")" ;; esac
    done
    set +f
    case ${EFI5920G_PRESET_DEVICES:-detect} in detect) w="found in this laptop" ;; *) w="picked" ;; esac
    echo "  Devices ($w): ${said#; }"
    dev_changed
    case " $DEVPICKS " in *" wifi="*) w=${DEVPICKS#*wifi=}; dev_swapok "$1" "${w%% *}" ;; esac
    return 0
}
devices_apply() {    # the 5920G's own config (model_overlay switches the other laptops' copies)
    local f
    [ "$LAPTOP" = a5920g ] || return 0
    [ "$CFG" = KEEP ] && return 0
    devices_picks
    [ -n "$DEVPICKS" ] || return 0
    f="${RUNTMP:-/tmp}/5920g-config-dev.$$.plist"
    cp "${CFGI:-$CFG}" "$f" || return 1
    devices_switch "$f" || return 1
    CFGI=$f
    return 0
}

model_overlay() {    # CFG -> CFGI (CFG itself when nothing changes); returns 1 if the profile could not be applied
    local fam gpu f n i v keep peg igpu hda
    CFGI=$CFG
    LAPOWN=""
    [ "$CFG" = KEEP ] && return 0
    [ "$LAPTOP" = a5920g ] && return 0
    case $CFG in */config-dump-only.plist) return 0 ;; esac   # 2.9.4: the dump stick is the same for every laptop
    [ -x "$PB" ] || { echo "The $(lap_name) configs cannot be prepared: PlistBuddy is missing from this system. Make the EFI on a Mac with Mac OS X 10.5 or later."; return 1; }
    f="${RUNTMP:-/tmp}/5920g-config-$LAPTOP.$$.plist"
    lap_cfg
    # 2 Dec (owner's Inspiron 1525: DW1397 BCM4312 14e4:4315, no driver on 10.6.8): on the laptop itself, with no variant
    # chosen, a card that has its own variant config picks it.
    # 1530e devopts: with device options in the package the card is picked there (wifi=bcm4312), not by file
    if [ -z "$EFI5920G_PRESET_VARIANT" ] && [ -n "$LAPCFG" ] && [ "$DETECTED" = "$LAPTOP" ] && [ ! -f "$ORIGSRC/LAPTOPS/devices.txt" ] &&
        { echo "$DETECT_IDS" | awk '$1 == "14e4" && $2 == "4315" { f = 1 } END { exit !f }' ||
          { [ -z "$DETECT_IDS" ] && ioreg -lw0 -p IOService 2>/dev/null | grep -q '"device-id" = <15430000>'; }; } &&
        [ -f "${LAPCFG%.plist}-bcm4312.plist" ]; then
        LAPCFG="${LAPCFG%.plist}-bcm4312.plist"
        LAPNOTE="${LAPNOTE:+$LAPNOTE; }variant bcm4312 (the BCM4312 14e4:4315 in $this)"
    fi
    if [ -n "$EFI5920G_PRESET_VARIANT" ]; then    # 2.9.4: graphics / Wi-Fi / input variant of the laptop (var_file decides)
        var_file "$EFI5920G_PRESET_VARIANT"
        case $? in
            0) LAPCFG=$VARF
               LAPNOTE="${LAPNOTE:+$LAPNOTE; }variant $EFI5920G_PRESET_VARIANT" ;;
            2) # 1530f: no config folder of the laptop for this tree: never ignore the variant
               echo "  $(lap_name) has no $EFI5920G_PRESET_VARIANT variant for ${EFI5920G_PRESET_REL:-$TREENAME}, so nothing was installed. Pick another variant."
               return 1 ;;
            *) # 1529q: no silent fallback to the standard config
               echo "  $(lap_name) has no $EFI5920G_PRESET_VARIANT variant of ${LAPCFG##*/} in this tree, so nothing was installed. Pick another variant."
               return 1 ;;
        esac
    fi
    if [ -n "$LAPCFG" ]; then
        cp "$LAPCFG" "$f" || return 1
        CFGNAME="${LAPCFG#"$ORIGSRC"/}"
        devices_switch "$f" || return 1          # 1530e devopts: before PlistBuddy rewrites the copy
        if [ "$BUILD" = release ]; then
            release_quiet "$f" || { echo "The Release form of ${LAPCFG#"$ORIGSRC"/} could not be made: /tmp may be full. Free some space, then try again."; return 1; }
        fi
        if [ -n "$LAPINST" ]; then            # coverage-1
            lap_inst "$f" || { echo "The installer form of ${LAPCFG#"$ORIGSRC"/} could not be made: /tmp may be full. Free some space, then try again."; return 1; }
        fi
        CFGI=$f
        LAPOWN=1
        CFGNAME="${LAPCFG#"$ORIGSRC"/}"
        [ "$BUILD" = release ] && CFGNAME="$CFGNAME (Release form)"
        echo "  $(lap_name): ${LAPCFG#"$ORIGSRC"/}${LAPNOTE:+ - $LAPNOTE}"
        echo "  $(cfginfo "$f")"
        return 0
    fi
    fam=$(lap_f "$LAPTOP" 3); gpu=$(lap_f "$LAPTOP" 5)
    echo "  There is no $(lap_name) twin of ${CFG##*/}: its profile is applied to the copy that is installed."
    case $CFG in */TIGER/*|*/config-mbp31-installer.plist)      # coverage-1: 10.4 is made for the 5920G only
        [ "$fam" = a5920 ] || echo "  Mac OS X 10.4 was made for the Aspire 5920G. On $(lap_name) it is a basic start: no Ethernet, sound or graphics acceleration of ours." ;;
    esac
    cp "$CFG" "$f" || return 1
    devices_picks       # 1530e devopts: the device options belong to the laptop's own configs
    [ -n "$DEVPICKS" ] && echo "  Devices: $(lap_name) has no config of its own here, so the device choices are not used: it gets the drivers for any card."
    peg='PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)'; igpu='PciRoot(0x0)/Pci(0x2,0x0)'
    if [ "$fam" != a5920 ]; then
        # ACPI: only what does not depend on the 5920G DSDT (XOSI, the RTC length fix that only matches its own bytes)
        n=$(pbn ACPI:Add "$f"); i=0
        while [ $i -lt "$n" ]; do
            v=$(pbget ":ACPI:Add:$i:Path" "$f")
            in_list "$v" "$OV_ACPI_KEEP" || pb "Set :ACPI:Add:$i:Enabled false" "$f"
            i=$((i + 1))
        done
        n=$(pbn ACPI:Patch "$f"); i=0
        while [ $i -lt "$n" ]; do
            v=$(pbget ":ACPI:Patch:$i:Comment" "$f")
            case $v in "Rename DSDT _OSI to XOSI"*|"RTC _CRS IO length"*) ;; *) pb "Set :ACPI:Patch:$i:Enabled false" "$f" ;; esac
            i=$((i + 1))
        done
        n=$(pbn ACPI:Delete "$f"); i=0
        while [ $i -lt "$n" ]; do pb "Set :ACPI:Delete:$i:Enabled false" "$f"; i=$((i + 1)); done
        # kexts
        keep="$OV_KEXT_OFF_ALL"
        [ "$fam" = mv ] && keep="$keep $OV_KEXT_OFF_MV"
        n=$(pbn Kernel:Add "$f"); i=0; hda=""
        while [ $i -lt "$n" ]; do
            v=$(pbget ":Kernel:Add:$i:BundlePath" "$f")
            case $v in VoodooHDA-5920G.kext) hda=$i ;; esac
            # 1529u: SMC5920G goes off here, so its CPU P-state limit 0 comes from PLimitFix (the build adds it disabled)
            case $v in PLimitFix.kext) [ -d "$TS/EFI/OC/Kexts/PLimitFix.kext" ] && pb "Set :Kernel:Add:$i:Enabled true" "$f" ;; esac
            for k in $keep; do
                case $v in "$k"*) pb "Set :Kernel:Add:$i:Enabled false" "$f" ;; esac
            done
            i=$((i + 1))
        done
        # audio: VoodooHDA without the 5920G's ALC888 pin map (any HDA codec) when the tree has it
        if [ -n "$hda" ] && [ -d "$TS/EFI/OC/Kexts/VoodooHDA-Generic.kext" ]; then
            pb "Add :Kernel:Add:$n dict" "$f"
            pb "Add :Kernel:Add:$n:Arch string $(pbget ":Kernel:Add:$hda:Arch" "$f")" "$f"
            pb "Add :Kernel:Add:$n:BundlePath string VoodooHDA-Generic.kext" "$f"
            pb "Add :Kernel:Add:$n:Comment string 'VoodooHDA 2.9.0d10 without the 5920G ALC888 pin map, $(lap_name) profile'" "$f"
            pb "Add :Kernel:Add:$n:Enabled bool true" "$f"
            pb "Add :Kernel:Add:$n:ExecutablePath string Contents/MacOS/VoodooHDA" "$f"
            pb "Add :Kernel:Add:$n:MaxKernel string $(pbget ":Kernel:Add:$hda:MaxKernel" "$f")" "$f"
            pb "Add :Kernel:Add:$n:MinKernel string $(pbget ":Kernel:Add:$hda:MinKernel" "$f")" "$f"
            pb "Add :Kernel:Add:$n:PlistPath string Contents/Info.plist" "$f"
        fi
        # device properties: the 5920G's names do not fit this machine
        pb "Delete :DeviceProperties:Add" "$f"
        pb "Add :DeviceProperties:Add dict" "$f"
    else
        pb "Delete :DeviceProperties:Add:$peg" "$f"           # the 5920G's GeForce properties
    fi
    case $gpu in
        x3100)
            pb "Add :DeviceProperties:Add:$igpu dict" "$f"
            pb "Add :DeviceProperties:Add:$igpu:model string 'Intel GMA X3100'" "$f" ;;
    esac
    # the profile's name for the pane / menu bar app (and cleared again by OpenCore's NVRAM Delete like the others)
    pbset ":NVRAM:Add:$NVGUID:acer5920g-model" "$f" "$LAPTOP" string
    if ! "$PB" -c "Print :NVRAM:Delete:$NVGUID" "$f" 2>/dev/null | grep -q 'acer5920g-model'; then
        pb "Add :NVRAM:Delete:$NVGUID:$(pbn "NVRAM:Delete:$NVGUID" "$f") string acer5920g-model" "$f"
    fi
    pbget ":NVRAM:Add:$NVGUID:acer5920g-model" "$f" | grep -q "$LAPTOP" || { echo "The $(lap_name) profile could not be written to the copy of the config: /tmp may be full. Free some space, then try again."; return 1; }
    CFGI=$f
    echo "  $(lap_name) profile: $(cfginfo "$f")"
    return 0
}

# Files a config loads (enabled ACPI > Add, Kernel > Add, UEFI > Drivers, Misc > Tools), as paths under EFI/OC.
# Reads the XML layout every plist writer here uses (one tab per level); prints nothing for a binary or unusual plist.
cfg_refs() {
    [ -f "$1" ] || return 1
    case "$(head -c 6 "$1" 2>/dev/null)" in bplist) return 2 ;; esac
    awk '
    function tabs(s,   n) { n = 0; while (substr(s, n + 1, 1) == "\t") n++; return n }
    {
        sub(/\r$/, "")
        d = tabs($0); l = substr($0, d + 1)
        if (want != "") {
            if (want == "Enabled") en = (l == "<true/>") ? 1 : 0
            else if (l ~ /^<string>/) { v = l; sub(/^<string>/, "", v); sub(/<\/string>.*$/, "", v); p = v }
            want = ""; next
        }
        if (l ~ /^<key>/) {
            k = l; sub(/^<key>/, "", k); sub(/<\/key>.*$/, "", k); key[d] = k
            if (d == 4 && (k == "Enabled" || k == "Path" || k == "BundlePath")) want = k
            next
        }
        if (d == 3 && l == "<dict>") { en = 0; p = ""; next }
        if (d == 3 && l == "</dict>") {
            s = key[1] "/" key[2]
            if (en && p != "") {
                if (s == "ACPI/Add") print "ACPI/" p
                else if (s == "Kernel/Add") print "Kexts/" p
                else if (s == "UEFI/Drivers") print "Drivers/" p
                else if (s == "Misc/Tools") print "Tools/" p
            }
            en = 0; p = ""
        }
    }' "$1"
}

missing_refs() {     # missing_refs config ocdir [ocdir2]: what the config loads that is in none of the OC folders
    local r d hit
    cfg_refs "$1" | while read -r r; do
        hit=""
        for d in "$2" "$3"; do
            [ -n "$d" ] && [ -e "$d/$r" ] && hit=1
        done
        [ -n "$hit" ] || echo "$r"
    done
}

cross_tree() {       # Update from one tree to another (EFI/, LEOPARD, MOUNTAINLION-ELCAPITAN, SIERRA-TAHOE) would mix their kexts
    local cur t
    [ "$MODE" = update ] && [ -n "$HAVE_OC" ] || return 0
    cur=$SRC
    t=$(tree_on_target)
    [ -n "$t" ] && cur=$SRC/$t
    [ "$cur" = "$TS" ] && return 0
    echo
    echo "$P now holds the $(treename "$t") EFI; Update would leave its kexts next to the ones of $TREENAME"
    echo "(each tree is kept apart on purpose)."
    if yesno "Replace EFI/OC and EFI/BOOT instead (recommended)?" REPLACE_OC; then
        MODE=replace
        echo "  Replacing EFI/OC and EFI/BOOT instead."
    fi
    return 0
}

# 17 Dec (deep2 a, Inspiron 1318 Tiger stick: "config-mbp31-installer.plist loads files that would not be on disk9s1",
# 20 Leopard / Tiger kexts, then "Install anyway? No ... Cancelled"; the Mkext installed system listed 20 as well): an
# All-releases or range config loads kexts that live in another tree of this package (TIGER, LEOPARD ...), and only
# the chosen tree was copied. check_refs now finds each such file in the package (the chosen build first) and
# install_efi copies it with the tree (XREFS: "<source path>|<path under EFI/OC>" lines), so the target holds the union.
XREFS=""
ref_home() {         # ref_home path-under-EFI/OC -> the package's EFI/OC folder that has it (the chosen build first)
    local t d
    [ -n "$TS" ] && [ -e "$TS/EFI/OC/$1" ] && { echo "$TS/EFI/OC"; return 0; }   # efitrim: the chosen tree first (Config only)
    [ -n "$MOREID" ] && return 1             # a ready EFI takes nothing from the other trees
    for t in "" $TREES; do
        for d in "$SRC${t:+/$t}/EFI/OC" "$ORIGSRC${t:+/$t}/EFI/OC"; do
            [ -e "$d/$1" ] && { echo "$d"; return 0; }
        done
    done
    return 1
}
stop_traps() {       # instswap2: the script's own INT / TERM trap; swap_in puts it back after the renames
    trap 'echo; echo "Stopped. Nothing more was written; what is done so far is in $BK/install-log.txt."; exit 1' INT TERM
    trap - HUP
}
swap_in() {          # swap_in source target: a checked copy takes the target's place; on failure the old one is there again
    local o=$2 n=${2#"$MP"/} r=0
    $W rm -rf "$o.5920g-new"
    if ! $W cp -R $CPX "$1" "$o.5920g-new" || ! diff -rq -x .DS_Store -x '._*' "$1" "$o.5920g-new" >/dev/null 2>&1; then
        $W rm -rf "$o.5920g-new"
        echo "$n could not be copied to $P: it may be failing or full. The one that was there, if any, is unchanged."
        return 1
    fi
    if [ -d "$o" ]; then
        $W rm -rf "$o.5920g-old"
        trap '' INT TERM HUP
        if $W mv "$o" "$o.5920g-old"; then
            $W mv "$o.5920g-new" "$o" || { r=1; $W mv "$o.5920g-old" "$o" || r=2; }
        else
            r=1
        fi
        stop_traps
    else
        $W mv -f "$o.5920g-new" "$o" || r=1
    fi
    if [ $r != 0 ]; then
        $W rm -rf "$o.5920g-new"
        if [ $r = 1 ]; then echo "$n could not be put in place on $P. The one that was there, if any, is back. Run First Aid on $P in Disk Utility, then try again."
        else echo "$n could not be put in place on $P. The old one is there as ${n##*/}.5920g-old: run First Aid on $P in Disk Utility, then install again, and it is put back."; fi
        return 1
    fi
    $W rm -rf "$o.5920g-old"
    return 0
}
swap_recover() {     # what an interrupted swap_in left in Kexts: the old kext goes back when the new one is not there
    local f
    for f in "$MP/EFI/OC/Kexts"/*.kext.5920g-old; do
        [ -d "$f" ] || continue
        if [ -d "${f%.5920g-old}" ]; then $W rm -rf "$f"
        elif $W mv "$f" "${f%.5920g-old}"; then f=${f%.5920g-old}; echo "${f##*/} on $P is back: an earlier install was stopped while it was being replaced."
        else echo "${f##*/} on $P could not be renamed back. Run First Aid on $P in Disk Utility, then try again."; return 1; fi
    done
    for f in "$MP/EFI/OC/Kexts"/*.kext.5920g-new; do [ -d "$f" ] && $W rm -rf "$f"; done
    return 0
}
cut_off() {          # cut_off whole copy: the copy is missing, or is only the beginning of the whole file
    [ -f "$2" ] || return 0
    [ -s "$1" ] && [ ! -s "$2" ] && return 0        # an old cmp may not say EOF for an empty file
    case $(LC_ALL=C cmp "$1" "$2" 2>&1) in *"EOF on"*"$2"*) return 0 ;; esac
    return 1
}
half_kext() {        # half_kext whole copy: files are missing or cut off, and none is of another build (the kext's own binary decides)
    local f half=1 own=
    while IFS= read -r f; do
        if cut_off "$1/$f" "$2/$f"; then
            case $f in ./Contents/MacOS/*) return 0 ;; esac
            half=0
        else
            cmp -s "$1/$f" "$2/$f" || own=1
        fi
    done <<EOF
$(cd "$1" && find . -type f ! -name .DS_Store ! -name '._*')
EOF
    [ -z "$own" ] && return $half
    return 1
}
kext_need() {        # kext_need A.kext [EFI/OC folder]: Config only has to copy the package's one (missing on $MP, or cut off there)
    local s="${2:-$TS/EFI/OC}/Kexts/$1" o="$MP/EFI/OC/Kexts/$1"
    [ -d "$s" ] || return 1
    [ -d "$o" ] || return 0
    cut_off "$s/Contents/Info.plist" "$o/Contents/Info.plist" && return 0
    cmp -s "$s/Contents/Info.plist" "$o/Contents/Info.plist" || return 1       # another version: it stays
    half_kext "$s" "$o"
}
copy_xrefs() {       # the XREFS files onto the target's EFI/OC, each checked after the copy
    local s r o n=0
    [ -n "$XREFS" ] || return 0
    while IFS='|' read -r s r; do
        [ -n "$r" ] || continue
        o="$MP/EFI/OC/$r"
        [ -e "$o" ] && diff -rq -x .DS_Store -x '._*' "$s" "$o" >/dev/null 2>&1 && continue
        $W mkdir -p "${o%/*}" || return 1
        swap_in "$s" "$o" || return 1
        n=$((n + 1))
    done <<EOF
$XREFS
EOF
    [ $n = 0 ] || echo "Copied $n more item(s) that $CFGNAME needs."
    log "xrefs: $n items copied: $(echo "$XREFS" | sed 's/^.*|//' | tr '\n' ' ')"
    return 0
}

# 17 Dec (deep2 e): an older package must not quietly replace a newer EFI. build-unified.py stamps line 2 of the zip's
# install-efi.command ("# EFI5920G_BUILD=<UTC yyyymmddHHMMSS>"); every install writes that stamp to EFI/5920G-BUILD.txt
# on the target, and the next install compares. Older than what is there: asked (OLDER_EFI, default No = keep it).
# No stamp on either side (a tools/ copy, or an EFI put there before this): nothing to compare, nothing asked.
pkg_stamp() { sed -n '2s/^# EFI5920G_BUILD=\([0-9]\{14\}\)$/\1/p' "$ORIGSRC/install-efi.command" 2>/dev/null; }
efi_stamp() { sed -n 's/^EFI5920G_BUILD=\([0-9]\{14\}\)$/\1/p' "$MP/EFI/5920G-BUILD.txt" 2>/dev/null | head -1; }
stamp_txt() { echo "${1:0:4}-${1:4:2}-${1:6:2} ${1:8:2}:${1:10:2} UTC"; }
older_efi() {
    local p t
    [ -n "$HAVE_OC" ] || return 0
    p=$(pkg_stamp); t=$(efi_stamp)
    [ -n "$p" ] && [ -n "$t" ] || return 0
    [ "$t" \> "$p" ] || return 0        # same width digits: string order = time order (no 32-bit arithmetic on 10.4)
    echo
    echo "The EFI on $P comes from a newer package (built $(stamp_txt "$t")) than this one (built $(stamp_txt "$p"))."
    echo "Installing would put the older files over it."
    log "older package $p over EFI $t on $P: asked"
    yesno "Install this older package over the newer EFI anyway?" OLDER_EFI
}
stamp_efi() {        # after the EFI step: this package's stamp on the target (see pkg_stamp)
    local p
    p=$(pkg_stamp)
    [ -n "$p" ] && [ -d "$MP/EFI" ] || return 0
    echo "EFI5920G_BUILD=$p" | $W tee "$MP/EFI/5920G-BUILD.txt" >/dev/null 2>&1 || log "could not write EFI/5920G-BUILD.txt on $P"
    return 0
}

check_refs() {       # before anything is written: everything the chosen config loads will be on the target
    local cfg m r top h rest
    XREFS=""
    cfg=${CFGI:-$CFG}
    [ "$CFG" = KEEP ] && cfg="$MP/EFI/OC/config.plist"
    case $MODE in
        config) m=$(missing_refs "$cfg" "$MP/EFI/OC" | while IFS= read -r r; do      # instswap2: A.kext.5920g-old alone is put back by swap_recover
                    top=${r%%.kext*}.kext
                    [ "$top" != "$r.kext" ] && [ ! -d "$MP/EFI/OC/$top" ] && [ -e "$MP/EFI/OC/$top.5920g-old${r#"$top"}" ] || echo "$r"
                done) ;;   # efitrim: what the target lacks is found below and copied (copy_xrefs)
        update) m=$(missing_refs "$cfg" "$TS/EFI/OC" "$MP/EFI/OC") ;;
        *)      m=$(missing_refs "$cfg" "$TS/EFI/OC") ;;
    esac
    if [ "$MODE" = config ] && [ -n "$EFI5920G_AUTODUMP" ] && [ "$CFG" != KEEP ]; then     # more-dump-3: only the config is written, so the dump files come along
        for r in Drivers/LaptopDumpDrv.efi Tools/LaptopDump.efi; do
            h=$(ref_home "$r") || continue                  # not in this package: stays in the list below
            m=$(echo "$m" | grep -vxF "$r")
            if ! cmp -s "$h/$r" "$MP/EFI/OC/$r"; then
                echo "  EFI/OC/$r (hardware dump) is copied to $P as well."
                XREFS="$XREFS${XREFS:+
}$h/$r|$r"
            fi
        done
    fi
    if [ "$MODE" = config ]; then                       # half kexts whose whole one is in another tree (the chosen tree's: efi_kexts_sync)
        for r in $(cfg_kexts "$cfg"); do
            [ -d "$MP/EFI/OC/Kexts/$r" ] && [ ! -d "$TS/EFI/OC/Kexts/$r" ] || continue
            h=$(ref_home "Kexts/$r") && kext_need "$r" "$h" || continue
            echo "  $r on $P is only partly there (an earlier copy was cut off): it is copied again."
            XREFS="$XREFS${XREFS:+
}$h/Kexts/$r|Kexts/$r"
        done
    fi
    pool_refs "$cfg" || return 1                         # devopts-8730: the MORE-LAPTOPS pool's kexts
    m=$(echo "$m" | while IFS= read -r r; do
            top=${r#Kexts/}; [ "$top" != "$r" ] && pool_man "${top%%/*}" >/dev/null && continue
            [ -n "$r" ] && echo "$r"
        done)
    [ -z "$m" ] && return 0
    if [ -z "$MOREID" ] || [ "$MODE" = config ]; then     # the union: what another tree of this package has is copied too
        rest=""
        while read -r r; do
            [ -n "$r" ] || continue
            top=$(echo "$r" | cut -d/ -f1-2)               # Kexts/A.kext (a plug-in path: its whole parent kext)
            if h=$(ref_home "$r"); then                     # the file itself is there: its top folder is copied
                case "
$XREFS
" in *"
$h/$top|$top
"*) ;; *) XREFS="$XREFS${XREFS:+
}$h/$top|$top" ;; esac
            else
                rest="$rest${rest:+
}$r"
            fi
        done <<EOF
$m
EOF
        if [ -n "$XREFS" ]; then
            echo
            echo "$CFGNAME also loads $(echo "$XREFS" | grep -c .) more item(s) of this package: they are copied to $P as well:"
            echo "$XREFS" | head -20 | sed 's|^.*[|]|    EFI/OC/|'
        fi
        m=$rest
        [ -z "$m" ] && return 0
    fi
    # firstboot3: files the package lists but this folder lacks = an incomplete copy of the package: say so and stop
    local pf="$ORIGSRC/PACKAGE-FILES.txt" rel r n=0 k=0
    if [ -f "$pf" ] && [ "$CFG" != KEEP ] && [ "$MODE" != config ]; then
        rel=${TS#"$SRC"}; rel=${rel#/}
        while read -r r; do
            [ -n "$r" ] || continue
            n=$((n + 1))
            grep -qxF "${rel:+$rel/}EFI/OC/$r" "$pf" && k=$((k + 1))
        done <<EOF
$m
EOF
        if [ "$n" -gt 0 ] && [ "$k" -eq "$n" ]; then
            echo
            echo "This copy of the package ($ORIGSRC) is incomplete: $n files that $CFGNAME needs are missing from it,"
            echo "although the whole package has them, for example:"
            echo "$m" | head -5 | sed 's|^|    EFI/OC/|'
            echo "Copy the whole package again from its disk image or zip into a new folder and run the installer from there. Nothing was changed."
            log "check_refs: incomplete package copy at $ORIGSRC ($n files missing that PACKAGE-FILES.txt lists)"
            return 1
        fi
    fi
    echo
    echo "$CFGNAME loads files that would not be on $P, so OpenCore would skip them or stop at start-up:"
    echo "$m" | head -20 | sed 's|^|    EFI/OC/|'
    [ "$MODE" = config ] && echo "  Config only keeps the kexts already on the target; Replace copies the tree that goes with this config."
    [ "$MODE" != config ] && echo "  This folder is missing files its own config needs, so it is an older or incomplete copy. Copy the whole of the newest package again from its disk image or zip, then try again."   # 16 Dec preflight-hint
    yesno "Install anyway?" ANYWAY
}

choose_boot() {
    local def=1 ob bb w leave
    BOOTMODE=none
    SWAPBIN=""
    w=$(build_word)
    bb=$(oc_build "$MP/boot" boot)
    if [ "$MODE" = config ]; then     # Config only: the binaries follow the build that was chosen (Debug / Release)
        ob=$(oc_build "$MP/EFI/OC/OpenCore.efi" oc)
        if { [ "$ob" = Debug ] || [ "$ob" = Release ]; } && [ "$ob" != "$w" ]; then
            SWAPBIN=1
            echo "OpenCore on $P is the $ob build and $w was chosen: OpenCore.efi, EFI/BOOT, the drivers and tools are"
            echo "swapped for the $w ones as well. Kexts and ACPI stay as they are."
        elif [ "$ob" = other ]; then
            echo "OpenCore.efi on $P is not from this folder. Config only leaves it as it is; Replace installs the $w build."
        fi
        if { [ "$bb" = Debug ] || [ "$bb" = Release ]; } && [ "$bb" != "$w" ] && [ -f "$(lbdir)/boot" ]; then
            BOOTMODE='file'
            echo "The OpenDuet 'boot' file on $P is the $bb build: it is replaced by the $w one."
        fi
        return 0
    fi
    [ -f "$(lbdir)/boot" ] || { echo "The boot file and boot sectors are left alone: there is no LEGACY-BOOT folder next to the installer."; return 0; }
    leave="$P already starts: keep the 'boot' file and the boot sectors"
    if [ -z "$HAVE_BOOT" ]; then
        def=3
    elif [ "$bb" != "$w" ]; then      # the 'boot' file there is the other build (or not from this folder): renew it
        def=2
        case $bb in
            Debug|Release) leave="$leave (that 'boot' is the $bb build; $w was chosen)" ;;
            *) leave="$leave (that 'boot' is not from this folder)" ;;
        esac
    fi
    pick "Boot code: OpenDuet, which starts OpenCore from the BIOS" "$def" \
         "Leave it|$leave" \
         "Update the boot file|Replace only the 'boot' file (it goes with the OpenCore build)" \
         "Full install|New stick or disk: boot0 into the MBR of $WHOLE, boot1f32 into the boot sector of $P, the 'boot' file. The old sectors are saved"
    case $PICK in
        0) return 1 ;;
        1) BOOTMODE=none ;;
        2) BOOTMODE='file' ;;
        3) boot_full_ok || return 1
           BOOTMODE=full ;;
    esac
    return 0
}

boot_full_ok() {     # the boot sector files are here and the target is FAT32 (boot1f32 only works on FAT32)
    [ -f "$(lbdir)/boot0" ] && [ -f "$(lbdir)/boot1f32" ] || { echo "The boot code cannot be installed: boot0 or boot1f32 is missing from LEGACY-BOOT. Copy the whole package again from its disk image or zip."; return 1; }
    need_sudo || return 1
    sector_size_ok || return 1
    if [ "$(sudo dd if="$DEVDIR/r$P" bs=512 count=1 2>/dev/null | dd bs=1 skip=82 count=5 2>/dev/null)" != FAT32 ]; then
        echo "The boot code cannot go on $P: it is not FAT32, and boot1f32 only works on FAT32. Pick another option, or"
        echo "erase $P as MS-DOS (FAT) in Disk Utility first (that erases everything on $P)."

        return 1
    fi
    return 0
}

# ---------------------------------------------------------------- DO IT
clean_fat() {     # no AppleDouble or Finder litter on the FAT volume
    [ -d "$MP/EFI" ] || return 0
    command -v dot_clean >/dev/null 2>&1 && $W dot_clean -m "$MP/EFI" 2>/dev/null
    $W find "$MP/EFI" \( -name '._*' -o -name '.DS_Store' \) -exec rm -f {} \; 2>/dev/null
    if [ -n "$MODERN" ]; then      # a current macOS starts indexing every volume it mounts
        $W rm -rf "$MP/.Spotlight-V100" "$MP/.fseventsd" "$MP/.Trashes" 2>/dev/null
    fi
    # 2.8 (21 Nov 10.9.5 log: Spotlight built an index and fseventsd a log on the ESP each time the NVRAM hook or
    # firmwaresyncd mounted it): Spotlight and fseventsd leave a volume with these two markers alone, every release
    # 1529x (B-2): only once diskutil confirms a FAT (MS-DOS) volume; an index or event log made before the markers
    # existed is removed on every release (not only on a current macOS)
    diskutil info "$MP" 2>/dev/null | grep -q 'MS-DOS' || return 0
    $W touch "$MP/.metadata_never_index" 2>/dev/null
    $W mkdir -p "$MP/.fseventsd" 2>/dev/null && $W touch "$MP/.fseventsd/no_log" 2>/dev/null
    $W rm -rf "$MP/.Spotlight-V100" 2>/dev/null
    $W find "$MP/.fseventsd" -maxdepth 1 -name '[0-9a-f]*' -exec rm -f {} \; 2>/dev/null
}

verify_efi() {
    local out
    out=$(diff -rq -x config.plist -x .DS_Store "$TS/EFI" "$MP/EFI" 2>&1 | grep -v "^Only in $MP/" | grep -v "^Only in $TS/EFI/OC/Kexts: ")   # efitrim: efi_kexts_ok
    if [ -n "$out" ]; then
        echo "The copy on $P does not match the EFI in this folder; these files differ:"
        echo "$out" | head -20
        return 1
    fi
    return 0
}

zip_backup() {       # $1 = zip to write: EFI (and the 'boot' file) of $MP, checked with unzip -t
    local z="$1" items="EFI"
    [ -x /usr/bin/zip ] || return 1
    [ -f "$MP/boot" ] && items="EFI boot"
    rm -f "$z"
    ( cd "$MP" && /usr/bin/zip -1 -r -q -X "$z" $items -x '._*' -x '*/._*' -x '*/.DS_Store' ) >/dev/null 2>&1
    if [ -s "$z" ] && /usr/bin/unzip -tqq "$z" >/dev/null 2>&1; then return 0; fi
    rm -f "$z"
    return 1
}

do_backup() {
    local dst
    [ "$BACKUP" = none ] && return 0
    if [ "$MODE" = config ]; then
        mkdir -p "$BK" || return 1
        cp "$MP/EFI/OC/config.plist" "$BK/config-$P-$STAMP.plist" || return 1
        echo "Saved the old config as $BK/config-$P-$STAMP.plist."
        log "backup config $P -> $BK/config-$P-$STAMP.plist"
        return 0
    fi
    if [ "$BACKUP" = home ]; then
        # 19 Nov: one zip per backup instead of a folder of ~700 small files (slow to copy or sync afterwards).
        mkdir -p "$BK" || return 1
        dst="$BK/EFI-$P-$STAMP.zip"
        echo "Backing up the EFI on $P ($(($(kb "$MP/EFI") / 1024)) MB)…"
        if zip_backup "$dst"; then
            echo "Saved the old EFI as $dst ($(($(kb "$dst") / 1024)) MB; to restore it, unzip it and copy EFI back)."
        else
            dst="$BK/EFI-$P-$STAMP"
            echo "The zip could not be made here: copying the folder instead…"
            # bkcopy1: under another name until it is whole
            mkdir "$dst.part" || return 1
            cp -R "$MP/EFI" "$dst.part/" && { [ ! -f "$MP/boot" ] || cp "$MP/boot" "$dst.part/boot"; } && mv "$dst.part" "$dst" || { rm -rf "$dst.part"; return 1; }
            echo "Saved the old EFI in $dst ($(($(kb "$dst") / 1024)) MB)."
        fi
        log "backup EFI $P -> $dst"
    fi
    if [ "$BACKUP" = target ] && [ "$MODE" = update ]; then
        dst="$MP/EFI-backup-$STAMP"
        if [ "$(freekb "$MP")" -lt $(($(kb "$MP/EFI") + $(kb "$TS/EFI"))) ]; then
            echo "There is not enough room on $P for a backup copy. Choose \"Back up to $this\" instead."
            return 1
        fi
        echo "Copying the old EFI to ${dst}…"
        $W cp -R $CPX "$MP/EFI" "$MP/EFI-part-$STAMP" && $W mv "$MP/EFI-part-$STAMP" "$dst" || { $W rm -rf "$MP/EFI-part-$STAMP"; return 1; }
        log "backup EFI $P -> $dst"
    fi
    return 0      # replace + BACKUP=target: install_efi moves OC and BOOT into EFI-backup-<date>
}

oc_tree() {       # the tree ("." = EFI/, or LEOPARD ...) whose Debug or Release OpenCore.efi file $1 is
    local t
    for t in "" $TREES; do
        if cmp -s "$1" "$ORIGSRC${t:+/$t}/EFI/OC/OpenCore.efi" || cmp -s "$1" "$ORIGSRC/RELEASE${t:+/$t}/EFI/OC/OpenCore.efi"; then
            echo "${t:-.}"
            return 0
        fi
    done
    return 1
}

swap_binaries() {   # Config only, other build chosen: every file that differs between the builds (RELEASE/ lists them)
    local t rel src f n=0
    t=$(oc_tree "$MP/EFI/OC/OpenCore.efi") || { echo "The OpenCore binaries were not swapped: OpenCore.efi on $P is not from this folder. Choose Replace instead."; return 1; }
    [ "$t" = . ] && t=""
    rel="$ORIGSRC/RELEASE${t:+/$t}"
    src="$ORIGSRC${t:+/$t}"
    [ "$BUILD" = release ] && src=$rel
    for f in $(cd "$rel" && find EFI -type f -name '*.efi'); do
        [ -f "$MP/$f" ] && [ -f "$src/$f" ] || continue
        cmp -s "$src/$f" "$MP/$f" && continue
        $W cp $CPX "$src/$f" "$MP/$f" || return 1
        cmp -s "$src/$f" "$MP/$f" || { echo "$f on $P does not match after the copy: $P may be failing or full. Try again, or use another stick."; return 1; }
        n=$((n + 1))
    done
    echo "$(build_word) OpenCore binaries: $n file(s) swapped (OpenCore.efi, EFI/BOOT, drivers, tools)."
    log "binaries swapped to $(build_word): $n files"
}

build_check() {     # after the install: which build is on the target now; a mismatch with the chosen one is said
    local o b w
    if [ -n "$MOREID" ]; then          # 26 Nov: a MORE-LAPTOPS EFI is checked against its own files (verify_efi)
        cmp -s "$TS/EFI/OC/OpenCore.efi" "$MP/EFI/OC/OpenCore.efi" && echo "On $P now: the $(lap_name) EFI, OpenCore $(more_oc "$MOREID")."
        return 0
    fi
    w=$(build_word)
    o=$(oc_build "$MP/EFI/OC/OpenCore.efi" oc)
    b=$(oc_build "$MP/boot" boot)
    echo "On $P now: OpenCore.efi $(build_line "$MP/EFI/OC/OpenCore.efi" oc), 'boot' file $(build_line "$MP/boot" boot)."
    { [ "$o" = Debug ] || [ "$o" = Release ]; } || return 0     # Config only on an OpenCore that is not from here
    if [ "$o" != "$w" ] || { [ "$b" != none ] && [ "$b" != "$w" ]; }; then
        echo "$w was chosen, but not everything above is the $w build. Install again with Replace and \"Update the boot file\"."

        log "build mismatch: chosen $w, OpenCore.efi $o, boot $b"
    fi
    if [ "$CFG" = KEEP ] && [ "$BUILD" = release ]; then
        echo "The kept config.plist still decides logging and verbose text (Misc > Debug > Target, -v in boot-args)."
    fi
    return 0
}

# efitrim (on request): an install carries only the kexts its config.plist loads (Kernel > Add entries that are on, by
# top bundle); every other kext of the tree stays in the package. A config this parser cannot read gives no list, and
# then the whole tree is copied as before. Gate: tools/devopts/check_efi_fit.py.
cfg_kexts() {        # cfg_kexts config.plist -> the top-level kexts its enabled Kernel > Add entries load, one per line
    LC_ALL=C awk '
        function val(s) { sub(/^[ \t]*<[a-z]+>/, "", s); sub(/<\/[a-z]+>[ \t]*$/, "", s); return s }
        /^[ \t]*<key>/ { k = val($0); if (d >= 1) { lk[d] = k; asec[d] = "" } pend = k; next }
        /^[ \t]*<array>/ { asec[d] = pend; pend = ""; next }
        /^[ \t]*<dict>/ { d++; top[d] = (d >= 2 ? lk[1] : ""); sec[d] = asec[d - 1]; en = ""; bp = ""; pend = ""; next }
        /^[ \t]*<\/dict>/ {
            if (d == 3 && top[d] == "Kernel" && sec[d] == "Add" && en == "true" && bp != "") {
                sub(/\/.*$/, "", bp); if (!(bp in seen)) { seen[bp] = 1; print bp } }
            d--; next }
        pend == "BundlePath" && /<string>/ { bp = val($0) }
        pend == "Enabled" { en = ($0 ~ /<true\/>/) ? "true" : "false" }
        { pend = "" }' "$1" 2>/dev/null
}
efi_kb() {           # efi_kb config.plist -> KB that config's copy of $TS/EFI needs
    local k n list
    list=$(cfg_kexts "$1")
    if [ -z "$list" ] || [ ! -d "$TS/EFI/OC/Kexts" ]; then kb "$TS/EFI"; return 0; fi
    n=$(( $(kb "$TS/EFI") - $(kb "$TS/EFI/OC/Kexts") ))
    for k in $list; do [ -d "$TS/EFI/OC/Kexts/$k" ] && n=$((n + $(kb "$TS/EFI/OC/Kexts/$k"))); done
    echo "$n"
}
efi_copy() {         # efi_copy config.plist: $TS/EFI to $MP/EFI with only the kexts that config loads; 1 = a copy failed
    local f list
    list=$(cfg_kexts "$1")
    if [ -z "$list" ] || [ ! -d "$TS/EFI/OC/Kexts" ]; then $W cp -R $CPX "$TS/EFI" "$MP/"; return $?; fi
    $W mkdir -p "$MP/EFI/OC/Kexts" || return 1
    for f in "$TS/EFI"/* "$TS/EFI/OC"/*; do
        case $f in
            "$TS/EFI/OC"|"$TS/EFI/OC/Kexts") ;;
            "$TS/EFI/OC"/*) $W cp -R $CPX "$f" "$MP/EFI/OC/" || return 1 ;;
            *) $W cp -R $CPX "$f" "$MP/EFI/" || return 1 ;;
        esac
    done
    for f in $list; do
        [ -d "$TS/EFI/OC/Kexts/$f" ] || continue          # a kext from another tree: copy_xrefs brings it
        $W cp -R $CPX "$TS/EFI/OC/Kexts/$f" "$MP/EFI/OC/Kexts/" || return 1
    done
    log "efitrim: $(echo $list | wc -w | tr -d ' ') kexts the config loads, of $(ls "$TS/EFI/OC/Kexts" | wc -l | tr -d ' ') in the tree"
    return 0
}
efi_kexts_sync() {   # Config only: add the kexts the new config loads that $MP lacks (before the config goes over), or
    local f list     # with "drop" remove the ones this tree has that the config does not load (after); others' stay
    list=$(cfg_kexts "$1")
    [ -n "$list" ] && [ -d "$TS/EFI/OC/Kexts" ] && [ -d "$MP/EFI/OC/Kexts" ] || return 0
    if [ "$2" = drop ]; then
        for f in "$MP/EFI/OC/Kexts"/*.kext; do
            f=${f##*/}
            [ -d "$TS/EFI/OC/Kexts/$f" ] || pool_same "$f" || continue       # devopts-8730: or the pool's
            in_list "$f" "$(echo $list)" || $W rm -rf "$MP/EFI/OC/Kexts/$f"
        done
        return 0
    fi
    for f in $list; do
        kext_need "$f" || continue
        [ -d "$MP/EFI/OC/Kexts/$f" ] && echo "$f on $P was only partly there (an earlier copy was cut off): it is copied again."
        swap_in "$TS/EFI/OC/Kexts/$f" "$MP/EFI/OC/Kexts/$f" || return 1
    done
    return 0
}
efi_kexts_ok() {     # every kext the installed config loads from this tree is on $MP
    local f list
    list=$(cfg_kexts "$1")
    for f in $list; do
        [ -d "$TS/EFI/OC/Kexts/$f" ] || continue
        [ -d "$MP/EFI/OC/Kexts/$f" ] || { echo "$f, which the config loads, is not on $P."; return 1; }
    done
    return 0
}
prune_backups() {    # owner 17 Dec: only the 3 newest EFI backups of each partition (this system's $BK and the target; 1530l: never other systems' volumes)
    local d
    for d in "$BK"; do
        [ -d "$d" ] || continue
        ( cd "$d" && ls -d EFI-*-[0-9]* config-*-[0-9]*.plist 2>/dev/null ) | LC_ALL=C sort -r | LC_ALL=C awk '
            { k = $0; sub(/-[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9]-[0-9][0-9][0-9][0-9][0-9][0-9](\.zip|\.plist)?$/, "", k)
              if (k != $0 && substr($0, length(k) + 2, 4) + 0 >= 2025 && ++n[k] > 3) print }' |   # bkprune1: a reset clock's date says nothing
        while IFS= read -r f; do rm -rf "$d/$f" 2>/dev/null && log "old backup removed: $d/$f"; done
    done
    ( cd "$MP" 2>/dev/null && ls -d EFI-backup-[0-9]* 2>/dev/null ) | LC_ALL=C sort -r | LC_ALL=C awk 'substr($0, 12, 4) + 0 >= 2025 && ++n > 3' |
        while IFS= read -r f; do $W rm -rf "$MP/$f" && log "old backup removed: $MP/$f"; done
    # OpenCore logs and other log leftovers are never touched here (owner 17 Dec): Collect Logs cleans those up
    return 0
}

# OC_KEYS_AWK [-v tmpl=1] plist: one line per value, "path<TAB>type<TAB>value" (see oc_newkeys)
OC_KEYS_AWK='
# keys.awk [-v tmpl=1] plist: one line per value, "path<TAB>type<TAB>value", in document order. Skips PlatformInfo (all but
# Generic DeviceColors: serials stay the kept ones), NVRAM, DeviceProperties. tmpl=1: elements of an array show as index "#" (first element only, later ones skipped), for templates.
BEGIN { RS = "<"; d = 0 }
function emit(t, v,   p) {
    if (d == 0) return
    if (ctype[d] == "dict") { p = cpath[d] ":" key; key = "" } else {
        if (tmpl) { if (cidx[d] > 0) { skip = 1 } ; p = cpath[d] ":#" } else p = cpath[d] ":" cidx[d]
        cidx[d]++ }
    path = p
    skip2 = (path ~ /^:(PlatformInfo|NVRAM|DeviceProperties)(:|$)/ && path !~ /^:PlatformInfo(:Generic(:DeviceColors)?)?$/)
    if (!skip && !skip2 && !inskip) printf "%s\t%s\t%s\n", p, t, v
}
{
    tag = $0; txt = ""
    i = index(tag, ">"); if (i) { txt = substr(tag, i + 1); tag = substr(tag, 1, i - 1) }
    if (tag ~ /^[?!]/ || tag == "plist version=\"1.0\"" || tag ~ /^plist/ || tag == "/plist") next
    if (tag == "key") { key = txt; gsub(/&lt;/, "<", key); gsub(/&gt;/, ">", key); gsub(/&amp;/, "\\&", key); next }
    if (tag == "/key" ) next
    if (tag == "dict" || tag == "array") {
        if (d == 0) { d = 1; ctype[1] = tag; cpath[1] = ""; cidx[1] = 0; next }
        skip = 0; emit(tag, ""); d++; ctype[d] = tag; cpath[d] = path; cidx[d] = 0
        sk[d] = (skip || skip2 || inskip); if (sk[d]) inskip++; next
    }
    if (tag == "dict/" || tag == "array/") { skip = 0; emit(substr(tag, 1, length(tag) - 1), ""); next }
    if (tag == "/dict" || tag == "/array") { if (sk[d]) inskip--; d--; next }
    if (tag == "true/" || tag == "false/") { skip = 0; emit("bool", substr(tag, 1, length(tag) - 1)); next }
    if (tag ~ /^(string|integer|real|data|date)$/) { val = txt; vt = tag; next }
    if (tag ~ /^(string|integer|real|data|date)\/$/) { skip = 0; emit(substr(tag, 1, length(tag) - 1), ""); next }
    if (tag ~ /^\/(string|integer|real|data|date)$/) {
        if (vt == "data") gsub(/[ \t\r\n]/, "", val); else { gsub(/\n/, " ", val); gsub(/&lt;/, "<", val); gsub(/&gt;/, ">", val); gsub(/&amp;/, "\\&", val) }
        skip = 0; emit(vt, val); next
    }
}

'
# OC_MISS_AWK have.tsv ref.tsv: what to add (see oc_newkeys)
OC_MISS_AWK='
# miss.awk have.tsv ref.tsv: what to add to the kept config so it has every key the package own config has.
# have.tsv = keys.awk of the kept config; ref.tsv = keys.awk -v tmpl=1 of the package config. Prints "path<TAB>type<TAB>value"
# in an order PlistBuddy can add. Never lists a key the kept config has. Entry keys (A:#:K) go to every dict entry of A
# with the empty value (false, 0, empty; Arch Any), as OpenCore reads a missing entry key, never the value of another entry.
BEGIN { FS = OFS = "\t" }
FNR == NR { have[$1] = $2; if ($1 ~ /:[0-9]+$/) { a = $1; sub(/:[0-9]+$/, "", a); n[a]++ } next }
{
    p = $1; par = p; sub(/:[^:]*$/, "", par)
    if (p !~ /#/) {
        if (p in have) next
        if (par != "" && !(par in have) && !(par in added)) next
        if (have[par] == "array" || added[par] == "array") next
        added[p] = $2; print; next
    }
    if (p !~ /^[^#]*:#:[^:#]+$/ || $2 == "dict" || $2 == "array") next
    a = p; sub(/:#:.*/, "", a); k = p; sub(/.*:#:/, "", k)
    if (have[a] != "array") next
    for (i = 0; i < n[a]; i++) {
        e = a ":" i
        if (have[e] != "dict" || ((e ":" k) in have)) continue
        print e ":" k, $2, ($2 == "bool" ? "false" : $2 == "integer" ? "0" : k == "Arch" ? "Any" : "")
    }
}

'
# 1530l OCV (same contract as the E6230's e6230-ocv1 ocv_check): OpenCore's own ocvalidate on the config that is about to
# be written. One line OCV<TAB>rc<TAB>version<TAB>first error|ok. rc 0 ok; rc 1 errors: asks OCV_FORCE (window: @@ASK OCV_FORCE)
# and stops unless EFI5920G_OCV_FORCE=1 / EFI5920G_ANSWER_OCV_FORCE=yes; rc 2 cannot run here (no checker for that OpenCore,
# OS X older than 10.9, wrong CPU): a note, the install goes on. EFI5920G_PLAN_ONLY: the line only, never a stop.
ocv_ver() { if [ -n "$MOREID" ]; then more_oc "$MOREID"; else echo 1.0.9; fi; }
ocv_check() {       # ocv_check config: 0 go on, 1 stop (brcm-1e: Extras/ocvalidate/oc-config-check.sh is the one checker)
    local c=$1 ov o r e h=""
    ov=$(ocv_ver)
    for h in "$ORIGSRC/Extras/ocvalidate/oc-config-check.sh" "$SRC/Extras/ocvalidate/oc-config-check.sh" ""; do [ -f "$h" ] && break; done
    if [ -z "$h" ]; then printf 'OCV\t2\t%s\t%s\n' "$ov" "no oc-config-check.sh in this folder"; log "ocv: rc 2, no helper"; return 0; fi
    o=$(OCV_LINE_ONLY=1 EFI5920G_PLAN_ONLY= sh "$h" "$c" "" "$ov" 2>&1); r=$?
    printf '%s\n' "$o" | sed -n 1p
    printf '%s\n' "$o" | sed 1d | while IFS= read -r e; do log "ocv: $e"; done
    e=$(printf '%s\n' "$o" | sed -n '1s/^OCV	[0-9]	[^	]*	//p')
    log "ocv: rc $r ($ov) $e"
    [ $r = 1 ] || return 0
    [ -n "$EFI5920G_PLAN_ONLY" ] && return 0
    [ "$EFI5920G_OCV_FORCE" = 1 ] && { echo "Installing anyway (EFI5920G_OCV_FORCE=1)."; return 0; }
    yesno "OpenCore's checker (ocvalidate) found errors in this config: $e. Install it anyway?" OCV_FORCE && return 0
    echo "Nothing was written: OpenCore's checker found errors in the new config.plist."
    return 1
}
# rev1: ocv_prep builds the config the install will write (Keep: the old config + oc_newkeys + gpu_keepfix, as install_efi
# did) into OCVCFG and runs ocv_check on it. The run sequence calls it before do_backup / prune_backups (nothing is
# written to the ESP before the check), ocv_plan calls it too, and install_efi copies that same checked file.
OCVCFG=""; OCVDIR=""
ocv_clean() { [ -n "$OCVDIR" ] && rm -rf "$OCVDIR"; OCVDIR=""; OCVCFG=""; }
# a8730g-38 (24 Dec 2026): Aspire 8730G, "HiDPI picker" (pane, Display; Extras, Picker Size 8730G). The choice is UIScale -1 with "HiDPI on" in the
# comment of the picker's driver. A new config gets it from the EFI it replaces. A kept config with -1 and no such comment has the default
# of 24 Dec, nobody's choice: it gets the normal size. Anything unexpected: the config stays as it is, never a reason to stop.
picker_drv() {      # picker_drv config: number of the switched-on 1920x1080 driver, nothing if there is none
    local n=0 p
    [ "$(pbget :UEFI:Output:Resolution "$1")" = 1920x1080 ] || return 0
    while p=$(pbget ":UEFI:Drivers:$n:Path" "$1"); do
        if [ "$p" = PickerMode-8730G.efi ]; then [ "$(pbget ":UEFI:Drivers:$n:Enabled" "$1")" = true ] && echo $n; return 0; fi
        n=$((n + 1))
    done
}
# a8730g-picker-1600 (24 Dec 2026): the standard is OpenCanopy-1600.efi with UIScale 1 (on request).
# With UIScale -1 it draws the double size exactly like OpenCanopy.efi. "HiDPI on" and "Size 1x" (plain OpenCanopy.efi) in the comment are choices.
picker_can() {      # picker_can config: number of the graphical picker's entry, nothing if there is none
    local n=0 p
    while p=$(pbget ":UEFI:Drivers:$n:Path" "$1"); do
        case "$p" in OpenCanopy.efi|OpenCanopy-1600.efi) echo $n; return 0 ;; esac
        n=$((n + 1))
    done
}
picker_look() {     # picker_look config driver-number: hidpi or 1x when that was chosen, else nothing
    case "$(pbget ":UEFI:Drivers:$2:Comment" "$1")" in
        *"HiDPI on"*) [ "$(pbget :UEFI:Output:UIScale "$1")" = -1 ] && echo hidpi ;;
        *"Size 1x"*) echo 1x ;;
    esac
    return 0
}
picker_keep() {
    local o="$MP/EFI/OC/config.plist" c i j k f l p u=1 m="Size 1x"
    [ "$LAPTOP" = a8730g ] && [ -x "$PB" ] && [ -f "$o" ] || return 0
    c=${CFGI:-$CFG}; [ "$CFG" = KEEP ] && c=$OCVCFG
    i=$(picker_drv "$c"); [ -n "$i" ] || return 0
    k=$(picker_can "$c"); [ -n "$k" ] || return 0
    if [ "$CFG" = KEEP ]; then
        if ref_home Drivers/OpenCanopy-1600.efi >/dev/null; then f=OpenCanopy-1600.efi; else f=OpenCanopy.efi; fi
        case "$(picker_look "$c" "$i")" in 1x) return 0 ;; hidpi) pb "Set :UEFI:Drivers:$k:Path $f" "$c"; return 0 ;; esac
        [ "$(pbget :UEFI:Output:UIScale "$c")/$(pbget ":UEFI:Drivers:$k:Path" "$c")" = "1/$f" ] && return 0
        pb "Set :UEFI:Output:UIScale 1" "$c" && pb "Set :UEFI:Drivers:$k:Path $f" "$c" \
            && echo "  Start-up picker: standard size (other sizes: the Acer pane, Display, or Extras, Picker Size 8730G)."
        return 0
    fi
    j=$(picker_drv "$o"); [ -n "$j" ] || return 0
    l=$(picker_look "$o" "$j"); [ -n "$l" ] || return 0
    p=OpenCanopy.efi; [ $l = hidpi ] && { u=-1; m="HiDPI on"; p=$(pbget ":UEFI:Drivers:$k:Path" "$c"); }
    f="${RUNTMP:-/tmp}/5920g-config-picker.$$.plist"
    [ "$c" = "$f" ] && return 0
    if cp "$c" "$f" && pb "Set :UEFI:Output:UIScale $u" "$f" && pb "Set :UEFI:Drivers:$k:Path $p" "$f" \
        && pb "Set :UEFI:Drivers:$i:Comment Picker at 1920x1080. $m. Change: Extras, Picker Size 8730G" "$f" \
        && [ "$(pbget :UEFI:Output:UIScale "$f")" = $u ] && [ "$(picker_look "$f" "$i")" = $l ]; then
        CFGI=$f; echo "  Start-up picker: the size you chose stays ($m), as in the EFI on $P."
    else
        rm -f "$f"; echo "  Start-up picker: the size you chose could not be carried over. Choose it again in the Acer pane, Display."
    fi
    return 0
}
picker_state() {    # the pane reads these without a password: HiDPI on, off or none, and the look. Only for the disk this system started from
    local i k s=none l=none c="$MP/EFI/OC/config.plist" d="/Library/Application Support/Acer5920G"
    [ "$LAPTOP" = a8730g ] && [ -x "$PB" ] && [ -f "$c" ] && [ -n "$WHOLE" ] && [ "$WHOLE" = "$SYSDISK" ] || return 0
    if grep PickerMode-8730G.efi "$c" >/dev/null; then
        s=off; l=800; i=$(picker_drv "$c"); k=$(picker_can "$c")
        if [ -n "$i" ]; then
            l=1x; [ -n "$k" ] && [ "$(pbget ":UEFI:Drivers:$k:Path" "$c")" = OpenCanopy-1600.efi ] && l=1600
            [ "$(pbget :UEFI:Output:UIScale "$c")" = -1 ] && { s=on; l=hidpi; }
        fi
    fi
    $SUDON mkdir -p "$d" 2>/dev/null
    for k in "picker-hidpi $s" "picker-look $l"; do
        echo "${k#* }" | $SUDON tee "$d/${k%% *}" >/dev/null 2>&1 && $SUDON chmod 644 "$d/${k%% *}" 2>/dev/null ||
            log "could not write the picker's size for the pane"
    done
    return 0
}
ocv_prep() {        # 0 go on (OCVCFG set), 1 stop
    local d t q=/dev/stdout
    [ -n "$EFI5920G_PLAN_ONLY" ] && q=/dev/null     # rev1b: plan mode prints the OCV line only
    ocv_clean
    [ "$CFG" = KEEP ] || { picker_keep; smbios_on; } > $q     # a8730g-38, smbios17
    if [ "$CFG" != KEEP ]; then OCVCFG=${CFGI:-$CFG}; ocv_check "$OCVCFG"; return; fi
    OCVDIR=$(mktemp -d /tmp/5920g-ocv.XXXXXX 2>/dev/null) ||
        { OCVDIR=""; printf 'OCV\t2\t%s\t%s\n' "$(ocv_ver)" "no temporary folder for the kept config"; echo "Nothing was written: no temporary folder for the kept config.plist."; return 1; }
    chmod 700 "$OCVDIR" ||
        { ocv_clean; printf 'OCV\t2\t%s\t%s\n' "$(ocv_ver)" "no private temporary folder for the kept config"; echo "Nothing was written: the temporary folder for the kept config.plist could not be made private."; return 1; }
    OCVCFG=$OCVDIR/config.plist                 # on_exit removes OCVDIR (any return, Ctrl-C)
    cp "$MP/EFI/OC/config.plist" "$OCVCFG" ||
        { printf 'OCV\t2\t%s\t%s\n' "$(ocv_ver)" "the kept config.plist could not be copied"; ocv_clean; echo "Nothing was written: the config.plist on $P could not be copied to be checked."; return 1; }
    oc_newkeys "$OCVCFG" "$TS/EFI/OC/config.plist" > $q ||
        echo "Note: the kept config.plist could not be filled in with the package's new keys; it is checked as it is." > $q
    d="$TS/EFI/OC/config.plist"                 # the package's own config for this laptop and tree (none: warn only)
    if [ "${LAPTOP:-a5920g}" != a5920g ]; then d=EFI; [ "$TS" != "$SRC" ] && d=${TS##*/}; d="$ORIGSRC/LAPTOPS/$LAPTOP/$d/config.plist"; fi
    [ -f "$d" ] || d=${d%.plist}-mbp51.plist      # gpu-keep-4: the MacBookPro5,1 laptops have only this one
    t=$(tree_on_target); [ -z "$t" ] || [ "$TS" = "$SRC/$t" ] || d=""      # the kept config's own tree is not in this package
    [ -x "$PB" ] && gpu_keepfix "$OCVCFG" "$d" > $q
    [ -x "$PB" ] && gpu_nvcapfix "$OCVCFG" > $q     # hdmi-1: old 5920G NVCAP (HDMI marked as TV out)
    [ -x "$PB" ] && gpu_hdmidvi "$OCVCFG" > $q      # hdmi-2: HDMI as DVI
    picker_keep > $q                                # a8730g-38
    smbios_on "$d" > $q                             # smbios17
    ocv_check "$OCVCFG" || { ocv_clean; return 1; }
}
# smbios17 (5920G, 29 Dec): without PlatformInfo > UpdateDataHub and UpdateSMBIOS no Mac system starts ("tsc_init: EFI not
# supported!"). No tool of ours switches them off; a config edited by hand or in another app can have them off or missing.
# Every config about to be written gets them back on. Not the hardware dump stick (off on purpose), nor one without Automatic.
smbios_on() {       # smbios_on [the package's own config]: OCVCFG when keeping, else CFGI
    local c=${CFGI:-$CFG} f k n=0
    [ "$CFG" = KEEP ] && c=$OCVCFG
    [ -x "$PB" ] && [ -f "$c" ] && [ "$(pbget :PlatformInfo:Automatic "$c")" = true ] || return 0
    [ -z "$(pbget ":NVRAM:Add:$NVGUID:boot-args" "$c")" ] && grep LaptopDumpDrv.efi "$c" >/dev/null && return 0
    if [ "$(pbget :PlatformInfo:UpdateDataHub "$c")/$(pbget :PlatformInfo:UpdateSMBIOS "$c")" != true/true ]; then
        f=$c
        [ "$CFG" = KEEP ] || { f="${RUNTMP:-/tmp}/5920g-config-smbios.$$.plist"; cp "$c" "$f" 2>/dev/null; }
        for k in UpdateDataHub UpdateSMBIOS; do
            pbset ":PlatformInfo:$k" "$f" true bool; [ "$(pbget ":PlatformInfo:$k" "$f")" = true ] && n=$((n + 1))
        done
        if [ $n = 2 ]; then
            [ "$CFG" = KEEP ] || CFGI=$f
            echo "  Start-up settings: UpdateDataHub and UpdateSMBIOS were off. They are on again: no Mac system starts without them."
            log "smbios17: UpdateDataHub and UpdateSMBIOS switched on"
        else
            echo "  Start-up settings: UpdateDataHub and UpdateSMBIOS are off in this config and could not be switched on. No Mac system starts like that: install again with a new config."
        fi
    fi
    # the 10.4 entries (MinKernel 8.x), some of which 10.5 and 10.6 use too: all gone from a kept config = say so, put nothing back
    if [ "$CFG" = KEEP ] && [ -f "$1" ] && grep -A1 '>MinKernel<' "$1" | grep '>8\.' >/dev/null && ! grep -A1 '>MinKernel<' "$c" | grep '>8\.' >/dev/null; then
        echo "  Kept config: every driver entry that begins with Mac OS X 10.4 is gone from it. 10.5 and 10.6 need some of them too. Replace the config to get them back."
        log "smbios17: no MinKernel 8.x entry in the kept config"
    fi
    return 0
}
ocv_plan() {        # EFI5920G_PLAN_ONLY: the OCV line for the config the install would write
    if [ "$CFG" = KEEP ] && [ ! -f "$MP/EFI/OC/config.plist" ]; then return 0; fi
    ocv_prep; ocv_clean
    return 0
}
oc_newkeys() {       # oc_newkeys config ref: a kept config gets every key the package's own config (ref) has and it lacks, so an
    # older config (1.0.6, 0.9.x ...) still validates and boots with the package's newer OpenCore. Only missing keys are added,
    # with the package config's value (entry keys such as Drivers HideVerbose get the empty value: false, 0, ""); no existing value is ever changed.
    # PlatformInfo (serials), NVRAM and DeviceProperties are left as they are, except PlatformInfo Generic DeviceColors.
    local f=$1 r=$2 t p ty v n=0 tab
    [ -f "$r" ] && [ -f "$f" ] || return 0
    t=${RUNTMP:-/tmp}/5920g-ockeys.$$; tab=$(printf '\t')
    LC_ALL=C awk "$OC_KEYS_AWK" "$f" > "$t.have" && LC_ALL=C awk -v tmpl=1 "$OC_KEYS_AWK" "$r" > "$t.ref" &&
        LC_ALL=C awk "$OC_MISS_AWK" "$t.have" "$t.ref" > "$t.add" || { rm -f "$t".*; return 0; }
    while IFS="$tab" read -r p ty v; do
        case $p in *" "*|*"'"*) continue ;; esac
        case $ty in
            dict|array) pb "Add $p $ty" "$f" ;;
            bool|integer|real) pb "Add $p $ty $v" "$f" ;;
            string) case $v in *"'"*) continue ;; esac; pb "Add $p string '$v'" "$f" ;;
            data) if [ -z "$v" ]; then pb "Add $p data" "$f"
                  else printf '%s' "$v" | openssl base64 -d -A > "$t.bin" 2>/dev/null && pb "Import $p $t.bin" "$f"; fi ;;
            *) continue ;;
        esac && n=$((n + 1)) && log "kept config: added $p ($ty)"
    done < "$t.add"
    rm -f "$t".*
    [ $n -gt 0 ] && echo "  Kept config: added $n setting(s) the new OpenCore needs (nothing it already had was changed)."
    return 0
}

config_room() {      # more-dump-3: Config only: room for the files, kexts and config it adds, before anything is written
    local need=0 free d r f cfg=${CFGI:-$CFG}
    [ -n "$SWAPBIN" ] && [ "$BUILD" = debug ] && need=1024          # the Debug binaries are about 600 KB bigger than the Release ones
    while IFS='|' read -r d r; do [ -n "$d" ] && need=$((need + $(kb "$d"))); done <<EOF
$XREFS
EOF
    for f in $(cfg_kexts "$cfg"); do
        kext_need "$f" || continue
        case "$XREFS
" in *"|Kexts/$f
"*) continue ;; esac                                  # counted above
        need=$((need + $(kb "$TS/EFI/OC/Kexts/$f")))
    done
    [ $need -gt 0 ] && need=$((need + 960))             # a wide margin only when something is added
    need=$((need + 64 + $(kb "$cfg")))
    free=$(freekb "$MP")
    [ "$free" -ge "$need" ] && return 0
    echo "There is not enough room on $P: this needs $need KB and $free KB is free. The EFI on it was not changed. Remove other files from $P, then try again."
    pool_hint
    return 1
}

install_efi() {
    local need free old oldkb kept d icfg
    kept=""
    [ -n "$OCVCFG" ] || ocv_prep || return 1    # rev1: normally done (and checked) before the backup
    [ "$CFG" = KEEP ] && kept=$OCVCFG
    icfg=${kept:-${CFGI:-$CFG}}
    [ "$MODE" = replace ] || swap_recover || return 1
    if [ "$MODE" = config ]; then
        config_room || return 1
        if [ -n "$SWAPBIN" ]; then swap_binaries || return 1; fi
        efi_kexts_sync "${CFGI:-$CFG}" || return 1
        copy_xrefs || return 1
        $W cp $CPX "${CFGI:-$CFG}" "$MP/EFI/OC/config.plist" || return 1
        cmp -s "${CFGI:-$CFG}" "$MP/EFI/OC/config.plist" || { echo "config.plist on $P does not match after the copy: $P may be failing or full. Try again, or use another stick."; return 1; }
        efi_kexts_sync "${CFGI:-$CFG}" drop
        return 0
    fi
    need=$(($(efi_kb "$icfg") + 1024))
    while IFS='|' read -r d old; do [ -n "$d" ] && need=$((need + $(kb "$d"))); done <<EOF
$XREFS
EOF
    old=""
    free=$(freekb "$MP")
    oldkb=$(($(kb "$MP/EFI/OC") + $(kb "$MP/EFI/BOOT")))
    old=""
    if [ $((free + oldkb)) -lt "$need" ]; then
        echo "There is not enough room on $P: the EFI needs $((need / 1024)) MB and $(((free + oldkb) / 1024)) MB is free. Remove other files from $P, or use a bigger partition."
        pool_hint
        return 1
    fi
    if [ "$MODE" = replace ] && { [ -d "$MP/EFI/OC" ] || [ -d "$MP/EFI/BOOT" ]; }; then
        if [ "$BACKUP" = target ]; then old="$MP/EFI-backup-$STAMP"; else old="$MP/EFI.old-$STAMP"; fi
        if [ "$free" -lt "$need" ]; then
            if [ "$BACKUP" = target ]; then
                echo "There is not enough room on $P to keep the old EFI there. Choose \"Back up to $this\" instead."
                return 1
            fi
            echo "There is no room to keep the old OC and BOOT folders while the new ones are copied."
            yesno "Delete them first?" DELETE_OLD_EFI || return 1
            $W rm -rf "$MP/EFI/OC" "$MP/EFI/BOOT" || return 1
            old=""
        else
            $W mkdir -p "$old" || return 1
            for d in OC BOOT; do
                if [ -d "$MP/EFI/$d" ]; then
                    $W mv "$MP/EFI/$d" "$old/$d" || { echo "EFI/$d could not be moved aside, so nothing was replaced. Run First Aid on $P in Disk Utility, then try again."; restore_old "$old"; return 1; }
                fi
            done
        fi
    fi
    echo "Copying $TREENAME ($(($(efi_kb "$icfg") / 1024)) MB: the kexts this config loads) to ${P}…"
    if efi_copy "$icfg" && copy_xrefs; then      # deep2 a: + what the config loads from other trees
        clean_fat
        if [ -n "$kept" ]; then
            $W cp $CPX "$kept" "$MP/EFI/OC/config.plist"
        elif [ "${CFGI:-$CFG}" != "$TS/EFI/OC/config.plist" ]; then
            $W cp $CPX "${CFGI:-$CFG}" "$MP/EFI/OC/config.plist"
        fi
        sync
        if verify_efi && efi_kexts_ok "$icfg" && cmp -s "$icfg" "$MP/EFI/OC/config.plist"; then
            if [ -n "$old" ] && [ "$BACKUP" = target ]; then
                echo "Kept the old OC and BOOT folders on $P in $(basename "$old")."
            elif [ -n "$old" ]; then
                $W rm -rf "$old"
            fi
            [ -n "$kept" ] && ocv_clean
            return 0
        fi
    fi
    echo "The new EFI did not copy completely to $P: it may be failing or full."
    if [ -n "$old" ]; then
        echo "Putting the old OC and BOOT folders back…"
        $W rm -rf "$MP/EFI/OC" "$MP/EFI/BOOT"
        restore_old "$old"
    fi
    return 1
}

restore_old() {      # move OC / BOOT back from the set-aside folder
    local d
    for d in OC BOOT; do
        [ -d "$1/$d" ] && $W mv "$1/$d" "$MP/EFI/$d"
    done
    $W rmdir "$1" 2>/dev/null
}

install_boot_file() {
    $W cp $CPX "$(lbdir)/boot" "$MP/boot" || return 1
    $W rm -f "$MP/._boot"
    cmp -s "$(lbdir)/boot" "$MP/boot" || { echo "The 'boot' file on $P does not match after the copy: $P may be failing. Try again, or use another stick."; return 1; }
    echo "Installed the 'boot' file ($(fsize "$MP/boot") bytes)."
}

write_sector() {     # write_sector file device: one 512-byte sector; dd's own error is shown and kept in WERR
    local err
    WERR=""
    if err=$(sudo dd if="$1" of="$2" bs=512 count=1 conv=notrunc 2>&1); then return 0; fi
    WERR=$(echo "$err" | head -1)
    WERR=${WERR#dd: }
    echo "  dd to ${2#"$DEVDIR"/}: $WERR"
    return 1
}

bfail() { echo "$*"; log "boot sectors: $*"; }    # a boot sector failure: on screen and in the install log

same_bytes() {       # same_bytes fileA fileB offset count: are those bytes equal in both (1529j)
    [ "$(dd if="$1" bs=1 skip="$3" count="$4" 2>/dev/null | od -An -v -tx1 | tr -d ' \n')" = \
      "$(dd if="$2" bs=1 skip="$3" count="$4" 2>/dev/null | od -An -v -tx1 | tr -d ' \n')" ]
}

write_retry() {      # write_sector with up to four tries (1529j): a node that is not back yet after the kernel re-read
    local i=0        # the partition table, or a volume the system mounted again in between
    while :; do
        write_sector "$1" "$2" && return 0
        case $WERR in *[Nn]ot\ permitted*|*[Pp]ermission\ denied*|*[Ii]nvalid\ argument*) return 1 ;; esac
        i=$((i + 1))
        [ $i -ge 4 ] && return 1
        echo "  Trying again in 2 seconds ($i of 3)…"
        sleep 2
        [ -e "$2" ] || diskutil list "$WHOLE" >/dev/null 2>&1
        [ -n "$(mount_point "$P")" ] && { diskutil unmount "$P" >/dev/null 2>&1 || sudo diskutil unmount force "$P" >/dev/null 2>&1; }
    done
}

sector_size_ok() {   # boot0 / boot1f32 are 512-byte sector code; BIOS boot from a 4K-sector disk is not possible
    local b
    b=$(dinfo "$WHOLE" 'Device Block Size')
    b=${b%% *}
    if [ -n "$b" ] && [ "$b" != 512 ]; then
        echo "The boot code cannot go on $WHOLE: it has $b-byte sectors, and the BIOS boot code (boot0, boot1f32) only works"
        echo "on disks with 512-byte sectors. Use another stick, or another USB case for this disk."
        return 1
    fi
    b="$(dinfo "$WHOLE" 'Read-Only Media')$(dinfo "$WHOLE" 'Media Read-Only')"
    case $b in
        Yes*) echo "The boot sectors of $WHOLE cannot be written: it is read-only. Slide its write-protect switch or SD card lock off, replug it, then try again."; return 1 ;;

    esac
    return 0
}

apfs_on() {          # the APFS containers whose physical store is a partition of disk $1 (their volumes hold it open)
    diskutil list "$1" 2>/dev/null | awk '$2 == "Apple_APFS" && $3 == "Container" && $4 ~ /^disk[0-9]+$/ {print $4}'
}

disk_mounted() {     # is any volume of $WHOLE (or of an APFS container on it) still mounted?
    local c
    mount | grep -q "^/dev/${WHOLE}s[0-9][0-9]* " && return 0
    for c in $(apfs_on "$WHOLE"); do
        mount | grep -q "^/dev/${c}s[0-9][0-9]* " && return 0
    done
    return 1
}

mounted_list() { mount | sed -n "s|^/dev/\(${WHOLE}s[0-9]*\) on \(.*\) (.*| \1 at \2|p" | tr '\n' ' '; }

free_disk() {        # unmount every volume of $WHOLE before raw writes to it; FREE_WHY = why not, when that fails
    local c out
    FREE_WHY=""
    for c in $(apfs_on "$WHOLE"); do
        diskutil unmountDisk "$c" >/dev/null 2>&1 || sudo diskutil unmountDisk "$c" >/dev/null 2>&1 \
            || sudo diskutil unmountDisk force "$c" >/dev/null 2>&1
    done
    out=$(diskutil unmountDisk "$WHOLE" 2>&1) || out=$(sudo diskutil unmountDisk "$WHOLE" 2>&1)
    disk_mounted || return 0
    if [ "$WHOLE" != "$SYSDISK" ]; then
        echo "A volume of $WHOLE is still in use ($(echo "$out" | tail -1)): unmounting it by force…"
        out=$(sudo diskutil unmountDisk force "$WHOLE" 2>&1)
        disk_mounted || return 0
    fi
    FREE_WHY=$(echo "$out" | tail -1)
    [ -n "$FREE_WHY" ] || FREE_WHY="still mounted:$(mounted_list)"
    return 1
}

boot_hint() {        # what to do about a refused raw write (WERR = dd's error)
    if [ "$WHOLE" = "$SYSDISK" ] && [ "$DARWIN" -ge 15 ] 2>/dev/null; then
        case $WERR in *[Nn]ot\ permitted*)       # 1529j
            echo "OS X 10.11 and later (System Integrity Protection) let nothing write the boot code of the disk the system"
            echo "started from. Start Mac OS X 10.6 - 10.10 on $this, or the installer stick, and install again from there."
            echo "The EFI folder itself is installed; only the boot code is missing or older than this package's."
            return 0 ;;
        esac
    fi
    if [ "$WHOLE" = "$SYSDISK" ]; then
        echo "$WHOLE is the disk $this started from: its boot sectors cannot be written while it is in use."
        echo "Start from another disk (the installer stick, another system) and install again from there."
        return 0
    fi
    case $WERR in
        *[Bb]usy*)
            echo "Something still holds $WHOLE open${FREE_WHY:+ ($FREE_WHY)}: close Finder windows and apps that use its"
            echo "volumes, wait for Spotlight to finish with a freshly made installer, or unplug and replug the stick, then try again." ;;
        *[Pp]ermission\ denied*)
            echo "The disk refused the write: it is read-only (a write-protect switch on the stick, the SD card's lock, or a"
            echo "disk the system opened read-only). Unlock it, replug it, then try again. (Permission denied)" ;;
        *[Nn]ot\ permitted*)
            echo "macOS refused the raw write: the app this runs in has no Full Disk Access. Turn it on in System Settings >"
            echo "Privacy & Security > Full Disk Access, quit and reopen the app, then try again. (Operation not permitted)" ;;
        *[Ii]nvalid\ argument*)
            echo "The disk refused a 512-byte write: it probably has 4K sectors (a BIOS cannot start from it). Use another stick." ;;
    esac
    return 0
}

check_sector() {     # check_sector file device [bytes]: read the sector back and compare (all of it, or the first N bytes)
    local n=${3:-512}
    dd if="$1" of="$1.cmp" bs="$n" count=1 2>/dev/null
    sudo dd if="$2" bs=512 count=1 2>/dev/null | dd bs="$n" count=1 2>/dev/null | cmp -s - "$1.cmp"
}

remount_after() {    # bring the volumes back after raw writes; sets MP for the target
    [ -n "$UNMOUNTED_DISK" ] && { diskutil mountDisk "$WHOLE" >/dev/null 2>&1 || sudo diskutil mountDisk "$WHOLE" >/dev/null 2>&1; }
    # 1530g Other Systems: free_disk also unmounted the APFS containers on $WHOLE (other systems' volumes); mount them again
    [ -n "$UNMOUNTED_DISK" ] && for c in $(apfs_on "$WHOLE"); do diskutil mountDisk "$c" >/dev/null 2>&1 || sudo diskutil mountDisk "$c" >/dev/null 2>&1; done
    try_mount
}

# bootlive1: the disk the system runs from, when that system does not allow the write (10.11+), or it failed: the new sector and
# a small script go to the top folder of the disk (only administrators can write there, so nobody else can plant a link or
# a script); one line typed in a stick's installer Terminal then writes it (Extras/ssdboot).
ROOTDIR=""           # "" = /
root_own() {         # a real file or folder of root's: not a link
    [ ! -L "$1" ] && [ "$(ls -ldn "$1" 2>/dev/null | awk '{print $3}')" = 0 ]
}
ssdboot_ready() {    # ssdboot_ready <folder with mbr.new and mbr.orig>
    local a=$ROOTDIR/ssdboot b=$ROOTDIR/ssdboot.d f why=""
    BOOT0_LEFT=1
    for f in "$a" "$b"; do
        if [ -L "$f" ]; then why="$f is a link"; elif [ -e "$f" ] && ! root_own "$f"; then why="$f does not belong to the system"; fi
    done
    [ -f "$ORIGSRC/Extras/ssdboot" ] || why="Extras/ssdboot is missing"
    [ -z "$SYSSTORE" ] || why="an APFS system"
    if [ -z "$why" ]; then
        sudo rm -rf "$a" "$b"
        if sudo mkdir -m 755 "$b" 2>/dev/null && root_own "$b" &&
            sudo cp "$1/mbr.new" "$1/mbr.orig" "$(command -v cmp)" "$b/" && sudo cp "$ORIGSRC/Extras/ssdboot" "$a" && sudo chmod 755 "$a" &&
            root_own "$a" && cmp -s "$1/mbr.new" "$b/mbr.new" && cmp -s "$1/mbr.orig" "$b/mbr.orig" && cmp -s "$ORIGSRC/Extras/ssdboot" "$a"; then
            BOOT0_LEFT=2
        else why="the top folder of the disk could not be written"; fi
    fi
    log "boot sectors: boot0 still missing on $WHOLE (/ssdboot ready: $([ $BOOT0_LEFT = 2 ] && echo yes || echo "no, $why"))"
}
boot0_left_text() {  # the end of a run that left boot0 out: never "done"; EFI5920G:NEXT=bootsector is for Install Acer EFI
    echo
    echo "ONE MORE STEP: the new EFI is on $P, but $WHOLE does not start by itself yet. Its boot code could not be written"
    if [ "$BOOT0_LEFT" = 2 ]; then
        echo "while $this runs from it. Start a Mac OS X installer from a USB stick, open Utilities > Terminal, type this and press Return:"
        echo "    sh /Volumes/*/ssdboot"
    else
        echo "while $this runs from it. Start from the installer stick or another system and install again from there."
    fi
    echo "EFI5920G:NEXT=bootsector"
}

# drives1 (24 Dec 2026): OpenDuet finds the drive it was started from by the 14 random bytes at 496 of the partition's boot
# sector. All zero (a plain copy of boot1f32) or the same on two drives (a cloned EFI): "BOOT MISMATCH!", and the first drive
# with an OpenCore wins, whichever was started.
pbr_id() { dd if="$1" bs=1 skip=496 count=14 2>/dev/null | od -An -v -tx1 | tr -d ' \n'; }
pbr_id_ok() {        # pbr_id_ok <folder with pbr.orig>: not zero, and on no other EFI or FAT32 partition
    local id d
    id=$(pbr_id "$1/pbr.orig")
    case $id in *[1-9a-f]*) ;; *) log "boot sectors: the drive mark of $P is empty, a new one is written"; return 1 ;; esac
    for d in $(diskutil list 2>/dev/null | awk '$1 ~ /^[0-9]+:$/ && ($2 == "EFI" || $2 ~ /FAT_32/) {print $NF}'); do
        [ "$d" != "$P" ] || continue
        sudo dd if="$DEVDIR/r$d" bs=512 count=1 2>/dev/null > "$1/pbr.other"
        if [ "$(fsize "$1/pbr.other")" = 512 ] && [ "$(pbr_id "$1/pbr.other")" = "$id" ]; then
            log "boot sectors: $P has the same drive mark as $d, a new one is written"; return 1
        fi
    done
    return 0
}

# drives1: the 8730G's BIOS starts any drive whose first sector ends in 55 AA. Disk Utility leaves that sector without code, so
# a drive without OpenCore that comes first in the BIOS order stops the laptop at a blinking cursor. INT 18h hands on to
# the next drive in the order. Only on the 8730G (read from its BIOS), only when the target is an internal drive too, only
# on SATA drives with no start code at all. The partition table is not touched. Nothing here can fail the install.
pass_on_drives() {
    local d t sv
    case $LAPTOP in a8730g|a8730g-ati) ;; *) return 0 ;; esac
    case ${THIS_LAP:-a8730g} in a8730g|a8730g-ati) ;; *) return 0 ;; esac      # drives2: not in another laptop of ours that prepares the disk
    [ "$(disk_place "$WHOLE")" = internal ] || return 0
    for d in $(diskutil list 2>/dev/null | sed -n 's|^/dev/\(disk[0-9]*\).*|\1|p'); do
        [ "$d" != "$WHOLE" ] && [ "$(disk_place "$d")" = internal ] || continue
        case "$(dinfo "$d" 'Protocol')" in SATA*|ATA*) ;; *) continue ;; esac
        t=$(mktemp -d /tmp/5920g-pass.XXXXXX) || return 0
        sudo dd if="$DEVDIR/r$d" bs=512 count=1 2>/dev/null > "$t/old"
        dd if=/dev/zero of="$t/zero" bs=440 count=1 2>/dev/null
        if [ "$(fsize "$t/old")" = 512 ] && [ "$(od -An -tx1 -j510 -N2 "$t/old" | tr -d ' \n')" = 55aa ] && same_bytes "$t/old" "$t/zero" 0 440 &&
            case "$(od -An -tx1 -j450 -N1 "$t/old" | tr -d ' \n')" in ee|0[1-9a-f]|[1-9a-f]?) true ;; *) false ;; esac; then      # ee = GPT, else an MBR partition
            sv="$BK/bootsectors-$d-$STAMP"
            cp "$t/old" "$t/new"
            printf '\373\315\030\364\353\375' | dd of="$t/new" conv=notrunc 2>/dev/null      # sti; int 18h; hlt; back to hlt
            if mkdir -p "$sv" && cp "$t/old" "$sv/MBR-$d.bin" && same_bytes "$t/old" "$sv/MBR-$d.bin" 0 512 &&
                echo "Put the old start sector of $d back with: sudo fdisk -u -y -f \"$sv/MBR-$d.bin\" /dev/r$d" > "$sv/RESTORE.txt" &&
                [ "$(fsize "$t/new")" = 512 ] && same_bytes "$t/old" "$t/new" 6 506; then
                sudo fdisk -u -y -f "$t/new" "$DEVDIR/r$d" >/dev/null 2>&1
                sudo dd if="$DEVDIR/r$d" bs=512 count=1 2>/dev/null > "$t/now"
                if same_bytes "$t/now" "$t/new" 0 512; then
                    echo "The other drive, $d, has no OpenCore: it now hands on to the next drive when the BIOS tries it first."
                    log "boot sectors: $d hands on to the next drive (INT 18h; old sector in $sv)"
                else
                    echo "Note: the other drive, $d, has no OpenCore. If the laptop stops at a blinking cursor, move $WHOLE above it in the BIOS (F2, Boot)."
                    log "boot sectors: $d could not be set to hand on to the next drive"
                fi
            fi
        fi
        rm -rf "$t"
    done
    return 0
}

mbr_no_code() {      # nocode1 (24 Dec 2026): the first sector of $WHOLE ends in 55 AA and its 440 bytes of start code are all zero
    local x
    x=$(sudo dd if="$DEVDIR/r$WHOLE" bs=512 count=1 2>/dev/null | od -An -v -tx1 | tr -d ' \n')
    [ ${#x} = 1024 ] && [ "${x:1020:4}" = 55aa ] || return 1
    case $x in fbcd18f4ebfd*) x="000000000000${x:12}" ;; esac      # drives2: our own hand-over bytes are no start code either
    case ${x:0:880} in *[!0]*) return 1 ;; esac
    return 0
}

mark_left() {        # drives2: the start code is right, only its drive mark could not be renewed
    echo "Note: $P starts as before, but its drive mark could not be renewed. With two OpenCore drives connected, the other one may start."
    log "boot sectors: drive mark of $P not renewed ($WERR)"
}

install_boot_sectors() {
    local markonly="" t sv sig fat need_mbr=1 need_pbr=1 i livembr="" left="" wrote=""
    BOOT0_LEFT=""
    need_sudo || return 1
    sector_size_ok || { log "boot sectors: $WHOLE does not have 512-byte sectors"; return 1; }
    t=$(mktemp -d /tmp/5920g-boot.XXXXXX) || return 1
    sv="$BK/bootsectors-$P-$STAMP"
    mkdir -p "$sv" || { bk_ok && mkdir -p "$sv"; } || { bfail "The boot sectors were not changed: $sv for the old sectors could not be made. Check that your home folder has free space, then try again."; return 1; }
    sudo dd if="$DEVDIR/r$WHOLE" of="$t/mbr.orig" bs=512 count=1 2>/dev/null || { bfail "The boot sectors were not changed: the MBR of $WHOLE could not be read. Replug the stick, then try again."; return 1; }
    sudo dd if="$DEVDIR/r$P" of="$t/pbr.orig" bs=512 count=1 2>/dev/null || { bfail "The boot sectors were not changed: the boot sector of $P could not be read. Replug the stick, then try again."; return 1; }
    sudo chmod 644 "$t/mbr.orig" "$t/pbr.orig"
    fat=$(dd if="$t/pbr.orig" bs=1 skip=82 count=5 2>/dev/null)
    if [ "$fat" != FAT32 ]; then
        bfail "The boot sectors were not changed: $P is not FAT32, and boot1f32 only works on FAT32."
        echo "Erase $P as MS-DOS (FAT) in Disk Utility first (that erases everything on $P), then try again."
        return 1
    fi
    cp "$t/mbr.orig" "$sv/MBR-$WHOLE.bin"
    cp "$t/pbr.orig" "$sv/PBR-$P.bin"
    cat > "$sv/RESTORE.txt" <<EOF
Saved $(date) before OpenDuet boot sectors were written.
Put the old sectors back with:
  diskutil unmountDisk $WHOLE
  sudo dd if="$sv/PBR-$P.bin" of=/dev/r$P bs=512 count=1
  sudo dd if="$sv/MBR-$WHOLE.bin" of=/dev/r$WHOLE bs=512 count=1
EOF
    echo "Saved the old MBR and boot sector in $sv."
    # MBR: boot0 code (first 440 bytes), the disk signature and partition table of the disk stay as they are
    cp "$(lbdir)/boot0" "$t/mbr.new"
    dd if="$t/mbr.orig" of="$t/mbr.new" bs=1 skip=440 seek=440 count=72 conv=notrunc 2>/dev/null
    # partition boot sector: boot1f32 code, the FAT32 parameter block of the volume stays (bytes 3..89)
    cp "$(lbdir)/boot1f32" "$t/pbr.new"
    dd if="$t/pbr.orig" of="$t/pbr.new" bs=1 skip=3 seek=3 count=87 conv=notrunc 2>/dev/null
    dd if=/dev/random of="$t/pbr.new" bs=1 skip=496 seek=496 count=14 conv=notrunc 2>/dev/null
    for sig in mbr.new pbr.new; do
        if [ "$(fsize "$t/$sig")" != 512 ] || [ "$(od -An -tx1 -j510 -N2 "$t/$sig" | tr -d ' \n')" != 55aa ]; then
            bfail "The boot sectors were not changed: the new $sig did not pass its check. Copy the whole package again from its disk image or zip, then try again."
            return 1
        fi
    done
    # 1529j: only what differs is written. boot0 is the first 440 bytes of the MBR; boot1f32 is the boot sector without
    # the volume's own parameter block (bytes 3 - 89) and the 14 bytes at 496 that are random by design.
    same_bytes "$t/mbr.orig" "$t/mbr.new" 0 440 && need_mbr=""
    same_bytes "$t/pbr.orig" "$t/pbr.new" 0 3 && same_bytes "$t/pbr.orig" "$t/pbr.new" 90 406 &&
        same_bytes "$t/pbr.orig" "$t/pbr.new" 510 2 && { if pbr_id_ok "$t"; then need_pbr=""; else markonly=1; fi; }
    [ -z "$need_mbr" ] || markonly=""      # drives2: only the drive mark is new, so a refused write is no failed install
    if [ -z "$need_mbr$need_pbr" ]; then
        echo "The boot code is on the disk already (boot0 in the MBR of $WHOLE, boot1f32 in the boot sector of $P)."
        log "boot sectors already in place: boot0 on $WHOLE, boot1f32 on $P (not rewritten)"
        rm -rf "$t"
        return 0
    fi
    [ -z "$need_mbr" ] && echo "boot0 is in the MBR of $WHOLE already: only the boot sector of $P is written."
    [ -z "$need_pbr" ] && echo "boot1f32 is in the boot sector of $P already: only the MBR of $WHOLE is written."
    sync
    # Every OS X / macOS refuses raw writes to the whole disk ("Resource busy") while any volume of it is mounted,
    # so every volume of the disk is unmounted, not only the target: the installer volume of a stick too, forced if
    # Spotlight or Finder still hold it (10.5 - 10.7 as on a current macOS). remount_after mounts them again.
    # 2 Dec 2026 (log pass A1): on the startup disk, unmounting every volume and rewriting the live MBR froze 10.9.5 hard
    # twice (26 Nov 00:36 and 04:19, log ends after the mbr.orig read). There only the ESP is unmounted and only its
    # boot sector written.
    # bootlive1 (24 Dec 2026): boot0 was then skipped and the install still ended as done, so a first install on the running
    # disk never started (8730G). Apple's fdisk -u opens the disk shared ("Since we're updating boot code, we don't require
    # exclusive access", diskdev_cmds user.c) and writes only this sector: no volume of the disk is unmounted for it.
    # 10.11+ (SIP) refuses it, then ssdboot_ready. Either boot0 is on the disk at the end, or the run ends with ONE MORE STEP.
    if [ "$WHOLE" = "$SYSDISK" ]; then
        if [ -n "$need_mbr" ]; then
            if [ "$DARWIN" -le 14 ] 2>/dev/null; then livembr=1; else left=1; need_mbr=""; fi
        fi
        if [ -z "$need_pbr$need_mbr" ]; then
            bfail "$P will not start from the BIOS yet: $this does not let anything write the boot code of the disk it runs from."
            ssdboot_ready "$t"
            rm -rf "$t"
            return 0
        fi
    else
        UNMOUNTED_DISK=1
    fi
    if [ "$WHOLE" = "$SYSDISK" ]; then
        diskutil unmount "$P" >/dev/null 2>&1 || sudo diskutil unmount force "$P" >/dev/null 2>&1
    elif ! free_disk; then
        echo "$WHOLE could not be unmounted completely ($FREE_WHY): trying with only $P unmounted…"
        log "boot sectors: $WHOLE busy: $FREE_WHY"
        diskutil unmount "$P" >/dev/null 2>&1 || sudo diskutil unmount force "$P" >/dev/null 2>&1 || sudo umount -f "$MP" 2>/dev/null
    fi
    if [ -n "$(mount_point "$P")" ]; then
        if [ -n "$markonly" ]; then mark_left; remount_after; rm -rf "$t"; return 0; fi
        bfail "The boot sectors were not changed: $P could not be unmounted. Close Finder windows and files on it, then try again."
        remount_after
        return 1
    fi
    # 1529j: the partition's boot sector first. Its device node is there now (after fdisk has rewritten the MBR the
    # kernel re-reads the partition table and the node is gone for a moment: "Device not configured", 26 Nov), and
    # boot1f32 in the partition without boot0 in the MBR changes nothing for the BIOS, so a refused MBR write after it
    # leaves the disk starting as before.
    if [ -n "$need_pbr" ] && ! write_retry "$t/pbr.new" "$DEVDIR/r$P"; then
        if [ -n "$markonly" ] && check_sector "$t/pbr.orig" "$DEVDIR/r$P"; then mark_left; remount_after; rm -rf "$t"; return 0; fi
        bfail "The boot sector of $P could not be written, so the disk is as it was. ($WERR)"
        boot_hint
        remount_after
        return 1
    fi
    if [ -n "$livembr" ]; then
        echo "Writing boot0 to the MBR of $WHOLE, the disk $this runs from…"
        log "boot sectors: writing boot0 to the live startup disk $WHOLE with fdisk -u"
        sync
        WERR=$(sudo fdisk -u -y -f "$t/mbr.new" "$DEVDIR/r$WHOLE" 2>&1 | tail -1)
        if ! check_sector "$t/mbr.new" "$DEVDIR/r$WHOLE" 440; then left=1; need_mbr=""; log "boot sectors: fdisk -u: $WERR"; fi
    elif [ -n "$need_mbr" ] && ! write_sector "$t/mbr.new" "$DEVDIR/r$WHOLE"; then
        echo "Trying the MBR again another way (fdisk)…"
        if ! { sudo fdisk -u -y -f "$t/mbr.new" "$DEVDIR/r$WHOLE" >/dev/null 2>&1 && check_sector "$t/mbr.new" "$DEVDIR/r$WHOLE" 440; }; then
            bfail "The MBR of $WHOLE could not be written ($WERR). The disk starts as it did before${need_pbr:+ (the boot sector of $P has the new boot1f32, which only boot0 uses)}; to undo see $sv/RESTORE.txt"
            boot_hint
            remount_after
            return 1
        fi
    fi
    i=0          # read both back; after an MBR write the nodes can take a moment to return
    until { [ -z "$need_mbr" ] || check_sector "$t/mbr.new" "$DEVDIR/r$WHOLE" 440; } &&
          { [ -z "$need_pbr" ] || check_sector "$t/pbr.new" "$DEVDIR/r$P"; }; do
        i=$((i + 1))
        if [ $i -ge 4 ]; then
            bfail "The boot sectors read back differently from what was written: the stick may be failing. To undo, see $sv/RESTORE.txt."
            remount_after
            return 1
        fi
        sleep 2
        diskutil list "$WHOLE" >/dev/null 2>&1
    done
    if [ "$WHOLE" != "$SYSDISK" ] && diskutil list "$WHOLE" 2>/dev/null | grep -q FDisk_partition_scheme; then
        echo "Marking partition $PNUM active (the disk uses an MBR partition table)…"
        sudo fdisk -e "$DEVDIR/r$WHOLE" >/dev/null 2>&1 <<EOF
f $PNUM
w
y
q
EOF
    fi
    [ -n "$need_mbr" ] && wrote="boot0 -> $WHOLE"
    [ -n "$need_pbr" ] && wrote="$wrote${wrote:+, }boot1f32 -> $P"
    log "boot sectors written and read back: ${wrote:-none} (backup $sv)"
    remount_after
    [ -n "$MP" ] || { echo "The boot sectors are written, but $P did not mount again, so the 'boot' file is not on it yet. Replug the stick and install again with \"Update the boot file\"."; return 1; }
    set_w || return 1
    echo "Boot code written and read back: ${wrote:-none}."
    if [ -n "$left" ]; then
        bfail "$P will not start from the BIOS yet: boot0 could not be written to $WHOLE while $this runs from it."
        ssdboot_ready "$t"
        rm -rf "$t"
        return 0
    fi
    rm -rf "$t"
    return 0
}

# 1529q (on request): after a good install, Spotlight is repaired here
# too, so Install Extras need not be run again. Only systems that carry the extras' org.acer5920g.spotlight job:
#   - this system's own volume "/" gets indexing on again (mdutil -i on /, confirmed with mdutil -s /);
#   - on every system volume with that job (this one and the others in /Volumes) the 1529m script and its LaunchDaemon
#     are replaced by the fixed ones from install-acer-extras.command, each old file backed up to $BK/spotlight-$STAMP.
# Nothing is ever switched off here (1529v3: no mdutil on any volume but "/"), and nothing in it can fail the install: every result goes to the install log.
spotlight_repair() {
    local ex sh pl v n t r J=Library/LaunchDaemons/org.acer5920g.spotlight.plist
    local S="Library/Application Support/Acer5920G/spotlight-own-volume.sh" A
    A=""; [ "$(id -u)" = 0 ] || A=$SUDON
    for ex in "$ORIGSRC/Extras/install-acer-extras.command" "$ORIGSRC/install-acer-extras.command"; do
        [ -f "$ex" ] && break
    done
    t="${RUNTMP:-/tmp}/5920g-spotlight.$$"; mkdir -p "$t" || return 0
    sh="$t/spotlight-own-volume.sh"; pl="$t/org.acer5920g.spotlight.plist"
    [ -f "$ex" ] && awk '/^\tcat > "\$D\/spotlight-own-volume.sh" <<.SPEOF.$/ {f=1; next} /^SPEOF$/ {f=0} f' "$ex" > "$sh" &&
        awk '/^SPEOF$/ {s=1} s && /<<.PL.$/ {f=1; next} f && /^PL$/ {exit} f' "$ex" > "$pl"
    # 1529v3: only the job that never switches other volumes off (an older Extras copy is not spread to the others)
    if ! grep -q 'never switches another volume off' "$sh" 2>/dev/null || grep -q 'md -i off' "$sh" || ! plutil -lint "$pl" >/dev/null 2>&1 ||
       ! grep -q ThrottleInterval "$pl"; then
        log "spotlight: the fixed job was not found in ${ex:-Extras/install-acer-extras.command}: nothing changed"
        rm -f "$sh" "$pl"; rmdir "$t" 2>/dev/null; return 0
    fi
    for v in / /Volumes/*; do
        [ "$v" != / ] && { [ -d "$v" ] && [ ! -L "$v" ] || continue; }
        [ "$v" != / ] && [ "$(stat -f %d "$v" 2>/dev/null)" = "$(stat -f %d / 2>/dev/null)" ] && continue
        [ -f "$v/$J" ] && [ -f "$v/$S" ] || continue
        cmp -s "$sh" "$v/$S" && cmp -s "$pl" "$v/$J" && { log "spotlight: $v already has the fixed job"; continue; }
        n=$(basename "$v"); [ "$v" = / ] && n=this-system
        mkdir -p "$BK/spotlight-$STAMP/$n" && cp -p "$v/$S" "$v/$J" "$BK/spotlight-$STAMP/$n/" 2>/dev/null ||
            { log "spotlight: $v: the old job could not be backed up: left as it was"; continue; }
        if $A cp "$sh" "$v/$S" && $A cp "$pl" "$v/$J" && $A chmod 755 "$v/$S" && $A chmod 644 "$v/$J" &&
           $A chown 0:0 "$v/$S" "$v/$J"; then
            log "spotlight: $v: fixed job installed (old one in $BK/spotlight-$STAMP/$n); it turns its own indexing on at its next start"
            echo "Spotlight indexing comes back on for $v the next time it starts (its start-up job is fixed)."
        else
            log "spotlight: $v: the fixed job could not be written (read-only, or no administrator rights)"
        fi
    done
    if [ -f "/$J" ]; then
        r=$(mdutil -s / 2>&1 | tr '\n' ' ')
        case $r in
            *[Ii]ndexing\ enabled*) log "spotlight: / already indexed" ;;
            *) $A mdutil -i on / >/dev/null 2>&1
               r=$(mdutil -s / 2>&1 | tr '\n' ' ')
               log "spotlight: mdutil -i on / -> $r"
               case $r in *[Ii]ndexing\ enabled*) echo "Spotlight indexing is on again for this system's own volume." ;;
                          *) echo "Spotlight indexing could not be switched on for this system now; its fixed start-up job switches it on at the next start." ;; esac ;;

        esac
    fi
    rm -f "$sh" "$pl"; rmdir "$t" 2>/dev/null
    return 0
}

# snowair-clear-2 (the owner, 25 Dec): SnowAir's own reconnect job must not fight MixedWiFi.kext, which comes with this EFI. Every
# 10.5 - 10.8 system with SnowAir settings gets a one-shot start-up job; it clears them at the first start where MixedWiFi really
# runs (Extras/snowair-clear.sh). Nothing in it can fail the install: every result goes to the install log.
snowair_clear() {
    local ex v r A=""
    [ "$(id -u)" = 0 ] || A=$SUDON
    ex="$ORIGSRC/Extras/snowair-clear.sh"
    [ -f "$ex" ] || { log "snowair: $ex is missing: nothing changed"; return 0; }
    for v in / /Volumes/*; do
        [ "$v" != / ] && { [ -d "$v" ] && [ ! -L "$v" ] || continue; }
        [ "$v" != / ] && [ "$(stat -f %d "$v" 2>/dev/null)" = "$(stat -f %d / 2>/dev/null)" ] && continue
        grep -A1 '<key>ProductVersion</key>' "$v/System/Library/CoreServices/SystemVersion.plist" 2>/dev/null | grep -Eq '>10\.[5-8](\.|<)' || continue
        r=$($A /bin/sh "$ex" install "$v" 2>&1 | tr '\n' ' ')
        log "snowair: $v: $r"
        case $r in *Prepared:*) echo "SnowAir's settings on $v are cleared at the first start where the new Wi-Fi driver runs." ;; esac
    done
    return 0
}

run_install() {
    local ok=1 m
    STAMP=$(date +%Y%m%d-%H%M%S)
    bk_ok || { echo "Nothing was changed: the backup folder $BK is not writable."; return 1; }
    # 2 Dec 2026 (FIX-LIST A12, screenshot 12.04.23: "It starts: the installer" put config-installer and the boot code on
    # the internal disk0): an installer config is for a stick. On the disk this system started from it would make the
    # next start-up an installer start-up. EFI5920G_INSTALLER_ON_STARTUP_DISK=1 allows it on purpose.
    case ${CFG##*/} in *installer*.plist)      # 1529z: every installer form (LAPTOPS installer.plist, installer-*.plist too)
        if [ -n "$WHOLE" ] && [ "$WHOLE" = "$SYSDISK" ] && [ "${EFI5920G_INSTALLER_ON_STARTUP_DISK:-0}" != 1 ]; then
            echo "$P is on $WHOLE, the disk $this started from, and the chosen config is for the installer stick."
            echo "Choose \"It starts: the installed system\", or pick the stick as the target. Nothing was changed."
            log "refused: installer config $CFGNAME on the startup disk $WHOLE"
            return 1
        fi
        # 1529z: nor on any other internal disk (a second internal drive is not a stick either). USB, FireWire,
        # Thunderbolt and card readers count as external whatever "Internal" says (10.11 on a PC: the 1529g rule)
        if [ -n "$WHOLE" ] && [ "${EFI5920G_INSTALLER_ON_STARTUP_DISK:-0}" != 1 ]; then
            local wi; wi=$(diskutil info "$WHOLE" 2>/dev/null)
            if ! echo "$wi" | grep -E -q 'Protocol: *(USB|FireWire|Thunderbolt|SD|Secure Digital)' &&
               echo "$wi" | grep -E -q 'Internal: *Yes|Device Location: *Internal'; then
                echo "$P is on $WHOLE, an internal disk, and the chosen config is for the installer stick."
                echo "Choose \"It starts: the installed system\", or pick the stick as the target. Nothing was changed."
                log "refused: installer config $CFGNAME on the internal disk $WHOLE"
                return 1
            fi
        fi ;;
    esac
    log "start: target $P ($MP) mode $MODE backup $BACKUP config $CFGNAME boot $BOOTMODE source $SRC laptop $LAPTOP"
    ocv_prep || { log "stopped before the backup: the config check (ocv_prep) did not pass"; return 1; }   # rev1: before any write to the ESP
    prog 25 "Saving the EFI that is on $P now…"
    do_backup || { echo "The old EFI could not be backed up, so nothing was changed. Check that your home folder has free space, then try again."; return 1; }
    prune_backups
    prog 40 "Copying the new EFI to ${P}…"
    install_efi || { log "EFI step failed"; return 1; }
    stamp_efi
    prog 75 "Checking what the config loads…"
    # 2 Dec 2026: the extras read this copy to decide what this config uses (the VoodooHDA pane: hda_used, machine-kind.sh)
    case $CFG in *installer.plist) ;; *)        # (a stick's installer config is not what this system starts with)
    # 10 Dec: sudo first, so the folder is root's (10.4 - 10.6 let an admin create it as the user; Collect Logs then refuses)
    if [ -f "$MP/EFI/OC/config.plist" ] && { $SUDON mkdir -p "/Library/Application Support/Acer5920G" 2>/dev/null ||
            mkdir -p "/Library/Application Support/Acer5920G" 2>/dev/null; }; then
        $SUDON cp "$MP/EFI/OC/config.plist" "/Library/Application Support/Acer5920G/installed-config.plist" 2>/dev/null ||
            cp "$MP/EFI/OC/config.plist" "/Library/Application Support/Acer5920G/installed-config.plist" 2>/dev/null ||
            log "could not keep a copy of the installed config for the extras"
    fi ;;
    esac
    picker_state                                    # a8730g-38
    if [ "$MODE" = config ]; then echo "Installed config.plist and checked it."; else echo "Copied the EFI folder and checked it."; fi
    m=$(missing_refs "$MP/EFI/OC/config.plist" "$MP/EFI/OC")
    if [ -n "$m" ]; then
        echo "The config on $P loads files that are not in its EFI/OC (OpenCore skips them):"
        echo "$m" | head -20 | sed 's|^|    EFI/OC/|'
        log "config refers to missing files: $(echo $m)"
    elif cfg_refs "$MP/EFI/OC/config.plist" | grep -q .; then
        echo "Every kext, ACPI table, driver and tool the config loads is on $P."
    fi
    # nocode1: only the files were asked for, but the BIOS cannot start a drive without start code: it stops at a blinking
    # cursor with no text (8730G, 24 Dec). There is nothing to keep in an empty sector, so the code goes on too.
    if [ "$BOOTMODE" = file ] && need_sudo && mbr_no_code && boot_full_ok; then
        BOOTMODE=full
        echo "$WHOLE has no start code, so the BIOS could not start it: the boot code is written too."
        log "boot sectors: no start code on $WHOLE, boot mode file -> full"
    fi
    if [ "$BOOTMODE" = full ]; then
        prog 82 "Writing the boot code (MBR of $WHOLE, boot sector of $P)…"
        if ! install_boot_sectors; then
            ok=0
            log "boot sectors FAILED"
            echo
            echo "The boot sectors were not installed, so $P will not start from the BIOS yet. The reason is above."
        else
            pass_on_drives
        fi
    elif [ "$BOOTMODE" = file ]; then      # drives2: the target has its start code already, the other drive may still be in the way
        case $LAPTOP in a8730g|a8730g-ati) need_sudo && pass_on_drives ;; esac
    fi
    if [ "$BOOTMODE" != none ] && [ -n "$(mount_point "$P")" ]; then
        MP=$(mount_point "$P")
        prog 90 "Installing the OpenDuet boot file…"
        install_boot_file || ok=0
    fi
    sync
    prog 96 "Checking what is on $P now…"
    [ -n "$(mount_point "$P")" ] && MP=$(mount_point "$P") && build_check
    [ "$ok" = 1 ] || { log "boot step failed"; return 1; }
    prog 98 "Turning Spotlight indexing back on for the systems with the extras…"
    spotlight_repair
    snowair_clear
    prog 99 "Waiting for the kernel cache to finish…"
    kc_settle
    if [ -n "$BOOT0_LEFT" ]; then log "installed, one more step: boot0"; prog 100 "One more step"; return 0; fi
    log "done"
    prog 100 "Done"
    return 0
}

summary() {
    echo
    line
    echo "Summary"
    if [ -n "$MOREID" ]; then echo "  From:    $MORE (put together in $TS)"; else echo "  From:    $SRC"; fi
    echo "  Build:   $BUILDNAME"
    echo "  To:      $P at $MP  (disk $WHOLE: $(dinfo "$WHOLE" 'Device / Media Name'))"
    case $MODE in
        replace) echo "  EFI:     replace EFI/OC and EFI/BOOT (anything else in EFI stays)" ;;
        update)  echo "  EFI:     update (copy over, nothing removed)" ;;
        config)  if [ -n "$SWAPBIN" ]; then echo "  EFI:     config.plist, and the $(build_word) OpenCore binaries (kexts and ACPI stay)"
                 else echo "  EFI:     config.plist only"; fi ;;
    esac
    echo "  Config:  $CFGNAME"
    if [ -n "$MOREID" ]; then
        echo "  Laptop:  $(lap_name) - its ready EFI ($(more_f "$MOREID" 4)$([ "$(more_f "$MOREID" 7)" = 1 ] && echo ", LaptopSMC")); untested by us on that model"
    elif [ "$LAPTOP" != a5920g ]; then
        if [ -n "$LAPOWN" ]; then echo "  Laptop:  $(lap_name) - its own config (LAPTOPS/$LAPTOP); untested on that model"
        else echo "  Laptop:  $(lap_name) - profile applied to the installed copy (5920G-only parts off); untested on that model"; fi
    fi
    [ "$MODE" = config ] || echo "  Tree:    $TREENAME"
    case $BACKUP in
        home)   echo "  Backup:  to $BK" ;;
        target) echo "  Backup:  old EFI kept on the target in EFI-backup-<date>" ;;
        none)   echo "  Backup:  none" ;;
    esac
    case $BOOTMODE in
        none) if [ -n "$MOREID" ]; then echo "  Boot:    UEFI, the firmware starts EFI/BOOT/BOOTx64.efi (no OpenDuet, boot sectors untouched)"
              else echo "  Boot:    'boot' file and boot sectors untouched"; fi ;;
        file) echo "  Boot:    'boot' file replaced, boot sectors untouched" ;;
        full) echo "  Boot:    MBR code of $WHOLE and boot sector of $P compared, written only where they differ (old ones saved), 'boot' file replaced" ;;
    esac
    case $(lbdir) in */TIGER/LEGACY-BOOT) [ "$BOOTMODE" != none ] && echo "           (32-bit OpenDuet for 10.4: this partition then starts only the TIGER EFI)" ;; esac
    line
}

# 25 Nov 2026 (on request): EFI5920G_SMBIOS_MODE=generate|retain decides the serial
# number, board serial (MLB), SystemUUID and ROM of the config that is installed. Unset: the config's own, as before.
#   retain    the four values of the config.plist that is on the target now, when that one is for the same Mac model;
#             otherwise the config's own stay (said in the output).
#   generate  new ones, shaped from the config's own: an 11-character serial keeps its plant, year and model code
#             (PP Y WW UUU MMM) and gets a week within 6 of the original and three new unit characters; a 12-character
#             one (PPP Y W UUU MMMM) gets three new unit characters; a 13-character MLB gets the same week and four new
#             characters in the middle; a 17-character MLB gets characters 6 - 12 new and its check character recomputed. uuidgen for the
#             UUID, six random bytes (unicast, first byte even) for the ROM.
# The work is done on a copy in /tmp (CFGI); the folder's configs are never changed.
smbios_rand() {      # smbios_rand n: n characters of Apple's serial alphabet (no I, no O)
    local al=0123456789ABCDEFGHJKLMNPQRSTUVWXYZ o="" i=0
    while [ $i -lt "$1" ]; do o="$o${al:$((RANDOM % 34)):1}"; i=$((i + 1)); done
    echo "$o"
}
mlb_last() {         # mlb_last <first 16 of a 17-character MLB>: its check character, so that sum(w_i * index(c_i)) % 34
    # == 0 with w_i = 3 where i % 2 == 17 % 2 (0-based) and 1 elsewhere (macserial; xps-public-config.py mlb_fix)
    local al=0123456789ABCDEFGHJKLMNPQRSTUVWXYZ m=$1 s=0 i=0 c p
    while [ $i -lt ${#m} ]; do
        c=${m:$i:1}; p=${al%%$c*}
        if [ $((i % 2)) = 1 ]; then s=$((s + 3 * ${#p})); else s=$((s + ${#p})); fi
        i=$((i + 1))
    done
    echo "${al:$(( (34 - s % 34) % 34 )):1}"
}
smbios_apply() {
    # 1529x (B-1): unset = auto: the target's own four values when they are for the same Mac model and its serial is
    # not the one this package ships (the donor serial every unchanged install shares); else a fresh set, once.
    local mode=${EFI5920G_SMBIOS_MODE:-auto} src f old model omodel ser mlb uuid romf w nw k b donor osr
    [ "$CFG" = KEEP ] && return 0
    # 10 Dec: a ready EFI imported as is (the XPS 15 9550) keeps its serials unless Fresh Generate is picked
    [ -z "${EFI5920G_SMBIOS_MODE:-}" ] && [ -n "$MOREID" ] && [ "$(more_note "$MOREID" smbios)" = retain ] && mode=retain
    case $mode in generate|retain|auto) ;; *) echo "The serial number choice \"$mode\" is not known (EFI5920G_SMBIOS_MODE: generate, retain or auto). Nothing was changed."; return 1 ;; esac
    [ -x "$PB" ] || { echo "The serial numbers cannot be changed: PlistBuddy is missing from this system. Make the EFI on a Mac with Mac OS X 10.5 or later. (EFI5920G_SMBIOS_MODE=$mode)"; return 1; }
    src=${CFGI:-$CFG}
    f="${RUNTMP:-/tmp}/5920g-config-smbios.$$.plist"; romf="${RUNTMP:-/tmp}/5920g-rom.$$.bin"
    cp "$src" "$f" || return 1
    model=$(pbget ":PlatformInfo:Generic:SystemProductName" "$f")
    ser=$(pbget ":PlatformInfo:Generic:SystemSerialNumber" "$f")
    mlb=$(pbget ":PlatformInfo:Generic:MLB" "$f")
    [ -n "$model" ] && [ -n "$ser" ] || { echo "  Serial numbers: this config has no PlatformInfo > Generic serial; left as it is."; rm -f "$f"; return 0; }

    old="$MP/EFI/OC/config.plist"
    donor=$ser
    if [ "$mode" = auto ]; then
        mode=generate
        if [ -f "$old" ] && [ "$(pbget ":PlatformInfo:Generic:SystemProductName" "$old")" = "$model" ]; then
            osr=$(pbget ":PlatformInfo:Generic:SystemSerialNumber" "$old")
            [ ${#osr} -ge 10 ] && [ "$osr" != "$donor" ] && [ ${#ser} -ge 10 ] \
                && [ "$(pbget ":PlatformInfo:Generic:SystemUUID" "$old" | wc -c | tr -d ' ')" = 37 ] && mode=retain   # bootproof-2: Lion waits for ever without a UUID
        fi
    fi
    # hpx1 (owner's 15,2 -> 16,3): serials kept from another Mac model would not match this SMBIOS: new ones for this model
    if [ "$mode" = retain ] && [ -f "$old" ]; then
        omodel=$(pbget ":PlatformInfo:Generic:SystemProductName" "$old")
        if [ -n "$omodel" ] && [ "$omodel" != "$model" ]; then
            echo "  Serial numbers: the config on $P is for $omodel, this one for $model: new ones are generated for $model."
            mode=generate
        fi
    fi
    if [ "$mode" = retain ]; then
        omodel=""; [ -f "$old" ] && omodel=$(pbget ":PlatformInfo:Generic:SystemProductName" "$old")
        if [ -z "$omodel" ]; then
            echo "  Serial numbers: nothing to keep on $P (no config there); the EFI's own are used."; rm -f "$f"; return 0
        fi
        if [ "$omodel" != "$model" ]; then
            echo "  Serial numbers: the config on $P is for $omodel, this one for $model; the EFI's own are used."; rm -f "$f"; return 0
        fi
        ser=$(pbget ":PlatformInfo:Generic:SystemSerialNumber" "$old")
        mlb=$(pbget ":PlatformInfo:Generic:MLB" "$old")
        uuid=$(pbget ":PlatformInfo:Generic:SystemUUID" "$old")
        if [ ${#ser} -lt 10 ] || [ ${#uuid} -ne 36 ]; then
            echo "  Serial numbers: the config on $P has no usable serial / UUID; the EFI's own are used."; rm -f "$f"; return 0
        fi
        "$PB" -c "Print :PlatformInfo:Generic:ROM" "$old" 2>/dev/null | head -c 6 > "$romf"
        k="kept from the config on $P"
    else
        w=""
        case ${#ser} in
            11) w=${ser:3:2}
                case $w in [0-5][0-9]) ;; *) w="" ;; esac
                if [ -n "$w" ]; then
                    nw=$((10#$w - 6 + RANDOM % 13)); [ $nw -lt 1 ] && nw=1; [ $nw -gt 52 ] && nw=52
                    w=$(printf '%02d' $nw)
                    ser="${ser:0:3}$w$(smbios_rand 3)${ser:8:3}"
                else
                    ser="${ser:0:5}$(smbios_rand 3)${ser:8:3}"
                fi ;;
            12) ser="${ser:0:5}$(smbios_rand 3)${ser:8:4}" ;;
            *)  echo "  Serial numbers: a ${#ser}-character serial is not a form this installer can generate; left as it is."; rm -f "$f"; return 0 ;;
        esac
        if [ ${#mlb} -eq 13 ]; then
            mlb="${mlb:0:3}${w:-${mlb:3:2}}$(smbios_rand 4)${mlb:9:4}"
        elif [ ${#mlb} -eq 17 ]; then      # 10 Dec: characters 6 - 12 new, then the check character again
            mlb="${mlb:0:5}$(smbios_rand 7)${mlb:12:4}"; mlb="$mlb$(mlb_last "$mlb")"
        fi
        uuid=$(uuidgen 2>/dev/null | tr 'a-f' 'A-F')
        [ ${#uuid} -eq 36 ] || { echo "  Serial numbers: left as they are, because no new UUID could be made (uuidgen gave none)."; rm -f "$f"; return 0; }
        : > "$romf"; k=0
        while [ $k -lt 6 ]; do
            b=$((RANDOM % 256)); [ $k -eq 0 ] && b=$((b & 254))
            printf "\\$(printf '%03o' $b)" >> "$romf"; k=$((k + 1))
        done
        k="new ones generated"
    fi
    # 1529x (B-1) ROM: the built-in Ethernet address when the target ESP is on the disk this system started from; else
    # a kept ROM that is not the package's 112233445566; else the six random bytes above
    b=$(diskutil info / 2>/dev/null | awk -F': *' '/APFS Physical Store/ { print $2; exit }')
    [ -n "$b" ] || b=$(diskutil info / 2>/dev/null | awk -F': *' 'tolower($1) ~ /part of whole/ { print $2; exit }')
    b=${b%s[0-9]*}
    if [ -n "$b" ] && [ "${P%s[0-9]*}" = "$b" ]; then
        nw=$(ifconfig en0 2>/dev/null | awk '/ether/ { print $2; exit }')
        # a hardware address only: not a private / locally administered (bit 1) or multicast (bit 0) one
        if echo "$nw" | grep -E -q '^([0-9a-fA-F]{1,2}:){5}[0-9a-fA-F]{1,2}$' && [ $(( 16#${nw%%:*} & 3 )) = 0 ]; then
            : > "$romf"
            for w in $(echo "$nw" | tr ':' ' '); do printf "\\$(printf '%03o' $((16#$w)))" >> "$romf"; done
            k="$k, ROM = en0 address"   # 1530 (deep pass A3): the address itself is not printed
        fi
    elif [ "$(wc -c < "$romf" | tr -d ' ')" != 6 ] || [ "$(od -An -tx1 "$romf" 2>/dev/null | tr -d ' \n')" = 112233445566 ]; then
        : > "$romf"; w=0
        while [ $w -lt 6 ]; do
            b=$((RANDOM % 256)); [ $w -eq 0 ] && b=$((b & 254))
            printf "\\$(printf '%03o' $b)" >> "$romf"; w=$((w + 1))
        done
    fi
    pb "Set :PlatformInfo:Generic:SystemSerialNumber $ser" "$f" && pb "Set :PlatformInfo:Generic:SystemUUID $uuid" "$f" \
        || { echo "The serial numbers could not be written to the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f" "$romf"; return 1; }
    [ -n "$mlb" ] && pb "Set :PlatformInfo:Generic:MLB $mlb" "$f"
    if [ "$(wc -c < "$romf" | tr -d ' ')" = 6 ]; then
        pb "Import :PlatformInfo:Generic:ROM $romf" "$f" || echo "  The ROM value could not be set; the config's own stays."
    fi
    rm -f "$romf"
    [ "$(pbget ":PlatformInfo:Generic:SystemSerialNumber" "$f")" = "$ser" ] \
        || { echo "The new serial number did not stick in the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f"; return 1; }
    CFGI=$f
    if [ -n "$EFI5920G_PLAN_ONLY" ] && [ "$mode" = generate ]; then
        echo "  Serial numbers: new ones are generated for $model when you install."
    else
        echo "  Serial numbers ($model): $k - serial …${ser#${ser%????}}, board ${mlb:+…${mlb#${mlb%????}}}$([ -n "$mlb" ] || echo unchanged), UUID …${uuid#${uuid%????}}"   # 1530 (deep pass A3): last 4 only
    fi
    return 0
}

# 25 Nov 2026 (owner: Dell Inspiron 1520 / 1525, no keyboard in the picker): EFI5920G_AUTODUMP=1 adds LaptopDump.efi
# to UEFI > Drivers of the installed config (a copy in /tmp, CFGI), so OpenCore starts the hardware dump by itself at
# every start; its files land in LAPTOP-DUMP on the EFI partition. For one diagnostic start: install again without it.
# 1530f: the one variant rule, for the install (variant_5920g, the laptops in confirm_and_run) and for
# EFI5920G_LIST=variants / variantfile, so what the apps offer is what installs.
# var_file v -> VARF = that variant's config for $LAPTOP and $CFG (other laptops: LAPCFG from lap_cfg);
# 0 = it is there, 1 = there is no such file, 2 = the laptop has no config folder for this tree (LAPCFG empty)
var_file() {
    VARF=""
    if [ "$LAPTOP" = a5920g ]; then
        case $CFG in
            */EFI/OC/config.plist) VARF="${CFG%/EFI/OC/config.plist}/alt-configs/config-$1.plist" ;;   # 1529q: every tree's main
            *) VARF="${CFG%.plist}-$1.plist" ;;
        esac
    else
        [ -n "$LAPCFG" ] || return 2
        VARF="${LAPCFG%.plist}-$1.plist"
    fi
    [ -f "$VARF" ] && return 0
    return 1
}
var_list() {         # the hardware variants of $LAPTOP for $CFG, space-separated: every name var_file finds
    local f v b out=""
    cfg_ts
    if [ "$LAPTOP" = a5920g ]; then
        for v in $HW5920G; do var_file "$v" && out="$out $v"; done
    else
        lap_cfg
        if [ -n "$LAPCFG" ]; then
            b=${LAPCFG%.plist}
            for f in "$b"-*.plist; do
                [ -f "$f" ] || continue
                v=${f#"$b"-}; v=${v%.plist}
                case $v in installer|installer-*|installed-mkext|installed-mkext-*|mbp51|mbp51-*|mb41|mbp31|mbp31-*) continue ;; esac   # other kinds
                var_file "$v" && out="$out $v"
            done
        fi
    fi
    echo "${out# }"
}
rel_shadow() {       # list modes only: SRC = the file names of the Release build as set_build lays it out (symlinks, nothing copied)
    local t f l
    RELTMP=$(mktemp -d /tmp/5920g-relist.XXXXXX) || return 1
    ln -s "$ORIGSRC/EFI" "$RELTMP/EFI"                         # RELEASE/EFI only replaces files of the same names
    ln -s "$ORIGSRC/RELEASE/alt-configs" "$RELTMP/alt-configs" # set_build: alt-configs = the RELEASE ones only
    for t in $TREES; do                                        # set_build: the tree, RELEASE/<tree> over it
        [ -d "$ORIGSRC/$t/EFI" ] && [ -d "$ORIGSRC/RELEASE/$t/EFI" ] || continue
        mkdir "$RELTMP/$t" "$RELTMP/$t/alt-configs" || return 1
        ln -s "$ORIGSRC/$t/EFI" "$RELTMP/$t/EFI"
        for f in "$ORIGSRC/RELEASE/$t/alt-configs"/* "$ORIGSRC/$t/alt-configs"/*; do   # the names of both (RELEASE first)
            l="$RELTMP/$t/alt-configs/${f##*/}"
            [ -e "$f" ] && [ ! -e "$l" ] && [ ! -h "$l" ] && ln -s "$f" "$l"
        done
    done
    SRC=$RELTMP
    return 0
}

variant_5920g() {     # 2.9.4: EFI5920G_PRESET_VARIANT on the 5920G itself = one of its alt-configs (installed system)
    local v=$EFI5920G_PRESET_VARIANT
    [ -n "$v" ] && [ "$LAPTOP" = a5920g ] && [ "$CFG" != KEEP ] || return 0
    if var_file "$v"; then
        CFG=$VARF
        echo "  Variant $v: ${CFG#"$SRC"/}"
    else      # 1529q (owner 02:40): every variant exists for cacheless, Mkext and installer: a missing one is an error
        echo "  No $v variant of ${CFG##*/} (${VARF#"$SRC"/} is not in this package): nothing installed."
        return 1
    fi
    return 0
}
mac_apply() {         # 2.9.4: EFI5920G_PRESET_MODEL=mb41|mbp31 on any laptop: OpenCore takes the rest from its own table
    local f prod ser mlb
    case $EFI5920G_PRESET_MODEL in
        mb41)  prod=MacBook4,1;    ser=W88000000P1; mlb=W880000000P1E ;;   # macserial model codes 0P1 / X91
        mbp31) prod=MacBookPro3,1; ser=W8800000X91; mlb=W88000000X91E ;;
        *) return 0 ;;
    esac
    [ "$CFG" = KEEP ] && return 0
    if [ -x "$PB" ] && [ "$(pbget ":PlatformInfo:Generic:SystemProductName" "${CFGI:-$CFG}")" = "$prod" ]; then   # 16 Dec: built twin
        echo "  Mac model: $prod (this config is built for it)"; return 0
    fi
    # 2 Dec 2026 (Inspiron 1525, 29 Nov OC log: "K64 forbidden due to current platform on version 100000"): 10.6 boots
    # MacBook4,1 and MacBookPro3,1 only with the 32-bit kernel, so every x86_64 kext (PS/2, backlight, sound) was
    # skipped. Where the config can start 10.6 (the EFI tree), the model stays MacBookPro4,1.
    case "${CFGI:-$CFG}" in */LEOPARD/*|*/MOUNTAINLION-ELCAPITAN/*|*/SIERRA-TAHOE/*|*/TIGER/*) ;; *)
        case ${EFI5920G_PRESET_REL:-any} in 10.6*|any|"")
            echo "  Mac model: $prod starts 10.6 only with the 32-bit kernel (no keyboard, pad or sound drivers); kept MacBookPro4,1."
            return 0 ;;
        esac ;;
    esac
    [ -x "$PB" ] || { echo "The Mac model cannot be set: PlistBuddy is missing from this system. Make the EFI on a Mac with Mac OS X 10.5 or later. (EFI5920G_PRESET_MODEL)"; return 1; }
    f="${RUNTMP:-/tmp}/5920g-config-mac.$$.plist"
    cp "${CFGI:-$CFG}" "$f" || return 1
    pb "Set :PlatformInfo:Generic:SystemProductName $prod" "$f" && pb "Set :PlatformInfo:Generic:SystemSerialNumber $ser" "$f" \
        && pb "Set :PlatformInfo:Generic:MLB $mlb" "$f" || { echo "The Mac model could not be set in the copy of the config: /tmp may be full. Free some space, then try again."; return 1; }
    [ "$(pbget ":PlatformInfo:Generic:SystemProductName" "$f")" = "$prod" ] || { echo "The Mac model $prod did not stick in the copy of the config: /tmp may be full. Free some space, then try again."; return 1; }
    CFGI=$f
    echo "  Mac model: $prod (serial $ser; Serials > Generate new makes fresh ones of this shape)."
    return 0
}
lanmac_apply() {      # 2 Dec 2026 (log pass A5): on 10.5 AppleBCM5787MEthernet reads no MAC ("BCM5751Enet: Ethernet address
                      # ba:ad:f0:0d:ba:ad", hostname MacBookPro-BAADF00DBAAD). 3 Dec 1529t: that driver never reads local-mac-address;
                      # the fix is build-unified patch_bcm5787m_hwaddr(). This property stays for the 10.6+ BCM5722D fallback.
                      # 2 Dec 22:38: the main EFI starts 10.5 too (and TIGER 10.4, same driver), so they get it as well;
                      # BCM5722D (10.6+) reads the same address from the chip. Not the other laptops' or 10.8+-only trees.
    local f mac py=/usr/bin/python lan='PciRoot(0x0)/Pci(0x1C,0x5)/Pci(0x0,0x0)'
    [ "$CFG" != KEEP ] || return 0
    # 1529z (audit B: the Acer's MAC went into the Inspiron 1525's config): CFGI is a /tmp copy by now, so the tree
    # is read from CFG itself, and any laptop profile other than the 5920G is left alone
    case "$CFG" in */LAPTOPS/*|*/MORE-LAPTOPS/*|*/SIERRA-TAHOE/*|*/MOUNTAINLION-ELCAPITAN/*) return 0 ;; esac
    [ -z "$LAPTOP" ] || [ "$LAPTOP" = a5920g ] || return 0
    [ -x "$py" ] || py=/usr/bin/python3
    [ -x "$py" ] || { echo "  Ethernet address for 10.5: no Python here; 10.5 keeps the placeholder address."; return 0; }
    mac=$(networksetup -listallhardwareports 2>/dev/null | awk '/^Hardware Port: Ethernet$/{e=1;next} e&&/^Ethernet Address:/{print $3; exit}')
    case $mac in ""|ba:ad:f0:0d:ba:ad|00:00:00:00:00:00|N/A)
        echo "  Ethernet address for 10.5: not readable on this system; 10.5 keeps the placeholder address."; return 0 ;; esac
    f="${RUNTMP:-/tmp}/5920g-config-lanmac.$$.plist"
    cp "${CFGI:-$CFG}" "$f" || return 1
    "$py" - "$f" "$lan" "$mac" <<'PYEOF' || { echo "The Ethernet address could not be set in the copy of the config (Python's reason is above). Nothing was changed."; rm -f "$f"; return 1; }
import plistlib, sys
f, lan, mac = sys.argv[1:4]
raw = bytes(bytearray(int(x, 16) for x in mac.split(':')))
if hasattr(plistlib, 'load'):
    d = plistlib.load(open(f, 'rb'))
else:
    d = plistlib.readPlist(f); raw = plistlib.Data(raw)
d['DeviceProperties']['Add'].setdefault(lan, {})['local-mac-address'] = raw
if hasattr(plistlib, 'dump'):
    plistlib.dump(d, open(f, 'wb'))
else:
    plistlib.writePlist(d, f)
PYEOF
    CFGI=$f
    echo "  Ethernet address for 10.5: $mac (local-mac-address at the BCM5787M)."
    return 0
}
gpu_detect() {        # devopts-5: gpu_detect id = the slug of the discrete GPU in this machine, if that laptop's card list has it
    local fit ids
    fit=$(grep "^$1|" "$ORIGSRC/LAPTOPS/gpu-cards/fit.txt" 2>/dev/null | cut -d'|' -f2)
    [ -n "$fit" ] || return 0
    ids=$(echo "$DETECT_IDS" | awk '{ r = ($6 != "" ? $6 : $2) } $1 == "10de" { printf "nv:%s ", r } $1 == "1002" { printf "ati:%s ", r }')   # real id (field 6)
    [ -n "$ids" ] || return 0
    ids=$(echo "$ids" | sed 's/nv:0647/nv:0649/g')       # devopts-8730: both are the GeForce 9600M GT
    # a5920g-g96b (24 Dec 2026): the 8730G's 1 GB board in a 5920G, by its own video BIOS revision
    case "$1 $ids $fit" in "a5920g "*"nv:0649 "*"9600mgt-1gb:"*)
        if ioreg -lw0 -p IOService 2>/dev/null | grep '"vbios-revision" = <0500769462>' >/dev/null; then echo 9600mgt-1gb; return 0; fi ;;
    esac
    awk -F '|' -v ids=" $ids" -v fit=";$fit;" '$1 !~ /^#/ && index(ids, " " $2 ":" $3 " ") && index(fit, ";" $1 ":") { print $1; f = 1; exit }
        END { if (!f && index(ids, " nv:") && index(fit, ";nvany:")) print "nvany" }' \
        "$ORIGSRC/LAPTOPS/gpu-cards/cards.txt" 2>/dev/null     # devopts-8730: nvany = an NVIDIA card not in the list
}
gpu_own() {          # gpu_own config slug: 0 when the config's own GPU properties are made for that card: their device-id is
                      # the card's id, or their model names it ("NVIDIA GeForce 8400M GS / 8600M GT" names both)
    local peg=':DeviceProperties:Add:PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)' row did model
    row=$(grep "^$2|" "$ORIGSRC/LAPTOPS/gpu-cards/cards.txt" 2>/dev/null) || return 1
    pbget "$peg" "$1" >/dev/null || return 1
    did=$(pbget "$peg:device-id" "$1" | od -An -tx1 | tr -d ' \n' | cut -c1-4)
    [ ${#did} = 4 ] && [ "$(echo "$did" | cut -c3-4)$(echo "$did" | cut -c1-2)" = "$(echo "$row" | cut -d'|' -f3)" ] && return 0
    model=$(pbget "$peg:model" "$1" | tr -d '\000')
    echo "$model|$row" | awk -F '|' '
        function key(x) { gsub(/^ +| +$/, "", x); sub(/^(NVIDIA|ATI|AMD) /, "", x); sub(/^(GeForce|Mobility Radeon|Radeon|Quadro) /, "", x); return x }
        { want = key($5); n = split($1, m, "/"); for (i = 1; i <= n; i++) if (key(m[i]) == want) { f = 1 } }
        END { exit !f }'
}
gpu_nvcapfix_8730() {     # a8730g-nvkeep-2 (22 Dec): gpu_nvcapfix_8730 kept-config its-NVCAP-hex. A kept Aspire 8730G config with the
                     # generic NVCAP on the 9600M GT gets the one the package's own 8730G config has; nothing else changes
    local f=$1 peg=':DeviceProperties:Add:PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)' old=050000000000ffffffff00000000000e00000000 r d t w="" tr=EFI
    [ "$LAPTOP" = a8730g ] || return 0
    [ "$TS" != "$SRC" ] && tr=${TS##*/}                        # the tree being installed: its own config is the reference
    case $tr in LEOPARD|TIGER) return 0 ;; esac               # Darwin 9 and older keep the old value until a boot test
    case $(tree_on_target) in LEOPARD|TIGER) return 0 ;; esac  # a package without that tree (macOS15+ zip) installs EFI
    case $2 in $old|${old}0a) ;; *) return 0 ;; esac          # PlistBuddy ends the data with a newline
    case $(pbget "$peg:model" "$f" | tr -d '\000') in *"9600M GT"*) ;; *) return 0 ;; esac
    d=$(umask 077; mktemp -d /tmp/5920g-nvcap.XXXXXX 2>/dev/null) && [ -d "$d" ] && [ ! -L "$d" ] ||
        { echo "  Graphics card: no private temporary folder; the 8730G's display output settings were not updated (install again with Replace)."; return 0; }
    t="$d/nvcap"
    r="$ORIGSRC/LAPTOPS/a8730g/$tr/config-mbp51.plist"
    if [ -f "$r" ]; then
        pbget "$peg:NVCAP" "$r" | dd bs=1 count=20 of="$t" 2>/dev/null
        w=$(od -An -tx1 "$t" | tr -d ' \n')
    fi
    if [ ${#w} != 40 ] || [ "$w" = $old ]; then rm -rf "$d"; return 0; fi       # the package has no better value
    if pb "Import $peg:NVCAP $t" "$f" &&
       case $(pbget "$peg:NVCAP" "$f" | od -An -tx1 | tr -d ' \n') in $w|${w}0a) true ;; *) false ;; esac; then
        echo "  Graphics card: the 8730G's display output settings (NVCAP) were updated in the kept config."
        log "keep: a8730g NVCAP $old -> $w (a8730g-nvkeep-2)"
    else
        echo "  Graphics card: the 8730G's display output settings could not be updated in the kept config; install again with Replace."
    fi
    rm -rf "$d"
    return 0
}
gpu_hdmidvi() {      # hdmi-2 (24 Dec): a kept 5920G config gets NV_RmHDMIDisallowDisplayMask: the NVIDIA driver runs the HDMI port as DVI
    local f=$1 k=:NVRAM:Add:7C436110-AB2A-4BBB-A880-FE41995C9F82:NV_RmHDMIDisallowDisplayMask peg=':DeviceProperties:Add:PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)'
    case $(tree_on_target) in LEOPARD|TIGER) return 0 ;; esac
    case $(pbget "$peg:NVCAP" "$f" | od -An -tx1 | tr -d ' \n') in 0401010108000100060000000000010b01000000*) ;; *) return 0 ;; esac
    case $(pbget "$peg:model" "$f" | tr -d '\000') in *"8600M GS") ;; *) return 0 ;; esac
    [ "$(pbget "$k" "$f")" = 0xffffffff ] && return 0
    if pbset "$k" "$f" 0xffffffff string; then
        echo "  Graphics card: the HDMI port is set to work as DVI (the NVIDIA driver froze in HDMI mode)."
        log "keep: NV_RmHDMIDisallowDisplayMask 0xffffffff (hdmi-2)"
    else
        echo "  Graphics card: the HDMI setting could not be added to the kept config; install again with Replace for HDMI."
    fi
    return 0
}
gpu_nvcapfix() {     # hdmi-1 (17 Dec): a kept 5920G config with the old NVCAP (TV mask 0x000e: the VGA and HDMI ports
                     # driven as TV out, no HDMI picture, GPU hang on hot-plug) gets TV 0x0008 / head1 0x0006; nothing else changes
    local f=$1 peg=':DeviceProperties:Add:PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)' d t x
    x=$(pbget "$peg:NVCAP" "$f" | od -An -tx1 | tr -d ' \n')
    case $x in 040101010e0001000e0000000000010b01000000*) ;; *) gpu_nvcapfix_8730 "$f" "$x"; return 0 ;; esac
    d=$(umask 077; mktemp -d /tmp/5920g-nvcap.XXXXXX 2>/dev/null) && [ -d "$d" ] && [ ! -L "$d" ] ||    # hdmi-1c: private dir (runs as root)
        { echo "  Graphics card: no private temporary folder; the HDMI output settings were not corrected (install again with Replace)."; return 0; }
    t="$d/nvcap"
    printf '\004\001\001\001\010\000\001\000\006\000\000\000\000\000\001\013\001\000\000\000' > "$t" || return 0
    if pb "Import $peg:NVCAP $t" "$f" &&
       case $(pbget "$peg:NVCAP" "$f" | od -An -tx1 | tr -d ' \n') in 0401010108000100060000000000010b01000000*) true ;; *) false ;; esac; then
        echo "  Graphics card: HDMI and VGA output settings corrected (the kept config drove them as TV out)."
        log "keep: NVCAP TV mask 0x000e -> 0x0008, head1 0x0006 (hdmi-1)"
    else
        echo "  Graphics card: the HDMI output settings could not be corrected in the kept config; install again with Replace for HDMI."
    fi
    rm -rf "$d"
    return 0
}
gpu_keepfix() {      # gpu_keepfix kept-config ref-config (Keep mode, 1530l): a kept config whose GPU properties are exactly a
                     # generic card file (what a 1530k reinstall left: 10.9.5 hung at the Apple logo) gets the package
                     # config's own tuned GPU properties back when they are made for that same card; otherwise a warning
    local f=$1 r=$2 peg=':DeviceProperties:Add:PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)' m c slug="" x
    m=$(pbget "$peg:model" "$f" | tr -d '\000') || return 0
    [ -n "$m" ] || return 0
    for c in "$ORIGSRC"/LAPTOPS/gpu-cards/*.plist; do
        [ -f "$c" ] && [ "$(pbget ":model" "$c" | tr -d '\000')" = "$m" ] || continue
        x=$(pbget ":NVCAP" "$c" | od -An -tx1); [ -n "$x" ] || x=$(pbget ":ATY,DeviceID" "$c" | od -An -tx1)
        [ "$x" = "$(pbget "$peg:NVCAP" "$f" | od -An -tx1)" ] || [ "$x" = "$(pbget "$peg:ATY,DeviceID" "$f" | od -An -tx1)" ] || continue
        [ -z "$(pbget "$peg:VRAM,totalsize" "$f")" ] || continue
        slug=${c##*/}; slug=${slug%.plist}; break
    done
    [ -n "$slug" ] || return 0
    if [ -f "$r" ] && [ "$LAPTOP:$slug" != a8730g:9300mgs ] && gpu_own "$r" "$slug" && "$PB" -x -c "Print $peg" "$r" > "${RUNTMP:-/tmp}/5920g-gpu-own.$$.plist" 2>/dev/null; then
        pb "Delete $peg" "$f"
        if pb "Add $peg dict" "$f" && pb "Merge ${RUNTMP:-/tmp}/5920g-gpu-own.$$.plist $peg" "$f"; then
            echo "  Graphics card: the kept config had the generic $m settings from an earlier install; this laptop's own tuned settings are back."
            log "keep: GPU dict restored from $r (was the generic $slug card file)"
        fi
        rm -f "${RUNTMP:-/tmp}/5920g-gpu-own.$$.plist"
    else
        echo "  Graphics card: the kept config has the generic $m settings; kept as they are (if the system hangs at the Apple logo, install again with Replace)."
    fi
    return 0
}
gpu_apply() {         # 26 Nov: EFI5920G_PRESET_GPU=<slug> = the graphics card fitted (LAPTOPS/gpu-cards, pre-built by
                      # build-unified.py): its properties replace the config's own at the discrete GPU path, installed system only
    local f card ven leo gpu mb="" b s how peg=':DeviceProperties:Add:PciRoot(0x0)/Pci(0x1,0x0)/Pci(0x0,0x0)'
    gpu_mb() {        # vram-1 (24 Dec 2026): gpu_mb config MB bytes: the card's memory size in that copy (inside gpu_apply: check_gpu_keep loads that alone)
        local k="$peg:VRAM,totalsize" t="${RUNTMP:-/tmp}/5920g-gpu-mb.$$"
        printf "$3" > "$t" && pb "Import $k $t" "$1"
        if [ "$(pbget "$k" "$1" | od -An -tx1 | tr -d ' \n' | cut -c1-8)" != "$(od -An -tx1 "$t" | tr -d ' \n')" ]; then
            echo "The memory size could not be set in the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$1" "$t"; return 1
        fi
        rm -f "$t"
        echo "  Graphics memory: $2 MB, $how."
    }
    case ${EFI5920G_PRESET_GPU:-detect} in       # devopts-5 (owner 16 Dec): default = the card found in this laptop
        standard) return 0 ;;
        detect) EFI5920G_PRESET_GPU=""
                [ -n "$DETECTED" ] && [ "$DETECTED" = "$LAPTOP" ] && EFI5920G_PRESET_GPU=$(gpu_detect "$LAPTOP")
                [ -n "$EFI5920G_PRESET_GPU" ] && echo "  Graphics card: found in this laptop." ;;
    esac
    [ -n "$EFI5920G_PRESET_GPU" ] && [ "$CFG" != KEEP ] || return 0
    case ${CFG##*/} in *installer*|*dump-only*) echo "  Graphics card: kept as it is for an installer config (the card is set for the installed system)."; return 0 ;; esac
    gpu=$EFI5920G_PRESET_GPU     # vram-1 (24 Dec 2026): <slug>@<MB> = that card with that much memory
    case $gpu in *@*) mb=${gpu#*@}; gpu=${gpu%%@*} ;; esac
    how="as picked"
    # vramauto1 (24 Dec 2026): no size picked and this is the card in this laptop: its real size, read by SMC5920G / SMC8730G 1.6.9
    # (gpu-vram-mb), if the list has that size for the card. No such value (older driver, 10.4, 10.5, a real Mac): as before
    if [ -z "$mb" ] && [ -n "$DETECTED" ] && [ "$DETECTED" = "$LAPTOP" ] && [ "$(gpu_detect "$LAPTOP")" = "$gpu" ]; then
        b=$(ioreg -lw0 -p IOService 2>/dev/null | sed -n 's/.*"gpu-vram-mb" = \([0-9][0-9]*\).*/\1/p' | head -n 1)
        s=$(grep "^$LAPTOP|" "$ORIGSRC/LAPTOPS/gpu-cards/sizes.txt" 2>/dev/null | cut -d'|' -f2 | tr ';' '\n' | sed -n "s/^$gpu://p" | head -n 1)
        case ",$s," in *",$b,"*) [ -n "$b" ] && mb=$b && how="read from the card" ;; esac
        b=""
    fi
    case $mb in
        "") ;;
        128) b='\000\000\000\010' ;; 256) b='\000\000\000\020' ;;
        512) b='\000\000\000\040' ;; 1024) b='\000\000\000\100' ;;
        *) echo "There is no memory size \"$mb\" for a graphics card (128, 256, 512 or 1024). Pick the card again."; return 1 ;;
    esac
    card="$ORIGSRC/LAPTOPS/gpu-cards/$gpu.plist"
    [ -f "$card" ] || { echo "There is no graphics card \"$gpu\" in this package (LAPTOPS/gpu-cards). Pick the card again, or get a newer package."; return 1; }
    ven=$(grep "^$gpu|" "$ORIGSRC/LAPTOPS/gpu-cards/cards.txt" | cut -d'|' -f2)
    leo=$(grep "^$gpu|" "$ORIGSRC/LAPTOPS/gpu-cards/cards.txt" | cut -d'|' -f7)
    case ${EFI5920G_PRESET_REL:-any} in
        10.4) echo "  Graphics card: Mac OS X 10.4 keeps its own GeForce setup."; return 0 ;;
        10.5) [ "$leo" = 1 ] || { echo "  Graphics card: Mac OS X 10.5 has no driver for this card; the standard config is used."; return 0; }
              case $LAPTOP/$gpu in a8730g/9600mgt|a8730g/9300mgs-8730g) ;; a8730g/*|a8730g-ati/*)      # devopts-8730b
                  echo "  Graphics card: not tried on Mac OS X 10.5 in this laptop; the standard config is used."; return 0 ;; esac ;;
    esac
    [ -x "$PB" ] || { echo "The graphics card cannot be set: PlistBuddy is missing from this system. Make the EFI on a Mac with Mac OS X 10.5 or later. (EFI5920G_PRESET_GPU)"; return 1; }
    # 1530l (10.9.5 hung at the Apple logo after a reinstall from 1530k): the card the config is already set up for (its
    # own tuned GPU properties: NVCAP, display-cfg, VRAM, spoofed device-id) keeps those properties, never the generic card file
    if gpu_own "${CFGI:-$CFG}" "$gpu"; then
        echo "  Graphics card: $(grep "^$gpu|" "$ORIGSRC/LAPTOPS/gpu-cards/cards.txt" | cut -d'|' -f4), the card this config is made for: its own settings are kept."
        [ -n "$mb" ] || return 0
        [ "$how" != "read from the card" ] || [ "$(pbget "$peg:VRAM,totalsize" "${CFGI:-$CFG}" | od -An -tx1 | tr -d ' \n' | cut -c1-8)" != "$(printf "$b" | od -An -tx1 | tr -d ' \n')" ] || return 0
        f="${RUNTMP:-/tmp}/5920g-config-gpu.$$.plist"
        cp "${CFGI:-$CFG}" "$f" || return 1
        gpu_mb "$f" "$mb" "$b" || return 1
        CFGI=$f
        return 0
    fi
    f="${RUNTMP:-/tmp}/5920g-config-gpu.$$.plist"
    cp "${CFGI:-$CFG}" "$f" || return 1
    pb "Delete $peg" "$f"
    cp "$card" "${RUNTMP:-/tmp}/5920g-gpu-card.$$.plist" || return 1                 # PlistBuddy -c splits a path with spaces
    pb "Add $peg dict" "$f" && pb "Merge ${RUNTMP:-/tmp}/5920g-gpu-card.$$.plist $peg" "$f" || { echo "The graphics card could not be set in the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f"; return 1; }
    case $LAPTOP in a8730g|a8730g-ati)               # devopts-8730b: its 1920x1080 panel needs dual link with every card
        if [ -z "$(pbget "$peg:AAPL00,DualLink" "$f")" ]; then
            printf '\001\000\000\000' > "${RUNTMP:-/tmp}/5920g-gpu-dl.$$"
            pb "Import $peg:AAPL00,DualLink ${RUNTMP:-/tmp}/5920g-gpu-dl.$$" "$f"
            case $(pbget "$peg:AAPL00,DualLink" "$f" | od -An -tx1 | tr -d ' \n') in 01000000*) ;; *)
                echo "The graphics card could not be set in the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f"; return 1 ;; esac
        fi ;;
    esac
    [ "$(pbget "$peg:model" "$f")" = "$(pbget ":model" "$card")" ] || { echo "The card's properties did not stick in the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f"; return 1; }
    [ -z "$mb" ] || gpu_mb "$f" "$mb" "$b" || return 1
    CFGI=$f
    echo "  Graphics card: $(pbget ":model" "$card") ($ven)."
    return 0
}
bios_apply() {        # 2.9.4: EFI5920G_BIOS=mod|stock on the 5920 / 5920G: only that BIOS's DSDT patches stay on
    local keep drop f n i v k=0
    case $EFI5920G_BIOS in mod) keep=34310; drop=36353 ;; stock) keep=36353; drop=34310 ;; *) return 0 ;; esac
    [ "$CFG" = KEEP ] && return 0
    [ -x "$PB" ] || { echo "The BIOS choice cannot be applied: PlistBuddy is missing from this system. Make the EFI on a Mac with Mac OS X 10.5 or later. (EFI5920G_BIOS)"; return 1; }
    f="${RUNTMP:-/tmp}/5920g-config-bios.$$.plist"
    cp "${CFGI:-$CFG}" "$f" || return 1
    n=$(pbn ACPI:Patch "$f"); i=0
    while [ $i -lt "$n" ]; do
        v=$(pbget ":ACPI:Patch:$i:TableLength" "$f")
        if [ "$v" = "$drop" ]; then pb "Set :ACPI:Patch:$i:Enabled false" "$f"; k=$((k + 1)); fi
        i=$((i + 1))
    done
    CFGI=$f
    echo "  BIOS: $([ "$keep" = 34310 ] && echo "modded 1.3813 (DSDT 34310 bytes)" || echo "stock 1.3813 (DSDT 36353 bytes)"), $k patches of the other BIOS switched off."
    return 0
}
autodump_apply() {   # logs1222i: OpenCore 1.0.9 wants HideVerbose in every driver entry (older ones refuse it)
    local src f n
    [ -n "$EFI5920G_AUTODUMP" ] || return 0
    [ "$CFG" = KEEP ] && return 0
    [ -x "$PB" ] || { echo "The hardware dump cannot be added to the config: PlistBuddy is missing from this system. Make the EFI on a Mac with Mac OS X 10.5 or later. (EFI5920G_AUTODUMP)"; return 1; }
    if [ -n "$MOREID" ]; then          # more-dump-3: a ready EFI does not carry the two files; TS is its copy in /tmp
        for n in Drivers/LaptopDumpDrv.efi Tools/LaptopDump.efi; do
            mkdir -p "$TS/EFI/OC/${n%/*}" && cp "$ORIGSRC/EFI/OC/$n" "$TS/EFI/OC/$n" ||
                { echo "The hardware dump could not be added: EFI/OC/$n is missing from this package, or /tmp is full. Copy the whole package again from its disk image or zip, then try again."; return 1; }
        done
    fi
    src=${CFGI:-$CFG}
    f="${RUNTMP:-/tmp}/5920g-config-autodump.$$.plist"
    cp "$src" "$f" || return 1
    n=$(pbn UEFI:Drivers "$f")
    pb "Add :UEFI:Drivers:$n dict" "$f" && pb "Add :UEFI:Drivers:$n:Path string LaptopDumpDrv.efi" "$f" \
        && pb "Add :UEFI:Drivers:$n:Enabled bool true" "$f" && pb "Add :UEFI:Drivers:$n:LoadEarly bool false" "$f" \
        && pb "Add :UEFI:Drivers:$n:Arguments string" "$f" \
        && { [ -z "$(pbget ":UEFI:Drivers:0:HideVerbose" "$f")" ] || pb "Add :UEFI:Drivers:$n:HideVerbose bool false" "$f"; } \
        && pb "Add :UEFI:Drivers:$n:Comment string LaptopDump at every start (EFI5920G_AUTODUMP)" "$f" \
        || { echo "The hardware dump could not be added to the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f"; return 1; }
    [ "$(pbget ":UEFI:Drivers:$n:Path" "$f")" = LaptopDumpDrv.efi ] || { echo "The hardware dump entry did not stick in the copy of the config: /tmp may be full. Free some space, then try again."; rm -f "$f"; return 1; }
    CFGI=$f
    echo "  Hardware dump: OpenCore runs LaptopDump.efi by itself at every start (files in LAPTOP-DUMP on $P)."
    return 0
}

# ---------------------------------------------------------------- the three jobs
# 1529u (on request): after a
# good install in Terminal, the extras go on every Mac OS X system here by default (install-all-extras.command: this
# system, then each other installed system for its own release, unmounted ones mounted for the run). The window app does
# this itself (EFI5920G_GUI), and an installer stick's config is not for the systems here.
offer_extras() {
    local ia="$ORIGSRC/install-all-extras.command" a
    [ -z "$EFI5920G_GUI" ] && [ -z "$EFI5920G_PRESET_PART" ] && [ -f "$ia" ] && [ -d "$ORIGSRC/Extras" ] || return 0
    case $CFG in *installer.plist) return 0 ;; esac
    BACKLBL="Not now" pick "Set up the extras now (AspireSMC, its pane, sleep settings, the laptop fixes)?" 1 \
        "Every Mac OS X system here|This one and every other installed system, each for its own release (default)" \
        "Only this system|$(osname "$(sw_vers -productVersion 2>/dev/null)")"
    case $PICK in 1) a=1 ;; 2) a=0 ;; *) echo "The extras were not set up. Set them up later in Install Acer EFI (Extras…)."; return 0 ;; esac
    log "extras: install-all-extras.command EFI5920G_ALL=$a"
    if [ "$(id -u)" != 0 ]; then /usr/bin/env EFI5920G_ALL=$a /bin/sh "$ia"
    elif [ -n "$SUDO_USER" ] && [ "$SUDO_USER" != root ]; then sudo -u "$SUDO_USER" /usr/bin/env EFI5920G_ALL=$a /bin/sh "$ia"
    else echo "The extras were not set up: this installer runs as root, and they are set up per user. Set them up later in Install Acer EFI (Extras…)."; fi

    return 0
}

confirm_and_run() {
    local a
    if [ -z "$MOREID" ]; then          # a MORE-LAPTOPS EFI is built for its laptop: only the serial numbers change
        variant_5920g || { echo "Cancelled. Nothing was changed."; return 1; }
        model_overlay || { echo "Cancelled. Nothing was changed."; return 1; }
        devices_apply || { echo "Cancelled. Nothing was changed."; return 1; }     # 1530e devopts
        mac_apply || { echo "Cancelled. Nothing was changed."; return 1; }
        gpu_apply || { echo "Cancelled. Nothing was changed."; return 1; }
        lanmac_apply || { echo "Cancelled. Nothing was changed."; return 1; }
    fi
    smbios_apply || { echo "Cancelled. Nothing was changed."; return 1; }
    if [ -z "$MOREID" ]; then
        bios_apply || { echo "Cancelled. Nothing was changed."; return 1; }
    fi
    autodump_apply || { echo "Cancelled. Nothing was changed."; return 1; }     # more-dump-3: the ready EFIs too
    summary
    check_refs || { echo "Cancelled. Nothing was changed."; return 1; }
    older_efi || { echo "Cancelled: the newer EFI on $P stays. Nothing was changed."; return 1; }
    if [ -n "$EFI5920G_PLAN_ONLY" ]; then       # 21 Nov: the window installer shows this summary before it asks
        ocv_plan
        echo "PLAN OK: nothing was written."
        echo "TARGET $P $WHOLE ${HAVE_EFI:-0} ${HAVE_OC:-0} ${HAVE_BOOT:-0}"
        return 0
    fi
    # made by Legacy Software Update, gone after the restart. Line 2 = kern.bootsessionuuid (10.9+): one from an earlier start doesn't count
    rs_now=$(sysctl -n kern.bootsessionuuid 2>/dev/null); rs_was=$(sed -n 2p /var/run/acer-restart-needed 2>/dev/null)
    if [ -f /var/run/acer-restart-needed ] && { [ -z "$rs_now" ] || [ -z "$rs_was" ] || [ "$rs_now" = "$rs_was" ]; }; then
        echo "Restart first: an Apple update is waiting for it. Nothing was changed."
        exit 75
    fi
    if [ -n "$EFI5920G_PRESET_YES" ] && [ "$EFI5920G_PRESET_YES" = "$WHOLE" ]; then
        # 19 Nov: the caller (make-installer-usb in batch mode, for the window app) already had the erase of this very
        # disk confirmed
        echo "Writing to $WHOLE was already confirmed in the window."
    elif [ "$BOOTMODE" = full ]; then
        printf 'This rewrites the boot sectors of %s (the old ones are saved first). Type YES to continue, or press Return to cancel: ' "$WHOLE"
        read -r a || exit 1
        [ "$a" = YES ] || { echo "Cancelled. Nothing was changed."; return 1; }
    else
        yesno "Go ahead?" GO_AHEAD || { echo "Cancelled. Nothing was changed."; return 1; }
    fi
    local failed="" sdf
    if run_install; then
        echo
        if [ -n "$BOOT0_LEFT" ]; then echo "INSTALLED: the EFI is on $P. One step is left, at the end."; else echo "FINISHED: $P is ready."; other_efis; fi
        # sd-icons-2: an SD card's macOS / installer gets the SD picker icon (touches SD-card volumes only, never mounts)
        sdf="$ORIGSRC/sd-flavour.sh"; [ -f "$sdf" ] || sdf="$ORIGSRC/Extras/sd-flavour.sh"      # 23 Dec: the image has it in Extras
        if [ -f "$sdf" ]; then
            if [ "$(id -u)" = 0 ]; then bash "$sdf"; else $SUDON bash "$sdf"; fi >> "$BK/install-log.txt" 2>&1
        fi
        offer_extras
    else
        failed=1
        echo
        line
        echo "The install did not finish: the reason is in the lines above. Every step is also in $BK/install-log.txt."
        line
    fi
    offer_unmount
    [ -z "$failed" ] && [ -n "$BOOT0_LEFT" ] && boot0_left_text      # bootlive1: the last words of the run
    [ -n "$failed" ] && [ -n "$EFI5920G_GUI" ] && return 1     # the window installer goes by the exit code
    return 0
}

# Quick install: where, which partition, which Mac OS X (+ installed or installer on an external disk), logging.
# The rest is the recommended setting: Replace (the old EFI backed up to this Mac), MacBookPro4,1, the boot file
# renewed - and the full boot code only if the partition has none yet and you say yes.
quick_install() {
    local i rel kind place opts
    choose_where  || return 1
    choose_target || return 1
    choose_laptop || return 1
    [ -n "$MOREID" ] && { more_install quick; return; }
    place=$WHERE
    [ "$place" = any ] && place=$(disk_place "$WHOLE")
    MODE=replace
    BACKUP=none
    [ -n "$HAVE_EFI" ] && BACKUP=home
    opts=()
    i=0
    while [ $i -lt ${#OSREL[@]} ]; do
        opts[$i]=${OSLAB[$i]}
        i=$((i + 1))
    done
    pick "Which Mac OS X will start from $P?" 1 "${opts[@]}"
    [ "$PICK" = 0 ] && return 1
    rel=${OSREL[$((PICK - 1))]}
    kind=installed
    [ -f "$(cfgpath "$rel" installed-mkext)" ] && kind=installed-mkext      # 1530d: Mkext is the default installed system
    if [ "$place" = external ] && [ "$rel" != 10.12-26 ] && [ "$rel" != 12-15 ] && [ "$rel" != 11-26 ]; then      # 10.12 - 26: one config for both
        i=${OSLAB[$((PICK - 1))]}
        choose_kind "${i%%|*}" 2 "$rel" || return 1
    fi
    choose_build || return 1
    if [ "$(lap_f "$LAPTOP" 4)" = 51 ] && [ "$rel" != 10.4 ] && [ -f "$(cfgpath "$rel" "mbp51-$kind")" ]; then
        kind=mbp51-$kind                     # Montevina: MacBookPro5,1 (same chipset generation, GeForce 9600M GT)
    fi
    CFG=$(cfgpath "$rel" "$kind")
    [ -f "$CFG" ] || { echo "${CFG#"$SRC"/} is not in this folder, so nothing was installed. Copy the whole package again from its disk image or zip."; return 1; }
    cfg_chosen || return 1
    BOOTMODE=none
    if [ -f "$(lbdir)/boot" ]; then
        BOOTMODE='file'
        if [ -z "$HAVE_BOOT" ]; then
            echo
            echo "$P has no OpenDuet boot file yet: the BIOS can only start OpenCore from it with the boot code."
            if yesno "Install the boot code as well (MBR of $WHOLE and boot sector of $P; the old ones are saved)?" BOOT_CODE; then
                boot_full_ok && BOOTMODE=full
            fi
        fi
    fi
    confirm_and_run
}

flush_keys() {      # keys pressed while the stick was written (minutes of asr) must not answer the next menus
    local junk
    [ -t 0 ] || return 0
    while IFS= read -rsn1 -t 1 junk; do :; done
    return 0
}

catalog_cfg() {      # 1530e: EFI5920G_PRESET_CONFIG = one catalog row of the build being installed, used as it is
    local p=$EFI5920G_PRESET_CONFIG n
    if ! cat_safe "$p"; then
        log "config: refused EFI5920G_PRESET_CONFIG=$p (not a path inside the package)"
        echo "@@FAIL EFI5920G_PRESET_CONFIG=$p is not a path inside the package, so nothing was installed."
        return 1
    fi
    n=$(cat_rows "$(cat_file)" "$BUILD" | awk -F '\t' -v p="$p" '$1 == p { print "=" $5; exit }')
    if [ -z "$n" ]; then
        log "config: refused $p (not in the $BUILD catalog)"
        echo "@@FAIL $p is not in the $BUILD build's list of setups (alt-configs/CATALOG.tsv), so nothing was installed. Copy the whole package again from its disk image or zip, or pick another setup."
        return 1
    fi
    n=${n#=}
    if [ ! -f "$(cat_base)/$p" ]; then
        log "config: refused $p [$n] (file missing from the $BUILD build)"
        echo "@@FAIL $n ($p) is not in the $BUILD build of this folder, so nothing was installed. Copy the whole package again from its disk image or zip."
        return 1
    fi
    CFG=$(cat_base)/$p
    EFI5920G_PRESET_VARIANT=""; EFI5920G_PRESET_MODEL=""      # the catalog config is installed as it is
    log "config: $p [$n] ($BUILD build)"
    echo "  Setup: $n ($p)"
    return 0
}

catalog_menu() {     # 1530e: Special configs = the catalog by group, tests last; 0 = CFG set, 1 = Back, 2 = "Other file..."
    local cf rows gs g l oIFS i cb
    cf=$(cat_file); cb=$(cat_base)
    local -a groups opts files
    [ -f "$cf" ] || return 2
    rows=$(cat_here "$cf" "$BUILD" "$cb")
    [ -n "$rows" ] || return 2
    gs=$(echo "$rows" | awk -F '\t' '!s[$4]++ { if (tolower($4) ~ /^test/) t = t $4 "\n"; else print $4 } END { printf "%s", t }')
    oIFS=$IFS; IFS='
'
    groups=($gs)
    IFS=$oIFS
    while :; do
        opts=()
        for g in "${groups[@]}"; do
            opts[${#opts[@]}]="$g|$(echo "$rows" | awk -F '\t' -v g="$g" '$4 == g { n++ } END { print n " setup" (n == 1 ? "" : "s") }')"
        done
        opts[${#opts[@]}]="Other file...|Any config in this folder, by its path"
        pick "Which kind of setup?" "" "${opts[@]}"
        [ "$PICK" = 0 ] && return 1
        [ "$PICK" -gt "${#groups[@]}" ] && return 2
        g=${groups[$((PICK - 1))]}
        opts=(); files=()
        oIFS=$IFS; IFS='
'
        for l in $(echo "$rows" | awk -F '\t' -v g="$g" '$4 == g { gsub(/\|/, "/", $5); gsub(/\|/, "/", $6); print $1 "\t" $5 "|" $6 }'); do
            files[${#files[@]}]=${l%%	*}
            opts[${#opts[@]}]=${l#*	}
        done
        IFS=$oIFS
        pick "Which $g setup?" "" "${opts[@]}"
        [ "$PICK" = 0 ] && continue
        i=$((PICK - 1))
        CFG=$cb/${files[$i]}
        log "config: ${files[$i]} [${opts[$i]%%|*}] ($BUILD build)"
        return 0
    done
}

preset_install() {   # every answer from EFI5920G_PRESET_* (see the header); the summary is still confirmed
    flush_keys
    case $EFI5920G_PRESET_REL in 10.6-10.9|10.6-10.7)      # 1530d: the removed cacheless sets (an older app) = All releases
        log "EFI5920G_PRESET_REL=$EFI5920G_PRESET_REL is no longer offered; using any (All releases)"
        echo "  $EFI5920G_PRESET_REL is no longer offered: All releases is used instead."
        EFI5920G_PRESET_REL=any ;;
    esac
    P=$EFI5920G_PRESET_PART
    case $P in disk[0-9]*s[0-9]*) ;; *) echo "\"$P\" is not a partition identifier, so nothing was done. Pick the partition again. (EFI5920G_PRESET_PART)"; return 1 ;; esac
    diskutil info "$P" >/dev/null 2>&1 || { echo "There is no $P: it may have been unplugged. Plug it back in, then try again."; return 1; }
    if is_internal "${P%s*}"; then echo "${P%s*} is an internal disk: on this macOS only USB and external disks are written. Pick a partition on a stick."; return 1; fi
    WHOLE=${P%s*}
    PNUM=${P##*s}
    prog 5 "Mounting ${P}…"
    mount_target || return 1
    prog 12 "Reading what is on ${P}…"
    MODE=replace
    BACKUP=none
    [ -n "$HAVE_EFI" ] && BACKUP=home
    choose_laptop || return 1
    [ -n "$MOREID" ] && { more_install preset; return; }       # 26 Nov: its own Release EFI, no build question
    [ "$EFI5920G_PRESET_BUILD" = release ] && prog 15 "Putting the Release build together…"
    case $EFI5920G_PRESET_BUILD in
        debug|release) set_build "$EFI5920G_PRESET_BUILD" ;;
        *) choose_build || return 1 ;;
    esac
    if [ -n "$EFI5920G_PRESET_CONFIG" ]; then
        catalog_cfg || return 1
    else
        kind=${EFI5920G_PRESET_KIND:-installer}
        # 1530d: no kind given = Mkext where the release has it (Terminal presets); the app and the USB maker always pass one
        [ -z "$EFI5920G_PRESET_KIND" ] && [ -f "$(cfgpath "${EFI5920G_PRESET_REL:-any}" installed-mkext)" ] && kind=installed-mkext
        [ "$EFI5920G_PRESET_MODEL" = mbp51 ] && kind=mbp51-$kind
        [ "$EFI5920G_PRESET_MODEL" = mbp31 ] && [ -f "$(cfgpath "${EFI5920G_PRESET_REL:-any}" "mbp31-$kind")" ] && kind=mbp31-$kind
        if [ -z "$EFI5920G_PRESET_MODEL" ] && [ "$(lap_f "$LAPTOP" 4)" = 51 ] && [ -f "$(cfgpath "${EFI5920G_PRESET_REL:-any}" "mbp51-$kind")" ]; then
            kind=mbp51-$kind
        fi
        CFG=$(cfgpath "${EFI5920G_PRESET_REL:-any}" "$kind")
        if [ -z "$CFG" ] || [ ! -f "$CFG" ]; then   # 1530h M1: the laptop and release by name; unzip advice only when the package is incomplete
            if [ -f "$SRC/EFI/OC/config.plist" ] && [ -d "$SRC/alt-configs" ]; then
                echo "$(lap_name) has no $(kindname "$kind") setup for $(rel_label "${EFI5920G_PRESET_REL:-any}"), so nothing was installed. Pick another release or start-up kind."
            else
                echo "There is no config for $(lap_name) / $(rel_label "${EFI5920G_PRESET_REL:-any}") / $(kindname "$kind") in this folder, so nothing was installed. The folder is missing files: copy the whole of the newest package again from its disk image or zip."
            fi
            return 1
        fi
    fi
    cfg_chosen || return 1
    BOOTMODE=none
    if [ -f "$(lbdir)/boot" ]; then
        BOOTMODE=file
        if [ "$EFI5920G_PRESET_BOOT" = full ]; then
            boot_full_ok && BOOTMODE=full
        fi
    fi
    confirm_and_run
}

# 21 Nov: Back Up in the window installer: EFI5920G_PRESET_PART=diskNsM EFI5920G_PRESET_BACKUP=1 - the EFI folder and
# the 'boot' file of that partition go to ~/5920G-EFI-backups, nothing on the partition is changed
preset_backup() {
    P=$EFI5920G_PRESET_PART
    case $P in disk[0-9]*s[0-9]*) ;; *) echo "\"$P\" is not a partition identifier, so nothing was done. Pick the partition again. (EFI5920G_PRESET_PART)"; return 1 ;; esac
    diskutil info "$P" >/dev/null 2>&1 || { echo "There is no $P: it may have been unplugged. Plug it back in, then try again."; return 1; }
    WHOLE=${P%s*}
    PNUM=${P##*s}
    prog 10 "Mounting ${P}…"
    mount_target || return 1
    prog 40 "Saving the EFI that is on ${P}…"
    STAMP=$(date +%Y%m%d-%H%M%S)
    bk_ok || return 1
    if [ -n "$HAVE_EFI" ]; then
        MODE=replace; BACKUP=home
        do_backup || { echo "The backup did not finish: $BK may be full or not writable. Check your home folder's free space, then try again."; return 1; }
    elif [ -n "$HAVE_BOOT" ]; then
        mkdir -p "$BK/EFI-$P-$STAMP" && cp "$MP/boot" "$BK/EFI-$P-$STAMP/boot" || { echo "The backup did not finish: $BK may be full or not writable. Check your home folder's free space, then try again."; return 1; }
        echo "Saved the 'boot' file in $BK/EFI-$P-$STAMP."
        log "backup boot file $P -> $BK/EFI-$P-$STAMP"
    else
        echo "Nothing to back up on $P: no EFI folder and no 'boot' file."
    fi
    prog 100 "Done"
    return 0
}

custom_install() {
    choose_where  || return 1
    choose_target || return 1
    choose_laptop || return 1
    [ -n "$MOREID" ] && { more_install custom; return; }     # 26 Nov: a ready EFI: no build, tree or boot code to choose
    choose_build  || return 1
    choose_mode   || return 1
    choose_backup || return 1
    choose_config || return 1
    cross_tree
    choose_boot   || return 1
    confirm_and_run
}

backup_only() {
    local dst
    choose_where  || return 1
    choose_target || return 1
    STAMP=$(date +%Y%m%d-%H%M%S)
    if [ -n "$HAVE_EFI" ]; then
        MODE=replace; BACKUP=home
        do_backup || echo "The backup did not finish: $BK may be full or not writable. Check your home folder's free space, then try again."
    elif [ -n "$HAVE_BOOT" ]; then
        dst="$BK/EFI-$P-$STAMP"
        mkdir -p "$dst" && cp "$MP/boot" "$dst/boot" && echo "Saved the 'boot' file in $dst." && log "backup boot file $P -> $dst"
    else
        echo "Nothing to back up on $P: no EFI folder and no 'boot' file."
    fi
    offer_unmount
    return 0
}

show_help() {
    local a
    echo
    line
    echo "OpenCore EFI installer for the Acer Aspire 5920G and the other laptops"
    echo
    echo "  Quick install    four questions: where, which partition, which Mac OS X, logging."
    echo "                   Replaces EFI/OC and EFI/BOOT (the old ones are copied to $BK first),"
    echo "                   MacBookPro4,1, renews the OpenDuet 'boot' file."
    echo "  Custom install   every choice: Debug or Release, replace / update / config only, backup,"
    echo "                   every config (special configs too), MacBookPro4,1 or 5,1, boot code."
    echo "  Back up          copies a partition's EFI folder and 'boot' file to $BK."
    echo "  Which laptop     Maker, then era (processor and year), then model: $((${#LAPTOPS[@]} + MORE_N)) laptops."
    echo "                   Core 2 Duo Acer / Dell (2007 - 2008): this folder's trees with that laptop's configs."
    echo "                   The $MORE_N others (MORE-LAPTOPS, 2012 - 2020): each its own ready OpenCore EFI,"
    echo "                   checked file by file and installed as it is (all untested by us on those models)."
    echo
    echo "  Nothing is written before the summary is confirmed. Boot sectors are only written when you"
    echo "  choose it and type YES; the old ones are saved first, with the commands to put them back."
    echo "  Other loaders' folders in EFI (Microsoft, ubuntu and so on) are never touched."
    echo
    echo "  Main config: $(cfginfo "$ORIGSRC/EFI/OC/config.plist")"
    [ -f "$ORIGSRC/LEOPARD/EFI/OC/config.plist" ] && echo "  10.5 tree:   $(cfginfo "$ORIGSRC/LEOPARD/EFI/OC/config.plist")"
    [ -f "$ORIGSRC/MOUNTAINLION-ELCAPITAN/EFI/OC/config.plist" ] && echo "  10.8-10.11:  $(cfginfo "$ORIGSRC/MOUNTAINLION-ELCAPITAN/EFI/OC/config.plist")"
    [ -f "$ORIGSRC/SIERRA-TAHOE/EFI/OC/config.plist" ] && echo "  10.12-26:    $(cfginfo "$ORIGSRC/SIERRA-TAHOE/EFI/OC/config.plist")"
    echo "  10.12 - 26: after installing 11 or later, use Post-Install Root Patch in OpenCore Legacy Patcher (Extras/modern/README.md)."
    echo "  Log of every install: $BK/install-log.txt"
    echo
    echo "  Keys: Up/Down (or j/k) move, Enter selects, Esc / Left / q goes back, a number jumps to that line."
    echo "  With VoiceOver, use Install Acer EFI instead: it does the same in a window."
    line
    printf 'Press Return to go back to the menu. '
    read -r a || exit 1
}

# ---------------------------------------------------------------- main
on_exit() {
    [ -n "$RELTMP" ] && rm -rf "$RELTMP"
    ocv_clean 2>/dev/null                       # rev1b: the kept-config check folder (any return, Ctrl-C)
    [ -n "$MORE_TMP" ] && rm -rf "$MORE_TMP"
    if [ "$(id -u)" = 0 ] && [ -n "$SUDO_UID" ] && [ "$SUDO_UID" != 0 ] && [ -d "$BK" ]; then
        chown -R "$SUDO_UID:${SUDO_GID:-20}" "$BK" 2>/dev/null     # sudo keeps HOME: do not leave root's files there
    fi
    [ -z "$RUNTMP" ] || [ "$RUNTMP" = /dev/null ] || rm -rf "$RUNTMP"
    [ -n "$TUI" ] && printf '%s' "$T_SHOW"
}
trap on_exit EXIT
stop_traps
# 21 Nov: lists for the window installer (Install Acer EFI.app): one record per line, tab-separated, nothing mounted or
# written. EFI5920G_LIST=targets | releases | laptops | info
if [ -n "$EFI5920G_LIST" ]; then
    case $EFI5920G_LIST in
        targets)
            WHERE=any
            scan_targets
            i=0
            while [ $i -lt ${#T_ID[@]} ]; do
                d=${T_DESC[$i]}
                printf 'T\t%s\t%s\t%s\t%s\n' "${T_ID[$i]}" "$(disk_place "${T_ID[$i]%s*}")" "${d%%|*}" "${d#*|}"
                i=$((i + 1))
            done
            printf 'S\t%s\n' "$SYSDISK" ;;
        releases)
            i=0
            while [ $i -lt ${#OSREL[@]} ]; do
                r=${OSREL[$i]}
                l=${OSLAB[$i]}
                a=0; b=0; c=0; d=0
                [ -f "$(cfgpath "$r" installed)" ] && a=1
                [ -f "$(cfgpath "$r" installer)" ] && b=1
                [ -f "$(cfgpath "$r" mbp51-installed)" ] && c=1
                [ -f "$(cfgpath "$r" installed-mkext)" ] && d=1          # 2.9.4: 4th flag, older apps read 3
                # 1530d: field 6 = the 5920G hardware variants this release really has (variant_5920g's file rule,
                # installed config); the L line lists the all-releases ones. Older apps read 5 fields.
                vr=""; f=$(cfgpath "$r" installed)
                case $f in */EFI/OC/config.plist) f="${f%/EFI/OC/config.plist}/alt-configs/config" ;; *) f=${f%.plist} ;; esac
                for v in $HW5920G; do [ -f "$f-$v.plist" ] && vr="$vr $v"; done
                # 17 Dec: field 7 = main (the main menu) / more (under "More releases"); older apps read 6 fields
                printf 'R\t%s\t%s\t%s\t%s%s%s%s\t%s\t%s\n' "$r" "${l%%|*}" "${l#*|}" "$a" "$b" "$c" "$d" "${vr# }" "$([ $i -lt $OSMAIN ] && echo main || echo more)"
                i=$((i + 1))
            done ;;
        laptops)
            for r in "${LAPTOPS[@]}"; do
                id=${r%%|*}; vi=""; vs=""                    # 2.9.4: fields 6 / 7 = variants of the installed / installer config
                if [ "$id" = a5920g ]; then
                    for v in $HW5920G; do [ -f "$SRC/alt-configs/config-$v.plist" ] && vi="$vi $v"; done
                else
                    for f in "$ORIGSRC/LAPTOPS/$id/EFI"/config-*.plist; do
                        [ -f "$f" ] || continue
                        v=${f##*/config-}; v=${v%.plist}
                        # 1530f: installed-mkext(-*) is a kind, not a hardware variant
                        case $v in *+*|installer-mb41|installer-mbp31|installer|mbp51*|mb41|mbp31|installed-mkext|installed-mkext-*) ;; installer-*) vs="$vs ${v#installer-}" ;; *) vi="$vi $v" ;; esac
                    done
                fi
                gc=$(grep "^$id|" "$ORIGSRC/LAPTOPS/gpu-cards/fit.txt" 2>/dev/null | cut -d'|' -f2)   # 26 Nov: field 8 = cards
                gs=$(grep "^$id|" "$ORIGSRC/LAPTOPS/gpu-cards/sizes.txt" 2>/dev/null | cut -d'|' -f2)     # vram-1 (24 Dec 2026): field 9 = their memory sizes
                printf 'L\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$(echo "$r" | cut -d'|' -f2)" "$(echo "$r" | cut -d'|' -f4)" \
                    "$(echo "$r" | cut -d'|' -f6)" "${vi# }" "${vs# }" "$gc" "$gs"
            done
            # 26 Nov: M = a MORE-LAPTOPS model (id, maker, era, name, Mac model, LaptopSMC 1/0); P = every laptop in the
            # picker's order (maker, era, id, name, L or M, hint, year): the window app's Maker > era > model popups
            [ "$MORE_N" -gt 0 ] && awk -F '\t' '$1 != "" { printf "M\t%s\t%s\t%s\t%s\t%s\t%s\n", $1, $2, $4, $5, $6, $7 }' "$MORE/models.txt"
            lap_table | awk -F '\t' '{ printf "P\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n", $1, $4, $6, $5, $7, $8, $3 }'
            detect_laptop
            printf 'D\t%s\t%s\n' "$DETECTED" "$DETECT_WHY"
            # 1530e devopts: Q = a device option (laptop, slot, slot title, option, label, default 1 / 0, support as
            # "<first Darwin>-<last Darwin>:<native|ours|oclp|none>:<words>;..."); Y = the ones found in this machine.
            # 10 Dec (on request): they were O / X, which Install Acer EFI reads from the same list
            # file as other installed systems / passed-over disks; never use O, U, X or C here (gate list_letters)
            if [ -f "$(dev_awk)" ]; then
                for r in "$ORIGSRC/LAPTOPS/devices.txt" "$MORE/devices.txt"; do     # 1530e devopts-2: the ready EFIs too
                    [ -f "$r" ] && awk -F '\t' '$1 !~ /^#/ && NF >= 8 { printf "Q\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n", $1, $2, $3, $4, $5, $7, $8 }' "$r"
                done
                if [ -n "$DETECTED" ]; then for r in $(dev_detect "$DETECTED"); do printf 'Y\t%s\t%s\n' "${r%%=*}" "${r#*=}"; done; fi
                if [ -n "$DETECTED" ]; then r=$(gpu_detect "$DETECTED"); [ -n "$r" ] && printf 'Y\tgpu\t%s\n' "$r"; fi   # devopts-5
            fi ;;
        info)
            # 1529g: third field 1 = "only external disks are offered" for the window app; not on a machine whose own
            # disk is offered (ALLOW_WHY)
            a=${MODERN:-0}; [ -n "$ALLOW_WHY" ] && a=0
            printf 'V\t%s\t%s\t%s\n' "$(sw_vers -productVersion 2>/dev/null)" "$DARWIN" "$a"
            have_release && printf 'B\trelease\n'
            printf 'F\t%s\n' "$ORIGSRC"
            printf 'N\t%s\t%s\t%s\n' "${#LAPTOPS[@]}" "$MORE_N" "$THIS_LAP" ;;   # 26 Nov: how many laptops, this one
        variants|variantfile)
            # 1530f: V<TAB>laptop<TAB>release<TAB>kind<TAB>variants = the hardware variants that install for that laptop
            # (EFI5920G_PRESET_LAPTOP, default a5920g), release and kind, found by var_file as the install finds them;
            # empty = none (also where the laptop has no config folder for that tree). Every release of the R lines but
            # dump, every kind whose config is in this package. variantfile: EFI5920G_PRESET_REL / _KIND / _VARIANT ->
            # F<TAB>the file that installs (rc 0), or rc 1 (no such file) / 2 (no config folder for that tree).
            LAPTOP=${EFI5920G_PRESET_LAPTOP:-a5920g}
            if ! lap_rec "$LAPTOP" >/dev/null; then
                more_rec "$LAPTOP" >/dev/null && exit 0          # a MORE-LAPTOPS EFI: no hardware variants
                echo "EFI5920G_LIST=$EFI5920G_LIST: there is no laptop \"$LAPTOP\" in this package"; exit 1
            fi
            [ "$EFI5920G_PRESET_BUILD" = release ] && have_release && { rel_shadow || exit 1; }
            if [ "$EFI5920G_LIST" = variantfile ]; then
                vf_one() {   # vf_one release kind variant -> var_file's answer (1 also = no config of that kind), VARF
                    VARF=""; LAPCFG=""
                    CFG=$(cfgpath "$1" "$2")
                    [ -n "$CFG" ] && [ -f "$CFG" ] || return 1
                    cfg_ts
                    [ "$LAPTOP" = a5920g ] || lap_cfg
                    var_file "$3" || return $?
                    # the real file: the Release list folder (rel_shadow, links only) goes at exit
                    [ -h "$VARF" ] && VARF=$(ls -l "$VARF" | sed 's/.* -> //')
                    VARF="$(cd -P "${VARF%/*}" && pwd -P)/${VARF##*/}"
                    return 0
                }
                if [ -n "$EFI5920G_PRESET_VARIANT" ]; then
                    vf_one "${EFI5920G_PRESET_REL:-any}" "${EFI5920G_PRESET_KIND:-installed}" "$EFI5920G_PRESET_VARIANT"; r=$?
                    [ $r = 0 ] && printf 'F\t%s\n' "$VARF"
                    exit $r
                fi
                # no variant given: "release<TAB>kind<TAB>variant" lines on stdin, one Q line each (the gate's check)
                while IFS='	' read -r a b c; do
                    [ -n "$c" ] || continue
                    vf_one "$a" "$b" "$c"; r=$?
                    printf 'Q\t%s\t%s\t%s\t%s\t%s\n' "$a" "$b" "$c" "$r" "$VARF"
                done
                exit 0
            fi
            i=0
            while [ $i -lt ${#OSREL[@]} ]; do
                r=${OSREL[$i]}; i=$((i + 1))
                [ "$r" = dump ] && continue
                for k in installed installed-mkext installer mbp51-installed mbp51-installed-mkext mbp51-installer; do
                    CFG=$(cfgpath "$r" "$k")
                    [ -n "$CFG" ] && [ -f "$CFG" ] || continue
                    printf 'V\t%s\t%s\t%s\t%s\n' "$LAPTOP" "$r" "$k" "$(var_list)"
                done
            done ;;
        configs)        # 1530e: the "Other setup..." list of the window apps (see the header)
            b=debug; [ "$EFI5920G_PRESET_BUILD" = release ] && have_release && b=release
            cf="$ORIGSRC/alt-configs/CATALOG.tsv"; [ $b = release ] && cf="$ORIGSRC/RELEASE/alt-configs/CATALOG.tsv"
            lc="$ORIGSRC/LAPTOPS/${EFI5920G_PRESET_LAPTOP:-a5920g}/CATALOG.tsv"   # 11 Dec: every laptop's own list
            if [ "${EFI5920G_PRESET_LAPTOP:-a5920g}" != a5920g ] && [ -f "$lc" ]; then cf=$lc; b=debug; fi
            cat_rows "$cf" $b | while IFS= read -r l; do
                p=${l%%	*}
                cat_safe "$p" || continue
                if [ $b = release ]; then      # the Release build = RELEASE/alt-configs, other files overlaid on the Debug ones
                    case $p in
                        alt-configs/*) [ -f "$ORIGSRC/RELEASE/$p" ] || continue ;;
                        *) [ -f "$ORIGSRC/RELEASE/$p" ] || [ -f "$ORIGSRC/$p" ] || continue ;;
                    esac
                else
                    [ -f "$ORIGSRC/$p" ] || continue
                fi
                printf 'C\t%s\n' "$l"
            done ;;
        *) echo "EFI5920G_LIST: targets, releases, laptops, configs, variants or info"; exit 1 ;;
    esac
    exit 0
fi
THIS=$(this_name)                                  # 1530: what this machine is called in the lines below
case $THIS in Lappy) this=Lappy ;; *) this="this ${THIS#This }" ;; esac
[ -n "$EFI5920G_GUI" ] || clear 2>/dev/null      # the window installer shows this output as text
if [ -n "$TUI" ]; then
    a=$(tput cols 2>/dev/null); case "$a" in ''|*[!0-9]*) a=80 ;; esac
    printf '%s%-*s%s\n' "$T_REV" $((a - 1)) "  OpenCore EFI installer for the Acer Aspire 5920G and $((${#LAPTOPS[@]} - 1 + MORE_N)) more laptops" "$T_OFF"
else
    echo "OpenCore EFI installer for the Acer Aspire 5920G and $((${#LAPTOPS[@]} - 1 + MORE_N)) more laptops"
fi
echo "$THIS: $(sw_vers -productName 2>/dev/null) $(sw_vers -productVersion 2>/dev/null) (Darwin $DARWIN). EFI files from $SRC."
[ -n "$MODERN" ] && [ -z "$EFI5920G_ALLOW_INTERNAL" ] && echo "On this macOS only USB and external disks are offered."
if [ -n "$ALLOW_WHY" ]; then
    if [ -n "$THIS_LAP" ]; then
        MOREID=""; more_rec "$THIS_LAP" >/dev/null && MOREID=$THIS_LAP; LAPTOP=$THIS_LAP
        echo "This is the $(lap_name) (it started from its EFI): its own disk is offered too, not only USB disks."
        MOREID=""; LAPTOP=a5920g
    else
        echo "$THIS was started by OpenCore: its own disk is offered too, not only USB disks."
    fi
fi
check_source

if [ -n "$EFI5920G_PRESET_PART" ] && [ -n "$EFI5920G_PRESET_BACKUP" ]; then
    preset_backup
    rc=$?
    release_target
    exit $rc
fi
if [ -n "$EFI5920G_PRESET_PART" ]; then
    set_build debug
    preset_install
    rc=$?
    release_target
    exit $rc
fi

while :; do
    set_build debug
    BACKLBL=Quit pick "What would you like to do?" 1 \
        "Quick install|Recommended settings: the disk, the laptop (and for the Core 2 Duo ones the Mac OS X), the rest is set" \
        "Custom install|Every option: logging, replace or update, backup, any config, Mac model, boot code" \
        "Back up an EFI partition|Copy its EFI folder and 'boot' file to $BK" \
        "Help|What each choice does, and what the installer never does"
    case $PICK in
        0) break ;;
        1) quick_install ;;
        2) custom_install ;;
        3) backup_only ;;
        4) show_help ;;
    esac
    release_target
done

