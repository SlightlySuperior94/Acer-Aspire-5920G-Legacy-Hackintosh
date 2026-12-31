#!/bin/sh
# Installs the VoodooHDA preference pane (VoodooHDA 2.9.2 project, Clover V15 package by chris1111, 10.6+ i386/x86_64)
# for the VoodooHDA-5920G 2.9.0d10 kext in the EFI. Run in Mac OS X:  sudo sh install-voodoohda-prefpane.command
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
[ "$(id -u)" = 0 ] || { echo "The VoodooHDA pane was not installed: this script needs administrator rights. Use Install Acer EFI (Extras…) or install-all-extras.command instead. Nothing was changed."; exit 1; }
case "$(sw_vers -productVersion)" in 10.[6-9]|10.[6-9].*|10.1[0-5]|10.1[0-5].*) ;; *) echo "The VoodooHDA pane is for Mac OS X 10.6 to macOS 10.15. Nothing was changed."; exit 1 ;; esac
echo "Installing the VoodooHDA preference pane…"
rm -rf /Library/PreferencePanes/VoodooHDA.prefPane
cp -R "$HERE/VoodooHDA.prefPane" /Library/PreferencePanes/
chown -R root:wheel /Library/PreferencePanes/VoodooHDA.prefPane
chmod -R u+rwX,go+rX,go-w /Library/PreferencePanes/VoodooHDA.prefPane     # 1529ab: not every file executable
xattr -dr com.apple.quarantine /Library/PreferencePanes/VoodooHDA.prefPane 2>/dev/null || find /Library/PreferencePanes/VoodooHDA.prefPane -exec xattr -d com.apple.quarantine {} \; 2>/dev/null || true
echo "Installed the VoodooHDA pane: it is in System Preferences > Other > VoodooHDA."

