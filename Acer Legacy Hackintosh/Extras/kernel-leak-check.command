#!/bin/sh
# kernel-leak-check.command: which part of the system makes the kernel's OSData count grow (10.9.5: about 16 MB an hour).
# Counts kernel objects with ioclasscount once a minute in three phases, each MIN minutes long (default 10):
#   1. everything as normal          2. AspireSMC (menu bar) quit, pane closed          3. also Bluetooth off
# The phase where the growth stops names the source. Read only: no root, no kext loads, no settings changed, and it
# holds no power assertion (a sleeping shell does not keep the laptop awake). Keep using the laptop while it runs, or
# it may idle-sleep and stretch a phase. Runs on 10.4 - 10.11 (/bin/sh, ioclasscount, ioreg, awk).
# Usage: double-click, or  sh kernel-leak-check.command [minutes-per-phase]
MIN=${1:-10}
case "$MIN" in ''|*[!0-9]*) MIN=10 ;; esac
[ "$MIN" -lt 2 ] && MIN=2
CLASSES="OSData OSNumber OSString OSSymbol OSDictionary OSArray IOMemoryMap IOUserNotification IOServiceMessageUserNotification IOTimerEventSource"
OUT="$HOME/Desktop/kernel-leak-check-`date +%Y%m%d-%H%M%S`.txt"
PATH=/usr/sbin:/usr/bin:/bin:/sbin:$PATH

# one line: "<epoch> <container bytes> <count per class in CLASSES order>"
sample() {
	now=`date +%s`
	cont=`ioreg -w0 -d1 -l 2>/dev/null | sed -n 's/.*"Container allocation"=\([0-9]*\).*/\1/p' | head -1`
	counts=`ioclasscount $CLASSES 2>/dev/null | awk -v want="$CLASSES" '
		{ line = $0; sub(/^[ \t]+/, "", line); n = index(line, "=")
		  if (n == 0) next
		  k = substr(line, 1, n - 1); sub(/[ \t]+$/, "", k)
		  v = substr(line, n + 1); sub(/^[ \t]+/, "", v); sub(/[^0-9].*$/, "", v); c[k] = v }
		END { m = split(want, w, " "); s = ""; for (i = 1; i <= m; i++) s = s " " (c[w[i]] == "" ? 0 : c[w[i]]); print s }'`
	echo "$now ${cont:-0}$counts"
}

phase() {   # phase <number> <title>
	echo ""
	echo "Phase $1 of 3: $2"
	printf "Press Return to start this phase (it takes $MIN minutes): "
	read dummy
	echo "phase $1: $2" >> "$OUT"
	first=`sample`; echo "  start $first" >> "$OUT"
	i=1
	while [ $i -le $MIN ]; do
		sleep 60
		s=`sample`; echo "  min $i $s" >> "$OUT"
		echo "$first" "$s" | awk -v i=$i '{ dt = $(13) - $1; if (dt < 1) dt = 1
			printf "  minute %2d: OSData %+d (%.0f an hour), container bytes %+d (%.1f MB an hour)\n", i, $(15) - $3,
				($(15) - $3) * 3600 / dt, $(14) - $2, ($(14) - $2) * 3600 / dt / 1048576 }'
		i=`expr $i + 1`
	done
	echo "$first" "$s" | awk -v p="$1" -v t="$2" -v names="$CLASSES" '{ dt = $(13) - $1; if (dt < 1) dt = 1
		m = split(names, w, " ")
		line = sprintf("RESULT phase %s (%s): %.1f MB an hour container growth;", p, t, ($(14) - $2) * 3600 / dt / 1048576)
		for (j = 1; j <= m; j++) { d = $(14 + j) - $(2 + j); if (d != 0) line = line sprintf(" %s %+.0f/h", w[j], d * 3600 / dt) }
		print line }' | tee -a "$OUT"
}

echo "Checking which part of the system makes the kernel's memory grow: 3 phases of $MIN minutes. The results go to ${OUT##*/} on the Desktop…"
{ echo "kernel-leak-check `date`"; sw_vers 2>/dev/null; uname -v
  echo "uptime: `uptime`"
  echo "classes: $CLASSES"
  echo "our kexts loaded:"; kextstat 2>/dev/null | grep -v com.apple | awk 'NR > 1 { print "  " $6, $7 }'; } > "$OUT"
echo "Before phase 1: connect the AirPods and play some sound through them, and keep them connected for phases 1 and 2."
echo "(The 27 Nov 10.9.5 logs, taken with no AirPods connected, showed no growth, so the leak may need them connected.)"
phase 1 "everything as normal (menu bar app running, Bluetooth on, AirPods connected)"
echo ""
echo "Now quit AspireSMC from its menu (and close System Preferences if the pane is open)."
phase 2 "AspireSMC quit, pane closed"
echo ""
echo "Now also turn Bluetooth off (menu bar Bluetooth icon > Turn Bluetooth Off). Leave AspireSMC quit."
phase 3 "AspireSMC quit and Bluetooth off"
echo "" | tee -a "$OUT"
echo "If phase 1 grows and phase 2 does not: the menu bar app's reads (or a driver answering them) are the source." | tee -a "$OUT"
echo "If phase 2 grows and phase 3 does not: Bluetooth (IOBluetooth / AirPods polling) is the source." | tee -a "$OUT"
echo "If all three grow at the same rate: a kext with its own timer (SMC5920G, VirtualSMC, a PS/2 or SD driver)." | tee -a "$OUT"
echo "Saved ${OUT##*/} to the Desktop. Send it with the next log bundle. You can turn Bluetooth back on and start AspireSMC again now."
