#!/bin/sh
# Acer Aspire 5920G - installs, in one go, everything of the EFI zip that lives inside Mac OS X, so the menu bar app,
# the preference pane and the EFI installer work without this folder afterwards:
#   1. AspireSMC (menu bar) + the AspireSMC preference pane    Extras/install-acer5920g-monitor.command
#   2. EFI installer (Terminal script + the Install Acer EFI window app) + log collectors
#      -> /Library/Application Support/Acer5920G/EFI-Installer
#      (the pane's / menu bar app's "Install EFI...", "USB Installer..." and "Collect Logs" buttons: a copy of EFI/,
#      RELEASE/, TIGER/, LEOPARD/, MOUNTAINLION-ELCAPITAN/, SIERRA-TAHOE/, LAPTOPS/ (15 Nov: every laptop's configs),
#      alt-configs/, LEGACY-BOOT/ and the scripts: install-efi, make-installer-usb, collect-all-logs / -boot-logs / -perf)
#   3. WiFi button <-> AirPort power sync daemon (10.6 / 10.7)          Extras/install-acer-wifi-sync.command
#   4. power settings for sleep and wake (hibernatemode 0, womp 0, ...) Extras/setup-sleep.command
#   5. VoodooHDA preference pane                                        Extras/install-voodoohda-prefpane.command
#   6. launch keys: frees F18 for the blue e key, Mission Control on F9  Extras/install-launch-keys.command
# Each step is the same script you can run on its own; a step that fails does not stop the others.
# Run in Mac OS X as yourself: double-click it, or  sh install-all-extras.command  (asks for your password once).
# 10.6 / 10.7: all six.  10.8 - 10.11: 1, 2, 4, 5, 6 (SMC5920G, which the WiFi daemon talks to, is a 10.6 / 10.7 kext).
# 10.4 / 10.5 (2.8): 1 (the 32-bit AspireSMC, one universal pane), 2 and 4. 10.12 - 15: 1, 2, 4, 5, 6; 11 - 26: 1, 2, 4, 6
# (VoodooHDA is not used there; macOS 11+ is counted as 10.16+ below, so no 10.x check mistakes 13.6 for 10.6).
# 2.8: Install Acer EFI.app (top of the zip) installs the same things in one window: Extras... or "Then install the
# extras" (Extras/install-acer-extras.command, as root, one password).
# 2.9.7 (on request): Extras/machine-kind.sh says what this
# machine is, and each step goes only where it is for - the Aspire 5920G family (the 5920G, the LAPTOPS models): all of
# them; another laptop (a MORE-LAPTOPS model or any OpenCore PC): AspireSMC + pane, the EFI installer (with MORE-LAPTOPS:
# all 114 when the disk has room, else its own EFI), the sleep settings (the NVRAM hook only where its EFI emulates
# NVRAM), Bluetooth Setup Assistant off, the VoodooHDA pane where VoodooHDA is loaded; a real Mac: AspireSMC + pane and
# the EFI installer, its own settings stay. The old Wi-Fi / Bluetooth coexistence setting (Hybrid) is removed (1530: the card has none).
osname() {  # deep2-osname: Apple's name for a release
	case "$1" in 10.[0-7]|10.[0-7].*) echo "Mac OS X $1" ;; 10.[89]|10.[89].*|10.1[01]|10.1[01].*) echo "OS X $1" ;;
	'') echo "Mac OS X" ;; *) echo "macOS $1" ;; esac; }
HERE="$(cd "$(dirname "$0")" && pwd)"
EX="$HERE/Extras"
SUP="${EFI5920G_SUP:-/Library/Application Support/Acer5920G}"     # test hook
[ "$(id -u)" != 0 ] || { echo "The extras were not set up: this script was started as root, but the menu bar app belongs to your own account. Double-click install-all-extras.command, or use Install Acer EFI (Extras…). Nothing was changed."; exit 1; }
[ -d "$EX" ] || { echo "The extras were not set up: the Extras folder is not next to this script. Open the disk image again and start it from there. Nothing was changed."; exit 1; }
V="$(sw_vers -productVersion 2>/dev/null)"
MAJOR="$(echo "$V" | cut -d. -f1)"
MINOR="$(echo "$V" | cut -d. -f2)"
case "$MAJOR$MINOR" in ''|*[!0-9]*) echo "The extras were not set up: the Mac OS X version could not be read (\"$V\"). The system may be damaged; check it with Disk Utility. Nothing was changed."; exit 1 ;; esac
[ "$MAJOR" -ge 11 ] && MINOR=$((MAJOR + 5))      # macOS 11 = 10.16 ... 26 = 10.31: every check below is on 10.x numbering
TOP="$HERE"                                      # (machine-kind.sh reads LAPTOPS/ and MORE-LAPTOPS/models.txt there)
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
	MACHINE=pc; MODEL=""; MODEL_DIR=""; EMUNVRAM=1; MACHINE_DESC="a PC (not known)"      # 1529v: pc, as install-acer-extras
	MACHINE_WHY="Extras/machine-kind.sh is missing: no Acer-only extras"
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
	[ -n "$THIS_EGG" ] && n=$THIS_EGG
	[ "${1:-}" = lower ] && case $n in Lappy) ;; *) n="this ${n#This }" ;; esac
	echo "$n"
}
case "$MACHINE" in acer|xps9550) THIS_KIND=laptop ;; mac) THIS_KIND=mac ;; *) THIS_KIND=hack ;; esac   # (machine-kind.sh: no ioreg again)
# 10 Dec (XPS thread): on the XPS 15 9550 with its own pane or XPSSMC.app, the Acer Collect Logs.app is left out: the XPS
# pane opens only a copy whose Info.plist names collect-xps-logs, and carries its own as the fallback
XPSPANE=""; [ "$MACHINE" = xps9550 ] && { [ -d /Library/PreferencePanes/XPSSMC.prefPane ] || [ -d "$HOME/Library/PreferencePanes/XPSSMC.prefPane" ] || [ -d /Applications/XPSSMC.app ]; } && XPSPANE=1
THIS_EGG=""; this=$(this_name lower)
echo "Setting up the extras on $this, $(osname "$V")…"
echo "This machine is $MACHINE_DESC ($MACHINE_WHY)."
# 1529u (on request): every Mac OS X system on
# this machine gets its extras, each for its own release (Extras/install-acer-extras.command with EFI5920G_TARGET: its
# own kexts / app / pane variants, its users' login items, its power settings file, its start-up jobs, its kernel cache;
# what needs that system running is staged and done once at its next start). EFI5920G_ALL=1 / 0 answers without asking.
ALL="${EFI5920G_ALL:-}"
if [ -z "$ALL" ]; then
	ALL=1
	if [ -t 0 ]; then
		echo "Which systems should get the extras?"
		echo "  1) Every Mac OS X system on $this, this one and the others"
		echo "  2) Only this system ($(osname "$V"))"
		printf 'Type 1 or 2, or press Return for 1: '
		read a
		[ "$a" = 2 ] && ALL=0
	fi
fi
echo "Your administrator password is needed once, to copy the extras into the system folders."
sudo -v || { echo "The extras were not set up: no administrator password was given. Start the script again and type your password when asked. Nothing was changed."; exit 1; }
# keep the sudo timestamp fresh while the steps run
# X12 (23 Dec): 10.4 / 10.5's sudo has no -n; -S with no input renews a valid ticket there and never asks in the background
( while kill -0 $$ 2>/dev/null; do
	if [ "$MINOR" -le 5 ]; then sudo -S -v </dev/null >/dev/null 2>&1; else sudo -n -v 2>/dev/null; fi
	sleep 30
done ) &
KEEP=$!
disown "$KEEP" 2>/dev/null      # no "Terminated ( while kill ... )" job report when it is stopped at the end
DONE=""; FAILED=""
step() {         # name command...
	NAME="$1"; shift
	echo
	echo "${NAME}…"
	rc=0
	"$@" || rc=$?
	if [ $rc = 0 ]; then DONE="$DONE
  set up  $NAME"; echo "STEP $NAME OK rc=0"
	elif [ $rc = 77 ]; then FAILED=1; DONE="$DONE
  not installed  $NAME (macOS App Management blocked AspireSMC.app: allow Terminal in System Settings > Privacy & Security > App Management, or drag it into Applications)"; echo "STEP $NAME FAIL rc=$rc"
	else FAILED=1; DONE="$DONE
  failed  $NAME (its lines above say why)"; echo "STEP $NAME FAIL rc=$rc"
	fi
}
skip() { DONE="$DONE
  skipped $1"; }

# 2.9.4: Extras/ goes into the copy as well, so the installed Install Acer EFI.app can run "Then install the extras"
# 2.9.7: MORE-LAPTOPS (the 114 more laptops' ready EFIs, about 440 MB) comes along whole when the disk has room for it
# and 2 GB to spare; with less room a MORE-LAPTOPS laptop keeps just its own EFI, the others go without it. Checked file
# by file (sizes; Install EFI checks each file's SHA-1 again when it puts an EFI together).
more_lst() { ( cd "$1" && find . -type f ! -name .DS_Store ! -name '._*' | sort | xargs ls -ln | awk '{ print $5, $NF }' ); }
more_one() {        # more_one <MORE-LAPTOPS> <new MORE-LAPTOPS>: this laptop's EFI only
	[ -n "$MODEL_DIR" ] && [ -f "$1/$MODEL_DIR/$MODEL/manifest.txt" ] || return 1
	sudo mkdir -p "$2/$MODEL_DIR" "$2/pool" || return 1
	awk -F '\t' -v id="$MODEL" '$1 == id' "$1/models.txt" | sudo tee "$2/models.txt" >/dev/null || return 1
	sudo cp "$1/assemble-efi.sh" "$2/" && sudo cp -R "$1/$MODEL_DIR/$MODEL" "$2/$MODEL_DIR/" || return 1
	MN=0
	while read -r MSHA MSIZE MREL; do
		[ -n "$MSHA" ] || continue
		MP=$(echo "$MSHA" | cut -c1-2)
		sudo mkdir -p "$2/pool/$MP" && sudo cp "$1/pool/$MP/$MSHA" "$2/pool/$MP/" || return 1
		[ "$(ls -ln "$2/pool/$MP/$MSHA" | awk '{ print $5 }')" = "$MSIZE" ] || { echo "The copy of $MREL has the wrong size (the disk may be full or failing). Free some space and try again."; return 1; }
		MN=$((MN + 1))
	done < "$1/$MODEL_DIR/$MODEL/manifest.txt"
	echo "MORE-LAPTOPS: only this laptop's own EFI ($MODEL, $MN files, each checked), as there is no room for all of them."
}
more_support() {    # more_support <new EFI-Installer folder>
	MSRC="$HERE/MORE-LAPTOPS"
	[ -f "$MSRC/models.txt" ] && [ -f "$MSRC/assemble-efi.sh" ] || return 0     # (a zip without them)
	MNEED=$(du -sk "$MSRC" 2>/dev/null | cut -f1)
	MFREE=$(df -k "$1" 2>/dev/null | tail -1 | awk '{ print $4 }')
	case "$MNEED" in ''|*[!0-9]*) MNEED=0 ;; esac
	case "$MFREE" in ''|*[!0-9]*) MFREE=0 ;; esac
	if [ "$MNEED" -gt 0 ] && [ "$MFREE" -gt $((MNEED + 2097152)) ]; then
		sudo cp -R "$MSRC" "$1/" || { echo "MORE-LAPTOPS was not copied (is the disk full?). Free some space and try again."; return 1; }
		sudo find "$1/MORE-LAPTOPS" \( -name '._*' -o -name .DS_Store \) -exec rm -f {} \; 2>/dev/null
		sudo chmod -R u+rwX,go+rX,go-w "$1/MORE-LAPTOPS"     # (owner-only modes from the zip: readable for the check)
		[ "$(more_lst "$MSRC")" = "$(more_lst "$1/MORE-LAPTOPS")" ] || { echo "The copy of MORE-LAPTOPS does not match the package (the disk may be full or failing). Free some space and try again."; return 1; }
		echo "MORE-LAPTOPS: the ready EFIs of all $(grep -c . "$MSRC/models.txt") laptops ($((MNEED / 1024)) MB), every file checked."
	elif { [ "$MACHINE" = pc ] || [ "$MACHINE" = xps9550 ]; } && [ -n "$MODEL_DIR" ]; then
		more_one "$MSRC" "$1/MORE-LAPTOPS" || { echo "This laptop's EFI was not copied from MORE-LAPTOPS (see the line above)."; return 1; }
	else
		echo "MORE-LAPTOPS left out: $((MFREE / 1024)) MB free, and it needs $((MNEED / 1024)) MB plus 2 GB to spare."
	fi
	return 0
}
# 2: the EFI tree and the scripts, copied whole into a new folder, then swapped in (an interrupted copy never
# replaces a working one). Root-owned, readable by everyone; install-efi.command asks for sudo itself when it writes.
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
		[ -d "$o" ] && [ ! -L "$o" ] && [ -f "$o/install-efi.command" ] && [ -d "$o/Extras" ] || continue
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
install_support() {
	for f in install-efi.command make-installer-usb.command collect-all-logs.command LEGACY-BOOT/boot; do
		[ -e "$HERE/$f" ] || { echo "The EFI installer was not copied: $f is missing from this folder. Open the disk image again and try again."; return 1; }
	done
	# 2.9.7: the macOS 15+ zip has SIERRA-TAHOE/ but not EFI/ (the 10.6 / 10.7 tree): either tree will do
	[ -f "$HERE/EFI/OC/config.plist" ] || [ -f "$HERE/SIERRA-TAHOE/EFI/OC/config.plist" ] || \
		{ echo "The EFI installer was not copied: this folder has no EFI tree (EFI/ or SIERRA-TAHOE/). Open the disk image again and try again."; return 1; }
	NEW="$SUP/.EFI-Installer.new"
	sudo mkdir -p "$SUP" || return 1
	sudo chown -R 0:0 "$SUP" 2>/dev/null; sudo chmod -R go-w "$SUP" 2>/dev/null   # 10 Dec: root-owned for Collect Logs
	rescue_packs "$SUP/EFI-Installer" "$NEW" sudo || return 1
	sudo rm -rf "$NEW" || return 1
	gone_clear sudo
	room_check "$HERE" "$SUP" || return 1
	sudo mkdir "$NEW" || return 1
	for f in EFI RELEASE TIGER LEOPARD MOUNTAINLION-ELCAPITAN SIERRA-TAHOE LAPTOPS alt-configs LEGACY-BOOT Extras tests README.md \
	         README-macOS15+.txt install-efi.command install-all-extras.command collect-boot-logs.command collect-perf.command collect-all-logs.command \
	         collect-radio-diag.command collect-mediakeys-test.command collect-trackpad-test.command \
	         collect-ethernet-diag.command wake-diag.command make-installer-usb.command \
	         fix-leopard-installer.command 5920G-installer-diag.sh; do
		[ -e "$HERE/$f" ] || continue
		if [ "$f" = Extras ] && [ -n "$SLIM$NOWEB" ]; then extras_slim "$HERE/Extras" "$NEW" sudo; else sudo cp -R "$HERE/$f" "$NEW/"; fi || { echo "$f was not copied (is the disk full?). Free some space and try again."; sudo rm -rf "$NEW"; return 1; }
	done
	more_support "$NEW" || { sudo rm -rf "$NEW"; return 1; }
	# ui7j3: the pane's VT-d tab reads these two here, also when MORE-LAPTOPS itself was left out (too little room)
	for f in MORE-LAPTOPS/devices.txt MORE-LAPTOPS/devopt.awk; do
		[ -f "$HERE/$f" ] && [ ! -f "$NEW/$f" ] || continue
		sudo mkdir -p "$NEW/MORE-LAPTOPS" && sudo cp "$HERE/$f" "$NEW/$f" || { echo "$f was not copied (is the disk full?). Free some space and try again."; sudo rm -rf "$NEW"; return 1; }
	done
	# 19 Nov: the window app for the stick maker lives next to the scripts it drives (the pane's USB Installer button opens it)
	# 21 Nov: so does the window installer (Install Acer EFI.app: the pane's Install EFI button opens it)
	# 2.8: both apps are at the top of the zip now (Extras/ before)
	for app in "USB Installer Maker.app" "Install Acer EFI.app"; do
		src="$HERE/$app"; [ -d "$src" ] || src="$EX/$app"
		[ -d "$src" ] || continue
		sudo cp -R "$src" "$NEW/" || { echo "$app was not copied (is the disk full?). Free some space and try again."; sudo rm -rf "$NEW"; return 1; }
	done
	# 1529v3b: Collect Logs.app (the pane's Collect Logs button opens it; it runs the six collectors above) and its arm64
	# copy in Apple Silicon/, from Extras/
	# 1530: and the arm64 Install Acer EFI / USB Installer Maker (top-level Apple Silicon/), which the pane opens on Apple silicon
	for app in "Collect Logs.app" "Apple Silicon/Collect Logs.app" "Apple Silicon/Install Acer EFI.app" "Apple Silicon/USB Installer Maker.app" \
	           "Legacy Software Update.app"; do   # 1530d: the pane's Software Update Option-click
		case "$app" in *"Collect Logs.app") [ -n "$XPSPANE" ] && continue ;; esac
		src="$HERE/$app"; [ -d "$src" ] || src="$EX/$app"
		[ -d "$src" ] || continue
		sudo mkdir -p "$NEW/$(dirname "$app")" && sudo cp -R "$src" "$NEW/$(dirname "$app")/" || { echo "$app was not copied (is the disk full?). Free some space and try again."; sudo rm -rf "$NEW"; return 1; }
	done
	sudo find "$NEW" \( -name '._*' -o -name .DS_Store \) -exec rm -f {} \; 2>/dev/null
	sudo chown -R root:admin "$NEW" && sudo chmod -R u+rwX,go+rX,go-w "$NEW" && sudo chmod 755 "$NEW"/*.command || return 1
	# 1530e: no quarantine flag on our own installer copy (10.4 has no xattr; 10.5's has no -r)
	sudo xattr -dr com.apple.quarantine "$NEW" 2>/dev/null || sudo find "$NEW" -exec xattr -d com.apple.quarantine {} \; 2>/dev/null
	[ -z "$(find "$NEW" \( ! -perm -004 -o -perm -020 -o -perm -002 -o \( -type d ! -perm -001 \) \) -print 2>/dev/null | head -1)" ] || { echo "The EFI installer folder was not set up: some files could not be made readable for every user. Check the disk with Disk Utility and try again."; sudo rm -rf "$NEW"; return 1; }   # 10 Dec
	for f in EFI/OC/config.plist SIERRA-TAHOE/EFI/OC/config.plist install-efi.command make-installer-usb.command \
	         collect-all-logs.command; do
		[ -e "$HERE/$f" ] || continue
		cmp -s "$HERE/$f" "$NEW/$f" || { echo "The copy of $f does not match the package (the disk may be failing). Check it with Disk Utility and try again."; sudo rm -rf "$NEW"; return 1; }
	done
	if [ -f "$HERE/LAPTOPS/models.txt" ] && ! cmp -s "$HERE/LAPTOPS/models.txt" "$NEW/LAPTOPS/models.txt"; then
		echo "The copy of LAPTOPS does not match the package (the disk may be failing). Check it with Disk Utility and try again."; sudo rm -rf "$NEW"; return 1
	fi
	mark_new "$NEW" sudo && efi_inst_aside "$NEW" sudo && swap_in "$SUP/EFI-Installer" "$NEW" sudo || return 1
	old_copies sudo
	echo "Copied the EFI installer to $SUP/EFI-Installer ($(du -sh "$SUP/EFI-Installer" 2>/dev/null | cut -f1)), with the laptop configs."
	echo "Start it from the AspireSMC pane (Install EFI…); the USB Installer… and Collect Logs buttons of the pane and the"
	echo "menu bar app use the same copy."
}

A=""; [ "$MACHINE" = acer ] && A=1      # 2.9.7: the 5920G family's own fixes (WiFi button, keys, webcam, panel, Wi-Fi card)

for f in install-acer5920g-monitor.command install-acer-wifi-sync.command setup-sleep.command \
         install-voodoohda-prefpane.command install-launch-keys.command; do
	[ -f "$EX/$f" ] || echo "Extras/$f is missing from this folder, so its step will fail. Open the disk image again to get it."
done
XPSMON=""; [ "$MACHINE" = xps9550 ] && { [ -d "$EX/xps9550/apps/XPSSMC.app" ] || [ -d /Applications/XPSSMC.app ] || [ -f "$HOME/Library/LaunchAgents/org.xpssmc.monitor.plist" ]; } && XPSMON=1
# 10 Dec (owner: the Acer package ships XPSSMC's own pane and menu app for the XPS 9550): install-acer-extras' XPSSMC steps
# (pane, menu app, its login item in place of AspireSMC's, Collect Logs), the way install-xps-extras does them
if [ "$MACHINE" = xps9550 ] && [ -d "$EX/xps9550/apps/XPSSMC.app" ]; then
	step "XPSSMC pane, menu bar app, login item and Collect Logs" sudo /usr/bin/env EFI5920G_EXTRAS=xps EFI5920G_USER="$(id -un)" \
		EFI5920G_MACHINE="$MACHINE" EFI5920G_MODEL="$MODEL" EFI5920G_EMUNVRAM="$EMUNVRAM" /bin/bash "$EX/install-acer-extras.command"
fi
if [ -n "$XPSMON" ]; then echo "XPSSMC menu app present, AspireSMC login item skipped"; step "AspireSMC pane (XPSSMC menu app present: no AspireSMC menu item)" /bin/sh "$EX/install-acer5920g-monitor.command" pane
elif [ "$MINOR" -ge 4 ]; then step "AspireSMC + AspireSMC pane" /bin/sh "$EX/install-acer5920g-monitor.command"
else skip "AspireSMC + pane (10.4+)"; fi
# tvt3 (23 Dec): TV Tuner.app where this laptop has the tuner it drives (install-acer-extras does it)
if [ -f "$EX/tv-tuner/tv-tuner-step.sh" ] && ( ROOT=1; TGT=""; . "$EX/tv-tuner/tv-tuner-step.sh"; tv_wanted || tv_leftover ); then
	step "TV Tuner (for a built-in TV tuner)" sudo /usr/bin/env EFI5920G_EXTRAS=tv EFI5920G_USER="$(id -un)" \
		EFI5920G_MACHINE="$MACHINE" EFI5920G_MODEL="$MODEL" EFI5920G_EMUNVRAM="$EMUNVRAM" /bin/bash "$EX/install-acer-extras.command"
elif [ ! -f "$EX/tv-tuner/tv-tuner-step.sh" ]; then
	case "$MODEL" in (a8730g|a8730g-*) skip "TV Tuner (Extras/tv-tuner is missing: open the disk image again and try again)" ;; esac
fi
step "EFI installer + log collectors (/Library/Application Support/Acer5920G)" install_support
/bin/sh "$EX/Wallpapers/install-wallpapers.sh" check "$MODEL" "$MODEL_NAME" "$MACHINE_WHY" && \
	step "Acer wallpapers" sudo /bin/sh "$EX/Wallpapers/install-wallpapers.sh" install
if [ "$MINOR" -ge 5 ]; then      # vtfull37: the full VacuumTube from 10.5 on (Tiger later)
	step "VacuumTube" sudo /usr/bin/env EFI5920G_EXTRAS=vacuumtube EFI5920G_USER="$(id -un)" \
		EFI5920G_MACHINE="$MACHINE" EFI5920G_MODEL="$MODEL" EFI5920G_EMUNVRAM="$EMUNVRAM" /bin/bash "$EX/install-acer-extras.command"
fi
if [ "$MACHINE" = mac ]; then           # 2.9.7: a real Mac keeps its own power and system settings
	skip "Sleep / wake settings, NVRAM hook and the laptop fixes (a real Mac: its own settings stay)"
fi
# xpshib4 (22 Dec): the XPS 15 9550 uses plain sleep; hibmode.sh off also removes the old hibernate-policy daemon
xps_hib_policy() {
	local X="$EX/xps9550" D="/Library/Application Support/XPSSMC" bad= f
	[ -f "$X/hibmode.sh" ] && [ -f "$X/xps-hibtest.sh" ] || { echo "The XPS sleep scripts are missing from Extras/xps9550. Open the disk image again and try again."; return 1; }
	if [ -L "$D" ]; then echo "$D is a link, so nothing was copied."; bad=1
	elif ! { sudo mkdir -p "$D" && sudo chown root:wheel "$D" && sudo chmod 755 "$D"; }; then echo "The sleep scripts could not be copied."; bad=1
	else
		for f in xps-hibtest.sh hibmode.sh; do    # the old one stays until the new one is checked: the test's start-up job needs it
			sudo rm -f "$D/$f.new" && sudo cp "$X/$f" "$D/$f.new" && sudo chown root:wheel "$D/$f.new" && sudo chmod 755 "$D/$f.new" \
				&& cmp -s "$X/$f" "$D/$f.new" && sudo mv -f "$D/$f.new" "$D/$f" || { sudo rm -f "$D/$f.new"; echo "The sleep scripts could not be copied."; bad=1; }
		done
		[ -n "$bad" ] || sudo rm -f "$D/xps-hibernate-policy.sh"
	fi
	sudo /bin/bash "$X/hibmode.sh" off || bad=1    # also after a failed copy
	[ ! -e /Library/LaunchDaemons/org.xpssmc.hibernate-policy.plist ] || { echo "The old hibernation helper could not be removed."; return 1; }
	[ "$(pmset -g custom | awk '/^Battery/ { b = 1 } b && $1 == "hibernatemode" { print $2; exit }')" = 0 ] || { echo "macOS did not accept the sleep settings."; return 1; }
	[ -z "$bad" ] || return 1
	echo "Checked: hibernation is off (sleep only)."
}
# 19 Nov: OpenDuet's NVRAM is memory only; OpenCore's own hook writes it to the EFI partition at logout / shutdown, so
# System Preferences > Startup Disk (and Ctrl+Enter in the picker) set the default system for the next start
nvram_hook() {
	[ -f "$EX/emulated-nvram/Launchd.command" ] || { echo "NVRAM saving was not set up: Extras/emulated-nvram is missing from this folder. Open the disk image again and try again."; return 1; }
	# 1529g, as install-acer-extras.command since 27 Nov: the same version already installed and active is left alone
	# (a reinstall stops the running saver, and its mount of the EFI partition then fails with "Resource busy"), and a
	# busy partition gets two more tries 10 s apart
	local HK=/Library/PrivilegedHelperTools/org.acidanthera.nvramhook.helper n=0
	if sudo test -f "$HK" && sudo cmp -s "$HK" "$EX/emulated-nvram/Launchd.command" &&
	   { nd=nvramdump; [ "$(uname -r | cut -d. -f1)" -lt 10 ] && [ -f "$EX/emulated-nvram/nvramdump32" ] && nd=nvramdump32; sudo cmp -s /Library/PrivilegedHelperTools/org.acidanthera.nvramhook.nvramdump.helper "$EX/emulated-nvram/$nd"; } &&
	   { sudo launchctl list 2>/dev/null | grep -q 'org\.acidanthera\.nvramhook\.daemon' ||
	     [ "$(sudo defaults read com.apple.loginwindow LogoutHook 2>/dev/null)" = "$HK" ]; }; then
		echo "This version is already installed and active, so it was left as it is."
		return 0
	fi
	while :; do
		( cd "$EX/emulated-nvram" && /bin/bash ./Launchd.command install )
		sudo test -f "$HK" && return 0
		n=$((n + 1))
		[ $n -ge 3 ] && return 1
		echo "Not installed yet (the EFI partition may have been busy). Trying again in 10 seconds ($n of 2)…"
		sleep 10
	done
}
# 1529v (log pass O1): the agent is for the Crystal Eye only. One left by an older run on another machine goes (iMac12,1,
# 24 Nov: it re-negotiated the FaceTime HD camera 05ac:850b every 2 s)
if [ -z "$A" ] && [ -f "$HOME/Library/LaunchAgents/com.aspire5920g.uvc-autokick.plist" ]; then
	step "Webcam agent removed (it is for the 5920G family's Crystal Eye webcam only)" /bin/sh "$EX/webcam/install-webcam-autokick.command" remove
fi
if [ "$MACHINE" != mac ]; then
	if [ "$EMUNVRAM" = 1 ]; then step "NVRAM saved at shutdown (Startup Disk choice, volume; OpenCore's Launchd.command)" nvram_hook
	else skip "NVRAM hook (not needed: this laptop's UEFI firmware keeps NVRAM itself)"; fi
	if [ "$MACHINE" = xps9550 ]; then step "XPS 15 9550 sleep settings (hibernation off)" xps_hib_policy
	elif [ -n "${HPX360:-}" ]; then skip "Sleep / wake power settings (HP EliteBook x360 1030 G4: LaptopSMC and its firmware handle power)"
	else step "Sleep / wake power settings" sudo /bin/sh "$EX/setup-sleep.command"; fi
	# X8 (23 Dec): the laptop fixes for this system are install-acer-extras' own, as for the other systems below, so both
	# ways set up the same (this way had no Lion sound, en0, driver loading, kernel cache, Spotlight, SSD or SD icon step)
	step "Laptop fixes (sound, Ethernet, keys, webcam, colours and Bluetooth, where this laptop needs them)" sudo /usr/bin/env EFI5920G_EXTRAS=fixes \
		EFI5920G_USER="$(id -un)" EFI5920G_HOME="$HOME" EFI5920G_MACHINE="$MACHINE" EFI5920G_MODEL="$MODEL" \
		EFI5920G_EMUNVRAM="$EMUNVRAM" /bin/bash "$EX/install-acer-extras.command"
fi
# 1529u: the other systems. Unmounted Mac OS X partitions (HFS+, APFS) are mounted for this run (1530b: and stay mounted).
MOUNTED=""
if [ "$ALL" = 1 ]; then
	for d in $(diskutil list 2>/dev/null | awk '/Apple_HFS|APFS Volume/ && !/Recovery|Preboot|VM|Update|Apple_Boot/ { print $NF }'); do
		case "$d" in disk*s*) ;; *) continue ;; esac
		mount | grep -q "^/dev/$d " && continue
		diskutil mount "$d" >/dev/null 2>&1 && MOUNTED="$MOUNTED $d"
	done
	[ -n "$MOUNTED" ] && echo && echo "Mounted for this run:$MOUNTED."
	NOS=0
	for v in /Volumes/*; do
		[ -d "$v" ] && [ ! -L "$v" ] || continue                  # (this system's own entry in /Volumes is a link to /)
		[ -f "$v/System/Library/CoreServices/SystemVersion.plist" ] || continue
		# installer sticks and Base Systems are not installed systems
		if [ -d "$v/System/Installation" ] || [ -f "$v/BaseSystem.dmg" ] || ls -d "$v"/Install*.app >/dev/null 2>&1; then continue; fi
		tv=$(defaults read "$v/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null)
		tb=$(defaults read "$v/System/Library/CoreServices/SystemVersion" ProductBuildVersion 2>/dev/null)
		NOS=$((NOS + 1))
		step "Extras on $(basename "$v") ($(osname "$tv"))" sudo /usr/bin/env EFI5920G_TARGET="$v" EFI5920G_TARGET_VER="$tv" \
			EFI5920G_TARGET_BUILD="$tb" EFI5920G_USER="$(id -un)" EFI5920G_MACHINE="$MACHINE" EFI5920G_MODEL="$MODEL" \
			EFI5920G_EMUNVRAM="$EMUNVRAM" /bin/bash "$EX/install-acer-extras.command"
	done
	[ $NOS = 0 ] && skip "Other Mac OS X systems (none found on this machine)"
	# 1530b (on request): the systems mounted for this run stay mounted, so their
	# Desktop "Other Systems" links work (they are hidden from the Finder sidebar on 10.7 - 10.11 as before)
	[ -n "$MOUNTED" ] && echo "These stay mounted, for the Other Systems folder on the Desktop:$MOUNTED."
else
	skip "Other Mac OS X systems (only this one was chosen)"
fi
kill "$KEEP" 2>/dev/null
wait "$KEEP" 2>/dev/null
echo
echo "Summary:$DONE"
echo
if [ -n "$FAILED" ]; then echo "Some extras were not set up: each failed step's lines above say why. Keep this folder and run it again."
else echo "This folder is no longer needed: the app, the panes and the EFI installer are on $this now."; fi

if [ "$MACHINE" = acer ]; then echo "Restart once so the sleep settings, the WiFi daemon and the key changes start clean."
elif [ "$MACHINE" = pc ]; then echo "Restart once so the sleep settings start clean."; fi
[ -z "$FAILED" ]
