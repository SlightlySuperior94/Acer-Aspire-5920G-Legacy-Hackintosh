#!/bin/sh
# Acer 5920G - Ricoh card reader diagnostics (R5C822 SD via VoodooSDHC-5920G; R5C843 MMC, R5C592 Memory Stick,
# R5C852 xD have no OS X driver). Run in Mac OS X after inserting an SD card (leave it in ~10 s):
#   sh collect-sd-diag.command        (writes ~/Desktop/sd-diag-*.txt)
OUT="$HOME/Desktop/sd-diag-$(date +%Y%m%d-%H%M%S).txt"
echo "Collecting the card reader state into ${OUT##*/}…"
klog() {      # 1529i: the kernel's lines - kernel.log (10.5 - 10.7), system.log (10.4, 10.8 - 10.11), the unified log (10.12+)
	if [ -f /var/log/kernel.log ]; then cat /var/log/kernel.log
	elif grep -a -q ' kernel\[' /var/log/system.log 2>/dev/null; then grep -a ' kernel\[' /var/log/system.log
	elif [ -x /usr/bin/log ]; then /usr/bin/log show --last 30m --style syslog --predicate 'process == "kernel"' 2>/dev/null
	fi
}
kmsg() { dmesg 2>/dev/null | grep . || klog | tail -n 3000; }      # dmesg needs an administrator on newer systems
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
{
echo "### system"; sw_vers; uname -a; date
echo; echo "### kext"; kextstat | egrep -i 'sdhc|storage|IOPCI'
echo; echo "### Ricoh functions (09.0-09.4): driver attached? BARs?"
ioreg -lw0 -c IOPCIDevice | egrep -i '\+-o |"(vendor-id|device-id|class-code|assigned-addresses|IOName)"' | egrep -i -A6 '\+-o .*(pci1180|SDHC|SD@|MMC|Memory|xD)'
echo; echo "### VoodooSDHC objects and media"
ioreg -lw0 -r -c AppleSDXC     # VoodooSDHC-5920G runs as class AppleSDXC (P8)
ioreg -lw0 -c IOBlockStorageDevice | egrep -i '\+-o |Product|Vendor|Size|Removable|Ejectable'
echo; echo "### disks"; diskutil list
echo; echo "### kernel messages"; kmsg | egrep -i 'sdhc|voodoosd|ricoh|1180|mmc|card'
echo; echo "### kernel log (last 200 matching lines)"; klog | egrep -i 'sdhc|voodoosd' | tail -200
} > "$OUT" 2>&1
# 1529v: no typed keys in the file (VoodooPS2 key logging: one "sending key <code>=<code>" line per keystroke)
n=$(LC_ALL=C grep -a -c -E 'sending key [0-9a-fA-F]+=' "$OUT" 2>/dev/null); n=${n:-0}
if [ "$n" -gt 0 ]; then LC_ALL=C grep -a -v -E 'sending key [0-9a-fA-F]+=' "$OUT" > "$OUT.k" && mv "$OUT.k" "$OUT"; fi
echo "typed-key lines removed: $n" >> "$OUT"
priv_file "$OUT"
echo "Saved ${OUT##*/} to the Desktop."
