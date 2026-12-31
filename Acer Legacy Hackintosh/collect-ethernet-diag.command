#!/bin/sh
# Acer 5920G - Ethernet (BCM5787M) diagnostics, 10.6 - 10.11: why it does or does not attach, its counters, and
# (27 Nov 2026, BCM5722D-5920G 2.5.1) an optional speed + integrity test that needs no browser:
#   - two downloads of the same 50 MB file over plain HTTP; they must be identical (a bad driver garbles data)
#   - if a network share is mounted (Finder > Go > Connect to Server), a 64 MB random file copied to it and back
#   - TCP / IP error counters before and after (bad checksums, retransmits) and the driver's own counters
# Double-click, or  sh collect-ethernet-diag.command   Writes ~/Desktop/lan-diag-<date>.txt
OUT="$HOME/Desktop/lan-diag-$(date +%Y%m%d-%H%M%S).txt"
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
# cp47a: no names of people: every account is user1, user2 ... (its short name, its full name and their words), the computer
# is This-Laptop, also in the host column of the system log. "admin" and the like stay
people() {
	PN=$({ dscl . -list /Users UniqueID 2>/dev/null | awk '$2 >= 501 && $2 < 4000000000 && $1 !~ /^_/ { print $2, $1 }' | sort -n | while read -r i u; do n=$((${n:-0} + 1))
			printf '%s\tuser%s\n' "$u" $n
			dscl . -read "/Users/$u" RealName 2>/dev/null | sed -n 's/^RealName: *\(..*\)$/\1/p; /^RealName: *$/{n;s/^ *//p;}' | head -n 1 | awk -v n=$n '{ print $0 "\tuser" n; print $1 "\tuser" n; print $NF "\tuser" n }'; done
		for h in "$(hostname 2>/dev/null)" "$(scutil --get ComputerName 2>/dev/null)" "$(scutil --get LocalHostName 2>/dev/null)"; do [ -n "$h" ] && printf '%s\tThis-Laptop\n%s\tThis-Laptop\n' "$h" "${h%%.*}"; done
	} | awk -F '\t' 'length($1) > 2 && tolower($1) !~ /^(localhost|admin|administrator|root|user[0-9]*|test|guest|home|mac|macbook|macbook pro|laptop|acer|aspire|apple|intel|kernel|system|computer|unknown|the)([.]local)?$/ && !s[$1]++ { print length($1) "\t" $0 }' | sort -rn | cut -f2-)
	export PN
	LC_ALL=C sed -E 's/^([A-Z][a-z][a-z] [ 0-9][0-9] [0-9]{2}:[0-9]{2}:[0-9]{2}) [^ ]+ /\1 This-Laptop /' | LC_ALL=C awk '
	BEGIN { c = split(ENVIRON["PN"], q, "\n"); for (i = 1; i <= c; i++) { t = index(q[i], "\t"); if (t > 3) { V[++n] = tolower(substr(q[i], 1, t - 1)); R[n] = substr(q[i], t + 1) } } }
	{ for (i = 1; i <= n; i++) { b = $0; l = tolower(b); if (!index(l, V[i])) continue
		o = ""; p = ""; z = length(V[i]); while (j = index(l, V[i])) { if (j > 1) p = substr(l, j - 1, 1); a = substr(l, j + z, 1); if (a == "s") a = substr(l, j + z + 1, 1)
			if (p a ~ /[a-z0-9]/) { o = o substr(b, 1, j); p = substr(l, j, 1); k = j + 1 } else { o = o substr(b, 1, j - 1) R[i]; p = substr(l, j + z - 1, 1); k = j + z }
			b = substr(b, k); l = substr(l, k) }
		$0 = o b } print }'
}
priv_file() { priv < "$1" | people > "$1.p" 2>/dev/null && [ -s "$1.p" ] && mv "$1.p" "$1"; rm -f "$1.p"; }
IF=$(networksetup -listallhardwareports 2>/dev/null | awk '/^Hardware Port: Ethernet/{getline; print $2; exit}')

counters() {
	echo "## $1"
	netstat -s -p tcp 2>/dev/null | egrep -i 'bad checksum|retransmit|duplicate|out-of-order|timeout|dropped|reset'
	netstat -s -p ip 2>/dev/null | egrep -i 'bad header checksum|fragments'
	[ -n "$IF" ] && netstat -I "$IF" -b 2>/dev/null
	ioreg -r -c my_name_adlan_BCM5722D -w0 -l 2>/dev/null | egrep '"((TX|RX) [^"]*|Link changes found by the timer|Link losses reported|Link losses under 3 s \(not reported\)|Link poll ticks|PHY snapshot)" = ' | sed 's/^[ |]*//'
}

echo "Collecting the Ethernet state into ${OUT##*/}…"
{
echo "### system"; sw_vers; uname -srvm; sysctl -n kern.bootargs 2>/dev/null
echo "Ethernet interface: ${IF:-not found}"
echo; echo "### lan-fix properties (SSDT-LAN)"; ioreg -lw0 | grep -i 'lan-fix'
echo; echo "### root port 6 and the NIC, device-tree plane (reg / assigned-addresses / ranges)"
ioreg -lw0 -p IODeviceTree -r -n RP06
echo; echo "### root port 6 and the NIC, service plane (IODeviceMemory, interrupts, attached driver)"
ioreg -lw0 -r -n RP06
echo; echo "### every PCI nub: name, ids, assigned-addresses"
ioreg -lw0 -c IOPCIDevice | egrep -i '\+-o |"(vendor-id|device-id|assigned-addresses|reg|IOName)"'
echo; echo "### kexts"; kextstat | egrep -i 'bcm|5722|IOPCI|IONetworking|ACPIPlatform|Lilu|VirtualSMC'
echo; echo "### kernel messages"; kmsg | egrep -i 'bcm|5722|ethernet|en[0-9]|IOPCI|PCI conf|network'
echo; echo "### interfaces"; ifconfig -a; networksetup -listallhardwareports 2>/dev/null
echo; echo "### routes"; route -n get default 2>/dev/null | egrep 'interface|gateway'
echo; counters "counters now"
} > "$OUT" 2>&1
priv_file "$OUT"
echo "Saved ${OUT##*/} to the Desktop."

[ -n "$IF" ] || exit 0
echo
echo "The test downloads 100 MB, and if a network share is mounted it copies a 64 MB test file there and back"
echo "(the copy on the share is deleted afterwards)."
printf "Type TEST to run the Ethernet speed and integrity test now (about 2 minutes), or press Return to skip it: "
read a
case "$a" in t|T|test|Test|TEST|y|Y|yes|YES) ;; *) exit 0 ;; esac

T=$(mktemp -d /tmp/lan-test.XXXXXX) || exit 1
{
echo; echo "### speed and integrity test ($(date))"
via=$(route -n get default 2>/dev/null | awk '/interface:/{print $2}')
echo "default route: $via (Ethernet is $IF)"
[ "$via" = "$IF" ] || echo "NOTE: the internet test below does not go through Ethernet; turn WiFi off and run again for an Ethernet result"
ifconfig "$IF" 2>/dev/null | egrep 'status|media'
counters "counters before"
URL=http://speedtest.tele2.net/50MB.zip
for n in 1 2; do
	echo "download $n: $URL"
	curl -s -m 180 -o "$T/d$n" -w 'curl: %{http_code}, %{size_download} bytes, %{speed_download} bytes/s, %{time_total} s\n' "$URL" ||
		echo "curl failed (exit $?): the connection dropped or timed out"
	[ -f "$T/d$n" ] && md5 -q "$T/d$n"
done
if [ -f "$T/d1" ] && [ -f "$T/d2" ]; then
	if cmp -s "$T/d1" "$T/d2"; then echo "RESULT internet: both downloads identical"
	else echo "RESULT internet: THE TWO DOWNLOADS DIFFER (data damaged on the way in)"; fi
fi
SH=$(mount | awk '/ \((smbfs|afpfs|nfs)/ {for (i = 1; i <= NF; i++) if ($i == "on") {print $(i+1); exit}}')
if [ -n "$SH" ] && [ -d "$SH" ] && [ -w "$SH" ]; then
	echo "share: one is mounted"
	dd if=/dev/urandom of="$T/r" bs=1048576 count=64 2>/dev/null
	s=$(date +%s); cp "$T/r" "$SH/.lan-test-$$" && e=$(date +%s) && echo "to the share: 64 MB in $((e - s)) s"
	s=$(date +%s); cp "$SH/.lan-test-$$" "$T/b" && e=$(date +%s) && echo "from the share: 64 MB in $((e - s)) s"
	rm -f "$SH/.lan-test-$$"
	if cmp -s "$T/r" "$T/b"; then echo "RESULT share: the copy came back identical"
	else echo "RESULT share: THE COPY CAME BACK DIFFERENT (data damaged on the network)"; fi
else
	echo "share: none mounted (connect one in Finder with Go > Connect to Server for the local test)"
fi
counters "counters after"
kmsg | egrep -i 'BCM5722D' | tail -5
} 2>&1 | tee -a "$OUT"
rm -f "$T/d1" "$T/d2" "$T/r" "$T/b"
rmdir "$T" 2>/dev/null
# 1529v: no typed keys in the file (VoodooPS2 key logging: one "sending key <code>=<code>" line per keystroke)
n=$(LC_ALL=C grep -a -c -E 'sending key [0-9a-fA-F]+=' "$OUT" 2>/dev/null); n=${n:-0}
if [ "$n" -gt 0 ]; then LC_ALL=C grep -a -v -E 'sending key [0-9a-fA-F]+=' "$OUT" > "$OUT.k" && mv "$OUT.k" "$OUT"; fi
echo "typed-key lines removed: $n" >> "$OUT"
priv_file "$OUT"
echo
echo "Saved the test results to ${OUT##*/} on the Desktop."
