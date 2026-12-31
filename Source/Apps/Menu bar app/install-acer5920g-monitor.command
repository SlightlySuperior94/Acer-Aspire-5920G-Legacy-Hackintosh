#!/bin/sh
# Installs AspireSMC (menu bar item: CPU / GPU / EC temperatures and clocks, fan speed and a fan minimum level,
# panel brightness, battery health, SSD link power state, last wake, WiFi / Bluetooth on / off / restart, the boot-log
# and performance collectors) AND the AspireSMC preference pane (System Preferences > Other > AspireSMC).
# Mac OS X 10.6 or later (64-bit); 2.8: 10.4 / 10.5 too (legacy-10.4-10.5/AspireSMC.app, the 32-bit build; the pane is
# one universal bundle). Sensors and the fan menu need SMC5920G 1.5.3, the WiFi light SMC5920G 1.5.4 (EFI).
# Keys (app 1.2): blue e key = AspireSMC pane, little-man key = lock screen (EFI keyboard map of 14 Nov 20:15).
# Run in Mac OS X as yourself (double-click, or: sh install-acer5920g-monitor.command)
#   /Applications/AspireSMC.app        started now and at every login (~/Library/LaunchAgents/org.acer5920g.monitor.plist;
#                                              "Start at Login" in its menu toggles that)
#   /Library/PreferencePanes/AspireSMC.prefPane
#   Asks for your password once if /Applications or /Library/PreferencePanes is not writable for you.
# Remove both:  sh install-acer5920g-monitor.command remove
HERE="$(cd "$(dirname "$0")" && pwd)"
APP="/Applications/AspireSMC.app"
PANE="/Library/PreferencePanes/AspireSMC.prefPane"
AGENT="$HOME/Library/LaunchAgents/org.acer5920g.monitor.plist"
[ "$(id -u)" != 0 ] || { echo "run it as yourself, not with sudo (it installs a login item for your account)"; exit 1; }
SRCAPP="$HERE/AspireSMC.app"
case "$(sw_vers -productVersion 2>/dev/null)" in
	10.[0-3]|10.[0-3].*) echo "AspireSMC and the pane need Mac OS X 10.4 or later"; exit 1 ;;
	10.[45]|10.[45].*) SRCAPP="$HERE/legacy-10.4-10.5/AspireSMC.app" ;;    # 2.8: the 32-bit build
esac
if [ "$1" != remove ] && [ ! -d "$SRCAPP" ]; then
	echo "AspireSMC.app is not next to this script (unzip all of EFI-5920G-READY.zip and run it from Extras)"; exit 1
fi
SUDO=""
{ [ -w /Applications ] && [ -w /Library/PreferencePanes ]; } || SUDO="sudo"
launchctl unload "$AGENT" 2>/dev/null
killall Acer5920GMonitor 2>/dev/null
killall "System Preferences" 2>/dev/null       # an open System Preferences keeps the old pane loaded
# 19 Nov: renamed AspireSMC; the copies under the old names go too (same programs, same settings)
$SUDO rm -rf "$APP" "$PANE" "/Applications/Acer5920G Monitor.app" "/Library/PreferencePanes/Acer5920G.prefPane" || { echo "could not remove the old copies"; exit 1; }
rm -rf "$HOME/Library/PreferencePanes/Acer5920G.prefPane"
rm -rf "$HOME/Library/PreferencePanes/AspireSMC.prefPane"        # an older per-user copy would shadow the new one
rm -f "$HOME/Library/Caches/com.apple.preferencepanes.cache" "$HOME/Library/Caches/com.apple.preferencepanes.searchindexcache"
if [ "$1" = remove ]; then
	rm -f "$AGENT"
	echo "removed"
	exit 0
fi
$SUDO cp -R "$SRCAPP" /Applications/ || { echo "copy to /Applications failed"; exit 1; }
# the zip may carry owner-only modes: make the bundle readable by everyone and the programs executable
$SUDO chmod -R a+rX "$APP"
$SUDO chmod 755 "$APP/Contents/MacOS/Acer5920GMonitor" "$APP/Contents/Resources/"*.command 2>/dev/null
$SUDO xattr -d com.apple.quarantine "$APP" 2>/dev/null
PANE_OK=""
if [ -d "$HERE/AspireSMC.prefPane" ]; then
	$SUDO mkdir -p /Library/PreferencePanes
	if $SUDO cp -R "$HERE/AspireSMC.prefPane" /Library/PreferencePanes/; then
		$SUDO chmod -R a+rX "$PANE"
		$SUDO chmod 755 "$PANE/Contents/MacOS/Acer5920G" "$PANE/Contents/Resources/"*.command 2>/dev/null   # Collect Logs
		$SUDO xattr -d com.apple.quarantine "$PANE" 2>/dev/null
		$SUDO touch "$PANE"
		PANE_OK=1
	fi
fi
mkdir -p "$HOME/Library/LaunchAgents"
cat > "$AGENT" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>org.acer5920g.monitor</string>
	<key>ProgramArguments</key>
	<array>
		<string>$APP/Contents/MacOS/Acer5920GMonitor</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LimitLoadToSessionType</key>
	<string>Aqua</string>
</dict>
</plist>
PLIST
case "$(sw_vers -productVersion 2>/dev/null)" in
	10.4|10.4.*)       # 2.8: 10.4's launchd has no per-user agents: a login item, and started now
		defaults read loginwindow AutoLaunchedApplicationDictionary 2>/dev/null | grep -q "$APP" || \
			defaults write loginwindow AutoLaunchedApplicationDictionary -array-add \
				"<dict><key>Hide</key><false/><key>Path</key><string>$APP</string></dict>"
		open "$APP" && echo "Installed $APP - it is in the menu bar now and starts at every login (login item)" ;;
	*)
		if launchctl load "$AGENT"; then
			echo "Installed $APP - it is in the menu bar now and starts at every login"
		else
			echo "Installed $APP, but launchctl could not start it: open it from /Applications"
		fi ;;
esac
if [ -n "$PANE_OK" ]; then echo "Installed $PANE - System Preferences > Other > AspireSMC"
elif [ -d "$HERE/AspireSMC.prefPane" ]; then echo "Could not install the preference pane"; exit 1
else echo "(AspireSMC.prefPane not found next to this script: pane not installed)"; fi
exit 0
