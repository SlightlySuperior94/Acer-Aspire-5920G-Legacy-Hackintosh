#!/bin/bash
# space-finder.command 2.0 (30 Dec 2026): what takes up room on the laptop's own partitions, for the Free Up Space sheet of the AspireSMC pane.
# From "5920G space finder 1" (Dec 2026) and space-finder-keep-1. For OS X 10.5 to 10.11, bash 3.2, run by root:
#   scan [<stop file>]                 changes nothing. Its list is kept in a folder only root can read, under a new number
#   clear <number> <safe|-> <1,2,..|-> [<stop file>]   clears from that list: the safe things (looked for again first) and the lines named
# Every delete goes through zap(), which asks bad() first; bad() refuses anything it is not sure of. Partitions that aren't mounted are left closed.
# Lines: @@SAY text, @@PCT n, @@VOL name|version|free KB|size KB|note, @@SAFE KB|text, @@ITEM n|KB|kind|partition|path|note, @@LOG text,
#   @@DONE number (scan) or @@DONE KB freed|cleared|left (clear), @@FAIL sentence
export LC_ALL=C PATH="/usr/bin:/bin:/usr/sbin:/sbin"
BOOT=/; ST=/private/var/root/.acer-space-finder
BIG=51200                                               # KB: a file from here up counts as big (50 MB)
#TEST
say() { printf '%s\n' "$*"; }
fail() { say "@@FAIL $*"; exit 1; }
case "$(uname -s)-$(uname -r | cut -d. -f1)" in Darwin-9|Darwin-1[0-5]) ;; *) fail "This works on OS X 10.5 to 10.11." ;; esac
[ "$(id -u)" = 0 ] || fail "This needs an administrator's password."
MODE=$1
case "$MODE" in
    scan) STOP=$2 ;;
    clear) ID=$2 SAFEON=$3 NUMS=$4 STOP=$5
        case "$ID" in ""|*[!0-9]*) fail "Scan again first." ;; esac
        case "$SAFEON" in safe|-) ;; *) fail "Scan again first." ;; esac
        case "$NUMS" in -) NUMS="" ;; ""|*[!0-9,]*) fail "Scan again first." ;; esac ;;
    *) fail "Use: scan, or clear <number> <safe|-> <lines|->." ;;
esac
hum() {             # KB as text
    local k=${1:-0}
    if [ "$k" -ge 1048576 ]; then echo "$((k / 1048576)).$((k % 1048576 * 10 / 1048576)) GB"
    elif [ "$k" -ge 1024 ]; then echo "$((k / 1024)) MB"; else echo "$k KB"; fi
}
freekb() { df -k "$1" 2>/dev/null | awk 'NR == 2 {print $4}'; }
LK="$BOOT/private/var/run/acer-space-finder.lock"; W=""; WATCH=""
busy_inst() { [ -e "$BOOT/private/var/run/acer-install.lock" ] || [ -e "$BOOT/var/run/acer-install.lock" ]; }
bye() {
    [ -z "$WATCH" ] || kill "$WATCH" 2>/dev/null
    if [ -n "$W" ]; then
        for f in mounts open safe items big dirs special dups busy hdr left w t; do rm -f "${W:?}/${f:?}"; done
        [ -n "$RAMD" ] && { cd /; umount "$W" 2>/dev/null; hdiutil detach "$RAMD" >/dev/null 2>&1; }
        rmdir "$W" 2>/dev/null
    fi
    [ -z "$MINE" ] || { rm -f "$LK/pid"; rmdir "$LK" 2>/dev/null; }
}
MINE=""; RAMD=""
if ! mkdir "$LK" 2>/dev/null; then
    kill -0 "$(cat "$LK/pid" 2>/dev/null)" 2>/dev/null && fail "It is already looking. Try again when that is done."
fi
MINE=1; echo $$ > "$LK/pid"
trap bye EXIT; trap 'say "@@FAIL Stopped."; exit 1' INT TERM HUP
# ---- a small work folder; in memory when the disk is as good as full
W=$(mktemp -d "${BOOT%/}/private/tmp/spacefinder.XXXXXX") || { W=""; fail "Could not make a work folder. Restart the laptop and try again."; }
if [ "$(freekb "$BOOT/")" -lt 20480 ]; then
    RAMD=$(hdiutil attach -nomount ram://32768 2>/dev/null | awk 'NR == 1 {print $1}')
    case "$RAMD" in
        /dev/disk*) newfs_hfs -v spacefinder "$RAMD" >/dev/null 2>&1 && mount -t hfs -o nobrowse "$RAMD" "$W" 2>/dev/null || { hdiutil detach "$RAMD" >/dev/null 2>&1; RAMD=""; } ;;
        *) RAMD="" ;;
    esac
fi
# ---- Cancel: the pane makes the stop file (this only looks whether it is there). A scan's long commands are ended, a delete never is
stopped() { [ -z "$STOP" ] || [ ! -e "$STOP" ] || { say "@@FAIL Stopped."; exit 1; }; }
kids() { local p; for p in $(ps -ax -o pid= -o ppid= | awk -v P="$1" '$2 == P {print $1}'); do [ "$p" = "$2" ] || { kids "$p" "$2"; kill "$p" 2>/dev/null; }; done; }
if [ "$MODE" = scan ] && [ -n "$STOP" ]; then
    ( trap - EXIT INT TERM HUP; while sleep 2; do kill -0 $$ 2>/dev/null || exit 0; [ -e "$STOP" ] && { kids $$ "$(cat "$W/w" 2>/dev/null)"; sleep 1; }; done ) >/dev/null 2>&1 &
    WATCH=$!; echo $WATCH > "$W/w"
fi
USBM=$(ps -axc -o command= 2>/dev/null | grep '^USBInstallerMaker\|^USB Installer Maker')
DUI=""; du -I x -sk "$W" >/dev/null 2>&1 && DUI="-I Backups.backupdb"
log() { say "@@LOG $*"; }
addvol() {          # device, mount point, file system and options
    local dev=$1 mp=$2 o=$3 i=$NV v
    VDEV[$i]=$dev; VMP[$i]=$mp; VNO[$i]=""; VVER[$i]=""; VKIND[$i]=other; NV=$((NV + 1))
    VNAME[$i]=$(diskutil info "$dev" 2>/dev/null | sed -n 's/^ *Volume Name: *//p' | head -1)
    case "${VNAME[$i]}" in ""|"Not applicable"*) VNAME[$i]=$(basename "$mp") ;; esac
    case "$o" in hfs*) ;; *) VNO[$i]="not a Mac partition"; return ;; esac
    v=$(sed -n '/<key>ProductVersion</{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' "${mp%/}/System/Library/CoreServices/SystemVersion.plist" 2>/dev/null)
    if [ -n "$v" ]; then VKIND[$i]=osx; VVER[$i]=$v; else VKIND[$i]=data; fi
    [ "$mp" = "$BOOT" ] && VKIND[$i]=run
    case "$v" in 10.[5-9]|10.[5-9].*|10.1[01]|10.1[01].*) ;; "") [ "$mp" != "$BOOT" ] || VNO[$i]="its OS X version could not be read" ;; *) VNO[$i]="OS X $v is not on this tool's list, so it only looks" ;; esac
    case "$o" in *read-only*) VNO[$i]="open for reading only" ;; esac
}
inside() {          # is this partition on a disk inside the laptop?
    case "$(diskutil info "$1" 2>/dev/null | sed -n 's/^ *Protocol: *//p')" in *USB*|*FireWire*|*Thunderbolt*|*"Disk Image"*) return 1 ;; esac
}
volumes() {
    local l dev rest i hib=""
    NV=0; SKIP=""; unset VDEV VMP VNO VVER VKIND VNAME; mount > "$W/mounts"
    while IFS= read -r l; do
        dev=${l%% on /*}; rest=${l#* on }
        case "$dev" in /dev/disk*) ;; *) continue ;; esac
        case "${rest% (*}" in "$W"*) continue ;; esac
        if [ "${rest% (*}" = "$BOOT" ] || inside "$dev"; then addvol "$dev" "${rest% (*}" "${rest##* (}"
        else SKIP="$SKIP ${rest% (*},"; fi
    done < "$W/mounts"
    for ((i = 0; i < NV; i++)); do
        if [ ${VKIND[$i]} = osx ] && asleep "${VMP[$i]}"; then hib=${VNAME[$i]}; fi
    done
    [ -z "$hib" ] || for ((i = 0; i < NV; i++)); do
        [ ${VKIND[$i]} = run ] || VNO[$i]="$hib still has a saved hibernation, and changing its disks could damage it. Start and shut down $hib once"
    done
}
asleep() {          # does that system's sleep image still look usable? If it cannot be read, it counts as yes
    local f="${1%/}/private/var/vm/sleepimage"
    [ -s "$f" ] || return 1
    : > "$W/hdr"; dd if="$f" of="$W/hdr" bs=4096 count=1 2>/dev/null; [ -s "$W/hdr" ] || return 0
    grep -q emis "$W/hdr"
}
root() { R=${VMP[$1]}; [ "$R" = / ] && R=""; }          # R: what to put before a path on partition $1
# ---- what may go
# space-finder-keep-1 (30 Dec 2026): what of ours the space finder must never offer. bash 3.2. $1 = path on its partition,
# as never() gets it. Call it at the top of never():   ours_keep "$1" && return 0
# It goes for every partition (data ones too) and for the one-press list as well as the one-by-one list.
ours_keep() {
    local p re; p=$(printf '%s' "$1" | tr 'A-Z' 'a-z')
    re='/\.trash(es)?/'; [[ $p =~ $re ]] && return 1          # already thrown away by the user
    # EFI backups: ~/5920G-EFI-backups (also boot sectors, configs, the install log), EFI-backup-<date> and EFI.old-<date> at the top of a partition
    re='(^|/)5920g-efi-backups(/|$)|^/efi(-backup|\.old)-[0-9]'; [[ $p =~ $re ]] && return 0
    # installer copy, waiting jobs and their packages, settings, what Remove OS X Server set aside, hibernation, Bluetooth backups, our logs
    re='(^|/)library/(application support|logs)/(acer5920g|legacypatch|aspiresmc[^/]*|hibernate|[^/]*-hibernate|[^/]*-bluetooth-backups)(/|$)'; [[ $p =~ $re ]] && return 0
    re='(^|/)library/(launchdaemons|launchagents|preferences|preferencepanes|privilegedhelpertools)(/|$)'; [[ $p =~ $re ]] && return 0
    # our apps are parts of the copy they are in ("Install Acer EFI.app" matches the finder's "Install ....app" rule)
    re='(^|/)(install acer efi|usb installer maker|collect logs|acer setup|legacy software update|acer5920g monitor)\.app(/|$)'; [[ $p =~ $re ]] && return 0
    # our DMGs, unpacked copies and log bundles: cleanup-old-installs.command clears the old ones and keeps the open one and the newest
    re='(^|/)(efi-(5920g|xps9550|e6230)-ready[^/]*(/|$)|(acer 5920g and friends|xps 9550|latitude e6230)[^/]*\.dmg$)'; [[ $p =~ $re ]] && return 0
    re='(^|/)(5920g|8730g|xps|e6230)-logs-20[^/]*(/|$)|(^|/)laptopdump[^/]*(/|$)'; [[ $p =~ $re ]] && return 0
    # work folders of our apps, which may be open
    re='^/private/(var/)?tmp/acer-root-'; [[ $p =~ $re ]] && return 0
    # a stick's unpacked installer goes whole or not at all: offer .../5920G-macOS-installers/expanded-<version> itself
    re='(^|/)5920g-macos-installers/expanded-[^/]+/'; [[ $p =~ $re ]]
}
never() {           # paths nothing here ever deletes, whatever the answer (upper and lower case count the same)
    ours_keep "$1" && return 0
    local p; p=$(printf '%s' "$1" | tr 'A-Z' 'a-z')
    local re='^/(system|bin|sbin|usr|etc|dev|cores|volumes|network|efi|mach_kernel|mach.sym)(/|$)|^/private/var/(vm|db|folders|root)(/|$)'
    [[ $p =~ $re ]] && return 0
    re='(^|/)(extensions|extensions\.[a-z]+|efi|oc|opencore[^/]*|backups\.backupdb|\.mobilebackups[^/]*|\.spotlight-v100|\.documentrevisions-v100|\.fseventsd|keychains|mobile documents)(/|$)'
    [[ $p =~ $re ]] && return 0
    re='kernelcache|com\.apple\.(kext|boot|kernel)|sleepimage|swapfile|/library/(mail|messages|calendars)(/|$)|/music/itunes(/|$)|/iphoto library(/|$)|\.(photoslibrary|photolibrary|migratedphotolibrary|aplibrary)(/|$)'
    [[ $p =~ $re ]]
}
KEEP='^com\.apple\.(launchservices|iconservices|bird|cloud|icloud|ats|font|spotlight|coresymbolication)|cloudkit|metadata|5920|8730|acer|aspire|smc|hackintosh|mavericksforever|install'
safe_ok() {         # path, partition: SAFE is the group a one-press path belongs to; fails if it is none
    local p=$1 k=${VKIND[$2]} minor=${VVER[$2]#10.} n re; minor=${minor%%.*}; SAFE=""
    case "$k" in run|osx) ;; *) return 1 ;; esac
    case "$minor" in [5-9]|10|11) ;; *) return 1 ;; esac
    re='^/Users/[^/]+/Library/Caches/[^/]+$'; [[ $p =~ $re ]] && SAFE="app caches"
    if [ "$minor" -ge 7 ]; then re='^/Users/[^/]+/Library/Containers/[^/]+/Data/Library/Caches/[^/]+$'; [[ $p =~ $re ]] && SAFE="app caches"; fi
    if [ -n "$SAFE" ]; then
        n=$(printf '%s' "${p##*/}" | tr 'A-Z' 'a-z'); [[ $n =~ $KEEP ]] && { SAFE=""; return 1; }; return 0
    fi
    if [ "$minor" = 5 ]; then re='^/Users/[^/]+/Library/Logs/CrashReporter/[^/]+\.(crash|hang)$'
    else re='^/Users/[^/]+/Library/Logs/DiagnosticReports/[^/]+\.(crash|hang|spin|diag)$'; fi
    [[ $p =~ $re ]] && { SAFE="old crash reports"; return 0; }
    [ "$k" = run ] || return 1                          # the rest only on the system that is running
    if [ "$minor" = 5 ]; then re='^/Library/Logs/CrashReporter/[^/]+\.(crash|hang)$'
    else re='^/Library/Logs/DiagnosticReports/[^/]+\.(crash|hang|spin|diag)$'; fi
    [[ $p =~ $re ]] && { SAFE="old crash reports"; return 0; }
    re='^/private/var/log/[^/]+\.[0-9]+(\.(gz|bz2))?$'; [[ $p =~ $re ]] && { SAFE="old system logs"; return 0; }
    if [ "$minor" -ge 6 ]; then re='^/private/var/log/asl/[0-9]+\.[0-9]+\.[0-9]+\.[UG0-9.]*asl$'; [[ $p =~ $re ]] && { SAFE="old system logs"; return 0; }; fi
    re='^/private/(tmp|var/tmp)/[^/]+$'; [[ $p =~ $re ]] || return 1
    case "${p##*/}" in .*|launch*|com.apple.*|spacefinder.*|*hibernate*|vi.recover) return 1 ;; esac
    SAFE="old temporary files"
}
item_ok() {         # path, partition: may this be offered, one by one, for his own yes?
    local p=$1 re
    if [ ${VKIND[$2]} = data ]; then
        re='^/\.Trashes/[0-9]+/[^/]+$'; [[ $p =~ $re ]] && return 0
        re='(^|/)\.'; [[ $p =~ $re ]] && return 1; return 0
    fi
    re='^/Users/[^/]+/\.Trash/[^/]+$|^/\.Trashes/[0-9]+/[^/]+$|^/Applications/Install [^/]+\.app$|^/Library/Updates/[^/]+$|^/Previous System[^/]*$'
    [[ $p =~ $re ]] && return 0
    re='^/Users/[^/]+/Library/(Application Support/MobileSync/Backup/[^/]+|iTunes/[^/]+ Software Updates/[^/]+|Developer/Xcode/DerivedData/[^/]+)$'
    [[ $p =~ $re ]] && return 0
    re='^/Users/[^/]+/Library(/|$)|/\.'; [[ $p =~ $re ]] && return 1
    re='^/Users/[^/]+/(Desktop|Documents|Downloads|Movies|Music|Pictures|Public|Sites|Applications|Library)$'; [[ $p =~ $re ]] && return 1
    re='^/Users/[^/]+/.'; [[ $p =~ $re ]]
}
parent() {          # partition path: the folder a path is in, but only if no link is on the way there
    local top dir=${2%/*} par
    root "$1"; top=$(cd -P "${R:-/}" 2>/dev/null && pwd -P) || return 1; [ "$top" = / ] && top=""
    par=$(cd -P "$R${dir:-/}" 2>/dev/null && pwd -P) || return 1; [ "$par" = / ] && par=""
    [ "$par" = "$top$dir" ] && printf '%s' "${par:-/}"
}
bad() {             # safe|item partition path: says why this must stay, or fails if it may go
    local rule=$1 v=$2 rel=$3 p d t
    root "$v"; p="$R$rel"
    [ -n "${VMP[$v]}" ] || { echo "partition not there"; return 0; }
    [ -z "${VNO[$v]}" ] || { echo "${VNO[$v]}"; return 0; }
    case "$rel" in ""|[!/]*|*//*|*/./*|*/../*|*/.|*/..|*/) echo "odd path"; return 0 ;; esac
    [ "$(printf '%s' "$rel" | tr -d '[:cntrl:]')" = "$rel" ] || { echo "odd characters in its name"; return 0; }
    case "$rel" in */5920G-macOS-installers/*) [ -z "$USBM" ] || { echo "USB Installer Maker is open"; return 0; } ;; esac
    never "$rel" && { echo "on the never-touch list"; return 0; }
    case "$rule" in safe) safe_ok "$rel" "$v" ;; item) item_ok "$rel" "$v" ;; *) false ;; esac || { echo "not in a place this may clear"; return 0; }
    [ -L "$p" ] && { echo "it is a link to somewhere else"; return 0; }
    [ -e "$p" ] || { echo "not there any more"; return 0; }
    parent "$v" "$rel" >/dev/null || { echo "a folder on the way is a link to somewhere else"; return 0; }
    d=$(stat -f %d "$p"); t=$(stat -f %d "${R:-/}"); { [ -n "$d" ] && [ "$d" = "$t" ]; } || { echo "it is on another partition"; return 0; }
    mount | P="$p" awk 'BEGIN { p = ENVIRON["P"] } index($0, " on " p " (") || index($0, " on " p "/") { f = 1 } END { exit !f }' && { echo "a disk is mounted in it"; return 0; }
    if [ -d "$p" ]; then
        [ -z "$(find "$p" -xdev \( -iname 'opencore.efi' -o -iname 'backups.backupdb' -o -iname 'sleepimage' \) -print 2>/dev/null | head -1)" ] || { echo "it holds an OpenCore folder, a backup or a sleep image"; return 0; }
    fi
    inuse "$p" && { echo "in use right now"; return 0; }
    [ "$rule" = safe ] || return 1
    case "$SAFE" in "app caches") return 1 ;; "old temporary files") d=7 ;; *) d=30 ;; esac
    [ "$AGE" = 1 ] || { echo "the laptop's clock looks wrong, so its age is not known"; return 0; }
    [ -z "$(find "$p" ! -mtime +$d -print 2>/dev/null | head -1)" ] || { echo "newer than $d days"; return 0; }
    return 1
}
openfiles() { lsof -n -P -Fn 2>/dev/null | sed -n 's/^n\//\//p' > "$W/open"; }
inuse() {           # without a list of open files everything counts as in use
    [ -s "$W/open" ] || return 0
    P="$1" awk 'BEGIN { p = ENVIRON["P"] } $0 == p || index($0, p "/") == 1 { f = 1; exit } END { exit !f }' "$W/open"
}
zap() {             # safe|item partition path: the only place that deletes. It goes into the checked folder and removes one name there
    local why kb dir base=${3##*/}
    if why=$(bad "$1" "$2" "$3"); then log "left alone: ${VNAME[$2]}: $3 ($why)"; WHY=$why; return 1; fi
    dir=$(parent "$2" "$3") && [ -n "$dir" ] && [ -n "$base" ] || { WHY="its folder changed"; return 1; }
    kb=$(cd "$dir" && du -xsk "./$base" 2>/dev/null | awk '{print $1; exit}')
    (cd "$dir" && [ "$(pwd -P)" = "$dir" ] && rm -rf "./${base:?}") 2>/dev/null
    if [ -e "$dir/$base" ] || [ -L "$dir/$base" ]; then log "could not delete all of: ${VNAME[$2]}: $3"; WHY="OS X would not let go of all of it"; return 1; fi
    log "deleted ($1, $(hum "$kb")): ${VNAME[$2]}: $3"; GONE=$((GONE + ${kb:-0}))
}
# ---- the one-press list: size, partition, group, path
collect() {
    local v f why kb y; y=$(date +%Y); AGE=0; [ "$y" -ge 2026 ] && [ "$y" -le 2035 ] && AGE=1
    : > "$W/safe"; : > "$W/busy"; openfiles
    for ((v = 0; v < NV; v++)); do
        case ${VKIND[$v]} in run|osx) ;; *) continue ;; esac
        [ -z "${VNO[$v]}" ] || continue
        root $v; stopped; say "@@SAY Looking for caches and old reports on ${VNAME[$v]}"
        for f in "$R"/Users/*/Library/Caches/* "$R"/Users/*/Library/Containers/*/Data/Library/Caches/* \
            "$R"/Users/*/Library/Logs/{DiagnosticReports,CrashReporter}/* "$R"/Library/Logs/{DiagnosticReports,CrashReporter}/* \
            "$R"/private/var/log/*.[0-9]* "$R"/private/var/log/asl/*.asl "$R"/private/tmp/* "$R"/private/var/tmp/*; do
            [ -e "$f" ] || continue
            f=${f#"$R"}; safe_ok "$f" $v || continue
            if why=$(bad safe $v "$f"); then [ "$why" = "in use right now" ] && echo "${f##*/}" >> "$W/busy"; continue; fi
            kb=$(du -xsk "$R$f" 2>/dev/null | awk '{print $1; exit}')
            [ "${kb:-0}" -gt 0 ] && printf '%s\t%s\t%s\t%s\n' "$kb" $v "$SAFE" "$f" >> "$W/safe"
        done
    done
}
safekb() { awk -F'\t' '{ k += $1 } END { printf "%d", k }' "$W/safe"; }
# ---- the scan
scanvol() {         # partition number: sizes of folders, then big files
    local v=$1 r; root $v; r=${R:-/}
    stopped; say "@@SAY Measuring ${VNAME[$v]}"
    du -xk $DUI "$r" 2>/dev/null | R="$R" awk -F'\t' -v V=$v -v W="$W" '
        BEGIN { r = length(ENVIRON["R"]) }
        NF != 2 || $2 ~ /[[:cntrl:]]/ { next }
        { k = $1 + 0; p = substr($2, r + 1); l = tolower(p) }
        l ~ /\.lproj$/ && l !~ /\/(en|english|base|en_gb|en_au)\.lproj$/ { lang += k }
        l ~ /^\/(users\/[^\/]+\/library\/caches|users\/[^\/]+\/library\/logs|library\/caches|private\/var\/(log|vm|folders|tmp|db)|private\/tmp|\.spotlight-v100|\.documentrevisions-v100|\.mobilebackups|(os x|macos|mac os x) install data|library\/logs)$/ && k >= 1024 {
            print V "\t" k "\t" p >> (W "/special") }
        l ~ /^\/users\/[^\/]+\/\.trash$|^\/\.trashes\/[0-9]+$/ && k >= 1024 { print k "\t" V "\ttrash\t" p >> (W "/items") }
        l ~ /\/library\/application support\/mobilesync\/backup\/[^\/]+$/ { print k "\t" V "\tiphone\t" p >> (W "/items") }
        l ~ /^\/library\/updates\/[^\/]+$/ && k >= 1024 { print k "\t" V "\tupdate\t" p >> (W "/items") }
        l ~ /^\/previous system[^\/]*$/ { print k "\t" V "\tprevious\t" p >> (W "/items") }
        l ~ /\/deriveddata\/[^\/]+$/ && k >= 10240 { print k "\t" V "\tbuild\t" p >> (W "/items") }
        l ~ /\/install [^\/]*\.app$/ && k >= 51200 { print k "\t" V "\tinstaller\t" p >> (W "/items") }
        l ~ /\.(sparsebundle|m?pkg)$/ && k >= 51200 { print k "\t" V "\timage\t" p >> (W "/items") }
        l ~ /(-logs-20[0-9]+[^\/]*|laptopdump[^\/]*)$/ && l ~ /^\/users\// && l !~ /\/library\// && k >= 1024 { print k "\t" V "\tlogs\t" p >> (W "/items") }
        {   par = p; sub(/\/[^\/]*$/, "", par)
            if (k >= 204800) { big[p] = k; if (k > top[par]) top[par] = k } }
        END { print V "\t" (lang + 0) "\tlanguages" >> (W "/special")
              for (p in big) if (p != "" && p != "/" && top[p] < big[p] * 0.7) print V "\t" big[p] "\t" p >> (W "/dirs") }'
    find "$r" -xdev \( -name Backups.backupdb -o -name '.MobileBackups*' -o -path "$R/private/var/vm" -o -path "$R/System" -o -path "$R/usr" -o -path "$R/Volumes" \) -prune \
        -o -type f -size +$((BIG * 2 - 1)) -print0 2>/dev/null | xargs -0 stat -f '%b%t%l%t%z%t%d:%i%t%N' 2>/dev/null |
        R="$R" awk -F'\t' -v V=$v 'BEGIN { r = length(ENVIRON["R"]) } NF == 5 && $5 !~ /[[:cntrl:]]/ { print int($1 / 2) "\t" V "\t" $2 "\t" $3 "\t" $4 "\t" substr($5, r + 1) }' >> "$W/big"
    [ -d "$R/Users" ] && find "$R/Users" -xdev \( -name Library -o -name '*.app' \) -prune -o -type f \( -name '*-logs-20*.zip' -o -iname 'laptopdump*.zip' \) -size +2047 -print0 2>/dev/null |
        xargs -0 stat -f '%b%t%N' 2>/dev/null | R="$R" awk -F'\t' -v V=$v 'BEGIN { r = length(ENVIRON["R"]) } NF == 2 && $2 !~ /[[:cntrl:]]/ && $1 < 102400 { print int($1 / 2) "\t" V "\tlogs\t" substr($2, r + 1) }' >> "$W/items"
}
imgkb() { [ -f "${1%/}/private/var/vm/sleepimage" ] && stat -f %b "${1%/}/private/var/vm/sleepimage" | awk '{print int($1 / 2)}' || echo 0; }
sizes() { local i; for ((i = 0; i < NV; i++)); do VFREE[$i]=$(freekb "${VMP[$i]}"); VSIZE[$i]=$(df -k "${VMP[$i]}" | awk 'NR == 2 {print $2}'); IMG[$i]=$(imgkb "${VMP[$i]}"); done; }
sorted() {          # big files become items, and everything gets checked: size, partition, kind, path, or why not
    local kb v links size ino p kind why
    while IFS=$'\t' read -r kb v links size ino p; do
        case "$(printf '%s' "$p" | tr 'A-Z' 'a-z')" in
            *.dmg|*.iso|*.img|*.cdr|*.toast|*.sparseimage|*.pkg|*.xip) kind=image ;; *.zip|*.tgz|*.gz|*.bz2|*.tar|*.7z|*.rar|*.xz) kind=archive ;; *.ipsw) kind=ipsw ;; *) kind=file ;;
        esac
        case "${p##*/}" in *-logs-20*|LaptopDump*) kind=logs ;; esac
        [ "$links" = 1 ] || kind=linked
        printf '%s\t%s\t%s\t%s\n' "$kb" "$v" $kind "$p"
    done < "$W/big" >> "$W/items"
    # inside another item: not on its own (a folder sorts before what is in it)
    sort -t $'\t' -k2,2n -k4,4 "$W/items" | awk -F'\t' '{ q = $4; while (sub(/\/[^\/]*$/, "", q) && q != "") if (($2, q) in s) next; if (($2, $4) in s) next; s[$2, $4] = 1; print }' > "$W/t"
    : > "$W/items"; : > "$W/left"
    while IFS=$'\t' read -r kb v kind p; do
        why=""
        case "$kind" in
            trash) why=${VNO[$v]} ;;
            linked) why="has a second name elsewhere, so deleting it frees nothing" ;;
            *)  case "$p" in *.app/*|*.bundle/*|*.framework/*|*.pvm/*|*.vmwarevm/*|*.utm/*|*.xcodeproj/*) why="part of an app or a virtual machine" ;; esac
                [ -n "$why" ] || why=$(bad item "$v" "$p") || why="" ;;
        esac
        if [ -n "$why" ]; then printf '%s\t%s\t%s\t%s\n' "$kb" "$v" "$p" "$why" >> "$W/left"; else printf '%s\t%s\t%s\t%s\n' "$kb" "$v" "$kind" "$p" >> "$W/items"; fi
    done < "$W/t"
    sort -t $'\t' -k1,1nr "$W/items" > "$W/t"; cp "$W/t" "$W/items"; sort -t $'\t' -k1,1nr "$W/left" > "$W/t"; cp "$W/t" "$W/left"
}
doubles() {         # big files with the same size and the same contents
    local kb v links size ino p sum
    : > "$W/t"
    awk -F'\t' 'NR == FNR { if (!($5 in s)) { s[$5] = 1; n[$4]++ } next } n[$4] > 1' "$W/big" "$W/big" | while IFS=$'\t' read -r kb v links size ino p; do
        root "$v"; [ "$links" = 1 ] && [ -f "$R$p" ] || continue
        stopped; sum=$(md5 -q "$R$p" 2>/dev/null) && [ -n "$sum" ] && printf '%s\t%s\t%s\t%s\n' "$size-$sum" "$kb" "$v" "$p" >> "$W/t"
    done
    awk -F'\t' 'NR == FNR { n[$1]++; next } n[$1] > 1' "$W/t" "$W/t" | sort -t $'\t' -k2,2nr -k1,1 > "$W/dups"
}
twin() {            # partition path: another copy that is there right now with the same size
    local id a kb v p
    id=$(V=$1 P=$2 awk -F'\t' '$3 == ENVIRON["V"] && $4 == ENVIRON["P"] {print $1; exit}' "$W/dups"); [ -n "$id" ] || return 1
    while IFS=$'\t' read -r a kb v p; do
        [ "$a" = "$id" ] && [ "$v/$p" != "$1/$2" ] && [ -n "${VMP[$v]}" ] || continue
        root $v; [ -f "$R$p" ] && [ "$(stat -f %z "$R$p")" = "${id%%-*}" ] && { place $v "$p"; return 0; }
    done < "$W/dups"
    return 1
}
vols() {
    local i n
    for ((i = 0; i < NV; i++)); do
        [ ${VKIND[$i]} = other ] && continue
        n=${VNO[$i]}; say "@@VOL $(printf '%s' "${VNAME[$i]}" | tr '|' ' ')|${VVER[$i]}|${VFREE[$i]:-0}|${VSIZE[$i]:-0}|$n"
    done
}
place() { printf '%s: %s' "${VNAME[$1]}" "$2"; }        # partition path
scan() {
    local i f n=0 g s kb v k p id x free
    for f in items big dirs special dups left; do : > "$W/$f"; done
    volumes; sizes; [ $NV -gt 0 ] || fail "Could not read the list of partitions, so nothing was looked at."
    for ((i = 0; i < NV; i++)); do say "@@PCT $((5 + i * 60 / NV))"; [ ${VKIND[$i]} = other ] || scanvol $i; done
    say "@@PCT 65"; collect; say "@@PCT 85"; say "@@SAY Comparing big files"; doubles; stopped; say "@@PCT 95"; sorted; stopped
    # root's own list: the pane only ever names lines of it
    if [ -L "$BOOT$ST" ]; then fail "$ST is a link, so nothing was kept."; fi
    mkdir -p "$BOOT$ST" && chown 0:0 "$BOOT$ST" && chmod 700 "$BOOT$ST" && rm -f "$BOOT$ST"/list || fail "The list could not be kept. Is the disk full?"
    id=$(date +%s); echo "$id" > "$W/t"
    while IFS=$'\t' read -r kb v k p; do
        root $v; [ ${#p} -le 500 ] && s=$(stat -f '%i:%z:%m' "$R$p" 2>/dev/null) && [ -n "$s" ] || continue
        n=$((n + 1)); [ $n -le 60 ] || break
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' $n "$kb" "$k" "${VDEV[$v]}" "${VMP[$v]}" "$s" "$p" >> "$W/t"
        x=$(twin $v "$p") || x=""
        say "@@ITEM $n|$kb|$k|$(printf '%s' "${VNAME[$v]}" | tr '|' ' ')|$(printf '%s' "$p" | tr '|' ' ')|$(printf '%s' "$x" | tr '|' ' ')"
    done < "$W/items"
    cp "$W/t" "$BOOT$ST/list" && chmod 600 "$BOOT$ST/list" || fail "The list could not be kept. Is the disk full?"
    vols; s=$(awk -F'\t' '{ n[$3]++ } END { for (g in n) printf "%s%d %s", c++ ? ", " : "", n[g], g }' "$W/safe")
    say "@@SAFE $(safekb)|$s"
    log "Scan of $(date '+%Y-%m-%d %H:%M')"
    for ((i = 0; i < NV; i++)); do log "$(printf '%s %s: %s free of %s%s' "${VNAME[$i]}" "${VVER[$i]}" "$(hum ${VFREE[$i]})" "$(hum ${VSIZE[$i]})" "${VNO[$i]:+ (${VNO[$i]})}")"; done
    [ -z "$SKIP" ] || log "Not looked at, because they are not inside the laptop:${SKIP%,}"
    while IFS=$'\t' read -r kb v g p; do log "safe: $(hum $kb) $(place $v "$p")"; done < "$W/safe"
    while IFS=$'\t' read -r kb v k p; do log "yours: $(hum $kb) $(place $v "$p")"; done < "$W/items"
    while IFS=$'\t' read -r kb v p x; do log "left alone: $(hum $kb) $(place $v "$p") ($x)"; done < <(head -60 "$W/left")
    say "@@PCT 100"; say "@@DONE $id"
}
clear() {
    local n kb k dev mp s p i v ok=0 miss=0 tot f all
    busy_inst && fail "An installer is running. Try again when it is done."
    [ ! -L "$BOOT$ST" ] && [ ! -L "$BOOT$ST/list" ] && [ "$(sed -n 1p "$BOOT$ST/list" 2>/dev/null)" = "$ID" ] || fail "The disks were looked at again since. Scan again first."
    volumes; sizes; GONE=0; : > "$W/safe"; : > "$W/dups"; openfiles; log "Clearing, $(date '+%Y-%m-%d %H:%M')"
    AGE=0; i=$(date +%Y); [ "$i" -ge 2026 ] && [ "$i" -le 2035 ] && AGE=1
    [ "$SAFEON" = - ] || { collect; openfiles; }
    tot=$(( $(awk 'END { print NR }' "$W/safe") + $(printf '%s' "$NUMS" | tr ',' '\n' | awk 'NF { n++ } END { print n + 0 }') )); i=0
    [ $tot -gt 0 ] || { say "@@DONE 0|0|0"; return; }
    say "@@SAY Clearing"
    while IFS=$'\t' read -r kb v k p; do
        [ -z "$STOP" ] || [ ! -e "$STOP" ] || break
        if zap safe "$v" "$p"; then ok=$((ok + 1)); else miss=$((miss + 1)); fi; i=$((i + 1)); say "@@PCT $((i * 100 / tot))"
    done < "$W/safe"
    for n in $(printf '%s' "$NUMS" | tr ',' ' '); do
        [ -z "$STOP" ] || [ ! -e "$STOP" ] || break
        i=$((i + 1)); say "@@PCT $((i * 100 / tot))"
        IFS=$'\t' read -r x kb k dev mp s p < <(awk -F'\t' -v n="$n" 'NR > 1 && $1 == n' "$BOOT$ST/list")
        [ -n "$p" ] || { miss=$((miss + 1)); continue; }
        for ((v = 0; v < NV; v++)); do [ "${VDEV[$v]}" = "$dev" ] && [ "${VMP[$v]}" = "$mp" ] && break; done
        [ $v -lt $NV ] || { miss=$((miss + 1)); log "left alone: $p (its partition is not there any more)"; continue; }
        root $v
        if [ "$k" = trash ]; then
            all=1; while IFS= read -r -d '' f; do zap item $v "${f#"$R"}" || all=0; done < <(find "$R$p" -xdev -mindepth 1 -maxdepth 1 -print0 2>/dev/null)
            if [ $all = 1 ]; then ok=$((ok + 1)); else miss=$((miss + 1)); fi
        elif [ "$(stat -f '%i:%z:%m' "$R$p" 2>/dev/null)" != "$s" ]; then miss=$((miss + 1)); log "left alone: $(place $v "$p") (changed since the scan)"
        elif zap item $v "$p"; then ok=$((ok + 1)); else miss=$((miss + 1)); fi
    done
    rm -f "$BOOT$ST/list"; sync; sizes; vols
    log "Freed $(hum $GONE): $ok cleared, $miss left alone"; say "@@DONE $GONE|$ok|$miss"
}
stopped; "$MODE"
