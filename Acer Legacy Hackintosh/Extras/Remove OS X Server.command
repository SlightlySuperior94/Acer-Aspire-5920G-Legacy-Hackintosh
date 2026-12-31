#!/bin/bash
# Remove OS X Server.command  -  Acer 5920G Extras
#
# Takes OS X Server (the Server app, version 3 for OS X 10.9 Mavericks) and
# everything it set up off the Mavericks system of This Laptop, so the
# laptop can go to sleep on its own again (Server's "collabd" keeps it awake).
#
# Nothing is deleted. Every item is MOVED into
#   <Mavericks disk>/Library/Application Support/Acer5920G/removed-os-x-server-<date-time>/
# keeping its folder layout, and a "restore.command" there puts it all back.
#
# Works only on a Mac OS X 10.9 system. When run on 10.9 it cleans that system.
# When run from another OS X it lists the disks that hold 10.9 and asks which.
#
# Options:
#   --dry-run   only show what would be moved; change nothing (no root needed)
#
# Test hooks (for testing on a fake disk tree; keep these):
#   REMOVE_SERVER_TEST_ROOT=/some/folder
#       Treat that folder as "/" of the running system. Its
#       System/Library/CoreServices/SystemVersion.plist says which OS is
#       "running", and its Volumes/ folder holds the other disks.
#       In test mode the script never asks for sudo and never stops real
#       services (it only says what it would stop).
#   REMOVE_SERVER_DRY_RUN=1     same as --dry-run
#
# Exit codes:
#   0  finished (or nothing to remove, or dry run)
#   1  error while working
#   2  refused: no Mac OS X 10.9 system found / bad choice
#   3  cancelled by you (did not type "yes")
#
# Written for bash 2.05 (Tiger) and later.

VERSION_TEXT="1.2"
TAB="`printf '\t'`"    # item list separator (a TAB; never in a path we accept)
NL="
"
DRY=0
if [ "$REMOVE_SERVER_DRY_RUN" = "1" ]; then DRY=1; fi
for a in "$@"; do
    case "$a" in
        --dry-run|-n) DRY=1 ;;
    esac
done

TESTROOT="$REMOVE_SERVER_TEST_ROOT"
TESTROOT="${TESTROOT%/}"
TESTMODE=0
if [ -n "$TESTROOT" ]; then TESTMODE=1; fi

LOG=""
say() {
    echo "$*"
    if [ -n "$LOG" ]; then echo "$*" >> "$LOG" 2>/dev/null; fi
}
fail() {
    say ""
    say "ERROR: $*"
    exit 1
}
refuse() {
    say ""
    say "ERROR: $*"
    exit 2
}

# ---------------------------------------------------------------- root
if [ "$TESTMODE" = "0" ] && [ "$DRY" = "0" ] && [ "`id -u`" != "0" ]; then
    echo "This tool needs to change system files on This Laptop."
    echo "Type your Mac password when asked (it is not stored anywhere)."
    echo ""
    exec sudo /bin/bash "$0" "$@"
    echo "ERROR: Could not get permission (sudo did not start)."
    exit 1
fi

# Read ProductVersion out of a SystemVersion.plist (XML) without any Mac tools.
os_version_of() {
    f="$1/System/Library/CoreServices/SystemVersion.plist"
    if [ ! -f "$f" ]; then return 0; fi
    awk '/<key>ProductVersion<\/key>/ { if ($0 !~ /<string>/) getline; sub(/.*<string>/, ""); sub(/<\/string>.*/, ""); print; exit }' "$f" 2>/dev/null
}
is_109() {
    case "$1" in
        10.9|10.9.*) return 0 ;;
    esac
    return 1
}

TMPDIR_RS="/tmp/remove-os-x-server.$$"
rm -rf "$TMPDIR_RS" 2>/dev/null
mkdir "$TMPDIR_RS" || { echo "ERROR: Could not make a work folder in /tmp."; exit 1; }
trap 'rm -rf "$TMPDIR_RS"' 0
ITEMS="$TMPDIR_RS/items"      # one line per item: path<TAB>what it is
LABELS="$TMPDIR_RS/labels"    # launchd job names that belong to Server
OSJOBS="$TMPDIR_RS/osjobs"    # Server job names that OS X itself also has (left alone)
: > "$ITEMS"
: > "$LABELS"
: > "$OSJOBS"

echo ""
echo "==============================================="
echo " Remove OS X Server  (version $VERSION_TEXT)"
echo "==============================================="
if [ "$DRY" = "1" ]; then echo " DRY RUN: nothing will be changed."; fi
if [ "$TESTMODE" = "1" ]; then echo " TEST MODE: pretending \"$TESTROOT\" is the start-up disk."; fi
echo ""

# ---------------------------------------------------------------- step 1
echo "Step 1 of 4: Finding the OS X 10.9 Mavericks system on This Laptop"
echo "-----------------------------------------------------------------"
RUNNING_VER="`os_version_of "$TESTROOT"`"
if [ -z "$TESTROOT" ] && [ -z "$RUNNING_VER" ]; then
    RUNNING_VER="`sw_vers -productVersion 2>/dev/null`"
fi
echo "This Mac is running OS X $RUNNING_VER right now."

TP=""        # path prefix of the chosen system ("" means the running "/")
RUNNING=0    # 1 when the chosen system is the one running now
if is_109 "$RUNNING_VER"; then
    TP="$TESTROOT"
    RUNNING=1
    echo "That is Mavericks, so this system itself will be cleaned."
else
    echo "Looking for disks that hold OS X 10.9 Mavericks..."
    n=0
    LIST="$TMPDIR_RS/vols"
    : > "$LIST"
    for v in "$TESTROOT"/Volumes/*; do
        [ -d "$v" ] || continue
        [ -L "$v" ] && continue          # the start-up disk shows up as a link
        ver="`os_version_of "$v"`"
        if is_109 "$ver"; then
            n=`expr $n + 1`
            echo "$v" >> "$LIST"
            echo "   $n)  `basename "$v"`   (OS X $ver)"
        fi
    done
    if [ "$n" = "0" ]; then
        refuse "No OS X 10.9 Mavericks system was found on This Laptop. Nothing was changed."
    fi
    printf "Type the number of the Mavericks disk to clean, then press Return: "
    read pick
    case "$pick" in
        ''|*[!0-9]*) refuse "\"$pick\" is not one of the numbers shown. Nothing was changed." ;;
    esac
    if [ "$pick" -lt 1 ] || [ "$pick" -gt "$n" ]; then
        refuse "\"$pick\" is not one of the numbers shown. Nothing was changed."
    fi
    TP="`sed -n "${pick}p" "$LIST"`"
    ver="`os_version_of "$TP"`"
    is_109 "$ver" || refuse "That disk is no longer a Mavericks system. Nothing was changed."
fi
if [ -z "$TP" ]; then SHOWTP="/"; else SHOWTP="$TP"; fi
# A disk name with | * ? [ ] or a line break in it could make this tool
# mix up paths, so such a disk is refused rather than risk the wrong files.
case "$TP" in
    *"|"*|*"*"*|*"?"*|*"["*|*"]"*|*"$TAB"*|*"$NL"*)
        refuse "The name of the disk \"$SHOWTP\" has one of the signs | * ? [ ] or a line break in it. This tool will not work on such a disk, to be safe. Rename the disk in Disk Utility (letters, digits and spaces only) and run this again. Nothing was changed." ;;
esac
echo "Chosen system: $SHOWTP"
echo ""

# ---------------------------------------------------------------- step 2
echo "Step 2 of 4: Looking for OS X Server and what it installed"
echo "-----------------------------------------------------------------"

add_item() {
    # $1 = full path, $2 = description. Only items that exist are listed.
    p="$1"
    if [ -e "$p" ] || [ -L "$p" ]; then
        case "$p" in
            "$TP"/*) ;;
            *) return 0 ;;
        esac
        case "$p" in
            *"/../"*|*"/..") return 0 ;;
            *"$TAB"*|*"$NL"*) say "   (skipped an item with a tab or line break in its name: $p)"; return 0 ;;
        esac
        if cut -f1 "$ITEMS" | grep -F -x -q "$p"; then return 0; fi
        echo "$p$TAB$2" >> "$ITEMS"
    fi
}
is_os_job() {
    # True when OS X itself ships a start-up job of this name on the target.
    [ -f "$TP/System/Library/LaunchDaemons/$1.plist" ] || [ -f "$TP/System/Library/LaunchAgents/$1.plist" ]
}
add_label() {
    l="$1"
    [ -n "$l" ] || return 0
    if is_os_job "$l"; then
        grep -F -x -q "$l" "$OSJOBS" 2>/dev/null || echo "$l" >> "$OSJOBS"
        return 0
    fi
    grep -F -x -q "$l" "$LABELS" 2>/dev/null || echo "$l" >> "$LABELS"
}

# 1. The Server app itself (any app in Applications that carries a ServerRoot).
for app in "$TP"/Applications/*.app; do
    [ -d "$app/Contents/ServerRoot" ] || continue
    add_item "$app" "the Server app"
    for jd in "$app/Contents/ServerRoot/System/Library/LaunchDaemons" "$app/Contents/ServerRoot/System/Library/LaunchAgents"; do
        for pl in "$jd"/*.plist; do
            [ -f "$pl" ] || continue
            b="`basename "$pl" .plist`"
            add_label "$b"
        done
    done
done

# 2. Server's data and settings folder (Apple: "Remove OS X Server").
add_item "$TP/Library/Server" "Server data and settings folder"

# 3. Server's preference files (Apple: "Remove OS X Server").
add_item "$TP/Library/Preferences/com.apple.serverd.plist" "Server preference file"
add_item "$TP/Library/Preferences/com.apple.servermgrd.plist" "Server preference file"
for f in "$TP"/Library/Preferences/com.apple.servermgr_*.plist; do
    add_item "$f" "Server preference file"
done

# 4. Server admin state and the "setup done" marker (Eclectic Light).
add_item "$TP/private/var/servermgrd" "Server admin state folder"
add_item "$TP/private/var/db/.ServerSetupDone" "\"Server is set up\" marker"

# 5. Install receipts.
for f in "$TP"/private/var/db/receipts/com.apple.pkg.Server*; do
    add_item "$f" "install receipt"
done

# 6. Start-up jobs outside the app that run something inside Server.app.
for jd in "$TP/Library/LaunchDaemons" "$TP/Library/LaunchAgents"; do
    for pl in "$jd"/*.plist; do
        [ -f "$pl" ] || continue
        if grep -F -q "/Server.app/" "$pl" 2>/dev/null; then
            add_item "$pl" "start-up job that runs Server"
            add_label "`basename "$pl" .plist`"
        fi
    done
done

# 7. Command search paths that point into Server.app.
for pd in "$TP/private/etc/paths.d" "$TP/private/etc/manpaths.d"; do
    for f in "$pd"/*; do
        [ -f "$f" ] || continue
        if grep -F -q "/Server.app/" "$f" 2>/dev/null; then
            add_item "$f" "command search path for Server"
        fi
    done
done

# 8. Server job switches inside the launchd overrides list (edited, not moved).
OVR="$TP/private/var/db/launchd.db/com.apple.launchd/overrides.plist"
PB="/usr/libexec/PlistBuddy"
OVRKEYS="$TMPDIR_RS/ovrkeys"
: > "$OVRKEYS"
ovr_has() {
    if [ -x "$PB" ]; then
        "$PB" -c "Print :$1" "$OVR" >/dev/null 2>&1
    else
        grep -F -q "<key>$1</key>" "$OVR" 2>/dev/null
    fi
}
if [ -f "$OVR" ]; then
    while IFS= read -r l; do
        [ -n "$l" ] || continue
        if ovr_has "$l"; then echo "$l" >> "$OVRKEYS"; fi
    done < "$LABELS"
fi
OVRNOTE=0
if [ "`id -u`" != "0" ] && [ -d "$TP/private/var/db/launchd.db" ] && [ ! -r "$OVR" ]; then
    OVRNOTE=1
fi

COUNT=`grep -c . "$ITEMS"`
OCOUNT=`grep -c . "$OVRKEYS"`
if [ "$OVRNOTE" = "1" ]; then
    echo "Note: without your password this tool cannot read the start-up switch"
    echo "list of $SHOWTP, so Server entries in it are not shown here. The real"
    echo "run (with the password) may list a few more of them."
    echo ""
fi
if [ "$COUNT" = "0" ] && [ "$OCOUNT" = "0" ]; then
    say "OS X Server was not found on $SHOWTP. Nothing to do."
    say "FINISHED: Nothing was changed."
    exit 0
fi

echo "Found these OS X Server items on $SHOWTP:"
echo ""
while IFS="$TAB" read -r p d; do
    [ -n "$p" ] || continue
    echo "   $p"
    echo "        ($d)"
done < "$ITEMS"
if [ "$OCOUNT" != "0" ]; then
    echo "   $OVR"
    echo "        (start-up switch list: these Server entries will be taken out;"
    echo "         the whole file is copied to the backup first)"
    while IFS= read -r k; do echo "          - $k"; done < "$OVRKEYS"
fi
echo ""
if grep -q . "$OSJOBS"; then
    echo "Left alone because OS X itself has start-up jobs with the same name"
    echo "(your own on/off setting for them is kept):"
    while IFS= read -r k; do echo "          - $k"; done < "$OSJOBS"
    echo ""
fi
echo "Left alone on purpose:"
echo " - the service accounts Server made (their names start with \"_\", for"
echo "   example _devicemgr, _xcsbuildagent, _teamsserver). They are harmless;"
echo "   removing accounts can break other things."
echo " - Open Directory data, if this Mac was made a directory server"
echo "   (/private/var/db/openldap, /private/var/db/krb5kdc,"
echo "   /Library/Preferences/OpenDirectory). OS X itself uses these places."
echo " - service data you moved to another disk with Server's \"Storage\""
echo "   setting. That disk is never touched; delete that folder yourself."
echo " - file sharing (AFP/SMB) settings changed when Server stops its services."
echo "   restore.command does not switch those back; use System Preferences > Sharing."
echo " - your own home folder."
echo ""

if [ "$DRY" = "1" ]; then
    echo "Step 3 of 4: (skipped in a dry run)"
    echo "Step 4 of 4: (skipped in a dry run)"
    echo ""
    echo "FINISHED: Dry run only. Nothing was changed."
    exit 0
fi

STAMP="`date +%Y%m%d-%H%M%S`"
BK="$TP/Library/Application Support/Acer5920G/removed-os-x-server-$STAMP"
echo "Everything above will be MOVED (not deleted) into:"
echo "   $BK"
echo "A restore.command in that folder can put it all back."
echo ""
printf "Type yes and press Return to go ahead (anything else cancels): "
read answer
if [ "$answer" != "yes" ]; then
    echo ""
    echo "FINISHED: Cancelled. Nothing was changed."
    exit 3
fi

# Log from here on.
mkdir -p "$TP/Library/Logs/Acer5920G" || fail "Could not make the log folder."
LOG="$TP/Library/Logs/Acer5920G/remove-os-x-server.log"
{
    echo ""
    echo "=== Remove OS X Server $VERSION_TEXT  `date`  target=$SHOWTP running=$RUNNING test=$TESTMODE"
    cat "$ITEMS"
    sed 's/^/override key: /' "$OVRKEYS"
} >> "$LOG" 2>/dev/null

# ---------------------------------------------------------------- step 3
echo ""
say "Step 3 of 4: Stopping OS X Server"
say "-----------------------------------------------------------------"
if [ "$RUNNING" = "1" ]; then
    SA=""
    while IFS="$TAB" read -r p d; do
        if [ -x "$p/Contents/ServerRoot/usr/sbin/serveradmin" ]; then
            SA="$p/Contents/ServerRoot/usr/sbin/serveradmin"
        fi
    done < "$ITEMS"
    if [ -n "$SA" ]; then
        if [ "$TESTMODE" = "1" ]; then
            say "   (test) would ask serveradmin to stop every service"
        else
            say "   Asking Server to stop its services..."
            for svc in `"$SA" list 2>/dev/null`; do
                "$SA" stop "$svc" >/dev/null 2>&1
            done
        fi
    fi
    # Unload Server's start-up jobs (inside the app and outside it).
    JOBS="$TMPDIR_RS/jobs"
    : > "$JOBS"
    while IFS="$TAB" read -r p d; do
        for jd in "$p/Contents/ServerRoot/System/Library/LaunchDaemons" "$p/Contents/ServerRoot/System/Library/LaunchAgents"; do
            for pl in "$jd"/*.plist; do
                [ -f "$pl" ] || continue
                is_os_job "`basename "$pl" .plist`" && continue   # an OS X job: leave it running
                echo "$pl" >> "$JOBS"
            done
        done
        case "$p" in *.plist) case "$d" in "start-up job"*) echo "$p" >> "$JOBS" ;; esac ;; esac
    done < "$ITEMS"
    while IFS= read -r pl; do
        [ -n "$pl" ] || continue
        if [ "$TESTMODE" = "1" ]; then
            say "   (test) would stop `basename "$pl" .plist`"
        else
            launchctl unload "$pl" >/dev/null 2>&1
            launchctl remove "`basename "$pl" .plist`" >/dev/null 2>&1
            say "   stopped `basename "$pl" .plist`"
        fi
    done < "$JOBS"
else
    say "   The Mavericks system is not running right now, so nothing needs stopping."
fi

# ---------------------------------------------------------------- step 4
echo ""
say "Step 4 of 4: Moving OS X Server out of the way"
say "-----------------------------------------------------------------"
mkdir -p "$BK" || fail "Could not make the backup folder $BK"
MAN="$BK/moved-items.txt"
: > "$MAN"
ERRS=0
TPLEN=`expr "x$TP" : '.*' - 1`
while IFS="$TAB" read -r p d; do
    [ -n "$p" ] || continue
    # Check again that the item is on the chosen disk, then cut the disk part
    # off by length (no pattern matching, so odd names cannot fool it).
    case "$p" in
        "$TP"/*) ;;
        *) ERRS=`expr $ERRS + 1`; say "   skipped $p (not on $SHOWTP)"; continue ;;
    esac
    rel=`printf '%s\n' "$p" | awk -v n="$TPLEN" '{ print substr($0, n + 1) }'`
    if [ "$TP$rel" != "$p" ]; then
        ERRS=`expr $ERRS + 1`; say "   skipped $p (could not work out its place)"; continue
    fi
    case "$rel" in
        /?*) ;;
        *) ERRS=`expr $ERRS + 1`; say "   skipped $p (could not work out its place)"; continue ;;
    esac
    # pass H (10 Dec, 10.9.5): Server's own stop in step 3 deletes /private/var/db/.ServerSetupDone, so the item listed in
    # step 1 was gone by now and mv reported "No such file or directory" (the backup folder was there). Gone is done.
    if [ ! -e "$p" ] && [ ! -L "$p" ]; then
        say "   $rel was already gone (OS X Server removed it when it stopped)"; continue
    fi
    dest="$BK$rel"
    mkdir -p "`dirname "$dest"`" || { ERRS=`expr $ERRS + 1`; say "   could not make folder for $rel"; continue; }
    if mv "$p" "$dest" 2>>"$LOG"; then
        echo "$rel" >> "$MAN"
        say "   moved $rel"
    else
        ERRS=`expr $ERRS + 1`
        say "   could NOT move $rel"
    fi
done < "$ITEMS"

if [ "$OCOUNT" != "0" ]; then
    relo="/private/var/db/launchd.db/com.apple.launchd/overrides.plist"   # OVR is "$TP" + this
    mkdir -p "`dirname "$BK$relo"`"
    if cp -p "$OVR" "$BK$relo"; then
        echo "$relo" > "$BK/overrides-copied.txt"
        while IFS= read -r k; do
            if [ -x "$PB" ]; then
                "$PB" -c "Delete :$k" "$OVR" >/dev/null 2>&1
            else
                # Plain-XML fallback (test systems without PlistBuddy).
                awk -v key="<key>$k</key>" '
                    skip==0 && index($0, key) { skip=1; depth=0; next }
                    skip==1 && depth==0 && $0 ~ /<dict\/>/ { skip=0; next }
                    skip==1 { if ($0 ~ /<dict>/) depth++
                              if ($0 ~ /<\/dict>/) { depth--; if (depth==0) skip=0 }
                              next }
                    { print }' "$OVR" > "$OVR.new"
                if grep -q '</plist>' "$OVR.new" 2>/dev/null; then
                    cat "$OVR.new" > "$OVR"
                else
                    say "   (kept the start-up switch list as it was: could not edit it safely)"
                fi
                rm -f "$OVR.new"
            fi
            if ovr_has "$k"; then
                ERRS=`expr $ERRS + 1`; say "   could NOT take $k out of the start-up switch list"
            else
                say "   took $k out of the start-up switch list"
            fi
        done < "$OVRKEYS"
    else
        ERRS=`expr $ERRS + 1`
        say "   could not copy the start-up switch list, so it was left as it was"
    fi
fi

# restore.command
RC="$BK/restore.command"
cat > "$RC" <<'EOF'
#!/bin/bash
# Puts back everything "Remove OS X Server.command" moved into this folder.
# Exit codes: 0 done, 1 error, 3 cancelled.
HERE=$(cd "$(dirname "$0")" && pwd)
case "$HERE" in
    */Library/"Application Support"/Acer5920G/removed-os-x-server-*) ;;
    *) echo "ERROR: This restore.command is not in its backup folder."; exit 1 ;;
esac
TP="${HERE%/Library/Application Support/Acer5920G/removed-os-x-server-*}"
if [ -z "$REMOVE_SERVER_TEST_ROOT" ] && [ "`id -u`" != "0" ]; then
    echo "Type your Mac password when asked (it is not stored anywhere)."
    exec sudo /bin/bash "$0" "$@"
    echo "ERROR: Could not get permission."; exit 1
fi
if [ -z "$TP" ]; then SHOW="/"; else SHOW="$TP"; fi
echo ""
echo "Restore OS X Server"
echo "-------------------"
echo "This puts OS X Server back on $SHOW from:"
echo "   $HERE"
printf "Type yes and press Return to go ahead: "
read answer
if [ "$answer" != "yes" ]; then echo "FINISHED: Cancelled. Nothing was changed."; exit 3; fi
LOG="$TP/Library/Logs/Acer5920G/remove-os-x-server.log"
mkdir -p "$TP/Library/Logs/Acer5920G" 2>/dev/null
echo "=== Restore from $HERE  `date`" >> "$LOG" 2>/dev/null
ERRS=0
while IFS= read -r rel; do
    [ -n "$rel" ] || continue
    if [ -e "$TP$rel" ] || [ -L "$TP$rel" ]; then
        echo "   skipped $rel (something is already there)"; ERRS=`expr $ERRS + 1`; continue
    fi
    mkdir -p "`dirname "$TP$rel"`"
    if mv "$HERE$rel" "$TP$rel"; then echo "   put back $rel"; echo "put back $rel" >> "$LOG"
    else echo "   could NOT put back $rel"; ERRS=`expr $ERRS + 1`; fi
done < "$HERE/moved-items.txt"
if [ -f "$HERE/overrides-copied.txt" ]; then
    rel="`cat "$HERE/overrides-copied.txt"`"
    if cp -p "$HERE$rel" "$TP$rel"; then echo "   put back $rel"; echo "put back $rel" >> "$LOG"
    else echo "   could NOT put back $rel"; ERRS=`expr $ERRS + 1`; fi
fi
echo ""
if [ "$ERRS" != "0" ]; then
    echo "ERROR: $ERRS item(s) could not be put back. See the lines above."
    exit 1
fi
echo "FINISHED: OS X Server is back. Restart This Laptop to start it again."
exit 0
EOF
chmod 755 "$RC" || ERRS=`expr $ERRS + 1`
say "   wrote restore.command"

KB=`du -sk "$BK" 2>/dev/null | awk '{print $1}'`
[ -n "$KB" ] || KB=0
MB=`expr $KB / 1024`
say ""
say "OS X Server items moved: $MB MB, now in the backup folder:"
say "   $BK"
say "That space comes back once you delete the backup folder (do that after"
say "you have checked that This Laptop sleeps on its own again)."
say "To undo everything, open restore.command in that folder."
say "Log: $LOG"
say ""
if [ "$ERRS" != "0" ]; then
    say "ERROR: $ERRS item(s) could not be handled. See the lines above and the log."
    exit 1
fi
if [ "$RUNNING" = "1" ]; then
    say "FINISHED: OS X Server is removed. Please restart This Laptop now."
else
    say "FINISHED: OS X Server is removed from $SHOWTP. Start This Laptop from Mavericks to use it."
fi
exit 0
