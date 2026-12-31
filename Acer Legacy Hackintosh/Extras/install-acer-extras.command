#!/bin/bash
# install-acer-extras.command (AspireSMC 2.9.7, 26 Nov 2026) - everything of the EFI zip that lives inside Mac OS X, in
# one run as root, for Install Acer EFI.app ("Install Extras", or after the EFI in the same run; one password).
# The Terminal way stays install-all-extras.command (as yourself, sudo inside); both install the same things.
# 2.9.7 (on request): Extras/machine-kind.sh says what this
# machine is, and each extra goes only where it is for:
#   the Aspire 5920G family (the 5920G, the LAPTOPS models)   all of them
#   another laptop (a MORE-LAPTOPS model, or any OpenCore PC)  app, login, pane, support (with its own ready EFI), the
#                                                              sleep settings (the NVRAM hook only where its EFI emulates
#                                                              NVRAM), Bluetooth Setup Assistant off, the VoodooHDA pane
#                                                              where VoodooHDA is loaded
#   a real Mac                                                 app, login, pane, support; its own settings stay
#
#   EFI5920G_EXTRAS   which parts, any of:
#                     app      AspireSMC in the menu bar (/Applications; 10.4 / 10.5 get the 32-bit build)
#                     login    ... started at every login (LaunchAgent 10.5+, a login item on 10.4)
#                     pane     AspireSMC preference pane (/Library/PreferencePanes; one universal pane 10.4 - 26)
#                     support  Install Acer EFI + USB Installer Maker + the EFI trees + log collectors in
#                              /Library/Application Support/Acer5920G/EFI-Installer (the pane's buttons use them);
#                              2.9.7: with MORE-LAPTOPS (all 114 when the disk has room, else this laptop's own EFI)
#                     sleep    sleep / wake power settings (setup-sleep.command) + NVRAM saved at shutdown
#                              (OpenCore's Launchd.command: Startup Disk's choice survives a restart)
#                     fixes    WiFi button sync daemon (10.6 / 10.7), launch keys (10.6+), webcam fix, display colour
#                              profiles, internal display name, VoodooHDA pane (10.6 - 10.15), Bluetooth Setup
#                              Assistant off at login, no Wi-Fi / Bluetooth coexistence (1530: the card has none)
#                     (default: all of them)
#   EFI5920G_USER / EFI5920G_UID / EFI5920G_HOME   whose menu bar app, login item, keys, webcam agent and colour profiles
#   EFI5920G_PROGRESS               progress file: "P <percent> <step>" lines (the app's bar)
#   EFI5920G_MACHINE=acer|pc|xps9550|mac, EFI5920G_MODEL=<id>   2.9.7: what this machine is (machine-kind.sh finds it out)
#   EFI5920G_TARGET=/Volumes/<name> 2.8 (on request): the extras go on
#                   ANOTHER installed system, from this one. Copies are made now (app, login item for the same user -
#                   or the one user there -, pane, the EFI installer copy); what has to run on that system itself
#                   (sleep settings, NVRAM hook, the laptop fixes) is staged and done by a one-time LaunchDaemon at its
#                   next start (EFI5920G_FIRSTBOOT=1; its output goes to /Library/Logs/Acer5920G there).
# Every bundle copy is checked against the source afterwards, file by file (diff -r); a step that fails does not stop
# the others, and the run ends with a summary and exit 1 if anything failed. Mac OS X 10.4 - macOS 26 (bash 2.05+,
# no pgrep / PlistBuddy / shasum needed).
osname() {  # deep2-osname: Apple's name for a release
	case "$1" in 10.[0-7]|10.[0-7].*) echo "Mac OS X $1" ;; 10.[89]|10.[89].*|10.1[01]|10.1[01].*) echo "OS X $1" ;;
	'') echo "Mac OS X" ;; *) echo "macOS $1" ;; esac; }
# a8730g-37 (24 Dec 2026): an Apple update or another package is being put in place right now. Apple's libraries are half written then, so
# plutil and other tools crash and steps fail (8730G, 24 Dec: "The login item was not set" while a security update went in)
au_now() {
	local p; p=$(cat /var/run/installd.commit.pid 2>/dev/null)
	case "$p" in ''|*[!0-9]*) ;; *) ps -ww -p "$p" -o command= 2>/dev/null | grep -q installd && return 0 ;; esac
	ps -axww -o command= 2>/dev/null | grep -qE '^([^ ]*/)?(softwareupdate( .*)? (-[a-zA-Z]*i[a-zA-Z]*|--install)( |$)|installer (.* )?-pkg )'
}
if [ -z "$EFI5920G_FIRSTBOOT" ] && au_now; then
	echo "An Apple update or another package is being installed. The extras wait until it is done (at most 20 minutes)."
	au_n=0; while au_now; do
		au_n=$((au_n + 1))
		[ $au_n -gt 240 ] && { echo "It is still being installed. Run Extras again when it is done. Nothing was changed."; exit 75; }
		sleep 5
	done
fi
# made by Legacy Software Update, gone after the restart. Line 2 = kern.bootsessionuuid (10.9+): one from an earlier start doesn't count
rs_now=$(sysctl -n kern.bootsessionuuid 2>/dev/null); rs_was=$(sed -n 2p /var/run/acer-restart-needed 2>/dev/null)
if [ -f /var/run/acer-restart-needed ] && [ -z "$EFI5920G_FIRSTBOOT" ] && { [ -z "$rs_now" ] || [ -z "$rs_was" ] || [ "$rs_now" = "$rs_was" ]; }; then
	echo "Restart first: an Apple update is waiting for it. Nothing was changed."
	exit 75
fi
cd "$(dirname "$0")" || exit 1
EX="$PWD"                                   # Extras/
TOP="$(cd .. && pwd)"                       # the unzipped EFI-5920G-READY folder
TGT="${EFI5920G_TARGET:-}"                  # 2.8: another system's volume (offline install), "" = this system
TGT="${TGT%/}"
# 1529u: "/" or this system's own entry in /Volumes (a link to /) is this system, not another one
[ -n "$TGT" ] && [ -L "$TGT" ] && [ "$(cd "$TGT" 2>/dev/null && pwd -P)" = / ] && TGT=""
EFI5920G_TARGET="$TGT"; export EFI5920G_TARGET  # (setup-sleep.command and machine-kind.sh read it too)
# 1529u: on 10.15+ the system volume is read-only and /Library, /Users, /Applications, /private live on its Data volume
# (same APFS volume group, mounted next to it): every path written goes there. tgt_data <system volume> -> Data volume
tgt_data() {
	local g v
	g=$(diskutil info "$1" 2>/dev/null | sed -n 's/.*Volume Group[^:]*: *\([0-9A-Fa-f-]\{36\}\).*/\1/p' | head -1)
	if [ -n "$g" ]; then
		for v in /Volumes/*; do
			[ "$v" = "$1" ] || [ -L "$v" ] && continue
			[ -d "$v/Users" ] && diskutil info "$v" 2>/dev/null | grep -q "$g" && { echo "$v"; return 0; }
		done
	fi
	[ -d "$1 - Data/Users" ] && { echo "$1 - Data"; return 0; }
	return 1
}
R="$TGT"                                    # the prefix of every path written
FB="${EFI5920G_FIRSTBOOT:-}"                # 2.8: the staged run at that system's start (no login session yet)
ROOT=0; [ "$(id -u)" = 0 ] && ROOT=1
U="${EFI5920G_USER:-}"
[ -z "$U" ] && [ -n "$EFI5920G_UID" ] && U="$(id -un "$EFI5920G_UID" 2>/dev/null)"
[ -z "$U" ] && U="${SUDO_USER:-$(id -un)}"
UID_="$(id -u "$U" 2>/dev/null || id -u)"
H="${EFI5920G_HOME:-$(eval echo "~$U")}"
V="$(sw_vers -productVersion 2>/dev/null)"
TUID=""; TGID=""; TUSERS=""
# 1529u: a user of the other system: uid / gid from that system's own records (dslocal, 10.5+; root-readable), else the
# owner of the home folder (10.4 keeps its users in NetInfo). t_ids <user> -> TUID TGID
t_ids() {
	local f="$R/private/var/db/dslocal/nodes/Default/users/$1.plist" pb=/usr/libexec/PlistBuddy
	TUID=""; TGID=""
	if [ -f "$f" ]; then
		if [ -x $pb ]; then TUID=$($pb -c "Print :uid:0" "$f" 2>/dev/null); TGID=$($pb -c "Print :gid:0" "$f" 2>/dev/null)
		else TUID=$(defaults read "${f%.plist}" uid 2>/dev/null | tr -dc 0-9); TGID=$(defaults read "${f%.plist}" gid 2>/dev/null | tr -dc 0-9); fi
	fi
	case "$TUID" in ''|*[!0-9]*) TUID="$(stat -f %u "$R/Users/$1" 2>/dev/null)"; TGID="$(stat -f %g "$R/Users/$1" 2>/dev/null)" ;; esac
	case "$TGID" in ''|*[!0-9]*) TGID=20 ;; esac
}
# tigerefi1 (30 Dec 2026): a 10.4 put on by a distribution can lack /System/Library/CoreServices/boot.efi: the XxX 10.4.11 disc leaves out
# Apple's own last step (activateEFI: bless --folder ... --bootefi), so OpenCore finds nothing to start. That step is done
# here from the volume's own copy. The start-up disk setting is not touched, and an existing boot.efi never is.
tiger_efi() {       # tiger_efi <volume>
	local c="$1/System/Library/CoreServices" f="$1/usr/standalone/i386/boot.efi"
	[ ! -e "$c/boot.efi" ] && [ ! -L "$c/boot.efi" ] && [ ! -L "$c" ] || return 0
	[ -f "$f" ] && [ ! -L "$f" ] || { echo "  $(basename "$1") has no boot.efi, so OpenCore can't start it, and no spare copy of its own to use."; return 0; }
	case "$(dd if="$f" bs=4 count=1 2>/dev/null | od -An -tx1 | tr -d ' \n')" in b9faf10e|4d5a*) ;; *) echo "  $(basename "$1")'s spare boot.efi is not a start-up file, so it was not used."; return 0 ;; esac
	rm -f "$c/.boot.efi.new"
	if cp "$f" "$c/.boot.efi.new" && cmp -s "$f" "$c/.boot.efi.new" && chown 0:0 "$c/.boot.efi.new" && chmod 644 "$c/.boot.efi.new" && mv "$c/.boot.efi.new" "$c/boot.efi"; then
		bless --folder "$c" --file "$c/boot.efi" >/dev/null 2>&1 || echo "  bless did not work on $(basename "$1"); OpenCore should still find the file in its usual place."
		echo "  $(basename "$1") had no start-up file: Apple's own boot.efi from that volume was put in place, so OpenCore can list it in the picker."
	else rm -f "$c/.boot.efi.new"; echo "  $(basename "$1") has no boot.efi, and its own copy could not be put in place."; fi
	return 0
}
tiger_room() {      # tiger_room <volume>: only a plain file in a plain folder, and not where a daily hibernation job owns it
	local d="$1/private/var/vm" f p; f="$d/sleepimage"
	[ -f "$f" ] && [ ! -L "$f" ] && [ ! -L "$d" ] && [ ! -L "$1/private/var" ] && [ ! -L "$1/private" ] && [ -w "$1" ] || return 0
	for p in "$1"/Library/LaunchDaemons/org.acer*.daily-hibernate.plist; do [ -f "$p" ] && return 0; done
	# "emis" in its first block: that system slept with its memory in there and has not come back, so open work may be in it
	dd if="$f" bs=512 count=1 2>/dev/null | LC_ALL=C grep emis >/dev/null && { echo "  $(basename "$1"): its sleep image was kept, because that system may still be asleep in it. Its next start clears it."; return 0; }
	p=$(du -sk "$f" 2>/dev/null | cut -f1)
	rm -f "$f" && echo "  $(basename "$1"): its old sleep image was removed first ($((${p:-0} / 1024)) MB free again)."
	return 0
}
if [ -n "$TGT" ]; then                       # the other system: its version, its users
	[ -f "$TGT/System/Library/CoreServices/SystemVersion.plist" ] || { echo "The extras were not set up on $TGT: there is no Mac OS X system on it. Pick a volume with Mac OS X installed. Nothing was changed."; exit 1; }
	V="${EFI5920G_TARGET_VER:-}"             # 1529u: the app passes it (EFI5920G_TARGET_BUILD only goes to the log)
	[ -n "$V" ] || V="$(defaults read "$TGT/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null)"
	# tiger-usual-1 (31 Dec 2026): Tiger's sleep image is as large as the memory (4 GB of its 11 GB here). setup-sleep removes it further down
	# in this same run; done first, Apple's parts and the installer copy have that room too
	case "$V $ROOT ${EFI5920G_EXTRAS:-sleep} " in "10.4 1 "*"sleep "*|"10.4."*" 1 "*"sleep "*) tiger_room "$TGT" ;; esac
	# tigerapple1b (30 Dec 2026): a distribution's 10.4.11 gets Apple's own kernel, drivers and NVIDIA driver (the 5920G only; says what it does)
	case "$V $ROOT ${EFI5920G_EXTRAS:-fixes} " in "10.4.11 1 "*"fixes "*) [ -w "$TGT" ] && [ -f "$EX/tiger-apple/tiger-apple.command" ] && /bin/bash "$EX/tiger-apple/tiger-apple.command" setup "$TGT" ;; esac
	case "$V" in 10.4|10.4.*) [ $ROOT = 1 ] && [ -w "$TGT" ] && tiger_efi "$TGT" ;; esac      # (before the users: it can't have been started yet)
	if [ ! -d "$TGT/Users" ] || [ ! -w "$TGT" ]; then
		R="$(tgt_data "$TGT")" || { echo "The extras were not set up on $TGT: its Data volume (where /Library and /Users are) is not mounted. Mount it in Disk Utility and try again. Nothing was changed."; exit 1; }
		echo "$(basename "$TGT") is read-only; its files go on its Data volume, $R."
	fi
	# a volume mounted with "ignore ownership" would make root-owned LaunchDaemons belong to nobody (launchd refuses them)
	if [ $ROOT = 1 ] && diskutil info "$R" 2>/dev/null | grep -i -q 'Owners: *Disabled'; then
		diskutil enableOwnership "$R" >/dev/null 2>&1 && echo "Turned on file ownership on $R (its files keep their owners)."
	fi
	for u in $(echo "${EFI5920G_TARGET_USERS:-}" | tr ',' ' '); do [ -d "$R/Users/$u/Library" ] && TUSERS="$TUSERS $u"; done
	if [ -z "$TUSERS" ]; then
		for h in "$R"/Users/*; do
			case "$(basename "$h")" in Shared|Guest|.*|*' '*) continue ;; esac
			[ -d "$h/Library" ] && TUSERS="$TUSERS $(basename "$h")"
		done
	fi
	TUSERS="${TUSERS# }"
	# nouser1 (31 Dec 2026, Tiger on the 5920G: "failed (code 1)" at every install): a system nobody has made a user on yet gets everything
	# that isn't one user's now, and its start-up job waits for the first user. H is root's own home there: nothing goes into it.
	if [ -n "$TUSERS" ]; then
		case " $TUSERS " in *" $U "*) ;; *) U="${TUSERS%% *}" ;; esac      # the first user is the one of the staged run
		H="$R/Users/$U"                          # where the files go (as seen from here)
		t_ids "$U"
	else U=root; H="$R/private/var/root"; fi
	WHO="${TUSERS:-none yet}"
fi
SUP="${EFI5920G_SUP:-$R/Library/Application Support/Acer5920G}"   # test hook
VOLS="${EFI5920G_VOLS:-/Volumes}"; ROOTD="${EFI5920G_ROOTD:-}"    # test hooks (old_apps)
MAJOR="$(echo "$V" | cut -d. -f1)"
MINOR="$(echo "$V" | cut -d. -f2)"
case "$MAJOR$MINOR" in ''|*[!0-9]*) echo "The extras were not set up: the Mac OS X version could not be read (\"$V\"). The system may be damaged; check it with Disk Utility. Nothing was changed."; exit 1 ;; esac
[ "$MAJOR" -ge 11 ] && MINOR=$((MAJOR + 5))      # macOS 11 = 10.16 ... 26 = 10.31 (every check is on 10.x numbering)
WANT="${EFI5920G_EXTRAS:-app login pane support sleep fixes}"
has() { case " $WANT " in *" $1 "*) return 0 ;; esac; return 1; }
prog() {
	[ -n "$EFI5920G_PROGRESS" ] && [ -z "$PLAN" ] || return 0
	local p=$1 t=$2
	if [ -n "$FB" ]; then       # window1: at another system's first start (55 to 100 here is 0 to 70 there)
		p=$(((p - 55) * 70 / 45)); [ $p -ge 0 ] || p=0
		[ "$1" = 100 ] && t="Finishing this part…"
	fi
	echo "P $p $t" >> "$EFI5920G_PROGRESS"; return 0
}
# as the user: 10.10+ through launchctl asuser (the root run is outside the login session's bootstrap there);
# 10.4 - 10.9: this run is already in the login session (do shell script), sudo -u is enough
asuser() {
	if [ $ROOT = 1 ] && [ "$U" != root ]; then
		if [ "$MINOR" -ge 10 ] && [ -z "$FB" ]; then launchctl asuser "$UID_" sudo -u "$U" -H "$@"
		else sudo -u "$U" -H "$@"; fi       # (at start-up there is no login session to go through)
	else
		"$@"
	fi
}
own() {
	[ $ROOT = 1 ] || return 0
	if [ -n "$TGT" ]; then [ -n "$TUID" ] && chown -R "$TUID:$TGID" "$1" 2>/dev/null   # the owner of that home
	elif [ "$U" != root ]; then chown -R "$U" "$1" 2>/dev/null; fi
	return 0
}
sum() { [ -f "$1" ] && md5 -q "$1" 2>/dev/null | cut -c1-12 || echo "none"; }
key() {          # bundle key (PlistBuddy where there is one, 10.5+; defaults on 10.4)
	[ -f "$1/Contents/Info.plist" ] || return 1      # nouser1: PlistBuddy says "File Doesn't Exist, Will Create" where the version is read
	if [ -x /usr/libexec/PlistBuddy ]; then /usr/libexec/PlistBuddy -c "Print :$2" "$1/Contents/Info.plist" 2>/dev/null
	else defaults read "$1/Contents/Info" "$2" 2>/dev/null; fi
}
ver() { key "$1" CFBundleShortVersionString || echo "none"; }
vnewer() {       # vnewer A B: true when version A is newer than B (dotted numbers, 3.4.10 > 3.4.9; "none" is oldest)
	awk -v a="$1" -v b="$2" 'BEGIN { if (a == "none") exit 1; if (b == "none") exit 0
		na = split(a, x, "."); nb = split(b, y, "."); n = na > nb ? na : nb
		for (i = 1; i <= n; i++) { p = x[i] + 0; q = y[i] + 0; if (p > q) exit 0; if (p < q) exit 1 }
		exit 1 }'
}
exe() { echo "$1/Contents/MacOS/$(key "$1" CFBundleExecutable)"; }
running() { ps -axo pid=,comm= 2>/dev/null | awk -v p="$1" 'index($0, p) { print $1; exit }'; }
RC=0
DONE=""
ok() { DONE="$DONE
  set up  $1"; }
bad() { DONE="$DONE
  failed  $1"; RC=1; }
skip() { DONE="$DONE
  skipped $1"
	[ -n "$WIN2" ] && ! has userfix || return 0      # (the other users' runs would only say it again)
	case "$1" in "Kernel cache ("*) [ ! -f /Library/LaunchDaemons/org.acer5920g.kcheal.plist ] || return 0 ;; esac      # that job has its own piece
	local r="${1#* (}"; [ "$r" = "$1" ] && r="" || r="${r%)}"
	case "$r" in *+) r="only for ${r%+} and later" ;; 10.[0-9]*) r="only for $r" ;; esac
	wname "$1"; [ -n "$PLAN" ] || grep -q "^T $WID skip" "$EFI5920G_PROGRESS" || echo "T $WID skip${r:+ $r}" >> "$EFI5920G_PROGRESS"
	return 0
}
# window2 (25 Dec 2026, on request): at another
# system's first start each step tells Acer Setup.app its name (N) and its state (T). EFI5920G_PLAN=1 only writes the names, so that the
# whole list is there from the start: no step runs.
PLAN=""; WIN2=""; [ -n "$FB" ] && [ -n "$EFI5920G_PROGRESS" ] && WIN2=1 && PLAN="${EFI5920G_PLAN:-}"
wname() {        # <step name>: sets WID, and adds the piece to the list if it isn't there yet
	local n="${1%% (*}"; has userfix && n="$n for $U"
	WID="s$(echo "$n" | cksum | cut -d' ' -f1)"
	grep -q "^N $WID " "$EFI5920G_PROGRESS" 2>/dev/null || echo "N $WID $n" >> "$EFI5920G_PROGRESS"
}
left_out() {     # deploy2: left out for lack of room: in this summary, and in Install Acer EFI's list of every system
	skip "$1 (little room on this disk)"
	[ -n "$EFI5920G_SUMFILE" ] && [ -f "$EFI5920G_SUMFILE" ] && echo "  ${EFI5920G_TARGET_NAME:-The system running now}: left out, little room: $1" >> "$EFI5920G_SUMFILE"
	return 0
}
# a8730g-retina-auto (25 Dec 2026): on request, after the trial on the 8730G's 10.9.5: "Ok retina is great". Six Retina
# sizes for its panel (daf-1803). Third number 1 = always add; a fourth of 0x200000 (mirroring only) would hide the size. The first,
# 1920x1080 drawn at 3840x2160, is also the standard size (4, default-resolution): Apple's Displays settings show Retina only then.
# OS X drops a size its driver refuses. A size already chosen stays chosen, and plain 1920x1080 stays available. The state files are the
# pane's, so its Remove works; after a Remove this never adds them again.
# a8730g-47 (31 Dec 2026): on request.
# The standard size is Retina on 10.9 to 10.13 now (10.8 picks Retina by the Mac model: sizes only). Read in Apple's code: IOKitUser reads
# default-resolution and the sizes the same way in 10.9 to 10.13, and Displays (MonitorPanel) of 10.11.6, 10.12.6 and 10.13.6 takes a display
# for Retina when its standard size is. From 10.11 on the file lives in Contents/Resources/Overrides, and the system that is running protects
# that folder (SIP): it can be written from OS X 10.10 and earlier on the same laptop, never from inside. 10.13 is the last system with a
# driver for this card that can shrink a picture, so nothing is added from 10.14 on. A file lost in a system upgrade is written again.
retina_8730_dir() {      # Apple's rule (IODisplayCreateOverrides): Contents/Resources/Overrides when that folder is there, else Overrides
	RDIR="$R/System/Library/Displays/Overrides"
	[ "$MINOR" -ge 11 ] && [ -d "$R/System/Library/Displays/Contents/Resources/Overrides" ] && RDIR="$R/System/Library/Displays/Contents/Resources/Overrides"
	RFILE="$RDIR/DisplayVendorID-daf/DisplayProductID-1803"
}
retina_8730_can() {      # can the file be written? Tried, not guessed; a file that is there already is the step's own business
	local t
	retina_8730_dir
	[ -z "$PLAN" ] && [ "$MINOR" -ge 11 ] && [ $ROOT = 1 ] && [ ! -e "$RFILE" ] || return 0
	t="$RDIR/.acer5920g-retina.$$"
	{ : > "$t"; } 2>/dev/null || return 1
	rm -f "$t"
	return 0
}
retina_8730_xml() {      # the settings file; $1 = 1: Retina 1920x1080 is the standard size as well
	local e std="" e1=AAAPAAAACHAAAAAB
	if [ "$1" = 1 ]; then std="<key>default-resolution</key><data>AAAPAAAACHAAPQAA</data>"; e1=AAAPAAAACHAAAAABAAAABA==; fi
	printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
		'<plist version="1.0"><dict>' '<key>DisplayVendorID</key><integer>3503</integer><key>DisplayProductID</key><integer>6147</integer>' \
		"$std" \
		'<key>scale-resolutions</key><array>'
	# 1920x1080, 1680x945, 1600x900, 1440x810, 1366x768, 1280x720, each drawn at double size
	for e in $e1 AAANIAAAB2IAAAAB AAAMgAAABwgAAAAB \
		AAALQAAABlQAAAAB AAAKrAAABgAAAAAB AAAKAAAABaAAAAAB; do echo "<data>$e</data>"; done
	echo '</array></dict></plist>'
}
retina_8730() {
	local s="$R/Library/Application Support/RetinaSizes" d f def=0 put=""
	retina_8730_dir; f="$RFILE"; d="${f%/*}"
	[ "$MINOR" -ge 9 ] && def=1
	mkdir -p "$s" || return 1
	if [ -e "$s/daf-1803.installer" ]; then
		if [ -e "$s/daf-1803.none" ] && [ ! -e "$f" ]; then put=lost                      # not a Remove: that takes daf-1803.none away
		elif [ -e "$s/daf-1803.none" ] && [ $def = 1 ] && retina_8730_xml 0 | cmp -s - "$f"; then put=std   # ours, from before a8730g-47
		elif [ ! -e "$s/daf-1803.none" ] && [ "$MINOR" -ge 11 ] && [ -f "$f" ] && retina_8730_xml $def | cmp -s - "$f"; then
			# a Remove on a system that protects this folder could only take the mark away: the file goes when a system can reach it
			if rm -f "$f" 2>/dev/null && [ ! -e "$f" ]; then echo "  Removed in the pane earlier: the sizes file is gone now as well."
				# a8730g-48: and the rest of the pane's own Remove: the Retina switch goes if these sizes switched it on and no other display has ours
				if [ -e "$s/switched-on" ] && ! ls "$s"/*.none >/dev/null 2>&1 && ! ls "$s"/*.original >/dev/null 2>&1; then
					defaults delete "$R/Library/Preferences/com.apple.windowserver" DisplayResolutionEnabled 2>/dev/null; rm -f "$s/switched-on"
					chmod 644 "$R/Library/Preferences/com.apple.windowserver.plist" 2>/dev/null      # as after the write: the window server must be able to read it
				fi
			else echo "  Removed in the pane earlier. This macOS protects the file itself: it goes when Install Acer EFI is run from OS X 10.10 or earlier."; fi
			return 0
		else echo "  Added by an earlier install: left as it is."; return 0; fi
	fi
	mkdir -p "$d" || return 1
	if [ -e "$f" ] && [ ! -e "$s/daf-1803.none" ]; then put=own; echo "  This display already has its own settings file: left as it is."
	else
		retina_8730_xml $def > "$s/new.plist" && plutil -lint "$s/new.plist" >/dev/null || { rm -f "$s/new.plist"; return 1; }
		: > "$s/daf-1803.none" && cat "$s/new.plist" > "$f" && chmod 644 "$f" || { rm -f "$s/new.plist"; [ -n "$put" ] || rm -f "$f"; return 1; }
		rm -f "$s/new.plist"
	fi
	[ "$(defaults read "$R/Library/Preferences/com.apple.windowserver" DisplayResolutionEnabled 2>/dev/null)" = 1 ] || : > "$s/switched-on"
	defaults write "$R/Library/Preferences/com.apple.windowserver" DisplayResolutionEnabled -bool YES || return 1
	chmod 644 "$R/Library/Preferences/com.apple.windowserver.plist"
	rm -f "$s/trial" "$s/trial.sh" "$R/Library/LaunchDaemons/org.acer5920g.retina-trial.plist"     # a trial that was still open
	: > "$s/daf-1803.installer"
	case "$put" in
		lost) echo "  The sizes file was gone (a system upgrade moves it away): written again." ;;
		std) echo "  Retina 1920 x 1080 is the standard size now, as on OS X 10.9. The size chosen now stays chosen." ;;
		own) ;;
		*) if [ -n "$TGT" ]; then echo "  They are in Displays at that system's next start. A size chosen there stays chosen."
		   else echo "  They are in Displays after the next login. The size chosen now stays chosen."; fi ;;
	esac
}
systemtls_put() {   # systemtls-1 (30 Dec 2026): the files of the pane's "Modern secure connections" switch. It changes no system file: only the switch does.
	local S="$EX/systemtls" D="$SUP/systemtls" f
	[ -f "$S/system-tls.command" ] && [ -f "$S/Security.bz2" ] || { echo "  The secure connections helper is missing from Extras. Open the disk image again and try again."; return 1; }
	[ ! -L "$SUP" ] && [ ! -L "$D" ] || { echo "  $D is a link, so nothing was changed."; return 1; }
	rm -rf "$SUP/systemtls.new" && mkdir -p "$SUP/systemtls.new" && chown 0:0 "$SUP" && chmod go-w "$SUP" \
		&& cp "$S/"* "$SUP/systemtls.new/" && chown -R 0:0 "$SUP/systemtls.new" && chmod 755 "$SUP/systemtls.new" && chmod 644 "$SUP/systemtls.new/"* \
		&& chmod 755 "$SUP/systemtls.new/system-tls.command" && cmp -s "$S/Security.bz2" "$SUP/systemtls.new/Security.bz2" && cmp -s "$S/securityd.bz2" "$SUP/systemtls.new/securityd.bz2" \
		&& rm -rf "$D" && mv "$SUP/systemtls.new" "$D" \
		|| { rm -rf "$SUP/systemtls.new"; echo "  The secure connections helper was not copied (is the disk full?). Free some space and try again."; return 1; }
	echo "  Off unless it is switched on in the AspireSMC pane."
}
gpuclk_put() {   # gpuclk-1 (25 Dec 2026): the "Graphics speed" choice in the pane. launchd starts the program only while gpuclk/on exists, and
	# only the pane writes that, so this step changes no speed. A choice made earlier stays.
	local S="$EX/gpuclk" D="$SUP/gpuclk" L=org.acer5920g.gpuclk.plist P
	P="$R/Library/LaunchDaemons/$L"
	[ -f "$S/gpuclk" ] && [ -f "$S/$L" ] || { echo "  The graphics speed helper is missing from Extras. Open the disk image again and try again."; return 1; }
	[ ! -L "$SUP" ] && [ ! -L "$D" ] && [ ! -L "$P" ] || { echo "  $D or its start-up file is a link, so nothing was changed."; return 1; }
	[ -n "$TGT" ] || launchctl unload "$P" 2>/dev/null     # a running one goes back to normal speed first
	mkdir -p "$D" && chown 0:0 "$SUP" "$D" && chmod go-w "$SUP" && chmod 755 "$D" \
		&& rm -f "$D/gpuclk.new" && cp "$S/gpuclk" "$D/gpuclk.new" && chown 0:0 "$D/gpuclk.new" && chmod 755 "$D/gpuclk.new" && cmp -s "$S/gpuclk" "$D/gpuclk.new" && mv -f "$D/gpuclk.new" "$D/gpuclk" \
		&& rm -f "$P" && cp "$S/$L" "$P" && chown 0:0 "$P" && chmod 644 "$P" && cmp -s "$S/$L" "$P" \
		|| { rm -f "$D/gpuclk.new" "$P"; echo "  The graphics speed helper was not copied (is the disk full?). Free some space and try again."; return 1; }
	[ -n "$TGT" ] || launchctl load "$P" 2>/dev/null
	echo "  Off unless a speed is picked under Graphics speed in the AspireSMC pane."
}
step() {         # name command...
	local name="$1" l0=0 id="" why; shift
	[ -z "$WIN2" ] || { wname "$name"; id=$WID; }
	[ -z "$PLAN" ] || return 0
	[ -z "$id" ] || { echo "T $id work" >> "$EFI5920G_PROGRESS"; l0=$(wc -l < "${EFI5920G_LOG:-/dev/null}" | tr -d ' '); }
	echo
	echo "${name}…"
	local rc=0
	BLOCKED=""; NOTHING=""
	"$@" || rc=$?
	# 1529z: one machine-readable line per step (Collect Logs sums them up)
	# skipshow-1 (31 Dec 2026): a step that had nothing to do here (NOTHING = why) is not "set up"
	if [ $rc = 0 ] && [ -n "$NOTHING" ]; then DONE="$DONE
  skipped ${name%% (*}: $NOTHING"; echo "STEP $name OK rc=0 (skipped: $NOTHING)"
	elif [ $rc = 0 ]; then ok "$name"; echo "STEP $name OK rc=0"
	elif [ -n "$BLOCKED" ]; then DONE="$DONE
  not installed  $name (macOS App Management blocked it: see its lines above)"; RC=1; AMBLOCK=1; echo "STEP $name FAIL rc=$rc"
	else bad "$name"; echo "STEP $name FAIL rc=$rc"; fi
	[ -n "$id" ] || return 0
	if [ $rc = 0 ] && [ -n "$NOTHING" ]; then echo "T $id skip $NOTHING"
	elif [ $rc = 0 ]; then echo "T $id ok"
	else      # why: the step's own last line for the person (they start with two spaces)
		why=$(tail -n +$((l0 + 1)) "${EFI5920G_LOG:-/dev/null}" | sed -n 's/^  *\([^ ]\)/\1/p' | tail -n 1 | cut -c1-240)
		echo "T $id fail ${why:-the details are in ${EFI5920G_LOG:-/Library/Logs/Acer5920G}}"
	fi >> "$EFI5920G_PROGRESS"
	return 0
}
# deep2g (17 Dec): macOS 13+ (Darwin 22+) App Management (TCC) refuses changes to an app bundle in Applications made
# by a process it has not allowed ("Operation not permitted" from rm / ditto / chown / chmod / xattr). It is never
# bypassed: the app is reported as not installed, its login item and start are skipped, and the owner is told how to
# allow it. appmgmt_err <name> <error text>: 0 (and the message) when that was the cause.
AMBLOCK=""; BLOCKED=""
appmgmt_err() {
	[ "$(uname -r | cut -d. -f1)" -ge 22 ] 2>/dev/null || return 1
	case "$2" in *"Operation not permitted"*) ;; *) return 1 ;; esac
	echo "  $1 was not installed: macOS App Management blocked the change in Applications ($(echo "$2" | head -1))."
	echo "  To allow it: System Settings > Privacy & Security > App Management, switch on Terminal (or Install Acer EFI,"
	echo "  whichever ran Extras), then run Extras again. Or drag $1 from the Extras folder into Applications yourself."
	BLOCKED=1
	return 0
}

if [ -n "$TGT" ]; then echo "Setting up the extras ($WANT) on $(basename "$TGT"), $(osname "$V")${EFI5920G_TARGET_BUILD:+ ($EFI5920G_TARGET_BUILD)}, for ${TUSERS:-its first user} (files in $R)…"
else echo "Setting up the extras ($WANT) on $(osname "$V")${FB:+ at start-up, prepared from another system,} for $U ($H)…"; fi
# mu1: the all-users login helper runs the per-user parts (login userfix) as each user, without root
[ $ROOT = 0 ] && [ -n "$EFI5920G_USERSETUP" ] && WANT=$(for w in $WANT; do { [ "$w" = login ] || [ "$w" = userfix ]; } && printf "%s " "$w"; done)
[ $ROOT = 1 ] || [ -n "$EFI5920G_USERSETUP" ] || { echo "The extras were not set up: this script needs administrator rights and is meant to be run by Install Acer EFI. Open Install Acer EFI and use its Extras… button. Nothing was changed."; exit 1; }
[ -n "$U" ] && [ -d "$H" ] || { echo "The extras were not set up: no user with a home folder was found to set them up for. Log in as that user and try again. Nothing was changed."; exit 1; }
if [ -n "$TGT" ] && [ -z "$TUSERS" ]; then      # nouser1: in this summary, and in Install Acer EFI's list of every system
	echo "$(basename "$TGT") has no user yet: what every user shares is set up now, the rest once there is one."
	skip "The parts for a user of $(basename "$TGT") (it has none yet: start it once, create a user, then restart it)"
	[ -n "$EFI5920G_SUMFILE" ] && [ -f "$EFI5920G_SUMFILE" ] && echo "  ${EFI5920G_TARGET_NAME:-$(basename "$TGT")}: has no user yet. Start it once, create a user, then restart it: the rest of its setup is done then" >> "$EFI5920G_SUMFILE"
fi
# 2.9.7: what this machine is decides which extras are for it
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
fi
# <<< tiger-ioreg
if [ -f "$EX/machine-kind.sh" ]; then . "$EX/machine-kind.sh"
else
	# 1529v (log pass O1): unknown is a PC, not the 5920G family (its webcam agent / key map / panel fixes are not put on it)
	MACHINE=pc; MODEL=""; MODEL_NAME=""; MODEL_DIR=""; EMUNVRAM=1; MACHINE_DESC="a PC laptop (not known)"
	MACHINE_WHY="Extras/machine-kind.sh is missing: only the generic extras"
fi
echo "This machine is $MACHINE_DESC ($MACHINE_WHY)."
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
case "$MACHINE" in acer|xps9550) THIS_KIND=laptop ;; mac) THIS_KIND=mac ;; *) THIS_KIND=hack ;; esac   # (machine-kind.sh: no ioreg again)
# 10 Dec (XPS thread): on the XPS 15 9550 with its own pane or XPSSMC.app, the Acer Collect Logs.app is left out: the XPS
# pane opens only a copy whose Info.plist names collect-xps-logs, and carries its own as the fallback
XPSPANE=""; [ "$MACHINE" = xps9550 ] && { [ -d /Library/PreferencePanes/XPSSMC.prefPane ] || [ -d "$HOME/Library/PreferencePanes/XPSSMC.prefPane" ] || [ -d /Applications/XPSSMC.app ]; } && XPSPANE=1
THIS_EGG=""; this=$(this_name lower)
# 10 Dec (XPS 15 9550 in the package): its own hibernate policy replaces the sleep settings (and their battery check);
# where XPSSMC's menu app is there, AspireSMC's menu item and login item stay off (the pane is still put in place)
# 10 Dec (owner: the Acer package ships XPSSMC's own pane and menu app for the XPS 9550): Extras/xps9550/apps (pinned with
# its EFI) is put in place as install-xps-extras does it; then AspireSMC's menu app and login item stay off (the AspireSMC
# pane stays). EFI5920G_EXTRAS=xps runs only the XPSSMC steps.
XA="$EX/xps9550/apps"; XPSA=""; XWANT="$WANT"
[ "$MACHINE" = xps9550 ] && [ -d "$XA/XPSSMC.app" ] && [ -d "$XA/XPSSMC.prefPane" ] && XPSA=1
if [ "$MACHINE" = xps9550 ]; then
	if [ -n "$XPSA" ] || [ -d "$R/Applications/XPSSMC.app" ] || [ -f "$H/Library/LaunchAgents/org.xpssmc.monitor.plist" ]; then
		{ has app || has login; } && { echo "XPSSMC menu app present, AspireSMC login item skipped"; skip "AspireSMC menu bar app and login item (XPSSMC menu app present)"; }
		WANT=$(echo " $WANT " | sed -e 's/ app / /' -e 's/ login / /')
	fi
	XPS_HIB=""; has sleep && XPS_HIB=1
	WANT=$(echo " $WANT " | sed -e 's/ sleep / /')
fi

# put bundle $1 at $2 (a full path), replacing what is there, and prove it
# 1530e (owner: permissions handled by the installer): builds are now signed with one stable identity (sign_all), so a
# bundle of ours whose signer changed gets its old privacy entries reset, ours only (org.acer5920g.*, as.acer5920g.*,
# org.xpssmc.*), as root and as the user, 10.14+ only (before 10.14 there is no tccutil reset per bundle id). TCC.db is
# never written (that needs SIP off) and sfltool resetbtm is never run (it wipes every app's background items).
btm_note() {           # btm_note <label>: 13+ only; a job of ours switched off under Login Items gets a clear line (no reset)
	[ "$MINOR" -ge 18 ] || return 0
	sfltool dumpbtm 2>/dev/null | grep -A14 "$1" | grep -qi 'disposition.*disabled' || return 0
	echo "  macOS has $1 switched off in System Settings > General > Login Items (Allow in the Background). Switch it on there. The installer does not reset that list, because a reset clears every app's entries, not just ours."
}
tcc_new_signer() {     # tcc_new_signer <installed bundle> <its designated requirement before the copy>
	local bid ndr
	[ -z "$TGT" ] && [ -n "$2" ] && [ "$MINOR" -ge 14 ] || return 0
	ndr=$(codesign -dr - "$1" 2>/dev/null | grep -o 'designated.*')
	[ "$2" = "$ndr" ] && return 0
	bid=$(defaults read "$1/Contents/Info" CFBundleIdentifier 2>/dev/null)
	case "$bid" in org.acer5920g.*|as.acer5920g.*|org.xpssmc.*) ;; *) return 0 ;; esac
	tccutil reset All "$bid" >/dev/null 2>&1; asuser tccutil reset All "$bid" >/dev/null 2>&1
	echo "  New signer for $bid: its old privacy permissions were reset, so macOS asks again for this copy."
}
place() {
	local src="$1" dst="$2" name odr="" am="" e=""
	name=$(basename "$dst")
	case "$dst" in "$R"/Applications/*) am=1 ;; esac        # deep2g: App Management guards the bundles there
	[ -d "$src" ] || { echo "  $name was not installed: $src is missing from the package. Open the disk image again and run Extras again."; return 1; }
	# pass H (10 Dec): 10.9 kept 3.4.6 / 3.4.7 because Extras ran from an older unzipped package (Desktop/EFI-5920G-READY,
	# Install Acer EFI 2.9.9.18), not from the new zip: never put an older build over a newer one, and say so plainly
	if [ -d "$dst" ] && [ "${EFI5920G_ALLOW_DOWNGRADE:-0}" != 1 ] && vnewer "$(ver "$dst")" "$(ver "$src")"; then
		echo "  $name was NOT replaced: the installed copy ($(ver "$dst")) is newer than this package's ($(ver "$src"), from $src)."
		echo "  This package is older than what is on the Mac. Open the newest disk image and run Extras from it."
		return 1
	fi
	if [ -d "$dst" ]; then echo "Replacing $dst ($(ver "$dst"), $(sum "$(exe "$dst")")) with $(ver "$src") ($(sum "$(exe "$src")"))…"
	else echo "Adding $dst ($(ver "$src"), $(sum "$(exe "$src")"))…"; fi
	odr=$(codesign -dr - "$dst" 2>/dev/null | grep -o 'designated.*')     # 1530e: the old signer, for tcc_new_signer
	e=$(rm -rf "$dst" 2>&1) || { [ -n "$am" ] && appmgmt_err "$name" "$e" && return 1; echo "$e"; echo "  $name was not replaced: the old copy could not be removed. Quit anything that uses it and try again."; return 1; }
	[ -e "$dst" ] && { echo "  $name was not replaced: the old copy is still there. Quit anything that uses it and try again."; return 1; }
	mkdir -p "$(dirname "$dst")"
	# 1530 (deep pass F9.3): no HFS compression, so 10.6 - 10.8 can read what a newer system wrote (10.5 ditto lacks the flag)
	ditto --nopreserveHFSCompression "$src" "$dst" 2>/dev/null || ditto "$src" "$dst" 2>/dev/null || e=$(cp -R "$src" "$dst" 2>&1) || { [ -n "$am" ] && appmgmt_err "$name" "$e" && return 1; echo "$e"; echo "  $name was not installed: the copy failed (is the disk full?). Free some space and try again."; return 1; }
	find "$dst" \( -name '._*' -o -name .DS_Store \) -exec rm -f {} \; 2>/dev/null
	# 1529ab (audit): root's in the system folders (ditto as root keeps the package's owner); 10.5's xattr has no -r
	case "$dst" in "$H"/*) ;; *) [ $ROOT = 1 ] && { e=$(chown -R root:wheel "$dst" 2>&1) || { [ -n "$am" ] && appmgmt_err "$name" "$e" && return 1; echo "$e"; echo "  $name was not installed: it could not be given to the system (root). Check the disk with Disk Utility and try again."; return 1; }; } ;; esac
	e=$(chmod -R u+rwX,go+rX,go-w "$dst" 2>&1) || { [ -n "$am" ] && appmgmt_err "$name" "$e" && return 1; }
	# 10 Dec (XPS: the pane could not reach its helper until permissions were reset): every file readable by all, no group /
	# other write, every folder searchable, or the install fails
	[ -z "$(find "$dst" \( ! -perm -004 -o -perm -020 -o -perm -002 -o \( -type d ! -perm -001 \) \) -print 2>/dev/null | head -1)" ] || { echo "  $name was not installed: some of its files could not be made readable for every user. Check the disk with Disk Utility and try again."; return 1; }
	e=$(xattr -dr com.apple.quarantine "$dst" 2>&1) || e=$(find "$dst" -exec xattr -d com.apple.quarantine {} \; 2>&1)
	[ -n "$am" ] && appmgmt_err "$name" "$e" && return 1
	if diff -rq "$src" "$dst" >/dev/null 2>&1; then
		echo "  Checked: every file of $dst matches this package ($(ver "$dst"), $(sum "$(exe "$dst")"))."
		tcc_new_signer "$dst" "$odr"
	else
		echo "  $dst does not match this package after the copy: the disk may have a problem. Check it with Disk Utility and try again."; return 1
	fi
}

# ---- app (+ login): the menu bar item
APPSRC="$EX/AspireSMC.app"
{ [ "$MINOR" -le 5 ] || [ "$(sysctl -n hw.optional.x86_64 2>/dev/null)" != 1 ]; } && APPSRC="$EX/legacy-10.4-10.5/AspireSMC.app"     # 32-bit build (the 64-bit one needs 10.6)
# rule 23 (arm64): on Apple silicon (hw.optional.arm64 is 1, under Rosetta too; older systems print nothing) only the
# arm64 builds from Extras/Apple Silicon/ are placed; with none in the package, nothing is placed or started
ARM=0; [ "$(sysctl -n hw.optional.arm64 2>/dev/null)" = 1 ] && ARM=1
PANESRC="$EX/AspireSMC.prefPane"
[ $ARM = 1 ] && { APPSRC="$EX/Apple Silicon/AspireSMC.app"; PANESRC="$EX/Apple Silicon/AspireSMC.prefPane"; }
# ui7j: Install Acer EFI's Debug start-up passes EFI5920G_APP_FLAVOUR=debug: the Debug builds from Extras/Debug/ (same layout)
if [ "$EFI5920G_APP_FLAVOUR" = debug ]; then
	case "$APPSRC" in "$EX/legacy-10.4-10.5/"*) ;; *) [ -d "$EX/Debug/${APPSRC#$EX/}" ] && APPSRC="$EX/Debug/${APPSRC#$EX/}" ;; esac
	[ -d "$EX/Debug/${PANESRC#$EX/}" ] && PANESRC="$EX/Debug/${PANESRC#$EX/}"
fi
NOARM_APP=""; NOARM_PANE=""
[ $ARM = 1 ] && [ ! -d "$APPSRC" ] && NOARM_APP=1
[ $ARM = 1 ] && [ ! -d "$PANESRC" ] && NOARM_PANE=1
APPIN=/Applications/AspireSMC.app                  # its path inside that system (what the login item says)
APP="$R$APPIN"
AGENT="$H/Library/LaunchAgents/org.acer5920g.monitor.plist"
LABEL=org.acer5920g.monitor
# 1529u: each_user <command...>: on another system, once for every user there (U, H, AGENT, TUID / TGID set for each,
# the first user's again afterwards); on this system once, for this user
each_user() {
	local u0="$U" r=0 u
	[ -n "$TGT" ] || { "$@"; return; }
	[ -n "$TUSERS" ] || { echo "  No user there yet: done once there is one."; return 0; }      # nouser1
	for u in $TUSERS; do
		U="$u"; H="$R/Users/$u"; AGENT="$H/Library/LaunchAgents/$LABEL.plist"; t_ids "$u"
		echo "  For $u (uid $TUID):"
		"$@" || r=1
	done
	U="$u0"; H="$R/Users/$u0"; AGENT="$H/Library/LaunchAgents/$LABEL.plist"; t_ids "$u0"
	return $r
}
app_place() {
	local p
	p=""; [ -z "$TGT" ] && p=$(running Acer5920GMonitor)
	if [ -n "$p" ]; then
		killall Acer5920GMonitor 2>/dev/null; sleep 1
		[ -n "$(running Acer5920GMonitor)" ] && { killall -9 Acer5920GMonitor 2>/dev/null; sleep 1; }
		echo "Quit the running AspireSMC (pid $p) so it can be replaced."
	fi
	rm -rf "$R/Applications/Acer5920G Monitor.app"            # the name before 19 Nov
	place "$APPSRC" "$APP"
}
# 1529k (27 Nov 19:56, 10.9.5): the AspireSMC of the unzipped folder on the Desktop started at login next to the one
# in /Applications ("another AspireSMC is already running ... Desktop/EFI-5920G-READY/Extras/AspireSMC.app", launchd
# job org.acer5920g.monitor.<number> = an application launch, not the LaunchAgent). No LaunchAgent and no login item
# named it: loginwindow reopens what was running at the last logout (10.7+, TALAppsToRelaunchAtLogin in
# ByHost/com.apple.loginwindow.*.plist), and that copy had been opened from the folder. Entries of that list, and
# login items (com.apple.loginitems.plist), that name an AspireSMC outside /Applications are taken out; the LaunchAgent
# starts the installed one. Only entries whose own path / name says AspireSMC are touched.
stale_login_items() {
	local PB=/usr/libexec/PlistBuddy f i p del hit=0
	[ -x "$PB" ] || return 0
	for f in "$H"/Library/Preferences/ByHost/com.apple.loginwindow.*.plist; do
		[ -f "$f" ] || continue
		i=0; del=""
		while [ $i -lt 200 ] && "$PB" -c "Print :TALAppsToRelaunchAtLogin:$i" "$f" >/dev/null 2>&1; do
			p=$("$PB" -c "Print :TALAppsToRelaunchAtLogin:$i:Path" "$f" 2>/dev/null)
			case "$p" in
				"$APPIN"|"$APPIN"/*) ;;
				*/AspireSMC.app|*/AspireSMC.app/*|*/Acer5920GMonitor.app|*/Acer5920GMonitor.app/*) del="$i $del"; echo "  Reopened at login from outside Applications: $p" ;;
			esac
			i=$((i + 1))
		done
		for i in $del; do "$PB" -c "Delete :TALAppsToRelaunchAtLogin:$i" "$f" >/dev/null 2>&1 && hit=$((hit + 1)); done
		[ -n "$del" ] && { own "$f"; chmod 600 "$f" 2>/dev/null; }
	done
	f="$H/Library/Preferences/com.apple.loginitems.plist"
	if [ -f "$f" ]; then
		i=0; del=""
		while [ $i -lt 200 ] && "$PB" -c "Print :SessionItems:CustomListItems:$i" "$f" >/dev/null 2>&1; do
			case "$("$PB" -c "Print :SessionItems:CustomListItems:$i:Name" "$f" 2>/dev/null)" in
				AspireSMC|AspireSMC.app|Acer5920GMonitor|Acer5920GMonitor.app)
					# the alias holds the path in one piece; a bookmark (10.10+) holds its parts
					if "$PB" -c "Print :SessionItems:CustomListItems:$i" "$f" 2>/dev/null | LC_ALL=C grep -a -q 'Applications/AspireSMC\.app'; then :
					elif "$PB" -c "Print :SessionItems:CustomListItems:$i" "$f" 2>/dev/null | LC_ALL=C grep -a -q -e Desktop -e Downloads -e Extras -e EFI-5920G -e Volumes; then
						del="$i $del"; echo "  Login item for an AspireSMC outside Applications (entry $i)."
					fi ;;
			esac
			i=$((i + 1))
		done
		for i in $del; do "$PB" -c "Delete :SessionItems:CustomListItems:$i" "$f" >/dev/null 2>&1 && hit=$((hit + 1)); done
		[ -n "$del" ] && { own "$f"; chmod 600 "$f" 2>/dev/null; }
	fi
	if [ $hit -gt 0 ]; then
		echo "  Removed $hit of them (the login item below starts $APPIN)."
		# 1529v2 (Tap to click found off, 9 Dec): the user's cfprefsd is no longer killed here - it holds that user's
		# unsaved preferences (a System Preferences change not yet written would be lost). A stale entry it writes back
		# at logout is harmless: the LaunchAgent starts $APPIN, and the next run takes the entry out again.
	fi
	return 0
}
login_item() {
	stale_login_items
	if [ "$MINOR" -le 4 ]; then                  # 10.4: no per-user launchd agents yet - a login item
		if [ -n "$TGT" ]; then                  # the other system's 10.4 user: its loginwindow file, by path
			local lw="$H/Library/Preferences/loginwindow"
			mkdir -p "$H/Library/Preferences"
			if defaults read "$lw" AutoLaunchedApplicationDictionary 2>/dev/null | grep -q "$APPIN"; then
				echo "  Login item already there: $APPIN"
			else
				# 1529ab (audit): by PlistBuddy (another volume's file; "defaults" goes through this system's cfprefsd)
				local pb=/usr/libexec/PlistBuddy j
				$pb -c "Print :AutoLaunchedApplicationDictionary" "$lw.plist" >/dev/null 2>&1 || \
					$pb -c "Add :AutoLaunchedApplicationDictionary array" "$lw.plist" >/dev/null 2>&1 || return 1
				j=0; while $pb -c "Print :AutoLaunchedApplicationDictionary:$j" "$lw.plist" >/dev/null 2>&1; do j=$((j + 1)); done
				$pb -c "Add :AutoLaunchedApplicationDictionary:$j dict" -c "Add :AutoLaunchedApplicationDictionary:$j:Hide bool false" \
					-c "Add :AutoLaunchedApplicationDictionary:$j:Path string \"$APPIN\"" "$lw.plist" >/dev/null || return 1
				own "$lw.plist"
				echo "  Login item added for $U on $(basename "$TGT"): $APPIN"
			fi
			return 0
		fi
		if asuser defaults read loginwindow AutoLaunchedApplicationDictionary 2>/dev/null | grep -q "$APPIN"; then
			echo "  Login item already there: $APPIN"
		else
			asuser defaults write loginwindow AutoLaunchedApplicationDictionary -array-add \
				"<dict><key>Hide</key><false/><key>Path</key><string>$APPIN</string></dict>" || return 1
			echo "  Login item added: $APPIN"
		fi
		return 0
	fi
	mkdir -p "$H/Library/LaunchAgents"; own "$H/Library/LaunchAgents"
	cat > "$AGENT" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>$LABEL</string>
	<key>ProgramArguments</key>
	<array>
		<string>$APPIN/Contents/MacOS/Acer5920GMonitor</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LimitLoadToSessionType</key>
	<string>Aqua</string>
</dict>
</plist>
PL
	own "$AGENT"; chmod 644 "$AGENT"
	if plutil -lint "$AGENT" >/dev/null 2>&1 && grep -q "<string>$LABEL</string>" "$AGENT"; then echo "  Login item checked: $AGENT"
	else echo "  The login item was not set: $AGENT does not read back (the home folder may not be writable). Check its permissions and try again."; return 1; fi
}
app_start() {
	local started=0 p i
	if [ -f "$AGENT" ] && has login && [ "$MINOR" -ge 5 ]; then
		if [ "$MINOR" -ge 11 ]; then      # 2 Dec (A15): bootout / bootstrap of a gui/<uid> domain only from 10.11 (Darwin 15);
			launchctl bootout "gui/$UID_/$LABEL" >/dev/null 2>&1; sleep 1      # 10.10 printed launchctl's usage text
			launchctl bootstrap "gui/$UID_" "$AGENT" 2>/dev/null && started=1
		else
			asuser launchctl unload "$AGENT" 2>/dev/null
			asuser launchctl load "$AGENT" 2>/dev/null && started=1
		fi
		[ $started = 1 ] && echo "Loaded the login item ($LABEL)."
		[ $started = 1 ] || btm_note "$LABEL"
	fi
	[ $started = 1 ] || asuser open "$APP"
	p=""
	for i in 1 2 3 4 5 6; do sleep 1; p=$(running "$APP/Contents/MacOS/Acer5920GMonitor"); [ -n "$p" ] && break; done
	if [ -z "$p" ] && [ $started = 1 ]; then asuser open "$APP"; sleep 2; p=$(running "$APP/Contents/MacOS/Acer5920GMonitor"); fi
	if [ -n "$p" ]; then echo "  AspireSMC $(ver "$APP") is running from $APP (pid $p)."
	else echo "  AspireSMC is installed but did not start within 8 seconds. Open it from Applications."; return 1; fi
}
if has app && [ -n "$NOARM_APP" ]; then
	echo "AspireSMC: no Apple silicon build in this zip, skipped"; skip "AspireSMC: no Apple silicon build in this zip, skipped"
elif has app; then
	prog 5 "Putting AspireSMC in the menu bar…"
	step "AspireSMC menu bar app ($([ $ARM = 1 ] && echo Apple silicon || { [ "$MINOR" -le 5 ] && echo 32-bit || echo 64-bit; }))" app_place
	APP_BLOCKED=$BLOCKED          # deep2g: App Management refused it, so its login item and start are skipped
fi
AMSKIP="AspireSMC.app is not installed: macOS App Management blocked it"
if has login && [ -z "$NOARM_APP" ] && [ -n "$APP_BLOCKED" ]; then skip "AspireSMC at login ($AMSKIP)"
elif has login && [ -z "$NOARM_APP" ]; then
	prog 12 "Setting AspireSMC to start at login…"
	step "AspireSMC at login${TGT:+ (every user of $(basename "$TGT"): $WHO)}" each_user login_item
fi
# mu1g (17 Dec, owner: several user accounts on one install): every account, and every account made later, gets the
# menu bar app at login, its per-user fixes and no shadowing per-user pane. An all-users LaunchAgent runs user-setup.sh
# as each user at their login, once per install (RunAtLoad only, no KeepAlive: it exits in seconds and never keeps the
# laptop awake). Mac OS X 10.5+, root only. Root writes only under /Library (temp file + rename, links replaced, never
# followed); nothing in a user's home is touched as root: user-setup.sh does that as the user.
# Set MU_R (volume prefix, "" = this system) MU_LABEL MU_APP MU_EXE MU_PANES MU_OLDPANES MU_OLDLABELS MU_SUP (path inside
# that system) MU_FIX MU_FIXENV MU_UID (the installing user's uid, skipped in the logged-in loop), then call mu_helper.
mu_put() {      # mu_put <dest> <mode>: stdin -> dest, as root:wheel, through a temp file in the same folder
	local t
	if [ -L "$1" ] || { [ -e "$1" ] && [ ! -f "$1" ]; }; then echo "  FAILED: $1 is a link or not a plain file."; return 1; fi
	t=$(mktemp "$(dirname "$1")/.mu1.XXXXXX") || return 1
	cat > "$t" && chown root:wheel "$t" && chmod "$2" "$t" && mv -f "$t" "$1" || { rm -f "$t"; return 1; }
}
mu_helper() {
	local sd="$MU_R$MU_SUP" la="$MU_R/Library/LaunchAgents/$MU_LABEL.usersetup.plist" gen n u h
	[ "$(id -u)" = 0 ] || { echo "  Other user accounts: skipped (needs the installer's administrator run)."; return 0; }
	if [ -z "$MU_R" ] && [ "$(uname -r | cut -d. -f1)" -lt 9 ]; then
		echo "  Other user accounts: Mac OS X 10.4 has no all-users login agents; each account gets it from its own install."; return 0
	fi
	if [ -n "$MU_R" ] && diskutil info "$MU_R" 2>/dev/null | grep -i -q 'Owners: *Disabled'; then
		echo "  FAILED: $MU_R ignores file owners; the all-users login helper was not put there."; return 1
	fi
	gen=$(date +%Y%m%d%H%M%S)
	if [ -n "$MU_R" ] && [ "$(stat -f %d "$MU_R" 2>/dev/null)" = "$(stat -f %d "$MU_R/.." 2>/dev/null)" ]; then
		echo "  FAILED: $MU_R is not a mounted volume."; return 1
	fi
	for d in "$MU_R/Library" "$MU_R/Library/Application Support" "$MU_R/Library/LaunchAgents" "$sd"; do   # every part, no links
		[ -L "$d" ] && { echo "  FAILED: $d is a link; not writing through it."; return 1; }
	done
	for d in "$MU_R/Library" "$MU_R/Library/Application Support"; do
		[ "$(stat -f %u "$d" 2>/dev/null)" = 0 ] || { echo "  FAILED: $d is not owned by root."; return 1; }
	done
	for d in "$MU_R/Library/LaunchAgents" "$sd"; do
		mkdir -p "$d" && chown root:wheel "$d" && chmod 755 "$d" || return 1
	done
	mu_put "$sd/user-setup.sh" 755 <<'MUEOF' || return 1
#!/bin/sh
# mu1g (17 Dec): per-user setup at login, for every account on this Mac (new ones too). Run as the logged-in user by
# /Library/LaunchAgents/<label>.usersetup.plist (RunAtLoad only, no KeepAlive: it runs for a few seconds and exits).
# Reads user-setup.conf beside it (root-owned, written by the extras installer): LABEL APP EXE PANES OLDPANES OLDLABELS GEN FIX FIXENV.
# Once per installed generation per user: removes shadowing per-user pane copies, writes (first time) or refreshes the
# menu bar app's per-user login agent, runs the project's per-user fixes (Acer: login + userfix) and starts the app if
# this user's session has none. A user who later switches Start at Login off keeps it off (only the first run adds it).
# Mac OS X 10.5 - macOS 26; no pgrep / PlistBuddy needed.
D=$(cd "$(dirname "$0")" && pwd)
. "$D/user-setup.conf" 2>/dev/null || exit 0
U=$(id -u); [ "$U" -ge 500 ] 2>/dev/null || exit 0      # login users only (not root, not _daemons)
[ -n "$HOME" ] && [ -d "$HOME" ] && [ -w "$HOME" ] || exit 0
M="$HOME/Library/Preferences/$LABEL.usersetup"          # the generation this user last got
seen=$(cat "$M" 2>/dev/null)
[ -n "$GEN" ] && [ "$GEN" = "$seen" ] && exit 0
[ -x "$APP/Contents/MacOS/$EXE" ] || exit 0
L="$HOME/Library/Logs"; mkdir -p "$L" "$HOME/Library/LaunchAgents" "$HOME/Library/Preferences" 2>/dev/null
O="$L/$LABEL.usersetup.log"
exec >>"$O" 2>&1
echo "== $(date) user $(id -un) ($U), generation $GEN (last: ${seen:-none})"
# move, never delete: into a folder of our own (no privacy permission needed, unlike the Trash on 10.15+)
T="$HOME/Library/Application Support/$LABEL/aside"; TS=$(date +%Y%m%d%H%M%S); bad=0
aside() {
	mkdir -p "$HOME/Library/Application Support/$LABEL" && mkdir -p -m 700 "$T" &&
		mv "$1" "$T/$(basename "$1").mu1-$TS" && { echo "moved $1 to $T"; return 0; }
	echo "could not move $1 aside (tried again at the next login)"; bad=1; return 1
}
for p in $PANES; do                                      # an all-users pane is there: a per-user copy would shadow it
	[ -d "/Library/PreferencePanes/$p" ] || continue
	for q in $PANES $OLDPANES; do [ -d "$HOME/Library/PreferencePanes/$q" ] && aside "$HOME/Library/PreferencePanes/$q"; done
	for q in com.apple.preferencepanes.cache com.apple.preferencepanes.searchindexcache; do
		[ -f "$HOME/Library/Caches/$q" ] && aside "$HOME/Library/Caches/$q"
	done
	break
done
for q in VoodooHDA.prefPane; do                          # mu1e/f: other all-users panes the extras install (only if /Library has it)
	[ -d "/Library/PreferencePanes/$q" ] && [ ! -L "/Library/PreferencePanes/$q" ] && [ -d "$HOME/Library/PreferencePanes/$q" ] &&
		[ ! -L "$HOME/Library/PreferencePanes/$q" ] && aside "$HOME/Library/PreferencePanes/$q"
done
for l in $OLDLABELS; do                                 # another menu app's agent this machine no longer uses
	[ -f "$HOME/Library/LaunchAgents/$l.plist" ] && aside "$HOME/Library/LaunchAgents/$l.plist"
done
LA="$HOME/Library/LaunchAgents/$LABEL.plist"
had=0; [ -f "$LA" ] && had=1
off=0; [ $had = 1 ] && grep -q '<key>Disabled</key>' "$LA" && off=1     # 10.5: launchctl unload -w keeps it in the file
agent() {
	t=$(mktemp "$HOME/Library/LaunchAgents/.$LABEL.XXXXXX") || return 1
	cat > "$t" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>$LABEL</string>
	<key>ProgramArguments</key>
	<array>
		<string>$APP/Contents/MacOS/$EXE</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LimitLoadToSessionType</key>
	<string>Aqua</string>
</dict>
</plist>
PL
	chmod 644 "$t" && mv -f "$t" "$LA"
}
A1="$HOME/Library/Preferences/$LABEL.usersetup-agent"    # the agent is only ever added once per user
if [ ! -f "$A1" ] && { [ $had = 1 ] || [ -n "$seen" ]; }; then echo "$GEN" > "$A1"; fi   # upgraded: never re-add
if [ ! -f "$A1" ] && [ $had = 0 ]; then agent && echo "$GEN" > "$A1" && echo "login agent added: $LA"
elif [ $off = 1 ]; then echo "login agent left as it is (switched off in it)"
elif [ $had = 1 ]; then agent && echo "login agent refreshed: $LA"
else echo "login agent left off (this user switched Start at Login off)"; fi
# the project's own per-user fixes (Acer: Tap to click / AirDrop seeds only where never set, launch keys, webcam
# agent, colour profiles), from the installed copy of its extras script
safe() {        # root-owned and not writable by group or others (file and its folder), not a link
	[ -e "$1" ] && [ ! -L "$1" ] || return 1
	f=$1; set -- $(ls -ldn "$f"); case "$1" in ?????w*|????????w*) return 1 ;; esac; [ "$3" = 0 ] || return 1
	[ -z "$(ls -lde "$f" 2>/dev/null | sed -n 2p)" ]       # no ACL entries (ls shows '@', not '+', when xattrs exist too)
}
if [ -n "$FIX" ] && [ -f "$FIX" ] && ! { safe "$FIX" && safe "$(dirname "$FIX")"; }; then
	echo "per-user fixes skipped: $FIX is not root-owned and protected"
elif [ -n "$FIX" ] && [ -f "$FIX" ]; then
	w="userfix"; [ -z "$seen" ] && w="login userfix"
	( cd "$(dirname "$FIX")" && /usr/bin/env $FIXENV EFI5920G_EXTRAS="$w" EFI5920G_USER="$(id -un)" EFI5920G_HOME="$HOME" /bin/bash "$FIX" )
	echo "per-user fixes ($w): exit $?"
fi
if [ $bad = 0 ]; then echo "$GEN" > "$M"; else echo "not marked done: tried again at the next login"; fi
# start the app in this session when the login agent did not (it was only just written); one per user
running() { ps -axo uid=,comm= 2>/dev/null | awk -v u="$U" -v e="/$EXE" '$1 == u && index($0, e) { f = 1 } END { exit !f }'; }
if [ -f "$LA" ] && [ $had = 0 ]; then
	sleep 4
	running || { open "$APP" && echo "started $APP"; }
fi
exit 0
MUEOF
	{ echo "LABEL='$MU_LABEL'"; echo "APP='$MU_APP'"; echo "EXE='$MU_EXE'"; echo "PANES='$MU_PANES'"
	  echo "OLDPANES='$MU_OLDPANES'"; echo "OLDLABELS='$MU_OLDLABELS'"; echo "GEN='$gen'"; echo "FIX='$MU_FIX'"
	  echo "FIXENV='$MU_FIXENV'"; } | mu_put "$sd/user-setup.conf" 644 || return 1
	mu_put "$la" 644 <<MUPL || return 1
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>$MU_LABEL.usersetup</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>$MU_SUP/user-setup.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LimitLoadToSessionType</key>
	<string>Aqua</string>
</dict>
</plist>
MUPL
	plutil -lint "$la" >/dev/null 2>&1 && sh -n "$sd/user-setup.sh" || { echo "  FAILED: the all-users login helper does not check out ($la)."; return 1; }
	n=""; for h in "$MU_R"/Users/*; do
		u=${h##*/}; case "$u" in Shared|Guest|.*|*[!A-Za-z0-9._-]*) continue ;; esac
		[ -d "$h/Library" ] && n="$n $u"
	done
	echo "  Every user account gets it at its next login${n:+ (here:$n)}, and new accounts too: $la"
	# accounts logged in right now (fast user switching), on this system, 10.11+: run it in their session now
	if [ -z "$MU_R" ] && [ "$(uname -r | cut -d. -f1)" -ge 15 ]; then
		for u in $(who 2>/dev/null | awk '$2 == "console" { print $1 }' | sort -u); do
			case "$u" in ''|root|*[!A-Za-z0-9._-]*) continue ;; esac
			n=$(id -u "$u" 2>/dev/null) || continue
			case "$n" in ''|*[!0-9]*) continue ;; esac
			[ "$n" = "$MU_UID" ] && continue
			launchctl bootout "gui/$n/$MU_LABEL.usersetup" 2>/dev/null
			launchctl bootstrap "gui/$n" "$la" 2>/dev/null && echo "  Set up now for $u (logged in)."
		done
	fi
	return 0
}
mu_tiger() {      # 10.4: no all-users LaunchAgents yet; loginwindow's all-users login items start the app for everyone
	local lw="$R/Library/Preferences/loginwindow"
	[ $ROOT = 1 ] || { echo "  Other user accounts: skipped (needs the installer's administrator run)."; return 0; }
	if [ -L "$R/Library" ] || [ -L "$R/Library/Preferences" ] || [ -L "$lw.plist" ] || { [ -e "$lw.plist" ] && [ "$(stat -f %u "$lw.plist")" != 0 ]; }; then
		echo "  FAILED: $lw.plist is a link or not root's; not writing it."; return 1
	fi
	if defaults read "$lw" AutoLaunchedApplicationDictionary 2>/dev/null | grep -q "$APPIN"; then
		echo "  Every user account already starts $APPIN at login."; return 0
	fi
	defaults write "$lw" AutoLaunchedApplicationDictionary -array-add \
		"<dict><key>Hide</key><false/><key>Path</key><string>$APPIN</string></dict>" || return 1
	[ -L "$lw.plist" ] || chmod 644 "$lw.plist" 2>/dev/null
	echo "  Every user account (and new ones) starts $APPIN at login."
}
mu_acer() {
	[ "$MINOR" -le 4 ] && { mu_tiger; return; }
	MU_R="$R"; MU_LABEL=$LABEL; MU_APP=$APPIN; MU_EXE=Acer5920GMonitor; MU_PANES=AspireSMC.prefPane
	MU_OLDPANES=Acer5920G.prefPane; MU_OLDLABELS=""; MU_SUP="/Library/Application Support/Acer5920G"
	MU_FIX="$MU_SUP/EFI-Installer/Extras/install-acer-extras.command"; MU_FIXENV="EFI5920G_USERSETUP=1 EFI5920G_MACHINE=$MACHINE EFI5920G_MODEL=$MODEL"
	MU_UID="$UID_"
	# user-setup.sh runs that script as every user: only when the whole copy is root's, has no ACLs or hard-linked files
	# and nothing group/other-writable (nothing is chowned or changed here: the support step copies it fresh as root)
	# (mu1f: this step runs after the support step, so it judges the copy this run just put there)
	local e="$R$MU_SUP/EFI-Installer" bad=""
	if [ -L "$R$MU_SUP" ] || [ -L "$e" ] || [ -L "$e/Extras" ] || [ ! -d "$e/Extras" ]; then bad="$e (missing or a link)"
	else bad=$(find "$e" \( -type l -o ! -user 0 -o -perm -020 -o -perm -002 -o \( -type f -links +1 \) \) -print 2>/dev/null | head -n 1)
		[ -z "$bad" ] && ls -leR "$e" 2>/dev/null | grep -q '^ *[0-9][0-9]*: ' && bad="$e (a file has an ACL)"
	fi
	if [ -n "$bad" ]; then
		MU_FIX=""; echo "  Per-user fixes for other accounts: off (not purely root's: $bad)."
	fi
	case "$MACHINE$MODEL" in *[!A-Za-z0-9._-]*) MU_FIXENV="EFI5920G_USERSETUP=1" ;; esac
	mu_helper
}
# 1529v2 (owner 9 Dec: Tap to click had switched itself off, and two-finger scrolling and gestures went with it):
# Tap to click is seeded ON only where the user has no value yet; a value already there (on or off) is never changed.
# This system: as the user (their own file, through their cfprefsd). Another system's volume: no cfprefsd runs for it,
# so PlistBuddy writes the user's files and they get that user's owner. 10.4 / 10.5 have no multitouch domain.
TAPD=com.apple.driver.AppleBluetoothMultitouch.trackpad
tap_seed() {
	local v pb=/usr/libexec/PlistBuddy p
	if [ -z "$TGT" ]; then
		[ "$U" = root ] && { echo "  Tap to click: no user to set it for."; return 0; }
		if [ "$MINOR" -ge 6 ]; then
			v=$(asuser defaults read $TAPD Clicking 2>/dev/null)
			if [ -n "$v" ]; then echo "  Tap to click ($U, $TAPD): kept as $v."
			else asuser defaults write $TAPD Clicking -bool true || return 1; echo "  Tap to click ($U, $TAPD): switched on (it was never set)."; fi
		fi
		v=$(asuser defaults read -g com.apple.mouse.tapBehavior 2>/dev/null)
		if [ -n "$v" ]; then echo "  Tap to click ($U, com.apple.mouse.tapBehavior): kept as $v."
		else asuser defaults write -g com.apple.mouse.tapBehavior -int 1 || return 1; echo "  Tap to click ($U, com.apple.mouse.tapBehavior): switched on (it was never set)."; fi
		return 0
	fi
	case "$TUID" in ''|*[!0-9]*) echo "  Tap to click ($U): left alone, the user has no uid."; return 0 ;; esac
	[ "$TUID" -ge 501 ] || { echo "  Tap to click ($U): left alone, uid $TUID is not a login user."; return 0; }
	[ -x $pb ] || { echo "  Tap to click ($U): left alone, PlistBuddy is missing here."; return 0; }
	mkdir -p "$H/Library/Preferences" || return 1
	if [ "$MINOR" -ge 6 ]; then
		p="$H/Library/Preferences/$TAPD.plist"
		v=""; [ -f "$p" ] && { v=$($pb -c "Print :Clicking" "$p" 2>/dev/null) || v=""; }
		if [ -n "$v" ]; then echo "  Tap to click ($U, $TAPD): kept as $v."
		else $pb -c "Add :Clicking bool true" "$p" >/dev/null || return 1; chown "$TUID:$TGID" "$p"; chmod 600 "$p"
			echo "  Tap to click ($U, $TAPD): switched on (it was never set)."; fi
	fi
	p="$H/Library/Preferences/.GlobalPreferences.plist"
	v=""; [ -f "$p" ] && { v=$($pb -c "Print :com.apple.mouse.tapBehavior" "$p" 2>/dev/null) || v=""; }
	if [ -n "$v" ]; then echo "  Tap to click ($U, com.apple.mouse.tapBehavior): kept as $v."
	else $pb -c "Add :com.apple.mouse.tapBehavior integer 1" "$p" >/dev/null || return 1; chown "$TUID:$TGID" "$p"; chmod 600 "$p"
		echo "  Tap to click ($U, com.apple.mouse.tapBehavior): switched on (it was never set)."; fi
	return 0
}
# sweep1-b (CONTINUITY.md): legacy AirDrop ("Search for an older Mac") over every interface on 10.7+. The user's own
# com.apple.NetworkBrowser BrowseAllInterfaces = true; read at the next login (cfprefsd is never restarted).
airdrop_seed() {
	[ "$MINOR" -ge 7 ] || return 0
	if [ -z "$TGT" ]; then
		[ "$U" = root ] && return 0
		asuser defaults write com.apple.NetworkBrowser BrowseAllInterfaces -bool true || return 1
	else
		case "$TUID" in ''|*[!0-9]*) return 0 ;; esac
		[ "$TUID" -ge 501 ] && [ -x /usr/libexec/PlistBuddy ] || return 0
		local p="$H/Library/Preferences/com.apple.NetworkBrowser.plist"
		mkdir -p "$H/Library/Preferences" || return 1
		/usr/libexec/PlistBuddy -c "Delete :BrowseAllInterfaces" "$p" >/dev/null 2>&1
		/usr/libexec/PlistBuddy -c "Add :BrowseAllInterfaces bool true" "$p" >/dev/null || return 1
		chown "$TUID:$TGID" "$p"; chmod 600 "$p"
	fi
	echo "  AirDrop to older Macs ($U): on from the next login."
}
if [ "$MACHINE" != mac ] && { has login || has fixes; }; then
	step "Tap to click on where it was never set${TGT:+ (every user of $(basename "$TGT"): $WHO)}" each_user tap_seed
	step "AirDrop with older Macs (every network interface)" each_user airdrop_seed
fi
if has app && [ -z "$TGT" ] && [ -z "$NOARM_APP" ] && [ -n "$APP_BLOCKED" ]; then skip "AspireSMC started ($AMSKIP)"
elif has app && [ -z "$TGT" ] && [ -z "$NOARM_APP" ]; then              # (on another system: it starts at that system's next login)
	prog 16 "Starting AspireSMC…"
	step "AspireSMC started" app_start
fi

# ---- pane
PANE="$R/Library/PreferencePanes/AspireSMC.prefPane"
pane_user_clean() {        # older copies in the home folder (a per-user one would shadow this one)
	rm -rf "$H/Library/PreferencePanes/Acer5920G.prefPane" "$H/Library/PreferencePanes/AspireSMC.prefPane"
	rm -f "$H/Library/Caches/com.apple.preferencepanes.cache" "$H/Library/Caches/com.apple.preferencepanes.searchindexcache"
	return 0
}
pane_place() {
	local p
	[ -z "$TGT" ] && for p in "System Preferences" "System Settings"; do
		killall "$p" 2>/dev/null && echo "Quit $p so it loads the new pane."
	done
	rm -rf "$R/Library/PreferencePanes/Acer5920G.prefPane"
	each_user pane_user_clean
	place "$PANESRC" "$PANE" || return 1
	chmod 755 "$PANE/Contents/MacOS/Acer5920G" "$PANE/Contents/Resources/"*.command 2>/dev/null
	touch "$PANE"
	echo "  It is in System Preferences > Other > AspireSMC."

}
if has pane && [ -n "$NOARM_PANE" ]; then
	echo "AspireSMC pane: no Apple silicon build in this zip, skipped"; skip "AspireSMC pane: no Apple silicon build in this zip, skipped"
elif has pane; then
	prog 22 "Installing the AspireSMC preference pane…"
	step "AspireSMC preference pane" pane_place
fi

# ---- XPSSMC (XPS 15 9550): the same places, owners and agent as install-xps-extras.command
xhas() { case " $XWANT " in *" $1 "*|*" xps "*) return 0 ;; esac; return 1; }
XLA=org.xpssmc.monitor
xseal() {                  # 1210n, as install-xps-extras: place, keep it readable, check the seal
	place "$1" "$2" || return 1
	chmod -R u+rwX,go+rX,go-w "$2"
	codesign --verify --deep --strict "$2" >/dev/null 2>&1 || { echo "  FAILED: the signature of $2 does not verify."; return 1; }
	echo "  Signature verified: $2"
}
xps_app() {
	local p
	p=""; [ -z "$TGT" ] && p=$(running XPSSMCMonitor)
	if [ -n "$p" ]; then
		killall XPSSMCMonitor 2>/dev/null; sleep 1
		[ -n "$(running XPSSMCMonitor)" ] && { killall -9 XPSSMCMonitor 2>/dev/null; sleep 1; }
		echo "Quit the running XPSSMC (pid $p) so it can be replaced."
	fi
	xseal "$XA/XPSSMC.app" "$R/Applications/XPSSMC.app"
}
xps_pane_user() {          # per user, as install-xps-extras (an all-users copy would shadow it)
	mkdir -p "$H/Library/PreferencePanes" && own "$H/Library/PreferencePanes"
	xseal "$XA/XPSSMC.prefPane" "$H/Library/PreferencePanes/XPSSMC.prefPane" || return 1
	own "$H/Library/PreferencePanes/XPSSMC.prefPane"
}
xps_pane() {
	local p
	[ -z "$TGT" ] && for p in "System Preferences" "System Settings"; do
		killall "$p" 2>/dev/null && echo "Quit $p so it loads the new pane."
	done
	if [ $ROOT = 1 ]; then  # mu1: one all-users copy (every account, new ones too); a per-user copy would shadow it
		[ -z "$TGT" ] && [ "$U" != root ] && sudo -u "$U" -H /bin/sh -c 'p="$HOME/Library/PreferencePanes/XPSSMC.prefPane"; [ -d "$p" ] && [ ! -L "$p" ] || exit 0; mkdir -p "$HOME/Library/Application Support/org.xpssmc.monitor" && mkdir -p -m 700 "$HOME/Library/Application Support/org.xpssmc.monitor/aside" && mv "$p" "$HOME/Library/Application Support/org.xpssmc.monitor/aside/XPSSMC.prefPane.mu1-$(date +%Y%m%d%H%M%S)" && echo "Moved your own copy of XPSSMC.prefPane aside (the all-users one replaces it)"'
		# (other accounts, and every account of another system: their own login helper moves theirs, as them)
		xseal "$XA/XPSSMC.prefPane" "$R/Library/PreferencePanes/XPSSMC.prefPane" || return 1
		chown -R 0:0 "$R/Library/PreferencePanes/XPSSMC.prefPane"; return 0
	fi
	rm -rf "$R/Library/PreferencePanes/XPSSMC.prefPane"
	each_user xps_pane_user
}
xps_tools() {              # the XPS pane runs its collector as root only from this root-owned folder
	local XS="$R/Library/Application Support/XPSSMC"
	mkdir -p "$XS" && chown root:wheel "$XS" && chmod 755 "$XS" || return 1
	xseal "$XA/Collect Logs.app" "$XS/Collect Logs.app" || return 1
	cp "$XA/collect-xps-logs.command" "$XS/" && chown root:wheel "$XS/collect-xps-logs.command" && chmod 755 "$XS/collect-xps-logs.command" || return 1
	cmp -s "$XA/collect-xps-logs.command" "$XS/collect-xps-logs.command" || { echo "  collect-xps-logs.command differs from this package after the copy."; return 1; }
	echo "  Checked: $XS/collect-xps-logs.command matches this package."
}
xps_combojack() {          # cj1, as install-xps-extras: helper root:wheel 755, daemon root:wheel 644, conf root:admin 664
	local XS="$R/Library/Application Support/XPSSMC" CJD="$R/Library/LaunchDaemons/org.xpssmc.combojack.plist"
	[ -f "$XA/combojack/xps-combojack" ] && [ -f "$XA/combojack/org.xpssmc.combojack.plist" ] || { echo "  The headphone jack helper is missing from Extras/xps9550/apps/combojack."; return 1; }
	[ -z "$TGT" ] && { launchctl bootout system/org.xpssmc.combojack 2>/dev/null || launchctl unload "$CJD" 2>/dev/null; }
	mkdir -p "$XS" "$R/Library/Logs/XPSSMC" && chown root:wheel "$XS" && chmod 755 "$XS" \
		&& cp "$XA/combojack/xps-combojack" "$XS/xps-combojack" && chown root:wheel "$XS/xps-combojack" && chmod 755 "$XS/xps-combojack" \
		&& cp "$XA/combojack/org.xpssmc.combojack.plist" "$CJD" && chown root:wheel "$CJD" && chmod 644 "$CJD" || return 1
	xattr -d com.apple.quarantine "$XS/xps-combojack" 2>/dev/null
	codesign --verify --strict "$XS/xps-combojack" >/dev/null 2>&1 || { echo "  FAILED: the headphone jack helper's signature does not verify."; return 1; }
	[ -f "$XS/combojack.conf" ] || printf 'mode=auto\nmic=1\nbuttons=1\nnotice=1\nlearn=0\n' > "$XS/combojack.conf"
	chown root:admin "$XS/combojack.conf" && chmod 664 "$XS/combojack.conf" || return 1
	cmp -s "$XA/combojack/xps-combojack" "$XS/xps-combojack" && cmp -s "$XA/combojack/org.xpssmc.combojack.plist" "$CJD" || { echo "  The headphone jack helper differs from this package after the copy."; return 1; }
	[ -n "$TGT" ] && { echo "  Headphone jack helper in place (it starts at that system's next start-up)."; return 0; }
	launchctl bootstrap system "$CJD" 2>/dev/null || launchctl load -w "$CJD" 2>/dev/null
	sleep 1
	launchctl print system/org.xpssmc.combojack 2>/dev/null | grep -q 'state = running' || { echo "  The headphone jack helper did not start (see /Library/Logs/XPSSMC/combojack.err)."; btm_note org.xpssmc.combojack; return 1; }
	echo "  Headphone jack helper running."
}
hpx_combojack() {          # hpx2 (16 Dec): HP x360 1030 G4 headset jack helper, the same shape as xps_combojack
	local CS="$R/Library/Application Support/Acer5920G/combojack" CJD="$R/Library/LaunchDaemons/org.acer5920g.combojack.plist" CX="$EX/combojack"
	[ -f "$CX/laptop-combojack" ] && [ -f "$CX/org.acer5920g.combojack.plist" ] || { echo "  The headphone jack helper is missing from Extras/combojack."; return 1; }
	# cjdbg (16 Dec): the Debug start-up installs the debug helper (logs every COEF write); release when it is missing
	[ "$EFI5920G_APP_FLAVOUR" = debug ] && [ -f "$EX/Debug/combojack/laptop-combojack" ] && [ -f "$EX/Debug/combojack/org.acer5920g.combojack.plist" ] \
		&& CX="$EX/Debug/combojack"
	[ -z "$TGT" ] && { launchctl bootout system/org.acer5920g.combojack 2>/dev/null || launchctl unload "$CJD" 2>/dev/null; }
	mkdir -p "$CS" "$R/Library/Logs/Acer5920G" "$R/Library/LaunchDaemons" && chown root:wheel "$CS" && chmod 755 "$CS" \
		&& cp "$CX/laptop-combojack" "$CS/laptop-combojack" && chown root:wheel "$CS/laptop-combojack" && chmod 755 "$CS/laptop-combojack" \
		&& cp "$CX/org.acer5920g.combojack.plist" "$CJD" && chown root:wheel "$CJD" && chmod 644 "$CJD" || return 1
	xattr -d com.apple.quarantine "$CS/laptop-combojack" 2>/dev/null
	codesign --verify --strict "$CS/laptop-combojack" >/dev/null 2>&1 || { echo "  FAILED: the headphone jack helper's signature does not verify."; return 1; }
	[ -f "$CS/combojack.conf" ] || printf 'mode=auto\nmic=1\nbuttons=1\nnotice=1\nlearn=0\n' > "$CS/combojack.conf"
	chown root:admin "$CS/combojack.conf" && chmod 664 "$CS/combojack.conf" || return 1
	cmp -s "$CX/laptop-combojack" "$CS/laptop-combojack" && cmp -s "$CX/org.acer5920g.combojack.plist" "$CJD" || { echo "  The headphone jack helper differs from this package after the copy."; return 1; }
	[ -n "$TGT" ] && { echo "  Headphone jack helper in place (it starts at that system's next start-up)."; return 0; }
	launchctl bootstrap system "$CJD" 2>/dev/null || launchctl load -w "$CJD" 2>/dev/null
	sleep 1
	launchctl print system/org.acer5920g.combojack 2>/dev/null | grep -q 'state = running' || { echo "  The headphone jack helper did not start (see /Library/Logs/Acer5920G/combojack.err)."; return 1; }
	echo "  Headphone jack helper running."
}
xps_login() {              # org.xpssmc.monitor (the XPS app's own Start at Login agent); AspireSMC's agent goes
	local LA="$H/Library/LaunchAgents/$XLA.plist" OA="$H/Library/LaunchAgents/org.acer5920g.monitor.plist"
	if [ -f "$OA" ]; then
		[ -z "$TGT" ] && { launchctl bootout "gui/$UID_/org.acer5920g.monitor" >/dev/null 2>&1 || asuser launchctl unload "$OA" 2>/dev/null; }
		rm -f "$OA" && echo "  Removed AspireSMC's login item ($OA): XPSSMC is the menu bar app here."
	fi
	[ -z "$TGT" ] && killall Acer5920GMonitor 2>/dev/null
	mkdir -p "$H/Library/LaunchAgents" && own "$H/Library/LaunchAgents"
	cat > "$LA" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.xpssmc.monitor</string>
	<key>ProgramArguments</key>
	<array>
		<string>/Applications/XPSSMC.app/Contents/MacOS/XPSSMCMonitor</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LimitLoadToSessionType</key>
	<string>Aqua</string>
</dict>
</plist>
PL
	own "$LA"; chmod 644 "$LA"
	plutil -lint "$LA" >/dev/null 2>&1 || { echo "  The login item $LA does not parse."; return 1; }
	echo "  Login item: $LA"
}
xps_start() {
	local started=0 i p
	launchctl bootout "gui/$UID_/$XLA" >/dev/null 2>&1; sleep 1
	launchctl bootstrap "gui/$UID_" "$H/Library/LaunchAgents/$XLA.plist" 2>/dev/null && started=1
	[ $started = 1 ] || { btm_note "$XLA"; asuser open /Applications/XPSSMC.app; }
	for i in 1 2 3 4 5 6 7 8; do sleep 1; p=$(running XPSSMCMonitor); [ -n "$p" ] && break; done
	[ -n "$p" ] || { asuser open /Applications/XPSSMC.app; sleep 2; p=$(running XPSSMCMonitor); }
	[ -n "$p" ] && { echo "  XPSSMC is running (pid $p, $(ver /Applications/XPSSMC.app))."; return 0; }
	echo "  XPSSMC is installed but did not start. Open it from Applications."; return 1
}
if [ -n "$XPSA" ]; then
	XPS_BLOCKED=""
	xhas app && { prog 24 "Putting XPSSMC in the menu bar…"; step "XPSSMC menu bar app ($(ver "$XA/XPSSMC.app"))" xps_app; XPS_BLOCKED=$BLOCKED; }
	XAMSKIP="XPSSMC.app is not installed: macOS App Management blocked it"
	if [ -n "$XPS_BLOCKED" ]; then xhas login && skip "XPSSMC at login ($XAMSKIP)"
	else xhas login && step "XPSSMC at login (AspireSMC's login item removed)${TGT:+ (every user of $(basename "$TGT"): $WHO)}" each_user xps_login; fi
	mu_xps() {        # mu1: the same all-users login helper for XPSSMC (it also takes AspireSMC's agent out)
		MU_R="$R"; MU_LABEL=$XLA; MU_APP=/Applications/XPSSMC.app; MU_EXE=XPSSMCMonitor; MU_PANES=XPSSMC.prefPane
		MU_OLDPANES=""; MU_OLDLABELS=org.acer5920g.monitor; MU_SUP="/Library/Application Support/XPSSMC"; MU_FIX=""
		MU_FIXENV=""; MU_UID="$UID_"
		local xf="$MU_R$MU_SUP/xps-userfix.sh"   # mu1h: keep the per-user fixes the XPS extras installed
		if [ -n "$(find "$xf" -type f -user 0 ! -perm -020 ! -perm -002 2>/dev/null)" ] &&
		   [ -z "$(ls -lde "$xf" 2>/dev/null | sed -n 2p)" ]; then MU_FIX="$MU_SUP/xps-userfix.sh"
		elif [ -e "$xf" ] || [ -L "$xf" ]; then echo "  XPS per-user fixes: off ($xf is not a protected root file)."; fi
		mu_helper
	}
	[ -z "$XPS_BLOCKED" ] && xhas login && ! has userfix && step "XPSSMC for every user account (and new ones)" mu_xps
	xhas pane && { step "XPSSMC preference pane ($(ver "$XA/XPSSMC.prefPane"))" xps_pane; step "XPSSMC Collect Logs and its collector" xps_tools; }
	xhas pane && [ -d "$XA/combojack" ] && step "XPSSMC headphone jack helper (org.xpssmc.combojack)" xps_combojack
	if [ -n "$XPS_BLOCKED" ]; then xhas app && [ -z "$TGT" ] && skip "XPSSMC started ($XAMSKIP)"
	else xhas app && [ -z "$TGT" ] && step "XPSSMC started" xps_start; fi
fi

# ---- support: what the pane's Install EFI / USB Installer / Collect Logs buttons run
# 2.9.4 (26 Nov 00:04 shot: "Then install the extras" greyed in the copy the pane opens): Extras/ travels into the copy too
# 2.9.7: MORE-LAPTOPS (the 114 more laptops' ready EFIs, about 440 MB) comes along whole when the disk has room for it and
# 2 GB to spare, so the pane's Install EFI can put any of them on a disk or a stick from here; with less room a
# MORE-LAPTOPS laptop keeps just its own EFI (its models.txt line, its folder, the pool files its manifest names) and the
# others go without it. Every file is checked: the whole copy by size, the one-laptop copy by size against its manifest
# (Install EFI checks each file's SHA-1 again when it puts the EFI together).
more_lst() { ( cd "$1" && find . -type f ! -name .DS_Store ! -name '._*' | sort | xargs ls -ln | awk '{ print $5, $NF }' ); }
more_one() {        # more_one <MORE-LAPTOPS> <new MORE-LAPTOPS>: this laptop's EFI only
	local src="$1" dst="$2" sha size rel p n=0
	[ -n "$MODEL_DIR" ] && [ -f "$src/$MODEL_DIR/$MODEL/manifest.txt" ] || return 1
	mkdir -p "$dst/$MODEL_DIR" "$dst/pool" || return 1
	awk -F '\t' -v id="$MODEL" '$1 == id' "$src/models.txt" > "$dst/models.txt" || return 1
	cp "$src/assemble-efi.sh" "$dst/" && cp -R "$src/$MODEL_DIR/$MODEL" "$dst/$MODEL_DIR/" || return 1
	while read -r sha size rel; do
		[ -n "$sha" ] || continue
		p=$(echo "$sha" | cut -c1-2)
		mkdir -p "$dst/pool/$p" && cp "$src/pool/$p/$sha" "$dst/pool/$p/" || return 1
		[ "$(ls -ln "$dst/pool/$p/$sha" | awk '{ print $5 }')" = "$size" ] || { echo "  The copy of $rel has the wrong size (the disk may be full or failing). Free some space and try again."; return 1; }
		n=$((n + 1))
	done < "$src/$MODEL_DIR/$MODEL/manifest.txt"
	echo "  MORE-LAPTOPS: only this laptop's own EFI ($MODEL, $n files, each checked), as there is no room for all of them."
}
more_support() {    # more_support <new EFI-Installer folder>
	local src="$TOP/MORE-LAPTOPS" dst="$1/MORE-LAPTOPS" need free spare
	[ -f "$src/models.txt" ] && [ -f "$src/assemble-efi.sh" ] || return 0      # (a zip without them)
	need=$(du -sk "$src" 2>/dev/null | cut -f1)
	free=$(df -k "$1" 2>/dev/null | tail -1 | awk '{ print $4 }')
	case "$need" in ''|*[!0-9]*) need=0 ;; esac
	case "$free" in ''|*[!0-9]*) free=0 ;; esac
	# 1530 pass E (115742: El Capitan down to 3.3 GB free after the 11:41 install): on another system's volume, 6 GB to spare
	spare=2097152; [ -n "$TGT" ] && spare=6291456
	if [ "$need" -gt 0 ] && [ "$free" -gt $((need + spare)) ]; then
		cp -R "$src" "$1/" || { echo "  MORE-LAPTOPS was not copied (is the disk full?). Free some space and try again."; return 1; }
		find "$dst" \( -name '._*' -o -name .DS_Store \) -exec rm -f {} \; 2>/dev/null
		[ "$(more_lst "$src")" = "$(more_lst "$dst")" ] || { echo "  The copy of MORE-LAPTOPS does not match the package (the disk may be full or failing). Free some space and try again."; return 1; }
		echo "  MORE-LAPTOPS: the ready EFIs of all $(grep -c . "$src/models.txt") laptops ($((need / 1024)) MB), every file checked."
	elif { [ "$MACHINE" = pc ] || [ "$MACHINE" = xps9550 ]; } && [ -n "$MODEL_DIR" ]; then
		more_one "$src" "$dst" || { echo "  This laptop's EFI was not copied from MORE-LAPTOPS (see the line above)."; return 1; }
	else
		echo "  MORE-LAPTOPS left out: $((free / 1024)) MB free, and it needs $((need / 1024)) MB plus $((spare / 1048576)) GB to spare."
		left_out "MORE-LAPTOPS, the ready EFIs for other laptops ($((need / 1024)) MB)"
	fi
	return 0
}
# logs1223b (23 Dec: 12 GB of it on 10.9, and Leopard left with 2 GB): only what is not part of the installer is moved out of
# the folder. The program files stay, so the swap replaces them as usual and their big packs can move over.
logs_out() {        # logs_out <folder> <new EFI-Installer> [sudo]: what the installer does not have goes to a logs folder beside it
	local p b o="" n
	[ -L "$1" ] || $3 chflags nouchg "$1" 2>/dev/null      # locked in Finder: root can't move it either
	for p in "$1"/* "$1"/.[!.]*; do
		[ -e "$p" ] || [ -L "$p" ] || continue
		b=$(basename "$p")
		case "$b" in EFI|RELEASE|TIGER|LEOPARD|MOUNTAINLION-ELCAPITAN|SIERRA-TAHOE|LAPTOPS|MORE-LAPTOPS|alt-configs|LEGACY-BOOT|Extras|net|tests|Debug|"Apple Silicon"|README.md|README-macOS15+.txt|PACKAGE-FILES.txt|5920G-installer-diag.sh|distro-usb.sh|sd-flavour.sh|.DS_Store|._*|.packs-moved) continue ;;
		# only what the package has shipped: any other script or app is the user's own and is kept with the logs
		install-efi.command|install-all-extras.command|make-installer-usb.command|fix-leopard-installer.command|wake-diag.command|\
		collect-all-logs.command|collect-boot-logs.command|collect-perf.command|collect-radio-diag.command|collect-ethernet-diag.command|\
		collect-mediakeys-test.command|collect-trackpad-test.command|"Install Acer EFI.app"|"USB Installer Maker.app"|"Collect Logs.app"|\
		"Legacy Software Update.app") continue ;; esac
		[ -e "$2/$b" ] && continue
		if [ -z "$o" ]; then
			o="$SUP/Logs from EFI-Installer ($(date '+%Y%m%d-%H%M%S'))"
			n=2; while [ -e "$o" ] || [ -L "$o" ]; do o="$SUP/Logs from EFI-Installer ($(date '+%Y%m%d-%H%M%S'))-$n"; n=$((n + 1)); done
			$3 mkdir "$o" || return 1
		fi
		[ -L "$p" ] || $3 chflags nouchg "$p" 2>/dev/null
		$3 mv "$p" "$o/" || { $3 rmdir "$o" 2>/dev/null; return 1; }
	done
	[ -z "$o" ] || echo "  Logs found in $(basename "$1") were moved to \"$o\"."
	return 0
}
efi_inst_aside() {   # efi_inst_aside <new EFI-Installer> [sudo]: 0 when EFI-Installer is gone or clean (the caller replaces it)
	local d="$SUP/EFI-Installer" f
	[ -d "$d" ] && [ ! -L "$d" ] || return 0
	for f in privacy.txt quick-look.txt hints.txt radio aspiresmc other-systems .pz.txt .ql.txt; do
		[ -e "$d/$f" ] || continue
		logs_out "$d" "$1" "$2" && return 0
		echo "  The logs in the old EFI-Installer folder could not all be moved out, so that folder was not replaced."
		return 1
	done
	return 0
}
# logs1223b/c: whole installer copies that earlier rounds set aside: the logs in them are kept, the program copy goes. The folder
# is renamed before it is removed, so a removal that was interrupted is finished by the next run.
old_copies() {      # old_copies [sudo]: call after swap_in
	local o p r g n new="$SUP/EFI-Installer" free all big spare=2097152
	[ -n "$TGT" ] && spare=6291456
	[ -f "$new/install-efi.command" ] || return 0
	gone_clear "$1"
	for o in "$SUP/EFI-Installer (old, "*; do
		[ -d "$o" ] && [ ! -L "$o" ] || continue
		[ -f "$o/install-efi.command" ] && [ -d "$o/Extras" ] || { echo "  Left alone, as it is not a whole copy of the installer: $o ($(($(kb_of "$o") / 1024)) MB)."; continue; }
		[ "$o" -ef "$TOP" ] && continue      # the copy that is running now
		if ! logs_out "$o" "$new" "$1"; then echo "  An old copy of the installer could not be removed: $o."; continue; fi
		$1 chflags -R nouchg "$o" 2>/dev/null      # (what is left in it is the installer's; links are not followed)
		# a slim copy: the big packs of the old one move over when there is room to spare with them
		if [ -n "$SLIM" ] && [ ! -L "$o/Extras" ] && [ ! -L "$new/Extras" ]; then
			free=$(df -k "$SUP" 2>/dev/null | tail -1 | awk '{ print $4 }')
			case "$free" in ''|*[!0-9]*) free=0 ;; esac
			all=$(kb_of "$o"); big=$(kb_of "$o/Extras/nvidia-webdriver/packages" "$o/Extras/OCLP"/*.dmg "$o/Extras/OCLP"/*.pkg "$o/Extras/VacuumTube-Full")
			if [ "$big" -gt 0 ] && [ $((free + all - big)) -gt $spare ]; then
				for p in "$o/Extras/nvidia-webdriver/packages" "$o/Extras/OCLP"/*.dmg "$o/Extras/OCLP"/*.pkg "$o/Extras/VacuumTube-Full"; do
					case "$NOWEB$p" in 1*/nvidia-webdriver/packages) continue ;; esac
					r=${p#"$o"/}
					[ -e "$p" ] && [ ! -L "$p" ] && [ ! -L "$(dirname "$p")" ] && [ ! -e "$new/$r" ] && [ -d "$(dirname "$new/$r")" ] || continue
					$1 chown -R root:admin "$p" && $1 chmod -R u+rwX,go+rX,go-w "$p" && $1 mv "$p" "$new/$r" || { echo "  Not removed, as ${r#Extras/} in it could not be moved: $o."; continue 2; }
					echo "  Kept from an old copy: ${r#Extras/}."
				done
			fi
		fi
		g="$SUP/.EFI-Installer.gone"; n=2
		while [ -e "$g" ] || [ -L "$g" ]; do g="$SUP/.EFI-Installer.gone-$n"; n=$((n + 1)); done
		if ! $1 mv "$o" "$g"; then echo "  An old copy of the installer could not be removed: $o."
		elif old_rm "$g" "$1"; then echo "  Removed an old copy of the installer: $(basename "$o")."
		else echo "  An old copy of the installer could not be removed completely: $g ($(($(kb_of "$g") / 1024)) MB left)."; fi
	done
	return 0
}
gone_clear() {      # gone_clear [sudo]: finishes removals that were interrupted; never fails
	local g
	for g in "$SUP/.EFI-Installer.gone" "$SUP/.EFI-Installer.gone-"*; do
		if [ -L "$g" ]; then $1 rm -f "$g"; elif [ -e "$g" ]; then old_rm "$g" "$1"; fi
	done
	return 0
}
old_note() {        # old_note <folder>: names old copies and their size, for the "Not enough room" message
	local o
	for o in "$1/EFI-Installer (old, "* "$1/.EFI-Installer.gone" "$1/.EFI-Installer.gone-"*; do
		[ -d "$o" ] && [ ! -L "$o" ] || continue
		echo "  An old copy of the installer takes $(($(kb_of "$o") / 1024)) MB: $o"
	done
}
# logs1222i (18 Dec: this copy filled El Capitan and Leopard to the last byte): the optional big packs (NVIDIA Web Drivers,
# LegacyPatch payloads, the full VacuumTube) stay out when they do not fit, and nothing is written when the rest does not.
# oldapps1 (30 Dec 2026, on request): what Extra Apps set aside when it
# put a newer copy in place. Goes: its old download folder, half-copied apps, replaced package folders, and an app only when a log of ours
# says we had installed that very version here and the app in Applications is not older. All else in "replaced" stays
# (Apple's originals, plug-ins, apps that may be the user's own), and so do the downloads still in use.
tgt_names() {       # the names this system's disk has under /Volumes, one a line
	local v
	if [ -n "$TGT" ]; then basename "$TGT"; return 0; fi
	for v in "$VOLS"/*; do [ -L "$v" ] && [ "$v" -ef / ] && basename "$v"; done
	return 0
}
app_ours() {        # app_ours <App.app> <version> <yyyymmddHHMMSS>: 0 when a log of ours says we put it on this system before then
	local l v n="Library/Logs/Acer5920G/install-extra-apps.log"
	{
		[ -f "$R/$n" ] && sed 's/^/=/' "$R/$n"                      # its own log: "/Applications"
		[ -n "$TGT" ] && [ -f "$ROOTD/$n" ] && sed 's/^/+/' "$ROOTD/$n"      # the others: "/Volumes/<name>/Applications"
		for v in "$VOLS"/*; do
			[ -L "$v" ] || [ "$v" = "$TGT" ] && continue
			[ -f "$v/$n" ] && sed 's/^/+/' "$v/$n"
		done
	} 2>/dev/null | awk -v m="$1" -v a="  ok $1 $2 -> " -v s="$3" -v names="$(tgt_names | tr '\n' '/')" '
		{ gsub(/\033\[[0-9;]*m/, "") }
		# "is already in" / "has its own web engine: kept": nothing was copied, so the next "ok" of that app proves nothing
		index($0, " " m " ") && (/ is already in / || / has its own web engine: kept/) { same = 1; next }
		index($0, "  ok " m " ") && same { same = 0; next }
		{ i = index($0, a); if (!i) next
		  d = substr($0, 2, 19); gsub(/[^0-9]/, "", d); if (length(d) != 14 || (d "") >= (s "")) next
		  p = substr($0, i + length(a)); own = substr($0, 1, 1) == "="
		  if (own) { if (p == "/Applications" || index(p, "/Applications ") == 1) f = 1; next }
		  n = split(names, x, "/")
		  for (j = 1; j <= n; j++) if (x[j] != "") { q = "/Volumes/" x[j] "/Applications"; if (p == q || index(p, q " ") == 1) f = 1 } }
		END { exit !f }'
}
old_apps() {        # before the room is measured; never fails
	local d="$SUP/ExtraApps/replaced" x b s n rv iv g i k kb=0 what=""
	[ -d "$SUP/ExtraApps" ] && [ ! -L "$SUP/ExtraApps" ] && [ -d "$d" ] && [ ! -L "$d" ] || return 0
	for x in "$d"/*; do
		[ -d "$x" ] && [ ! -L "$x" ] || continue
		b=$(basename "$x")
		s=$(echo "$b" | sed -n 's/^.*\.\(20[0-9][0-9][0-9][0-9][0-9][0-9]\)-\([0-9][0-9][0-9][0-9][0-9][0-9]\)$/\1\2/p;s/^.*\.\(20[0-9][0-9][0-9][0-9][0-9][0-9]\)-\([0-9][0-9][0-9][0-9][0-9][0-9]\)\.[0-9][0-9]*$/\1\2/p')
		[ -n "$s" ] || continue
		n=$(echo "$b" | sed 's/\.20[0-9]*-[0-9]*$//;s/\.20[0-9]*-[0-9]*\.[0-9]*$//')
		case "$n" in
		*.original|*.original.*) continue ;;                       # a system file of Apple's
		ExtraApps) ;;                                              # the download folder used until 18 Dec
		*.app.extraapps-new) ;;                                    # half a copy of ours
		*.app)
			rv=$(ver "$x"); iv=$(ver "$R/Applications/$n")
			[ "$rv" != none ] && [ "$iv" != none ] || continue
			vnewer "$rv" "$iv" && continue
			app_ours "$n" "$rv" "$s" || continue ;;
		*) [ -f "$x/item" ] && [ -f "$x/SUMS" ] || continue ;;    # a package folder waiting for a start-up, replaced by a newer one
		esac
		k=$(kb_of "$x"); g="$SUP/.EFI-Installer.gone"; i=2
		while [ -e "$g" ] || [ -L "$g" ]; do g="$SUP/.EFI-Installer.gone-$i"; i=$((i + 1)); done
		if mv "$x" "$g" && old_rm "$g"; then
			kb=$((kb + k)); case "$n" in ExtraApps) n="its old download folder" ;; esac
			case "$what, " in *", $n, "*) ;; *) what="$what, $n" ;; esac
		else echo "  An old copy from Extra Apps could not be removed completely: $b."; fi
	done
	[ -z "$what" ] || echo "  Removed old copies that Extra Apps had replaced ($((kb / 1024)) MB): ${what#, }."
	return 0
}
# setaside1 (31 Dec 2026): the owner chose "Delete both" for exactly these two folders in the 5920G's Mavericks: the OS X Server files taken out on
# 10 December and the logs moved out of an old installer copy. By their full names only: no other set-aside folder is ever touched.
asked_gone() {      # before the room is measured; never fails
	local x k
	[ "$MAJOR.$MINOR" = 10.9 ] && [ -d "$SUP" ] && [ ! -L "$SUP" ] || return 0
	for x in "removed-os-x-server-20261210-121821" "Logs from EFI-Installer (20261224-015721)"; do
		[ -d "$SUP/$x" ] && [ ! -L "$SUP/$x" ] || continue
		k=$(($(kb_of "$SUP/$x") / 1024))
		if old_rm "$SUP/$x"; then echo "  Removed as chosen on 31 December 2026: $x ($k MB)."
		else echo "  $x could not be removed completely: $(($(kb_of "$SUP/$x") / 1024)) MB left."; fi
	done
	return 0
}
sup_sizes() {       # what the folder holds now, for the log: each part of 100 MB or more
	local p k t=""
	for p in "$SUP"/* "$SUP/ExtraApps"/* "$SUP/ExtraApps/replaced"/*; do
		[ -d "$p" ] && [ ! -L "$p" ] && [ "$p" != "$SUP/ExtraApps" ] || continue
		k=$(($(kb_of "$p") / 1024)); [ "$k" -ge 100 ] && t="$t, ${p#"$SUP"/} $k MB"
	done
	[ -z "$t" ] || echo "  Largest parts of $SUP: ${t#, }."
	return 0
}
kb_of() { local k=0 t p; for p in "$@"; do [ -e "$p" ] || continue; t=$(du -sk "$p" 2>/dev/null | cut -f1); k=$((k + ${t:-0})); done; echo $k; }
room_check() {      # room_check <package folder> <folder on the target volume>: sets SLIM; 1 when even the slim copy does not fit
	local all big vt free k w=nvidia-webdriver/packages spare=2097152
	[ -n "$TGT" ] && spare=6291456
	all=$(cd "$1" && kb_of EFI RELEASE TIGER LEOPARD MOUNTAINLION-ELCAPITAN SIERRA-TAHOE LAPTOPS alt-configs LEGACY-BOOT Extras net tests Debug "Apple Silicon" *.app)
	# nvgain: the NVIDIA packages (840 MB) only on a laptop whose card gains from them (Maxwell, Pascal)
	NOWEB=""; k="$1/Extras/${w%/*}/nvidia-webdriver.command"
	if [ -d "$1/Extras/$w" ] && [ -f "$k" ] && /bin/bash "$k" card 2>/dev/null | grep -q '^NVWEB:card=0'; then
		NOWEB=1; all=$((all - $(kb_of "$1/Extras/$w"))); w=/nonexistent
	fi
	big=$(cd "$1/Extras" 2>/dev/null && kb_of "$w" OCLP/*.dmg OCLP/*.pkg VacuumTube-Full)
	NOVT=""; vt=$(kb_of "$1/Extras/VacuumTube-Full")   # vtfull37: on request
	free=$(df -k "$2" 2>/dev/null | tail -1 | awk '{ print $4 }')
	case "$free" in ''|*[!0-9]*) return 0 ;; esac
	SLIM=""
	[ "$free" -gt $((all + spare)) ] && return 0
	[ "${big:-0}" -gt 0 ] && SLIM=1
	if [ "$free" -le $((all - ${big:-0} + 524288)) ]; then
		k="Nothing was copied."; [ -d "$2/EFI-Installer" ] && k="The copy already there was kept."
		echo "  Not enough room for the EFI installer: $((free / 1024)) MB free, and it needs $(((all - ${big:-0}) / 1024 + 512)) MB. $k Free some space and try again."
		old_note "$2"
		return 1
	fi
	# the other big packs stay out first; the full VacuumTube only when it doesn't fit either (512 MB stay free)
	[ -n "$SLIM" ] && [ "$vt" -gt 0 ] && { [ "$free" -le $((all - big + vt + 524288)) ] && NOVT=1 || big=$((big - vt)); }
	[ "${big:-0}" -gt 0 ] || return 0
	k=""; [ -z "$NOVT" ] || k=" and the full VacuumTube"
	[ -n "$SLIM" ] && echo "  Room is short ($((free / 1024)) MB free), so the optional big packs, such as LegacyPatch$k ($((big / 1024)) MB), are not copied to this Mac. They still work from the disk image."
	[ -n "$SLIM" ] && left_out "The optional big packs, such as LegacyPatch$k ($((big / 1024)) MB; they work from the disk image)"
	return 0
}
extras_slim() {     # extras_slim <Extras> <new folder> [sudo]: Extras without the big packs (SLIM), or only without NVIDIA's (NOWEB)
	local e n p
	$3 mkdir "$2/Extras" || return 1
	for e in "$1"/*; do
		n=$(basename "$e")
		case "$n" in
		VacuumTube-Full) [ -n "$NOVT" ] || $3 cp -R "$e" "$2/Extras/" || return 1 ;;
		nvidia-webdriver|OCLP)
			$3 mkdir "$2/Extras/$n" || return 1
			for p in "$e"/*; do
				case "$SLIM:$NOWEB:$(basename "$p")" in 1:*:packages|1:*.dmg|1:*.pkg|:1:packages) continue ;; esac
				[ -e "$p" ] || continue
				$3 cp -R "$p" "$2/Extras/$n/" || return 1
			done ;;
		*) $3 cp -R "$e" "$2/Extras/" || return 1 ;;
		esac
	done
	return 0
}
packs_back() {      # packs_back <EFI-Installer> <new one> [sudo]: the big packs in the new folder go back to the old one
	local p r
	for p in "$2/Extras/nvidia-webdriver/packages" "$2/Extras/OCLP"/*.dmg "$2/Extras/OCLP"/*.pkg "$2/Extras/VacuumTube-Full"; do
		r=${p#"$2"/}
		[ -e "$p" ] && [ ! -L "$p" ] && [ ! -e "$1/$r" ] || continue
		[ ! -L "$1" ] && [ ! -L "$1/Extras" ] && [ ! -L "$(dirname "$1/$r")" ] && $3 mkdir -p "$(dirname "$1/$r")" && $3 mv "$p" "$1/$r" ||
			{ echo "  A pack could not be moved back: it is in $p."; return 1; }
	done
	return 0
}
old_rm() {          # old_rm <folder> [sudo]: files locked in Finder too
	$2 chflags -R nouchg "$1" 2>/dev/null
	$2 rm -rf "$1" 2>/dev/null
	[ ! -e "$1" ]
}
rescue_packs() {    # rescue_packs <EFI-Installer> <new one> [sudo]: puts right what an interrupted run left; call before the new folder is removed
	local o d; o="$(dirname "$1")/.EFI-Installer.old"
	# the mark: this folder is complete and checked. Without it the packs in it may be half written, and nothing is taken from it
	if [ -d "$2" ] && [ ! -L "$2" ] && [ -e "$2/.packs-moved" ]; then
		if [ ! -e "$1" ] && [ ! -L "$1" ]; then      # stopped between the two renames of swap_in: finish it
			$3 mv "$2" "$1" || { echo "  The EFI installer was not copied: $2 could not be renamed."; return 1; }
			$3 rm -f "$1/.packs-moved"
		elif ! packs_back "$1" "$2" "$3"; then
			echo "  The EFI installer was not copied, so that this pack is not lost. Move it to another folder and try again."
			return 1
		fi
	fi
	[ -L "$o" ] && $3 rm -f "$o"
	[ -e "$o" ] || return 0
	if [ ! -e "$1" ] && [ ! -L "$1" ]; then $3 mv "$o" "$1" && return 0
	else
		old_rm "$o" "$3" && return 0
		d="$(dirname "$1")/EFI-Installer (could not be removed, $(date '+%Y%m%d-%H%M%S'))"
		[ ! -e "$d" ] && $3 mv "$o" "$d" && { echo "  An old copy of the EFI installer could not be removed: it is in $d ($(du -sh "$d" 2>/dev/null | cut -f1))."; return 0; }
	fi
	echo "  The EFI installer was not copied: $o is in the way."
	return 1
}
mark_new() {        # mark_new <new one> [sudo]: it is complete and checked; before anything happens to the old one
	$2 touch "$1/.packs-moved" && return 0
	$2 rm -rf "$1"; echo "  The EFI installer was not replaced (is the disk full?). The copy already there was kept."
	return 1
}
keep_packs() {      # keep_packs <old EFI-Installer> <new one> [sudo]: after a slim copy, the big packs the old one has move over
	local p q r k="" n=0
	[ -n "$SLIM" ] && [ -d "$1/Extras" ] && [ ! -L "$1" ] && [ ! -L "$1/Extras" ] || return 0
	for p in "$1/Extras/nvidia-webdriver/packages" "$1/Extras/OCLP"/*.dmg "$1/Extras/OCLP"/*.pkg "$1/Extras/VacuumTube-Full"; do
		[ -e "$p" ] && [ ! -L "$p" ] && [ ! -L "$(dirname "$p")" ] || continue
		case "$NOWEB$p" in 1*/nvidia-webdriver/packages) continue ;; esac
		r=${p#"$1"/}; q="$2/$r"
		[ -e "$q" ] && continue
		[ -d "$(dirname "$q")" ] || $3 mkdir -p "$(dirname "$q")" || { n=1; break; }
		$3 mv "$p" "$q" && $3 chown -R root:admin "$q" && $3 chmod -R u+rwX,go+rX,go-w "$q" || { n=1; break; }
		k="$k${k:+,} ${r#Extras/}"
	done
	[ -n "$k" ] && [ $n = 0 ] && echo "  Kept from the copy already there:$k."
	[ $n = 0 ] && return 0
	# not everything could move: the packs go back and the old folder stays whole
	packs_back "$1" "$2" "$3" || return 1
	$3 rm -rf "$2"
	echo "  The EFI installer was not replaced: its big packs could not be moved to the new copy. The copy already there was kept."
	return 1
}
swap_in() {         # swap_in <EFI-Installer> <new one> [sudo]: by renames, so a half-removed folder never carries the real name
	local o; o="$(dirname "$1")/.EFI-Installer.old"
	keep_packs "$1" "$2" "$3" || return 1
	if [ -e "$1" ] || [ -L "$1" ]; then $3 mv "$1" "$o" || { packs_back "$1" "$2" "$3" && $3 rm -rf "$2"; echo "  The EFI installer was not replaced: $1 could not be renamed."; return 1; }; fi
	$3 mv "$2" "$1" || { [ -e "$o" ] && [ ! -e "$1" ] && [ ! -L "$1" ] && $3 mv "$o" "$1"; echo "  The EFI installer was not replaced: $2 could not be renamed."; return 1; }
	$3 rm -f "$1/.packs-moved"
	old_rm "$o" "$3" || echo "  The new EFI installer is in place, but the old copy could not be removed: $o ($(du -sh "$o" 2>/dev/null | cut -f1))."
	return 0
}
support() {
	local f app new="$SUP/.EFI-Installer.new"
	for f in install-efi.command make-installer-usb.command collect-all-logs.command LEGACY-BOOT/boot; do
		[ -e "$TOP/$f" ] || { echo "  The EFI installer was not copied: $f is missing from the EFI folder. Open the disk image again and try again."; return 1; }
	done
	# 2.9.7: the macOS 15+ zip has SIERRA-TAHOE/ but not EFI/ (the 10.6 / 10.7 tree): either tree will do
	[ -f "$TOP/EFI/OC/config.plist" ] || [ -f "$TOP/SIERRA-TAHOE/EFI/OC/config.plist" ] || \
		{ echo "  The EFI installer was not copied: the EFI folder has no EFI tree (EFI/ or SIERRA-TAHOE/). Open the disk image again and try again."; return 1; }
	mkdir -p "$SUP" && rescue_packs "$SUP/EFI-Installer" "$new" && rm -rf "$new" && gone_clear && old_apps && asked_gone && room_check "$TOP" "$SUP" && mkdir "$new" || return 1
	# 10 Dec: Collect Logs runs its root collectors only from a root-owned path; 10.4 - 10.6 let an admin make $SUP as the user
	chown -R 0:0 "$SUP" 2>/dev/null; chmod -R go-w "$SUP" 2>/dev/null
	for f in EFI RELEASE TIGER LEOPARD MOUNTAINLION-ELCAPITAN SIERRA-TAHOE LAPTOPS alt-configs LEGACY-BOOT Extras net tests Debug README.md \
	         README-macOS15+.txt install-efi.command install-all-extras.command collect-boot-logs.command collect-perf.command collect-all-logs.command \
	         collect-radio-diag.command collect-mediakeys-test.command collect-trackpad-test.command \
	         collect-ethernet-diag.command wake-diag.command \
	         make-installer-usb.command fix-leopard-installer.command 5920G-installer-diag.sh; do
		[ -e "$TOP/$f" ] || continue
		if [ "$f" = Extras ] && [ -n "$SLIM$NOWEB" ]; then extras_slim "$TOP/Extras" "$new"; else cp -R "$TOP/$f" "$new/"; fi || { echo "  $f was not copied (is the disk full?). Free some space and try again."; rm -rf "$new"; return 1; }
	done
	more_support "$new" || { rm -rf "$new"; return 1; }
	# ui7j3: the pane's VT-d tab reads these two here, also when MORE-LAPTOPS itself was left out (too little room)
	for f in MORE-LAPTOPS/devices.txt MORE-LAPTOPS/devopt.awk; do
		[ -f "$TOP/$f" ] && [ ! -f "$new/$f" ] || continue
		mkdir -p "$new/MORE-LAPTOPS" && cp "$TOP/$f" "$new/$f" || { echo "  $f was not copied (is the disk full?). Free some space and try again."; rm -rf "$new"; return 1; }
	done
	for app in "Install Acer EFI.app" "USB Installer Maker.app"; do       # 2.8: at the top of the zip (Extras/ before)
		f="$TOP/$app"; [ -d "$f" ] || f="$EX/$app"
		[ -d "$f" ] || continue
		cp -R "$f" "$new/" || { echo "  $app was not copied (is the disk full?). Free some space and try again."; rm -rf "$new"; return 1; }
	done
	# 27 Nov: the arm64 copies of both apps (Apple silicon, macOS 11+) are a folder of their own next to the Intel ones
	if [ -d "$TOP/Apple Silicon" ]; then
		cp -R "$TOP/Apple Silicon" "$new/" || { echo "  The Apple Silicon folder was not copied (is the disk full?). Free some space and try again."; rm -rf "$new"; return 1; }
	fi
	# 1530 (owner: Collect Logs did not open from the pane): Collect Logs.app and its arm64 copy, from Extras/, as
	# install-all-extras does; the app runs the collectors above only from this folder
	for app in "Collect Logs.app" "Apple Silicon/Collect Logs.app" "Legacy Software Update.app"; do   # 1530d: the pane's Software Update Option-click
		case "$app" in *"Collect Logs.app") [ -n "$XPSPANE" ] && continue ;; esac
		f="$TOP/$app"; [ -d "$f" ] || f="$EX/$app"
		[ "$EFI5920G_APP_FLAVOUR" = debug ] && [ -d "$EX/Debug/$app" ] && f="$EX/Debug/$app"   # ui7j
		[ -d "$f" ] || continue
		mkdir -p "$new/$(dirname "$app")" && cp -R "$f" "$new/$(dirname "$app")/" || \
			{ echo "  $app was not copied (is the disk full?). Free some space and try again."; rm -rf "$new"; return 1; }
	done
	find "$new" \( -name '._*' -o -name .DS_Store \) -exec rm -f {} \; 2>/dev/null
	chown -R root:admin "$new" && chmod -R u+rwX,go+rX,go-w "$new" && chmod 755 "$new"/*.command || return 1
	# X1 (23 Dec): no quarantine flag on our own installer copy, or the pane's buttons open blocked apps (10.4 has no xattr; 10.5's has no -r)
	local NEW=$new
	xattr -dr com.apple.quarantine "$NEW" 2>/dev/null || { xattr -p com.apple.quarantine "$NEW/install-efi.command" >/dev/null 2>&1 && find "$NEW" -exec xattr -d com.apple.quarantine {} \; 2>/dev/null; }   # (one by one is slow: only when it is flagged)
	for f in EFI/OC/config.plist SIERRA-TAHOE/EFI/OC/config.plist install-efi.command make-installer-usb.command \
	         collect-all-logs.command LAPTOPS/models.txt; do
		[ -e "$TOP/$f" ] || continue
		cmp -s "$TOP/$f" "$new/$f" || { echo "  The copy of $f does not match the package (the disk may be failing). Check it with Disk Utility and try again."; rm -rf "$new"; return 1; }
	done
	for app in "Install Acer EFI.app" "USB Installer Maker.app" "Collect Logs.app" "Apple Silicon/Install Acer EFI.app" \
	           "Apple Silicon/USB Installer Maker.app" "Apple Silicon/Collect Logs.app" "Legacy Software Update.app"; do
		case "$app" in *"Collect Logs.app") [ -n "$XPSPANE" ] && continue ;; esac
		f="$TOP/$app"; [ -d "$f" ] || f="$EX/$app"
		case "$app" in *"Collect Logs.app"|"Legacy Software Update.app") [ "$EFI5920G_APP_FLAVOUR" = debug ] && [ -d "$EX/Debug/$app" ] && f="$EX/Debug/$app" ;; esac
		[ -d "$f" ] || continue
		diff -rq "$f" "$new/$app" >/dev/null 2>&1 || { echo "  The copy of $app does not match the package (the disk may be failing). Check it with Disk Utility and try again."; rm -rf "$new"; return 1; }
	done
	mark_new "$new" && efi_inst_aside "$new" && swap_in "$SUP/EFI-Installer" "$new" || return 1
	old_copies
	# netfetch1a: modern HTTPS for scripts run from anywhere (the netfetch block also looks here)
	if [ -d "$SUP/EFI-Installer/net" ]; then rm -rf "$SUP/net" && cp -R "$SUP/EFI-Installer/net" "$SUP/net"; fi
	chown -R 0:0 "$SUP" 2>/dev/null; chmod -R go-w "$SUP" 2>/dev/null
	echo "  Copied to $SUP/EFI-Installer ($(du -sh "$SUP/EFI-Installer" 2>/dev/null | cut -f1)), every script and app checked."
	sup_sizes
}
if has support; then
	prog 30 "Copying Install Acer EFI, USB Installer Maker and the EFI trees to $([ -n "$TGT" ] && basename "$TGT" || echo "$this")…"
	step "Install Acer EFI + USB Installer Maker + log tools on $([ -n "$TGT" ] && basename "$TGT" || echo "this Mac")" support
	/bin/sh "$EX/Wallpapers/install-wallpapers.sh" check "$MODEL" "$MODEL_NAME" "$MACHINE_WHY" && \
		step "Acer wallpapers" /bin/sh "$EX/Wallpapers/install-wallpapers.sh" install "$R"
fi
# vtfull37 (on request; Tiger comes later): the app goes into every system from 10.5 with the extras. Extra Apps does the work: one that is in and current stays
vt_app() {
	local o v="${TGT:-/}"
	[ -n "$TGT" ] || ! ps -axww -o command= 2>/dev/null | grep -q '/VacuumTube[.]app/Contents/MacOS/' || { echo "  VacuumTube is open, so it was left as it is. Quit it and run Extras again to update it."; return 0; }
	o=$(/usr/bin/env EFI5920G_GUI=0 /bin/bash "$EX/install-extra-apps.command" --install vacuumtube --targets "$v" --no-live < /dev/null 2>&1)
	echo "$o" | grep '^  ' | grep -v '^  installer:'
	case "$o" in
	*"not enough free space"*) left_out "VacuumTube"; return 0 ;;
	*"  ok VacuumTube"*|*"already installed"*|*"  skipped on"*) return 0 ;;
	esac
	echo "$o" | grep '^  ' > /dev/null || echo "  $(echo "$o" | grep . | tail -1)"
	return 1
}
if { has support || has vacuumtube; } && [ $ROOT = 1 ] && [ -z "$FB$PLAN$NOARM_APP" ] && ! has userfix && [ "$MINOR" -ge 5 ] && [ -f "$EX/install-extra-apps.command" ]; then
	step "VacuumTube on $([ -n "$TGT" ] && basename "$TGT" || echo "$this")" vt_app
fi
if has login && [ -z "$NOARM_APP" ] && [ -z "$APP_BLOCKED" ] && [ -z "$XPSA" ] && ! has userfix; then   # mu1f: after support
	step "AspireSMC for every user account (and new ones)" mu_acer
fi
# acer-hib4: hibernate helper clean-up. 1530m/1530m-r installed a daemon that turned hibernation on; without its key the
# saved session is lost, so it is taken out of this system, the target and every other mounted system. Files are moved
# aside, never deleted. The code lives here, in the script that already runs as root: no separate root script is used.
HB_LBL=org.aspiresmc.hibernate-policy
HB_SUP="Library/Application Support/AspireSMC"
nohib_one() {     # nohib_one <volume root, "" = the running system>
	local v="$1" d f aside n pb pf k t
	for d in Library Library/LaunchDaemons Library/Preferences Library/Preferences/SystemConfiguration "Library/Application Support" "$HB_SUP"; do
		[ -L "$v/$d" ] && { echo "  FAILED: $v/$d is a link; left alone."; return 1; }
	done
	if [ -z "$v" ]; then
		f=$(head -n 1 "/Library/Preferences/org.aspiresmc.hibernate-state" 2>/dev/null)
		launchctl unload "/Library/LaunchDaemons/$HB_LBL.plist" >/dev/null 2>&1
		launchctl list 2>/dev/null | grep -q "$HB_LBL" && launchctl bootout "system/$HB_LBL" >/dev/null 2>&1
		[ -n "$f" ] && pmset schedule cancel wake "$f" >/dev/null 2>&1
		pmset -a hibernatemode 0 >/dev/null 2>&1 || echo "  Note: pmset could not set hibernatemode 0."
	fi
	mkdir -p "$v/$HB_SUP" || return 1
	aside="$v/$HB_SUP/removed-hibernate-$(date +%Y%m%d-%H%M%S)"; n=2
	while [ -e "$aside" ]; do aside="$v/$HB_SUP/removed-hibernate-$(date +%Y%m%d-%H%M%S)-$n"; n=$((n + 1)); done
	mkdir "$aside" || { echo "  FAILED: could not make $aside; nothing moved."; return 1; }
	for f in "Library/LaunchDaemons/$HB_LBL.plist" "$HB_SUP/acer-hibernate-policy.sh" "$HB_SUP/uninstall-hibernate-policy.sh" \
		Library/Preferences/org.aspiresmc.hibernate-state Library/Preferences/org.aspiresmc.hibernate-bootimage.txt \
		Library/Preferences/org.aspiresmc.hibernate-sleepimage.txt; do
		[ -e "$v/$f" ] || [ -L "$v/$f" ] || continue
		mv -f "$v/$f" "$aside/" || { echo "  FAILED: could not move $v/$f aside."; return 1; }
	done
	pb=/usr/libexec/PlistBuddy
	if [ -n "$v" ] && [ -x "$pb" ]; then      # another system: its saved sleep settings go back to plain sleep
		for pf in "$v"/Library/Preferences/SystemConfiguration/com.apple.PowerManagement.plist \
			"$v"/Library/Preferences/com.apple.PowerManagement*.plist; do
			[ -f "$pf" ] && [ ! -L "$pf" ] || continue
			for k in ":Custom Profile:AC Power" ":Custom Profile:Battery Power" ":AC Power" ":Battery Power"; do
				t=$("$pb" -c "Print '$k:Hibernate Mode'" "$pf" 2>/dev/null) || continue
				[ "$t" = 0 ] || "$pb" -c "Set '$k:Hibernate Mode' 0" "$pf" || echo "  Note: $pf: Hibernate Mode is still $t."
			done
		done
	fi
	echo "  Hibernate helper taken out of ${v:-this system}; plain sleep is back. Old files kept in $aside."
}
nohib_all() {
	local v rc=0
	[ -e "/Library/LaunchDaemons/$HB_LBL.plist" ] && { nohib_one "" || rc=1; }
	for v in "$R" /Volumes/*; do
		[ -n "$v" ] && [ "$v" != / ] && [ ! -L "$v" ] && [ -e "$v/Library/LaunchDaemons/$HB_LBL.plist" ] || continue
		nohib_one "${v%/}" || rc=1
	done
	return $rc
}
nohib_any() {
	local v
	for v in "" "$R" /Volumes/*; do [ -e "$v/Library/LaunchDaemons/$HB_LBL.plist" ] && return 0; done
	return 1
}
if [ $ROOT = 1 ] && nohib_any; then step "Hibernate helper from the 17 December zips: taking it out" nohib_all; fi
# nvweb-1: this system's matching NVIDIA Web Driver package (<= 64 MB) and the on/off switch into its support folder
# (nvgain: only for a Maxwell or Pascal card; otherwise NVWEB:stage=none:no_gain, and an older zip's package goes)
[ $ROOT = 1 ] && [ -x "$EX/nvidia-webdriver/nvidia-webdriver.command" ] && \
	step "NVIDIA Web Driver for $([ -n "$TGT" ] && basename "$TGT" || echo "this Mac"): only where the graphics card needs it" \
		/bin/bash "$EX/nvidia-webdriver/nvidia-webdriver.command" stage "${TGT:-/}"

# 1529v (log pass O1): the webcam agent is for the 5920G family's Crystal Eye (064e:a101/a103) only. One left by an older
# run on another machine goes, for every user it was set up for (iMac12,1, 24 Nov: it re-negotiated the FaceTime HD
# camera 05ac:850b every 2 s). On another system's volume or at start-up only the file goes (nothing to unload).
UVCAG=Library/LaunchAgents/com.aspire5920g.uvc-autokick.plist
webcam_agent_remove() {
	[ -f "$H/$UVCAG" ] || return 0
	if [ -z "$TGT" ] && [ -z "$FB" ]; then asuser /bin/sh "$EX/webcam/install-webcam-autokick.command" remove
	else rm -f "$H/$UVCAG" && echo "  Removed $H/$UVCAG."; fi
	[ ! -f "$H/$UVCAG" ]
}
if [ "$MACHINE" != acer ]; then
	wa=""
	if [ -n "$TGT" ]; then for u in $TUSERS; do [ -f "$R/Users/$u/$UVCAG" ] && wa=1; done
	else [ -f "$H/$UVCAG" ] && wa=1; fi
	[ -n "$wa" ] && step "Webcam agent removed (it is for the 5920G family's Crystal Eye webcam only)" each_user webcam_agent_remove
fi

# ---- 2.9.7: a real Mac keeps its own power and system settings; the laptop fixes are for the laptops these EFIs start
if [ "$MACHINE" = mac ]; then
	has sleep && skip "Sleep / wake settings and the NVRAM hook (a real Mac: its own settings stay)"
	has fixes && skip "Laptop fixes (a real Mac: they are for the laptops these EFIs start)"
	WANT=$(echo " $WANT " | sed -e 's/ sleep / /' -e 's/ fixes / /' -e 's/ userfix / /')   # 1529v3: userfix too (Bluetooth Setup Assistant, SSD)
fi

# hpx1: the HP EliteBook x360 1030 G4 keeps its own power settings (LaptopSMC drives fans, power and tablet mode)
if [ -n "${HPX360:-}" ] && has sleep; then
	skip "Sleep / wake settings (HP EliteBook x360 1030 G4: LaptopSMC and its firmware handle power)"
	WANT=$(echo " $WANT " | sed -e 's/ sleep / /')
fi

# hpx2 (16 Dec): the x360's ALC285 headset jack (mic bias, headset type, buttons) needs the combo jack helper
[ -n "${HPX360:-}" ] && [ -d "$EX/combojack" ] && step "Headphone jack helper (org.acer5920g.combojack)" hpx_combojack

# tvt3 (23 Dec): TV Tuner.app where the tuner it drives is on USB (Aspire 8730G); where it isn't, a left-over login item goes
if { has app || has tv; } && [ -z "$FB" ] && [ -f "$EX/tv-tuner/tv-tuner-step.sh" ]; then
	. "$EX/tv-tuner/tv-tuner-step.sh"
	if tv_wanted; then step "TV Tuner (this laptop's built-in TV tuner)" tv_tuner
	elif tv_leftover; then step "Old TV Tuner login item removed" tv_remove; fi
elif { has app || has tv; } && [ -z "$FB" ]; then
	case "$MODEL" in (a8730g|a8730g-*) skip "TV Tuner (Extras/tv-tuner is missing: open the disk image again and try again)" ;; esac
fi

# ---- 2.8: on another system, sleep and the fixes run at its next start (they need that system running)
# deploy1 (24 Dec, the owner: one run has to deploy to every installed system): the other system says by itself, once per
# user, when its part is done and needs one more restart, or which parts did not finish
setup_note() {
	local P="$R/Library/LaunchAgents/org.acer5920g.setupnote.plist"
	mkdir -p "$R/Library/LaunchAgents" || return 1
	cat > "$SUP/setup-note.sh" <<'SNEOF'
#!/bin/sh
# Acer 5920G extras: tells the person who logs in how the setup prepared from another system went (once)
N="/Library/Application Support/Acer5920G/setup-note.txt"; S="$HOME/Library/Preferences/org.acer5920g.setupnote.txt"
A="/Library/Application Support/Acer5920G/setup-window/Acer Setup.app/Contents/MacOS/AcerSetup"
# window1; setup4 (25 Dec): on 10.5 the kernel picks the app's x86_64 part on a 64-bit CPU, and that part needs 10.6
# ("dyld: unknown required load command 0x80000022"): start the i386 part there. A window that dies opens again and picks
# the progress up, 5 times at most; closed or ended on purpose it stays closed
B=""; case "$(uname -r)" in 9.*) B="/usr/bin/arch -i386" ;; esac
n=0
while [ -x "$A" ] && [ $n -lt 5 ]; do
	$B "$A"; case $? in 0|137|143) exit 0 ;; esac      # 137, 143: Force Quit, log out
	n=$((n + 1)); sleep 3
done
i=0; q=0      # 30 minutes at most: the setup, then the kernel cache rebuild. Nothing running and no note for a minute: nothing to say
while [ $i -lt 180 ]; do
	if ps -axww -o command 2>/dev/null | grep -q -e '[f]irstboot/run.sh' -e '[k]cheal/kcheal.sh'; then q=0
	else [ -f "$N" ] && break; q=$((q + 1)); [ $q -gt 6 ] && exit 0; fi
	sleep 10; i=$((i + 1))
done
[ -f "$N" ] && ! cmp -s "$N" "$S" || exit 0
cp "$N" "$S" 2>/dev/null
t=$(tail -n +2 "$N")
e=$(osascript -e 'on run argv' -e 'display dialog (item 1 of argv) with title "Acer Setup" buttons {"OK"} default button 1 with icon note' -e 'end run' "$t" 2>&1) && exit 0
case "$e" in *-1713*) osascript -e 'on run argv' -e 'tell application "Finder"' -e 'activate' -e 'display dialog (item 1 of argv) buttons {"OK"} default button 1 with icon note' -e 'end tell' -e 'end run' "$t" >/dev/null 2>&1 ;; esac
exit 0
SNEOF
	cat > "$P" <<'SPEOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.setupnote</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>/Library/Application Support/Acer5920G/setup-note.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
</dict>
</plist>
SPEOF
	chown 0:0 "$P" "$SUP/setup-note.sh" && chmod 644 "$P" && chmod 755 "$SUP/setup-note.sh" && plutil -lint "$P" >/dev/null 2>&1 ||
		{ echo "  The note for the next login was not set up: its file could not be written (is the disk full?). Free some space and try again."; return 1; }
}
# window1 (24 Dec, on request): Acer Setup.app
# on the other system reads setup-window/progress.txt; the staged run and the kernel cache job write it
setup_window() {
	local w="$SUP/setup-window" a="Acer Setup.app"
	rm -rf "$w"; mkdir -p "$w" || return 1
	printf '%s\n' "$DONE" | sed -n -e 's/^  skipped \(.*(little room on this disk)\)$/M \1/p' -e 's/^  skipped \(.*(missing from Extras: .*)\)$/M \1/p' > "$w/left.txt"
	if [ -f "$EX/$a/Contents/Info.plist" ]; then
		place "$EX/$a" "$w/$a" || { rm -rf "$w/$a"; return 1; }
	else echo "  $a is not in Extras: that system shows a message at login instead of the progress window."; fi
	cat > "$w/watch.sh" <<'WAEOF'
# window2: what else runs at this start: the Extra Apps queued for this system, and the late driver loader. Sourced by run.sh and kcheal.sh; Q = progress.txt.
# The Extra Apps job (org.acer5920g.extraapps-pending) is read from outside: its folders, its "tries" files and its log.
XQ="/Library/Application Support/Acer5920G/ExtraApps/pending"
xa_on() { ps -axww -o command 2>/dev/null | grep -q '[i]nstall-extra-apps start-up job'; }
xa_id() { echo "xa-$(basename "$1" | tr -cd 'A-Za-z0-9._-' | cut -c1-20)"; }
xa_name() { head -n 1 "$1/name" 2>/dev/null; }
xa_t() {         # a new state; a fault also goes under "Didn't finish"
	[ "$(sed -n "s/^T $1 //p" "$Q" | tail -n 1)" = "$2" ] && return 0
	echo "T $1 $2" >> "$Q"
	case "$2" in fail*) sed -n "s/^N $1 /F /p" "$Q" | head -n 1 > "$W/f.txt"; cat "$W/f.txt" >> "$Q"; rm -f "$W/f.txt" ;; esac
}
xa_list() {      # one piece each, before anything runs
	[ -f /Library/LaunchDaemons/org.acer5920g.extraapps-pending.plist ] || return 0
	for d in "$XQ"/*; do
		[ -f "$d/item" ] && [ ! -L "$d" ] || continue
		n=$(xa_name "$d"); echo "N $(xa_id "$d") ${n:-$(basename "$d")}"; cat "$d/tries" 2>/dev/null > "$W/$(xa_id "$d").was"
	done
}
xa_watch() {     # until that job is over (90 minutes at most: it goes on by itself then)
	t=0; q=0
	while grep -q '^N xa-' "$Q"; do
		left=""
		for i in $(sed -n 's/^N \(xa-[^ ]*\) .*/\1/p' "$Q"); do
			case "$(sed -n "s/^T $i //p" "$Q" | tail -n 1)" in ok*|fail*|skip*) continue ;; esac
			d=""; for x in "$XQ"/*; do [ -f "$x/item" ] && [ "$(xa_id "$x")" = "$i" ] && d=$x; done
			if [ -n "$d" ]; then
				left="$left $i"; cat "$d/tries" 2>/dev/null | cmp -s - "$W/$i.was" || xa_t $i work
			else             # its folder goes when it is in, was refused, or did not go in three times
				n=$(sed -n "s/^N $i //p" "$Q" | head -n 1); r=""
				for l in /Library/Logs/Acer5920G/install-extra-apps.log /private/var/log/install-extra-apps.log; do
					[ -z "$r" ] && [ -f "$l" ] && r=$(awk -v n="$n" '
						index($0, "start-up install of " n " (try ") { on = 1; r = "fail"; next }
						index($0, "refused " n ": ") { on = 0; r = "refused"; next }
						index($0, "start-up install of ") || index($0, ": refused ") { on = 0 }
						on && /install was successful|upgrade was successful/ { r = "ok" }
						END { print r }' "$l")
				done
				case "$r" in ok) xa_t $i ok ;; refused) xa_t $i "fail its files were changed since they were prepared, so it was not installed. Add it again in Extra Apps" ;;
				*) xa_t $i "fail its installer reported a fault. Add it again in Extra Apps" ;; esac
			fi
		done
		[ -n "$left" ] || break
		if xa_on; then q=0; else q=$((q + 3)); fi
		if [ $q -ge 60 ]; then for i in $left; do xa_t $i "skip it is tried again at the next start"; done; break; fi
		[ $t -ge 5400 ] && { for i in $left; do xa_t $i "skip it is still being installed and goes on without this window"; done; break; }
		sleep 3; t=$((t + 3))
	done
}
others() {       # wait for both
	xa_watch; t=0
	while [ $t -lt 900 ] && ps -axww -o command 2>/dev/null | grep -q '[f]amilyload/familyload.sh'; do sleep 3; t=$((t + 3)); done
}
WAEOF
	chown -R 0:0 "$w" && chmod -R u+rwX,go+rX,go-w "$w" || return 1
	# 10.4 has no all-users LaunchAgents: loginwindow's list
	[ "$MINOR" -gt 4 ] || [ ! -d "$w/$a" ] || { local APPIN="/Library/Application Support/Acer5920G/setup-window/$a"; mu_tiger; }
}
stage_firstboot() {
	local fbd="$SUP/firstboot" words="" f
	has sleep && words="sleep"
	has fixes && words="$words${words:+ }fixes"
	rm -rf "$fbd" && mkdir -p "$fbd/Extras" || return 1
	rm -f "$SUP/firstboot-runs" "$SUP/setup-note.txt"      # deploy1: a new install gets both tries again
	for f in install-acer-extras.command machine-kind.sh setup-sleep.command emulated-nvram install-acer-wifi-sync.command acer-wifi-sync.py \
	         org.acer5920g.wifisync.plist install-launch-keys.command webcam color-profiles display-name \
	         install-voodoohda-prefpane.command VoodooHDA.prefPane \
	         Acer5920G-LionAudioAnchor.kext install-lion-audio-anchor.command retire-kqueue-kext.sh sd-flavour.sh gpuclk hib6; do   # 1529v3: Lion's first-start sound step
		[ -e "$EX/$f" ] || { echo "  $f is not in Extras, so that part cannot be set up at the next start."
			skip "$f on $(basename "$TGT") (missing from Extras: open the disk image again and try again)"; continue; }   # logs1222i, deploy1
		{ cp -R "$EX/$f" "$fbd/Extras/" || { echo "  $f was not copied (is the disk full?). Free some space and try again."; return 1; }; }
	done
	if [ "$MINOR" -ge 6 ] && [ "$MINOR" -le 9 ] && [ -d "$EX/systemtls" ]; then   # systemtls-1
		cp -R "$EX/systemtls" "$fbd/Extras/" || { echo "  systemtls was not copied (is the disk full?). Free some space and try again."; return 1; }
	fi
	case "$MINOR" in (4) f=ACPIBacklight-Tiger-Late.kext ;; (5) f=ACPIBacklight-Leopard-Late.kext ;; (*) f="" ;; esac      # leo-backlight-1, tiger-backlight-1
	if [ -n "$f" ] && [ -d "$EX/$f" ]; then
		cp -R "$EX/$f" "$fbd/Extras/" || { echo "  $f was not copied (is the disk full?). Free some space and try again."; return 1; }
	fi
	# 1529p: the drivers family_loader keeps for 10.7 - 10.11 (it looks in Extras/../EFI/OC/Kexts and ../MOUNTAINLION-ELCAPITAN)
	for t in EFI MOUNTAINLION-ELCAPITAN/EFI; do
		for f in BCM5722D-5920G ACPIBacklight VoodooHDA-5920G VoodooHDA-CategoryHolder \
		         VoodooHDA-Generic AtherosL1eEthernet-x64 RealtekR1000SL AppleYukon2-88E8071; do   # 1529v O9: other models'
			[ -d "$EX/../$t/OC/Kexts/$f.kext" ] || continue
			mkdir -p "$fbd/$t/OC/Kexts" && cp -R "$EX/../$t/OC/Kexts/$f.kext" "$fbd/$t/OC/Kexts/" || { echo "  $f.kext was not copied (is the disk full?). Free some space and try again."; return 1; }
		done
	done
	# logs1222i: and every other driver family_loader can pick from the installed config (same rule as fam_kexts), such as
	# VoodooHDA-8730G: a fixed list left those out without a word
	for t in EFI MOUNTAINLION-ELCAPITAN/EFI; do
		[ "$MINOR" -ge 7 ] && [ "$MINOR" -le 11 ] || break
		[ -d "$EX/../$t/OC/Kexts" ] || continue
		mkdir -p "$fbd/$t/OC/Kexts" && ls "$EX/../$t/OC/Kexts" > "$fbd/$t/OC/Kexts/package-kexts.txt" || return 1   # for fam_kexts
		for f in "$EX/../$t/OC/Kexts"/*.kext; do
			[ -f "$f/Contents/Info.plist" ] && [ ! -d "$fbd/$t/OC/Kexts/$(basename "$f")" ] || continue
			grep -q -F as.vit9696.Lilu "$f/Contents/Info.plist" && continue
			grep -q -E 'com\.apple\.iokit\.(IOAudioFamily|IONetworkingFamily|IOGraphicsFamily)' "$f/Contents/Info.plist" || continue
			mkdir -p "$fbd/$t/OC/Kexts" && cp -R "$f" "$fbd/$t/OC/Kexts/" || { echo "  $(basename "$f") was not copied (is the disk full?). Free some space and try again."; return 1; }
		done
	done
	# 1530 (deep pass A7): every system starts from the same EFI partition, so its installed config is this one's. Without
	# it the staged run on 10.7 - 10.11 found "no installed config to read" and fell back to the 5920G driver list.
	h="/Library/Application Support/Acer5920G/installed-config.plist"
	[ -f "$h" ] && [ "$h" != "$SUP/installed-config.plist" ] && cp "$h" "$SUP/installed-config.plist" 2>/dev/null
	find "$fbd" \( -name '._*' -o -name .DS_Store -o -name __pycache__ \) -exec rm -rf {} \; 2>/dev/null
	cat > "$fbd/run.sh" <<FBEOF
#!/bin/sh
# Acer 5920G extras staged by Install Acer EFI from another system: run once at this system's next start, then removed
L=/Library/Logs/Acer5920G
mkdir -p "\$L"
O="\$L/extras-at-start-\$(date +%Y%m%d-%H%M%S).txt"
rc=0
FBEOF
	[ -n "$TUSERS" ] || cat >> "$fbd/run.sh" <<'FBEOF'
# nouser1: nobody had made a user on this system when this was prepared. Until there is one, every start leaves the job as it is.
US=""
for h in /Users/*; do
	case "${h##*/}" in (Shared|Guest|.*|*' '*) continue ;; esac
	[ -d "$h/Library" ] && US="$US ${h##*/}"
done
[ -n "$US" ] || exit 0
FBEOF
	cat >> "$fbd/run.sh" <<FBEOF
W="/Library/Application Support/Acer5920G/setup-window"; Q=""
if [ -d "\$W" ] && [ ! -L "\$W" ] && [ "\$(stat -f %u "\$W")" = 0 ]; then      # window1
	Q="\$W/progress.txt"; rm -f "\$W/end.txt" "\$Q.new"
	{ echo "S \$(date +%Y%m%d%H%M%S)-\$\$"; echo "W \$\$"; echo "P 0 Starting the setup…"; cat "\$W/left.txt"; } > "\$Q.new" 2>/dev/null; chmod 644 "\$Q.new"; mv -f "\$Q.new" "\$Q"
fi
others() { :; }; xa_list() { :; }; xa_watch() { :; }; [ -n "\$Q" ] && [ -f "\$W/watch.sh" ] && . "\$W/watch.sh"      # window2
FBEOF
	# 1529u: the first user gets the whole staged run, every other user of that system its own per-user fixes (launch keys,
	# webcam agent, colour profiles: "userfix")
	# window2: first every line with EFI5920G_PLAN=1 (names only, nothing runs), then the cache job and the queued apps, then the work
	local pl pre suf
	for pl in 1 ""; do
	pre=""; suf='>> "$O" 2>&1 || rc=1'; [ -z "$pl" ] || { pre='[ -z "$Q" ] || { '; suf='> /dev/null 2>&1; }'; }
	w="$words"
	[ -n "$TUSERS" ] || { printf 'w="%s"\nfor u in $US; do\n[ -n "$w" ] || break\n' "$w" >> "$fbd/run.sh"; w='$w'; }      # nouser1: that system finds its users itself
	for u in ${TUSERS:-'$u'}; do
		[ -n "$w" ] || break
		printf '%s\n' "${pre}cd \"/Library/Application Support/Acer5920G/firstboot/Extras\" && /usr/bin/env EFI5920G_FIRSTBOOT=1 EFI5920G_PLAN=$pl EFI5920G_LOG=\"\$O\" EFI5920G_PROGRESS=\"\$Q\" EFI5920G_EXTRAS=\"$w\" EFI5920G_USER=\"$u\" EFI5920G_HOME=\"/Users/$u\" EFI5920G_MACHINE=\"$MACHINE\" EFI5920G_MODEL=\"$MODEL\" EFI5920G_EMUNVRAM=\"$EMUNVRAM\" /bin/bash ./install-acer-extras.command $suf" >> "$fbd/run.sh"
		w=""; has fixes && w=userfix
	done
	[ -n "$TUSERS" ] || printf 'w="%s"\ndone\n' "$w" >> "$fbd/run.sh"
	[ -z "$pl" ] || cat >> "$fbd/run.sh" <<'FBEOF'
XW=""
if [ -n "$Q" ]; then
	[ -f /Library/LaunchDaemons/org.acer5920g.kcheal.plist ] && echo "N kc Kernel cache rebuilt by this system" >> "$Q"
	xa_list >> "$Q"; xa_watch & XW=$!
fi
FBEOF
	done
	# 1529ab (audit): removed after a run that worked; a failed one is tried once more at the next start, then removed
	cat >> "$fbd/run.sh" <<'FBEOF'
F="/Library/Application Support/Acer5920G/firstboot"; n=$(cat "$F/../firstboot-runs" 2>/dev/null); case "$n" in ''|*[!0-9]*) n=0 ;; esac
n=$((n + 1)); N="$F/../setup-note.txt"
rm -f "$N"      # the last try's note is out of date from here
# deploy1: what the person sees at the next login (setup-note.sh); the first line only tells one note from another
bad=$(sed -n -e 's/^  failed  /- /p' -e 's/^  not installed  /- /p' "$O" | sort -u)
[ $rc = 0 ] || [ -n "$bad" ] || bad="- The setup stopped before its end"
again=""; [ -f /Library/LaunchDaemons/org.acer5920g.kcheal.plist ] && again=1
{
	echo "$(date +%Y%m%d%H%M%S) $n"
	if [ $rc != 0 ]; then
		echo "These parts of the setup did not finish on this system:"; echo "$bad"; echo
		if [ $n -ge 2 ]; then echo "Open Install Acer EFI on this system and choose Extras to try again. The details are in $O."
		else echo "They are tried once more when you restart. The details are in $O."; fi
	elif [ -n "$again" ]; then echo "The setup you started from another system is finished here. Restart once more, so that every driver is used."; fi
} > "$N.new"
if [ -n "$Q" ]; then       # window1: how it ended, and what this system needs next
	# window2: pieces that never got a result: not needed here after all, or the script stopped before them
	x="skip not needed on this system"; case "$bad" in *"The setup stopped before its end"*) x="skip the setup stopped before it" ;; esac
	awk -v x="$x" '$1 == "N" && $2 ~ /^s[0-9]+$/ { k[++c] = $2 } $1 == "T" { t[$2] = $3 }
		END { for (i = 1; i <= c; i++) if (!(k[i] in t)) print "T " k[i] " " x; else if (t[k[i]] == "work") print "T " k[i] " fail it stopped before its end" }' "$Q" > "$W/rest.txt"
	cat "$W/rest.txt" >> "$Q"
	if [ -z "$again" ] && grep -q '^N kc ' "$Q" && ! grep -q '^T kc \(ok\|fail\)' "$Q"; then      # that job was over at once
		if tail -n 1 /Library/Logs/Acer5920G/kcheal.log | grep -q ' OK'; then echo "T kc ok"; else echo "T kc fail the details are in /Library/Logs/Acer5920G/kcheal.log"; fi >> "$Q"
	fi
	d="The setup you started from another system is finished here."
	u=$(stat -f %Su /dev/console 2>/dev/null)
	if [ $rc != 0 ]; then
		# the same names as in the list, so that a window with the list says each once
		f=$(awk '$1 == "N" { i = $2; sub(/^N [^ ]* /, ""); n[i] = $0; k[++c] = i } $1 == "T" { t[$2] = $3 }
			END { for (i = 1; i <= c; i++) if (t[k[i]] == "fail" && k[i] ~ /^s/) print "F " n[k[i]] }' "$Q")
		[ -n "$f" ] || f=$(echo "$bad" | sed -n 's/^- /F /p')
		echo "$f" >> "$Q"
		if [ $n -lt 2 ]; then e="E restart Some parts of the setup did not finish on this system. They are tried once more when you restart."
		elif [ -n "$again" ]; then e="E restart Some parts of the setup did not finish on this system. Restart, so that every driver is used, then open Install Acer EFI here and choose Extras to try them again. The details are in $O."
		else e="E close Some parts of the setup did not finish on this system. Open Install Acer EFI here and choose Extras to try them again. The details are in $O."; fi
	elif [ -n "$again" ]; then e="E restart $d Restart once more, so that every driver is used."
	elif [ -n "$u" ] && [ "$u" != root ]; then e="E logout $d Log out and in again, so that all of it is used."
	else e="E close $d Nothing else is needed."; fi
	if [ -n "$again" ]; then echo "$e" > "$W/end.txt"; echo "P 70 Waiting for the kernel cache…" >> "$Q"; fi      # kcheal.sh writes the end
fi
[ "$(wc -l < "$N.new")" -gt 1 ] && chmod 644 "$N.new" && mv -f "$N.new" "$N"
rm -f "$N.new"
if [ $rc = 0 ] || [ $n -ge 2 ]; then
	echo "staged run $n: $([ $rc = 0 ] && echo all steps worked || echo some steps failed, not tried again)" >> "$O"
	rm -f "$F/../firstboot-runs"; rm -rf "$F"
	# the next start only clears up: the note, its login job and this job
	mkdir -p "$F" && cat > "$F/run.sh" <<'CLEOF'
#!/bin/sh
S="/Library/Application Support/Acer5920G"
rm -f "$S/setup-note.txt" "$S/setup-window/progress.txt" "$S/setup-window/end.txt" "$S/setup-window/left.txt"
[ -f /Library/LaunchDaemons/org.acer5920g.kcheal.plist ] && exit 0      # window1: it may need one more rebuild, with its window
P=/Library/Preferences/loginwindow.plist      # 10.4: the window's login item goes, the others stay
if [ -f "$P" ] && [ ! -L "$P" ] && defaults read /Library/Preferences/loginwindow AutoLaunchedApplicationDictionary 2>/dev/null | grep -q 'setup-window/Acer Setup.app'; then
	cp "$P" "$P.acer" && plutil -convert xml1 "$P.acer" && awk '
		/^[ \t]*<dict>[ \t]*$/ { printf "%s", b; b = $0 "\n"; next }
		b != "" { b = b $0 "\n"; if ($0 ~ /^[ \t]*<\/dict>/) { if (b !~ /setup-window\/Acer Setup\.app/) printf "%s", b; b = "" } ; next }
		{ print } END { printf "%s", b }' "$P.acer" > "$P.new" && plutil -lint "$P.new" >/dev/null 2>&1 && chmod 644 "$P.new" && mv -f "$P.new" "$P"
	rm -f "$P.acer" "$P.new"
fi
rm -rf "$S/setup-window"
rm -f "$S/setup-note.txt" "$S/setup-note.sh" /Library/LaunchAgents/org.acer5920g.setupnote.plist /Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist
rm -rf "$S/firstboot"
CLEOF
	[ -f "$F/run.sh" ] || rm -f /Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist
else
	echo $n > "$F/../firstboot-runs"; echo "staged run $n: some steps failed; tried once more at the next start" >> "$O"
fi
# window2: the end, last of all: after the queued apps too. With a cache job that job does both
[ -z "$XW" ] || kill $XW 2>/dev/null
if [ -n "$Q" ] && [ -z "$again" ]; then
	grep -q '^N xa-' "$Q" && ! grep -q '^P 95 ' "$Q" && echo "P 95 Waiting for the extra apps…" >> "$Q"
	others; echo "$e" >> "$Q"
fi
exit 0
FBEOF
	setup_note && setup_window || return 1
	mkdir -p "$R/Library/LaunchDaemons"
	cat > "$R/Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.extras-firstboot</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>/Library/Application Support/Acer5920G/firstboot/run.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
</dict>
</plist>
PL
	chown -R 0:0 "$fbd" "$R/Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist" || { echo "  The start-up job was not set up: it could not be given to root, and launchd would refuse it. Check the volume with Disk Utility and try again."; return 1; }
	chmod -R u+rwX,go+rX,go-w "$fbd"; chmod 755 "$fbd/run.sh" "$fbd/Extras/"*.command 2>/dev/null
	chmod 644 "$R/Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist"
	plutil -lint "$R/Library/LaunchDaemons/org.acer5920g.extras-firstboot.plist" >/dev/null 2>&1 || { echo "  The start-up job was not set up: its file does not read back (the disk may be failing). Try again."; return 1; }
	if [ -n "$TUSERS" ]; then echo "  Prepared ($words, for $TUSERS): it runs once at the next start of $(basename "$TGT") and then removes itself."
	else echo "  Prepared ($words): it runs once, at the first start of $(basename "$TGT") that finds a user there, and then removes itself."; fi
	echo "  Its log will be /Library/Logs/Acer5920G/extras-at-start-<date>.txt on that system."
}
# 1529ab (on request): kc_heal_stage puts a one-shot start-up job on another
# installed 10.5 - 10.11 system. At that system's next start it rebuilds its kernel caches with its OWN kextcache / kextd,
# after the sound / network / graphics families are loaded; at the start after that it checks that OpenCore linked the
# drivers that need those families (proof that the families were in the cache), rebuilds once more if not, and removes
# itself. Nothing runs from here on that system's extension folders (the host's kextd would rebuild its cache at once,
# with the host's kextcache: 4 Dec, 10.9.5 wrote Lion's and Mountain Lion's). No power assertion: idle sleep still
# works (the job carries on after a wake). Log: /Library/Logs/Acer5920G/kcheal.log and /var/log/install.log there.
kc_heal_stage() {
	local D="$R/Library/Application Support/Acer5920G/kcheal" P="$R/Library/LaunchDaemons/org.acer5920g.kcheal.plist"
	local L k s f id ids="" left=""
	[ "$MINOR" -ge 5 ] && [ "$MINOR" -le 11 ] || { echo "  10.$MINOR needs no kernel cache job."; return 0; }
	set --          # the package's kext folders (the path has spaces: kept as arguments)
	for s in EFI MOUNTAINLION-ELCAPITAN/EFI LEOPARD/EFI SIERRA-TAHOE/EFI; do [ -d "$EX/../$s/OC/Kexts" ] && set -- "$@" "$EX/../$s/OC/Kexts"; done
	if ! L=$(fam_kexts "$@"); then
		# h3 (24 Dec): the fixed list is the 5920G's; another known model without a readable config gets none of its drivers
		L=""; case "$MODEL" in ''|a5920*) [ "$MINOR" -ge 7 ] && L="BCM5722D-5920G ACPIBacklight"; [ "$MINOR" = 7 ] && L="$L VoodooHDA-5920G" ;; esac
	fi
	for k in $L; do
		f=""; for s in "$@"; do [ -f "$s/$k.kext/Contents/Info.plist" ] && { f="$s/$k.kext/Contents/Info.plist"; break; }; done
		# logs1222b (Leopard 10 - 18 Dec: two rebuilds after every install, then FAILED): IOGraphicsFamily is not in the
		# Extensions.mkext that 10.5 writes, so a driver that needs it (ACPIBacklight-Leopard) cannot link; not waited for.
		[ "$MINOR" = 5 ] && [ -n "$f" ] && grep -q -F com.apple.iokit.IOGraphicsFamily "$f" && { left="$left $k"; continue; }
		[ -n "$f" ] && id=$(/usr/libexec/PlistBuddy -c "Print :CFBundleIdentifier" "$f" 2>/dev/null) && ids="$ids $id"
	done
	ids="${ids# }"
	# 1530 (deep pass A4): a new install on another system re-staged this job and reset its count, so Leopard and Mountain
	# Lion did "rebuild 1" twice on 10 Dec and never reached the check. Same driver list: the count is kept.
	s=""; grep -q -x -F "IDS=\"$ids\"" "$D/kcheal.sh" 2>/dev/null && s=$(cat "$D/runs" 2>/dev/null)
	# 1530 (log pass C, El Capitan 10 Dec 09:13): the 08:53 install re-staged a job that had already finished, and its
	# fresh rebuild held the next restart. Not staged again when that system's last line is the OK for this driver list
	# and nothing in its extension folders is newer than that line.
	f="$R/Library/Logs/Acer5920G/kcheal.log"
	if [ ! -f "$P" ] && [ -f "$f" ] && tail -n 1 "$f" | grep -q -F "OpenCore linked: ${ids:-(no family driver on 10.$MINOR)}. Job removed." &&
	   [ -z "$(find "$R/System/Library/Extensions" "$R/Library/Extensions" -mindepth 1 -maxdepth 1 -newer "$f" 2>/dev/null | head -n 1)" ]; then
		echo "  10.$MINOR already rebuilt and checked its kernel cache, and no driver changed since: nothing to do."; return 0
	fi
	rm -rf "$D"; mkdir -p "$D" "$R/Library/LaunchDaemons" || return 1
	[ -n "$s" ] && echo "$s" > "$D/runs"
	{ echo '#!/bin/sh'; echo "MN=$MINOR"; echo "IDS=\"$ids\""; echo "LEFT=\"${left# }\""; } > "$D/kcheal.sh"
	cat >> "$D/kcheal.sh" <<'KHEOF'
# Acer 5920G: this system's kernel caches, rebuilt by this system (staged by Install Acer EFI from another one)
D="/Library/Application Support/Acer5920G/kcheal"; P=/Library/LaunchDaemons/org.acer5920g.kcheal.plist
LOG=/Library/Logs/Acer5920G/kcheal.log
mkdir -p /Library/Logs/Acer5920G
say() { m="$(date '+%Y-%m-%d %H:%M:%S') kcheal 10.$MN: $*"; echo "$m" >> "$LOG"; echo "$m" >> /var/log/install.log; logger -t Acer5920G-kcheal "$*" 2>/dev/null; }
gone() {
	rm -f "$P"; [ -s "$Q" ] && grep -q '^N kc ' "$Q" && ! grep -q '^E ' "$Q" && win "T kc $1"      # window2
	[ -s "$Q" ] && [ -f "$W/end.txt" ] && wend ""      # window1: the staged extras run left the end to this job
	rm -rf "$D"; exit 0
}
W="/Library/Application Support/Acer5920G/setup-window"; Q="$W/progress.txt"      # window1: Acer Setup.app's file
win() { [ -d "$W" ] && [ ! -L "$W" ] && [ ! -L "$Q" ] && [ "$(stat -f %u "$W")" = 0 ] && echo "$*" >> "$Q" && chmod 644 "$Q"; return 0; }
wend() {     # wend <line or ""> [end line]: the end, never before the staged extras run has written its own part
	w=0; while [ $w -lt 1800 ] && ps -axww -o command 2>/dev/null | grep -q '[f]irstboot/run.sh'; do sleep 5; w=$((w + 5)); done
	[ -s "$Q" ] && grep -q '^E ' "$Q" && return 0
	[ -n "$1" ] && win "$1"
	[ -z "$XW" ] || kill $XW 2>/dev/null
	others
	e="$2"; [ -n "$e" ] || e=$(cat "$W/end.txt" 2>/dev/null)
	win "${e:-E restart This system has rebuilt its kernel cache. Restart once more, so that every driver is used.}"
}
XW=""; others() { :; }; xa_watch() { :; }; [ -d "$W" ] && [ ! -L "$W" ] && [ "$(stat -f %u "$W")" = 0 ] && [ -f "$W/watch.sh" ] && . "$W/watch.sh"      # window2
# 1: what OpenCore linked at this start. This job starts before the late loader (familyload waits 15 s), so a driver
# listed here was linked from the cache, which means its family was in it.
miss=""
for id in $IDS; do /usr/sbin/kextstat 2>/dev/null | grep -q -F " $id (" || miss="$miss $id"; done
n=$(cat "$D/runs" 2>/dev/null); case "$n" in ''|*[!0-9]*) n=0 ;; esac
[ "$n" = 0 ] && [ -n "$LEFT" ] && say "left out on purpose: $LEFT (brightness driver; it needs IOGraphicsFamily, which the cache of 10.$MN does not hold)"
if [ "$n" -gt 0 ]; then
	[ -z "$miss" ] && { say "OK: the cache this system rebuilt has the families; OpenCore linked: ${IDS:-(no family driver on 10.$MN)}. Job removed."; gone ok; }
	late="familyload loads them late"; [ "$MN" -ge 7 ] || late="nothing loads them late on 10.$MN"
	[ "$n" -ge 2 ] && { say "FAILED: after 2 rebuilds OpenCore still did not link:$miss. Job removed; $late."; gone "fail two rebuilds did not take in every driver; the details are in $LOG"; }
	say "not linked at this start:$miss - rebuilding once more"
fi
# 2: settle, load the families, rebuild with this system's tools.
# 1530 (owner: restarts took very long): no fixed 60 s any more - the rebuild ran into the first restart (Lion 10 Dec
# 07:27:43 "/ is busy updating; waiting for lock", 51 s). 10 s, then only while kextd's own kextcache is still running
# (5 s steps, 60 s at most), so it is done early in the session.
sleep 10; w=10
while [ $w -lt 60 ] && ps -axco command 2>/dev/null | grep -q -x kextcache; do sleep 5; w=$((w + 5)); done
# kcheal-2: (5920G, 24 Dec: Lion 15:48:07 and 10.6.8 13:28:50, "/System/Library/Extensions has changed since starting; not
# saving cache file") the staged extras run starts at the same time as this job: wait for it, 180 s at most
w=0
while [ $w -lt 180 ] && ps -axww -o command 2>/dev/null | grep -q '[f]irstboot/run.sh'; do sleep 5; w=$((w + 5)); done
[ $w -gt 0 ] && say "waited $w s for the extras that run at this start"
for f in IOAudioFamily IONetworkingFamily IOGraphicsFamily; do
	/usr/sbin/kextstat 2>/dev/null | grep -q -F " com.apple.iokit.$f (" && continue
	/sbin/kextload "/System/Library/Extensions/$f.kext" >> "$LOG" 2>&1 || say "could not load $f"
done
for f in IOAudioFamily IONetworkingFamily IOGraphicsFamily; do
	/usr/sbin/kextstat 2>/dev/null | grep -q -F " com.apple.iokit.$f (" || say "$f is not loaded: the cache will not have it"
done
# 1530 (El Capitan 10 Dec: a restart sat on a grey screen): the rebuild never holds up a shutdown. Under 1 GB free it is
# skipped; kextcache runs as a background child with a 300 s watchdog; on TERM / INT / HUP (shutdown) the child is
# killed, the run is not counted, and the next start tries again. One line before and exactly one after the rebuild.
fr=$(df -k / 2>/dev/null | tail -n 1 | awk '{ print $4 }'); case "$fr" in ''|*[!0-9]*) fr=0 ;; esac
[ "$fr" -gt 0 ] && [ "$fr" -lt 1048576 ] && { say "skipped, only $((fr / 1024)) MB free on / (1 GB needed); tried again at the next start"      # window1: said once, not at every start
	[ -s "$Q" ] && win "T kc skip too little room on this disk" && wend "M Kernel cache: only $((fr / 1024)) MB is free on this disk, and it needs 1 GB" "E close The setup is not finished: this disk is too full to rebuild the kernel cache. Free some space, then restart."; exit 0; }
[ -s "$Q" ] || win "S $(date +%Y%m%d%H%M%S)-k$n"
win "W $$"; grep -q '^N kc ' "$Q" 2>/dev/null || win "N kc Kernel cache rebuilt by this system"
win "T kc work"; [ -s "$Q" ] && { xa_watch & XW=$!; }
win "I Rebuilding the kernel cache. This can take several minutes…"
touch "$D/stamp"; sleep 1                 # -nt compares whole seconds
n=$((n + 1)); echo $n > "$D/runs"
CH=""; WD=""; rm -f "$D/timedout" "$D/shutdown"
TMO=300; [ "$MN" -ge 10 ] && TMO=900     # 1530 (deep pass A2): a real El Capitan rebuild took about 285 s
stopped() {
	[ -n "$CH" ] && kill -TERM "$CH" 2>/dev/null; [ -n "$WD" ] && kill -TERM "$WD" 2>/dev/null
	echo $((n - 1)) > "$D/runs"           # not counted: this start did not get to finish it
	say "FAILED rc=143: rebuild $n stopped for shutdown, will retry next start"; exit 0
}
trap stopped TERM INT HUP
bg() {     # bg <command...>: run it as a child, at most 300 s; sets rc (124 = timed out)
	"$@" >> "$LOG" 2>&1 &
	CH=$!
	# 1530 (log pass C, El Capitan 10 Dec 09:13 - 09:17): a restart asks kextd for its lock before launchd stops any job,
	# so kextd waited for this kextcache ("'/' updating, delaying reboot") and the TERM trap never ran. Every 2 s: a
	# shutdown / reboot / halt process, or the console going back to root after a user had it (log out, restart from the
	# menu), stops kextcache at once, which frees kextd's lock; the run is not counted.
	( t=0; u=""
	  while kill -0 "$CH" 2>/dev/null; do
		o=$(stat -f %Su /dev/console 2>/dev/null); [ -n "$o" ] && [ "$o" != root ] && u=1
		x=""; [ $t -ge $TMO ] && x=timedout
		ps -axco command 2>/dev/null | grep -q -x -e shutdown -e reboot -e halt -e sessionlogoutd && x=shutdown
		[ -n "$u" ] && [ "$o" = root ] && x=shutdown
		[ -n "$x" ] && { touch "$D/$x"; kill -TERM "$CH" 2>/dev/null; sleep 5; kill -KILL "$CH" 2>/dev/null; exit 0; }
		sleep 2; t=$((t + 2))
	  done ) &
	WD=$!
	wait "$CH"; rc=$?
	kill -TERM "$WD" 2>/dev/null; WD=""; CH=""
	[ -f "$D/shutdown" ] && { echo $((n - 1)) > "$D/runs"; say "FAILED rc=143: rebuild $n stopped for a restart / log out, will retry next start"; exit 0; }
	[ -f "$D/timedout" ] && { rc=124; echo $((n - 1)) > "$D/runs"; say "kextcache did not finish in $TMO s and was stopped (not counted)"; }
	return 0
}
# kcheal-2: one rebuild; $1 = 2 is the second try (no touch: the cache is still older than the folder)
SLE=/System/Library/Extensions
sle() { stat -f '%m %c' "$SLE" 2>/dev/null; }     # its two times: contents, and owner / mode
build() {
rc=0
if [ "$MN" -le 5 ]; then
	# Leopard: its own kextd writes Extensions.mkext when the folder changes
	touch /System/Library/Extensions; i=0
	while [ $i -lt 60 ] && ! [ /System/Library/Extensions.mkext -nt "$D/stamp" ]; do sleep 5; i=$((i + 1)); done
	C=/System/Library/Extensions.mkext; [ $i -ge 60 ] && rc=124
elif [ "$MN" = 6 ]; then
	[ "$1" = 2 ] || touch /System/Library/Extensions
	bg /usr/sbin/kextcache -u /
	C=/System/Library/Caches/com.apple.kext.caches/Startup/kernelcache
	! [ -f "$C" ] && C=/System/Library/Caches/com.apple.kext.caches/Startup/Extensions.mkext
elif [ "$MN" -le 10 ]; then
	# 1530: 10.7 - 10.10 build the startup kernelcache directly (kext_tools 268 / 326 / 384: -system-prelinked-kernel writes
	# /S/L/Caches/com.apple.kext.caches/Startup/kernelcache from the system extension folders plus what is loaded, as -u
	# does with -local-root -all-loaded). No touch of S/L/E, so kextd does not start a second rebuild of its own.
	bg /usr/sbin/kextcache -system-prelinked-kernel
	C=/System/Library/Caches/com.apple.kext.caches/Startup/kernelcache
else
	# 10.11 (1530, log pass C: "-i /" took the cache as current after kc_stamp and wrote nothing, 10 Dec 09:46): the
	# prelinked kernel directly, then the other caches; kextcache is Apple's, so it may write them with SIP on.
	bg /usr/sbin/kextcache -system-prelinked-kernel
	[ "$rc" = 0 ] && bg /usr/sbin/kextcache -system-caches
	C=/System/Library/PrelinkedKernels/prelinkedkernel
fi
}
say "rebuild $n: rebuilding the kernel cache with this system's tools..."
l0=$(wc -l < "$LOG" 2>/dev/null | tr -d ' '); t0=$(sle); again=""
build 1
if ! { [ -f "$C" ] && [ "$C" -nt "$D/stamp" ]; } && tail -n +$((${l0:-0} + 1)) "$LOG" 2>/dev/null | grep -q 'has changed since starting'; then
	again=1
	say "rebuild $n was thrown away: $SLE changed during it (times before: $t0, now: $(sle)); last changed inside: $(ls -tc "$SLE" 2>/dev/null | head -n 3 | tr '\n' ' ')"
	# until its times stay the same for 20 s and no other rebuild (kextd's own) runs; 600 s at most
	w=0; q=0; t1=$(sle)
	while [ $w -lt 600 ] && [ $q -lt 20 ]; do
		sleep 5; w=$((w + 5)); q=$((q + 5)); t2=$(sle)
		[ "$t2" = "$t1" ] || q=0
		t1=$t2; ps -axco command 2>/dev/null | grep -q -x kextcache && q=0
	done
	if [ -f "$C" ] && [ "$C" -nt "$D/stamp" ]; then say "this system's own kextd rebuilt it meanwhile ($w s)"
	else say "rebuild $n: second try after $w s"; build 2; fi
fi
trap - TERM INT HUP
if [ -f "$C" ] && [ "$C" -nt "$D/stamp" ]; then
	a=""; [ "$MN" = 7 ] && [ -d /System/Library/Extensions/Acer5920G-LionAudioAnchor.kext ] && a=", with the audio anchor"
	say "OK $C $(stat -f '%Sm' -t '%Y-%m-%d %H:%M:%S' "$C" 2>/dev/null) (rebuild $n$a; checked at the next start)"
	win "T kc ok"; wend ""
else
	[ "$rc" = 0 ] && rc=1
	# kcheal-2: thrown away twice = not counted, or the next start would call the old cache "rebuilt"; 3 starts at most
	g=$(cat "$D/changed" 2>/dev/null); case "$g" in ''|*[!0-9]*) g=0 ;; esac
	[ -n "$again" ] && [ $g -lt 3 ] && { echo $((g + 1)) > "$D/changed"; echo $((n - 1)) > "$D/runs"; }
	say "FAILED rc=$rc: rebuild $n did not write $C (see $LOG); tried again at the next start"
	win "T kc fail tried again at the next start"
	wend "F Kernel cache rebuilt by this system" "E restart Some parts of the setup did not finish on this system. They are tried again when you restart."
fi
exit 0
KHEOF
	cat > "$P" <<PLEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.kcheal</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>/Library/Application Support/Acer5920G/kcheal/kcheal.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>Nice</key>
	<integer>10</integer>
</dict>
</plist>
PLEOF
	chown -R 0:0 "$D" "$P" || { echo "  The kernel cache job was not set up: it could not be given to root, and launchd would refuse it. Check the volume with Disk Utility and try again."; return 1; }
	chmod 755 "$D" "$D/kcheal.sh"; chmod 644 "$P"
	plutil -lint "$P" >/dev/null 2>&1 || { echo "  The kernel cache job was not set up: its file does not read back (the disk may be failing). Try again."; return 1; }
	/bin/sh -n "$D/kcheal.sh" || { echo "  The kernel cache job was not set up: its script did not pass the syntax check. Open the disk image again and try again."; return 1; }
	echo "  Prepared: at the next start of $(basename "$TGT") it rebuilds its own cache, checks${ids:+ that OpenCore links $ids} at the start after that, and then removes itself."

}
# leo-backlight-4 (on request): the brightness drivers up to 2.0.6 stop Leopard before the
# login. An installer that runs on another system takes them off that disk at once, whatever else was ticked; 2.0.7 is set up
# by the staged run. Only our own two paths on the chosen volume, never through a link.
leo_unstick() {
	local P="$R/Library/LaunchDaemons/org.acer5920g.backlight105.plist" D="$SUP/backlight105" d v
	for d in "$R/Library" "$R/Library/LaunchDaemons" "$R/Library/Application Support" "$SUP" "$P" "$D"; do
		[ ! -L "$d" ] || { echo "  $d is a link, so nothing was changed there."; return 1; }
	done
	v=$(sed -n '/<key>CFBundleVersion<.key>/{n;s/.*<string>\([^<]*\)<.*/\1/p;}' "$D/ACPIBacklight-Leopard-Late.kext/Contents/Info.plist" 2>/dev/null)
	rm -f "$P" && rm -rf "$D" || { echo "  The old brightness driver${v:+ ($v)} could not be removed from $(basename "$TGT")."; return 1; }
	echo "  Removed from $(basename "$TGT"): the old brightness driver${v:+ ($v)}, which could stop Leopard at a blue screen."
}
leo_bl_old() {      # a start-up job or a driver before 2.0.7 is on that disk
	[ -f "$SUP/backlight105/ACPIBacklight-Leopard-Late.kext/Contents/Info.plist" ] || { [ -e "$R/Library/LaunchDaemons/org.acer5920g.backlight105.plist" ]; return; }
	grep -q '<string>2\.0\.[0-6]</string>' "$SUP/backlight105/ACPIBacklight-Leopard-Late.kext/Contents/Info.plist"
}
if [ -n "$TGT" ] && [ "$MAJOR.$MINOR" = 10.5 ] && leo_bl_old; then step "Old brightness driver removed from $(basename "$TGT")" leo_unstick; fi
if [ -n "$TGT" ] && { has sleep || has fixes; }; then
	# 1529u: the power settings go into that system's own files now as well (no pmset: it is not running); the staged run
	# sets them again with that system's own pmset at its start
	if has sleep; then
		prog 56 "Writing the sleep settings into $(basename "$TGT")…"
		step "Sleep / wake power settings written into $(basename "$TGT") ($(osname "$V"))" \
			/usr/bin/env EFI5920G_TARGET="$TGT" EFI5920G_TARGET_DATA="$R" /bin/sh "$EX/setup-sleep.command"
	fi
	# a8730g-47: 10.11 to 10.13 protect their own display settings folder (SIP), so the staged run on that system can't add the 8730G's
	# Retina sizes. They are written from here instead: the system running now decides (OS X 10.10 and earlier can, one with SIP can't)
	if has fixes && [ $ROOT = 1 ]; then case "$MODEL.$MINOR" in (a8730g.1[123])
		if retina_8730_can; then step "Retina sizes for the built-in display written into $(basename "$TGT")" retina_8730
		else skip "Retina sizes for the built-in display (macOS protects their folder on $(basename "$TGT"): Install Acer EFI adds them from OS X 10.10 or earlier)"; fi ;;
	esac; fi
	prog 60 "Preparing the sleep settings and laptop fixes for the next start of $(basename "$TGT")…"
	step "Sleep settings / NVRAM hook / laptop fixes at the next start of $(basename "$TGT")" stage_firstboot
	WANT=$(echo " $WANT " | sed -e 's/ sleep / /' -e 's/ fixes / /')    # not here: on that system
fi

# ---- sleep
nvram_hook() {          # OpenCore's Launchd.command (asks for sudo itself in Terminal; as root here, so allowed)
	[ -f "$EX/emulated-nvram/Launchd.command" ] || { echo "  NVRAM saving was not set up: Extras/emulated-nvram is missing from the package. Open the disk image again and try again."; return 1; }
	# 27 Nov (10.11 first boot after Install Acer EFI): the reinstall stopped the running saver in the middle of its
	# start-up mount of the EFI partition, its own mount then failed ("Resource busy") and, as OpenCore's script does
	# on any failed first save, nothing was installed: NVRAM was no longer saved at shutdown. The same version already
	# installed and active is left alone now, and a busy partition gets two more tries 10 s apart.
	local H=/Library/PrivilegedHelperTools/org.acidanthera.nvramhook.helper     # 1529f: local, it replaced the home folder H for the steps after it (webcam fix FAILED at a staged first start)
	# 1529x (A-EXT-1): Darwin 14 - 22 get the user agent as well as the daemon ("install both"), so the saver also
	# runs in the user's session; a daemon-only install of the same version counts as not installed and is upgraded.
	# Nobody at the console (uid 0 / none): the plain install (daemon only), as the agent needs a logged-in user.
	local dv=$(uname -r | cut -d. -f1) cu=$(stat -f %u /dev/console 2>/dev/null) how=""
	case "$cu" in ''|0|*[!0-9]*) cu="" ;; esac
	[ "$dv" -ge 15 ] && [ "$dv" -le 22 ] && [ -n "$cu" ] && how=both    # 1529ab: 10.10's launchctl has no "bootstrap gui/"
	if [ -f "$H" ] && cmp -s "$H" "$EX/emulated-nvram/Launchd.command" &&
	   { nd=nvramdump; [ "$(uname -r | cut -d. -f1)" -lt 10 ] && [ -f "$EX/emulated-nvram/nvramdump32" ] && nd=nvramdump32; cmp -s /Library/PrivilegedHelperTools/org.acidanthera.nvramhook.nvramdump.helper "$EX/emulated-nvram/$nd"; } &&
	   { launchctl list 2>/dev/null | grep -q 'org\.acidanthera\.nvramhook\.daemon' ||
	     [ "$(defaults read com.apple.loginwindow LogoutHook 2>/dev/null)" = "$H" ]; } &&
	   { [ "$how" != both ] || launchctl asuser "$cu" launchctl list 2>/dev/null | grep -q 'org\.acidanthera\.nvramhook\.agent' ||
	     [ -f /Library/LaunchAgents/org.acidanthera.nvramhook.agent.plist ]; }; then
		echo "  This version is already installed and active, so it was left as it is."
		return 0
	fi
	n=0
	while :; do
		( cd "$EX/emulated-nvram" && LAUNCHD_ALLOW_ROOT=1 /bin/bash ./Launchd.command install $how ) 2>&1 | sed 's/^/  /'
		[ -f "$H" ] && return 0
		n=$((n + 1))
		[ $n -ge 3 ] && return 1
		echo "  Not installed yet (the EFI partition may have been busy). Trying again in 10 seconds ($n of 2)…"
		sleep 10
	done
}
# xpshib4 (22 Dec): the XPS 15 9550 uses plain sleep; hibmode.sh off also removes the old hibernate-policy daemon. On
# another system's volume only the old daemon goes: without hbfx-ahbm nothing there can hibernate
xps_hib_policy() {
	local X="$EX/xps9550" D="$R/Library/LaunchDaemons/org.xpssmc.hibernate-policy.plist" S="$R/Library/Application Support/XPSSMC" bad= f
	[ -f "$X/hibmode.sh" ] && [ -f "$X/xps-hibtest.sh" ] || { echo "  The XPS sleep scripts are missing from Extras/xps9550. Open the disk image again and try again."; return 1; }
	if [ -L "$S" ]; then echo "  $S is a link, so nothing was copied."; bad=1
	elif ! { mkdir -p "$S" && chown root:wheel "$S" && chmod 755 "$S"; }; then echo "  The sleep scripts could not be copied (the disk may be failing)."; bad=1
	else
		for f in xps-hibtest.sh hibmode.sh; do    # the old one stays until the new one is checked: the test's start-up job needs it
			rm -f "$S/$f.new" && cp "$X/$f" "$S/$f.new" && chown root:wheel "$S/$f.new" && chmod 755 "$S/$f.new" \
				&& cmp -s "$X/$f" "$S/$f.new" && mv -f "$S/$f.new" "$S/$f" || { rm -f "$S/$f.new"; echo "  The sleep scripts could not be copied (the disk may be failing)."; bad=1; }
		done
		[ -n "$bad" ] || rm -f "$S/xps-hibernate-policy.sh"
	fi
	if [ -n "$TGT" ]; then
		rm -f "$D"; [ ! -e "$D" ] || { echo "  The old hibernation helper could not be removed."; return 1; }
		echo "  The old hibernation helper is not on $(basename "$TGT") any more."; return ${bad:-0}
	fi
	/bin/bash "$X/hibmode.sh" off || bad=1    # also after a failed copy
	[ ! -e "$D" ] || { echo "  The old hibernation helper could not be removed."; return 1; }
	[ "$(pmset -g custom 2>/dev/null | awk '/^Battery/ { b = 1 } b && $1 == "hibernatemode" { print $2; exit }')" = 0 ] || { echo "  macOS did not accept the sleep settings."; return 1; }
	[ -z "$bad" ] || return 1
	echo "  Checked: hibernation is off (sleep only)."
}
[ -n "${XPS_HIB:-}" ] && step "XPS 15 9550 sleep settings (hibernation off)" xps_hib_policy
# acer-hib6 (30 Dec 2026): everyday hibernation on the 5920G and the 8730G, from the owner's main chat (hand-installed zips up
# to Acer-everything-3; seen working on 10.9.5 on both laptops). The job, its folder and its label keep the names of the
# hand-installed version ("/Library/Application Support/<laptop>-hibernate", org.acer<laptop>.daily-hibernate), so this
# step replaces that version in place and keeps what it learnt. The laptop is told by its PCI numbers (hib6/laptop.sh),
# never by SMBIOS; on every other machine the step is not there at all.
#  - 10.6.8, 10.7.5, 10.8.5, 10.9.5, 10.10.5, 10.11.6: "daily.sh on". All six hibernate from the start (acer-hib6b, the owner
#    on 30 Dec 2026). One that does not come back on the five that have not done it on a laptop yet puts that system back to
#    plain sleep by itself, until hib6/test-hibernation.command has come back there once. Where "on" says Stopped (too little room, no saved
#    NVRAM yet), "daily.sh wait" puts the job in: it tries again at every start and keeps plain sleep until then.
#  - every other system on these two laptops (10.4, 10.5, 10.12 and later): a job that only takes another system's
#    hibernate record off the EFI partitions at each start (norecord.sh: plain sh, no python).
#  - the other installed systems get the same from here ("daily.sh others on"; bash 3.2, so not from 10.4).
# Nothing here keeps the laptop awake, and nothing writes the clock chip: the record is a file on the EFI partition.
hib_lap() {      # 5920G or 8730G, and only with the NVIDIA card: the 5920 (Intel graphics) and the ATI ones have their own configs, which do not hibernate
	[ -f "$EX/hib6/laptop.sh" ] && . "$EX/hib6/laptop.sh" || return 0
	ioreg -lw0 2>/dev/null | grep '"compatible" = <' | grep '"pciclass,0300' | grep -q '"pci10de,' && which_laptop
}
hib_setup() {
	local m=$1 d id pl npl out rc=0
	d="/Library/Application Support/$m-hibernate"; id=org.acer$(echo "$m" | tr G g)
	pl=/Library/LaunchDaemons/$id.daily-hibernate.plist; npl=/Library/LaunchDaemons/$id.no-hibernate-record.plist
	for out in daily.sh hibnv.py norecord.sh; do
		[ -s "$EX/hib6/$out" ] || { echo "  $out is not in Extras, so hibernation was left as it is. Open the disk image again and try again."; return 1; }
	done
	[ ! -L "$d" ] && [ ! -L /Library/LaunchDaemons ] || { echo "  $d or /Library/LaunchDaemons is a link, so hibernation was left as it is."; return 1; }
	case "$V" in
	10.6.8|10.7.5|10.8.5|10.9.5|10.10.5|10.11.6)
		out=$(/bin/bash "$EX/hib6/daily.sh" on keep 2>&1); rc=$?
		echo "$out" | sed 's/^/  /'
		if [ ! -f "$pl" ]; then /bin/bash "$EX/hib6/daily.sh" wait 2>&1 | sed 's/^/  /'; fi
		[ -f "$pl" ] || { echo "  The hibernation job could not be put in."; return 1; }
		if [ -f "$npl" ]; then launchctl unload "$npl" >/dev/null 2>&1; rm -f "$npl"; fi
		case "$V" in 10.9.5) ;; *) [ $rc != 0 ] || grep -q '^proved=1' "$d/state" 2>/dev/null || {
			if grep -q '^proved=0' "$d/state" 2>/dev/null; then echo "  $(osname "$V") keeps plain sleep: a hibernate did not come back here. Extras/hib6/test-hibernation.command switches it on again once it has come back."
			else echo "  Hibernation has not been tried on $(osname "$V") on a laptop yet. If one does not come back, this system returns to plain sleep by itself."; fi; } ;; esac
		[ $rc = 0 ] || [ $rc = 2 ] || echo "  Note: OS X did not keep every power setting (see above)."
		;;
	*)
		mkdir -p "$d" && cp "$EX/hib6/norecord.sh" "$d/norecord.new" && mv -f "$d/norecord.new" "$d/norecord.sh" || { echo "  The job could not be copied."; return 1; }
		printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
			"<plist version=\"1.0\"><dict><key>Label</key><string>$id.no-hibernate-record</string><key>ProgramArguments</key><array><string>/bin/sh</string><string>$d/norecord.sh</string></array><key>RunAtLoad</key><true/></dict></plist>" > "$npl.new" \
			&& mv -f "$npl.new" "$npl" || { echo "  The job file could not be written."; return 1; }
		chown 0:0 "$npl" && chmod 644 "$npl" || return 1
		launchctl unload "$npl" >/dev/null 2>&1; launchctl load "$npl" >/dev/null 2>&1
		echo "  $(osname "$V") does not hibernate on this laptop. It only clears another system's hibernate record when it starts."
		;;
	esac
	chown -R 0:0 "$d" && chmod -R go-w "$d" || { echo "  $d could not be given to root."; return 1; }
	case "$V" in 10.[0-4]|10.[0-4].*) ;; *)
		/bin/bash "$EX/hib6/daily.sh" others on 2>&1 | sed 's/^/  /' ;;
	esac
	return 0
}
if has sleep; then
	prog 55 "Setting up sleep and wake…"
	step "Sleep / wake power settings" /bin/sh "$EX/setup-sleep.command"
	prog 62 "Setting up NVRAM saving at shutdown…"
	if [ "$EMUNVRAM" = 1 ]; then step "NVRAM saved at shutdown (Startup Disk choice)" nvram_hook
	else skip "NVRAM hook (not needed: this machine keeps NVRAM itself)"; fi
	HIBLAP=$(hib_lap)
	case "$HIBLAP" in 5920G|8730G) prog 63 "Setting up hibernation…"; step "Hibernation ($HIBLAP)" hib_setup "$HIBLAP" ;; esac
fi

# ---- fixes
bt_assistant_off() {
	# 1529ab (audit): PlistBuddy writes the file itself; 10.8 / 10.9's cfprefsd refuses "defaults write" from the app
	local k pb=/usr/libexec/PlistBuddy f=/Library/Preferences/com.apple.Bluetooth.plist
	if [ ! -x "$pb" ]; then       # X4 (23 Dec): 10.4 has no PlistBuddy (and no cfprefsd): defaults writes the file itself there
		for k in BluetoothAutoSeekKeyboard BluetoothAutoSeekPointingDevice BluetoothAutoSeekHIDDevices; do
			defaults write "${f%.plist}" $k -bool false || { echo "  Bluetooth Setup Assistant was not turned off: $k could not be written to $f. Repair the disk's permissions and try again."; return 1; }
		done
		chown root:wheel "$f" 2>/dev/null; chmod 644 "$f" 2>/dev/null
		[ "$(defaults read "${f%.plist}" BluetoothAutoSeekKeyboard 2>/dev/null)" = 0 ] && return 0
		echo "  Bluetooth Setup Assistant was not turned off: the setting did not read back. Try again after a restart."; return 1
	fi
	for k in BluetoothAutoSeekKeyboard BluetoothAutoSeekPointingDevice BluetoothAutoSeekHIDDevices; do
		"$pb" -c "Set :$k false" "$f" >/dev/null 2>&1 || "$pb" -c "Add :$k bool false" "$f" >/dev/null 2>&1 || {
			echo "  Bluetooth Setup Assistant was not turned off: $k could not be written to $f ($(ls -lO "$f" 2>&1 | awk '{print $1, $3, $5}')). Repair the disk's permissions and try again."; return 1; }
	done
	chown root:wheel "$f" 2>/dev/null; chmod 644 "$f" 2>/dev/null
	k=$("$pb" -c "Print :BluetoothAutoSeekKeyboard" "$f" 2>/dev/null)
	killall -u root cfprefsd 2>/dev/null  # other programs see the new value: root's agent only (the user's holds unsaved prefs; none on 10.4-10.7)
	[ "$k" = false ] || { echo "  Bluetooth Setup Assistant was not turned off: BluetoothAutoSeekKeyboard reads back as \"$k\", not false. Try again after a restart."; return 1; }
}
# 1529i (27 Nov, on request): 10.10 and 10.11 start only from their prelinked
# kernel, and OpenCore can link BCM5722D, the sound kext and ACPIBacklight into it only when IONetworkingFamily,
# IOAudioFamily and IOGraphicsFamily are in that cache. A restored or freshly installed system's cache has been built
# without them (the Yosemite start of 27 Nov: SMC5920G, VoodooSDHC, VoodooPS2 and UVC5920G started, no BCM5722D line).
# This is Extras/rebuild-kernel-cache.command done here: Apple's own kextcache, while the families are loaded.
kernel_cache() {
	touch /System/Library/Extensions 2>/dev/null       # 10.11 with System Integrity Protection: not allowed, -i below does it
	kextcache -u / 2>&1 | tail -n 5 | sed 's/^/  /'
	[ "$MINOR" -ge 11 ] && kextcache -i / 2>&1 | tail -n 5 | sed 's/^/  /'
	for k in /System/Library/PrelinkedKernels/prelinkedkernel /System/Library/Caches/com.apple.kext.caches/Startup/kernelcache; do
		[ -f "$k" ] && echo "  Cache $k, written $(ls -l "$k" | awk '{print $6, $7, $8}')."
	done
	echo "  Restart to get Ethernet, sound and the brightness keys."
	return 0
}
# 2 Dec 2026 (log pass A4): Ethernet must be en0 (App Store / iCloud take the built-in en0 MAC). Yosemite had Wi-Fi en0 and
# Ethernet en2, Mountain Lion named AirPort en0 2 s before BCM5722D attached. NetworkInterfaces.plist keeps a name once
# given, so it is rewritten: built-in Ethernet en0, Wi-Fi en1, both IOBuiltin, entries for gone interfaces dropped.
en0_ethernet() {
	local F="$R/Library/Preferences/SystemConfiguration/NetworkInterfaces.plist"
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	[ -x /usr/bin/python ] || { echo "  Skipped: this system has no /usr/bin/python."; return 0; }
	[ -f "$F" ] || { echo "  Skipped: there is no interface list yet (it is made at the next start)."; return 0; }
	/usr/bin/python - "$F" <<'PYEOF'
import os, plistlib, subprocess, sys
f = sys.argv[1]
d = plistlib.readPlist(f)
ifs = d.get('Interfaces', [])
live = subprocess.Popen(['/sbin/ifconfig', '-l'], stdout=subprocess.PIPE).communicate()[0].split()
def kind(i):
    t = i.get('SCNetworkInterfaceType', '')
    return 'wifi' if t == 'IEEE80211' else ('eth' if t == 'Ethernet' and i.get('IOBuiltin') is not False and 'USB' not in str(i.get('IOPathMatch', '')) else 'other')
eth = [i for i in ifs if kind(i) == 'eth']
wifi = [i for i in ifs if kind(i) == 'wifi']
if not eth:
    # 1529z: the driver is loaded now but the list has no built-in Ethernet (made before built-in = 01 / before the
    # driver loaded): the list is moved aside and OS X makes it again at the next start, Ethernet first (en0)
    ks = subprocess.Popen(['/usr/sbin/kextstat'], stdout=subprocess.PIPE).communicate()[0]
    if 'BCM5722D' not in ks and 'BCM5787' not in ks:
        print('  The interface list has no built-in Ethernet yet (its driver did not load), so it was left as it is.'); sys.exit(0)
    subprocess.call(['/bin/mv', '-f', f, f + '.acer5920g-backup'])
    print('  The Ethernet driver is loaded but the interface list does not have it, so the list was moved aside (%s.acer5920g-backup).'
          ' Restart: OS X makes it again with Ethernet as en0.' % f)
    sys.exit(0)
if eth[0].get('BSD Name') == 'en0':
    print('  Ethernet is en0 already.'); sys.exit(0)
order = [eth[0]] + wifi[:1]
rest = [i for i in ifs if i not in order and (i.get('BSD Name') in live or kind(i) == 'other')]
used = set()
for n, i in enumerate(order):
    i['BSD Name'] = 'en%d' % n; i['IOInterfaceUnit'] = n; i['IOBuiltin'] = True; used.add(n)
u = len(order)
for i in rest:
    if i.get('IOInterfaceUnit') in used or i.get('IOInterfaceUnit') is None:
        while u in used: u += 1
        i['BSD Name'] = 'en%d' % u; i['IOInterfaceUnit'] = u
    used.add(i['IOInterfaceUnit'])
d['Interfaces'] = order + rest
subprocess.call(['/bin/cp', f, f + '.acer5920g-backup'])
plistlib.writePlist(d, f)
print('  Ethernet is en0 and Wi-Fi en1 from the next restart (old list: %s.acer5920g-backup).' % f)
# 1529v (log pass F4, 10.10.5): preferences.plist keeps its services on the old BSD names ("Wi-Fi" on the Ethernet en0,
# "Ethernet" on a gone en2) and 10.10 did not rebuild them. Moved aside, configd makes the services again for the new
# names at the next start (Wi-Fi passwords stay in the keychain and com.apple.airport.preferences.plist).
p = os.path.join(os.path.dirname(f), 'preferences.plist')
if os.path.exists(p):
    subprocess.call(['/bin/mv', '-f', p, p + '.acer5920g-backup'])
    if os.path.exists(p + '.lockfile'):
        os.remove(p + '.lockfile')
    print('  The network services are made again at the next start (old settings: %s.acer5920g-backup).' % p)
PYEOF
}
# 2 Dec 2026 (log pass A2/A3): OpenCore links BCM5722D, VoodooHDA and ACPIBacklight into the kernel cache only when
# their families (IONetworkingFamily, IOAudioFamily, IOGraphicsFamily) are in it, and kextd's own rebuilds drop them
# again (Lion 1 Dec 16:52:09: no Ethernet / sound / brightness on 5 boots; Mountain Lion 28 Nov 04:49; Mavericks
# 29 Nov). This start-up job (10.7 - 10.11) loads root-owned copies of those drivers when they are missing, which
# pulls the families in, and then rebuilds the cache once so the next start has them from OpenCore again.
# 1529v (log pass O9): fam_kexts <kext folder>... -> the kexts (names without .kext) that the installed OpenCore config
# (EFI5920G_CONFIG, else the copy install-efi.command keeps in Application Support) loads on this Darwin and that link
# against IOAudioFamily, IONetworkingFamily or IOGraphicsFamily: enabled Kernel > Add entries (no plugins) in their
# MinKernel / MaxKernel range, with code, not Lilu plugins (those cannot be loaded late). Returns 1 without a config.
fam_kexts() {
	local d=$((MINOR + 4)) c="" i=0 bp mn mx f s out="" pb=/usr/libexec/PlistBuddy
	for c in "${EFI5920G_CONFIG:-}" "$R/Library/Application Support/Acer5920G/installed-config.plist"; do [ -n "$c" ] && [ -f "$c" ] && break; c=""; done
	[ -n "$c" ] && [ -x $pb ] && $pb -c "Print :Kernel:Add:0:BundlePath" "$c" >/dev/null 2>&1 || return 1
	while bp=$($pb -c "Print :Kernel:Add:$i:BundlePath" "$c" 2>/dev/null); do
		i=$((i + 1))
		case "$bp" in */*|*[!A-Za-z0-9._+-]*) continue ;; esac
		[ "$($pb -c "Print :Kernel:Add:$((i - 1)):Enabled" "$c" 2>/dev/null)" = true ] || continue
		mn=$($pb -c "Print :Kernel:Add:$((i - 1)):MinKernel" "$c" 2>/dev/null); mn=${mn%%.*}
		mx=$($pb -c "Print :Kernel:Add:$((i - 1)):MaxKernel" "$c" 2>/dev/null); mx=${mx%%.*}
		[ "${mn:-0}" -le $d ] && { [ -z "$mx" ] || [ "$mx" -ge $d ]; } || continue
		f=""; for s in "$@"; do [ -f "$s/$bp/Contents/Info.plist" ] && { f="$s/$bp/Contents/Info.plist"; break; }; done
		# logs1222i: said, not passed over; the start-up run's folder has only some kexts, package-kexts.txt names the rest
		[ -n "$f" ] || { [ "$MACHINE" = acer ] && [ "$bp" != Lilu.kext ] || continue     # other models' kexts are in MORE-LAPTOPS/pool
			for s in "$@"; do grep -q -x -F "$bp" "$s/package-kexts.txt" 2>/dev/null && continue 2; done
			echo "  ${bp%.kext} is turned on in the installed config, but it was not found in the EFI folders of this package, so it was left out here." >&2; continue; }
		[ -n "$($pb -c "Print :CFBundleExecutable" "$f" 2>/dev/null)" ] || continue
		s=$($pb -c "Print :OSBundleLibraries" "$f" 2>/dev/null)
		case "$s" in *as.vit9696.Lilu*) continue ;; esac
		echo "$s" | grep -q -E 'com\.apple\.iokit\.(IOAudioFamily|IONetworkingFamily|IOGraphicsFamily) ' && out="$out ${bp%.kext}"
	done
	echo "${out# }"
}
family_loader() {
	local D="/Library/Application Support/Acer5920G/familyload" P=/Library/LaunchDaemons/org.acer5920g.familyload.plist
	local B="$EX/.." K k n=0 L s
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	# 1529p (3 Dec Lion log: "driver copies not found in .../firstboot/Extras/../EFI/OC/Kexts", so no job and no sound or
	# Ethernet on Lion): a staged start-up run has only Extras/ (stage_firstboot now copies the drivers as well); else the
	# copy of the package in Application Support.
	[ -d "$B/EFI/OC/Kexts" ] || B="$SUP/EFI-Installer"
	K="$B/EFI/OC/Kexts"
	[ "$MINOR" -ge 8 ] && [ -d "$B/MOUNTAINLION-ELCAPITAN/EFI/OC/Kexts" ] && K="$B/MOUNTAINLION-ELCAPITAN/EFI/OC/Kexts"
	# 1529v (log pass O9): the drivers come from the installed config (fam_kexts), so other models' sound / LAN drivers
	# are kept too; for the 5920G that is the fixed list below, which is also used when the config cannot be read
	if L=$(fam_kexts "$K" "$B/EFI/OC/Kexts"); then
		[ -n "$L" ] || { echo "  The installed config has no sound, network or brightness driver to load late on 10.$MINOR."; return 0; }
		echo "  Drivers from the installed config: $L"
	else
		case "$MODEL" in ''|a5920*) ;; *) echo "  No installed config to read, so the drivers of this laptop are not known: nothing was set up here. Install the EFI with Install Acer EFI, then run Extras again."; return 0 ;; esac
		L="BCM5722D-5920G ACPIBacklight"; [ "$MINOR" = 7 ] && L="$L VoodooHDA-5920G Mic5920G"
		echo "  No installed config to read, so the 5920G drivers are used ($L)."
	fi
	case " $L " in *" VoodooHDA"*) L="$L VoodooHDA-CategoryHolder" ;; esac
	rm -rf "$D"; mkdir -p "$D" /Library/Logs/Acer5920G || return 1
	for k in $L; do
		for s in "$K" "$B/EFI/OC/Kexts"; do [ -d "$s/$k.kext" ] && { cp -R "$s/$k.kext" "$D/" && n=$((n + 1)); break; }; done
	done
	for k in $L; do [ -d "$D/$k.kext" ] || echo "  $k was not kept: it is not in $K."; done   # logs1222i
	[ $n -gt 0 ] || { echo "  The start-up job was not set up: no driver copies were found in $K. Run Extras again from Install Acer EFI."; return 1; }
	cat > "$D/familyload.sh" <<'FLEOF'
#!/bin/sh
# Acer 5920G extras: load the Ethernet / sound / brightness drivers OpenCore could not link (their family was not in
# the kernel cache), then rebuild the cache once. Log: /Library/Logs/Acer5920G/familyload.log
D="/Library/Application Support/Acer5920G/familyload"; LOG=/Library/Logs/Acer5920G/familyload.log
say() { echo "$(date '+%Y-%m-%d %H:%M:%S') familyload: $*" >> "$LOG"; }
[ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 50000 ] && tail -n 100 "$LOG" > "$LOG.t" && mv "$LOG.t" "$LOG"
# 1530 (deep pass A5): one run at a time (it ran twice per start on 10.7 - 10.11)
mkdir /tmp/.acer5920g-familyload.lock 2>/dev/null || { say "another run is busy: this one left it alone"; exit 0; }
trap 'rmdir /tmp/.acer5920g-familyload.lock 2>/dev/null; lw "${R:-ok}"' EXIT
# window2: a setup from another system is running at this start: Acer Setup.app shows this job too
W="/Library/Application Support/Acer5920G/setup-window"; Q=""; R=""
lw() { [ -n "$Q" ] && ! grep -q '^E ' "$Q" && echo "T late $1" >> "$Q"; return 0; }
[ "$1" = now ] || { sleep 15; [ -s "$W/progress.txt" ] && [ ! -L "$W" ] && [ ! -L "$W/progress.txt" ] && [ "$(stat -f %u "$W")" = 0 ] && ! grep -q '^E ' "$W/progress.txt" && Q="$W/progress.txt"; }
[ -n "$Q" ] && { grep -q '^N late ' "$Q" || echo "N late Drivers loaded after the start" >> "$Q"; lw work; }
miss=""; bad=""
# lioncool1 (Lion, 29 Dec: a "No caches this time" start loads every driver late, and the rebuild that followed took 46 s and
# drove the processor to 92 C): the result of the start before, read before this one writes its own
last=$(grep "familyload: " "$LOG" 2>/dev/null | grep -v "another run is busy" | tail -n 1)
for k in "$D"/*.kext; do
	[ -d "$k" ] || continue
	id=$(/usr/bin/defaults read "$k/Contents/Info" CFBundleIdentifier 2>/dev/null) || continue
	# 1530 (deep pass A1): a codeless kext (VoodooHDA-CategoryHolder) never shows in kextstat, so it made every start
	# "load" it and rebuild the cache (Lion, twice per start). Its personalities are added; it never triggers a rebuild.
	/usr/bin/defaults read "$k/Contents/Info" CFBundleExecutable >/dev/null 2>&1 || { /sbin/kextload "$k" >/dev/null 2>&1; continue; }
	/usr/sbin/kextstat -b "$id" 2>/dev/null | grep -q "$id" && continue
	if /sbin/kextload "$k" >> "$LOG" 2>&1; then miss="$miss ${k##*/}"; say "loaded ${k##*/} (OpenCore had not linked it)"
	else say "could not load ${k##*/}"; bad="$bad ${k##*/}"; fi
done
[ -z "$bad" ] || R="fail could not load$bad"
# 1529u: Lion sound needs HDEF free when VoodooHDA arrives (OpenCore blocks AppleHDAController on Darwin 11)
case "$miss" in *VoodooHDA*)
	sleep 2
	if /usr/sbin/ioreg -r -c AppleHDAController 2>/dev/null | grep -q AppleHDAController; then
		say "no sound: AppleHDAController holds the audio device (HDEF), so VoodooHDA has none. Boot with the current EFI (it blocks AppleHDAController on 10.7)."
	elif /usr/sbin/ioreg -r -c VoodooHDADevice 2>/dev/null | grep -q VoodooHDADevice; then
		say "VoodooHDA drives the audio device"
	fi ;;
esac
[ -n "$miss" ] || { [ -n "$bad" ] && say "not loaded:$bad (no rebuild: nothing new was loaded)" || say "all drivers were linked by OpenCore"; exit 0; }
# deploy1: in the run prepared from another system the cache job (kcheal) rebuilds right after this
[ "$1" = now ] && [ -f /Library/LaunchDaemons/org.acer5920g.kcheal.plist ] && { say "loaded now:$miss (the kernel cache job rebuilds next)"; exit 0; }
# lioncool1: the cache on the disk is current and the start before had every driver from it, so this start did not use it:
# nothing to repair. If the drivers are missing again at the next start, that one rebuilds (its last result is this line).
C=/System/Library/Caches/com.apple.kext.caches/Startup/kernelcache
case "$last" in *"all drivers were linked by OpenCore"*)
	[ -s "$C" ] && ! [ /System/Library/Extensions -nt "$C" ] && { say "loaded now:$miss; the kernel cache is up to date, so it was not rebuilt (this start did not use it)"; exit 0; } ;;
esac
# 1530 (deep pass A5): rebuilt as a child that a shutdown stops at once (as kcheal), and on 10.7 - 10.10 without the
# touch that made kextd start a second rebuild of its own
trap 'pkill -TERM -P $c 2>/dev/null; kill $c 2>/dev/null; say "rebuild stopped for shutdown; the next start loads the drivers and rebuilds again"; exit 0' TERM INT HUP
case "$(uname -r | cut -d. -f1)" in
	10) touch /System/Library/Extensions; /usr/sbin/kextcache -u / >> "$LOG" 2>&1 & c=$! ;;
	15) ( /usr/sbin/kextcache -system-prelinked-kernel && /usr/sbin/kextcache -system-caches ) >> "$LOG" 2>&1 & c=$! ;;
	*) /usr/sbin/kextcache -system-prelinked-kernel >> "$LOG" 2>&1 & c=$! ;;
esac
# 1530 (log pass C): a restart waits for kextcache's lock before this job gets TERM, so stop it when one starts
u=""
while kill -0 $c 2>/dev/null; do
	o=$(stat -f %Su /dev/console 2>/dev/null); [ -n "$o" ] && [ "$o" != root ] && u=1
	if ps -axco command 2>/dev/null | grep -q -x -e shutdown -e reboot -e halt -e sessionlogoutd || { [ -n "$u" ] && [ "$o" = root ]; }; then
		pkill -TERM -P $c 2>/dev/null; kill -TERM $c 2>/dev/null; sleep 5; pkill -KILL -P $c 2>/dev/null; kill -KILL $c 2>/dev/null
		say "rebuild stopped for a restart / log out; the next start loads the drivers and rebuilds again"; exit 0
	fi
	sleep 2
done
wait $c; rc=$?      # lioncool1: kextcache can give up ("Extensions has changed since starting"); it was logged as rebuilt
trap - TERM INT HUP
[ $rc = 0 ] || { say "kernel cache not rebuilt (kextcache ended with $rc); the next start tries again"; exit 0; }
say "kernel cache rebuilt with the families loaded:$miss (from the next start OpenCore links them again)"
FLEOF
	cat > "$P" <<PLEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.familyload</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>$D/familyload.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
</dict>
</plist>
PLEOF
	chown -R 0:0 "$D" "$P"; chmod -R go-w "$D"; chmod 755 "$D/familyload.sh"; chmod 644 "$P"
	echo "  $(ls "$D" | grep -c kext) drivers kept in $D for loading at start-up."
	if [ -n "$FB" ]; then      # deploy1: at this start already
		/bin/sh "$D/familyload.sh" now
		echo "  $(tail -n 1 /Library/Logs/Acer5920G/familyload.log 2>/dev/null)"
	fi
	return 0
}
# leo-backlight-1 (the owner, 24 Dec: Leopard brightness "on by default now"): on 10.5 OpenCore cannot link the brightness
# driver (IOGraphicsFamily is not in the mkext), so a copy that can join a display already running is loaded after the
# start. Only next to SMC5920G 1.6.5 or later: the "Earlier Leopard driver" start-ups (1.5.49) never get it.
# tiger-backlight-1 (30 Dec 2026): 10.4 as well. Its brightness driver in the start-up set could never load there either
# (IOGraphicsFamily is "Safe Boot" only, so the kernel starts without it), and the same way round works. Its own build: Tiger's kernel
# interfaces and display classes differ. The "Earlier Tiger drivers" start-ups (1.5.48) never get it.
leo_backlight() {
	local D="$SUP/backlight105" P=/Library/LaunchDaemons/org.acer5920g.backlight105.plist OS=Leopard E="Earlier Leopard driver" W=/var/run/utmpx K="$EX/ACPIBacklight-Leopard-Late.kext"
	[ "$MINOR" != 4 ] || { OS=Tiger; E="Earlier Tiger drivers"; W=/var/run/utmp; K="$EX/ACPIBacklight-Tiger-Late.kext"; }      # W: where that system's login window notes a login
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	[ -f "$K/Contents/MacOS/ACPIBacklight" ] || { echo "  ACPIBacklight-$OS-Late.kext is not in Extras, so brightness was not set up. Open the disk image again and try again."; return 1; }
	rm -rf "$D"; mkdir -p "$D" /Library/Logs/Acer5920G || return 1
	cp -R "$K" "$D/" || { echo "  The brightness driver was not copied (is the disk full?). Free some space and try again."; rm -rf "$D"; return 1; }
	cat > "$D/backlight105.sh" <<'BLEOF'
#!/bin/sh
# Acer 5920G extras: load the Leopard / Tiger brightness driver, only once somebody is logged in. Log: /Library/Logs/Acer5920G/backlight105.log
# tiger-backlight-1 (30 Dec 2026): the same on 10.4, with its own build of the driver.
# leo-backlight-4 (25 Dec 2026): 2.0.6 was loaded before the login and stopped it there (plain blue screen, 25 Dec 13:16 and 13:19).
D="${BL105_DIR:-/Library/Application Support/Acer5920G/backlight105}"; LOG="${BL105_LOG:-/Library/Logs/Acer5920G/backlight105.log}"
M="$D/loading"
say() { echo "$(date '+%Y-%m-%d %H:%M:%S') backlight105: $*" >> "$LOG"; }
once() { tail -n 1 "$LOG" 2>/dev/null | grep -q -F -e "$*" || say "$*"; }      # launchd starts this again at every login and logout
running() { ioreg -w 0 2>/dev/null | grep -q 'ACPIBacklightPanel  <'; }
loggedin() {      # a person at the screen and their Finder up; automatic login is the same
	u=$(stat -f %Su /dev/console 2>/dev/null)
	case "$u" in (''|root|_*) return 1 ;; esac
	ps -axww -o user,command 2>/dev/null | grep -q '/Finder\.app/Contents/MacOS/Finder'
}
healthy() {       # WindowServer is there and does not hang in the kernel ("U")
	ps -axww -o stat,command 2>/dev/null | awk '/\/Resources\/WindowServer/ && !/awk/ { n++; if ($1 ~ /U/) bad = 1 } END { exit !(n && !bad) }'
}
[ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 50000 ] && tail -n 100 "$LOG" > "$LOG.t" && mv "$LOG.t" "$LOG"
case "$(uname -r)" in (8.*) OS=Tiger ;; (9.*) OS=Leopard ;; (*) exit 0 ;; esac
if [ -f "$M" ]; then
	once "not loaded: $OS stopped the last time the brightness driver was loading. Run Extras again from Install Acer EFI to try it again."
	exit 0
fi
v=$(kextstat 2>/dev/null | sed -n 's/.*as\.acer5920g\.SMC5920G (\([0-9.]*\).*/\1/p' | head -n 1)
[ -n "$v" ] || { once "not loaded: SMC5920G is not running"; exit 0; }
echo "$v" | awk -F. '{ exit !($1 * 10000 + $2 * 100 + $3 >= 10605) }' || { once "not loaded: this start uses the earlier $OS driver (SMC5920G $v)"; exit 0; }
running && exit 0
n=0
until loggedin; do      # 10 minutes; after that launchd starts this again when somebody logs in (WatchPaths)
	n=$((n + 1)); [ $n -le 120 ] || { once "nobody is logged in: the brightness driver waits for the next login"; exit 0; }
	sleep 5
done
sleep 10
loggedin || exit 0
# tiger-backlight-2 (31 Dec 2026): without a driver for the graphics card Tiger stays on the start-up picture (.Display_boot) and calls the panel
# a plain AppleDisplay; ACPIBacklight-Tiger 2.0.10 takes that one too
ioreg -w 0 2>/dev/null | awk -v os="$OS" '/BacklightDisplay/ { p = 1 } /-o AppleDisplay  </ { d = 1 } /-o \.Display_boot  </ { b = 1 } END { exit !(p || (os == "Tiger" && d && b)) }' || { once "not loaded: no built-in display with a brightness control was found"; exit 0; }
healthy || { once "not loaded: the screen system was busy after the login; the next login tries again"; exit 0; }
if kextstat 2>/dev/null | grep -q com.darwin.driver.ACPIBacklight; then
	# leo-backlight-3: an earlier copy (2.0.4) that Apple's own driver kept from starting: make room for this one
	kextunload -b com.darwin.driver.ACPIBacklight$OS >> "$LOG" 2>&1 || { once "not loaded: an earlier copy is in memory until the next start"; exit 0; }
fi
ok=0; bad=0
trap '[ $bad = 0 ] && rm -f "$M"; exit 0' TERM INT HUP      # a normal restart in that minute is no hang
echo "$v" > "$M" && sync || { once "not loaded: $D cannot be written (is the disk full?)"; rm -f "$M"; exit 0; }
if kextload "$D/ACPIBacklight-$OS-Late.kext" >> "$LOG" 2>&1; then say "brightness driver loaded after the login of $u (SMC5920G $v)"
else say "could not load the brightness driver"; rm -f "$M"; exit 0; fi
# the marker goes only after one whole minute in which the screen system answered: a hang of any length leaves it, and the
# next start comes up without the driver
n=0
while [ $ok -lt 12 ]; do
	sleep 5
	if healthy; then ok=$((ok + 1)); bad=0; else ok=0; bad=1; fi
	n=$((n + 1)); [ $n -le 120 ] || { say "the screen system does not answer: the brightness driver stays off from the next start"; exit 0; }
done
rm -f "$M"
say "$(ioreg -w 0 2>/dev/null | grep -c 'ACPIBacklightPanel  <') brightness panel(s) running"
exit 0
BLEOF
	cat > "$P" <<PLEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.backlight105</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>$D/backlight105.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>WatchPaths</key>
	<array>
		<string>$W</string>
	</array>
</dict>
</plist>
PLEOF
	chown -R 0:0 "$D" "$P"; chmod -R u=rwX,go=rX "$D"; chmod 755 "$D/backlight105.sh"; chmod 644 "$P"
	plutil -lint "$P" >/dev/null || { rm -f "$P"; echo "  The start-up job file was not written correctly, so it was removed. Run Extras again."; return 1; }
	# leo-backlight-3: start it now too, so no second restart is needed (this step only runs on Leopard or Tiger itself)
	launchctl unload "$P" >/dev/null 2>&1; launchctl load "$P" >/dev/null 2>&1
	echo "  Brightness starts a few seconds after each login on $OS (not with the \"$E\" start-ups)."
}
# tigerwifi-3 (on request): Wi-Fi on 10.4, on by default, with a way back that needs nobody.
# SMC5920G-Tiger holds the card back on 10.4 (SSDT-ARPT names it "acer5920g,wifi"), the job below starts Apple's own driver on it later.
# With an older SSDT-ARPT the job finds no such card and does nothing. AirPort-Tiger-Late.kext is one Info.plist, no program.
tiger_wifi() {
	local D="$SUP/wifi104" P=/Library/LaunchDaemons/org.acer5920g.wifi104.plist
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	rm -rf "$D"; mkdir -p "$D/AirPort-Tiger-Late.kext/Contents" /Library/Logs/Acer5920G || return 1
	cat > "$D/AirPort-Tiger-Late.kext/Contents/Info.plist" <<'WKEOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>
	<string>English</string>
	<key>CFBundleGetInfoString</key>
	<string>1.0.0, starts Apple's Wi-Fi driver on the card that SSDT-ARPT holds back on Mac OS X 10.4</string>
	<key>CFBundleIdentifier</key>
	<string>as.acer5920g.AirPort-Tiger-Late</string>
	<key>CFBundleInfoDictionaryVersion</key>
	<string>6.0</string>
	<key>CFBundleName</key>
	<string>AirPort-Tiger-Late</string>
	<key>CFBundlePackageType</key>
	<string>KEXT</string>
	<key>CFBundleShortVersionString</key>
	<string>1.0.0</string>
	<key>CFBundleSignature</key>
	<string>????</string>
	<key>CFBundleVersion</key>
	<string>1.0.0</string>
	<key>IOKitPersonalities</key>
	<dict>
		<key>Broadcom 802.11 PCI</key>
		<dict>
			<key>APRoamTrigger</key>
			<integer>-91</integer>
			<key>CFBundleIdentifier</key>
			<string>com.apple.driver.AirPortBrcm43xx</string>
			<key>IOClass</key>
			<string>AirPort_Brcm43xx</string>
			<key>IOMatchCategory</key>
			<string>acer5920g-wifi</string>
			<key>IONameMatch</key>
			<string>acer5920g,wifi</string>
			<key>IOProviderClass</key>
			<string>IOPCIDevice</string>
		</dict>
	</dict>
	<key>OSBundleLibraries</key>
	<dict>
		<key>com.apple.kpi.iokit</key>
		<string>8.0.0</string>
	</dict>
</dict>
</plist>
WKEOF
	cat > "$D/wifi104.sh" <<'WFEOF'
#!/bin/sh
# Acer 5920G extras: Wi-Fi on Mac OS X 10.4. Log: /Library/Logs/Acer5920G/wifi104.log
# tigerwifi-3 (31 Dec 2026): Apple's Wi-Fi driver froze the laptop within 2 seconds of its start (2 of 2, 31 Dec 17:24 and 17:26). SSDT-ARPT
# now names the card "acer5920g,wifi" on 10.4 and an entry in SMC5920G-Tiger holds it, so that driver doesn't start by itself; this job
# starts it once the desktop is up.
# The file "starting" is on the disk while it does: a start that froze leaves it there, and the next start comes up without Wi-Fi.
D="${WF104_DIR:-/Library/Application Support/Acer5920G/wifi104}"; LOG="${WF104_LOG:-/Library/Logs/Acer5920G/wifi104.log}"
M="$D/starting"
say() { echo "$(date '+%Y-%m-%d %H:%M:%S') wifi104: $*" >> "$LOG"; }
once() { tail -n 1 "$LOG" 2>/dev/null | grep -q -F -e "$*" || say "$*"; }
[ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 50000 ] && tail -n 100 "$LOG" > "$LOG.t" && mv "$LOG.t" "$LOG"
case "$(uname -r)" in (8.*) ;; (*) exit 0 ;; esac
if [ -f "$M" ]; then
	# the brightness driver may have been starting in the same minute: Wi-Fi is the likelier one, so brightness gets another try
	rm -f "$D/../backlight105/loading"
	once "Wi-Fi stays off: Tiger stopped the last time Wi-Fi was starting. Run Extras again from Install Acer EFI to try it again."
	exit 0
fi
ioreg -w 0 -l -c IOPCIDevice 2>/dev/null | grep -q '"name" = <"acer5920g,wifi"' || { once "no Wi-Fi card is waiting for this job"; exit 0; }
ioreg -w 0 2>/dev/null | grep -q '<class AirPort_Brcm43xx' && { once "nothing to do: Tiger started Wi-Fi by itself"; exit 0; }
v=$(kextstat 2>/dev/null | sed -n 's/.*as\.acer5920g\.SMC5920G (\([0-9.]*\).*/\1/p' | head -n 1)
echo "$v" | awk -F. '{ exit !($1 * 10000 + $2 * 100 + $3 >= 10610) }' || { once "Wi-Fi stays off: this start doesn't use SMC5920G 1.6.10 or later (${v:-none}), which leaves the card to Apple's driver"; exit 0; }
# wait for the desktop (Finder), not just for the login window: a graphics driver that stops does it before that, and neither may be taken for
# the other. No time limit, somebody may log in much later.
n=0
until ps -axww -o command 2>/dev/null | grep -q '/CoreServices/Finder.app/Contents/MacOS/Finde[r]'; do
	n=$((n + 1)); if [ $n -le 60 ]; then sleep 5; else sleep 15; fi
done
sleep 20
trap 'rm -f "$M"; exit 0' TERM INT HUP      # a normal restart in that minute is no freeze
echo "$v" > "$M" && sync || { once "Wi-Fi was not started: $D cannot be written (is the disk full?)"; rm -f "$M"; exit 0; }
sleep 5; sync; sleep 1
was=" $(ifconfig -l) "
kextload "$D/AirPort-Tiger-Late.kext" >> "$LOG" 2>&1 || { say "Wi-Fi was not started: its entry could not be loaded"; rm -f "$M"; exit 0; }
sleep 60 & wait $!
rm -f "$M"; sync
new=""; for i in $(ifconfig -l); do case "$was" in (*" $i "*) ;; (*) new="$new $i" ;; esac; done
if [ -n "$new" ]; then say "Wi-Fi is on:$new"; else say "Apple's Wi-Fi driver did not take the card"; fi
exit 0
WFEOF
	cat > "$P" <<PLEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.wifi104</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>$D/wifi104.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
</dict>
</plist>
PLEOF
	chown -R 0:0 "$D" "$P"; chmod -R u=rwX,go=rX "$D"; chmod 755 "$D/wifi104.sh"; chmod 644 "$P"
	plutil -lint "$P" "$D/AirPort-Tiger-Late.kext/Contents/Info.plist" >/dev/null || { rm -rf "$P" "$D"; echo "  The start-up job was not written correctly, so it was removed (is the disk full?). Run Extras again."; return 1; }
	echo "  Wi-Fi starts a moment after Tiger itself, from the next start. If the laptop ever freezes there, the start after it leaves Wi-Fi off."
}

# tigergfx-3 (31 Dec 2026; on request): Apple's graphics driver for the 5920G's
# GeForce 8600M GS on the 10.4.11 that runs now, fetched from Apple while somebody is here. Never in the run at a system's start: nothing fetches by itself.
tiger_graphics() {
	local o g="$EX/tiger-update/files/graphics/graphics.sh"
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	case "$(/bin/sh "$g" state 2>/dev/null)" in
	on) echo "  Apple's graphics driver is in already."; return 0 ;;
	plain) echo "  Tiger keeps its plain picture: Apple's graphics driver was tried on this laptop and didn't get through its start."; return 0 ;;
	off) echo "  Tiger keeps its plain 2D picture for now: Apple's graphics driver doesn't get through its start on this laptop yet."; return 0 ;;
	*) echo "  Not for this graphics card."; return 0 ;;
	esac
	o=$(mktemp /tmp/.acer5920g-gfx.XXXXXX) || return 1
	if /bin/sh "$g" on running / < /dev/null > "$o" 2>&1; then echo "  Apple's graphics driver is in. The next start uses it, and goes back to the plain picture by itself if it doesn't work."
	else echo "  Apple's graphics driver did not go in: $(tail -1 "$o")"; echo "  Tiger keeps its plain picture. With Ethernet connected, install Extras again."; fi
	rm -f "$o"
}

# 1529m: Spotlight indexes only the volume the running system started from. Every start of another release re-read
# the other systems' volumes (mds / mds_stores / mdworker were the busiest processes in four of five 28 Nov perf runs,
# 1,415 denied-read lines on 10.9.5 in 2.5 hours on 27 Nov), with the CPU already at its thermal limit.
# Where the setting lives: "mdutil -i off <volume>" is kept ON THAT VOLUME (.Spotlight-V100), so it would also hold
# when that volume is the one started. Hence the rule the start-up job follows:
#   - 1529v3 (10 Dec): it never switches another volume off (that made every system rebuild its own index at each
#     start); it only makes sure "/" is indexed and removes an old /.acer5920g-spotlight-off note from "/";
# Data drives, sticks, installer volumes and systems without these extras are never touched; a volume whose indexing
# is off by the owner's own choice has no note and stays off. Each mdutil call is cut off after 30 s. 10.5 - 10.14.
spotlight_own() {
	local D="/Library/Application Support/Acer5920G" P=/Library/LaunchDaemons/org.acer5920g.spotlight.plist
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	mkdir -p "$D" /Library/Logs/Acer5920G || return 1
	cat > "$D/spotlight-own-volume.sh" <<'SPEOF'
#!/bin/sh
# Acer 5920G extras (1529m): Spotlight indexes only the volume this system started from. Started by launchd at
# start-up and whenever a volume is mounted (org.acer5920g.spotlight). Log: /Library/Logs/Acer5920G/spotlight.log
#   undo:  sudo sh "/Library/Application Support/Acer5920G/spotlight-own-volume.sh" undo
#          (indexing on again for every volume this switched off, and the start-up job removed)
LOG=/Library/Logs/Acer5920G/spotlight.log
MARK=.acer5920g-spotlight-off
JOB=Library/LaunchDaemons/org.acer5920g.spotlight.plist
SELF="Library/Application Support/Acer5920G/spotlight-own-volume.sh"
mkdir -p /Library/Logs/Acer5920G
[ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 100000 ] && tail -n 200 "$LOG" > "$LOG.t" && mv "$LOG.t" "$LOG"
say() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$LOG"; }
# 2 Dec 2026 (A9, "Index is already changing state", 1 Dec): RunAtLoad and StartOnMount can start two runs at once,
# and the second one then asked mds to change a volume the first was still changing. One run at a time.
# 3 Dec 1529w (patterns 12): launchd throttled this job at every mount ("Throttling respawn", "Service only ran for N
# seconds"): a run that ends in under 10 s now waits out the rest of its 10 s. A launchd stop (TERM) ends the pending
# sleep too, so no stray "sleep" is left in the job's process group (10.5.8, 2 - 3 Dec).
# 1530 (deep pass A): StartOnMount also fired while the volumes were unmounted at shutdown: nothing to do then
ps -axco command 2>/dev/null | grep -q -x -e shutdown -e reboot -e halt && [ "$1" != undo ] && exit 0
T0=$(date +%s); s=
nap() { sleep "$1" & s=$!; wait $s; s=; }
fin() { [ "$1" = undo ] && return; d=$(( $(date +%s) - T0 )); [ $d -lt 10 ] && nap $((10 - d)); }
trap '[ -n "$s" ] && kill $s 2>/dev/null; exit 0' TERM
LOCK=/tmp/.acer5920g-spotlight.lock
[ -d "$LOCK" ] && [ -n "$(find "$LOCK" -maxdepth 0 -mmin +10 2>/dev/null)" ] && rmdir "$LOCK" 2>/dev/null
mkdir "$LOCK" 2>/dev/null || { say "another run is busy: this one left it alone"; fin; exit 0; }
trap 'rmdir "$LOCK" 2>/dev/null; fin "$1"' EXIT
md() {            # mdutil, cut off after 30 s (1529w: polled, so no watchdog "sleep" outlives it)
	/usr/bin/mdutil "$@" >> "$LOG" 2>&1 &
	p=$!; n=0
	while kill -0 $p 2>/dev/null; do
		[ $n -ge 30 ] && { kill $p 2>/dev/null; break; }
		nap 1; n=$((n + 1))
	done
	wait $p
}
# 1530b (on request): the other systems on this system's own disk stay hidden in
# the Finder sidebar (nobrowse), so each user's Desktop gets an "Other Systems" folder with one link per other system
# ("<volume> (Mac OS X 10.7.5)" -> /Volumes/<volume>). Only links this job made are ever removed (listed in the folder's
# .acer5920g-othersys), and only once their volume is gone; nothing else in the folder is touched. "undo" removes them.
OSM=.acer5920g-othersys
# deadvol1 (28 Dec logs, 8730G: a stick pulled out without ejecting it, its volumes read again 18 minutes later, then the
# laptop stopped): only volumes that mount still lists on a disk that is still there are looked at. Network shares never.
lim() {           # lim <seconds> <command>: what it prints; 1 when it does not end in time (a stuck one is not waited for)
	lt=$(($1 * 5)); shift; lo=$(mktemp /tmp/.acer5920g-lim.XXXXXX) || return 1
	"$@" > "$lo" 2>/dev/null < /dev/null &
	lp=$!
	while kill -0 $lp 2>/dev/null; do
		[ $lt -gt 0 ] || { kill -9 $lp 2>/dev/null; rm -f "$lo"; return 1; }
		sleep 0.2; lt=$((lt - 1))
	done
	wait $lp; lr=$?; cat "$lo"; rm -f "$lo"; return $lr
}
vols() {          # the volumes that are safe to read, one a line
	/sbin/mount 2>/dev/null | sed -n 's#^/dev/\(disk[0-9][0-9s]*\) on \(/Volumes/.*\) (.*$#\1 \2#p' | while IFS= read -r l; do
		vd=${l%% *}; vp=${l#* }
		if [ -b "/dev/$vd" ] && lim 15 diskutil info "$vd" | grep -q 'Device Node' && lim 10 ls "$vp" > /dev/null; then echo "$vp"
		else say "volume ${vp##*/}: its disk ($vd) is gone or does not answer, left alone"; fi
	done
}
othersys() {
	ow=$(diskutil info / 2>/dev/null | awk -F': *' 'tolower($1) ~ /part of whole/ { print $2; exit }')
	rd=$(stat -f %d / 2>/dev/null); want=
	if [ "$1" != undo ] && [ -n "$ow" ]; then
		while IFS= read -r v; do
			[ -d "$v" ] && [ ! -L "$v" ] || continue
			[ "$(stat -f %d "$v" 2>/dev/null)" = "$rd" ] && continue
			[ -f "$v/System/Library/CoreServices/SystemVersion.plist" ] || continue
			[ -d "$v/System/Installation" ] || [ -f "$v/BaseSystem.dmg" ] || ls -d "$v"/Install*.app > /dev/null 2>&1 && continue
			df -l "$v" > /dev/null 2>&1 || continue
			[ "$(diskutil info "$v" 2>/dev/null | awk -F': *' 'tolower($1) ~ /part of whole/ { print $2; exit }')" = "$ow" ] || continue
			pv=$(lim 10 defaults read "$v/System/Library/CoreServices/SystemVersion" ProductVersion) && [ -n "$pv" ] || continue      # the next run makes the link, with the right name
			case "$pv" in 10.[0-7]|10.[0-7].*) os="Mac OS X" ;; 10.[89]|10.[89].*|10.1[01]|10.1[01].*) os="OS X" ;; *) os=macOS ;; esac
			want="$want$(basename "$v") ($os ${pv:-?})/$v
"
		done <<VLEOF
$(vols)
VLEOF
	fi
	for h in /Users/*; do
		case "${h##*/}" in Shared|Guest|.*) continue ;; esac
		[ -d "$h/Desktop" ] && [ ! -L "$h/Desktop" ] || continue
		hu=$(stat -f %u "$h" 2>/dev/null); [ -n "$hu" ] && [ "$hu" -ge 500 ] || continue
		F="$h/Desktop/Other Systems"
		[ -e "$F" ] && [ ! -f "$F/$OSM" ] && F="$h/Desktop/Other Systems (Acer5920G)"
		[ -e "$F" ] && [ ! -f "$F/$OSM" ] && continue
		if [ -f "$F/$OSM" ]; then                                   # ours: drop links whose volume is gone (or all, for undo)
			: > "$F/$OSM.new"
			while IFS= read -r n; do
				[ -n "$n" ] && [ -L "$F/$n" ] || continue
				if [ "$1" = undo ] || [ ! -e "$F/$n" ]; then rm -f "$F/$n" && say "other systems: removed $F/$n"
				else echo "$n" >> "$F/$OSM.new"; fi
			done < "$F/$OSM"
			mv -f "$F/$OSM.new" "$F/$OSM"
		fi
		[ -n "$want" ] && {
			[ -d "$F" ] || { mkdir "$F" && chown "$hu" "$F" && : > "$F/$OSM" && say "other systems: made $F"; } || continue
			echo "$want" | while IFS= read -r w; do
				[ -n "$w" ] || continue
				n=${w%%/*}; t=${w#*/}
				[ -e "$F/$n" ] || [ -L "$F/$n" ] && continue
				ln -s "$t" "$F/$n" && chown -h "$hu" "$F/$n" && echo "$n" >> "$F/$OSM" && say "other systems: linked $F/$n -> $t"
			done
			chown "$hu" "$F/$OSM"
		}
		# nothing of ours left in it (and nothing of the user's): the folder goes
		if [ -f "$F/$OSM" ] && [ ! -s "$F/$OSM" ] && [ -z "$(ls -A "$F" | grep -v -x -e "$OSM" -e .DS_Store)" ]; then
			rm -f "$F/$OSM" "$F/.DS_Store"; rmdir "$F" && say "other systems: removed the empty $F"
		fi
	done
}
if [ "$1" = undo ]; then
	othersys undo
	for v in / /Volumes/*; do
		if [ -f "$v/.metadata_never_index" ] && [ ! -f "$v/$JOB" ] && { [ -d "$v/System/Installation" ] || [ -f "$v/BaseSystem.dmg" ] || ls -d "$v"/Install*.app > /dev/null 2>&1; }; then
			rm -f "$v/.metadata_never_index" "$v/$MARK"; say "undo: installer volume $v indexed again"; continue
		fi
	done   # 1529v3: other systems' volumes are never touched (each switches its own indexing on again when started)
	if grep -q "# acer5920g-nobrowse" /etc/fstab 2>/dev/null; then                  # 1530: the nobrowse lines (10.7 / 10.8 and 10.9 - 10.11), old and new (-2)
		{ grep -v "# acer5920g-nobrowse" /etc/fstab > /etc/fstab.acer5920g; true; } && mv /etc/fstab.acer5920g /etc/fstab && say "undo: other systems' volumes shown in the Finder again from their next mount"
	fi
	rm -f "/$JOB"
	say "undo: start-up job removed"; echo "Spotlight start-up job removed. Other systems with these extras keep theirs until you undo it there too."
	launchctl remove org.acer5920g.spotlight 2>/dev/null
	exit 0
fi
# usbmaker-3 (26 Dec logs, 10.9.5): the lines below were also written for opened install DVDs and installer images. "rw" is
# refused on a read-only image, so every later opening of it failed ("unable to mount /dev/disk3s3", "no mountable file
# systems"), here and in USB Installer Maker. A line only has the UUID, so all lines from before this fix go, once; the ones
# that belong here are written again below with the new tag (-2). Before the mds wait: images open again at once.
if grep -q "# acer5920g-nobrowse " /etc/fstab 2>/dev/null; then
	n=$(grep -c "# acer5920g-nobrowse " /etc/fstab)
	{ grep -v "# acer5920g-nobrowse " /etc/fstab > /etc/fstab.acer5920g; true; } && mv /etc/fstab.acer5920g /etc/fstab \
		&& say "$n older hide line(s) removed: they could keep install DVDs and installer images from opening"
fi
othersys                                                     # 1530b: before the mds wait, which can end the run
[ "$(uname -r | cut -d. -f1)" = 8 ] && exit 0                # 1530b (on request): 10.4 gets only the folder
# 2 Dec 2026 (log pass A9): at start-up mds was not ready yet ("client check-in failed", "-400 unknown indexing state",
# Lion 2 Dec) and "indexing on again" was logged all the same. Wait for mds (up to 2 minutes), act only on the state
# mdutil -s reports, and keep the note until "on" is confirmed, so the next start or mount tries again.
st() { /usr/bin/mdutil -s "$1" 2>&1 | tr '\n' ' '; }
i=0
until case "$(st /)" in *[Ii]ndexing\ enabled*|*[Ii]ndexing\ disabled*) true ;; *) false ;; esac; do
	i=$((i + 1)); [ $i -ge 12 ] && { say "mds did not answer in 2 minutes: nothing changed this time"; exit 0; }
	nap 10
done
# 1529q (on request): the volume this system runs from is ALWAYS indexed, note or
# not. The 1529m script logged "indexing on again" and removed the note even when mdutil had failed (401, "search level
# transitioning", 1 Dec 17:41 on 10.9.5), which left / off with no note, and a volume without a note was never touched.
case "$(st /)" in
	*[Ii]ndexing\ enabled*) ;;
	*) md -i on / ;;
esac
case "$(st /)" in
	*[Ii]ndexing\ enabled*) [ -f "/$MARK" ] && say "own volume: indexing on again (an older version of this job had switched it off)"
		rm -f "/$MARK"                                            # 1529v3: the old note, on "/" only
		say "own volume: $(st /)" ;;
	*) say "own volume: indexing still off ($(st /)); tried again at the next start or mount" ;;
esac
# 1529v3 (10 Dec logs, owner: other systems' volumes stay mounted): this job never switches another volume off. Spotlight keeps that switch ON the volume, so every system later found its own volume off, switched it on
# and rebuilt its whole index at every start (mds 5 - 13 min, 97 C on 10.9.5). Each system now indexes the others
# once and then only updates them. The only other volumes touched are installers (.metadata_never_index, below).
ROOTDEV=$(stat -f %d / 2>/dev/null)
VL=$(vols)                                                   # asked again: the wait for mds can take 2 minutes
while IFS= read -r v; do
	[ -d "$v" ] || continue
	[ -L "$v" ] && continue                                       # the started volume's own entry in /Volumes
	[ "$(stat -f %d "$v" 2>/dev/null)" = "$ROOTDEV" ] && continue  # never the volume this system runs from
	[ -f "$v/System/Library/CoreServices/SystemVersion.plist" ] || continue      # a Mac OS X system
	# 3 Dec 1529t (audit P2): installer sticks (INST106..1011, OS X Base System) were indexed at every mount (load 12
	# on 10.9.5). An installer never needs an index: .metadata_never_index keeps mds off it (undo removes it again).
	if [ -d "$v/System/Installation" ] || [ -f "$v/BaseSystem.dmg" ] \
	   || ls -d "$v"/Install*.app > /dev/null 2>&1; then
		[ -f "$v/.metadata_never_index" ] && continue
		touch "$v/.metadata_never_index" 2>/dev/null && say "installer volume $v: never indexed (.metadata_never_index)"
	fi
done <<VLEOF
$VL
VLEOF
# 1530 (deep pass, on request): Lion's and Mountain Lion's mds cannot read a 10.9+
# Spotlight index (store version 10): 10.7's mds crashed on it ("failed assertion 'parents[i] > 0'") and both reset it.
# On Darwin 11 - 12 only, each 10.9+ system volume gets a nobrowse line in this system's own /etc/fstab: from the next
# mount it is still mounted and writable, but not shown in the Finder. Undo (below) removes only these tagged lines.
# 1530 (log pass C SP1, on request): the other way round too - 10.9 - 10.11 rewrote
# Lion's and Mountain Lion's own stores to version 10 (10.8 09:48:58 "invalid store version 10", then a full re-index),
# so on Darwin 13 - 15 each 10.5 - 10.8 system volume gets the same tagged line. Local volumes only (df -l), never /.
# missed-1 (log pass F, 10 Dec: Leopard indexes the other systems' volumes): on Darwin 9 every other local system volume
# gets the same tagged line (no other release shares Leopard's store version); installers are left alone, and the
# Desktop "Other Systems" folder still links each one (they stay mounted and writable).
# usbmaker-3: only a system that can really be written to: never an installer (any release), a disk image, or anything
# mounted read-only (a DVD), because "rw" in its line keeps it from ever being mounted again.
D0=$(uname -r | cut -d. -f1)
case "$D0" in 9|11|12|13|14|15)
	while IFS= read -r v; do
		[ -d "$v" ] && [ ! -L "$v" ] || continue
		[ "$(stat -f %d "$v" 2>/dev/null)" = "$ROOTDEV" ] && continue
		df -l "$v" > /dev/null 2>&1 || continue
		pv=$(lim 10 defaults read "$v/System/Library/CoreServices/SystemVersion" ProductVersion) || continue
		if [ -d "$v/System/Installation" ] || [ -f "$v/BaseSystem.dmg" ] || [ -f "$v/InstallESD.dmg" ] || [ -f "$v/.IAPhysicalMedia" ] || ls -d "$v"/Install*.app > /dev/null 2>&1; then continue; fi
		case "$D0:$pv" in 9:*) ;; 1[12]:10.[0-8]|1[12]:10.[0-8].*) continue ;; 1[345]:10.[5-8]|1[345]:10.[5-8].*) ;; 1[345]:*) continue ;; esac
		mount 2>/dev/null | grep -F " on $v (" | grep -q 'read-only' && continue
		i=$(diskutil info "$v" 2>/dev/null)
		echo "$i" | grep -E -i -q 'Protocol:[[:space:]]+Disk Image|Read[- ]Only( Volume| Media)?:[[:space:]]+Yes' && continue
		u=$(echo "$i" | awk -F': *' '/Volume UUID/ { print $2; exit }')
		[ -n "$u" ] || { say "volume $(basename "$v") ($pv): no volume UUID, not hidden"; continue; }
		grep -q "^UUID=$u " /etc/fstab 2>/dev/null && continue
		echo "UUID=$u none hfs rw,nobrowse # acer5920g-nobrowse-2 $pv" >> /etc/fstab \
			&& say "volume $(basename "$v") ($pv): hidden from this system's Finder from its next mount (nobrowse; its Spotlight index is another version than this system's)"
	done <<VLEOF
$VL
VLEOF
	;;
esac
exit 0
SPEOF
	cat > "$P" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.spotlight</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>/Library/Application Support/Acer5920G/spotlight-own-volume.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>StartOnMount</key>
	<true/>
	<key>ThrottleInterval</key>
	<integer>10</integer>
</dict>
</plist>
PL
	# 1530b: 10.4's launchd has no StartOnMount; WatchPaths on /Volumes starts the job when a volume comes or goes
	[ "$MINOR" = 4 ] && sed 's#^	<key>ThrottleInterval</key>#	<key>WatchPaths</key>\
	<array>\
		<string>/Volumes</string>\
	</array>\
	<key>ThrottleInterval</key>#' "$P" > "$P.t" && mv -f "$P.t" "$P"
	chown 0:0 "$D/spotlight-own-volume.sh" "$P" 2>/dev/null
	chmod 755 "$D/spotlight-own-volume.sh"; chmod 644 "$P"
	plutil -lint "$P" >/dev/null 2>&1 || { echo "  The Spotlight job was not set up: its file does not read back (the disk may be failing). Try again."; return 1; }
	launchctl unload "$P" 2>/dev/null
	launchctl load "$P" 2>/dev/null || echo "  The job starts at the next start-up."
	sleep 2
	[ -f /Library/Logs/Acer5920G/spotlight.log ] && tail -n 4 /Library/Logs/Acer5920G/spotlight.log | sed 's/^/  /'
	echo "  Other systems' volumes are left as they are (indexed once, then only updated), and installer volumes are never indexed."

	echo "  To undo it later: sudo sh \"$D/spotlight-own-volume.sh\" undo"
	return 0
}
# 1529p (3 Dec logs: KINGSTON SV300S37A480G, SandForce SF-2281, NCQ 32, TRIM on, 3 Gb/s = the ICH8M's limit): on a solid
# state boot disk, / is remounted with noatime at every start (no metadata write for each file read) and the disk never
# spins down on AC (disksleep 0; battery left as set; disksleep never blocks system sleep). SATA link power management
# stays off (ahcidisk=0x200; the SF-2281 froze after wake with it on, 14 Nov). Not an SSD: nothing is changed.
ssd_awake() {	# 10.4 / 10.5: any pmset write leaves a preset picked in Energy Saver, and its times with it: that choice stays
	if [ "$MINOR" -le 5 ] && pmset -g profiles 2>/dev/null | grep '^AC Power[[:space:]]*[0-9]' >/dev/null; then
		[ "$MINOR" != 4 ] || NOTHING="Energy Saver uses one of its own settings"
		echo "  Energy Saver uses one of its own settings on mains power, so the disk's sleep time was left as it is."; return 0
	fi
	pmset -c disksleep 0 || return 1
	echo "  On mains power the disk never sleeps now (pmset -c disksleep 0); the battery settings are unchanged."
}
ssd_tune() {
	local P=/Library/LaunchDaemons/org.acer5920g.noatime.plist i n d
	i="$(diskutil info / 2>/dev/null)"
	n="$(echo "$i" | awk -F': *' '/Media Name/ { print $2; exit }')"
	# ssdname-1 (31 Dec 2026): up to 10.6 that is the partition's name ("Leopard"), or nothing on 10.4, and no line says solid state. The
	# whole disk's own name is in the I/O Registry ("KINGSTON SV300S37A480G Media")
	d="$(mount | sed -n 's|^/dev/\(disk[0-9][0-9]*\)[^ ]* on / .*|\1|p' | head -1)"
	[ "$MINOR" -le 6 ] && [ -n "$d" ] && d="$(ioreg -w 0 -l 2>/dev/null | awk -v d="$d" '/\+-o .*<class IOMedia[,>]/ { m = $0; sub(/.*\+-o /, "", m); sub(/ *<class IOMedia[,>].*/, "", m); sub(/@[0-9a-f]*$/, "", m); sub(/ Media$/, "", m) } $0 ~ "\"BSD Name\" = \"" d "\"" { print m; exit }')" && [ -n "$d" ] && n="$d"
	if ! echo "$i" | grep -E -q 'Solid State: +Yes|Medium Type: +Solid State' && \
	   ! { [ "$MINOR" -le 6 ] && echo "$n" | grep -E -i -q 'ssd|solid|sv300|kingston s[a-z]+[0-9]|ocz-|crucial_ct|corsair force'; }; then
		echo "  The start-up disk (${n:-no name given}) is not reported as solid state, so nothing was changed."; NOTHING="the start-up disk is not a known SSD"; return 0
	fi
	echo "  Solid state start-up disk: $n"
	if [ "$MINOR" = 4 ]; then      # 10.4's kernel has no noatime (it came with 10.5)
		ssd_awake || return 1
		echo "  Mac OS X 10.4 can't mount a disk without access times, so that part is left out here."
		return 0
	fi
	# 1529x: HFS+ roots only (an APFS / sealed system volume refuses the remount; the job would only log failures)
	# X11 (23 Dec): 10.4's mount names no file system, so diskutil's "File System: Journaled HFS+" counts too
	{ mount | grep ' on / '; echo "$i" | grep 'File System'; } | grep -i -q 'hfs' || { echo "  The start-up volume is not HFS+ ($(mount | grep ' on / ' | sed 's/.*(\([^,]*\).*/\1/')), so noatime was left alone."; return 0; }
	mkdir -p /Library/Logs/Acer5920G
	cat > "$P" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.noatime</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>-c</string>
		<string>mkdir -p /Library/Logs/Acer5920G; if /sbin/mount -uwo noatime /; then r=ok; else r=failed; fi; echo "$(date '+%Y-%m-%d %H:%M:%S') noatime on /: $r ($(/sbin/mount | grep ' on / '))" &gt;&gt; /Library/Logs/Acer5920G/noatime.log</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
</dict>
</plist>
PL
	chown 0:0 "$P" 2>/dev/null; chmod 644 "$P"
	plutil -lint "$P" >/dev/null 2>&1 || { echo "  The noatime job was not set up: its file does not read back (the disk may be failing). Try again."; return 1; }
	launchctl unload "$P" 2>/dev/null
	launchctl load "$P" 2>/dev/null || echo "  The job starts at the next start-up."
	sleep 1
	mount | grep ' on / ' | sed 's/^/  /'
	pmset -c disksleep 0 || return 1
	echo "  On mains power the disk never sleeps now (pmset -c disksleep 0); the battery settings are unchanged."
	echo "  To undo it later: sudo launchctl unload $P; sudo rm $P; sudo pmset -c disksleep 10"
	return 0
}
sd_flavour_job() {   # sd-icons-2 (16 Dec): at every start, macOS on an SD card gets the SD picker icon (.contentFlavour on
	# SD-card volumes only; read-only or unmounted volumes are skipped; it never mounts or unmounts anything)
	local D="/Library/Application Support/Acer5920G/sd-flavour" P=/Library/LaunchDaemons/org.acer5920g.sdflavour.plist
	[ -f "$EX/sd-flavour.sh" ] || { echo "  The SD card icon job was not installed: sd-flavour.sh is missing from Extras. Open the disk image again and try again."; return 1; }
	mkdir -p "$D" /Library/Logs/Acer5920G && cp "$EX/sd-flavour.sh" "$D/" && chown -R 0:0 "$D" && chmod 755 "$D" "$D/sd-flavour.sh" || return 1
	cat > "$P" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.sdflavour</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/bash</string>
		<string>/Library/Application Support/Acer5920G/sd-flavour/sd-flavour.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>StandardOutPath</key>
	<string>/Library/Logs/Acer5920G/sd-flavour.log</string>
	<key>StandardErrorPath</key>
	<string>/Library/Logs/Acer5920G/sd-flavour.log</string>
</dict>
</plist>
PL
	chown 0:0 "$P" 2>/dev/null; chmod 644 "$P"
	plutil -lint "$P" >/dev/null 2>&1 || { echo "  The SD icon job was not set up: its file does not read back. Try again."; return 1; }
	bash -n "$D/sd-flavour.sh" || return 1
	echo "  At each start, macOS on an SD card gets the SD card icon in the boot picker."
	return 0
}
bt_coex() {      # 2.9.4 wrote bluetoothCoexMgmt Hybrid (owner: AirPods drop out and crackle). 1530: every 10.9.5 / 10.11.6 log
	# since still says "BTCOEXIST off" (kernel) and "BLUETOOTH COEX MGMT DISABLED" (airportd): the BCM4311 has no coexistence
	# wiring to the USB Bluetooth module, so the setting cannot work. Only the earlier value is taken out.
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights (/Library/Preferences is root's). Run Extras from Install Acer EFI."; return 0; }
	/usr/libexec/PlistBuddy -c "Delete :bluetoothCoexMgmt" /Library/Preferences/com.apple.airport.bt.plist >/dev/null 2>&1 || \
		defaults delete /Library/Preferences/com.apple.airport.bt bluetoothCoexMgmt 2>/dev/null
	echo "  (no Wi-Fi / Bluetooth coexistence on this Wi-Fi card: AspireSMC caps the AirPods bit pool on busy 2.4 GHz instead)"
	NOTHING="not available on this Wi-Fi card"
	return 0
}
webcam_fix() {
	[ -x /usr/bin/python ] || { echo "  Skipped: this system has no /usr/bin/python."; NOTHING="this system has no Python"; return 0; }
	# 1529f: uvc-probe.py needs Python 2.6 (10.6+); on 10.4 / 10.5 the agent only failed three times at every login
	# 1529v: uvc-probe.py is Python 2.5-safe since 1529t (no b'' literals), so 10.5's Python 2.5 runs it too
	/usr/bin/python -c 'import sys; sys.exit(sys.version_info < (2, 5))' 2>/dev/null || { echo "  Skipped: this system's Python is older than 2.5."; NOTHING="this system's Python is older than 2.5"; return 0; }
	# 1529l: the staged run at start-up never loads the agent itself (28 Nov, 10.6.8 and 10.9.5: the owner was logged in
	# by then, so the "nobody is logged in" test passed and launchctl failed from the start-up context); launchd loads
	# it at the login
	asuser /bin/sh "$EX/webcam/install-webcam-autokick.command" E ${FB:+noload} && return 0
	# at start-up (staged): the agent is in place but cannot be loaded before a login - it loads at the next one
	[ -n "$FB" ] && [ -f "$H/Library/LaunchAgents/com.aspire5920g.uvc-autokick.plist" ] && { echo "  It loads at the next login."; return 0; }
	return 1
}
# 22 Dec uvcdisk1: 1529w's copy of UVC5920G.kext in /Library/Extensions is moved aside (never deleted). 10.9 refuses it
# (unsigned: "can't be loaded" alert, "invalid signature; omitting"), and OpenCore's copy stays loaded since 1.3.x, so
# the kernel keeps its match when the camera attaches again after a wake.
uvc_disk_retire() {
	local k="$R/Library/Extensions/UVC5920G.kext" d="$SUP/retired"
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	mkdir -p "$d" && mv "$k" "$d/UVC5920G.kext-$(date +%Y%m%d%H%M%S)" || return 1
	touch "$R/Library/Extensions"
	echo "  Moved $k to $d: the webcam driver in the EFI does its work."
}
if has fixes || has userfix; then      # 1529u: userfix = only the per-user ones (each further user of a staged run)
	SYSF=""; has fixes && SYSF=1
	# 2.9.7: the 5920G family's own fixes (its WiFi button, key map, webcam, panel, Wi-Fi card) stay off other laptops;
	# Bluetooth Setup Assistant off is for any of them (PS/2 or I2C keyboards and touchpads do not count as connected)
	A=""; [ "$MACHINE" = acer ] && A=1
	prog 70 "Setting up the laptop fixes…"
	if [ -z "$SYSF" ]; then :
	elif [ -z "$A" ]; then skip "WiFi button sync daemon (for the 5920G family's WiFi button, SMC5920G)"
	elif [ "$MINOR" -ge 6 ] && [ "$MINOR" -le 7 ]; then step "WiFi button sync daemon" /bin/sh "$EX/install-acer-wifi-sync.command"
	else skip "WiFi button sync daemon (10.6 / 10.7)"; fi
	prog 74 "Setting up the launch keys…"
	if [ -z "$A" ]; then skip "Launch keys (for the 5920G family's key map; LaptopSMC's keys work in AspireSMC)"
	elif [ "$MINOR" -ge 6 ]; then step "Launch keys (e key: AspireSMC pane, little-man key: lock screen)" asuser /bin/sh "$EX/install-launch-keys.command"
	else skip "Launch keys (10.6+)"; fi
	prog 78 "Setting up the webcam fix…"
	# 1529v: on 10.5 - 10.10 UVC5920G 1.3.4 / UVC5920G-Leopard prime the camera themselves; the agent's re-commit under
	# the app only broke the stream there, so it is not installed and an older one goes. 10.11 keeps it.
	# tiger-cam-1x: 10.4 joins them. Its Python has no ctypes, so the agent's installer only failed there; UVC5920G-Tiger primes.
	if [ -z "$A" ]; then skip "Webcam picture fix (for the 5920G family's Crystal Eye webcam)"
	elif [ "$MINOR" -ge 4 ] && [ "$MINOR" -le 10 ]; then
		if [ -f "$H/$UVCAG" ]; then step "Webcam re-negotiation agent removed (Mac OS X 10.$MINOR: the webcam driver primes the camera itself)" webcam_agent_remove
		else skip "Webcam re-negotiation agent (Mac OS X 10.$MINOR: the webcam driver primes the camera itself)"; fi
	else step "Webcam picture fix (auto re-negotiation agent)" webcam_fix; fi
	[ -n "$SYSF" ] && [ -d "$R/Library/Extensions/UVC5920G.kext" ] && step "Old webcam driver copy in /Library/Extensions: moved aside (the one in the EFI is used)" uvc_disk_retire
	# 1530 (payload-1530 kqueue): OpenCore now patches kqueue_scan_continue on 10.9.5; the old hand-installed
	# KQueueScanContinuePatch kext is moved aside (never deleted) once this boot shows the patch in place. Darwin 13 only.
	[ -n "$SYSF" ] && [ -z "$TGT" ] && [ "$MINOR" = 9 ] && [ $ROOT = 1 ] && { [ -e /Library/Extensions/KQueueScanContinuePatch.kext ] || ls /Library/LaunchDaemons/*KQueueScanContinuePatch*.plist >/dev/null 2>&1; } &&
		step "Old KQueueScanContinuePatch kext and its loader: moved aside once OpenCore's kqueue patch is seen (now or at the next start)" /bin/bash "$EX/retire-kqueue-kext.sh"
	prog 82 "Installing the display colour profiles…"
	if [ -n "$A" ]; then step "Display colour profiles (pick one in Displays > Color)" asuser /bin/sh "$EX/color-profiles/install-color-profiles.command" "$MODEL"   # a8730g color2
	else skip "Display colour profiles (made for the 5920G's panel)"; fi
	if [ -n "$SYSF" ]; then
	case "$MODEL.$MINOR" in (a8730g.8|a8730g.9|a8730g.1[0123])       # a8730g-47: up to 10.13, Apple's last driver for this card
		if retina_8730_can; then step "Retina sizes for the built-in display (1280 to 1920 wide)" retina_8730
		else skip "Retina sizes for the built-in display (this macOS protects their folder: Install Acer EFI adds them from OS X 10.10 or earlier)"; fi ;;
	esac
	case "$MODEL.$MINOR" in (a5920g.[789]|a5920g.1[0123]|a8730g.[789]|a8730g.1[0123]) step "Graphics speed choice (off until picked in the pane)" gpuclk_put ;; esac
	case "$MINOR" in ([6789]) step "Modern secure connections switch (off until switched on in the pane)" systemtls_put ;; esac
	prog 86 "Naming the internal display…"
	if [ -z "$A" ]; then skip "Internal display name (for the 5920G's panel)"
	elif case "$MODEL" in a8730g*) : ;; *) false ;; esac; then skip "Internal display name (for the 5920G's panel, this laptop has another one)"
	elif [ "$MINOR" -ge 11 ] && [ "$MINOR" -le 14 ] && ! { touch "/System/Library/Displays/Contents/Resources/Overrides/.5920g-w$$" 2>/dev/null && rm -f "/System/Library/Displays/Contents/Resources/Overrides/.5920g-w$$"; }; then
		# 1529f (27 Nov logs, 10.11.6): with System Integrity Protection on, the overrides folder cannot be written, and
		# this step FAILED at every start-up, which marked the whole run as failed. It is a choice of the system, not a fault.
		skip "Internal display name (System Integrity Protection is on, so OS X keeps its own name for the panel)"
	elif [ -f "$EX/display-name/install-display-name.command" ] && [ "$MINOR" -ge 6 ]; then
		step "Internal display name (Color LCD)" /bin/sh "$EX/display-name/install-display-name.command"
	else skip "Internal display name (10.6+)"; fi
	prog 90 "Checking the VoodooHDA preference pane…"
	if [ "$MINOR" -lt 6 ] || [ "$MINOR" -gt 15 ]; then skip "VoodooHDA preference pane (10.6 - 10.15)"
	else
		# 2 Dec 2026 (owner): only where the installed config loads VoodooHDA on this release (hda_used, machine-kind.sh);
		# with no config to read, only where VoodooHDA is running now. 1529n: an unused pane is removed (below).
		HDA_WHY="Extras/machine-kind.sh is missing"; hda_used "$MINOR"; hr=$?
		hp="${TGT:-}/Library/PreferencePanes/VoodooHDA.prefPane"
		if [ "$MACHINE" = mac ]; then hr=1; HDA_WHY="a real Mac: its own sound"; fi
		if [ $hr = 0 ] || { [ $hr = 2 ] && [ -z "$TGT" ] && mk_class VoodooHDADevice; }; then
			echo "VoodooHDA pane: $HDA_WHY."; step "VoodooHDA preference pane" /bin/sh "$EX/install-voodoohda-prefpane.command"
		else
			[ $hr = 2 ] && HDA_WHY="$HDA_WHY, and VoodooHDA is not running here"
			echo "VoodooHDA pane skipped: $HDA_WHY."; skip "VoodooHDA preference pane ($HDA_WHY)"
			# 1529n (owner, 2 Dec 23:25): a pane an older run left where this release does not use VoodooHDA goes
			if [ $hr = 1 ] && [ "$MACHINE" != mac ] && { [ -d "$hp" ] || [ -d "${H:-$HOME}/Library/PreferencePanes/VoodooHDA.prefPane" ]; }; then
				step "VoodooHDA preference pane removed (this release does not use VoodooHDA)" hda_pane_remove "${TGT:-}" "$H"
			fi
		fi
	fi
	prog 94 "Turning off Bluetooth Setup Assistant at login…"
	step "Bluetooth Setup Assistant off at login (the built-in keyboard and touchpad are not USB or Bluetooth)" bt_assistant_off
	prog 97 "Removing the old Wi-Fi / Bluetooth coexistence setting…"
	if [ -n "$A" ]; then step "Wi-Fi / Bluetooth coexistence (not available on this Wi-Fi card; earlier Hybrid setting removed)" bt_coex
	else skip "Wi-Fi / Bluetooth coexistence (measured on the 5920G family's Wi-Fi card only)"; fi
	prog 98 "Setting up Spotlight indexing…"
	if [ -z "$A" ] || [ -n "$TGT" ]; then skip "Spotlight: only this system's own volume (set on each 5920G system by its own run)"
	elif [ "$MINOR" = 4 ]; then step "Other Systems folder on the Desktop (links to the other systems on this disk)" spotlight_own
	elif [ "$MINOR" -ge 5 ] && [ "$MINOR" -le 14 ]; then step "Spotlight: only this system's own volume is indexed (the other systems' volumes are left to their own systems)" spotlight_own
	else skip "Spotlight: only this system's own volume (10.5 - 10.14)"; fi
	prog 99 "Tuning the start-up disk…"
	if [ -n "$TGT" ]; then skip "SSD: noatime + no disk sleep on AC (set on each system by its own run)"
	elif [ "$MINOR" -ge 15 ]; then skip "SSD: noatime (10.4 - 10.14; from 10.15 the system volume is read-only)"
	else step "SSD: / mounted noatime at start-up, no disk sleep on AC (only if the start-up disk is solid state)" ssd_tune; fi
	if [ -n "$TGT" ]; then skip "SD card picker icon job (set on each system by its own run)"
	else step "SD card picker icon at each start (SD-card volumes only)" sd_flavour_job; fi
	fi
fi
if has fixes && [ -n "$A" ] && [ "$MINOR" -ge 7 ] && [ "$MINOR" -le 11 ] && [ -z "$TGT" ]; then
	step "Ethernet, sound and brightness drivers loaded at start-up when OpenCore could not link them (10.7 - 10.11)" family_loader
fi
if has fixes && [ -n "$A" ] && [ "$MINOR" -ge 6 ] && [ -z "$TGT" ]; then
	step "Ethernet is en0 and Wi-Fi en1 (App Store / iCloud use en0)" en0_ethernet
fi
if has fixes && [ -n "$A" ] && [ -z "$TGT" ] && { [ "$MINOR" = 4 ] || [ "$MINOR" = 5 ]; }; then
	case "$MODEL" in (''|a5920*) step "Screen brightness on 10.$MINOR (loaded after each login)" leo_backlight ;; esac
	case "$MINOR$FB $(sw_vers -productVersion) $MODEL" in ('4 10.4.11 '|'4 10.4.11 a5920'*)
		[ -f "$EX/tiger-update/files/graphics/graphics.sh" ] && step "Full graphics on 10.4.11 (GeForce 8600M GS)" tiger_graphics ;; esac
	[ "$MINOR" != 4 ] || case "$MODEL" in (''|a5920*) step "Wi-Fi on 10.4 (started a moment after Tiger itself)" tiger_wifi ;; esac
fi
# 1529ab (audit): not on another system from here (that makes this system's kextd rebuild its cache)
if [ -f "$EX/machine-kind.sh" ] && [ -z "$TGT" ] && ! has userfix; then step "Kext lists of this system written again" kext_folders_fresh; fi
# 1529v (cloud): Lion on OpenCore boots prelinked even with KernelCache=Mkext, and IOAudioFamily was in its kernelcache
# only by chance (no sound). A code-free anchor kext in Lion's /S/L/E (OSBundleRequired Root, needs IOAudioFamily) makes
# Lion's own kextcache always include it. Here on Lion: placed, cache rebuilt and checked by the script. On another
# system's Lion volume (1529v, kext_tools research kextd-foreign.md): this system's kextd (10.8+) leaves a volume alone
# while <vol>/private/var/run/installd.commit.pid names a live process, so that file is put in place first (atomic
# rename, then 6 s for kextd to see it); after the writes Lion's kernelcache gets an mtime newer than its S/L/E and
# mach_kernel (kc_stamp, machine-kind.sh), so no kextd rebuilds it with another release's kextcache. Lion's kcheal job (touch S/L/E +
# kextcache -u /) rebuilds it at Lion's next start.
# (foreign_guard_on / foreign_guard_off / kc_stamp: machine-kind.sh)
lion_anchor() {
	[ $ROOT = 1 ] || { echo "  Skipped: this step needs administrator rights. Run Extras from Install Acer EFI."; return 1; }
	local sle="$R/System/Library/Extensions/Acer5920G-LionAudioAnchor.kext"
	# 1529v3 (10 Dec, Lion's first start: "not in Extras" after Mavericks had placed it): a copy already in place is kept
	if [ -d "$sle" ] && { [ ! -d "$EX/Acer5920G-LionAudioAnchor.kext" ] || diff -r "$EX/Acer5920G-LionAudioAnchor.kext" "$sle" >/dev/null 2>&1; } &&
	   [ "$(/usr/libexec/PlistBuddy -c 'Print :OSBundleRequired' "$sle/Contents/Info.plist" 2>/dev/null)" = Root ]; then
		echo "  $sle is already in place and was kept (kcheal rebuilds the cache with it)."; return 0
	fi
	[ -d "$EX/Acer5920G-LionAudioAnchor.kext" ] || { echo "  The audio anchor was not placed: Acer5920G-LionAudioAnchor.kext is missing from Extras. Open the disk image again and try again."; return 1; }
	[ "$(/usr/libexec/PlistBuddy -c 'Print :OSBundleRequired' "$EX/Acer5920G-LionAudioAnchor.kext/Contents/Info.plist" 2>/dev/null)" = Root ] ||
		{ echo "  The audio anchor was not placed: its kext has no OSBundleRequired Root, so kextcache would leave it out. Open the disk image again and try again."; return 1; }
	if [ -z "$TGT" ]; then /bin/sh "$EX/install-lion-audio-anchor.command" /; return $?; fi
	local k="$R/System/Library/Extensions/Acer5920G-LionAudioAnchor.kext" rc=0
	type kc_stamp >/dev/null 2>&1 || { echo "  The audio anchor was not placed: Extras/machine-kind.sh is missing. Open the disk image again and try again."; return 1; }
	foreign_guard_on "$R" || { echo "  The audio anchor was not placed: this system's kextd could not be held off $R. Try again in a minute."; return 1; }
	{ rm -rf "$k" && { ditto --nopreserveHFSCompression "$EX/Acer5920G-LionAudioAnchor.kext" "$k" 2>/dev/null || ditto "$EX/Acer5920G-LionAudioAnchor.kext" "$k"; } && chown -R root:wheel "$k"; } || rc=1
	if [ $rc = 0 ]; then
		find "$k" -type d -exec chmod 755 {} \; ; find "$k" -type f -exec chmod 644 {} \;
		diff -r "$EX/Acer5920G-LionAudioAnchor.kext" "$k" >/dev/null || { echo "  The copy of the audio anchor does not match Extras (the disk may be failing). Check it with Disk Utility."; rc=1; }
	fi
	[ $rc = 0 ] && { kc_stamp "$R" || rc=1; }
	foreign_guard_off "$R"
	[ $rc = 0 ] && echo "  Placed $k: Lion rebuilds its kernel cache at its next start, and has sound from the start after that."
	return $rc
}
# for another system's Lion volume the fixes are staged for its start (WANT has no "fixes" here), so the anchor goes now
if [ "$MACHINE" = acer ] && [ "$MINOR" = 7 ] && { has fixes || [ -n "$TGT" ]; }; then
	step "Lion sound: audio anchor kext in Lion's /System/Library/Extensions" lion_anchor
fi
# 1529i: the kernel cache step, last (the steps above can make OS X rebuild its cache themselves)
if has fixes && [ -n "$A" ] && { [ "$MINOR" = 10 ] || [ "$MINOR" = 11 ]; } && [ -z "$TGT" ]; then
	prog 99 "Rebuilding the kernel cache…"
	k=""
	for f in com.apple.iokit.IOAudioFamily com.apple.iokit.IOGraphicsFamily com.apple.iokit.IONetworkingFamily; do
		kextstat -b "$f" 2>/dev/null | grep -q "$f" || k="$k ${f##*.}"
	done
	# 1529l (28 Nov 01:26, 10.11.6): Ethernet was loaded and the step was skipped, but OpenCore had not linked
	# ACPIBacklight ("Dependency com.apple.iokit.IOGraphicsFamily was not found": no brightness control, DSMOS after
	# 107 s). Each of the two drivers needs its own family in the cache, so both must be loaded to skip.
	if kextstat 2>/dev/null | grep -q -i 'BCM5722D' && kextstat 2>/dev/null | grep -q -i 'ACPIBacklight'; then skip "Kernel cache (the Ethernet and brightness drivers are loaded: the cache has the driver families)"
	elif [ -n "$k" ]; then skip "Kernel cache (not loaded right now:$k - run Extras/rebuild-kernel-cache.command after a normal start)"
	else step "Kernel cache with the driver families (Ethernet, sound, brightness: from the next restart)" kernel_cache; fi
fi
# 1529u: another system rebuilds its own kernel cache at its next start, the way its release does it (kc_invalidate,
# machine-kind.sh); this system's kextcache is never run on it
if [ -n "$TGT" ] && [ -f "$EX/machine-kind.sh" ] && [ "$MACHINE" != mac ]; then   # 1529v3: a real Mac's own kextd does it
	step "Kernel cache of $(basename "$TGT") kept from this system's kextd ($(osname "$V"))" kc_invalidate "$TGT" "$R" "$V"
	step "Kernel cache of $(basename "$TGT") rebuilt and checked by that system at its next starts" kc_heal_stage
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
if [ -z "$TGT" ] && [ -z "$FB" ] && [ "$MINOR" -ge 6 ] && [ "$MINOR" -le 11 ]; then
	prog 99 "Waiting for the kernel cache to finish…"
	step "Kernel cache finished before you restart" kc_settle
fi
if [ $RC = 0 ]; then prog 100 "Extras set up."; else prog 100 "Some extras were not set up: see the Summary."; fi
echo
echo "Summary:$DONE"
echo
[ -n "$AMBLOCK" ] && echo "Not installed: macOS App Management blocked an app in Applications. Allow Terminal (or Install Acer EFI) in System Settings > Privacy & Security > App Management and run Extras again, or drag the app from Extras into Applications."
w="Every extra for $MACHINE_DESC is set up and checked."; case "$DONE" in *"
  skipped "*) w="Every extra that fits this system is set up and checked. The skipped ones are in the list above." ;; esac
[ $RC = 0 ] && echo "$w" || echo "Some extras were not set up: each failed step's lines above say why. Fix that and run Extras again; the other steps are kept."

exit $RC
