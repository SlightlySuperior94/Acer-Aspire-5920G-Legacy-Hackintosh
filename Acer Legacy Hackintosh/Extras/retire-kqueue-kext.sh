#!/bin/bash
# install-acer-extras step, Darwin 13 (10.9) only: retire the old hand-installed
# KQueueScanContinuePatch kext once THIS boot proves OpenCore already patched
# kqueue_scan_continue. Proof: the kext's own start-up line shows the patched
# bytes as its "Pre-Patch" (41 bc 09 00 00 00), or it reports that it found
# nothing to patch. Idempotent. Touches nothing under /System (the stock
# AppleKextExcludeList exception is inert once the kext is gone). The kext is
# moved aside, never deleted.

KQ_KEXT="/Library/Extensions/KQueueScanContinuePatch.kext"
RETIRED="/Library/Application Support/Acer5920G/retired"

kq_boot_lines() {
    # Prefer this boot's kernel ring; fall back to system.log only when dmesg has
    # no KQueueScanContinuePatch lines, and then only to the section whose banner
    # names the running kernel, so a line from an earlier boot is never accepted.
    local d
    d=$(dmesg 2>/dev/null | grep 'KQueueScanContinuePatch')
    if [ -n "$d" ]; then printf '%s\n' "$d"; return 0; fi
    awk -v v="$(uname -v)" '/kernel\[0\]: Darwin Kernel Version/ {buf=""; ok=(index($0, v) > 0)} {buf=buf $0 "\n"} END {if (ok) printf "%s", buf}' \
        /var/log/system.log 2>/dev/null | grep 'KQueueScanContinuePatch'
}
# 1530 pass E (bundle 115742): the install ran on the old EFI, so the patch was not seen and the kext stayed; on the next
# start (new EFI) it failed every boot ("Memory region not found ... already been patched"). Now a one-shot start-up job
# runs this script again a minute after each start until the kext is retired, then removes itself.
KQ_JOB=/Library/LaunchDaemons/org.acer5920g.retirekqueue.plist
KQ_SELF="/Library/Application Support/Acer5920G/retire-kqueue-kext.sh"
kq_schedule() {
    [ "$(id -u)" = 0 ] || return 0
    [ -f "$KQ_JOB" ] && return 0
    mkdir -p "/Library/Application Support/Acer5920G" && cp "$0" "$KQ_SELF" && chmod 755 "$KQ_SELF" || return 0
    cat > "$KQ_JOB" <<PLEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
	<key>Label</key><string>org.acer5920g.retirekqueue</string>
	<key>ProgramArguments</key><array><string>/bin/bash</string><string>$KQ_SELF</string><string>--at-start</string></array>
	<key>RunAtLoad</key><true/>
	<key>StandardOutPath</key><string>/Library/Logs/Acer5920G/retire-kqueue.log</string>
	<key>StandardErrorPath</key><string>/Library/Logs/Acer5920G/retire-kqueue.log</string>
</dict></plist>
PLEOF
    chown 0:0 "$KQ_JOB"; chmod 644 "$KQ_JOB"
    echo "kqueue: it is checked again at the next start and moved aside then (job org.acer5920g.retirekqueue)"
}
kq_unschedule() {
    rm -f "$KQ_JOB" "$KQ_SELF"
    launchctl remove org.acer5920g.retirekqueue 2>/dev/null
}
kq_retire() {
    [ "$(uname -r | cut -d. -f1)" = "13" ] || return 0
    [ -e "$KQ_KEXT" ] || return 0
    local lines
    lines=$(kq_boot_lines)
    if ! printf '%s\n' "$lines" | grep -Eiq 'Pre-Patch:.*: 41 bc 09 00 00 00|Memory region not found'; then
        echo "kqueue: kept the old KQueueScanContinuePatch kext (OpenCore's patch not seen on this boot yet)"
        kq_schedule
        return 0
    fi
    local stamp
    stamp=$(date +%Y%m%d-%H%M%S)
    mkdir -p "$RETIRED" || return 1
    mv "$KQ_KEXT" "$RETIRED/KQueueScanContinuePatch-$stamp.kext" || return 1
    touch /Library/Extensions 2>/dev/null
    echo "kqueue: OpenCore now patches kqueue_scan_continue; moved the old KQueueScanContinuePatch kext to $RETIRED"
}

# pass H (10 Dec, bundle 140011): the kext was retired but its loader stayed, and every 10.9 start logged
# "wowfunhappy.KQueueScanContinuePatch-loader ... Exited with code: 71". Once the kext is gone, the loader's LaunchDaemon
# and the program it runs go to the retired folder too (moved, never deleted).
kq_loader_retire() {
    [ "$(id -u)" = 0 ] || return 0
    [ -e "$KQ_KEXT" ] && return 0
    local j prog stamp
    stamp=$(date +%Y%m%d-%H%M%S)
    for j in /Library/LaunchDaemons/*KQueueScanContinuePatch*.plist; do
        [ -f "$j" ] || continue
        prog=$(/usr/libexec/PlistBuddy -c "Print :ProgramArguments:0" "$j" 2>/dev/null)
        [ -n "$prog" ] || prog=$(/usr/libexec/PlistBuddy -c "Print :Program" "$j" 2>/dev/null)
        launchctl unload "$j" 2>/dev/null
        mkdir -p "$RETIRED" || return 1
        mv "$j" "$RETIRED/$(basename "$j" .plist)-$stamp.plist" || return 1
        case "$prog" in
            */KQueueScanContinuePatch*|*/kqueue*) [ -f "$prog" ] && mv "$prog" "$RETIRED/$(basename "$prog")-$stamp" ;;
        esac
        echo "kqueue: moved the old KQueueScanContinuePatch loader ($(basename "$j")) to $RETIRED"
    done
    return 0
}

if [ "$1" = --at-start ]; then
    sleep 60                                   # the kext's start-up lines are in the kernel log by then
    echo "$(date '+%Y-%m-%d %H:%M:%S') $(kq_retire)"
    kq_loader_retire
    { [ ! -e "$KQ_KEXT" ] || [ "$(uname -r | cut -d. -f1)" != 13 ]; } && kq_unschedule
    exit 0
fi
kq_retire
kq_loader_retire
