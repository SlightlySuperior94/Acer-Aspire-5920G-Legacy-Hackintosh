#!/bin/bash
# Unlock Tiger Install Disc.command  -  Acer 5920G Extras
#
# Makes a Mac OS X 10.4 Tiger install disc image (.iso .cdr .dmg .toast) install on any Mac model / SMBIOS.
# Grey Tiger discs (the ones that came with a Mac, e.g. the MacBookPro3,1 10.4.10 disc) refuse every other model:
# "Mac OS X cannot be installed on this computer". The check is the JavaScript function hwbeModelCheck() in
#   System/Installation/Packages/OSInstall.mpkg/Contents/OSInstall.dist
# (it compares sysctl hw.model with the disc's hwbeSupportedMachines list). This script makes that function answer
# "yes" by putting one statement at its start:   return true; /*5920G any Mac*/
# Nothing else in the image's files changes.
#
# Drag the image onto the Terminal window when asked (or pass it as the first argument). The image is replaced IN
# PLACE, but the original file is never written to: the work is done on a hidden copy beside it (made writable with
# hdiutil convert), every edited file is verified byte-exact, the copy is packed back into the original's format
# (.iso / raw images come back as a raw DVD master image, the .cdr kind), hdiutil verify checks compressed ones, the
# result is opened once more to see the change, and only then does one rename put it in place of the original.
# Any failure or Ctrl-C before that leaves the original exactly as it was and removes the copies.
# Free space needed beside the image: about twice its size.
# Hybrid ISO9660/HFS images: the Mac (HFS) side is what the installer and OpenCore read; the ISO9660 side of the
# result is not kept in step with the edit, so do not use the result in a PC's CD-ROM reader.
# A copy of each OSInstall.dist as it was goes to ~/Library/Application Support/Acer5920G/tiger-disc-unlock/.
# Run it again on a fixed image to undo the fix (it takes exactly that statement out again, the same safe way).
#
# Options: --check (only report; change nothing)
# Exit codes: 0 done / nothing to do, 1 error, 2 not a Mac OS X install image, 3 cancelled.
# Written for bash 2.05 (Mac OS X 10.4) and later; uses hdiutil, perl, sed, stat and cmp, which every Mac OS X has.

MARKLEN=32                                         # length of " return true; /*5920G any Mac*/ "
CHECK=0
[ "$1" = --check ] && { CHECK=1; shift; }
BK="$HOME/Library/Application Support/Acer5920G/tiger-disc-unlock"
MP=""; DEV=""; WORK=""; NEW=""; ERRF=""

die()  { echo; echo "STOPPED: $*"; cleanup; echo "Your image was not changed."; exit "${EXITCODE:-1}"; }
cleanup() {
    if [ -n "$DEV" ]; then hdiutil detach "$DEV" -quiet >/dev/null 2>&1 || hdiutil detach "$DEV" -force -quiet >/dev/null 2>&1; fi
    DEV=""
    # an attach interrupted inside $(...) never set DEV: detach whatever hdiutil still has open from our copies
    if [ -n "$WORK$NEW" ]; then
        for d in $(hdiutil info 2>/dev/null | awk -v a="$WORK" -v b="$NEW" '
                /^image-path/ { sub(/^image-path[ \t]*:[ \t]*/, ""); p = $0; done = 0; next }
                /^\/dev\/disk/ && !done && p != "" && (p == a || p == b) { print $1; done = 1 }'); do
            hdiutil detach "$d" -quiet >/dev/null 2>&1 || hdiutil detach "$d" -force -quiet >/dev/null 2>&1
        done
    fi
    [ -n "$ERRF" ] && rm -f "$ERRF"; ERRF=""
    [ -n "$WORK" ] && rm -f "$WORK"; WORK=""
    [ -n "$NEW" ] && rm -f "$NEW"; NEW=""
}
trap 'echo; echo "Cancelled. Your image was not changed."; cleanup; exit 3' INT TERM HUP

echo "Unlock Tiger Install Disc: lets a Mac OS X 10.4 install disc image install on any Mac model."
echo

# ---------------------------------------------------------------- the image
IMG=$1
if [ -z "$IMG" ]; then
    echo "Drag the Tiger install disc image (.iso, .cdr, .dmg or .toast) onto this window, then press Return:"
    read -r IMG
    # Terminal pastes a dropped file with backslash escapes, or in quotes, and often with a trailing space
    IMG=$(printf '%s' "$IMG" | sed -e 's/[[:space:]]*$//' -e 's/^[[:space:]]*//' -e "s/^'\(.*\)'\$/\1/" -e 's/^"\(.*\)"$/\1/' -e 's/\\\(.\)/\1/g')
fi
[ -n "$IMG" ] || { echo "No image given."; exit 3; }
case $IMG in /*) ;; *) IMG="$(pwd)/$IMG" ;; esac
case ${IMG##*/} in .*.icloud) die "That is an iCloud placeholder, not the image. Open its folder in the Finder and let it download first (or right-click > Download Now), then drop it again." ;; esac
n=0
while [ -L "$IMG" ]; do              # a symbolic link: work on (and replace) the real file
    l=$(stat -f %Y "$IMG" 2>/dev/null); [ -n "$l" ] || break
    case $l in /*) IMG=$l ;; *) IMG="$(dirname "$IMG")/$l" ;; esac
    n=$((n + 1)); [ $n -gt 20 ] && die "Too many links in the path."
done
case $IMG in *.sparsebundle|*.sparsebundle/) [ -d "$IMG" ] && die "Sparse bundles are folders; make a .dmg or .cdr of the disc first." ;; esac
[ -f "$IMG" ] || die "There is no file at: $IMG"
dir=$(cd -P "$(dirname "$IMG")" && pwd -P) || die "Cannot open the folder of $IMG"
IMG="$dir/$(basename "$IMG")"

# iCloud Drive (macOS 10.15+): a file that is only in iCloud is "dataless": download just this one file first
if ls -lO "$IMG" 2>/dev/null | grep -q dataless; then
    command -v brctl >/dev/null 2>&1 || die "The image is still in iCloud. Download it in the Finder first."
    echo "The image is only in iCloud: downloading this one file (it can take a while)…"
    brctl download "$IMG" >/dev/null 2>&1
    n=0
    while ls -lO "$IMG" 2>/dev/null | grep -q dataless; do
        n=$((n + 1)); [ $n -gt 1800 ] && die "The download did not finish in 30 minutes. Download it in the Finder, then try again."
        sleep 1
    done
    echo "Downloaded."
fi
if [ $CHECK = 0 ]; then
    ls -lO "$IMG" 2>/dev/null | awk '{ print $5 }' | grep -q uchg && die "The image is locked (Finder > Get Info > Locked). Unlock it, then try again."
    [ -w "$IMG" ] || die "The image is read-only for you (its permissions). Fix that in Finder > Get Info, then try again."
    [ -w "$dir" ] || die "The folder holding the image is not writable for you, so the fixed image cannot be put in its place."
fi

FMT=$(hdiutil imageinfo "$IMG" 2>/dev/null | sed -n 's/^Format: *//p' | head -1)
[ -n "$FMT" ] || die "hdiutil cannot read this file as a disk image: $IMG"
case $FMT in
    RAW*|UDTO) OUTFMT=UDTO; EXT=cdr ;;          # hdiutil writes raw images as UDTO
    UDSP|SPRS) OUTFMT=UDSP; EXT=sparseimage ;;   # imageinfo calls a sparse image SPRS
    UDSB)      die "Sparse bundles are folders; make a .dmg or .cdr of the disc first." ;;
    *)         OUTFMT=$FMT; EXT=dmg ;;
esac
echo "Image: $IMG"
echo "Format: $FMT"

attach() {   # attach $1 (read-only with --check), set DEV and MP to the volume that holds OSInstall.mpkg
    local out line m rc err
    ERRF=$(mktemp /tmp/unlock-tiger.XXXXXX) || return 1          # instmp2: not a fixed name
    err=$ERRF
    # stdout only: newer hdiutil writes warnings (e.g. "-nobrowse is deprecated", macOS 26) to stderr, shown on failure
    if [ $CHECK = 1 ]; then out=$(hdiutil attach "$1" -readonly -nobrowse -noverify -noautoopen -mountrandom /tmp 2>"$err")
    else out=$(hdiutil attach "$1" -nobrowse -noverify -noautoopen -mountrandom /tmp 2>"$err"); fi
    rc=$?
    [ $rc = 0 ] || { cat "$err"; echo "$out"; rm -f "$err"; return 1; }
    rm -f "$err"
    DEV=$(printf '%s\n' "$out" | sed -e '/^\/dev\//!d' -e 's/[[:space:]].*//' -e q)
    [ -n "$DEV" ] || { echo "$out"; return 1; }
    MP=""
    while IFS= read -r line; do
        m=$(printf '%s' "$line" | awk -F '\t' '{ print $NF }' | sed 's/[[:space:]]*$//')
        case $m in /*) [ -d "$m/System/Installation/Packages/OSInstall.mpkg" ] && { MP=$m; break; } ;; esac
    done <<EOF
$out
EOF
    return 0
}
detach() { [ -n "$DEV" ] && { hdiutil detach "$DEV" -quiet >/dev/null 2>&1 || hdiutil detach "$DEV" -force -quiet >/dev/null 2>&1; }; DEV=""; }

# ---------------------------------------------------------------- the edit
DISTS=()
find_dists() {   # every .dist under the installer's Packages folder that has hwbeModelCheck (OSInstall.dist first)
    local f
    DISTS=()
    while IFS= read -r f; do
        [ -n "$f" ] && grep -q 'function[[:space:]]*hwbeModelCheck' "$f" 2>/dev/null && DISTS[${#DISTS[@]}]=$f
    done <<EOF
$(find "$MP/System/Installation/Packages" -maxdepth 3 -name '*.dist' -type f 2>/dev/null | sort)
EOF
}
state() {        # state file -> locked | unlocked
    if grep -q '/\*5920G any Mac\*/' "$1"; then echo unlocked; else echo locked; fi
}
fsize() { stat -f %z "$1" 2>/dev/null; }

run_fix() {      # $1 = unlock | lock; on the mounted working copy only. Every result is verified before it replaces a file.
    local f t new sz nsz k stamp d bkf
    stamp=$(date +%Y%m%d-%H%M%S)
    d="$BK/$(basename "$IMG")-$stamp-$1"
    t=$([ "$1" = unlock ] && echo unlocked || echo locked)
    for f in "${DISTS[@]}"; do
        [ "$(state "$f")" = "$t" ] && continue                      # already so
        bkf="$d/$(echo "${f#$MP/}" | tr / _)"
        { mkdir -p "$d" && cp -p "$f" "$bkf" && cmp -s "$f" "$bkf"; } || die "Could not save a copy of ${f#$MP/} in $d. Free some space in your home folder, then try again."
        new="$f.unlock-new"
        sz=$(fsize "$f")
        if [ "$1" = unlock ]; then
            # the first "{" after "function hwbeModelCheck(...)" gets the statement
            perl -0pe 's/(function\s*hwbeModelCheck\s*\([^)]*\)\s*\{)/$1 return true; \/*5920G any Mac*\/ /' "$f" > "$new" \
                || { rm -f "$new"; die "Could not write ${f#$MP/} (the working copy may be full)."; }
            nsz=$((sz + MARKLEN))
        else
            k=$(grep -o '/\*5920G any Mac\*/' "$f" | wc -l | tr -cd 0-9)
            perl -0pe 's/ return true; \/\*5920G any Mac\*\/ //g' "$f" > "$new" || { rm -f "$new"; die "Could not write ${f#$MP/} (the working copy may be full)."; }
            nsz=$((sz - MARKLEN * k))
        fi
        # proof: exact size, and taking the statement out again gives the saved original byte for byte (unlock), or
        # the saved file with every statement taken out is byte for byte the new one (undo)
        [ "$(fsize "$new")" = "$nsz" ] || { rm -f "$new"; die "${f#$MP/}: the edited file has the wrong size ($(fsize "$new") bytes, expected $nsz). The working copy may be full."; }
        if [ "$1" = unlock ]; then
            { [ "$(grep -c '/\*5920G any Mac\*/' "$new")" = 1 ] && perl -0pe 's/ return true; \/\*5920G any Mac\*\/ //' "$new" | cmp -s - "$bkf"; } \
                || { rm -f "$new"; die "${f#$MP/}: the edited file is not exactly the original plus the one statement."; }
        else
            { perl -0pe 's/ return true; \/\*5920G any Mac\*\/ //g' "$bkf" | cmp -s - "$new" && ! grep -q '/\*5920G any Mac\*/' "$new"; } \
                || { rm -f "$new"; die "${f#$MP/}: the restored file is not exactly the file without the statement."; }
        fi
        mv -f "$new" "$f" || { rm -f "$new"; die "Could not put the edited ${f#$MP/} in place in the working copy."; }
        { [ "$(fsize "$f")" = "$nsz" ] && [ "$(state "$f")" = "$t" ]; } || die "${f#$MP/} did not keep the change in the working copy."
        echo "  $([ "$1" = unlock ] && echo "unlocked" || echo "locked again"): ${f#$MP/}"
        echo "    (the file as it was: $bkf)"
    done
    sync
    return 0
}

check_mounted() {   # report and choose: sets ACTION (unlock / lock / none)
    local f s=""
    [ -n "$MP" ] || { EXITCODE=2; die "This image has no System/Installation/Packages/OSInstall.mpkg: it is not a Mac OS X install disc."; }
    [ -f "$MP/System/Library/CoreServices/SystemVersion.plist" ] && \
        echo "Disc: $(defaults read "$MP/System/Library/CoreServices/SystemVersion" ProductName 2>/dev/null) $(defaults read "$MP/System/Library/CoreServices/SystemVersion" ProductVersion 2>/dev/null) ($(defaults read "$MP/System/Library/CoreServices/SystemVersion" ProductBuildVersion 2>/dev/null))"
    find_dists
    if [ ${#DISTS[@]} = 0 ]; then
        echo "This disc has no model check (no hwbeModelCheck in its installer): it installs on any Mac already."
        ACTION=none; return 0
    fi
    for f in "${DISTS[@]}"; do
        s="$s $(state "$f")"
        echo "  ${f#$MP/}: $(state "$f")"
        sed -n 's/.*hwbeSupportedMachines[[:space:]]*=[[:space:]]*\[\(.*\)\].*/    models it allows: \1/p' "$f" | head -1
    done
    # other model checks this script does not touch (InstallationCheck scripts that read hw.model): report them
    find "$MP/System/Installation/Packages" -maxdepth 4 -name InstallationCheck -type f 2>/dev/null | while IFS= read -r f; do
        grep -q 'hw.model' "$f" 2>/dev/null && echo "  Note: ${f#$MP/} also reads the Mac model (left as it is)."
    done
    case "$s " in
        *" locked "*) ACTION=unlock ;;           # any file still locked (mixed too): unlock the rest
        *)            ACTION=lock ;;             # every file already unlocked: offer the undo
    esac
    return 0
}

# ---------------------------------------------------------------- check only (read-only, the image itself)
if [ $CHECK = 1 ]; then
    attach "$IMG" || die "The image did not open."
    check_mounted; cleanup
    echo; echo "Check only: nothing was changed."; exit 0
fi

# ---------------------------------------------------------------- look first (read-only), then work on a copy
CHECK=1; attach "$IMG" || { CHECK=0; die "The image did not open (it may be open elsewhere: eject it in the Finder, then try again)."; }
CHECK=0; check_mounted; detach
[ "$ACTION" = none ] && exit 0
if [ "$ACTION" = lock ]; then
    printf 'This image is already unlocked. Undo the fix (put the model check back)? Type yes to undo: '; read -r a
    [ "$a" = yes ] || { echo "Nothing changed."; exit 0; }
fi

own=$(( $(fsize "$IMG") / 1024 ))
need=$(hdiutil imageinfo "$IMG" 2>/dev/null | sed -n 's/^ *Total Bytes: *//p' | head -1 | tr -cd 0-9)
need=$(( ${need:-0} / 1024 ))
[ "$need" -gt 0 ] || need=$(( own * 3 ))
have=$(df -k "$dir" | awk 'NR == 2 { print $4 }')
[ "${have:-0}" -gt $(( need + own + 102400 )) ] || die "Not enough free space beside the image: about $(( (need + own) / 1024 + 100 )) MB is needed for the working copies, $(( ${have:-0} / 1024 )) MB is free. Free some space on that disk, then try again."
mode=$(stat -f %Lp "$IMG")

WORK="$dir/.unlock-tiger-$$.dmg"
echo "Making a writable working copy beside the image (a few minutes)…"
hdiutil convert "$IMG" -format UDRW -o "$WORK" -quiet || die "hdiutil could not make the working copy."
attach "$WORK" || die "The working copy did not open."
check_mounted >/dev/null
free=$(df -k "$MP" | awk 'NR == 2 { print $4 }')
if [ "${free:-0}" -lt 256 ]; then        # a mastered disc is often full: grow the copy by 8 MB first
    echo "The disc's volume is full: making the working copy 8 MB larger…"
    detach
    cur=$(hdiutil resize -limits "$WORK" 2>/dev/null | awk 'NF >= 3 { print $2; exit }' | tr -cd 0-9)
    { [ -n "$cur" ] && hdiutil resize -sectors $(( cur + 16384 )) "$WORK" >/dev/null 2>&1; } || die "The disc's volume is full and the working copy could not be made larger."
    attach "$WORK" || die "The working copy did not open after growing it."
    check_mounted >/dev/null
    free=$(df -k "$MP" | awk 'NR == 2 { print $4 }')
    [ "${free:-0}" -ge 256 ] || die "The disc's volume is still full (${free:-0} KB free)."
fi
run_fix "$ACTION"
detach
NEW="$dir/.unlock-tiger-$$-new.$EXT"
echo "Packing it back into $OUTFMT (a few minutes)…"
hdiutil convert "$WORK" -format "$OUTFMT" -o "$NEW" -quiet || die "hdiutil could not pack the fixed image."
[ -f "$NEW" ] || die "hdiutil did not write the fixed image."
case $OUTFMT in UDTO|UDRW|UDSP) ;; *) hdiutil verify "$NEW" -quiet >/dev/null 2>&1 || die "The new image failed hdiutil verify." ;; esac
# last look: the new image opens read-only and holds the change in every file
CHECK=1; attach "$NEW" || { CHECK=0; die "The new image did not open."; }
CHECK=0
want=$([ "$ACTION" = unlock ] && echo unlocked || echo locked)
find_dists
[ ${#DISTS[@]} -gt 0 ] || die "The new image has no installer model check file to look at."
for f in "${DISTS[@]}"; do
    [ "$(state "$f")" = "$want" ] || die "The new image does not hold the change in ${f#$MP/}."
done
detach
chmod "$mode" "$NEW" 2>/dev/null
trap '' INT TERM HUP                      # the swap is one rename: it is not interrupted half way
mv -f "$NEW" "$IMG" || { trap 'cleanup; exit 3' INT TERM HUP; die "Could not put the fixed image in place of $(basename "$IMG")."; }
NEW=""
cleanup
trap - INT TERM HUP
echo; echo "DONE: $IMG is $([ "$ACTION" = unlock ] && echo "unlocked: it installs on any Mac model" || echo "back to its original model check")."
exit 0
