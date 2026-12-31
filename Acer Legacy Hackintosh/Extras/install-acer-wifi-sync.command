#!/bin/sh
# Acer 5920G - install the WiFi button <-> AirPort sync daemon (needs SMC5920G.kext from the EFI, i.e. the
# default config of EFI-5920G-READY.zip). Mac OS X 10.6:  sudo sh install-acer-wifi-sync.command
# Remove:  sudo sh install-acer-wifi-sync.command remove
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "$(id -u)" = 0 ] || { echo "The WiFi button helper was not installed: this script needs administrator rights. Use Install Acer EFI (Extras…) or install-all-extras.command instead. Nothing was changed."; exit 1; }
[ "$1" = remove ] || case "$(sw_vers -productVersion)" in 10.6|10.6.*|10.7|10.7.*) ;; *) echo "The WiFi button helper is for Mac OS X 10.6 and 10.7. Nothing was changed."; exit 1 ;; esac
P=/Library/LaunchDaemons/org.acer5920g.wifisync.plist
D="/Library/Application Support/Acer5920G"
# 1529k: every extras run (and every staged run at start-up) stopped and started the daemon, 11 s after the start-up's
# own start: "2.4 started" two or three times per login in the 10.6.8 log. Same files and running: it is left alone.
if [ "$1" != remove ] && cmp -s "$HERE/acer-wifi-sync.py" "$D/acer-wifi-sync.py" && cmp -s "$HERE/org.acer5920g.wifisync.plist" "$P" &&
   launchctl list 2>/dev/null | awk '$3 == "org.acer5920g.wifisync" && $1 ~ /^[0-9]+$/ { f = 1 } END { exit !f }'; then
	/usr/bin/python "$D/acer-wifi-sync.py" status || true
	echo "already installed and running (same version): left running"
	exit 0
fi
launchctl unload "$P" 2>/dev/null || true
if [ "$1" = remove ]; then rm -f "$P" "$D/acer-wifi-sync.py"; echo "removed"; exit 0; fi
mkdir -p "$D"
cp "$HERE/acer-wifi-sync.py" "$D/"
cp "$HERE/org.acer5920g.wifisync.plist" "$P"
chown root:wheel "$P" "$D/acer-wifi-sync.py"
chmod 644 "$P"; chmod 755 "$D/acer-wifi-sync.py"
launchctl load "$P"
/usr/bin/python "$D/acer-wifi-sync.py" status || true
echo "installed; log: grep acer-wifi-sync /var/log/system.log   status: sudo python \"$D/acer-wifi-sync.py\" status"
