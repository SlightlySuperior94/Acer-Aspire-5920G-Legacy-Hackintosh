#!/bin/sh
# Install (or remove) the webcam auto-kick LaunchAgent for the current user.
#   sh install-webcam-autokick.command B        install, variant B (use the variant that worked with --kick)
#   sh install-webcam-autokick.command remove   uninstall
# It runs `uvc-probe.py --autokick` in the background: every time an app starts the camera it re-sends the
# UVC PROBE/COMMIT negotiation 1.5 s later. Log: ~/Library/Logs/uvc-autokick.log
# 1529v (log pass O1): only the Crystal Eye (vendor 0x064e); without --vid it took any UVC camera (a real Mac's FaceTime HD)
HERE=$(cd "$(dirname "$0")" && pwd)
DEST="$HOME/Library/Application Support/Aspire5920G"
PLIST="$HOME/Library/LaunchAgents/com.aspire5920g.uvc-autokick.plist"
if [ "$1" = "remove" ]; then
  launchctl unload "$PLIST" 2>/dev/null; rm -f "$PLIST"; echo "Removed."; exit 0
fi
{ [ -x /usr/bin/python ] && /usr/bin/python -c 'import ctypes' 2>/dev/null; } || { echo "The webcam helper needs Mac OS X 10.5 to macOS 12.2 (it uses Apple's Python). Nothing was changed."; exit 1; }
V=$(echo "${1:-B}" | tr 'abcd' 'ABCD')
case "$V" in A|B|C|D|E) ;; *) echo "variant must be A, B, C, D or E"; exit 1;; esac
mkdir -p "$DEST" "$HOME/Library/LaunchAgents" "$HOME/Library/Logs" || exit 1
cp "$HERE/uvc-probe.py" "$DEST/uvc-probe.py" || exit 1
cat > "$PLIST" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>com.aspire5920g.uvc-autokick</string>
	<key>ProgramArguments</key>
	<array>
		<string>/bin/sh</string>
		<string>-c</string>
		<string>n=0; while [ \$n -lt 3 ]; do /usr/bin/python "$DEST/uvc-probe.py" --autokick --vid 0x064e --variant=$V; n=\$((n+1)); sleep 60; done</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>StandardOutPath</key>
	<string>$HOME/Library/Logs/uvc-autokick.log</string>
	<key>StandardErrorPath</key>
	<string>$HOME/Library/Logs/uvc-autokick.log</string>
</dict>
</plist>
EOF
# 1529k (27 Nov, the staged run at start-up): with nobody logged in there is no per-user launchd to load it into -
# launchctl printed "Could not open job overrides database ... Permission denied" / "launch_msg(): Socket is not
# connected" and still returned 0. The agent's plist is in place: it loads at the login.
if [ "$2" = noload ] || [ "$(ls -l /dev/console 2>/dev/null | awk '{ print $3 }')" != "$(id -un)" ]; then
  echo "Installed (variant $V); it loads at the next login. Log: ~/Library/Logs/uvc-autokick.log"
  exit 0
fi
launchctl unload "$PLIST" 2>/dev/null
launchctl load "$PLIST" && echo "Installed (variant $V). Log: ~/Library/Logs/uvc-autokick.log"
