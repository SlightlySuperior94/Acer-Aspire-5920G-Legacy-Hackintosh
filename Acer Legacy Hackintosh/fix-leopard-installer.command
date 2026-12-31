#!/bin/bash
# fix-leopard-installer.command - Mac OS X 10.4 / 10.5 installer stick: turn off the installer's own hardware check.
# On the Acer the Leopard installer starts (System Profiler sees the hardware), then says "Mac OS X cannot be installed
# on this computer" with only OK / Restart. That message comes from OSInstall.mpkg's Distribution script
# (InstallationCheck: a model list on machine-specific discs, CPU frequency, vector unit, RAM). This sets the
# Distribution's <installation-check> to true, the edit the Leopard "unsupported Macs" guides make; the disk check
# (VolumeCheck) stays. The original package is kept as System/Installation/OSInstall-original.mpkg on the stick.
# tigerstick-1: a grey 10.4 disc asks hwbeModelCheck() in OSInstall.dist for the Mac model it came with; that function
# answers yes here, the same edit as "Unlock Tiger Install Disc.command" in Extras makes in a disc image.
# Run it on a Mac with the Leopard installer volume mounted (make-installer-usb.command runs it after writing 10.5):
#   bash fix-leopard-installer.command                  every mounted Leopard installer volume
#   bash fix-leopard-installer.command /Volumes/NAME    that volume only
# Needs xar (in Mac OS X 10.5 and later) and an administrator password. bash 3.2, BSD tools.

say() { echo "$*"; }
FIXED=0; FAILED=0

ver_of() {           # ver_of volume -> ProductVersion of its system ("" if none)
    sed -n '/<key>ProductVersion<\/key>/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' \
        "$1/System/Library/CoreServices/SystemVersion.plist" 2>/dev/null | head -1
}

patch_dist() {       # patch_dist Distribution-file -> 0 patched, 1 nothing to patch / error, 2 already patched
    local d=$1
    grep -q '<installation-check script="true"' "$d" && return 2
    grep -q '<installation-check script=' "$d" || return 1
    sed 's|<installation-check script="[^"]*"|<installation-check script="true"|' "$d" > "$d.new" || return 1
    grep -q '<installation-check script="true"' "$d.new" || return 1
    mv "$d.new" "$d"
    return 0
}

fix_tiger() {        # fix_tiger volume Packages-folder -> 0 done, off already or no check, 1 not done
    local v=$1 d t n=0
    t=$(mktemp -d /tmp/5920g-tig.XXXXXX) || return 1
    find "$2" -maxdepth 3 -name '*.dist' -type f 2>/dev/null > "$t/list"
    while IFS= read -r d <&3; do
        grep -q 'function[[:space:]]*hwbeModelCheck' "$d" || continue
        grep -q '/\*5920G any Mac\*/' "$d" && { n=$((n + 1)); continue; }
        perl -0pe 's/(function\s*hwbeModelCheck\s*\([^)]*\)\s*\{)/$1 return true; \/*5920G any Mac*\/ /' "$d" > "$t/new" &&
            perl -0pe 's/ return true; \/\*5920G any Mac\*\/ //' "$t/new" | cmp -s - "$d" && ! cmp -s "$t/new" "$d" ||
            { rm -rf "$t"; say "   Left unchanged: the model check in $(basename "$d") looks different from the known discs."; return 1; }
        [ -e "$v/System/Installation/OSInstall-original.dist" ] || sudo cp "$d" "$v/System/Installation/OSInstall-original.dist" 2>/dev/null
        sudo cp "$t/new" "$d" && cmp -s "$t/new" "$d" ||
            { rm -rf "$t"; say "   Left unchanged: $d could not be written (is the stick locked or full?). Check the stick and try again."; return 1; }
        n=$((n + 1))
    done 3< "$t/list"
    rm -rf "$t"
    if [ $n = 0 ]; then say "   This disc has no check for the Mac model."; else say "   The installer's check for the Mac model is off."; fi
    return 0
}

fix_volume() {       # fix_volume /Volumes/X
    local v=$1 pk t r ver dist n f
    pk="$v/System/Installation/Packages/OSInstall.mpkg"
    ver=$(ver_of "$v")
    say "Turning off the installer's hardware check on $(basename "$v") (Mac OS X ${ver:-?})…"
    [ -e "$pk" ] || { say "   Left alone: it has no System/Installation/Packages/OSInstall.mpkg, so it is not an installer volume."; return 1; }
    case $ver in
        10.4*) fix_tiger "$v" "${pk%/*}"; return $? ;;
        10.5*) ;;
        *) say "   Left alone: it is not a 10.4 or 10.5 installer."; return 1 ;;
    esac
    if [ -d "$pk" ]; then                 # bundle package: the .dist file is edited in place
        dist=$(find "$pk/Contents" -maxdepth 2 -name '*.dist' 2>/dev/null | head -1)
        [ -n "$dist" ] || { say "   Left unchanged: the OSInstall.mpkg bundle has no .dist file. Write the stick again with USB Installer Maker."; return 1; }
        t=$(mktemp -d /tmp/5920g-leo.XXXXXX) || return 1
        cp "$dist" "$t/Distribution" || { rm -rf "$t"; return 1; }
        patch_dist "$t/Distribution"; r=$?
        if [ $r = 0 ]; then
            sudo cp "$dist" "$v/System/Installation/OSInstall-original.dist" 2>/dev/null
            sudo cp "$t/Distribution" "$dist" || { rm -rf "$t"; say "   Left unchanged: $dist could not be written (is the stick locked or full?). Check the stick and try again."; return 1; }
        fi
        rm -rf "$t"
    else
        command -v xar >/dev/null 2>&1 || { say "   Left unchanged: xar is missing here (it comes with Mac OS X 10.5 and later). Use a system of 10.5 or later."; return 1; }
        t=$(mktemp -d /tmp/5920g-leo.XXXXXX) || return 1
        mkdir "$t/x" "$t/chk" || { rm -rf "$t"; return 1; }
        (cd "$t/x" && xar -x -f "$pk") || { rm -rf "$t"; say "   Left unchanged: xar could not open OSInstall.mpkg, so the stick may be damaged. Write it again with USB Installer Maker."; return 1; }
        [ -f "$t/x/Distribution" ] || { rm -rf "$t"; say "   Left unchanged: OSInstall.mpkg has no Distribution file. Write the stick again with USB Installer Maker."; return 1; }
        patch_dist "$t/x/Distribution"; r=$?
        if [ $r = 0 ]; then
            n=""
            for f in "$t"/x/* "$t"/x/.[!.]*; do [ -e "$f" ] && n="$n ${f##*/}"; done
            # SHA-1 checksums like Leopard's own packages (its xar library knows no SHA-256); plain form for old xar
            (cd "$t/x" && xar -c --toc-cksum=sha1 --file-cksum=sha1 -f "$t/OSInstall.mpkg" $n 2>/dev/null) \
                || (cd "$t/x" && rm -f "$t/OSInstall.mpkg" && xar -c -f "$t/OSInstall.mpkg" $n) \
                || { rm -rf "$t"; say "   Left unchanged: xar could not write the new package (is the disk full?). Free some space and try again."; return 1; }
            (cd "$t/chk" && xar -x -f "$t/OSInstall.mpkg" Distribution) && grep -q '<installation-check script="true"' "$t/chk/Distribution" \
                || { rm -rf "$t"; say "   Left unchanged: the new package did not pass its check. Try again."; return 1; }
            [ -e "$v/System/Installation/OSInstall-original.mpkg" ] || sudo cp "$pk" "$v/System/Installation/OSInstall-original.mpkg" \
                || { rm -rf "$t"; say "   Left unchanged: the original package could not be kept (is the stick full?). Check the stick and try again."; return 1; }
            sudo cp "$t/OSInstall.mpkg" "$pk" || { rm -rf "$t"; say "   OSInstall.mpkg could not be written (is the stick full?); the original is in System/Installation/OSInstall-original.mpkg. Write the stick again with USB Installer Maker."; return 1; }
            cmp -s "$t/OSInstall.mpkg" "$pk" || { rm -rf "$t"; say "   OSInstall.mpkg on the stick does not match what was written, so the stick may be failing. Write it again with USB Installer Maker."; return 1; }
        fi
        rm -rf "$t"
    fi
    case $r in
        0) say "   The installer's hardware check is off (the original is kept as System/Installation/OSInstall-original.*)."; return 0 ;;
        2) say "   The installer's hardware check was off already."; return 0 ;;
        *) say "   Left unchanged: its Distribution has no <installation-check>. Write the stick again with USB Installer Maker."; return 1 ;;
    esac
}

[ "$(uname)" = Darwin ] || { say "Nothing was changed: this needs Mac OS X (it uses its xar and installer tools)."; exit 1; }
VOLS=()
if [ -n "$1" ]; then
    VOLS[0]=$1
else
    for v in /Volumes/*; do
        [ -e "$v/System/Installation/Packages/OSInstall.mpkg" ] || continue
        case $(ver_of "$v") in 10.4*|10.5*) VOLS[${#VOLS[@]}]=$v ;; esac
    done
fi
[ ${#VOLS[@]} -gt 0 ] || { say "Nothing was changed: no Mac OS X 10.4 or 10.5 installer volume is mounted. Plug in the stick so its installer volume mounts, then try again."; exit 1; }
sudo -n true 2>/dev/null || { say "Your administrator password is needed: the installer's files belong to the system."; sudo -v || { say "Stopped. Nothing was changed."; exit 1; }; }
for v in "${VOLS[@]}"; do
    if fix_volume "$v"; then FIXED=$((FIXED + 1)); else FAILED=$((FAILED + 1)); fi
done
[ $FAILED = 0 ] && say "Turned off the hardware check on $FIXED installer volume(s)." || say "Turned off the hardware check on $FIXED installer volume(s); $FAILED could not be changed (see above)."

[ $FAILED = 0 ]
