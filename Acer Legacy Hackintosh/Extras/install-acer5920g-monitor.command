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
[ "$(id -u)" != 0 ] || { echo "AspireSMC was not installed: this script was started as root, but it sets up a login item for your own account. Double-click it instead. Nothing was changed."; exit 1; }
SRCAPP="$HERE/AspireSMC.app"
case "$(sw_vers -productVersion 2>/dev/null)" in
	10.[0-3]|10.[0-3].*) echo "AspireSMC was not installed: it needs Mac OS X 10.4 or later. Nothing was changed."; exit 1 ;;
	10.[45]|10.[45].*) SRCAPP="$HERE/legacy-10.4-10.5/AspireSMC.app" ;;    # 2.8: the 32-bit build
esac
# 1529ab (audit): the 10.6+ build is x86_64 only; a 32-bit-only Core Duo gets the 32-bit build on any release
[ "$(sysctl -n hw.optional.x86_64 2>/dev/null)" = 1 ] || SRCAPP="$HERE/legacy-10.4-10.5/AspireSMC.app"
# rule 23 (arm64): Apple silicon (hw.optional.arm64 1, under Rosetta too) gets only the arm64 builds in Apple Silicon/
SRCPANE="$HERE/AspireSMC.prefPane"
if [ "$(sysctl -n hw.optional.arm64 2>/dev/null)" = 1 ]; then
	SRCAPP="$HERE/Apple Silicon/AspireSMC.app"; SRCPANE="$HERE/Apple Silicon/AspireSMC.prefPane"
	if [ "$1" != remove ] && [ "$1" != pane ] && [ ! -d "$SRCAPP" ]; then echo "AspireSMC: no Apple silicon build in this zip, skipped"; exit 0; fi
fi
# 10 Dec: "pane" = the preference pane only (an XPS 15 9550 with XPSSMC's own menu app: no AspireSMC menu / login item)
if [ "$1" = pane ]; then
	[ -d "$SRCPANE" ] || { echo "The preference pane was not installed: AspireSMC.prefPane is not next to this script. Open the disk image again to get it."; exit 1; }
	SUDO=""; [ -w /Library/PreferencePanes ] || SUDO=sudo
	killall "System Preferences" "System Settings" 2>/dev/null
	$SUDO rm -rf "$PANE" /Library/PreferencePanes/Acer5920G.prefPane "$HOME/Library/PreferencePanes/AspireSMC.prefPane" "$HOME/Library/PreferencePanes/Acer5920G.prefPane"
	$SUDO mkdir -p /Library/PreferencePanes && $SUDO cp -R "$SRCPANE" /Library/PreferencePanes/ || { echo "The preference pane was not installed: the copy failed (is the disk full?). Free some space and try again."; exit 1; }
	$SUDO chmod -R u+rwX,go+rX,go-w "$PANE"
	$SUDO chmod 755 "$PANE/Contents/MacOS/Acer5920G" "$PANE/Contents/Resources/"*.command 2>/dev/null
	$SUDO xattr -dr com.apple.quarantine "$PANE" 2>/dev/null
	$SUDO touch "$PANE"
	echo "Installed $PANE (pane only: the XPSSMC menu app stays the menu bar item)."
	exit 0
fi
if [ "$1" != remove ] && [ ! -d "$SRCAPP" ]; then
	echo "AspireSMC was not installed: AspireSMC.app is not next to this script. Open the disk image again and start it from its Extras folder. Nothing was changed."; exit 1
fi
if [ "$1" = remove ]; then echo "Removing AspireSMC and its preference pane…"; else echo "Installing AspireSMC and its preference pane…"; fi
# deep2g (17 Dec): macOS 13+ (Darwin 22+) App Management (TCC) refuses changes to an app bundle in Applications made by
# a process it has not allowed ("Operation not permitted"). It is never bypassed: the app is reported as not installed,
# its login item and start are skipped (the pane still goes in), and the script ends with 77 (install-all-extras: "not
# installed"). am_blocked <error text>: 0 (and the message) when that was the cause.
APPBLK=""
am_blocked() {
	[ "$(uname -r | cut -d. -f1)" -ge 22 ] 2>/dev/null || return 1
	case "$1" in *"Operation not permitted"*) ;; *) return 1 ;; esac
	echo "AspireSMC.app was not installed: macOS App Management blocked the change in Applications ($(echo "$1" | head -1))."
	echo "To allow it: System Settings > Privacy & Security > App Management, switch on Terminal, then run this again."
	echo "Or drag $SRCAPP into Applications yourself. Its login item and start were skipped."
	APPBLK=1
	return 0
}
SUDO=""
{ [ -w /Applications ] && [ -w /Library/PreferencePanes ]; } || { SUDO="sudo"; echo "Your administrator password is needed to write to Applications and the system's preference panes."; }
launchctl unload "$AGENT" 2>/dev/null
killall Acer5920GMonitor 2>/dev/null
killall "System Preferences" 2>/dev/null       # an open System Preferences keeps the old pane loaded
# 19 Nov: renamed AspireSMC; the copies under the old names go too (same programs, same settings)
E=$($SUDO rm -rf "$APP" "$PANE" "/Applications/Acer5920G Monitor.app" "/Library/PreferencePanes/Acer5920G.prefPane" 2>&1) || { [ "$1" != remove ] && am_blocked "$E"; } || { echo "$E"; echo "AspireSMC was not installed: the old copies could not be removed (was the password refused?). Start the script again. Nothing was changed."; exit 1; }
rm -rf "$HOME/Library/PreferencePanes/Acer5920G.prefPane"
rm -rf "$HOME/Library/PreferencePanes/AspireSMC.prefPane"        # an older per-user copy would shadow the new one
rm -f "$HOME/Library/Caches/com.apple.preferencepanes.cache" "$HOME/Library/Caches/com.apple.preferencepanes.searchindexcache"
if [ "$1" = remove ]; then
	rm -f "$AGENT"
	echo "Removed AspireSMC, its login item and its preference pane."
	exit 0
fi
[ -z "$APPBLK" ] && { E=$($SUDO cp -R "$SRCAPP" /Applications/ 2>&1) || am_blocked "$E" || { echo "$E"; echo "AspireSMC was not installed: the copy to Applications failed (is the disk full?). Free some space and try again."; exit 1; }; }
# the zip may carry owner-only modes: make the bundle readable by everyone and the programs executable
[ -z "$APPBLK" ] && { E=$($SUDO chmod -R u+rwX,go+rX,go-w "$APP" 2>&1) || am_blocked "$E"; }
if [ -z "$APPBLK" ]; then
$SUDO chmod 755 "$APP/Contents/MacOS/Acer5920GMonitor" "$APP/Contents/Resources/"*.command 2>/dev/null
[ -z "$(find "$APP" \( ! -perm -004 -o -perm -020 -o -perm -002 -o \( -type d ! -perm -001 \) \) -print 2>/dev/null | head -1)" ] || { echo "AspireSMC was not installed: some of its files could not be made readable for every user. Check the disk with Disk Utility and try again."; exit 1; }   # 10 Dec
E=$($SUDO xattr -dr com.apple.quarantine "$APP" 2>&1) || E=$($SUDO find "$APP" -exec xattr -d com.apple.quarantine {} \; 2>&1)   # 1529ab: the whole bundle
am_blocked "$E"
fi
PANE_OK=""
if [ -d "$SRCPANE" ]; then
	$SUDO mkdir -p /Library/PreferencePanes
	if $SUDO cp -R "$SRCPANE" /Library/PreferencePanes/; then
		$SUDO chmod -R u+rwX,go+rX,go-w "$PANE"
		$SUDO chmod 755 "$PANE/Contents/MacOS/Acer5920G" "$PANE/Contents/Resources/"*.command 2>/dev/null   # Collect Logs
		$SUDO xattr -dr com.apple.quarantine "$PANE" 2>/dev/null || $SUDO find "$PANE" -exec xattr -d com.apple.quarantine {} \; 2>/dev/null
		$SUDO touch "$PANE"
		PANE_OK=1
	fi
fi
if [ -z "$APPBLK" ]; then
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
		open "$APP" && echo "Installed $APP: it is in the menu bar now and starts at every login (login item)." ;;
	*)
		if launchctl load "$AGENT"; then
			echo "Installed $APP: it is in the menu bar now and starts at every login."
		else
			echo "Installed $APP, but it did not start now. Open it from Applications; it starts by itself at the next login."
		fi ;;
esac
fi
MB="the menu bar app is installed"; [ -n "$APPBLK" ] && MB="the menu bar app is not installed either (see above)"
if [ -n "$PANE_OK" ]; then echo "Installed $PANE: it is in System Preferences > Other > AspireSMC."
elif [ -d "$SRCPANE" ]; then echo "The preference pane was not installed: the copy failed (is the disk full?). Free some space and try again; $MB."; exit 1
else echo "The preference pane was not installed: AspireSMC.prefPane is not next to this script. Open the disk image again to get it; $MB."; fi

[ -n "$APPBLK" ] && exit 77      # deep2g: AspireSMC.app not installed (App Management)
exit 0
