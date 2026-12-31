#!/bin/bash
# daily.sh (acer-everything-3, 29 Dec 2026; acer-hib6, 30 Dec 2026): everyday sleep and hibernation on Mac OS X 10.6.8 to 10.11.6 (OpenDuet), for the 5920G and the 8730G. Works from bash 3.2 up.
# acer-hib6, for the Acer installer: both power
# profiles are read; the 8730G hibernates itself at 25 %; the EFI partition is mounted under /var/run; the installed copy needs no laptop.sh.
# acer-hib6b: lighter beside the other start-up jobs (one clock read per step, state read without sed, one config read for table and guard, no power
# look on a system that went back to plain sleep); a record counts as written or removed only while the EFI partition is still mounted there.
# All six systems hibernate from the start (the owner, 30 Dec 2026). The net under the five that have not done it on a laptop yet: one hibernate that
# does not come back (state proved=0) puts that system back to plain sleep, hibernatemode 0 and no image, until "now" has come back there once.
#   on [always]  set it up; "always" powers off at every sleep on battery      off     take it out, back to plain sleep
#   now          hibernate at once, then say how it came back                 report  save a report on the Desktop
#   others on|off|status   the same for the other systems on this laptop, from the one that runs
#   status       where it stands                                              run     the background job only
#   wait         (acer-hib6, for the installer) "on" said Stopped: the job goes in all the same and tries again at every start
# Plugged in, or on battery with LOW % or more: hibernatemode 7, sleep with an image behind it (a flat battery loses nothing).
# On battery under LOW %: hibernatemode 29, every sleep powers off. Awake on battery at CRIT % or less: it hibernates itself.
# The record is NVRAM/hibernate.rec on the EFI partition, and only HibernateGuard.efi, an OpenCore driver, reads it: it uses a record
# once, and only when the disk holds an image. A crash, a pulled battery or a failed come-back means an ordinary start next time,
# picker and all. (5920G versions 1 to 3 and 8730G versions to 15 kept the record in nvram.plist: Apple's boot.efi restarts the laptop when a record leads to no
# image, so one left behind stopped every OS X from starting.)
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=${FIX_ROOT:-}
case "$(basename "$HERE")" in      # the installed copy lives in this laptop's own folder; "safe" checks the laptop too
    5920G-hibernate|8730G-hibernate) MODEL=$(basename "$HERE"); MODEL=${MODEL%-hibernate} ;;
    *) [ "$1" != run ] && . "$HERE/laptop.sh" || exit 1; MODEL=$(which_laptop) ;;
esac
case "$MODEL" in      # KEYS: the table that is switched on in this laptop's OpenCore config only
    5920G) KEYS=SSDT-RADIO.aml; LOW=10; CRIT=7 ;;
    8730G) KEYS=SSDT-KEYS-8730G.aml; LOW=50; CRIT=25 ;;      # its battery is worn (57 % of new): on 28 Dec it fell from 19 % to 5 % in nine minutes and ran flat
    *) echo "This is not the 5920G or the 8730G, so nothing was changed."; exit 1 ;;
esac
SUP="$ROOT/Library/Application Support/$MODEL-hibernate"; ST="$SUP/state"; LOG="$SUP/log.txt"; LEARN="$SUP/learned.txt"
ID=org.acer$(echo $MODEL | tr G g).daily-hibernate; PL="$ROOT/Library/LaunchDaemons/$ID.plist"
OLDID=org.acer$(echo $MODEL | tr G g).hibernate-guard; OLDPL="$ROOT/Library/LaunchDaemons/$OLDID.plist"
IMG="$ROOT/var/vm/sleepimage"; HOLD="$ROOT/var/run/$MODEL-hibernate-hold"; PY=${FIX_PY:-/usr/bin/python}
HELP="$HERE/hibnv.py"; NLOG="$SUP/network.txt"; NDONE="$SUP/network.done"
E=8BE4DF61-93CA-11D2-AA0D-00E098032B8C
MODE=$1
[ -s "$HELP" ] || { echo "Missing hibnv.py beside daily.sh."; exit 1; }
case "$MODE" in on|off|now|report|status|run|others|wait) ;; *) echo "Use: on, off, now, report or status"; exit 1 ;; esac
[ -n "$ROOT" ] || [ "$(id -u)" = 0 ] || exec sudo /bin/bash "$HERE/$(basename "$0")" "$@"
mkdir -p "$SUP"; touch "$ST"
say() { [ "$MODE" = run ] || echo "$*"; echo "$(date '+%Y-%m-%d %H:%M:%S') [$MODE] $*" >> "$LOG"; }
get() { local l v=""; while IFS= read -r l; do case "$l" in "$1="*) v=${l#*=} ;; esac; done < "$ST"; echo "$v"; }      # acer-hib6b: the last such line, as sed and tail gave it, without starting them
put() { grep -v "^$1=" "$ST" > "$ST.$$"; echo "$1=$2" >> "$ST.$$"; mv -f "$ST.$$" "$ST"; }
secs() { sysctl -n "$1" 2>/dev/null | sed -n 's/^{ *sec = \([0-9]*\),.*/\1/p' | grep . || echo 0; }      # 0 when it cannot be read, so no sum below can stop the job
hmode() {  # battery and mains profile both; "mixed" when they differ, so that setmode puts both right (something else set one of them)
    pmset -g custom 2>/dev/null | awk '$1 == "hibernatemode" {n++; if (n == 1) v = $2; else if ($2 != v) v = "mixed"} END {if (n) print v; else exit 1}' || pmset -g | awk '$1 == "hibernatemode" {print $2}'
}
setmode() { [ "$(hmode)" = "$1" ] && return 0; pmset -a hibernatemode "$1" >/dev/null 2>&1; [ "$(hmode)" = "$1" ] || { say "OS X did not keep hibernatemode $1"; return 1; }; }
ino() { [ -f "$IMG" ] && ls -i "$IMG" | awk '{print $1}'; }
fromimage() { ioreg -w 0 -r -c IOPMrootDomain -d 1 2>/dev/null | grep -q '"IOHibernateState" = <02'; }
wipe() { [ -f "$IMG" ] && dd if=/dev/zero of="$IMG" bs=4096 count=1 conv=notrunc 2>/dev/null && sync; }
startid() { ps -o lstart= -p 1 2>/dev/null; }      # the same for the whole start, also when the clock is put right
batt() {   # BAT: ac, or the charge in %, or unknown
    local t p; t=$(pmset -g batt 2>/dev/null)
    case "$t" in *"'AC Power'"*) BAT=ac; return ;; *"'Battery Power'"*) ;; *) BAT=unknown; return ;; esac
    p=$(echo "$t" | sed -n 's/.*[^0-9]\([0-9][0-9]*\)%.*/\1/p' | head -1); BAT=${p:-unknown}
}
safe() { ioreg -lw0 2>/dev/null | "$PY" "$HELP" tables $MODEL; }      # as OS X sees it now: the clock chip's upper half, which holds the BIOS settings, is out of reach
D=$(uname -r | cut -d. -f1); SUB="Library/Application Support/$MODEL-hibernate"; LD=Library/LaunchDaemons; NID=org.acer$(echo $MODEL | tr G g).no-hibernate-record
ALIVE='<key>KeepAlive</key><true/><key>ExitTimeOut</key><integer>30</integer>'
vers() { sed -n '/<key>ProductVersion</{n;s/.*<string>\(.*\)<.*/\1/p;}' "$1/System/Library/CoreServices/SystemVersion.plist" 2>/dev/null; }
can() { case "$(vers "$1")" in 10.6.8|10.7.5|10.8.5|10.9.5|10.10.5|10.11.6) true ;; *) false ;; esac; }
rootdev() { mount | sed -n 's|^/dev/\(disk[0-9]*s[0-9]*\) on / (.*|\1|p' | head -1; }
modes() {  # QUICK: sleep with an image behind it. POWEROFF. The kernel turns the "encrypt" bit round while swap is encrypted: always from 10.8 on, a setting
    # in 10.6 and 10.7. The image must not be encrypted: the key would only be in the clock chip's memory, which these laptops cannot use for it
    QUICK=7; POWEROFF=29; case $D in 10|11) sysctl vm.swapusage 2>/dev/null | grep -q '(encrypted)' || { QUICK=3; POWEROFF=25; } ;; esac
}
modes
proved() { [ $D = 13 ] || [ "$(get proved)" != 0 ]; }      # acer-hib6b: on unless a hibernate did not come back on this system (proved=0); 10.9.5 has done it on both laptops
jobplist() { # jobplist label "<string>...arguments" "more keys"
    printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
      "<plist version=\"1.0\"><dict><key>Label</key><string>$1</string><key>ProgramArguments</key><array>$2</array><key>RunAtLoad</key><true/>$3</dict></plist>"
}
MINE=""; LOCK=""; PART=""; CKEY=""; CGOK=0; UNM=0
finish() {
    if [ -n "$MINE" ]; then umount "$MINE" 2>/dev/null; rmdir "$MINE" 2>/dev/null; MINE=""; fi
    if [ -n "$LOCK" ]; then rmdir "$LOCK" 2>/dev/null; LOCK=""; fi
}
esp() {   # the EFI partition of the start-up disk, only if it carries this laptop's OpenCore
    local whole part mp k n=0 l="$ROOT/var/run/$MODEL-hibernate-lock"
    until mkdir "$l" 2>/dev/null; do n=$((n + 1)); [ $n -ge 20 ] && break; sleep 1; done; LOCK=$l
    if [ -n "$ROOT" ]; then ESP="$ROOT/efi"
    else
        part=$PART      # found once per run: diskutil can hang while the laptop shuts down
        if [ -z "$part" ]; then
            whole=$(diskutil info / 2>/dev/null | awk -F: '/Part of Whole/ {gsub(/ /, "", $2); print $2}')
            part=$(diskutil list "$whole" 2>/dev/null | awk '$2 == "EFI" {print $NF; exit}')
        fi
        [ -n "$part" ] || return 1
        PART=$part
        mp=$(mount | sed -n "s|^/dev/$part on \(.*\) (.*|\1|p" | head -1)
        if [ -z "$mp" ]; then
            mp="/private/var/run/hibday-efi-$part"; mkdir -p "$mp"      # acer-hib7: the real path; `mount` never prints /var, so onesp() said "unmounted" every time
            MINE=$mp; mount -t msdos "/dev/$part" "$mp" 2>/dev/null || { MINE=""; rmdir "$mp"; return 1; }   # acer-hib6: one line, so the build's check sees that finish() unmounts only this
        fi
        case "$mp" in */hibday-efi-*) MINE=$mp ;; esac
        ESP=$mp
    fi
    CFG="$ESP/EFI/OC/config.plist"; NVP="$ESP/NVRAM/nvram.plist"; REC="$ESP/NVRAM/hibernate.rec"
    [ -d "$ESP/NVRAM" ] || [ ! -f "$ESP/nvram.plist" ] || NVP="$ESP/nvram.plist"
    GOK=0; [ -f "$CFG" ] || return 1
    # acer-hib6b: one read of the config says both, the table (else 1) and the guard (else 3), and a good answer is kept while the file's size and time stay as they were
    k=$(ls -ln "$CFG" 2>/dev/null); if [ -n "$k" ] && [ "$k" = "$CKEY" ]; then GOK=$CGOK; return 0; fi
    "$PY" "$HELP" both "$CFG" $KEYS; case $? in 0) GOK=1 ;; 3) ;; *) CKEY=""; return 1 ;; esac
    CKEY=$k; CGOK=$GOK
}
onesp() { [ -n "$ROOT" ] || [ "$(mount | sed -n "s|^/dev/$PART on \(.*\) (.*|\1|p" | head -1)" = "$ESP" ]; }      # acer-hib6b: still mounted where esp found it (the NVRAM job unmounts it at a start)
guard() { [ -s "$ESP/EFI/OC/Drivers/HibernateGuard.efi" ] && [ "$GOK" = 1 ]; }     # after esp: in this OpenCore
ran() { nvram hibernate-guard >/dev/null 2>&1; }      # and it was there when the laptop started
disarm() {
    local r=1; esp && { rm -f "$REC"; [ ! -f "$NVP" ] || "$PY" "$HELP" clear "$NVP" >/dev/null 2>&1; } && [ ! -e "$REC" ] && onesp && r=0
    [ "$1" = stay ] || finish; put armed 0; return $r
}
arm() {    # the learnt place into the record; only for the image file it was learnt from, and only with the guard at work
    local r=1
    if ran && [ -n "$(get dino)" ] && [ "$(get dino)" = "$(ino)" ] && "$PY" "$HELP" have "$LEARN" >/dev/null 2>&1 && esp && guard; then
        mkdir -p "$ESP/NVRAM"; "$PY" "$HELP" arm "$REC" "$LEARN" 2>/dev/null && [ "$("$PY" "$HELP" state "$REC")" = ready ] && r=0
        # acer-hib6b: if the partition was unmounted in between, the record went into a plain folder on the system disk; not ready, and the next look tries again
        if [ $r = 0 ] && ! onesp; then r=1; UNM=1; rm -f "$REC"; rmdir "$ESP/NVRAM" "$ESP" 2>/dev/null; say "the EFI partition was unmounted while the record was written: trying again"; fi
        [ $r = 0 ] || rm -f "$REC"
    fi
    finish; put armed $((1 - r)); return $r
}
whole() { echo "$ROOT/dev/r$(rootdev | sed 's/s[0-9]*$//')"; }
chosen() { ioreg -p IODeviceTree -n chosen -r -d 1 -w 0 2>/dev/null | sed -n 's/.*"boot-device-path" = <\([0-9a-f]*\)>.*/\1/p' | head -1; }
learn() {  # after a sleep that wrote an image: what OS X now says, by name
    local h x="$SUP/nvram-now.txt"
    nvram boot-image > "$x" 2>/dev/null; nvram $E:Boot0082 >> "$x" 2>/dev/null
    [ $D = 13 ] || { [ $D -lt 14 ] && "$PY" "$HELP" have "$x" >/dev/null 2>&1; } || "$PY" "$HELP" place "$IMG" "$(chosen)" "$(whole)" > "$x" 2>> "$LOG" || { put dino ""; disarm; return 1; }      # an unsure place is no place
    h=$("$PY" "$HELP" have "$x" 2>/dev/null); [ -n "$h" ] && [ -n "$(ino)" ] || return 1
    if [ "$(get dino)" != "$(ino)" ] || ! cmp -s "$x" "$LEARN"; then cp "$x" "$LEARN"; put dino "$(ino)"; put armed 0; say "Learnt where the image goes"; fi
}
want() {   # the hibernatemode for now
    batt
    if ! proved; then WANT=0      # acer-hib6: no image is written on a system where a hibernate did not come back
    elif [ "$(get armed)" != 1 ]; then WANT=$QUICK
    elif [ $BAT = ac ] || [ $BAT = unknown ]; then WANT=$QUICK
    elif [ "$(get onbattery)" = always ] || [ "$BAT" -lt $LOW ]; then WANT=$POWEROFF
    else WANT=$QUICK; fi
}
around() { batt; echo "$(date '+%Y-%m-%d %H:%M:%S') [$MODE] before powering off: power $BAT; $(( $(date +%s) - $(secs kern.waketime) )) s after the last wake; USB: $(ioreg -p IOUSB -w0 2>/dev/null | sed -n 's/.*+-o \([^@]*\)@.*/\1/p' | tr '\n' ',' | cut -c1-240)" >> "$LOG"; }
held() { local h=""; [ -f "$HOLD" ] || return 1; { read -r h < "$HOLD"; } 2>/dev/null; [ -n "$h" ] || return 1; h=$(( $(date +%s) - h )); [ $h -lt 300 ] && [ $h -ge 0 ]; }      # read once: "now" can take the file away at any moment
waitwake() {   # waitwake t: waits for a sleep after t and the wake after it; 1 if it never went to sleep
    local n=0
    while [ "$(secs kern.sleeptime)" -le "$1" ]; do n=$((n + 1)); [ $n -gt 60 ] && return 1; sleep 2; done
    while [ "$(secs kern.waketime)" -le "$(secs kern.sleeptime)" ]; do sleep 2; done
    sleep 5; return 0
}
power() {  # every power setting hibernation leans on, read back
    local k v bad=0
    for k in standby autopoweroff; do pmset -g | awk '{print $1}' | grep -qx $k && pmset -a $k 0 >/dev/null 2>&1; done
    for v in "hibernatefile /var/vm/sleepimage" "lidwake 1" "acwake 0" "womp 0"; do pmset -a $v >/dev/null 2>&1; done
    v=$(pmset -g | awk '$1 == "hibernatefile" {print $2}'); [ "$v" = /var/vm/sleepimage ] || { say "OS X did not keep the image file setting (${v:-none})"; bad=1; }
    if proved; then setmode $QUICK; else setmode 0; fi || bad=1      # acer-hib6: no image where a hibernate did not come back
    return $bad
}

# --- Wi-Fi and Ethernet after hibernation. SSDT-WAK gives both chips their addresses back during the wake; this looks whether they
# work, and starts Apple's Wi-Fi driver or the Ethernet port again if not. A Wi-Fi that was switched off stays off.
nsay() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$NLOG"; }
port() { networksetup -listallhardwareports 2>/dev/null | awk -F': ' -v P="$1" '/^Hardware Port/ {hit = ($2 ~ P)} /^Device/ && hit {print $2; exit}'; }
up() { ifconfig "$1" 2>/dev/null | grep -q 'status: active'; }
upsoon() { local n=0; while ! up "$1"; do n=$((n + 1)); [ $n -gt "$2" ] && return 1; sleep 2; done; return 0; }
netcheck() {
    local w e t
    w=$(port '^(Wi-Fi|AirPort)'); e=$(port '^(Ethernet|Built-in Ethernet)'); e=${e:-en0}
    nsay "--- back from hibernation; Wi-Fi ${w:-none}, Ethernet $e"
    if [ -n "$w" ]; then
        if ! networksetup -getairportpower "$w" 2>/dev/null | grep -q ': On'; then nsay "Wi-Fi is switched off, left so"
        elif upsoon "$w" 10; then nsay "Wi-Fi connected by itself"
        else
            for t in 1 2; do
                nsay "Wi-Fi off and on, try $t"; networksetup -setairportpower "$w" off >/dev/null 2>&1; sleep 4
                networksetup -setairportpower "$w" on >/dev/null 2>&1
                upsoon "$w" 15 && { nsay "Wi-Fi connected"; break; }
                [ $t = 2 ] && nsay "Wi-Fi did not connect"
            done
        fi
    fi
    if up "$e"; then nsay "Ethernet has a link"
    else
        nsay "Ethernet off and on"; ifconfig "$e" down 2>/dev/null; sleep 2; ifconfig "$e" up 2>/dev/null
        if upsoon "$e" 5; then nsay "Ethernet has a link"; else nsay "Ethernet: no link (normal without a cable)"; fi
    fi
    date +%s > "$NDONE"
}

fit() {    # may this system hibernate, and is OpenCore ready for it
    local ram free v cur
    if [ $D != 13 ]; then
        can "$ROOT" || { say "Stopped: hibernation is for 10.6.8, 10.7.5, 10.8.5, 10.9.5, 10.10.5 and 10.11.6. This is $(vers "$ROOT")."; return 2; }
        [ -n "$ROOT" ] || diskutil list "$(rootdev | sed 's/s[0-9]*$//')" 2>/dev/null | awk -v P="$(rootdev)" '$NF == P && / Apple_HFS / {f = 1} END {exit !f}' || { say "Stopped: this system is not on a plain HFS+ partition (FileVault or CoreStorage)."; return 2; }
    fi
    fdesetup status 2>/dev/null | grep -q " On" && { say "Stopped: FileVault is on."; return 2; }
    ram=$(( $(sysctl -n hw.memsize) / 1048576 )); free=$(df -m "$ROOT/" | awk 'NR == 2 {print $4}')
    [ -f "$IMG" ] && free=$(( free + $(ls -ln "$IMG" | awk '{print int($5 / 1048576)}') ))
    if { [ "$(get daily)" = 1 ] || [ -f "$PL" ]; } && [ -f "$IMG" ] && [ "$free" -ge $((ram / 2 + 1024)) ] && [ "$free" -lt $((ram + 1024)) ]; then say "Note: only $free MB free with the image; free up some space, or a big image will not fit."
    else [ "$free" -ge $((ram + 1024)) ] || { say "Stopped: $free MB free; the image can need $((ram + 1024)) MB."; return 2; }; fi
    v=$(safe) || { say "Stopped: $v"; return 2; }
    esp || { finish; say "Stopped: no $MODEL OpenCore on the EFI partition of this start-up disk."; return 2; }
    [ -f "$NVP" ] || { finish; say "Stopped: no saved NVRAM file on the EFI partition yet. Log out or restart once, then install again."; return 2; }
    "$PY" "$HELP" schema "$CFG" || { finish; say "Stopped: OpenCore's LegacySchema does not load every NVRAM name."; return 2; }
    guard || { finish; say "Stopped: HibernateGuard is not in this OpenCore. Install the newest Acer EFI first."; return 2; }
    cur=$("$PY" "$HELP" mode "$CFG") || { finish; say "Stopped: HibernateMode not found in config.plist."; return 2; }
    if [ "$cur" != NVRAM ]; then
        [ -n "$(get cfgprev)" ] || put cfgprev "$cur"
        "$PY" "$HELP" mode "$CFG" NVRAM || { finish; say "Stopped: could not set HibernateMode."; return 2; }
        say "OpenCore HibernateMode: NVRAM (was $cur)"
    fi
    finish
}
takeout() {      # this system back to plain sleep
    local p v
    wipe; disarm || say "The record on the EFI partition could not be checked"
    p=$(get cfgprev); for v in "$ROOT"/Volumes/*; do [ -L "$v" ] || [ -n "$p" ] || p=$(sed -n 's/^cfgprev=//p' "$v/$SUB/state" 2>/dev/null | tail -1); done
    if esp && [ -n "$p" ] && ! elsewhere; then "$PY" "$HELP" mode "$CFG" "$p" && say "OpenCore HibernateMode back to $p"; fi; finish
    pmset -a hibernatemode 0 >/dev/null 2>&1; rm -f "$IMG" "$ST" "$LEARN" "$HOLD" "${SUP:?}/nvram-now.txt" "${SUP:?}/daily.sh" "${SUP:?}/net.py" "$NLOG" "$NDONE" "${SUP:?}/hibnow.command" "${SUP:?}/norecord.sh" "${SUP:?}/take-out"
}

# --- the other systems on this laptop, set up from the one that runs. Each has its own job, image and state on its own volume. The record on the
# EFI partition is one file and always the running system's: every job takes out what is there before it does anything else.
eachvol() {      # eachvol command: for every other volume with an installed, set-up Mac OS X 10.4 to 10.11
    local v
    for v in "$ROOT"/Volumes/*; do
        if [ -L "$v" ] || [ "$v/." -ef "$ROOT/." ] || [ ! -f "$v/private/var/db/.AppleSetupDone" ] || [ ! -d "$v/Library" ]; then continue; fi
        case "$(vers "$v")" in 10.[4-9]|10.[4-9].*|10.1[01]|10.1[01].*) "$1" "$v" ;; esac
    done
}
ison() { if [ -f "$1/$LD/$ID.plist" ] && [ ! -e "$1/$SUB/take-out" ]; then echo "$1"; fi; }
elsewhere() { local n; n=$(eachvol ison); [ -n "$n" ]; }
owned() { chown 0:0 "$@" && { [ -n "$ROOT" ] || [ "$(stat -f %u "$1")" = 0 ]; }; }
gone() {         # gone volume name...: files of this command on another volume
    local v=${1:?} f; shift
    for f in "$@"; do rm -f "${v:?}/${SUB:?}/${f:?}"; done; rmdir "${v:?}/${SUB:?}" 2>/dev/null; return 0
}
spread() {       # spread volume
    local v=${1:?} n s free ram; n="$(basename "$v") ($(vers "$v"))"; s="$v/$SUB"
    if ! can "$v"; then
        if mkdir -p "$s" "$v/$LD" && cp "$HERE/norecord.sh" "$s/norecord.sh" && jobplist "$NID" "<string>/bin/sh</string><string>/$SUB/norecord.sh</string>" "" > "$v/$LD/$NID.plist" \
           && chmod 644 "$v/$LD/$NID.plist" && owned "$v/$LD/$NID.plist" "$s" "$s/norecord.sh"; then say "$n: does not hibernate. It only clears another system's record when it starts."
        else say "$n: could not be written."; BAD=1; fi
        return
    fi
    if mkdir -p "$s" "$v/$LD" && cp "$HERE/norecord.sh" "$HERE/hibnv.py" "$HERE/daily.sh" "$s/" && { grep -q '^daily=1' "$s/state" 2>/dev/null || printf 'new=1\nonbattery=auto\n' > "$s/state"; } \
       && jobplist "$ID" "<string>/bin/bash</string><string>/$SUB/daily.sh</string><string>run</string>" "$ALIVE" > "$v/$LD/$ID.plist" && chmod 644 "$v/$LD/$ID.plist" \
       && owned "$v/$LD/$ID.plist" "$s" "$s/daily.sh" "$s/hibnv.py" "$s/norecord.sh" "$s/state"; then rm -f "${s:?}/take-out"
    else rm -f "${v:?}/${LD:?}/${ID:?}.plist"; say "$n: could not be written."; BAD=1; return; fi
    ram=$(( $(sysctl -n hw.memsize) / 1048576 )); free=$(df -m "$v/" | awk 'NR == 2 {print $4}')
    [ ! -f "$v/var/vm/sleepimage" ] || free=$((free + $(ls -ln "$v/var/vm/sleepimage" | awk '{print int($5 / 1048576)}')))
    if [ "$free" -lt $((ram + 1024)) ]; then say "$n: in, but it waits until that volume has $((ram + 1024)) MB free. It has $free."
    else say "$n: in. It starts to work when you start that system."; fi
}
unspread() {     # its own job takes it out at that system's next start: only that system can change its own power settings
    local v=${1:?} s n; s="$v/$SUB"; n="$(basename "$v") ($(vers "$v"))"
    if [ -f "$v/$LD/$NID.plist" ]; then rm -f "${v:?}/${LD:?}/${NID:?}.plist"; gone "$v" norecord.sh; say "$n: taken out."; fi
    if [ -f "$v/$LD/$ID.plist" ]; then
        if grep -q '^new=1' "$s/state" 2>/dev/null; then rm -f "${v:?}/${LD:?}/${ID:?}.plist"; gone "$v" daily.sh hibnv.py norecord.sh state log.txt; say "$n: taken out."
        else cp "$HERE/daily.sh" "$HERE/hibnv.py" "$HERE/norecord.sh" "$s/" && touch "$s/take-out" && say "$n: goes back to plain sleep at its next start." || { say "$n: could not be written."; BAD=1; }; fi
    fi
}
tell() {         # one line for each other system
    local v=$1 s="$1/$SUB/state" n x; n="$(basename "$v") ($(vers "$v"))"
    if [ -f "$v/$LD/$NID.plist" ]; then echo "$n: does not hibernate, clears another system's record when it starts"
    elif [ ! -f "$v/$LD/$ID.plist" ]; then echo "$n: not in"
    elif [ -e "$v/$SUB/take-out" ]; then echo "$n: goes back to plain sleep at its next start"
    elif grep -q '^new=1' "$s"; then x=$(sed -n 's/^why=//p' "$s" | tail -1); echo "$n: in, ${x:-not started since}"
    elif ! grep -q '^proved=0' "$s" || [ "$(vers "$v")" = 10.9.5 ]; then echo "$n: on"
    else echo "$n: in, back to plain sleep since a hibernate did not come back there (\"Test hibernation\" there switches it on again)"; fi
}

case "$MODE" in
wait)      # as for a system set up from another one: the job clears a record at each start, tries "on" there, and keeps plain sleep until that works
    [ -f "$PL" ] && { echo "The job is in already."; exit 0; }
    cp "$HERE/daily.sh" "$SUP/daily.new" && mv -f "$SUP/daily.new" "$SUP/daily.sh" && cp "$HELP" "$SUP/hibnv.new" && mv -f "$SUP/hibnv.new" "$SUP/hibnv.py" && cp "$HERE/norecord.sh" "$SUP/norecord.sh" || { say "Stopped: could not copy the job."; exit 2; }
    put new 1; put daily 0; [ -n "$(get onbattery)" ] || put onbattery auto; rm -f "${SUP:?}/take-out"
    mkdir -p "$(dirname "$PL")"
    jobplist "$ID" "<string>/bin/bash</string><string>/$SUB/daily.sh</string><string>run</string>" "$ALIVE" > "$PL"
    chmod 644 "$PL"
    if [ -z "$ROOT" ]; then chown root:wheel "$PL"; launchctl load "$PL" 2>/dev/null; fi
    say "Plain sleep for now. The job looks again at every start and switches hibernation on when this system is ready for it."
    exit 0 ;;
on)
    fit || exit 2
    [ -f "$OLDPL" ] && { [ -z "$ROOT" ] && launchctl unload "$OLDPL" >/dev/null 2>&1; rm -f "$OLDPL"; }
    [ -f "$PL" ] && [ -z "$ROOT" ] && launchctl unload "$PL" >/dev/null 2>&1
    disarm || { say "Stopped: could not take the old record off the EFI partition."; exit 2; }
    cp "$HERE/daily.sh" "$SUP/daily.new" && mv -f "$SUP/daily.new" "$SUP/daily.sh" && cp "$HELP" "$SUP/hibnv.new" && mv -f "$SUP/hibnv.new" "$SUP/hibnv.py" && cp "$HERE/norecord.sh" "$SUP/norecord.sh" || { say "Stopped: could not copy the job."; exit 2; }
    if [ ! -s "$LEARN" ] && [ -s "$SUP/nvram-now.txt" ] && [ -n "$(get lhex)" ] && [ "$(get lino)" = "$(ino)" ] && \
       [ "$("$PY" "$HELP" have "$SUP/nvram-now.txt" 2>/dev/null)" = "$(get lhex)" ]; then cp "$SUP/nvram-now.txt" "$LEARN"; put dino "$(ino)"; fi
    rm -f "$SUP/net.py"      # from version 2
    v=$2; [ "$v" = keep ] && v=$(get onbattery); put onbattery "${v:-auto}"; put daily 1; put new 0; rm -f "${SUP:?}/take-out"
    power; p=$?
    mkdir -p "$(dirname "$PL")"
    jobplist "$ID" "<string>/bin/bash</string><string>/$SUB/daily.sh</string><string>run</string>" "$ALIVE" > "$PL"
    chmod 644 "$PL"
    if [ -z "$ROOT" ]; then chown root:wheel "$PL"; launchctl load "$PL" 2>/dev/null; sleep 3; launchctl list | grep -q "$ID" || { say "Stopped: the background job did not start."; exit 2; }; fi
    # acer-hib6b: a system that fell back to plain sleep says so here too
    if ! proved; then say "The job is in. This system keeps plain sleep: a hibernate did not come back here."; exit $p; fi
    say "Everyday hibernation is on.$([ "$(get onbattery)" = always ] && echo " On battery it powers off at every sleep.")"
    ran || echo "Restart the laptop once: hibernation starts to work from the next start."
    [ -s "$LEARN" ] || echo "Then sleep and wake it once: after that the image can be used."
    exit $p ;;
off)
    [ -f "$PL" ] && { [ -z "$ROOT" ] && launchctl unload "$PL" >/dev/null 2>&1; rm -f "$PL"; }
    [ -f "$OLDPL" ] && { [ -z "$ROOT" ] && launchctl unload "$OLDPL" >/dev/null 2>&1; rm -f "$OLDPL"; }
    takeout
    say "Everyday hibernation is off: plain sleep again."
    exit 0 ;;
others) BAD=0      # on: every other system; off: out of them; status: a line for each
    case "$2" in on) [ -s "$HERE/norecord.sh" ] || { echo "Missing norecord.sh beside daily.sh."; exit 1; }; [ -z "$(eachvol echo)" ] || echo "The other systems on this laptop:"; eachvol spread ;; off) eachvol unspread ;; status) eachvol tell ;; *) echo "Use: others on, off or status"; exit 1 ;; esac
    exit $BAD ;;
status)
    batt; echo "everyday hibernation: $([ -f "$PL" ] && echo on || echo off); on battery: $(get onbattery); ready: $([ "$(get armed)" = 1 ] && echo yes || echo "after the next sleep and wake")"
    echo "hibernatemode $(hmode); power: $BAT; last: $(get last)"; exit 0 ;;
now)
    [ -f "$PL" ] || { echo "Turn everyday hibernation on first."; exit 2; }
    ran || { say "Stopped: restart the laptop once first, so OpenCore loads HibernateGuard."; exit 2; }
    date +%s > "$HOLD"
    if [ "$(get armed)" != 1 ]; then
        echo "First an ordinary sleep, so OS X says where its image goes. Wake it with the power button; it then hibernates by itself."
        setmode $QUICK; t=$(date +%s); sleep 2; pmset sleepnow >/dev/null 2>&1
        waitwake "$t" || { rm -f "$HOLD"; say "Stopped: it did not go to sleep (pmset -g assertions shows what keeps it awake)."; exit 2; }
        date +%s > "$HOLD"; n=0; until [ "$(get armed)" = 1 ]; do n=$((n + 1)); [ $n -gt 45 ] && { rm -f "$HOLD"; say "Stopped: could not get the image's place."; exit 2; }; sleep 2; done
        # on 29 Dec the 5920G hibernated 16 s after such a wake and turned itself back on at once; why is not known, so it gets a minute here
        n=$(( 60 - $(date +%s) + $(secs kern.waketime) )); [ $n -gt 0 ] && [ $n -le 90 ] && { echo "It hibernates in $n seconds."; sleep $n; }; date +%s > "$HOLD"
    fi
    sleep 2      # the job may be in the middle of a look that began before the hold, and would set its own mode again
    [ "$(hmode)" = $POWEROFF ] || pmset -a hibernatemode $POWEROFF >/dev/null 2>&1; sleep 1
    setmode $POWEROFF || { rm -f "$HOLD"; exit 2; }
    say "Hibernating now. When the power light is off, press the power button."; around
    t=$(date +%s); date +%s > "$HOLD"; sleep 2; setmode $POWEROFF; pmset sleepnow >/dev/null 2>&1
    waitwake "$t" || { rm -f "$HOLD"; say "Stopped: it did not go to sleep (pmset -g assertions shows what keeps it awake)."; exit 2; }
    if fromimage; then r="BACK FROM HIBERNATION: it powered off and came back as you left it."; else r="ORDINARY SLEEP: it did not come back from the image."; fi
    [ $D = 13 ] || { if fromimage; then put proved 1; else put proved 0; fi; }
    rm -f "$HOLD"; say "$r"
    if fromimage; then
        echo "Now it looks at Wi-Fi and Ethernet, which can take two minutes."
        n=0; until [ -f "$NDONE" ] && [ "$(cat "$NDONE")" -gt "$t" ]; do n=$((n + 1)); [ $n -gt 90 ] && break; sleep 2; done
        grep -E 'Wi-Fi (conn|did|is)|Ethernet(:| has)' "$NLOG" 2>/dev/null | tail -2 | cut -c21-120
    fi
    exit 0 ;;
report)
    u=$(stat -f %Su /dev/console 2>/dev/null); d="$ROOT/Users/${u:-$SUDO_USER}/Desktop"; [ -d "$d" ] || d="$SUP"
    o="$d/$MODEL hibernate report.txt"; batt
    {   echo "$MODEL hibernate report, $(date)"; echo "start: $(startid); boottime $(secs kern.boottime), sleep $(secs kern.sleeptime), wake $(secs kern.waketime)"
        echo "== state"; cat "$ST"; echo "job: $(launchctl list 2>/dev/null | grep "$ID"); from the image: $(fromimage && echo yes || echo no); power: $BAT"
        echo "image: $(ls -lin "$IMG" 2>&1)"; echo "place worked out from the start-up path: $("$PY" "$HELP" place "$IMG" "$(chosen)" "$(whole)" look > "$SUP/place.txt" 2>&1; p=$("$PY" "$HELP" have "$SUP/place.txt" 2>/dev/null); [ -n "$p" ] && [ "$p" = "$("$PY" "$HELP" have "$LEARN" 2>/dev/null)" ] && echo "same as learnt" || { echo "not the same as learnt"; cat "$SUP/place.txt"; }; rm -f "${SUP:?}/place.txt")"; echo "root volume marked as cleanly unmounted while in use (0100 = yes): $(dd if="$ROOT/dev/r$(rootdev)" bs=4096 count=1 2>/dev/null | dd bs=1 skip=1030 count=2 2>/dev/null | od -An -tx1 | tr -d ' ')"
        esp && echo "record: $("$PY" "$HELP" state "$REC" 2>&1); guard in OpenCore: $(guard && echo yes || echo no), at this start: $(nvram hibernate-guard 2>&1 | cut -f2); old record in nvram.plist: $(grep -c IOHibernateRTCVariables "$NVP" 2>&1); KernelCache $(sed -n '/<key>KernelCache</{n;s/.*<string>\(.*\)<.*/\1/p;}' "$CFG"); HibernateMode $("$PY" "$HELP" mode "$CFG" 2>&1)"; finish
        echo "safety: $(safe && echo passed)"; echo "== place now"; nvram boot-image 2>&1; nvram $E:Boot0082 2>&1; nvram $E:BootNext 2>&1; echo "== place learnt"; cat "$LEARN" 2>&1
        echo "== pmset"; pmset -g; pmset -g batt; pmset -g assertions | head -30; ioreg -w 0 -r -c AppleSmartBattery -d 1 2>/dev/null | grep -E 'Capacity"|CycleCount|"Voltage'
        echo "== network now"; nvram boot-args 2>&1; for n in en0 en1; do ifconfig $n 2>/dev/null | grep -E 'flags|status|media'; done
        ioreg -w 0 -l 2>/dev/null | grep -E '"(wlan-led|wlan-radio|wlan-hw-radio|radio-gates|lan-fix-state|wlan-fix-state|PHY snapshot)" =' | cut -c1-260
        echo "== network after hibernation"; tail -60 "$NLOG" 2>&1
        echo "== log"; tail -60 "$LOG"
        echo "== kernel caches (good when newer than both the kernel and Extensions by one second)"
        for v in "$ROOT" "$ROOT"/Volumes/*; do [ -L "$v" ] || [ ! -d "$v/System/Library/Extensions" ] || ls -ldT "$v"/mach_kernel "$v"/System/Library/{Kernels/kernel,Extensions,Extensions.mkext,Caches/com.apple.kext.caches/Startup/*,PrelinkedKernels/*} 2>/dev/null; done
        echo "== kernel"; grep -aE 'kernel\[0\]' "$ROOT/var/log/system.log" | grep -aiE 'hibernat|PMStats|Wake reason|wake #|polled|radio|AirPort|BCM5722D|Ethernet|BOOT_TIME|Previous (Sleep|Shutdown)' | tail -80
        echo "== sleeps and wakes"; pmset -g log 2>/dev/null | grep -E ' (Sleep|Wake|DarkWake|Start|Failure|Shutdown) ' | tail -40
    } > "$o" 2>&1
    [ -n "$u" ] && chown "$u" "$o" 2>/dev/null; echo "Saved: $o"; exit 0 ;;
esac

# --- the background job --------------------------------------------------------------------------------------------
# the EFI partition stays mounted here: OpenCore's own job saves NVRAM on it at the same moment
bye() { trap '' TERM INT; if disarm stay; then r="record out"; else r="the record could not be taken out (no harm: HibernateGuard looks for the image first)"; fi; [ -n "$LOCK" ] && rmdir "$LOCK" 2>/dev/null; say "shut down or stopped: $r"; exit 0; }
trap bye TERM INT
rmdir "$ROOT/var/run/$MODEL-hibernate-lock" 2>/dev/null
rest() { while :; do sleep 60 & wait $!; [ -n "$ROOT" ] && [ -f "$ROOT/stop" ] && bye; done; }
if [ -e "$SUP/take-out" ]; then      # asked for from another system. The job is still loaded, so it waits here until this start ends
    rm -f "$PL"; takeout; say "Everyday hibernation is off: plain sleep again."; trap - TERM INT; while :; do sleep 60; [ -n "$ROOT" ] && [ -f "$ROOT/stop" ] && exit 0; done
fi
if [ $D != 13 ]; then      # first of all: what another system left there must not come back, now that this one has its volumes open
    /bin/sh "$HERE/norecord.sh" || say "An EFI partition could not be looked at for another system's record"
fi
if [ "$(get new)" = 1 ]; then      # set up from another system: this is its first start here
    n=0; until v=$(MODE=on; fit && power); r=$?; [ $r = 0 ] || [ $n -ge 4 ]; do n=$((n + 1)); sleep 20 & wait $!; done      # early in a start not everything answers yet
    if [ $r = 0 ]; then put new 0; put daily 1; put why ""; say "Set up from another system: this one can hibernate"
    else disarm stay; put why "waiting: $(echo "$v" | sed -n 's/^Stopped: //p' | tail -1)"; say "Not set up yet"; setmode 0; rest; fi
fi
if [ "$(get startid)" != "$(startid)" ]; then
    # acer-hib6b: not at the job's very first start on this system, where an image can only be one from before it went in
    [ -n "$(get startid)" ] && [ -f "$IMG" ] && dd if="$IMG" bs=4096 count=1 2>/dev/null | LC_ALL=C grep -q emis && { put last "fresh start: the last sleep did not come back"; say "Fresh start: the last sleep did not come back"; [ $D = 13 ] || { put proved 0; say "This system goes back to plain sleep. \"Test hibernation\" switches hibernation on again once it has come back here"; }; }
    wipe; put startid "$(startid)"; rm -f "$HOLD"
    nvram -d $E:BootNext 2>/dev/null
fi
if ! v=$(safe); then      # another OpenCore setup went in since: no hibernation until it is safe again
    put armed 0; disarm stay; setmode 0; say "Hibernation is paused: $v"
    rest
fi
disarm      # whatever is still there from before, also when there is no image to be ready for
say "HibernateGuard at this start: $(nvram hibernate-guard 2>/dev/null | cut -f2)"
if ! proved; then
    # acer-hib6d: with hibernatemode 0 nothing reads the image; the test's first sleep makes a new one, as on a fresh install. Only this system's
    # own /var/vm/sleepimage, only a plain file, never while a test holds the hold file, and only once hibernatemode 0 is set and read back
    if [ ! -f "$HOLD" ] && [ -f "$IMG" ] && [ ! -L "$IMG" ] && setmode 0; then rm -f "$IMG" && say "image file removed: plain sleep does not use it, and the disk gets the room back"; fi
    say "plain sleep on this system: a hibernate did not come back here (\"Test hibernation\" switches it on again)"
elif arm; then say "ready"; elif ran; then say "ready after the next sleep and wake"; else say "not ready: this start had no HibernateGuard (restart once; if it stays so, install the Acer EFI again)"; fi
clock() {   # acer-hib6b: w and s, the last wake and sleep, from one sysctl start and no sed or grep (was two starts of three programs each, every 10 s); 0 for what does not read
    local t; t=$(sysctl -n kern.waketime kern.sleeptime 2>/dev/null); w=0; s=0
    case "$t" in *"{ sec = "*) t=${t#*"{ sec = "}; w=${t%%,*} ;; esac      # "{ sec = 1767090000, usec = 0 } Wed Dec 30 ..." twice
    case "$t" in *"{ sec = "*) t=${t#*"{ sec = "}; s=${t%%,*} ;; esac
    case "$w" in ''|*[!0-9]*) w=0 ;; esac; case "$s" in ''|*[!0-9]*) s=0 ;; esac
}
clock; W=$w; n=0; crit=0; told=0; had=0; again=0; P=0; proved && P=1
while :; do
    if [ $UNM = 1 ] && [ $again -lt 5 ]; then UNM=0; again=$((again + 1)); arm && say "ready"; fi      # acer-hib6b: the record went astray (see arm); up to five more tries, one a step
    # acer-hib6b: where a hibernate did not come back the mode is 0 and stays so, so the look runs once at a start and after a wake only, and while a test holds
    # the hold file. When that file goes, the test has ended and may have proved this system
    if [ -f "$HOLD" ]; then had=1; elif [ $had = 1 ]; then had=0; P=0; proved && P=1; fi
    if [ $((n % 3)) = 0 ] && { [ $P = 1 ] || [ $n = 0 ] || [ $had = 1 ]; } && ! held; then
        modes; want; setmode $WANT
        if [ "$BAT" != ac ] && [ "$BAT" != unknown ] && [ "$BAT" -le $CRIT ] && [ "$(get armed)" = 1 ] && proved; then
            crit=$((crit + 1))      # three looks, a minute: one odd reading does nothing, and there is time to plug in after a wake
            if [ $crit -ge 3 ] && arm; then say "battery $BAT %: hibernating"; around; setmode $POWEROFF; crit=0; pmset sleepnow >/dev/null 2>&1; fi
        else crit=0
            if [ "$BAT" = ac ] || [ "$BAT" = unknown ] || [ "$BAT" -gt $CRIT ]; then told=0
            elif [ $told = 0 ]; then told=1; say "battery $BAT %: it cannot hibernate by itself now ($(proved && echo "not ready" || echo "plain sleep on this system"))"; fi
        fi
    fi
    sleep 10 & wait $!
    n=$((n + 1)); clock
    if [ "$w" != "$W" ] && [ "$w" -ge "$s" ]; then
        W=$w; crit=0; n=0; again=0
        if fromimage; then r="back from hibernation"; [ $D = 13 ] || [ "$(get proved)" = 1 ] || put proved 1; else r="ordinary wake"; fi      # acer-hib6b: it has done it here now
        if proved || [ -f "$HOLD" ]; then      # acer-hib6: elsewhere no image was written, so there is no place to learn ("now" keeps the hold file for its whole test, however long the laptop slept)
            [ $D = 13 ] || learn      # 10.10 and 10.11 forget the place at the wake, so it is worked out while the header is still there
            wipe; put last "$r"; [ $D != 13 ] || learn; [ "$(get armed)" = 1 ] && [ "$r" = "ordinary wake" ] || arm      # a come-back has used the record up
        else wipe; put last "$r"; fi
        batt; say "$r, power $BAT, $([ "$(get armed)" = 1 ] && echo ready || echo not ready)"
        if [ "$r" = "back from hibernation" ]; then netcheck & fi
    fi
    [ -n "$ROOT" ] && [ -f "$ROOT/stop" ] && bye
done
