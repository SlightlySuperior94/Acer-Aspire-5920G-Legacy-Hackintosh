#!/bin/sh
# Acer 5920G - emulated NVRAM for OpenCore 1.0.8 on OpenDuet (this BIOS has no UEFI NVRAM).
#
# How it works:
#  - OpenDuet 1.0.8 (LEGACY-BOOT/boot) has OpenCore's emulated variable store built in. At every boot it loads
#    NVRAM/nvram.plist from the OpenCore EFI partition, before config.plist's NVRAM Delete/Add.
#  - This installs OpenCore's own saver (Utilities/LogoutHook/Launchd.command + nvramdump, OC 1.0.8, unmodified).
#    On 10.6/10.7 it installs as the loginwindow logout hook: at every logout, restart and shutdown it writes the
#    current NVRAM (Startup Disk choice, sound volume, keyboard layout, Bluetooth, panic info...) to nvram.plist.
#  - CTRL+Enter in the OpenCore picker also saves the chosen default entry into nvram.plist.
#  - boot-args always come from config.plist (deleted and re-added every boot).
#  - "Reset NVRAM" in the picker deletes nvram.plist.
#
# Usage:  sh install-emulated-nvram.command            install (asks for your password)
#         sh install-emulated-nvram.command status     show what is installed
#         sh install-emulated-nvram.command remove     uninstall
# Log:    /var/log/org.acidanthera.nvramhook.launchd/launchd.log
# Test:   sudo nvram acer-test=hello ; restart ; nvram acer-test   (must print hello) ; sudo nvram -d acer-test
cd "$(dirname "$0")" || exit 1
chmod +x ./Launchd.command ./nvramdump ./nvramdump32 2>/dev/null
case "$1" in
  remove|uninstall) ./Launchd.command uninstall ;;
  status)           ./Launchd.command status ;;
  *)                if ./Launchd.command install; then
                      ./Launchd.command status
                      echo
                      echo "Installed. NVRAM is saved at the next logout/restart/shutdown."
                      echo "Check with: nvram -p ; after a restart the same values must still be there."
                    else
                      echo
                      echo "NVRAM saving was not set up (see the message above)."
                      exit 1
                    fi ;;
esac
