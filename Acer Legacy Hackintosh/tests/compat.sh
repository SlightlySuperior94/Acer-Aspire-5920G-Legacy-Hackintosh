#!/bin/bash
# compat.sh <folder>: what works in OS X on this laptop, part by part (bash 3.2, OS X 10.5 to macOS 10.15). Only reads.
# CHECK lines to standard output (works / FAILS / not tested, with the evidence); what it read goes into <folder>.
R=$1; cd "$R" || exit 1
DAR=$(uname -r | cut -d. -f1); case "$DAR" in ''|*[!0-9]*) DAR=0 ;; esac
check() { printf 'CHECK\t%s\t%s\t%s\n' "$1" "$2" "$3"; }
reg() { ioreg -w 0 -r -c "$1" ${2:--l} 2>/dev/null; }                 # reg <class>: that part of the registry
val() { sed -n "s/^[ |]*\"$1\" = \"*\([^\"]*\)\"*\$/\1/p" "$2" 2>/dev/null | head -n 1; }      # val <name> <file>
kextstat 2>/dev/null > kexts.txt
trap 'rm -f all.tmp usb-interfaces.tmp battery.tmp' EXIT; trap 'exit 143' TERM HUP
ioreg -w 0 -l 2>/dev/null > all.tmp
has() { grep -q -E "$1" kexts.txt; }
SLE=/System/Library/Extensions
NV=""; grep -q '"vendor-id" = <de100000>' all.tmp && NV=1                 # an NVIDIA chip: only then its driver and AGPM are judged
SMCPC=""; grep -q -E '<class (SMC5920G|VirtualSMC|FakeSMC[A-Za-z]*|ApplePS2Controller)[,>]' all.tmp && SMCPC=1      # a PC, not a real Mac
LAP=""; case "$(sysctl -n hw.model 2>/dev/null)" in *Book*) LAP=1 ;; esac

# ---- graphics driver
{ reg IOAccelerator; echo; reg AGPM; } > registry-graphics.txt
g=$(awk '/GeForce|NVDAResman|NVDANV50Hal/ { sub(/^\(/, "", $7); sub(/\)$/, "", $7); n = $6; sub(/^com\.apple\./, "", n); printf "%s %s, ", n, $7 }' kexts.txt)
if [ -z "$NV" ]; then
    g=$(awk '/AppleIntel.*(Graphics|Framebuffer|GMA|X3100|HD)|AMDRadeon|ATIRadeon|AMD[0-9]+Controller|AMDFramebuffer/ { sub(/^\(/, "", $7); sub(/\)$/, "", $7); n = $6; sub(/^com\.apple\./, "", n); printf "%s %s, ", n, $7 }' kexts.txt)
    if ! grep -q '<class ' registry-graphics.txt; then check "Graphics driver" FAILS "no accelerated driver runs${g:+, loaded: ${g%, }}"; else check "Graphics driver" works "loaded: ${g%, }"; fi
else case "$g" in
    *GeForce*NVDAResman*|*NVDAResman*GeForce*) check "Graphics driver" works "loaded: ${g%, }" ;;
    "") check "Graphics driver" FAILS "no NVIDIA driver is loaded" ;;
    *) check "Graphics driver" FAILS "only part of it is loaded: ${g%, }" ;;
esac; fi
for k in IOGLBundleName:OpenGL IODVDBundleName:video; do
    b=$(val "${k%%:*}" registry-graphics.txt)
    if [ -z "$b" ]; then check "Graphics driver's ${k##*:} part" "$([ -n "$NV" ] && echo FAILS || echo "not tested")" "the driver names none"
    elif [ -d "$SLE/$b.bundle" ] || [ -d "$SLE/$b.plugin" ]; then check "Graphics driver's ${k##*:} part" works "$b is there"
    else check "Graphics driver's ${k##*:} part" FAILS "$b is not in $SLE"; fi
done
if [ -z "$NV" ]; then :
elif grep -q '<class AGPM[,>]' registry-graphics.txt; then
    check "Graphics power control (AGPM)" works "it runs; its registry entry is in registry-graphics.txt, the clocks are in the performance tests"
elif has 'driver.AGPM'; then check "Graphics power control (AGPM)" FAILS "the driver is loaded but does not control this chip"
elif [ "$DAR" -lt 10 ]; then check "Graphics power control (AGPM)" "not tested" "not loaded on this OS X; the clocks are in the performance tests"
else check "Graphics power control (AGPM)" FAILS "not loaded"; fi
{ for f in /var/log/system.log /var/log/kernel.log; do [ -r "$f" ] && grep -a -i -E 'NVDA\(|NVRM|channel exception|Graphics hardware encountered|GPU (hang|restart|Panic)|VRAM (error|lost)' "$f"; done; } 2>/dev/null | grep -v 'NVRM: Override .* active' | tail -n 200 | cut -c1-300 > graphics-errors.txt
n=$(wc -l < graphics-errors.txt | tr -d ' ')
s=""; for f in /var/log/system.log /var/log/kernel.log; do [ -r "$f" ] && s="$s $f"; done
if [ -z "$s" ]; then check "Graphics errors in the logs" "not tested" "this account may not read the system logs"
elif [ "$n" = 0 ]; then check "Graphics errors in the logs" works "none since $(head -n 1 "${s##* }" 2>/dev/null | awk '/^[A-Z][a-z][a-z] / { print $1, $2, $3; exit }')"
else check "Graphics errors in the logs" FAILS "$n lines, in graphics-errors.txt"; fi

# ---- screen
system_profiler SPDisplaysDataType 2>/dev/null > screen.txt
r=$(awk -F': ' '/Resolution:/ { print $2; exit }' screen.txt)
if [ -n "$r" ]; then check "Built-in screen" works "$r"; else check "Built-in screen" FAILS "OS X reports no resolution"; fi
q=$(awk -F': ' '/Quartz Extreme:/ { print $2; exit }' screen.txt); c=$(awk -F': ' '/Core Image:/ { print $2; exit }' screen.txt)
[ -n "$q$c" ] && check "What System Profiler says" "$(case "$q$c" in (*[Ss]oftware*|*"Not Supp"*) echo FAILS ;; (*) echo works ;; esac)" "Quartz Extreme: ${q:-not said}, Core Image: ${c:-not said}"
p=$(reg IODisplay | sed -n 's/.*"brightness"={\([^}]*\)}.*/\1/p' | head -n 1)
[ -n "$p" ] || p=$(reg ACPIBacklightPanel | sed -n 's/.*"brightness"={\([^}]*\)}.*/\1/p' | head -n 1)
m=$(echo "$p" | tr ',' '\n' | sed -n 's/"max"=//p')
if [ "${m:-0}" -gt 0 ] 2>/dev/null; then check "Brightness" works "the driver offers 0 to $m"; elif [ -n "$LAP" ]; then check "Brightness" FAILS "no brightness control is registered"; else check "Brightness" "not tested" "not a laptop"; fi
n=$(reg IODisplayConnect -l | grep -c '<class IODisplayConnect'); [ "$n" -gt 1 ] && check "Second screen" works "$n screens are connected" || check "Second screen" "not tested" "none is plugged in"

# ---- sound, camera
reg IOAudioDevice > registry-sound.txt; system_profiler SPAudioDataType 2>/dev/null > sound.txt
n=$(grep -c -E '<class [A-Za-z0-9_]*(AudioEngine|HDAEngine)' registry-sound.txt)
if [ "$n" -gt 0 ]; then check "Sound" works "the driver runs, its in- and outputs are in sound.txt (whether you hear it is yours to judge)"; else check "Sound" FAILS "no sound device"; fi
reg IOUSBInterface > usb-interfaces.tmp
if grep -q '"bInterfaceClass" = 14' usb-interfaces.tmp; then check "Camera" works "found on USB (the picture itself is not tested)"; elif [ -n "$SMCPC" ]; then check "Camera" FAILS "no camera on USB (or this laptop has none)"; else check "Camera" "not tested" "none on USB"; fi

# ---- network. No network names and no addresses are kept.
A=/System/Library/PrivateFrameworks/Apple80211.framework/Versions/Current/Resources/airport
w=$(reg IO80211Interface | sed -n 's/^[ |]*"BSD Name" = "\(.*\)"$/\1/p' | head -n 1)
if [ -z "$w" ]; then w=$(awk '/<class AirPort_[A-Za-z0-9]*Interface/ { f = 1 } f && /"BSD Name"/ { gsub(/"/, "", $NF); print $NF; exit }' all.tmp); fi
if [ -z "$w" ]; then check "Wi-Fi" FAILS "no Wi-Fi card is running"
else
    [ -x "$A" ] && "$A" -I 2>/dev/null | grep -E '^ *(agrCtlRSSI|agrCtlNoise|state|op mode|lastTxRate|maxRate|MCS|channel):' > wifi.txt
    x=$(awk '$1 == "state:" { print $2 }' wifi.txt 2>/dev/null)
    case "$x" in
        running) check "Wi-Fi" works "connected, $(awk '$1 == "lastTxRate:" { r = $2 } $1 == "agrCtlRSSI:" { s = $2 } END { print r " Mbit/s, signal " s " dBm" }' wifi.txt)" ;;
        *) check "Wi-Fi" "not tested" "the card runs but is not connected" ;;
    esac
fi
e=$(reg IOEthernetInterface | sed -n 's/^[ |]*"BSD Name" = "\(.*\)"$/\1/p' | sort -u | grep '^en' | grep -v "^${w:-none}\$" | head -n 1)
if [ -z "$e" ]; then check "Ethernet" FAILS "no Ethernet port is running"
else
    ifconfig "$e" 2>/dev/null | grep -E 'media:|status:' > ethernet.txt
    if grep -q 'status: active' ethernet.txt; then check "Ethernet" works "connected, $(sed -n 's/.*(\(.*\)).*/\1/p' ethernet.txt | head -n 1)"; else check "Ethernet" "not tested" "the port runs, no cable is plugged in"; fi
fi
if grep -q -E '<class [A-Za-z]*Bluetooth(HCI|Host)Controller' all.tmp; then check "Bluetooth" works "the controller answers"; else check "Bluetooth" FAILS "no Bluetooth controller"; fi

# ---- keyboard, USB, card reader, disc drive, disk
if grep -q '<class ApplePS2Keyboard[,>]' all.tmp; then k=1; fi; if grep -q -E '<class (ApplePS2[A-Za-z]*(TouchPad|GlidePoint|Trackpad|Elan[A-Za-z]*|Sentelic[A-Za-z]*)|VoodooPS2[A-Za-z]*Touch[A-Za-z]*|VoodooI2C[A-Za-z]*(Touch|HID)[A-Za-z]*|VoodooInput)[,>]' all.tmp; then t=1; fi
if [ -z "$SMCPC" ]; then check "Keyboard and trackpad" "not tested" "a real Mac: Apple's own drivers"
else
[ -n "$k" ] && check "Keyboard" works "its driver runs" || check "Keyboard" FAILS "no built-in keyboard driver"
[ -n "$t" ] && check "Trackpad" works "its driver runs" || check "Trackpad" FAILS "no trackpad driver"
fi
n=$(grep -c '<class AppleUSBEHCI[,>]' all.tmp); [ "$n" -gt 0 ] && check "USB 2.0" works "$n fast controllers" || { if grep -q 'XHCI[A-Za-z0-9]*[,>]' all.tmp; then check "USB 2.0" works "USB 3 controller"; else check "USB 2.0" FAILS "only slow controllers"; fi; }
if has 'VoodooSDHC|AppleSDXC|JMB|sdhci|SDHC'; then check "Card reader" "not tested" "the driver is loaded; put a card in to test it"; elif grep -q -i -E '"(USB )?Product Name" ?= ?".*(CRW|Multi-?Card|Card ?Reader)' all.tmp && grep -q '<class IOUSBMassStorage' all.tmp; then check "Card reader" "not tested" "a USB reader, its driver is loaded; put a card in to test it"      # cp35a: 8730G
elif [ -n "$SMCPC" ]; then check "Card reader" FAILS "no driver is loaded"; else check "Card reader" "not tested" "none found"; fi
if drutil status 2>/dev/null | grep -q Vendor; then check "Disc drive" works "found (no disc was read)"; else check "Disc drive" "not tested" "none found"; fi
d=$(diskutil info / 2>/dev/null | awk -F': *' '/Part of Whole|Part Of Whole/ { print $2; exit }'); diskutil info "${d:-disk0}" 2>/dev/null | grep -E 'SMART|Solid State|Protocol|Total Size|Block Size' > disk.txt
s=$(awk -F': *' '/SMART/ { print $2; exit }' disk.txt)
case "$s" in Verified) check "Disk health (SMART)" works "Verified" ;; ""|*upported*) check "Disk health (SMART)" "not tested" "${s:-not reported}" ;; *) check "Disk health (SMART)" FAILS "$s" ;; esac
f=$(df -m / 2>/dev/null | awk 'NR == 2 { print $4 " " $5 }'); f1=${f%% *}
[ "${f1:-0}" -ge 5000 ] 2>/dev/null && check "Free space on this system" works "$f1 MB free" || check "Free space on this system" FAILS "only ${f1:-?} MB free; OS X slows down, and hibernation needs room"

# ---- power
reg AppleSmartBattery > battery.tmp; [ -s battery.tmp ] || reg AppleACPIBatteryDevice > battery.tmp      # 10.5
v=$(val MaxCapacity battery.tmp); u=$(val DesignCapacity battery.tmp); y=$(val CycleCount battery.tmp)
if [ -n "$v" ]; then
    x=$(( v * 100 / (${u:-0} > 0 ? u : v) )); [ $x -ge 60 ] && z=works || z=FAILS
    check "Battery" $z "holds $v mAh, $x % of new, ${y:-?} cycles"
elif [ -n "$LAP" ]; then check "Battery" FAILS "OS X sees no battery"; else check "Battery" "not tested" "not a laptop"; fi
pmset -g 2>/dev/null > power-settings.txt; { echo; echo "== what keeps it awake"; pmset -g assertions 2>/dev/null | sed 's/named: ".*"/named: (left out)/'; } >> power-settings.txt
sysctl -n kern.boottime kern.sleeptime kern.waketime 2>/dev/null > sleep.txt
{ echo "== sleeps and wakes in the logs"; grep -a -h -E 'Previous (Shutdown|Sleep) Cause|Wake reason|hibernate_|Sleep (Failure|failure)|DSMOS|WakeTime' /var/log/kernel.log /var/log/system.log 2>/dev/null | tail -n 120 | cut -c1-200; } >> sleep.txt
b=$(sysctl -n kern.boottime 2>/dev/null | sed -n 's/^{ *sec = \([0-9]*\).*/\1/p'); k=$(sysctl -n kern.waketime 2>/dev/null | sed -n 's/^{ *sec = \([0-9]*\).*/\1/p')
if [ "${k:-0}" -gt "${b:-0}" ] 2>/dev/null; then check "Sleep and wake" works "it slept and woke since this start, last $(date -r "$k" '+%d %b %H:%M' 2>/dev/null)"; else check "Sleep and wake" "not tested" "it has not slept since this start"; fi
x=$(ioreg -rc SMC5920G -d 1 2>/dev/null); echo "$x" | sed 's/^[ |]*//' > smc.txt
x=$(echo "$x" | awk '/"fan-rpm" = / { f = $NF } /"gpu-temp" = / { g = $NF } /"smc5920g-version" = / { gsub(/"/, "", $NF); s = $NF } END { if (s != "" || f != "") print "SMC5920G " s ", fan " f " RPM, graphics chip " g " C" }')
[ -n "$x" ] && check "Fan and temperature readings" works "$x" || { if has 'SMC5920G|SMC8730G'; then check "Fan and temperature readings" FAILS "SMC5920G is loaded but gives none"; fi; }

# ---- crashes
P=$(ls /Library/Logs/DiagnosticReports/Kernel*.panic /Library/Logs/PanicReporter/*.panic 2>/dev/null | wc -l | tr -d ' ')
[ "$P" = 0 ] && check "System crashes on record" works "none on this system" || check "System crashes on record" FAILS "$P reports, newest $(ls -t /Library/Logs/DiagnosticReports/Kernel*.panic /Library/Logs/PanicReporter/*.panic 2>/dev/null | head -n 1 | sed 's|.*/||; s/_[^_]*\.\([a-z]*\)$/.\1/')"
W=$(ls /Library/Logs/DiagnosticReports/WindowServer*.crash /Library/Logs/DiagnosticReports/WindowServer*.ips /Library/Logs/CrashReporter/WindowServer*.crash 2>/dev/null | wc -l | tr -d ' ')
[ "$W" = 0 ] || check "Desktop crashes on record" FAILS "WindowServer crashed $W times on this system"
W=$(ls /Library/Logs/DiagnosticReports/WindowServer*.hang /Library/Logs/DiagnosticReports/WindowServer*userspace_watchdog_timeout* 2>/dev/null | wc -l | tr -d ' ')
[ "$W" = 0 ] || check "Desktop stopped answering" FAILS "$W times on this system"
[ -f /Library/Frameworks/CUDA.framework/Resources/Info.plist ] && defaults read /Library/Frameworks/CUDA.framework/Resources/Info CFBundleVersion > cuda-version.txt 2>/dev/null
exit 0
