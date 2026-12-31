#!/bin/sh
# Acer 5920G - Lion installer log capture (the GUI never appears, so nothing can be read off the screen).
# Boot the installer in single-user mode (Cmd+S in the OpenCore picker, or boot-args -s), then at the root# prompt:
#     mount -t msdos /dev/disk0s1 /Volumes        (disk1s1 if the EFI folder is on the USB stick)
#     sh /Volumes/EFI/ld.sh
#     exit
# The boot then continues as normal. This script keeps running in the background and writes snapshots to
# EFI/liondiag/ on the EFI partition at 0, 90, 180, 300 and 600 seconds. Wait 10 minutes (or as long as you can),
# then power off and send the EFI/liondiag folder. Nothing on the installer or the disk is changed.
cd "`dirname "$0"`" || exit 1
mkdir -p liondiag && cd liondiag || exit 1
snap() {
    mkdir -p "$1"
    dmesg > "$1/dmesg.txt" 2>&1
    kextstat > "$1/kextstat.txt" 2>&1
    ps axww > "$1/ps.txt" 2>&1
    ioreg -lw0 > "$1/ioreg.txt" 2>&1
    pmset -g > "$1/pmset.txt" 2>&1
    for f in /var/log/system.log /var/log/kernel.log /var/log/install.log /var/log/windowserver.log \
             /var/log/windowserver_last.log /Library/Logs/DiagnosticReports/* /Library/Logs/CrashReporter/*; do
        [ -f "$f" ] && cp "$f" "$1/" 2>/dev/null
    done
    date > "$1/done.txt" 2>&1
    sync
}
echo "lion-diag: first snapshot..."
snap t000
(
    trap '' HUP INT TERM QUIT
    sleep 90;  snap t090
    sleep 90;  snap t180
    sleep 120; snap t300
    sleep 300; snap t600
) > /dev/null 2>&1 < /dev/null &
echo "lion-diag: running in the background (snapshots at 90, 180, 300, 600 s into EFI/liondiag)."
echo "Now type:  exit"
