#!/bin/sh
# 5920G-installer-diag.sh - run INSIDE a Mac OS X installer started from a 5920G installer stick, when the installer
# misbehaves (no internal disk to install on, a device missing, a hang before the window). Written onto every stick by
# make-installer-usb.command (32, 21 Nov 2026: "Yosemite installer can't see internal SSD" - the installer's own logs
# live in a RAM disk and are gone after the restart).
#
#   Utilities > Terminal, then one of:
#     sh /5920G-installer-diag.sh                     (10.7 - 10.12 sticks: the installer runs from the stick itself)
#     sh /Volumes/Install*/5920G-installer-diag.sh    (10.13+ sticks, or when the first one is not found)
#
# It only reads: OS, boot-args, every PCI device with the driver attached to it, storage (SATA / PATA / USB) drivers
# and disks, kexts, kernel messages and the installer's log. The report goes to the stick's EFI partition (FAT32,
# mounted for the copy), where collect-boot-logs.command picks it up on the next run with the stick plugged in, and to
# /tmp. Nothing on the internal disk is touched.
PATH=/bin:/sbin:/usr/bin:/usr/sbin
ts=$(date +%Y%m%d-%H%M%S)
# 1530: no MAC addresses, serial numbers or UUIDs in what this writes (as collect-boot-logs): awk marks the lines that
# could hold one, sed rewrites only those; serials / UUIDs keep their last 4 characters (BSD awk / sed, 10.4+)
priv() {
	P1=$(printf '\001')
	tr -d '\000' | LC_ALL=C awk '/[0-9A-Fa-f]:[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f][0-9A-Fa-f]?:[0-9A-Fa-f]|[0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]-[0-9A-Fa-f][0-9A-Fa-f]-|erial|UUID|uuid|MLB|ROM|SSN|system-id|ddress/ { print "\001" $0; next } { print }' |
	LC_ALL=C sed -E -e "/^$P1/!b" -e "s/^$P1//" \
		-e 's/([0-9A-Fa-f]{1,2}:){5,7}[0-9A-Fa-f]{1,2}/REDACTED/g' -e 's/([0-9A-Fa-f]{2}-){5,7}[0-9A-Fa-f]{2}/REDACTED/g' \
		-e 's/("(IOMACAddress|local-mac-address|mac-address|BluetoothDeviceAddressData|BluetoothDeviceAddress|serial-number|SystemSerialNumber|system-id|platform-uuid|SystemUUID|MLB|ROM)" = <)[^>]*>/\1REDACTED>/g' \
		-e 's/("(IOPlatformSerialNumber|IOPlatformUUID|SystemSerialNumber|SystemUUID|MLB)" = ")[^"]*([^"]{4})"/\1…\3"/g' \
		-e 's/((Serial Number[^:]*|Hardware UUID|Platform UUID|MLB): +)[^ ]*([^ ]{4})$/\1…\3/' \
		-e 's/(Setting (HW_)?(SSN|MLB|system-id) )[^ ]*([^ ]{4})/\1…\4/g' \
		-e 's/(:(ROM|MLB|SSN|SystemSerialNumber|system-id|HW_ROM|HW_MLB|HW_SSN)[[:cntrl:]]).*/\1REDACTED/'
}
priv_file() { priv < "$1" > "$1.p" 2>/dev/null && [ -s "$1.p" ] && mv "$1.p" "$1"; rm -f "$1.p"; }
# 35 (25 Nov 2026, instant power-off late in 10.8 / 10.10 installs): "watch" writes one line every 10 s with the
# temperatures and the SMC5920G thermal guard state to the stick itself (the folder of this script; /tmp if that is
# read-only), synced each time, so the last lines survive a power cut:
#     sh /5920G-installer-diag.sh watch &          (before clicking Install; collect-boot-logs.command picks the file up)
if [ "$1" = watch ]; then
	d=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
	f="$d/5920G-installer-temps-$ts.txt"
	( : >> "$f" ) 2>/dev/null || f="/tmp/5920G-installer-temps-$ts.txt"
	echo "Recording the temperatures every 10 seconds into $f until this window is closed…"
	echo "5920G installer temperatures $ts  $(sw_vers -productVersion 2>/dev/null)  boot-args: $(nvram boot-args 2>/dev/null | cut -f2-)" >> "$f"
	while :; do
		l=$(ioreg -w0 -r -c SMC5920G 2>/dev/null | awk -F' = ' '
			/"(thermal-guard|guard-temp|guard-peak|guard-odcm|ec-cpu-temp|ec-gpu-temp|gpu-temp|fan-rpm|plimit-cpu|ec-tj85|smc5920g-version)"/ {
				k = $1; gsub(/^[ |]*"/, "", k); gsub(/"$/, "", k); printf "%s=%s  ", k, $2 }')
		echo "$(date '+%H:%M:%S')  ${l:-SMC5920G not loaded}  load $(sysctl -n vm.loadavg 2>/dev/null)" >> "$f"
		sync
		sleep 10
	done
fi
name="5920G-installer-diag-$ts.txt"
out="/tmp/$name"
echo "Collecting what the installer sees (disks, devices, drivers, logs)…"
{
	echo "5920G installer diagnostics $ts"
	sw_vers 2>&1; uname -a
	echo "model: $(sysctl -n hw.model 2>/dev/null)  cpu: $(sysctl -n machdep.cpu.brand_string 2>/dev/null)  RAM: $(( $(sysctl -n hw.memsize 2>/dev/null || echo 0) / 1048576 )) MB"
	echo "boot-args: $(nvram boot-args 2>/dev/null | cut -f2-)"
	echo "OpenCore: $(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null | cut -f2-)  config: $(nvram acer5920g-config 2>/dev/null | cut -f2-)"
	echo "started from: $(nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:boot-path 2>/dev/null | cut -f2-)"
	echo "root: $(df / 2>/dev/null | awk 'NR==2 { print $1 }')"
	echo
	echo "== temperatures / thermal guard (SMC5920G)"
	ioreg -w0 -r -c SMC5920G 2>/dev/null | grep -E '"(thermal-guard|guard-[a-z]+|ec-cpu-temp|ec-gpu-temp|gpu-temp|ec-tj85|fan-rpm|plimit-cpu|smc5920g-version)"' | sed 's/^[ |]*//'
	echo
	echo "== disks"
	diskutil list 2>&1
	echo
	echo "== PCI devices: vendor:device, name, driver(s) attached (none = no driver in this installer)"
	ioreg -w0 -p IOService -r -c IOPCIDevice -l 2>/dev/null | awk '
		function out() { if (n != "" && vid != "") print "  " vid ":" did "  " n }
		/^[ |]*\+-o / { out(); n = $0; sub(/^[ |]*\+-o /, "", n); sub(/  <class.*/, "", n); vid = did = "" }
		/"vendor-id" = </ { v = $NF; gsub(/[<>]/, "", v); vid = substr(v, 3, 2) substr(v, 1, 2) }
		/"device-id" = </ { v = $NF; gsub(/[<>]/, "", v); did = substr(v, 3, 2) substr(v, 1, 2) }
		END { out() }
	' 2>/dev/null
	echo "-- each PCI device and the driver objects under it"
	ioreg -w0 -p IOService -r -c IOPCIDevice -d 2 2>/dev/null | grep -E '\+-o' | sed 's/  <class \([^,]*\),.*/  [\1]/' | head -n 200
	echo
	echo "== SATA / PATA / AHCI / USB storage objects"
	ioreg -w0 -p IOService -l 2>/dev/null | grep -E '\+-o .*(AHCI|ATA|PIIX|Storage|IOSCSI|USBMass)' | sed 's/^[ |]*//' | head -n 80
	echo
	echo "== SATA controller 8086:2829 (ICH8M) and below"
	ioreg -w0 -l -p IOService -n SATA@1F,2 2>/dev/null | head -n 160
	echo
	echo "== kexts (not com.apple + storage / USB / network / audio / graphics ones)"
	kextstat 2>/dev/null | grep -v -E 'com\.apple\.(kpi|iokit\.IOHIDFamily|driver\.AppleHIDKeyboard)' | grep -i -E -v '^ *Index' | \
		grep -i -E 'ahci|ata|storage|scsi|usb|ethernet|network|80211|airport|brcm|bcm|nvda|nv50|geforce|hda|alc|audio|lilu|smc|5920|ps2|lpc|sdhc|acpi|pci' | cut -c1-160
	echo
	echo "== kernel messages"
	dmesg 2>/dev/null | tail -n 600
	echo
	echo "== installer log (last 400 lines)"
	tail -n 400 /var/log/install.log 2>/dev/null
	echo
	echo "== system log, storage and kext lines"
	grep -a -i -E 'ahci|disk[0-9]|kext|Couldn.t alloc|not loadable|failed to load|link failed|IOATA|PIIX' /var/log/system.log 2>/dev/null | tail -n 300
} > "$out" 2>&1
priv_file "$out"
echo "Wrote the report ($(wc -l < "$out" | tr -d ' ') lines). Copying it to the stick's EFI partition…"

# the stick: the whole disk that holds / (10.7 - 10.12) or the one this script is on (10.13+)
here=$(cd "$(dirname "$0")" 2>/dev/null && df . 2>/dev/null | awk 'NR==2 { print $1 }')
for dev in "$here" "$(df / 2>/dev/null | awk 'NR==2 { print $1 }')"; do
	d=${dev#/dev/}; d=${d%s[0-9]*}
	case $d in disk[0-9]*) ;; *) continue ;; esac
	esp="${d}s1"
	diskutil info "$esp" 2>/dev/null | grep -q -E 'EFI|MS-DOS|FAT' || continue
	mp=$(diskutil info "$esp" 2>/dev/null | sed -n 's/.*Mount Point: *//p')
	mounted=""
	if [ -z "$mp" ] || [ ! -d "$mp" ]; then
		mkdir -p /tmp/5920g-esp && mount -t msdos "/dev/$esp" /tmp/5920g-esp 2>/dev/null && mp=/tmp/5920g-esp && mounted=1
		[ -n "$mounted" ] || { diskutil mount "$esp" >/dev/null 2>&1 && mp=$(diskutil info "$esp" | sed -n 's/.*Mount Point: *//p') && mounted=2; }
	fi
	if [ -n "$mp" ] && cp "$out" "$mp/$name" 2>/dev/null; then
		sync
		echo "Saved $name to the stick's EFI partition ($esp). Collect Logs picks it up from there when it runs with the stick plugged in."
		[ "$mounted" = 1 ] && umount /tmp/5920g-esp 2>/dev/null
		[ "$mounted" = 2 ] && diskutil unmount "$esp" >/dev/null 2>&1
		exit 0
	fi
	[ "$mounted" = 1 ] && umount /tmp/5920g-esp 2>/dev/null
	[ "$mounted" = 2 ] && diskutil unmount "$esp" >/dev/null 2>&1
done
echo "The report could not be saved to the stick's EFI partition (it was not found or is read-only), so it stays in $out."
echo "Copy it to another USB disk before restarting, or take photos of it on screen (type: less $out)."
exit 1
