#!/bin/sh
# Acer 5920G - capture what happens right after a wake, even if the internal disk stops answering.
# Plug in a USB stick (any Mac-readable format), then:
#     sudo sh wake-diag.command /Volumes/NAME_OF_STICK
# Leave the Terminal window open, sleep the machine, wake it, wait 90 s, then read the stick on another Mac.
# The loop and every tool it calls are run once before sleep, so they are in RAM when the machine wakes.
#
# After each wake it runs two probes and writes their results to probes.txt on the stick:
#   timer: three `sleep 1` calls, each timed with the wall clock. ~1 s each = timers fine.
#          Much longer, or no "timer done" line at all = timer interrupts not firing (TSC/LAPIC path).
#   disk:  a raw 8 MiB read from the boot SSD (bypasses the file cache), in the background with a 15 s
#          watchdog. "disk ok" = AHCI/SSD answers; "disk HUNG" = the disk path is dead after wake.
# It also saves ssd.txt (SSD model, firmware revision, pmset hibernate/disksleep/sms) and copies any
# "Unsynchronized TSC", "Wake reason", AHCI/SATA or VoodooHDA lines from the wake dmesg into probes.txt.
# Root is needed for the raw disk read; without sudo only the timer probe runs.
DEST="${1:-/tmp}"
[ -d "$DEST" ] || { echo "Could not start: there is no folder $DEST. Check that the USB stick is plugged in and named as typed, then try again."; exit 1; }
OUT="$DEST/wake-diag-$(date +%Y%m%d-%H%M%S)"
mkdir -p "$OUT" || { echo "Could not start: no folder can be made on $DEST. Check that it is not full or locked, then try again."; exit 1; }
P="$OUT/probes.txt"
ROOTDEV=$(df / | awk 'NR==2 {print $1}' | sed 's#/dev/disk#/dev/rdisk#; s#s[0-9]*$##')
ME=$(id -u)

log() { echo "$(date +%H:%M:%S) $*" >> "$P"; sync; }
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

timer_probe() {
  for i in 1 2 3; do
    A=$(date +%s); sleep 1; B=$(date +%s)
    log "timer sleep1 #$i took $((B - A)) s"
  done
  log "timer done"
}

disk_probe() {
  if [ "$ME" != 0 ]; then log "disk probe skipped (not root)"; return; fi
  SKIP=$(( ($(date +%s) % 4000) + 100 ))     # a different 8 MiB chunk each time, not in any cache
  rm -f "$OUT/.dd"
  ( if dd if="$ROOTDEV" of=/dev/null bs=1048576 count=8 skip=$SKIP 2>"$OUT/.dderr"; then echo ok; else echo "error: $(cat "$OUT/.dderr")"; fi > "$OUT/.dd" ) &
  DD=$!
  W=0
  while [ $W -lt 15 ]; do
    if [ -s "$OUT/.dd" ]; then
      R=$(cat "$OUT/.dd"); rm -f "$OUT/.dd" "$OUT/.dderr"
      case "$R" in ok) log "disk ok ($ROOTDEV, chunk $SKIP, ${W}s)";; *) log "disk read FAILED ($ROOTDEV): $R";; esac
      return
    fi
    sleep 1; W=$((W + 1))
  done
  log "disk HUNG ($ROOTDEV, no answer in 15 s)"
  kill $DD 2>/dev/null
}

# warm the caches: run each tool once now
dmesg 2>&1 | priv > "$OUT/dmesg-before.txt"
ioreg -lw0 2>&1 | priv > "$OUT/ioreg-before.txt"
pmset -g > "$OUT/pmset.txt" 2>&1; pmset -g log 2>/dev/null | tail -200 >> "$OUT/pmset.txt"
kextstat > "$OUT/kextstat.txt" 2>&1
sysctl kern.sleeptime kern.waketime machdep.cpu.brand_string hw.ncpu > "$OUT/sysctl-before.txt" 2>&1
# SSD model + firmware revision (SandForce SF-2281 wake bug: OWC firmware before 5xxABBF0 is suspect)
system_profiler SPSerialATADataType 2>/dev/null | egrep -i 'Model|Revision|Serial-ATA|Link Speed' > "$OUT/ssd.txt"
pmset -g | egrep -i 'hibernatemode|disksleep|sms|standby|autopoweroff' >> "$OUT/ssd.txt"
log "armed; root device $ROOTDEV; uid $ME"
timer_probe; disk_probe
echo "Recording what happens after each wake into $OUT. Put the laptop to sleep now, then wake it and wait 90 seconds…"
N=0; LAST=$(date +%s)
while :; do
  sleep 2
  NOW=$(date +%s)
  if [ $((NOW - LAST)) -gt 15 ]; then
    # the clock jumped: we slept and woke
    N=$((N + 1))
    log "wake $N detected (clock jumped $((NOW - LAST)) s)"
    dmesg 2>&1 | priv > "$OUT/dmesg-wake$N-t0.txt"; sync
    # lines that name the culprit, if any (TSC skew between cores, wake reason, disk/audio errors)
    egrep -i 'Unsynchronized TSC|Wake reason|timed out|AHCI|SATA|VoodooHDA|IOPCI|Sound assertion|kernel panic' \
      "$OUT/dmesg-wake$N-t0.txt" | tail -40 | sed 's/^/    dmesg: /' >> "$P"; sync
    timer_probe
    disk_probe
    sysctl kern.sleeptime kern.waketime > "$OUT/sysctl-wake$N.txt" 2>&1
    for T in 10 30 60; do
      dmesg 2>&1 | priv > "$OUT/dmesg-wake$N-t$T.txt"
      ioreg -lw0 2>&1 | priv > "$OUT/ioreg-wake$N-t$T.txt"
      sync
      log "wake $N: captured t+$T s"
      [ $T = 60 ] || sleep $(( T == 10 ? 20 : 30 ))
    done
    disk_probe
    NOW=$(date +%s)
  fi
  LAST=$NOW
done
