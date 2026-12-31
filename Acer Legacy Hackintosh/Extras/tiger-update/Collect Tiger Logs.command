#!/bin/sh
# Collect Tiger Logs 4 (31 December 2026): logs of the Acer Aspire 5920G on Mac OS X 10.4 without the Collect Logs app.
# Opened from a newer system (10.5 and later) it reads what a failed start left on the Tiger disk instead, and this laptop's hardware list.
# Only what Tiger ships with: sh is bash 2.05b, perl 5.8, ioreg knows only -b -c -l -n -p -s -S -w -x. Changes nothing: the volume is moved one
# step and put back, the EFI partition is mounted read-only and closed again, and our apps are opened for a few seconds to see what stops them.
# Taken out: serial numbers, network hardware addresses, Wi-Fi names, user and computer names, typed keys.
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
OFF=1; TOT=6; case `uname -r` in 8.*) OFF=''; TOT=11 ;; esac
[ "`id -u`" != 0 ] || { echo "Please open this file with a double click, as the normal user."; exit 1; }
umask 077
SELF=`dirname "$0"`; SELF=`cd "$SELF" 2> /dev/null && pwd`
T=`mktemp -d /tmp/tigerlogs.XXXXXX` || exit 1
# which laptop this really is (the maker's number on most of its PCI devices): it goes into the zip's name
M=`ioreg -l -w 0 2> /dev/null | LC_ALL=C awk '
	function id(x) { sub(/^.*= </, "", x); x = substr(x, 3, 2) substr(x, 1, 2); return (length(x) == 4 && x !~ /[^0-9a-f]/) ? x : "" }
	function add() { if (v != "" && s != "") n[v "-" s]++; v = ""; s = "" }
	/^[ |]*\+-o / { add(); next }
	/"subsystem-vendor-id" = </ { v = id($0) }
	/"subsystem-id" = </ { s = id($0) }
	END { add(); b = "unknown"; for (i in n) if (n[i] > c) { b = i; c = n[i] }; print b }'`
case "$M" in 1025-0121) L=Aspire-5920G ;; 1025-017e) L=Aspire-8730G ;; 1028-06e4) L=XPS-15-9550 ;; 1028-0532) L=Latitude-E6230 ;; *) L="Laptop-$M" ;; esac
N="$L-Tiger-Logs-`date +%Y%m%d-%H%M%S`"; D="$T/$N"; E="/tmp/tigerefi.$$"; mkdir "$D" "$D/crashes" "$D/logs" "$D/opencore" "$D/screens" || exit 1
cd "$D" || exit 1
SU=''; MNT=''; APP=''
finish() { [ -z "$APP" ] || kill $APP 2> /dev/null; if [ -n "$MNT" ]; then sudo umount "$E" 2> /dev/null; MNT=''; fi; rmdir "$E" 2> /dev/null; cd /; rm -rf "$T"; }
trap 'echo; echo "Stopped. Nothing was saved."; finish; exit 1' 1 2 15

I=0
AP=/System/Library/PrivateFrameworks/Apple80211.framework/Versions/Current/Resources/airport
step() { I=$((I + 1)); echo "Step $I of $TOT: $1"; echo "`date +%H:%M:%S` step $I: $1" >> collector.txt; }
lim() {		# lim <seconds> <command...>: stopped when it takes longer
	local s=$1 p w; shift; "$@" < /dev/null & p=$!
	( i=0; while [ $i -lt $s ]; do sleep 1; kill -0 $p 2> /dev/null || exit 0; i=$((i + 1)); done; kill $p; sleep 2; kill -9 $p ) > /dev/null 2>&1 & w=$!
	wait $p 2> /dev/null; s=$?; kill $w 2> /dev/null; wait $w 2> /dev/null; [ $s -lt 128 ] || echo "(stopped, code $s)"; return $s
}
first() { perl -e 'read(STDIN, $b, shift); print $b' $1; }	# 10.4: head has no -c
root() { if [ -n "$SU" ]; then sudo "$@"; else "$@"; fi; }
key() { defaults read "$1/Contents/Info" "$2" 2> /dev/null; }
running() { ps axww | awk -v b="$1" '{ p = $1; sub(/^ *[0-9]+ +[^ ]+ +[^ ]+ +[^ ]+ +/, "") } index($0, b) == 1 { print p }'; }

echo "Collect Tiger Logs 4"; echo; echo "Collect Tiger Logs 4, on: $L ($M)" >> collector.txt
if [ -n "$OFF" ]; then echo "This reads the logs on the Tiger disk, without changing anything there. It takes about a minute."
else echo "This takes about 3 minutes. Some of our apps and the AspireSMC settings open and close by themselves."; fi
echo
echo "Type your password and press Return. Nothing shows while you type. (Without it, some logs are left out.)"
if sudo -v; then SU=1; ( while sleep 60 && kill -0 $$; do sudo -v; done ) < /dev/null > /dev/null 2>&1 &	# or it asks again after five minutes
else echo "Going on without the password."; fi
[ -n "$SU" ] && echo "administrator rights: yes" >> collector.txt || echo "administrator rights: NO, so dmesg, the EFI partition and some logs may be missing" >> collector.txt
echo

step "the system and its drivers"
{ sw_vers; uname -a; date; uptime; echo; sysctl hw machdep.cpu kern.boottime kern.bootargs kern.version 2> /dev/null
  echo; echo "== firmware variables (names; values of a few)"; nvram -p 2> /dev/null | awk '{ if ($1 ~ /^(boot-args|csr-active-config|prev-lang|SystemAudioVolume|acer|opencore)/) print; else print $1 }' | cut -c1-300
  echo; echo "== processes"; ps axuww | cut -c1-220
  echo; echo "== our start-up items"; ls -la /Library/LaunchDaemons /Library/LaunchAgents /Library/StartupItems /Library/PreferencePanes "/Library/Application Support/Acer5920G" "$HOME/Library/PreferencePanes" 2>&1
  root launchctl list 2>&1; } > system.txt 2>&1
kextstat > kextstat.txt 2>&1
ls -l /System/Library/Extensions /Library/Extensions > extensions.txt 2>&1
ls -l /System/Library/Extensions.mkext /System/Library/Extensions.kextcache /System/Library/Caches/com.apple.kernelcaches >> extensions.txt 2>&1
lim 60 ioreg -l -w 0 > ioreg.txt 2>&1
for p in IODeviceTree IOUSB IOACPIPlane IOPower; do lim 40 ioreg -l -w 0 -p $p > ioreg-$p.txt 2>&1; done

step "the network and graphics cards: PCI and interrupts"
# every PCI device and bridge with its ids, addresses and interrupt lines; then what the kernel said about them
{ awk '{ at = index($0, "+-o ") } at { h = $0; k = ($0 ~ /class IOPCI|class IOACPIPlatformDevice|class AppleACPIPCI|class IOPCI2PCIBridge/); shown = 0; next }
	k && /"(IOInterrupt(Controllers|Specifiers)|interrupts|interrupt-parent|vendor-id|device-id|revision-id|subsystem-(vendor-)?id|class-code|reg|assigned-addresses|ranges|IODeviceMemory|IOName|IOPCI[A-Za-z]*|IOPowerManagement|pcidebug|acpi-path|AAPL,slot-name|name|compatible|model|built-in|_STA|command|IOPCIMSI[A-Za-z]*|IOMSI[A-Za-z]*)" = / { if (!shown) { print h; shown = 1 } print substr($0, 1, 600) }' ioreg.txt; } > pci.txt 2>&1
{ [ -n "$OFF" ] || echo "(Tiger keeps only the last 4 KB of these; the rest is in logs/system.log)"; root dmesg; } > dmesg.txt 2>&1
{ echo; echo "== the kernel about PCI and interrupts"; grep -a -i -E 'pci|ioapic|interrupt|vector|irq|msi|ACPI|BCM|Ethernet|AirPort|80211|NVDA' dmesg.txt | head -n 400; } >> pci.txt

step "the system log and other logs"
U="/Library/Application Support/Acer5920G/tiger-update"; [ -n "$OFF" ] || [ ! -d "$U/logs" ] || { cp -R "$U/logs" update; cp "$U/run.log" "$U/stage" update/; } 2> /dev/null; B="/Tiger-1 backup/update-10.4.11"; [ -n "$OFF" ] || [ ! -d "$B" ] || { ls -lT "$B"; cat "$B/info.txt"; } > update-copy.txt 2>&1	# "Update to 10.4.11"
# tlogs <Tiger's disk, "" = this system> <folder>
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
times() { a=`stat -f %m "$1/System/Library/Extensions" 2> /dev/null`; b=`stat -f %m "$1/System/Library/Extensions.mkext" 2> /dev/null`
	ls -ldT "$1/System/Library/Extensions" "$1/System/Library/Extensions.mkext" 2>&1; [ -z "$a" ] || [ -z "$b" ] || echo "Extensions.mkext is $((b - a)) s newer than the folder (boot.efi takes it only at 1 s)"; }
tlogs() {
local R=$1 L="$2/logs" f d h
mkdir -p "$L" "$2/crashes"
{ for i in 7 6 5 4 3 2 1 0; do [ -f "$R/private/var/log/system.log.$i.gz" ] && root gzip -dc "$R/private/var/log/system.log.$i.gz"; done; root cat "$R/private/var/log/system.log"; } 2>&1 | tail -n 40000 |
	grep -a -E ' (kernel|configd|kextd|kextload|WindowServer|loginwindow|SystemStarter|launchd|crashdump|crashreporterd|diskarbitrationd|coreaudiod|DirectoryService|mach_init|init|shutdown|reboot|Acer|5920|AspireSMC|SMC5920G|Install|Collect)[^ ]*\[[0-9]*\]|(kernel|kextd|launchd|init|shutdown|reboot): ' > "$L/system.log"
for f in private/var/log/windowserver.log private/var/log/windowserver_last.log private/var/log/fsck_hfs.log Library/Logs/panic.log; do [ -f "$R/$f" ] && root tail -n 3000 "$R/$f" > "$L/`basename $f`"; done
{ root ls -lt "$R/private/var/log" "$R/Library/Logs"; } > "$L/list.txt" 2>&1
{ tigerstarts "$L/system.log"; echo; times "$R"; } > "$2/starts.txt" 2>&1
ls -t "$R/Library/Logs/Acer5920G" 2> /dev/null | grep -E '\.(log|txt)$' | head -n 12 | while read f; do root tail -n 2000 "$R/Library/Logs/Acer5920G/$f" > "$L/ours-$f"; done
# console: what programs said when they were opened (the reason an app does not start is here)
[ -z "$R" ] && h=`id -u` || h=''
root ls "$R/Library/Logs/Console" 2> /dev/null | grep "^${h:-[0-9]*}\$" | while read d; do root tail -n 5000 "$R/Library/Logs/Console/$d/console.log"; done 2> /dev/null | grep -a -E -A 3 "$OURS|dyld|System Preferences|LaunchServices|unknown required|Bad CPU" > "$L/console.txt"
for d in "$R/Library/Logs/CrashReporter" "$R"/Users/*/Library/Logs/CrashReporter; do
	[ -z "$R" ] && case $d in /Users/*) d="$HOME/Library/Logs/CrashReporter" ;; esac
	root ls -lt "$d" >> "$2/crashes/list.txt" 2>&1
	root ls -t "$d" 2> /dev/null | grep '\.crash\.log$' | head -n 20 | while read f; do root tail -n 500 "$d/$f" > "$2/crashes/$f"; done
	[ -z "$R" ] && [ "$d" = "$HOME/Library/Logs/CrashReporter" ] && break
done
}
OURS='AspireSMC|5920G|Collect Logs|Install Acer|USB Installer|Acer Setup|Legacy Software|TV Tuner|Extra Apps'
if [ -z "$OFF" ]; then tlogs '' .; else
	n=0; mount | sed -n 's|^/dev/\(disk[0-9]*\)s[0-9]* on \(/.*\) (hfs.*$|\1 \2|p' > "$T/mounts"
	while read d m; do
		v=`defaults read "$m/System/Library/CoreServices/SystemVersion" ProductVersion 2> /dev/null`; case $v in 10.4*) ;; *) continue ;; esac
		n=$((n + 1)); w="tiger-$n"; mkdir "$w"; echo "$d" >> "$T/disks"; echo "$m" >> "$T/roots"
		tlogs "$m" "$w"
		{ echo "Mac OS X $v `defaults read "$m/System/Library/CoreServices/SystemVersion" ProductBuildVersion`"; date; echo
		  ls -l "$m" | awk 'NR == 1 || /mach|System|Library|Extensions|\.kext|private|var|etc|tmp/'; echo; root ls -la "$m/private/var/db" "$m/private/var/run" "$m/Library/StartupItems" "$m/Library/LaunchDaemons" "$m/Library/Preferences/SystemConfiguration" "$m/Library/Application Support/Acer5920G" "$m/Applications" "$m/Library/PreferencePanes"
		  echo; echo "== network set-up"; defaults read "$m/Library/Preferences/SystemConfiguration/NetworkInterfaces"; cat "$m/private/etc/hostconfig"
		  echo; echo "== drivers"; ls -l "$m/System/Library/Extensions" "$m/Library/Extensions" "$m/System/Library/Extensions.mkext" "$m/System/Library/Extensions.kextcache" "$m/System/Library/Caches/com.apple.kernelcaches"
		  for k in "$m"/System/Library/Extensions/*.kext; do echo "`basename "$k"` `key "$k" CFBundleVersion`"; done; md5 "$m/mach_kernel"; } > "$w/disk.txt" 2>&1
	done < "$T/mounts"
	if [ $n = 0 ]; then echo; echo "No disk with Tiger is open on this system. Open it in Disk Utility (choose it, then Mount) and open this file again."; finish; exit 1; fi
fi

if [ -z "$OFF" ]; then

step "Ethernet and Wi-Fi"
{ echo "== ifconfig"; ifconfig -a
  echo; echo "== addresses"; for i in en0 en1 en2; do echo "$i: `ipconfig getifaddr $i 2>&1`"; done
  for i in en0 en1; do echo "-- $i DHCP"; ipconfig getpacket $i 2>&1 | grep -E 'yiaddr|siaddr|lease|router|subnet|message_type|domain_name_server'; done
  echo; echo "== interfaces Mac OS X knows"; defaults read /Library/Preferences/SystemConfiguration/NetworkInterfaces 2>&1
  echo; echo "== configuration, names of the entries only"; echo list | scutil 2>&1 | grep -E 'State:/Network/(Interface|Global)|Setup:/Network/Global'
  for i in en0 en1; do echo "-- $i link"; echo "show State:/Network/Interface/$i/Link" | scutil 2>&1; done
  echo; echo "== packets"; netstat -i -b -n; echo; netstat -rn; echo; netstat -s 2>&1 | grep -E -i 'bad|drop|error|discard'
  echo; echo "== the router answers"; r=`netstat -rn | awk '$1 == "default" { print $2; exit }'`; [ -n "$r" ] && lim 12 ping -c 3 "$r" || echo "(no router known)"
  echo; echo "== Wi-Fi"; "$AP" -I 2>&1 | grep -v -i ssid; echo "networks seen: `lim 25 $AP -s 2> /dev/null | grep -c '[0-9a-fA-F]:[0-9a-fA-F]'`"; } > network.txt 2>&1

step "sound, camera, screen, keyboard and sleep"
{ pmset -g; echo; pmset -g cap; echo; pmset -g live; echo; pmset -g ps; echo; sysctl kern.hibernatemode kern.sleeptime kern.waketime
  echo; echo "== sleep, as the system sees it"; grep -E 'IOSleepSupported|SleepDisabled|AppleClamshell|IOHibernate|System Capabilities|Supported Features|Wake (Type|Reason)|"DriverPMAssertions' ioreg.txt | cut -c1-300 | sort -u
  echo; echo "== sleep and wake in the log"; grep -a -i -E 'sleep|wake|hibernat|power' logs/system.log | tail -n 150; } > power.txt 2>&1
for t in SPHardwareDataType SPDisplaysDataType SPAudioDataType SPUSBDataType SPPCIDataType SPBluetoothDataType SPPowerDataType; do echo "== $t"; lim 40 system_profiler $t; done > profiler.txt 2>&1
{ echo "== volume"; osascript -e 'get volume settings' 2>&1
  v=`osascript -e 'output volume of (get volume settings)' 2> /dev/null`
  case $v in ''|*[!0-9]*) echo "(no volume can be read)" ;;
	*) [ $v -ge 20 ] && w=$((v - 12)) || w=$((v + 12)); osascript -e "set volume output volume $w" 2>&1
	   echo "set to $w, now `osascript -e 'output volume of (get volume settings)' 2>&1`"
	   osascript -e "set volume output volume $v" 2>&1; echo "put back to $v, now `osascript -e 'output volume of (get volume settings)' 2>&1`" ;; esac
  echo; echo "== sound drivers and their switches"; grep -E 'VoodooHDA|AppleHDA|IOAudio(Engine|Device|Control|LevelControl|ToggleControl)|IOAudioControl(Value|ID|SubType|ChannelName)' ioreg.txt | cut -c1-300 | head -n 400; } > sound.txt 2>&1
{ echo "== camera: QuickTime parts and drivers"; ls -l /System/Library/QuickTime /Library/QuickTime 2>&1 | grep -E -i 'usb|vdc|video|cam'
  for c in /System/Library/QuickTime/QuickTimeUSBVDCDigitizer.component /System/Library/QuickTime/QuickTimeIIDCDigitizer.component; do echo "$c `key $c CFBundleVersion`"; done
  grep -i -E 'uvc|video' kextstat.txt; grep -i -E 'uvc|camera' dmesg.txt logs/system.log | tail -n 60; } > camera.txt 2>&1
{ echo "== keyboard type"; defaults read /Library/Preferences/com.apple.keyboardtype 2>&1
  echo "== keyboard layout"; defaults read com.apple.HIToolbox 2>&1 | grep -E 'Apple|Keyboard|Layout'
  echo "== switched modifier keys"; defaults -currentHost read -g 2>&1 | grep -i -E -A 6 'modifiermapping'
  echo "== settings"; defaults read -g 2>&1 | grep -i -E 'keyboard|repeat|fnState|trackpad|mouse|scroll'
  echo "== driver"; grep -i -E 'PS2|keyboard|trackpad|Swap|Remap' ioreg.txt | cut -c1-400 | head -n 300; } > keyboard.txt 2>&1
{ defaults read /Library/Preferences/com.apple.windowserver 2>&1; echo; grep -E 'NVDA|NVidia|GeForce|IOFramebuffer|IOAccel|IONDRV|TigerDisplay|Backlight' ioreg.txt | cut -c1-300 | head -n 300; } > graphics.txt 2>&1

step "our apps: opening each one for a few seconds"
# the kinds of picture in an icon file: Tiger knows ICN# il32 is32 it32 ih32 and the masks, not ic07 to ic14
ICNS='open(F, $ARGV[0]) or do { print "cannot be read"; exit }; binmode F; read(F, $h, 8); ($m, $l) = unpack("a4N", $h); print "$m $l bytes:"; $p = 8; while ($p < $l && read(F, $h, 8) == 8) { ($t, $n) = unpack("a4N", $h); $t =~ s/[^ -~]/?/g; print " $t($n)"; last if $n < 8; $p += $n; seek(F, $p, 0) }'
{ sw_vers -productVersion
for a in /Applications/*.app /Applications/Utilities/*.app "$HOME"/Applications/*.app "/Library/Application Support/Acer5920G"/*.app "/Library/Application Support/Acer5920G"/*/*.app /Library/PreferencePanes/*.prefPane "$HOME"/Library/PreferencePanes/*.prefPane; do
	[ -d "$a" ] || continue; echo "$a `key "$a" CFBundleIdentifier`" | grep -q -i -E "$OURS|acer" || continue
	x=`key "$a" CFBundleExecutable`; b="$a/Contents/MacOS/$x"
	echo; echo "=== $a"; ls -ld "$a" "$a/Contents/Info.plist" "$b" 2>&1
	echo "version `key "$a" CFBundleShortVersionString`, identifier `key "$a" CFBundleIdentifier`, needs `key "$a" LSMinimumSystemVersion`"
	for k in LSMinimumSystemVersionByArchitecture LSArchitecturePriority LSRequiresNativeExecution LSUIElement CFBundlePackageType CFBundleSignature NSPrincipalClass NSMainNibFile; do v=`key "$a" $k`; [ -z "$v" ] || echo "$k: "$v; done
	echo "PkgInfo: `first 20 < "$a/Contents/PkgInfo" 2>&1`"
	echo "Info.plist begins with: `first 8 < "$a/Contents/Info.plist" | LC_ALL=C tr -cd ' -~'`"
	file "$b"; md5 "$b"
	i=`key "$a" CFBundleIconFile`; [ -n "$i" ] || i=`key "$a" NSPrefPaneIconFile`; echo "icon: ${i:-none named}"
	for f in "$a/Contents/Resources/$i" "$a/Contents/Resources/$i.icns"; do [ -n "$i" ] && [ -f "$f" ] && { file -b "$f"; perl -e "$ICNS" "$f"; echo; }; done
	case $a in *.prefPane) continue ;; *"/Acer Setup.app") echo "RESULT: not opened, it only belongs to an installation"; continue ;; esac
	if [ -n "`running "$b"`" ]; then echo "RESULT: it is running already"; continue; fi
	echo "-- opened as the Finder does it:"; open "$a" 2>&1; sleep 6; p=`running "$b"`
	if [ -n "$p" ]; then
		echo "RESULT: it opens"; screencapture -x "$D/screens/`basename "$a" .app`.png" < /dev/null
		kill $p; continue
	fi
	echo "RESULT: it does NOT open. Started directly, it says:"
	"$b" < /dev/null > "$T/say" 2>&1 & APP=$!
	i=0; while [ $i -lt 6 ] && kill -0 $APP 2> /dev/null; do sleep 1; i=$((i + 1)); done
	if kill -0 $APP 2> /dev/null; then echo "(it was still running after 6 seconds)"; kill $APP; wait $APP 2> /dev/null; else wait $APP 2> /dev/null; echo "(ended with code $?)"; fi
	APP=''; first 4000 < "$T/say"
done; } > apps.txt 2>&1
LS=/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/Support/lsregister
lim 60 $LS -dump 2> /dev/null | awk -v r="$OURS" '/^-----/ { if (k) print b; b = ""; k = 0 } { b = b $0 "\n"; if ($0 ~ r) k = 1 } END { if (k) print b }' | head -n 1500 > launch-services.txt

step "the AspireSMC settings: their layout"
sp() { osascript -e 'tell application "System Preferences"' -e "$1" -e 'end tell' 2>&1; }
{ f=''
for a in /Library/PreferencePanes/AspireSMC.prefPane "$HOME/Library/PreferencePanes/AspireSMC.prefPane" /Library/PreferencePanes/Acer5920G.prefPane; do
	[ -d "$a" ] || continue; f=1; id=`key "$a" CFBundleIdentifier`; echo "$a ($id)"
	sp quit; sleep 3
	open "$a" 2>&1; sleep 10
	echo "windows:"; sp 'get {name, bounds} of every window'
	c=`sp 'get id of current pane'`; echo "the settings that are open: $c"
	screencapture -x screens/settings.png < /dev/null
	if [ "$c" != "$id" ]; then
		echo "they did not open; asked for directly:"; sp "set current pane to pane id \"$id\""; sleep 8
		echo "windows:"; sp 'get {name, bounds} of every window'; screencapture -x screens/settings-2.png < /dev/null
	fi
	[ -n "`running "/Applications/System Preferences.app/Contents/MacOS/System Preferences"`" ] || echo "System Preferences is not running any more (it stopped: see crashes)"
	sp quit; break
done
[ -n "$f" ] || echo "the AspireSMC settings are not installed"
echo "== settings (without names)"; defaults read org.acer5920g.monitor 2>&1 | grep -v -i -E 'name|addr|pod|blue|ssid|mail' | cut -c1-300; } > settings.txt 2>&1
screencapture -x screens/desktop.png < /dev/null 2>> collector.txt

step "the newest messages after that"
root dmesg > dmesg-end.txt 2>&1
for d in "$HOME/Library/Logs/CrashReporter" /Library/Logs/CrashReporter; do
	root find "$d" -name '*.crash.log' -mmin -5 -print 2> /dev/null | while read f; do root tail -n 500 "$f" > "crashes/new-`basename "$f"`"; done
done
root tail -n 200 "/Library/Logs/Console/`id -u`/console.log" 2> /dev/null | grep -a -E -A 3 "$OURS|dyld|System Preferences|unknown required" > logs/console-end.txt

fi

step "the OpenCore setup on the EFI partition (only read)"
oc() {		# oc <folder with EFI/OC>
	cp "$1/EFI/OC/config.plist" opencore/ 2>&1; cp "$1/EFI/OC/QuickPatch-Backup/list" opencore/quick-patch-list.txt 2>&1
	ls -lR "$1/EFI" > opencore/files.txt 2>&1
	find "$1/EFI/OC/Kexts" "$1/EFI/OC/ACPI" -type f ! -name '._*' \( -path '*/MacOS/*' -o -name Info.plist -o -name '*.aml' \) -print0 2> /dev/null | xargs -0 md5 -r 2> /dev/null | sed "s|$1/||" > opencore/checksums.txt
	f=`ls -t "$1"/opencore-*.txt 2> /dev/null | head -n 1`; [ -z "$f" ] || LC_ALL=C tr -d '\000' < "$f" | first 600000 > opencore/last-log.txt
}
[ -n "$OFF" ] || df / | awk 'NR == 2 { print $1 }' | sed -n 's|^/dev/\(disk[0-9]*\)s[0-9]*$|\1|p' > "$T/disks"
f=''; B=`sort -u "$T/disks" | tr '\n' '|' | sed 's/|$//'`
for s in `ls /dev | grep -E "^(${B:-none})s[0-9]+$"`; do
	m=`mount | sed -n "s|^/dev/$s on \(.*\) ([^(]*)\$|\1|p"`
	if [ -n "$m" ]; then [ -f "$m/EFI/OC/config.plist" ] && { oc "$m"; f=$s; break; }; continue; fi
	[ -n "$SU" ] || continue
	mkdir "$E" 2> /dev/null; e=`sudo mount_msdos -o rdonly -u \`id -u\` /dev/$s "$E" 2>&1` || { echo "$s: $e"; continue; }
	MNT=1; [ -f "$E/EFI/OC/config.plist" ] && { oc "$E"; f=$s; }
	sync; sudo umount "$E" || sudo umount -f "$E"; MNT=''
	[ -z "$f" ] || break
done > opencore/partitions.txt 2>&1
[ -n "$f" ] && echo "setup found on $f" >> opencore/partitions.txt || echo "no EFI/OC/config.plist found on ${B:-an unknown disk}" >> opencore/partitions.txt
rmdir "$E" 2> /dev/null

step "taking out serial numbers, names and addresses"
# the values to look for: kept outside the bundle, thrown away at the end
{ { id -un; ls /Users; dscl . -list /Users | while read u; do i=`id -u "$u"`; [ "${i:-0}" -ge 500 ] && [ "$i" -lt 4000000000 ] && echo "$u"; done; } | grep -v '^Shared$' | sort -u > "$T/accounts"
  cat "$T/accounts"
  # the full name of every account, its first word, its last and the long ones
  while read u; do finger -m "$u" | sed -n 's/.*Name: *//p' | head -n 1; done < "$T/accounts" | awk '{ print; for (i = 1; i <= NF; i++) if (i == 1 || i == NF || length($i) > 3) print $i }'
  mount | sed -n 's|^/dev/.* on \(/Volumes/.*\) (.*|\1|p'
  finger "`id -un`" 2> /dev/null | sed -n 's/.*Name: *//p' | head -n 1; hostname; hostname | cut -d. -f1; scutil --get ComputerName; scutil --get LocalHostName
  ifconfig -a | awk '$1 == "ether" || $1 == "lladdr" { print $2 }'
  sed -n -E 's/.*"IOPlatform(SerialNumber|UUID)" = "(.*)".*/\2/p' ioreg.txt
  perl -0777 -ne 'while (/<key>(?:MLB|SystemSerialNumber|SystemUUID|ROM|ChassisSerialNumber|BoardSerialNumber)<\/key>\s*<(?:string|data)>\s*([^<]*?)\s*</g) { print "$1\n" }' opencore/config.plist
  [ -f "$T/roots" ] && while read m; do ls "$m/Users" | grep -v '^Shared$'
	defaults read "$m/Library/Preferences/SystemConfiguration/preferences" | sed -n -E 's/.*(ComputerName|HostName)"* = "*([^";]*)"*;.*/\2/p'
	root defaults read "$m/Library/Preferences/SystemConfiguration/com.apple.airport.preferences" | sed -n 's/.*SSID_STR"* = "*\([^";]*\)"*;.*/\1/p'
  done < "$T/roots"
  /usr/sbin/system_profiler SPHardwareDataType | sed -n 's/.*Serial Number[^:]*: *//p'
  "$AP" -I | sed -n 's/^ *SSID: *//p'; root defaults read /Library/Preferences/SystemConfiguration/com.apple.airport.preferences | sed -n 's/.*SSID_STR"* = "*\([^";]*\)"*;.*/\1/p'
} 2> /dev/null > "$T/values"
CLEAN='
BEGIN { %W = map { $_ => 1 } qw(jan feb mar apr jun jul aug sep oct nov dec mon tue wed thu fri ivy sandy ram rom lan pam usb nic bin sierra pascal maxwell kepler iris amber jasper boot power sound driver sleep radio monitor grace grant young king bell stone serial device files file check final share network step names lines removed typed privacy other macintosh imac ace admin administrator acer air amy angel apple archive art aspire bash black blue book bridges bug build builder bus case chip core cpu daemon dad data dell demo desktop dev developer disk don dot ed eve family field fields fox game gateway gray green guest hackintosh hidd home host hp inspiron intel ion jack jenkins jo key kit kernel lab lane laptop latitude library link little local lock log login logs long mac macbook macports main major mark max may me media mini mobile mom music my name net new nobody none office old owner page park pat pc peg phone photo photos pip port precision private pro public ray red root ruby runner sat server service shared short sky small snow start steps student studio sun support sys system tab temp test tester the thinkpad tmp trace travis trip ty unknown update use user users video wall web white wifi will win work xcode xps acer5920g acer8730g 5920g 8730g); $S = "(?:root|daemon|www|nobody|unknown|windowse(?:rver)?|USER|_\\w+|\\d+)";
	open(V, shift @ARGV) or die; while (<V>) { s/\s+$//; s/^\s+//; next if length($_) < 3 || /^(localhost|macintosh|imac|hackintosh|admin|root|user|test|mac|macbook|tiger|acer|apple|kernel|system|computer|unknown|laptop|laptops|aspire|intel|guest|home|disk|the)(\.local)?$/i; next if /^[0-]+$/ || /^\d{1,3}(?:\.\d{1,3}){0,3}$/;
	if ($W{lc $_}) { push @c, quotemeta($_); next }      # an everyday word: only as in "Marks-Mac", and by the rules that know where a name stands
	push @v, quotemeta($_); if (/^[0-9a-f]{1,2}(:[0-9a-f]{1,2}){5,7}$/i) { my $h = join("", map { sprintf("%02x", hex) } split(/:/)); push @v, $h, join("[-:.]?", $h =~ /../g), join("\\s+", $h =~ /../g) } }
	close V; $r = join("|", sort { length($b) <=> length($a) } @v); $c = join("|", @c) }
next if /sending key [0-9a-f]+=/i;
s/^([A-Z][a-z][a-z] [ 0-9][0-9] [0-9][0-9]:[0-9][0-9]:[0-9][0-9]) \S+ /$1 (computer) /;
if ($cut) { $cut = 0; s/<(string|data)>[^<]*/<$1>(removed)/ }
$cut = 1 if /<key>(MLB|SystemSerialNumber|SystemUUID|ROM|ChassisSerialNumber|BoardSerialNumber|BoardAssetTag|ChassisAssetTag|SystemSKUNumber)<\/key>\s*$/;
s/("[^"]*(?:serial(?!bsd| ?port|driver|client)|mac-?address|uuid|ssid|bd_?addr|deviceaddress|smbios|(?<!sub)system-id|asset|msdm)[^"]*"\s*=\s*)("[^"]*"|<[^>]*>|\{[^}]*\}|[^,}\n]+)/$1(removed)/gi unless /IOClass|CFBundle|"IOProviderClass"/;
s/^(\s*(?:IOMACAddress|SSID\w*|BSSID\w*)\s*=\s*).*/$1(removed)/;
s/((?:serial number|processor id|hardware uuid)[^:"=\n]*:\s*).*/$1(removed)/i;
s/(current wireless network:).*/$1 (removed)/i;
s/(Link (?:Active|Up|Down)[^"\n]*)".*"( - )[0-9a-f]{12}\b/$1"(network)"$2(address)/i;
s/(Link (?:Active|Up|Down)[^"\n]*)"[^"\n]*"/$1"(network)"/g;
s/\b(B?SSID)\b(\s*[:=]?\s*)[^<\s(].*/$1$2(removed)/ unless /"\s*=/;
s/(GUID\s+)[0-9a-f]{8,16}\b/$1(removed)/gi;
s/\b[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\b/(id)/gi;
s/\b(?:fe80|f[cd][0-9a-f]{2}|[23][0-9a-f]{3}):(?:[0-9a-f]{0,4}:)+[0-9a-f]*/(address)/gi;
s/(?<![0-9a-f:])(?:[0-9a-f]{1,2}[:-]){5,7}[0-9a-f]{1,2}(?![0-9a-f:])/(address)/gi;
s/[\w.+-]+\@[\w-]+(?:\.[\w-]+)+/(mail)/g;
s/^([-dlbcps][-rwxsStT]{9}[+\@.]?\s+\d+\s+)(?!$S\s)\S+/$1(user)/;
s/^(?!$S\s)\S+(?=\s+\d+\s+-?[\d.]+\s+-?[\d.]+\s+\d+\s+-?\d+\s+\S{1,4}\s+[RSUITZ])/(user)/;
s/(\blogin -pf? ?)(?!root\b)[^\s-]\S*/$1(user)/;
s/\b((?:reboot|shutdown|halt|sleep) by )(?!root:)[^\s:]+(?=:)/$1(user)/; s/(sudo\S*\s+)\S+( : (?:TTY|PWD|HOST)=)/$1(user)$2/; s/(;\s*USER=)(?!root\b)\S+/$1(user)/;
s/(failures for username: )\S+?(?=\.?\s*$)/$1(user)/;
s/( for )\S+( \(\/Users\/)/$1(user)$2/;
s#(crash report written to: )/.*?(?=/Library/Logs/)#$1(home)#;
s/(\+-o )(?!(?:Apple|EFI|Untitled|Macintosh HD)\b)(?!.*Media\@).*?(\@[0-9a-f,]+\s+<class IOMedia[,>])/$1(disk)$2/;
s/(hfs mount: enabling extended security on ).*/$1(disk)/; s/(hfs: (?:un)?mounted ).*( on device )/$1(disk)$2/; s/(VH blk \().*\)/$1(disk))/;
s/(The volume ).*?( (?:appears to be OK|was repaired|could not be|was found corrupt|was modified))/$1(disk)$2/;
if ($ARGV =~ /profiler/) { $bt = /Bluetooth/ if /^== /; s/^(\s*Name: ).*/$1(removed)/ if $bt }
s#/Users/(?!Shared\b)[^/\s"):,;]+#/Users/(user)#g;
s/(?<![A-Za-z0-9])(?:$r)s?(?![A-Za-z0-9])/(removed)/gi if length $r;
s/(?<![A-Za-z0-9])(?:$c)(?=(?:\x27|\xe2\x80\x99)s\b|s-)/(removed)/gi if length $c;
if ($ARGV =~ /config[.]plist$/) { $data = 1 if /<data>/; if ($data) { s/\((?:removed|address|id)\)/AAAA/g } $data = 0 if /<\/data>/ }
print;'
echo "accounts on this system: `ls /Users | grep -v -c '^Shared$'` (their names are taken out)" >> collector.txt
bad=0
find . -type f ! -name '*.png' -print > "$T/files"
while read f; do
	if LC_ALL=C perl -ne "$CLEAN" "$T/values" "$f" > "$T/clean" 2>> "$T/clean.err"; then cat "$T/clean" > "$f"; else rm -f "$f"; bad=$((bad + 1)); echo "left out, it could not be cleaned: $f" >> collector.txt; fi
done < "$T/files"

step "packing"
ls -lnR . > files.txt      # numbers, no names of accounts
O=/Users/Shared; [ -w $O ] || O="$HOME/Desktop"
cd "$T"
if zip -r -q "$N.zip" "$N" 2> /dev/null && [ -s "$N.zip" ]; then Z="$N.zip"; else tar --numeric-owner -czf "$N.tgz" "$N" 2> /dev/null || tar -czf "$N.tgz" "$N"; Z="$N.tgz"; fi
if cp "$Z" "$O/$Z" && cmp -s "$Z" "$O/$Z"; then
	chmod 644 "$O/$Z"; C=''; case $SELF in /Volumes/*) [ -w "$SELF" ] && cp "$Z" "$SELF/$Z" 2> /dev/null && cmp -s "$Z" "$SELF/$Z" && C=1 ;; esac; v=`diskutil info / 2> /dev/null | sed -n 's/^ *Volume Name: *//p'`
	echo; echo "Done. The logs are in one file:"; echo "  $O/$Z"; [ -z "$C" ] || { echo "and once more beside this command:"; echo "  $SELF/$Z"; }; echo
	[ -n "$OFF" ] || echo "To get them from another system on this laptop: open the disk \"${v:-you started from}\", then Users, then `echo "$O" | sed 's|^/Users/||; s|/|, then |g'`."
	echo "The pictures in its folder \"screens\" show your whole screen, so look at them before you send the file."
	finish; open "$O"
else echo; echo "The logs could not be saved in $O (is the disk full?)."; finish; exit 1; fi
