#!/bin/bash
# names_test.sh PACKAGE   on a Mac: makes up two users (one is called like an everyday word) and a second system, fills the
# logs with their names, runs Collect Logs and the two small report tools, and fails when a name is left in what they made. For a throwaway machine only: it adds a user and writes to /var/log.
set -eu
pkg=$1; here=$(cd "$(dirname "$0")" && pwd); me=$(id -un)
[ "${CI:-}" = true ] || { echo "Only for a test machine (CI=true)."; exit 2; }
sudo sysadminctl -addUser jane -fullName "Jane Appleseed" -password "$(uuidgen)" -home /Users/jane >/dev/null 2>&1 || true
sudo sysadminctl -addUser mark -fullName "Mark Long" -password "$(uuidgen)" -home /Users/mark >/dev/null 2>&1 || true
lines() {      # lines USER HOST: how the systems write a name into their logs
    for i in 1 2 3; do
        printf 'Dec 31 1%s:01:07 %s shutdown[7157]: reboot by %s:\n' $i "$2" "$1"
        printf 'Dec 31 1%s:02:07 %s sudo[11082]:     %s : TTY=ttys000 ; PWD=/Users/%s/Desktop ; USER=root ; COMMAND=/bin/ls\n' $i "$2" "$1" "$1"
        printf 'Dec 31 1%s:03:07 %s SecurityAgent[274]: User info context values set for %s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:04:07 %s authorizationhost[87]: in pam_sm_authenticate(): Got user: %s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:05:07 %s Installer[460]: Env: HOME=/Users/%s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:06:07 %s com.apple.loginwindow[243]: Login Window: Home: /Users/%s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:07:07 %s installd[300]: TargetUserSession 501 for %s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:08:07 %s loginwindow[243]: configured autologin for %s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:09:07 %s Installer[460]: Agent for %s (501), mail %s@example.com\n' $i "$2" "$1" "$1"
        printf 'Dec 31 1%s:10:07 %s login[310]: USER_PROCESS: 310 ttys000 user %s\n' $i "$2" "$1"
        printf 'Dec 31 1%s:10:27 %s service[351]: ./postinstall: + create_user %s buildmac %s\n' $i "$2" "$1" "$1"
        printf 'Dec 31 1%s:11:07 %s kernel[0]: AppleBCM VoodooSDHC: bus mark ok, max clock 50 MHz, long wait\n' $i "$2"
    done
}
run() { printf 'Install Acer EFI on OS X 10.10.5 for %s (/Users/%s)\nBacked up to /Users/%s/Desktop/EFI-Backup\n' "$1" "$1" "$1"; }
crash() { printf 'Process:         AspireSMC [99]\nPath:            /Users/%s/Applications/AspireSMC.app/Contents/MacOS/AspireSMC\nParent Process:  launchd [1]\nUser ID:         502\n\nDate/Time:       2026-12-31 10:00:00 +0000\n' "$1"; }
fill() {       # fill ROOT USER HOST
    sudo mkdir -p "$1/private/var/log" "$1/Library/Logs/Acer5920G" "$1/Users/$2/Library/Logs/DiagnosticReports"
    lines "$2" "$3" | sudo tee -a "$1/private/var/log/system.log" >/dev/null; lines "$2" "$3" | sudo tee -a "$1/private/var/log/install.log" >/dev/null
    run "$2" | sudo tee "$1/Library/Logs/Acer5920G/install-acer-efi-install-20261231-100000.txt" >/dev/null
    crash "$2" | sudo tee "$1/Users/$2/Library/Logs/DiagnosticReports/AspireSMC_2026-12-31-100000_$3.crash" >/dev/null
}
fill "" jane Janes-MacBook; fill "" mark Janes-MacBook; fill "" "$me" Janes-MacBook
o="$PWD/disks/Yosemite"; mkdir -p "$o/System/Library/CoreServices"; cp /System/Library/CoreServices/SystemVersion.plist "$o/System/Library/CoreServices/"
/usr/libexec/PlistBuddy -c 'Set :ProductVersion 10.10.5' "$o/System/Library/CoreServices/SystemVersion.plist"
fill "$o" jane Janes-MacBook; fill "$o" mary Marys-iMac       # mary has an account on the other system only
sudo chmod -R a+rX "$o"; mkdir -p logs small/Desktop
EFI5920G_VOLUMES="$PWD/disks" EFI5920G_LOG_DEST="$PWD/logs" bash "$pkg/collect-boot-logs.command" < /dev/null > collect.txt 2>&1 || true
tail -3 collect.txt; ls -la logs; unzip -l logs/*.zip | grep -i -c "other-systems/" || true
for t in collect-ethernet-diag.command Extras/collect-sd-diag.command; do HOME="$PWD/small" sh "$pkg/$t" < /dev/null > /dev/null 2>&1 || true; done
ls -la small/Desktop; [ "$(ls small/Desktop | wc -l)" -ge 2 ] || { echo "A report tool made no report."; exit 1; }
if ! grep -q 'bus mark ok, max clock 50 MHz, long wait' small/Desktop/*; then echo "An everyday word was taken for a name:"; grep -h 'clock 50 MHz' small/Desktop/* | head -3; exit 1; fi
cp small/Desktop/* logs/
everyday() { for u in "$@"; do printf '%s\n' "/Users/$u" "by $u" "user: $u" "user $u" "for $u" "autologin for $u" "create_user $u" "buildmac $u" "$u :" "$u@example.com"; done; }      # an everyday word counts only where a name stands
IFS='
'; python3 "$here/names_check.py" logs jane janes mary marys appleseed marks "Mark Long" $(everyday mark "$me")
