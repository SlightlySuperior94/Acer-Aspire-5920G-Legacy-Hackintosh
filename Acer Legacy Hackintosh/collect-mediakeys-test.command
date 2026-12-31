#!/bin/bash
# collect-mediakeys-test.command - Acer Aspire 5920G (27 Nov 2026, round 1529j): the guided media key test on its own.
# The light-up media keys on the right and the 4-way scroll button between the trackpad buttons both reach the trackpad
# driver as "extended buttons", and the media keys still scrolled. This asks for nine touches, one at a time (four media
# keys from the top, one slide down the strip, then the 4-way button up, down, left, right), moves on by itself when
# the trackpad reports one (or after 12 s), and writes what arrived for each to 5920G-media-keys-<date>.txt on the
# Desktop. About a minute; no password; nothing on the system is changed. Mac OS X 10.6 - 10.11.
# It is the same test Collect Logs runs once by itself; here it always runs. Started by the AspireSMC pane
# (Collect Logs > Media keys test) or by a double-click; collect-boot-logs.command has to be next to it.
HERE="$(cd "$(dirname "$0")" && pwd)"
[ -f "$HERE/collect-boot-logs.command" ] || { echo "Could not start: collect-boot-logs.command is missing from $HERE. Copy the whole Extras folder again, then try again."
    [ "${EFI5920G_GUI:-}" = 1 ] && echo "@@FAIL collect-boot-logs.command is not next to this script"; exit 1; }
# 1529v3b: EFI5920G_GUI / EFI5920G_LOG_DEST pass through; collect-boot-logs prints the @@STEP / @@DONE / @@FAIL lines
EFI5920G_MEDIAKEYS=only /bin/bash "$HERE/collect-boot-logs.command"
