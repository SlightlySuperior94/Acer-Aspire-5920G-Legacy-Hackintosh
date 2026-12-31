#!/bin/sh
# Acer 5920G - power settings for reliable sleep and wake on Mac OS X 10.6 / 10.7 (works on later releases too:
# settings that a release does not have are skipped).
#
#  hibernatemode 0  plain RAM sleep. Safe sleep (3) writes a hibernation image and its wake path needs the
#                   boot-image NVRAM variable handed to the booter, which emulated NVRAM cannot save during sleep.
#                   The old /var/vm/sleepimage is deleted (frees RAM-sized disk space).
#  womp 0           no Wake-on-LAN: the BCM5787M's PME (GPE 0x09) is already kept from waking the machine in ACPI.
#  ring 0           no modem wake.        acwake 0  plugging in the charger does not wake it.
#  lidwake 1        opening the lid wakes. autorestart 0.  sms 0  no Sudden Motion Sensor in this laptop.
#  ttyskeepawake 1  an active Terminal/ssh session keeps it awake.   halfdim 1.
#  10.8+ only (skipped here): standby 0, autopoweroff 0, powernap 0, tcpkeepalive 0, proximitywake 0,
#                   darkwakes 0, networkoversleep 0.
# Sleep timers (sleep / displaysleep / disksleep) are left as you set them in Energy Saver.
#  27 Nov: battery check at start-up (/Library/LaunchDaemons/org.acer5920g.battery-check.plist). OS X's power manager
#                   (powerd) shows a battery only if it is there when powerd starts; on 10.11 the battery driver came
#                   27 - 95 s later, so there was no battery in the menu bar or Energy Saver all session. Once per start
#                   it waits up to 2 minutes for the battery; if powerd did not pick it up, powerd is restarted (launchd
#                   starts it again at once) and it then reads it. One line per start in
#                   /Library/Logs/Acer5920G/battery-check.log. It never keeps the laptop awake.
#
# Usage:  sh setup-sleep.command        apply (asks for your password)
#         sh setup-sleep.command undo   put back the power settings saved before the first run (then restart)
#
# 1529u: EFI5920G_TARGET=/Volumes/<system> (EFI5920G_TARGET_DATA = its Data volume on 10.15+, else the same) sets up
# ANOTHER installed system offline, as root: no pmset, no launchctl. The power settings are written straight into its
# SystemConfiguration/com.apple.PowerManagement.plist (Custom Profile, AC and battery: the same values as below, the
# 10.8+ ones only for 10.8+; sleep / displaysleep / disksleep untouched), its sleepimage is deleted and the battery check
# job is put in its /Library/LaunchDaemons (root:wheel 644), where launchd starts it at that system's next start.
osname() {  # deep2-osname: Apple's name for a release
	case "$1" in 10.[0-7]|10.[0-7].*) echo "Mac OS X $1" ;; 10.[89]|10.[89].*|10.1[01]|10.1[01].*) echo "OS X $1" ;;
	'') echo "Mac OS X" ;; *) echo "macOS $1" ;; esac; }
TV="${EFI5920G_TARGET:-}"; [ "$TV" = / ] && TV=""
TR=""; [ -n "$TV" ] && TR="${EFI5920G_TARGET_DATA:-$TV}"
PM="$TR/Library/Preferences/SystemConfiguration/com.apple.PowerManagement.plist"
# acer-hib6 (30 Dec 2026): where everyday hibernation is installed (5920G and 8730G: the job org.acer5920g.daily-hibernate or
# org.acer8730g.daily-hibernate), hibernatemode and /var/vm/sleepimage are that job's. This script and its battery check
# leave both alone there: the check had set hibernatemode 0 on battery 10 - 20 s after most starts (29 Dec logs).
hibjob() { [ -f "$TR/Library/LaunchDaemons/org.acer5920g.daily-hibernate.plist" ] || [ -f "$TR/Library/LaunchDaemons/org.acer8730g.daily-hibernate.plist" ]; }
BK="$PM.acer5920g-backup"
if [ "$(id -u)" != 0 ]; then
  [ -n "$TV" ] && { echo "The sleep settings were not written into $TV: that needs administrator rights. Use Install Acer EFI (Extras…) instead. Nothing was changed."; exit 1; }
  echo "Your administrator password is needed to change the power settings."
  exec sudo /bin/sh "$0" "$@"
fi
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
BCD="$TR/Library/LaunchDaemons/org.acer5920g.battery-check.plist"
BCS="$TR/Library/Application Support/Acer5920G/battery-check.sh"
if [ "$1" = undo ]; then
  echo "Putting back the power settings from before the first run…"
  if [ -f "$BK" ]; then cp -p "$BK" "$PM" && echo "Restored $PM from $BK. Restart to use them."; else echo "There is no saved copy ($BK), so the power settings were left as they are."; fi
  [ -f "$BCD" ] && { [ -z "$TV" ] && launchctl unload "$BCD" 2>/dev/null; rm -f "$BCD" "$BCS"; echo "Removed the battery check at start-up."; }
  exit 0
fi
[ -z "$TV" ] && { this=$(this_name lower); echo "Setting up sleep and wake on ${this}…"; }
[ -f "$PM" ] && [ ! -f "$BK" ] && cp -p "$PM" "$BK" && echo "Saved the current settings to $BK."
if [ -n "$TV" ]; then
  # pm_off "<plist key>" <value> into every profile dict that is there (and the Custom Profile ones, made if missing)
  TVER=$(defaults read "$TV/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null)
  TMJ=$(echo "$TVER" | cut -d. -f1); TMN=$(echo "$TVER" | cut -d. -f2)
  case "$TMJ$TMN" in ''|*[!0-9]*) echo "The sleep settings were not written into $TV: its Mac OS X version could not be read. The system there may be damaged; check it with Disk Utility. Nothing was changed."; exit 1 ;; esac
  [ "$TMJ" -ge 11 ] && TMN=$((TMJ + 5))
  echo "Writing the sleep and wake settings into $(basename "$TV") ($(osname "$TVER")), file ${PM}…"
  mkdir -p "$TR/Library/Preferences/SystemConfiguration" || exit 1
  KV="Hibernate Mode=0|Wake On LAN=0|Wake On Modem Ring=0|Wake On AC Change=0|Wake On Clamshell Open=1|Automatic Restart On Power Loss=0|Mobile Motion Module=0|TTYSPreventSleep=1|Display Sleep Uses Dim=1"
  [ "$TMN" -ge 8 ] && KV="$KV|Standby Enabled=0|AutoPowerOff Enabled=0|DarkWakeBackgroundTasks=0"
  [ "$TMN" -ge 9 ] && KV="$KV|TCPKeepAlivePref=0"
  hibjob && { KV=${KV#Hibernate Mode=0|}; echo "  Everyday hibernation is installed there: hibernatemode and the sleep image are left to it."; }
  PB=/usr/libexec/PlistBuddy
  if [ -x $PB ]; then
    for D in "Custom Profile:AC Power" "Custom Profile:Battery Power" "AC Power" "Battery Power"; do
      case "$D" in Custom*) $PB -c "Add :'Custom Profile' dict" "$PM" >/dev/null 2>&1
                            $PB -c "Add :'$(echo "$D" | sed 's/:/'"'"':'"'"'/')' dict" "$PM" >/dev/null 2>&1 ;;
                   *) $PB -c "Print :'$D'" "$PM" >/dev/null 2>&1 || continue ;; esac
      Q="'$(echo "$D" | sed 's/:/'"'"':'"'"'/')'"
      echo "$KV" | tr '|' '\n' | while IFS='=' read -r k v; do
        $PB -c "Set :$Q:'$k' $v" "$PM" >/dev/null 2>&1 || $PB -c "Add :$Q:'$k' integer $v" "$PM" >/dev/null 2>&1 || echo "  $D: $k could not be written (the staged start-up run sets it with pmset)."
      done
    done
  elif [ -x /usr/bin/python ]; then      # (a 10.4 system running this: no PlistBuddy; XML plists only)
    /usr/bin/python - "$PM" "$KV" <<'PYEOF' || echo "  The power settings could not be written here; the staged start-up run sets them with pmset."
import os, sys, plistlib
f, kv = sys.argv[1], sys.argv[2]
d = {}
if os.path.exists(f): d = plistlib.readPlist(f)
c = d.setdefault('Custom Profile', {})
for p in [c.setdefault('AC Power', {}), c.setdefault('Battery Power', {})] + [d[k] for k in ('AC Power', 'Battery Power') if k in d]:
    for e in kv.split('|'):
        k, v = e.split('=')
        p[k] = int(v)
plistlib.writePlist(d, f)
PYEOF
  else echo "  Neither PlistBuddy nor python is here, so the staged start-up run sets them with pmset."; fi
  chown 0:0 "$PM" 2>/dev/null; chmod 644 "$PM"
  [ -x $PB ] && ! hibjob && for D in "AC Power" "Battery Power"; do
    h=$($PB -c "Print :'Custom Profile':'$D':'Hibernate Mode'" "$PM" 2>/dev/null)
    [ "$h" = 0 ] && echo "  $D: hibernatemode 0, checked." || { echo "  $D: hibernatemode reads back as \"$h\", not 0 (the staged start-up run sets it again with pmset)."; RCF=1; }
  done
  # tiger-usual-1b: "emis" in its first block = asleep in it and not back yet, so open work may be in there; that system's next start clears it
  if dd if="$TR/private/var/vm/sleepimage" bs=512 count=1 2>/dev/null | LC_ALL=C grep emis >/dev/null; then echo "  The sleep image was kept: $TV may still be asleep in it. Its next start clears it."
  else hibjob || { rm -f "$TR/private/var/vm/sleepimage" && echo "  Removed $TR/private/var/vm/sleepimage (if there was one)."; }; fi
else
CAP="$(pmset -g cap 2>/dev/null) $(pmset -g custom 2>/dev/null)"
set_if() {   # key value
  if echo "$CAP" | grep -q -w "$1"; then
    pmset -a "$1" "$2" && echo "  $1 = $2"
  elif pmset -a "$1" "$2" >/dev/null 2>&1; then
    # 35 (23 Nov log, 10.9.5 "at start-up"): pmset -g cap lists a setting only once its driver has registered, so at
    # start-up womp / lidwake / darkwakes ... were all "skipped". pmset itself refuses a key the release does not know.
    echo "  $1 = $2 (written; pmset -g cap does not list it yet)"
  else
    echo "  $1: skipped, this release does not have it"
  fi
}

case "$(uname -r)" in 8.*|9.*) PRE=1 ;; *) PRE= ;; esac
if ! hibjob && [ -n "$PRE" ]; then   # tiger-sleepfile-1, 10.5 too from sleep-mains-1: before the first pmset -a, which drops a chosen preset
  say() { echo "  $*"; }; eval "$(sed -n '/^tfix() {/,/^}/p' "$0")"; tfix
fi
if hibjob; then echo "  hibernatemode: left to everyday hibernation, which is installed here"; else set_if hibernatemode 0; fi
set_if womp 0
set_if ring 0
set_if acwake 0
set_if lidwake 1
set_if autorestart 0
set_if sms 0
set_if ttyskeepawake 1
set_if halfdim 1
for k in standby autopoweroff powernap tcpkeepalive proximitywake darkwakes networkoversleep; do set_if $k 0; done
if ! hibjob && [ -f /var/vm/sleepimage ]; then rm -f /var/vm/sleepimage && echo "  Removed /var/vm/sleepimage."; fi
fi
# 27 Nov: the battery check at start-up (see the top)
mkdir -p "$TR/Library/Application Support/Acer5920G" "$TR/Library/LaunchDaemons"
cat > "$BCS" <<'SH'
#!/bin/sh
# battery-check.sh (Acer5920G, 27 Nov 2026; installed by setup-sleep.command): once per start, if the battery driver
# came after OS X's power manager (powerd) started, powerd does not show the battery at all (no menu bar battery, no
# Battery tab in Energy Saver): restart powerd once, launchd starts it again at once and it reads the battery then.
LOG=/Library/Logs/Acer5920G/battery-check.log
mkdir -p /Library/Logs/Acer5920G
say() { echo "$(date '+%d %b %H:%M:%S') battery-check: $*" >> "$LOG"; }
if [ -f "$LOG" ] && [ "$(wc -l < "$LOG")" -gt 300 ]; then tail -100 "$LOG" > "$LOG.tmp" && mv "$LOG.tmp" "$LOG"; fi
up() { sysctl -n kern.boottime 2>/dev/null | sed -n 's/^[^0-9]*sec = \([0-9]*\).*/\1/p'; }
B=$(up)
# 3 Dec 1529w (patterns 12): launchd's TERM (shutdown during the 2-minute wait) left the pending "sleep" behind as a
# stray process in the job's group (10.5.8). Sleeps run in the background and the TERM trap ends them.
s=
nap() { sleep "$1" & s=$!; wait $s; s=; }
trap '[ -n "$s" ] && kill $s 2>/dev/null; exit 0' TERM
# 1530 (deep pass B1): it ran twice per start on some systems; one run at a time
mkdir /tmp/.acer5920g-battery-check.lock 2>/dev/null || { say "another run is busy: this one left it alone"; exit 0; }
trap 'rmdir /tmp/.acer5920g-battery-check.lock 2>/dev/null' EXIT
# 1530 (deep pass B2): 10.5's battery driver publishes AppleACPIBatteryDevice (081302 ioreg), not AppleSmartBattery, so
# Leopard always waited the full 2 minutes and said "no battery driver"
# tiger-battcheck-1 (31 Dec 2026): 10.4's ioreg has no -r, so there every start said "no battery driver": the whole list is read
bat() {
  if [ "$(uname -r | cut -d. -f1)" = 8 ]; then ioreg -w 0 -l; else ioreg -rc AppleSmartBattery; ioreg -rc AppleACPIBatteryDevice; fi 2>/dev/null |
    grep '"BatteryInstalled" = Yes' >/dev/null
}
t8() { [ "$(uname -r | cut -d. -f1)" = 8 ]; }
# tiger-sleepfile-1 (31 Dec 2026), 10.4 only: a preset picked in Energy Saver brings hibernatemode 3 back, and with it a sleepimage
# as large as the memory. pmset always writes the custom profile and switches to it, so the preset's own timers go along.
# (setup-sleep takes this function out of its own text, so it stays one block from "tfix() {" to "}")
tfix() {
  local P D o s n t h k seen= left=
  P=$(pmset -g profiles 2>/dev/null); D=$(pmset -g disk 2>/dev/null)
  for o in b c; do
    s="AC Power"; [ $o = b ] && s="Battery Power"
    n=$(echo "$P" | sed -n "s/^$s[[:space:]][[:space:]]*\(-*[0-9][0-9]*\).*/\1/p" | head -1)
    [ -n "$n" ] || continue
    seen=1
    t=$( { if [ "$n" = -1 ]; then echo "=== Profile -1"; echo "$D"; else echo "$P"; fi; } |
      awk -v n="$n" -v s="$s:" '/^=== Profile/ { p = ($3 == n); f = 0; next } /:$/ { f = ($0 == s); next } p && f { print $1, $2 }')
    h=$(echo "$t" | awk '$1 == "hibernatemode" { print $2; exit }')
    k=; [ "$n" = -1 ] || k=$(echo "$t" | awk '$1 ~ /^(displaysleep|disksleep|sleep|halfdim)$/ && $2 ~ /^[0-9]+$/ { print $1, $2 }')
    k=$(echo $k)
    [ "${h:-0}" = 0 ] && continue
    if pmset -$o $k hibernatemode 0 >/dev/null 2>&1 &&      # read back: the write went to the custom profile, which is in use now
      [ "$(pmset -g disk 2>/dev/null | awk -v s="$s:" '/:$/ { f = ($0 == s); next } f && $1 == "hibernatemode" { print $2; exit }')" = 0 ]; then say "$s: hibernatemode was $h, now 0${k:+ (the timers of preset $n kept: $k)}"
    else say "$s: hibernatemode is $h and could not be set to 0"; left=1; fi
  done
  if [ "$seen$left" = 1 ] && [ -f /var/vm/sleepimage ] && [ ! -L /var/vm/sleepimage ]; then
    rm -f /var/vm/sleepimage && say "removed /var/vm/sleepimage, which is not used with hibernatemode 0"
  fi
}
bfix() {   # 3 Dec 1529t: setup-sleep's "pmset -a" runs before the battery profile exists, so 10.10 / 10.11 kept
           # hibernatemode 3 on battery (2 GB sleepimage; its wake needs NVRAM we cannot save). Write the battery profile here.
  # acer-hib6 (30 Dec 2026): not where everyday hibernation is installed. Its own job keeps hibernatemode and the image right
  if [ -f /Library/LaunchDaemons/org.acer5920g.daily-hibernate.plist ] || [ -f /Library/LaunchDaemons/org.acer8730g.daily-hibernate.plist ]; then
    say "everyday hibernation is installed: hibernatemode and the sleep image left to it"; return 0
  fi
  case "$(uname -r)" in 8.*|9.*) tfix; return 0 ;; esac      # presets in Energy Saver: 10.4 and 10.5 (10.4's pmset has no -g custom)
  # sleep-mains-1 (31 Dec 2026): mains as well, not only battery. The Mac model's own default is 3, and a new Energy Saver profile takes it
  local o s m bad= done=
  for o in b c; do
    s="AC Power"; m=mains; [ $o = b ] && { s="Battery Power"; m=battery; }
    pmset -g custom 2>/dev/null | awk -v s="$s:" '/:[ \t]*$/ { sub(/[ \t]*$/, ""); f = ($0 == s); next } f && $1 == "hibernatemode" && $2 + 0 > 0 { r = 1 } END { exit !r }' || continue
    if pmset -$o hibernatemode 0 >/dev/null 2>&1; then
      for k in standby autopoweroff; do pmset -$o $k 0 >/dev/null 2>&1; done
      done=1; say "$m profile had safe sleep on: set hibernatemode 0 (and standby / autopoweroff 0) on $m"
    else bad=1; say "$m profile has safe sleep on, and it could not be turned off"; fi
  done
  if [ "$done$bad" = 1 ] && [ -z "$bad" ] && [ -f /var/vm/sleepimage ] && [ ! -L /var/vm/sleepimage ]; then rm -f /var/vm/sleepimage; fi
}
i=0
while [ $i -lt 24 ]; do
  if bat; then
    nap 5
    if pmset -g ps 2>/dev/null | grep -q InternalBattery; then
      [ -n "$B" ] && t=" ($(( $(date +%s) - B )) s after start)"
      say "battery shown by OS X$t"
      bfix
      exit 0
    fi
    if killall powerd 2>/dev/null; then
      say "the battery is there but OS X's power manager does not show it (it started before the battery): restarting powerd"
    else say "the battery is there but OS X's power manager does not show it yet: looking once more"; fi   # up to 10.6 there is no powerd
    nap 10
    if pmset -g ps 2>/dev/null | grep -q InternalBattery; then say "battery shown by OS X now"
    else say "still no battery in pmset -g ps"; fi
    bfix
    exit 0
  fi
  i=$((i + 1))
  # 1530: no ACPI battery (PNP0C0A) at all after 30 s: a desktop, nothing to wait for
  [ $i = 6 ] && ! ioreg -l -p IODeviceTree 2>/dev/null | grep -q PNP0C0A && { say "no battery in the ACPI tables (a desktop): nothing to do"; t8 && bfix; exit 0; }
  nap 5
done
say "no battery driver in 2 minutes (a desktop, or the battery driver did not start)"
t8 && bfix
exit 0
SH
chmod 755 "$BCS"
cat > "$BCD" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.battery-check</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>/Library/Application Support/Acer5920G/battery-check.sh</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LowPriorityIO</key>
	<true/>
	<key>Nice</key>
	<integer>10</integer>
</dict>
</plist>
PL
chown 0:0 "$BCD" "$BCS" || { echo "  The battery check could not be given to root, so launchd will refuse it. Check the volume with Disk Utility and run this again."; RCF=1; }   # 1529ab
chmod 644 "$BCD"
if plutil -lint "$BCD" >/dev/null 2>&1 || [ ! -x /usr/bin/plutil ]; then
  # 27 Nov (round 1529): load it now as well, so the battery shows in this session and not only after the next start
  # (10.11, 12:22: installed at 11:48 by the first-boot extras, battery still not shown at 12:18 in the same boot)
  if [ -n "$TV" ]; then echo "  Battery check at start-up: installed on $(basename "$TV"); it runs at that system's next start."; exit ${RCF:-0}
  fi
  launchctl unload "$BCD" 2>/dev/null
  if launchctl load "$BCD" 2>/dev/null; then
    echo "  Battery check at start-up: installed and running now (if OS X does not show the battery yet, it restarts powerd once within 2 minutes)."
  else echo "  Battery check at start-up: installed; it runs at the next start."; fi
else rm -f "$BCD"; echo "  The battery check was not installed: its job file did not read back (the disk may be failing). Check the disk with Disk Utility and run this again."; [ -n "$TV" ] && exit 1; fi
echo
pmset -g
echo
echo "What keeps $this awake right now:"
pmset -g assertions 2>/dev/null | sed -n '/Listed by owning process/,$p' | head -20
echo
echo "Sleep and wake are set up. To test: Apple menu > Sleep, wait 30 seconds, then press a key or open the lid."
echo "If it does not wake, collect the logs with Collect Logs afterwards."

