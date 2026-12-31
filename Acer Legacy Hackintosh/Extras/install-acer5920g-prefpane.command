#!/bin/sh
# Installs the AspireSMC preference pane (System Preferences > Other > AspireSMC): panel brightness, WiFi / Bluetooth radio on, off
# and restart (radio off 0.5 s, on), CPU / fan / GPU status and the last sleep/wake record, all through SMC5920G.kext
# from the EFI (every config except config-nosensors). 10.6 / 10.7, 64-bit System Preferences.
# Run in Mac OS X:  sudo sh install-acer5920g-prefpane.command      Remove:  sudo sh install-acer5920g-prefpane.command remove
# The acer-wifi-sync daemon (install-acer-wifi-sync.command) powers the AirPort interface to match the radio.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "$(id -u)" = 0 ] || { echo "The AspireSMC pane was not installed: this script needs administrator rights. Use Install Acer EFI (Extras…) or install-all-extras.command instead. Nothing was changed."; exit 1; }
if [ "$1" = remove ]; then echo "Removing the AspireSMC preference pane…"; else echo "Installing the AspireSMC preference pane…"; fi
rm -rf /Library/PreferencePanes/AspireSMC.prefPane
rm -rf /Library/PreferencePanes/Acer5920G.prefPane        # the name before 19 Nov
if [ "$1" = remove ]; then echo "Removed the AspireSMC preference pane."; exit 0; fi
cp -R "$HERE/AspireSMC.prefPane" /Library/PreferencePanes/
chown -R root:wheel /Library/PreferencePanes/AspireSMC.prefPane
chmod -R 755 /Library/PreferencePanes/AspireSMC.prefPane
# an open System Preferences keeps the old pane loaded, and 10.6 / 10.7 cache pane icons per user
killall "System Preferences" 2>/dev/null || true
UH="$(eval echo "~${SUDO_USER:-root}")"
rm -f "$UH/Library/Caches/com.apple.preferencepanes.cache" "$UH/Library/Caches/com.apple.preferencepanes.searchindexcache" 2>/dev/null || true
touch /Library/PreferencePanes/AspireSMC.prefPane
echo "Installed the AspireSMC pane: it is in System Preferences > Other > AspireSMC."

