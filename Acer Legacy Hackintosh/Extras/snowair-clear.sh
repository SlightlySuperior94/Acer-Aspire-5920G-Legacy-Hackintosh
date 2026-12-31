#!/bin/sh
# snowair-clear 1.0 (the owner, 25 Dec 2026): MixedWiFi.kext and SnowAir's reconnect job must not both look after the Wi-Fi.
#   snowair-clear.sh install [volume]   the installer's step: puts a start-up job on that system when SnowAir has something there
#   snowair-clear.sh at-start           that job: waits until MixedWiFi really runs, clears SnowAir's own things, removes itself
# While MixedWiFi is not running, SnowAir stays as it is and the next start looks again. Never touched: Apple's saved networks,
# the SnowAir app and the passwords it keeps in the user's own keychain (the way back). Runs on 10.5 - 10.8; no power assertion.
JOB=org.acer5920g.snowair-clear
SUP="Library/Application Support/Acer5920G"
ST="Library/Application Support/SnowAir"
LD=Library/LaunchDaemons
R="$SNOWAIR_ROOT"                 # test hook; "" = this system
prefs() { for h in "$R"/Users/*; do f="$h/Library/Preferences/com.snowair.app.plist"; [ -f "$f" ] && echo "$f"; done; }
found() {
	[ -e "$R/$LD/com.snowair.reconnect.plist" ] || [ -e "$R/$LD/com.snowair.daemon.plist" ] || [ -e "$R/$ST" ] || [ -e "$R/Library/SnowAir" ] ||
	[ -e "$R/Library/LaunchAgents/com.snowair.menu.plist" ] || [ -n "$(prefs)" ]
}
running() { ioreg -w 0 -c MixedWiFi 2>/dev/null | grep -q '<class MixedWiFi[,>]'; }

case "$1" in
install)
	R="${2%/}"
	found || { echo "  SnowAir has nothing set up here, so there is nothing to clear."; exit 0; }
	P="$R/$LD/$JOB.plist"
	mkdir -p "$R/$SUP" "$R/$LD" && cp "$0" "$R/$SUP/snowair-clear.sh" && cat > "$P" <<PL || { echo "  The SnowAir clean-up was not set up (is the disk full?). Free some space and try again."; exit 1; }
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>$JOB</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>/$SUP/snowair-clear.sh</string>
		<string>at-start</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
</dict>
</plist>
PL
	chown 0:0 "$P" "$R/$SUP/snowair-clear.sh" && chmod 644 "$P" && chmod 755 "$R/$SUP/snowair-clear.sh" ||
		{ rm -f "$P"; echo "  The SnowAir clean-up was not set up: it could not be given to root. Check the volume with Disk Utility and try again."; exit 1; }
	echo "  Prepared: SnowAir's automatic reconnect is switched off at the first start where the new Wi-Fi driver runs."
	exit 0 ;;
at-start) ;;
*) echo "usage: snowair-clear.sh install [volume] | at-start"; exit 2 ;;
esac

mkdir -p "$R/Library/Logs/Acer5920G"
say() { echo "$(date '+%Y-%m-%d %H:%M:%S') $1" >> "$R/Library/Logs/Acer5920G/snowair-clear.log"; }
n=0; hit=0                        # seen twice, 5 s apart: a driver that is only trying to start does not count
while :; do
	if running; then hit=$((hit + 1)); else hit=0; fi
	[ $hit -ge 2 ] && break
	n=$((n + 1)); [ $n -ge 24 ] && { say "the new Wi-Fi driver (MixedWiFi) is not running: SnowAir left as it is, looked at again at the next start"; exit 0; }
	sleep 5
done
for j in com.snowair.reconnect com.snowair.daemon; do
	[ -e "$R/$LD/$j.plist" ] || continue
	launchctl unload "$R/$LD/$j.plist" 2>/dev/null
	rm -f "$R/$LD/$j.plist"
done
rm -f "$R/Library/LaunchAgents/com.snowair.menu.plist"
rm -rf "$R/Library/SnowAir"       # the program folder of SnowAir's first test versions
sleep 2                           # a run that was just stopped has written its last file by then
for f in networks.plist networks.plist.tmp state.plist state.plist.tmp snowair.py snowair.pyc lock; do rm -f "$R/$ST/$f"; done
if [ -d "$R/$ST" ]; then rmdir "$R/$ST" 2>/dev/null || say "kept $ST: something in it is not SnowAir's"; fi
prefs | while read -r f; do       # or the app's next Join would put the job back; as the user, so the file stays theirs
	u=$(stat -f %Su "$f") && sudo -u "$u" defaults write "${f%.plist}" AutoReconnect -bool false </dev/null || say "a user's SnowAir setting was not changed"
done
if [ -e "$R/$LD/com.snowair.reconnect.plist" ] || [ -e "$R/$LD/com.snowair.daemon.plist" ] || [ -e "$R/$ST/networks.plist" ]; then
	say "FAILED: SnowAir's job or saved networks could not be removed; tried again at the next start"; exit 0
fi
say "MixedWiFi runs: SnowAir's automatic reconnect, its saved networks and its settings cleared; the app and Apple's own networks kept"
rm -f "$R/$LD/$JOB.plist" "$R/$SUP/snowair-clear.sh"
exit 0
