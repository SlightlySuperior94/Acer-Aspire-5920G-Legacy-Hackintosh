# distro-usb.sh - classic Hackintosh distro images (Kalyway, iATKOS, iDeneb, iPC, XxX, Leo4All, JaS, Niresh /
# Hackintosh Zone, Hazard, Olarila, ...) onto a USB stick, started by the distro's OWN boot loader (Chameleon, Chimera,
# Enoch, PC EFI, boot-132, Clover legacy), not by OpenCore. 10 Dec 2026 (on request).
#
# Sourced by make-installer-usb.command (it needs that script's helpers: say warn die logf run prog menu yesno askpath
# dinfo dbytes attach choose_disk free_stick keep_awake earlier_runs mount_restored no_index this_name kb field, and its
# globals BATCH LISTONLY DRY DEVDIR DARWIN TMPD HERE ATTACHED DISK DISKBYTES). Ships next to it in the package.
# Nothing is compiled or downloaded: every byte written comes from the distro image itself (boot0 / boot1h / boot
# from its own usr/standalone/i386 when its volume boot sector is empty); only when the image carries no MBR code at
# all, the boot0 this Mac (/usr/standalone/i386/boot0) or the package (OpenDuet boot0) has is used: boot0 only reads
# the partition table and starts the active partition's own boot sector, so the distro's loader still does the work.
#
# What the image holds decides the way it is written (checked by its contents, never by its name):
#   volume  one HFS+ installer volume (DVD ISO, hybrid ISO, Disk Utility .dmg, .cdr, a mounted DVD): the stick gets an
#           MBR map (what the BIOS of these laptops and every Chameleon-era boot0 expect) with that volume copied block
#           for block into partition 1 (its own boot sector, /boot, /Extra, kexts, kernel all kept), partition 1 made
#           active, boot0 in the MBR; boot1h / boot only added from the image's own usr/standalone/i386 when the
#           volume itself has none (a DVD that started from El Torito cdboot). Space left over (1 GB +): "Extra Data".
#   disk    a whole-disk image that starts by itself (MBR boot code + partition map: Clover legacy / Chameleon
#           sticks imaged with dd, Olarila / Niresh .raw / .img): copied to the stick block for block, nothing changed.
#   uefi    a whole-disk image with an EFI partition but no BIOS boot code: UEFI PCs only. Refused (these laptops
#           have a BIOS; their OpenDuet comes from OUR EFI, which this mode deliberately does not use).
#   retail  Apple's own installer (no Hackintosh loader, no distro marks): refused here, use "Make an installer stick".
#
# Gating (distro_gate): the release the distro installs x the laptop's CPU (64-bit, SSE4.1 for 10.12+), chipset
# (ICH9M needs 10.5.5+), GPU (driver for that release: GeForce 8/9/GT1xx/GT2xx and Radeon HD 2-4 up to 10.13, GMA X3100
# 10.4.10 - 10.7, GMA 4500MHD none), and the boot path (BIOS only). Verdicts: ok | warn (works, with the listed
# gaps; the user agrees first) | no (the hardware cannot run it; EFI5920G_DISTRO_FORCE=1 overrides) | never (it cannot
# start at all: refused, no override).
#
# Terminal: the "Make a stick from a Hackintosh distro" item of make-installer-usb.command's first menu.
# Window app / scripts (all lines on stdout, one per item):
#   EFI5920G_LIST=distros [EFI5920G_LAPTOP=id|auto]   images found here, each probed by its contents:
#       DIMG|<path>|<label>|<release>|<loader>|<method>|<MB>|<verdict>|<one-line reason>
#   EFI5920G_DISTRO_INFO=<path> [EFI5920G_LAPTOP=id|auto]   one image in full:
#       DINFO|<key>|<value> (label distro volume release kernel loader boot0 boot1 method mb evidence)
#       DGATE|<ok|warn|no|never>|<reason>  (one per reason), then DVERDICT|<verdict>
#   EFI5920G_BATCH=1 EFI5920G_DISTRO_IMG=<path> EFI5920G_BATCH_DISK=diskN EFI5920G_BATCH_CONFIRM=diskN
#       [EFI5920G_BATCH_DISKDESC=..] [EFI5920G_LAPTOP=id|auto] [EFI5920G_DISTRO_ACCEPT=1 for a warn verdict]
#       [EFI5920G_DISTRO_FORCE=1 for a no verdict] [EFI5920G_PROGRESS=file: "P <percent> <step>"]
# Laptop ids are install-efi.command's (EFI5920G_LIST=laptops); auto = the machine this runs on.
# bash 2.05b (10.4) - 5: no +=, no printf -v, no ${x,,}, no =~.

DIS_TOK='kalyway|iatkos|ideneb|leo4all|uphuck|myzar|brazilmac|niresh|hackintosh ?zone|(mavericks|yosemite|capitan|sierra|mojave|catalina|lion|leopard) ?zone|olarila|iportable|hazard|ipc[ _.-]?(osx86|10\.|dvd|final)|xxx[ _.-]?(10\.|dvd|edition|osx)|jas[ _.-]?10\.4|toh[ _.-]?10\.4|osx86'
LOADER_RE='Chameleon[ -]?v?[0-9][0-9.]*(-?RC[0-9]+)?( r[0-9]+)?|Chimera[ -]?v?[0-9][0-9.]*|Enoch[ -]?(r|v)?[0-9]*|Clover[ _-]?(EFI|rev|r|v)?[ _-]?[0-9]+|PC[ _]EFI[ _]?[vV]?[0-9][0-9.]*|RevoBoot|XPC|boot-132|Darwin/x86 boot v[0-9][0-9.]*'

# make-installer-usb.command defines with_timeout after its main menu, which this mode never reaches: the same here
type with_timeout >/dev/null 2>&1 || with_timeout() {   # with_timeout seconds command...: its exit code, 124 when stopped
    local t=$1 p w=0
    shift
    "$@" &
    p=$!
    while kill -0 "$p" 2>/dev/null; do
        [ "$w" -ge "$t" ] && { kill "$p" 2>/dev/null; sleep 1; kill -9 "$p" 2>/dev/null; wait "$p" 2>/dev/null; return 124; }
        sleep 1; w=$((w + 1))
    done
    wait "$p"
}
dlow() { tr 'A-Z' 'a-z'; }
dhex() { dd if="$1" bs=1 skip="$2" count="$3" 2>/dev/null | od -An -tx1 -v | tr -d ' \n'; }   # dhex file offset count
dzero() { [ -z "$(dd if="$1" bs=1 skip="$2" count="$3" 2>/dev/null | od -An -tx1 -v | tr -d ' \n0')" ]; }  # all zero?
dstr() { LC_ALL=C grep -a -o -m1 -E "$2" "$1" 2>/dev/null | head -1; }   # dstr file regex: first match

# ---------------------------------------------------------------- probing one image (no writes, as the user)
dis_reset() {
    D_PATH=""; D_LABEL=""; D_DISTRO=""; D_VOL=""; D_OS=""; D_KERNEL=""; D_LOADER=""; D_BOOT0=""; D_BOOT1=""
    D_STAGE2=""; D_METHOD=unknown; D_SRC=""; D_WHOLE=""; D_SCHEME=""; D_BYTES=0; D_MP=""; D_EVID=""; D_ERR=""
    D_NOTES=""
    rm -f "$TMPD/d.boot0" "$TMPD/d.boot1h" "$TMPD/d.stage2" 2>/dev/null
}
# An image that is already open: hdiutil attach gives its device again. It is read there and stays open (c8, 23 Dec).
dis_seen() { hdiutil info > "$TMPD/d.held" 2>/dev/null || { D_ERR="hdiutil does not list the open images"; return 1; }; }   # before an attach
dis_held() { awk -v d="/dev/${1#/dev/}" '$1 == d { f = 1 } END { exit !f }' "$TMPD/d.held"; }     # dis_held dev: open before it?
dis_attach() {       # dis_attach image -> $TMPD/d.att (dev<TAB>type<TAB>mountpoint), D_WHOLE; 1 = cannot open
    local f=$1 k=""
    case $(echo "$f" | dlow) in *.img|*.raw|*.hfs|*.bin|*.toast) k="-imagekey diskimage-class=CRawDiskImage" ;; esac
    dis_seen || return 1
    hdiutil attach -nobrowse -readonly -noverify -noautoopen -mountrandom "$TMPD" $k "$f" > "$TMPD/d.att.raw" 2>"$TMPD/d.att.err" ||
        hdiutil attach -nobrowse -readonly -noverify -noautoopen -mountrandom "$TMPD" "$f" > "$TMPD/d.att.raw" 2>>"$TMPD/d.att.err" || {
        D_ERR="hdiutil on $(sw_vers -productVersion 2>/dev/null) cannot open it ($(tail -1 "$TMPD/d.att.err" | cut -c1-120)); a newer image format (ULFO / ULMO / APFS) needs a newer Mac to read"
        return 1; }
    awk -F'\t' '{ for (i = 1; i <= 3; i++) { gsub(/^[ \t]+|[ \t]+$/, "", $i); if ($i == "") $i = "-" } sub("^/dev/", "", $1); print $1 "\t" $2 "\t" $3 }' "$TMPD/d.att.raw" > "$TMPD/d.att"
    D_WHOLE=$(awk -F'\t' 'NR == 1 { print $1 }' "$TMPD/d.att")
    [ -n "$D_WHOLE" ] || { D_ERR="hdiutil gave no device"; return 1; }
    dis_held "$D_WHOLE" || { D_ATT=1; ATTACHED="$D_WHOLE $ATTACHED"; }
    return 0
}
dis_detach() { [ -n "$D_WHOLE" ] && [ -n "$D_ATT" ] && hdiutil detach "/dev/$D_WHOLE" -force >/dev/null 2>&1; D_ATT=""; }

dis_vol() {          # dis_vol mountpoint dev: one HFS volume looked at -> D_* (score in D_SCORE: installer 2, loader 2, distro 3)
    local v=$1 dev=$2 s=0 f t pk ver
    D_SCORE=0; D_NOTES=""; D_EVID=""; D_BOOT0=""; D_BOOT1=""
    rm -f "$TMPD/d.boot0" "$TMPD/d.boot1h" "$TMPD/d.stage2" 2>/dev/null
    [ -d "$v" ] || return 1
    ver=""
    f="$v/System/Library/CoreServices/SystemVersion.plist"
    [ -f "$f" ] && ver=$(sed -n '/ProductVersion/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' "$f" | head -1)
    pk=""; for t in "$v/System/Installation/Packages" "$v/Packages"; do [ -d "$t" ] && pk=$t && break; done
    if [ -n "$pk" ]; then s=$((s + 2)); else for t in "$v"/Install*.app "$v"/*.mpkg; do [ -e "$t" ] && { s=$((s + 2)); break; }; done; fi
    # the distro's own marks: volume name, root names, package names, installer texts (small files only)
    {
        basename "$v"; diskutil info "$dev" 2>/dev/null | sed -n 's/^ *Volume Name: *//p'
        ls -1 "$v" 2>/dev/null
        [ -n "$pk" ] && ls -1 "$pk" 2>/dev/null
        [ -d "$v/Extra" ] && ls -1 "$v/Extra" 2>/dev/null
        [ -n "$pk" ] && find "$pk" -maxdepth 5 \( -iname '*.dist' -o -iname 'distribution*' -o -iname 'welcome*' -o -iname 'readme*' \
            -o -iname 'description.plist' -o -iname 'info.plist' \) -size -4096 2>/dev/null | head -60 | while IFS= read -r t; do
            LC_ALL=C grep -a -o -i -E "$DIS_TOK" "$t" 2>/dev/null | head -3; done
        [ -f "$v/Extra/com.apple.Boot.plist" ] && LC_ALL=C grep -a -o -i -E "$DIS_TOK" "$v/Extra/com.apple.Boot.plist" | head -2
    } > "$TMPD/d.marks" 2>/dev/null
    t=$(LC_ALL=C grep -a -o -i -E "$DIS_TOK" "$TMPD/d.marks" | dlow | sort | uniq -c | sort -rn | awk 'NR == 1 { $1 = ""; sub(/^ /, ""); print }')
    case $t in
        kalyway*) D_DISTRO=Kalyway ;;          iatkos*) D_DISTRO=iATKOS ;;      ideneb*) D_DISTRO=iDeneb ;;
        leo4all*) D_DISTRO=Leo4All ;;          uphuck*) D_DISTRO=Uphuck ;;      myzar*) D_DISTRO=Myzar ;;
        brazilmac*) D_DISTRO=BrazilMac ;;      hazard*) D_DISTRO=Hazard ;;      olarila*) D_DISTRO=Olarila ;;
        iportable*) D_DISTRO=iPortable ;;      ipc*) D_DISTRO=iPC ;;            xxx*) D_DISTRO=XxX ;;
        jas*) D_DISTRO=JaS ;;                  toh*) D_DISTRO=ToH ;;            osx86*) D_DISTRO="OSx86 distro" ;;
        niresh*|*zone*) D_DISTRO="Niresh (Hackintosh Zone)" ;;
        *) D_DISTRO="" ;;
    esac
    [ -n "$D_DISTRO" ] && { s=$((s + 3)); D_EVID="marks: $(LC_ALL=C grep -a -o -i -E "$DIS_TOK" "$TMPD/d.marks" | sort -u | head -4 | tr '\n' ',' | sed 's/,$//')"; }
    # its loader: /boot at the root (Chameleon, Chimera, Enoch, PC EFI, Clover legacy, boot-132), else the one its
    # installer puts on the target (usr/standalone/i386/boot); Clover / Chameleon folders as extra evidence
    D_STAGE2=""; D_LOADER=""
    for f in "$v/boot" "$v/usr/standalone/i386/boot" "$v/usr/standalone/i386/boot_v2" "$v/usr/standalone/i386/boot_v1"; do
        [ -f "$f" ] || continue
        t=$(dstr "$f" "$LOADER_RE")
        [ -n "$t" ] || [ "$f" = "$v/boot" ] || [ -n "$D_DISTRO" ] || continue
        D_LOADER=${t:-"BIOS boot loader (unnamed${D_DISTRO:+, from $D_DISTRO})"}
        [ "$f" = "$v/boot" ] || { D_STAGE2=${f#$v/}; cp "$f" "$TMPD/d.stage2" 2>/dev/null; }
        break
    done
    [ -d "$v/EFI/CLOVER" ] && D_NOTES="$D_NOTES Clover folder on the volume;"
    [ -d "$v/Extra" ] && D_NOTES="$D_NOTES /Extra (Chameleon) on the volume;"
    case $D_LOADER in ''|Darwin/x86*) ;; *) s=$((s + 2)) ;; esac
    # Apple's own boot (Darwin/x86) on a disc without any distro mark and no /Extra: a retail DVD
    # boot sector files count only with the 55 AA signature at 510 (boot0 and the BIOS check it)
    for f in boot0 boot0md boot0af boot0ss; do
        t="$v/usr/standalone/i386/$f"
        [ -f "$t" ] && [ "$(dhex "$t" 510 2)" = 55aa ] && { D_BOOT0=usr/standalone/i386/$f; cp "$t" "$TMPD/d.boot0"; break; }
    done
    for f in boot1h boot1h2; do
        t="$v/usr/standalone/i386/$f"
        [ -f "$t" ] && [ "$(dhex "$t" 510 2)" = 55aa ] && [ "$(wc -c < "$t")" -le 1024 ] && { D_BOOT1=usr/standalone/i386/$f; cp "$t" "$TMPD/d.boot1h"; break; }
    done
    D_OS=$ver
    D_VOL=$(diskutil info "$dev" 2>/dev/null | sed -n 's/^ *Volume Name: *//p' | head -1); [ -n "$D_VOL" ] || D_VOL=$(basename "$v")
    for f in "$v/mach_kernel" "$v/System/Library/Kernels/kernel"; do
        [ -f "$f" ] && D_KERNEL=$(dstr "$f" 'Darwin Kernel Version [0-9][0-9.]*: [^;]*; root:[^ "]*') && break
    done
    D_SCORE=$s
    return 0
}

dis_nested_os() {    # 10.7+ distros: the release from BaseSystem.dmg or the Install app when the volume has no SystemVersion
    local v=$1 a
    [ -n "$D_OS" ] && return 0
    for a in "$v"/Install*.app; do
        [ -f "$a/Contents/SharedSupport/InstallInfo.plist" ] || continue
        D_OS=$(app_rel "$a" 2>/dev/null); [ -n "$D_OS" ] && return 0
    done
    for a in "$v/BaseSystem.dmg" "$v"/Install*.app/Contents/SharedSupport/BaseSystem.dmg; do
        [ -f "$a" ] || continue
        if dis_seen && hdiutil attach -nobrowse -readonly -noverify -noautoopen -mountrandom "$TMPD" "$a" > "$TMPD/d.bs" 2>/dev/null; then
            a=$(awk -F'\t' '$NF ~ /^\// { m = $NF } END { sub(/[ \t]+$/, "", m); print m }' "$TMPD/d.bs")
            [ -n "$a" ] && D_OS=$(sed -n '/ProductVersion/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' "$a/System/Library/CoreServices/SystemVersion.plist" 2>/dev/null | head -1)
            a=$(awk 'NR == 1 { print $1 }' "$TMPD/d.bs"); dis_held "$a" || hdiutil detach "$a" -force >/dev/null 2>&1
        fi
        [ -n "$D_OS" ] && return 0
    done
    return 0
}

dis_probe() {        # dis_probe path -> D_* ; 0 = looked at (D_METHOD says what it is), 1 = could not be read (D_ERR)
    local p=${1%/} dev mp ty best=-1 bdev="" bmp="" n mbr code sig pt
    dis_reset
    D_PATH=$p
    case $p in *.icloud|*/.*.icloud) D_ERR="it is still in iCloud (only a placeholder here): download it in the Finder first"; return 1 ;; esac
    case $(echo "$p" | dlow) in
        *.zip|*.rar|*.7z|*.xz|*.gz|*.bz2|*.tar|*.tgz) D_ERR="it is an archive: unpack it first (the image inside it is what is used)"; return 1 ;;
    esac
    [ -e "$p" ] || { D_ERR="$p does not exist"; return 1; }
    D_ATT=""
    if [ -d "$p" ]; then             # a mounted DVD / volume
        dev=$(df "$p" 2>/dev/null | awk 'NR == 2 { print $1 }' | sed 's|^/dev/||')
        [ -n "$dev" ] || { D_ERR="no device under $p"; return 1; }
        D_WHOLE=$(echo "$dev" | sed 's/s[0-9]*$//')
        if [ "$dev" = "$D_WHOLE" ]; then printf '%s\t-\t%s\n' "$dev" "$p" > "$TMPD/d.att"
        else
            printf '%s\t%s\t-\n' "$D_WHOLE" "$(diskutil list "$D_WHOLE" 2>/dev/null | awk '$1 == "0:" { print $2; exit }')" > "$TMPD/d.att"
            printf '%s\tApple_HFS\t%s\n' "$dev" "$p" >> "$TMPD/d.att"
        fi
    else
        dis_attach "$p" || return 1
    fi
    D_SCHEME=$(awk -F'\t' 'NR == 1 { print $2 }' "$TMPD/d.att")
    # the best HFS volume: installer + loader + distro marks
    while IFS="$(printf '\t')" read -r dev ty mp; do
        [ "$mp" != - ] && [ -d "$mp" ] || continue
        dis_vol "$mp" "$dev" || continue
        if [ "$D_SCORE" -gt "$best" ]; then
            best=$D_SCORE; bdev=$dev; bmp=$mp
            cp "$TMPD/d.marks" "$TMPD/d.marks.best" 2>/dev/null
        fi
    done < "$TMPD/d.att"
    [ -n "$bdev" ] || { D_ERR="no Mac (HFS+) volume in it"; D_METHOD=unknown; return 0; }
    dis_vol "$bmp" "$bdev"                    # its values again (the last one looked at may have been another)
    dis_nested_os "$bmp"
    D_SRC=$bdev; D_MP=$bmp
    D_BYTES=$(dbytes "$bdev"); [ -n "$D_BYTES" ] || { D_ERR="diskutil gives no size for $bdev"; return 1; }
    # the whole image's own boot code: MBR (boot0 / boot0af / any active-partition loader) + the volume's boot sector
    dd if="$DEVDIR/r$D_WHOLE" of="$TMPD/d.mbr" bs=512 count=1 2>/dev/null || dd if="$DEVDIR/$D_WHOLE" of="$TMPD/d.mbr" bs=512 count=1 2>/dev/null
    dd if="$DEVDIR/r$bdev" of="$TMPD/d.pbr" bs=512 count=2 2>/dev/null || dd if="$DEVDIR/$bdev" of="$TMPD/d.pbr" bs=512 count=2 2>/dev/null
    code=no; sig=""; pt=""
    if [ -s "$TMPD/d.mbr" ]; then
        dzero "$TMPD/d.mbr" 0 440 || code=yes
        sig=$(dhex "$TMPD/d.mbr" 510 2)
        pt=$(dhex "$TMPD/d.mbr" 450 1)                     # partition 1 type (ee = GPT protective)
    fi
    D_PBR=no; [ -s "$TMPD/d.pbr" ] && [ "$(dhex "$TMPD/d.pbr" 510 2)" = 55aa ] && ! dzero "$TMPD/d.pbr" 0 446 && D_PBR=yes
    [ "$D_PBR" = yes ] && D_BOOT1="the volume's own boot sector ($(dstr "$TMPD/d.pbr" 'boot1[a-z0-9]*[:]?|Chameleon|Clover|HFS+ partition error' | tr -d :))"
    [ "$code" = yes ] && D_BOOT0="the image's own MBR ($(dstr "$TMPD/d.mbr" 'boot0[a-z]*|Chameleon|Clover|GPT' | sed 's/^$/unnamed/'))"
    n=$(awk 'END { print NR }' "$TMPD/d.att")
    case $D_SCHEME in
        *GUID*|*FDisk*|*MBR*)
            if [ "$code" = yes ] && [ "$sig" = 55aa ]; then
                D_METHOD=disk; D_SRC=$D_WHOLE; D_BYTES=$(dbytes "$D_WHOLE"); [ -n "$D_BYTES" ] || { D_ERR="diskutil gives no size for $D_WHOLE"; return 1; }
            elif [ -n "$D_LOADER" ]; then
                D_METHOD=volume
            elif grep -q -i -E 'EFI|C12A7328' "$TMPD/d.att"; then
                D_METHOD=uefi
            fi ;;
        *)  [ -n "$D_LOADER" ] && D_METHOD=volume ;;
    esac
    if [ "$D_METHOD" = unknown ] || [ "$D_METHOD" = volume ]; then
        # no distro mark, no named loader, nothing but Apple's own boot: Apple's retail installer
        if [ -z "$D_DISTRO" ] && [ ! -d "$D_MP/Extra" ] && [ ! -d "$D_MP/EFI/CLOVER" ] && [ "$D_PBR" = no ] && [ "$code" = no ]; then
            case $D_LOADER in ''|Darwin/x86*) D_METHOD=retail ;; esac
        fi
    fi
    D_NOB1=""; [ "$D_METHOD" = volume ] && [ "$D_PBR" = no ] && [ ! -s "$TMPD/d.boot1h" ] && D_NOB1=1
    D_LABEL=${D_DISTRO:-"Unnamed Hackintosh distro"}
    if [ -n "$D_DISTRO" ] && echo "$D_VOL" | dlow | grep -q -F "$(echo "${D_DISTRO%% *}" | dlow)"; then D_LABEL=$D_VOL
    elif [ -n "$D_VOL" ]; then D_LABEL="$D_LABEL ($D_VOL)"; fi
    [ "$D_METHOD" = retail ] && D_LABEL="Apple installer ($D_VOL)"
    return 0
}

# ---------------------------------------------------------------- the laptop's hardware and the gate
# hw_of laptop-id|auto -> H_NAME H_CPU (core|core2|penryn|unknown|64? text) H_SSE41 (yes|no|maybe) H_X64 (yes|no|maybe)
#                         H_ICH (ich7|ich8|ich9|unknown) H_GPU (nv|nv2|ati2|ati4|x3100|g45|unknown) H_GPUN (its name) H_MAC
hw_of() {
    local id=$1 line fam hint f
    H_NAME=""; H_CPU=unknown; H_SSE41=maybe; H_X64=maybe; H_ICH=unknown; H_GPU=unknown; H_GPUN=""; H_MAC=""; H_NOTE=""
    if [ "$id" = auto ]; then
        [ "$(this_name)" = "This Mac" ] && { H_MAC=1; H_NAME="This Mac"; return 0; }
        H_NAME=$(this_name)
        f=$(sysctl -n machdep.cpu.features machdep.cpu.leaf7_features 2>/dev/null | tr '\n' ' ')
        H_CPU=$(sysctl -n machdep.cpu.brand_string 2>/dev/null | sed 's/  */ /g'); [ -n "$H_CPU" ] || H_CPU="CPU not read"
        case " $f " in *" SSE4.1 "*) H_SSE41=yes ;; *) [ -n "$f" ] && H_SSE41=no ;; esac
        case "$(sysctl -n hw.optional.x86_64 2>/dev/null)$(sysctl -n machdep.cpu.extfeatures 2>/dev/null)" in 1*|*EM64T*) H_X64=yes ;; *) [ -n "$f" ] && H_X64=no ;; esac
        H_GPUN=$(system_profiler SPDisplaysDataType 2>/dev/null | sed -n 's/^ *Chipset Model: *//p' | head -1)
        hint=$H_GPUN
        f=$(ioreg -rc IOPCIDevice 2>/dev/null | grep -a -i -o -E 'pci8086,(2a40|2a00|27a0)' | head -1)   # GM45 / GM965 / 945GM host bridge
        case $f in *2a40*) H_ICH=ich9 ;; *2a00*) H_ICH=ich8 ;; *27a0*) H_ICH=ich7 ;; esac
    else
        line=$(EFI5920G_LIST=laptops bash "$HERE/install-efi.command" 2>/dev/null | awk -F '\t' -v id="$id" '$1 == "P" && $4 == id')
        [ -n "$line" ] || { H_NAME=$id; H_NOTE="no hardware facts for \"$id\" in install-efi's laptop list"; return 0; }
        H_NAME=$(echo "$line" | cut -f5); fam=$(echo "$line" | cut -f3); hint=$(echo "$line" | cut -f7)
        H_GPUN=${hint%%;*}; H_GPUN=${H_GPUN%%:*}; H_GPUN=${H_GPUN%% (or *}
        case $fam in
            *Montevina*) H_CPU="Core 2 Duo (Penryn, Montevina)"; H_SSE41=yes; H_X64=yes; H_ICH=ich9 ;;
            *Santa\ Rosa*) H_CPU="Core 2 Duo (Merom or Penryn, Santa Rosa)"; H_SSE41=maybe; H_X64=yes; H_ICH=ich8 ;;
            *Napa*|*Core\ Duo*) H_CPU="Core Duo / Core 2 (Napa)"; H_SSE41=no; H_X64=maybe; H_ICH=ich7 ;;
            *) H_CPU=$fam ;;
        esac
        # the project's own 5920G has the T9300 (Penryn, SSE4.1) the EFIs are made on
        [ "$id" = a5920g ] && { H_CPU="Core 2 Duo T9300 (Penryn)"; H_SSE41=yes; }
    fi
    case $hint in
        *GMA\ 4500*|*GMA\ X4500*) H_GPU=g45 ;;
        *GeForce\ GT\ 2[0-9][0-9]M*|*GeForce\ GT\ 3[0-9][0-9]M*) H_GPU=nv2 ;;
        *GeForce*|*Quadro\ NVS*|*Quadro\ FX*) H_GPU=nv ;;
        *Radeon\ HD\ 2*|*Radeon\ HD\ 3*) H_GPU=ati2 ;;
        *Radeon\ HD\ 4*|*Radeon\ HD\ 5*) H_GPU=ati4 ;;
        *GMA\ X3100*|*X3100*) H_GPU=x3100 ;;
    esac
    return 0
}
gate_add() {         # gate_add level reason: the worst level wins (ok < warn < no < never)
    echo "$1|$2" >> "$TMPD/d.gate"
    case "$G_V:$1" in
        never:*|no:ok|no:warn|warn:ok) ;;
        *) G_V=$1 ;;
    esac
}
osnum() {            # osnum 10.5.8 -> 1005, 11.7 -> 1100, 26.1 -> 2600; "" -> 0
    local a b
    case $1 in ''|*[!0-9.]*) echo 0; return ;; esac
    a=${1%%.*}; b=$(echo "$1" | cut -d. -f2); case $b in ''|*[!0-9]*) b=0 ;; esac
    [ "$a" = 10 ] && echo $((1000 + b)) || echo $((a * 100))
}
osmin() { echo "$1" | cut -d. -f3 | sed 's/[^0-9].*//;s/^$/0/'; }    # 10.5.8 -> 8
distro_gate() {      # distro_gate laptop-id -> G_V (ok|warn|no|never), reasons in $TMPD/d.gate
    local id=$1 o m
    G_V=ok; : > "$TMPD/d.gate"
    hw_of "$id"
    case $D_METHOD in
        retail) gate_add never "this is Apple's own installer (no Hackintosh boot loader): use Make an installer stick, which adds OpenCore" ;;
        uefi)   gate_add never "it starts only on UEFI PCs (an EFI partition, no BIOS boot code); ${H_NAME:-the laptop} starts from a BIOS, and this mode keeps the distro's own loader instead of adding OpenCore" ;;
        unknown) gate_add never "no installer with a BIOS boot loader was found in it${D_ERR:+ ($D_ERR)}" ;;
    esac
    [ -n "$D_NOB1" ] && gate_add never "it only starts from its DVD (El Torito): its volume has no boot sector and it carries no boot1h to give it one"
    [ -n "$H_MAC" ] && gate_add never "a real Mac starts Apple's own installer: a Hackintosh distro is for PCs"
    [ -n "$H_NOTE" ] && gate_add warn "$H_NOTE: check the hardware yourself"
    o=$(osnum "$D_OS"); m=$(osmin "$D_OS")
    if [ "$o" = 0 ]; then
        gate_add warn "the release it installs could not be read: check it fits ${H_NAME:-the laptop}"
        return 0
    fi
    # CPU
    [ "$o" -ge 1007 ] && [ "$H_X64" = no ] && gate_add no "$D_OS needs a 64-bit CPU; ${H_CPU:-this CPU} is 32-bit"
    if [ "$o" -ge 1012 ]; then
        case $H_SSE41 in
            no)    gate_add no "$D_OS needs SSE4.1 (a Penryn Core 2 or newer); ${H_CPU:-this CPU} has none" ;;
            maybe) gate_add warn "$D_OS needs SSE4.1: a Penryn CPU (T8xxx / T9xxx / P-series) starts it, a Merom one (T5xxx / T7xxx) does not" ;;
        esac
    fi
    [ "$o" -ge 1100 ] && gate_add warn "macOS $D_OS on a Core 2 needs OCLP-style patches a distro rarely has (USB 1.1, Wi-Fi, graphics); expect gaps"
    # chipset (SATA): ICH9M arrived with 10.5.5 (Montevina MacBooks); Tiger never had it
    if [ "$H_ICH" = ich9 ]; then
        [ "$o" = 1004 ] && gate_add warn "Tiger has no ICH9M SATA driver: set the BIOS to IDE / compatible mode, or the distro needs its own AHCI kext"
        [ "$o" = 1005 ] && [ "$m" -lt 5 ] && gate_add warn "10.5.$m predates ICH9M (10.5.5): the distro must bring its own AHCI patch"
    fi
    # graphics acceleration for that release
    case $H_GPU in
        nv)    [ "$o" = 1004 ] && gate_add warn "GeForce 8 / 9 on Tiger: no accelerated driver (NVinject / Natit at best)"
               [ "$o" = 1005 ] && gate_add ok "${H_GPUN:-GeForce}: accelerated on 10.5 when the distro's NVinject / NVDarwin / EFI string option is picked"
               [ "$o" -ge 1014 ] && gate_add warn "${H_GPUN:-GeForce} (Tesla) has no driver after 10.13: no graphics acceleration" ;;
        nv2)   [ "$o" -le 1005 ] && gate_add warn "${H_GPUN:-GeForce GT 2xx} has no driver before 10.6: no acceleration"
               [ "$o" -ge 1014 ] && gate_add warn "${H_GPUN:-GeForce GT 2xx} has no driver after 10.13: no acceleration" ;;
        ati2)  [ "$o" -le 1005 ] && gate_add warn "${H_GPUN:-Radeon HD 2000 / 3000} on $D_OS: partial at best (ATI injector / framebuffer from the distro)"
               [ "$o" -ge 1014 ] && gate_add warn "${H_GPUN:-Radeon HD 2000 / 3000} has no driver after 10.13" ;;
        ati4)  [ "$o" -le 1005 ] && gate_add warn "${H_GPUN:-Radeon HD 4000} needs 10.5.7+ and a framebuffer from the distro"
               [ "$o" -ge 1014 ] && gate_add warn "${H_GPUN:-Radeon HD 4000} has no driver after 10.13" ;;
        x3100) [ "$o" = 1004 ] && [ "$m" -lt 10 ] && gate_add warn "GMA X3100 needs 10.4.10+ (Santa Rosa MacBooks)"
               [ "$o" = 1006 ] && gate_add ok "GMA X3100 on 10.6: accelerated with the 32-bit kernel only"
               [ "$o" -ge 1008 ] && gate_add warn "GMA X3100 has no driver after 10.7: no graphics acceleration (VESA)" ;;
        g45)   gate_add warn "GMA 4500MHD has no macOS driver on any release: VESA only, no acceleration" ;;
    esac
    [ "$o" = 1004 ] && [ "$D_METHOD" = volume ] && gate_add ok "Tiger distro: its own patched kernel and boot loader start it; OpenCore is not used"
    [ "$G_V" = ok ] && [ ! -s "$TMPD/d.gate" ] && gate_add ok "${H_NAME:-the laptop} can run $D_OS"
    return 0
}

dis_print_info() {   # DINFO / DGATE / DVERDICT lines for the app
    echo "DINFO|label|$D_LABEL"; echo "DINFO|distro|${D_DISTRO:-}"; echo "DINFO|volume|$D_VOL"
    echo "DINFO|release|${D_OS:-unknown}"; echo "DINFO|kernel|${D_KERNEL:-}"; echo "DINFO|loader|${D_LOADER:-none}"
    echo "DINFO|boot0|${D_BOOT0:-none}"; echo "DINFO|boot1|${D_BOOT1:-none}"; echo "DINFO|method|$D_METHOD"
    echo "DINFO|mb|$((D_BYTES / 1048576))"; echo "DINFO|evidence|${D_EVID:-}${D_NOTES:+ $D_NOTES}"
    echo "DINFO|laptop|$H_NAME|$H_CPU|${H_GPUN:-}"
    sed 's/^/DGATE|/' "$TMPD/d.gate"
    echo "DVERDICT|$G_V"
}
dis_reasons() { awk -F'|' -v v="$1" '$1 == v { print $2 }' "$TMPD/d.gate" | head -1; }

# ---------------------------------------------------------------- finding images here (contents decide; names only pick candidates)
DCAND=()
dis_find() {
    local d f real seen="" boot
    DCAND=()
    boot=$(cd / && pwd -P)
    {
        if [ -n "$EFI5920G_IMGDIRS" ]; then echo "$EFI5920G_IMGDIRS" | tr ':' '\n'
        else printf '%s\n' "$HOME/Downloads" "$HOME" /Users/Shared "$CACHE"; for d in /Volumes/*; do [ -d "$d" ] && echo "$d"; done; fi
    } > "$TMPD/d.dirs"
    while IFS= read -r d; do
        [ -d "$d" ] || continue
        real=$(cd "$d" 2>/dev/null && pwd -P) || continue
        case "|$seen|" in *"|$real|"*) continue ;; esac
        seen="$seen|$real"
        case $real in */Mobile\ Documents*|*com~apple~CloudDocs*) continue ;; esac          # iCloud: never scanned
        if [ "$real" != "$boot" ] && { [ -f "$d/boot" ] || [ -d "$d/Extra" ]; } && [ -d "$d/System" ]; then
            DCAND[${#DCAND[@]}]=$d; continue                                              # a distro DVD in the drive
        fi
        [ "$real" = "$boot" ] && continue
        find "$d" -maxdepth "$([ "$d" = "$HOME" ] && echo 1 || echo 2)" -type f \( -iname '*.iso' -o -iname '*.dmg' -o -iname '*.cdr' \
            -o -iname '*.img' -o -iname '*.raw' -o -iname '*.hfs' -o -iname '*.toast' \) -size +614400 2>/dev/null | while IFS= read -r f; do
            case $f in */Mobile\ Documents/*|*com~apple~CloudDocs*|"$HOME/Desktop/"*|"$HOME/Documents/"*|*.icloud) continue ;; esac
            case $f in */InstallESD.dmg|*/BaseSystem.dmg|*/SharedSupport.dmg|*/InstallAssistant*|*/InstallMacOSX.dmg|*/InstallOS.dmg|"$CACHE"/expanded-*) continue ;; esac
            echo "$f"
        done
    done < "$TMPD/d.dirs" > "$TMPD/d.cands"
    while IFS= read -r f; do DCAND[${#DCAND[@]}]=$f; done < "$TMPD/d.cands"
}

# ---------------------------------------------------------------- writing (root)
dis_boot0() {        # the MBR code to use: the image's own, else this Mac's, else the package's OpenDuet boot0
    local f
    [ -s "$TMPD/d.boot0" ] && { echo "$TMPD/d.boot0"; return 0; }
    for f in /usr/standalone/i386/boot0 "$HERE/LEGACY-BOOT/boot0" "$HERE/RELEASE/LEGACY-BOOT/boot0"; do
        [ -s "$f" ] && [ "$(dhex "$f" 510 2)" = 55aa ] && { echo "$f"; return 0; }
    done
    return 1
}
dis_mbr() {          # dis_mbr disk boot0: boot0's 440 code bytes into the MBR (map kept), partition 1 active
    local d=$1 b=$2 o
    dd if="$DEVDIR/r$d" of="$TMPD/d.newmbr" bs=512 count=1 2>/dev/null || return 1
    [ "$(dhex "$TMPD/d.newmbr" 510 2)" = 55aa ] || { warn "$d has no MBR after partitioning"; return 1; }
    dd if="$b" of="$TMPD/d.newmbr" bs=440 count=1 conv=notrunc 2>/dev/null || return 1
    for o in 462 478 494; do printf '\000' | dd of="$TMPD/d.newmbr" bs=1 seek=$o conv=notrunc 2>/dev/null; done
    printf '\200' | dd of="$TMPD/d.newmbr" bs=1 seek=446 conv=notrunc 2>/dev/null
    run dd if="$TMPD/d.newmbr" of="$DEVDIR/r$d" bs=512 count=1 conv=notrunc 2>/dev/null || return 1
    [ -n "$DRY" ] && return 0
    dd if="$DEVDIR/r$d" of="$TMPD/d.chk" bs=512 count=1 2>/dev/null
    cmp -s "$TMPD/d.chk" "$TMPD/d.newmbr"
}
dis_dd() {           # dis_dd from-raw-dev to-raw-dev bytes label percent-from percent-to: block copy with progress
    local f=$1 t=$2 total=$3 lbl=$4 p0=$5 p1=$6 pid n pc
    say "  Copying $lbl block for block ($((total / 1048576)) MB)…"
    if [ -n "$DRY" ]; then echo "  [dry run] dd if=$f of=$t bs=1m"; return 0; fi
    logf "run: dd if=$f of=$t bs=1m"
    dd if="$f" of="$t" bs=1m 2>"$TMPD/d.dd" & pid=$!
    while kill -0 $pid 2>/dev/null; do
        sleep 3
        kill -INFO $pid 2>/dev/null; sleep 1
        n=$(sed -n 's/^\([0-9][0-9]*\) bytes.*/\1/p' "$TMPD/d.dd" | tail -1)
        [ -n "$n" ] && [ "$total" -gt 0 ] && { pc=$((p0 + (p1 - p0) * (n / 1048576) / (total / 1048576 + 1))); prog $pc "Copying $lbl ($((n / 1048576)) of $((total / 1048576)) MB)"; }
    done
    wait $pid; n=$?
    [ $n = 0 ] || { logf "dd: $(tail -3 "$TMPD/d.dd" | tr '\n' ' ')"; return 1; }
    return 0
}

distro_write() {     # the stick: everything checked before, nothing erased until here
    local vn p1 avail extra n mp b
    avail=$((DISKBYTES / 1048576))
    if [ "$D_METHOD" = disk ]; then
        [ "$D_BYTES" -le "$DISKBYTES" ] || die "$D_LABEL is a whole-disk image of $((D_BYTES / 1048576)) MB; $DISK has $avail MB. Use a bigger stick. Nothing was erased."
        prog 10 "Unmounting $DISK"; free_stick
        dis_dd "$DEVDIR/r$D_WHOLE" "$DEVDIR/r$DISK" "$D_BYTES" "$D_LABEL (whole disk, its own boot code and map)" 12 95 ||
            die "the copy to $DISK failed (see the log). Make the stick again."
        [ -n "$DRY" ] || { sync; sleep 2; diskutil list "$DISK" 2>/dev/null | sed 's/^/    /'; }
        return 0
    fi
    # volume: MBR map, partition 1 = the distro volume (5 % + 8 MB room), the rest Extra Data (1 GB +)
    vn=$(echo "$D_VOL" | tr -d ':/' | cut -c1-27); [ -n "$vn" ] || vn=DISTRO
    p1=$((D_BYTES / 1048576 * 105 / 100 + 8))
    [ $((p1 + 64)) -le "$avail" ] || die "$D_LABEL needs about $p1 MB, $DISK has $avail MB. Use a bigger stick. Nothing was erased."
    extra=$((avail - p1 - 64))
    prog 8 "Partitioning $DISK (MBR)"
    say "Partitioning $DISK: MBR, \"$vn\" ${p1} MB$([ $extra -ge 1024 ] && echo ", Extra Data ${extra} MB")…"
    free_stick
    if [ "$DARWIN" -le 9 ]; then           # 10.4, 10.5: a count and sizes, no R
        if [ $extra -ge 1024 ]; then run diskutil partitionDisk "$DISK" 2 MBRFormat "Journaled HFS+" "$vn" "${p1}M" "Journaled HFS+" "Extra Data" "${extra}M"
        else run diskutil partitionDisk "$DISK" 1 MBRFormat "Journaled HFS+" "$vn" "$((avail - 32))M"; fi
    else
        if [ $extra -ge 1024 ]; then run diskutil partitionDisk "$DISK" MBRFormat "Journaled HFS+" "$vn" "${p1}M" "Journaled HFS+" "Extra Data" R
        else run diskutil partitionDisk "$DISK" MBRFormat "Journaled HFS+" "$vn" R; fi
    fi || die "diskutil could not partition $DISK (in use? Disk Utility > First Aid shows more)"
    if [ -z "$DRY" ]; then
        sleep 2
        n=$(dbytes "${DISK}s1")
        [ -n "$n" ] && [ "$n" -ge "$D_BYTES" ] || die "${DISK}s1 came out ${n:-?} bytes, the distro volume is $D_BYTES: nothing was copied. Make the stick again."
    fi
    free_stick
    dis_dd "$DEVDIR/r$D_SRC" "$DEVDIR/r${DISK}s1" "$D_BYTES" "the $D_LABEL volume" 12 85 || die "the copy to ${DISK}s1 failed (see the log). Make the stick again."
    free_stick
    prog 87 "Boot code"
    if [ "$D_PBR" = no ]; then          # a DVD that started from El Torito: its own boot1h into the volume boot sector
        b=$TMPD/d.boot1h
        [ -s "$b" ] || die "the image has no boot1h with a boot signature (usr/standalone/i386) and its volume boot sector is empty: this distro only starts from its DVD (El Torito). Nothing else was written; the stick has to be made again from another image"
        n=$(( ($(wc -c < "$b") + 511) / 512 )); [ "$n" -le 2 ] || die "$(basename "$b") is $(wc -c < "$b") bytes, not a boot1h"
        dd if=/dev/zero of="$TMPD/d.b1" bs=512 count=2 2>/dev/null; dd if="$b" of="$TMPD/d.b1" conv=notrunc 2>/dev/null
        say "  Volume boot sector: the image's own ${D_BOOT1:-boot1h}."
        run dd if="$TMPD/d.b1" of="$DEVDIR/r${DISK}s1" bs=512 count=2 conv=notrunc 2>/dev/null || die "the boot sector could not be written to ${DISK}s1"
    else
        say "  Volume boot sector: kept as the distro made it (${D_BOOT1})."
    fi
    b=$(dis_boot0) || die "no boot0 (MBR code) in the image, on this Mac or in the package"
    say "  MBR: $( [ "$b" = "$TMPD/d.boot0" ] && echo "the image's own $D_BOOT0" || echo "$b (the image has none; it only starts the active partition's own boot sector)"); ${DISK}s1 active."
    dis_mbr "$DISK" "$b" || die "the MBR of $DISK could not be written or read back"
    # the stage 2 loader at the volume root, when the image only had it in usr/standalone/i386
    for n in $ATTACHED; do hdiutil detach "/dev/$n" -force >/dev/null 2>&1; done; ATTACHED=""   # same volume UUID as the copy
    if [ -n "$D_STAGE2" ] && [ -z "$DRY" ]; then
        mount_restored "${DISK}s1" "" || die "${DISK}s1 does not mount, so the boot loader could not be put at its root"
        mp=$(mnt_of "${DISK}s1")
        cp "$TMPD/d.stage2" "$mp/boot" && chmod 644 "$mp/boot" || die "$mp is read-only: the loader ($D_STAGE2) could not be put at its root"
        say "  Boot loader: $D_LOADER, copied from the image's own $D_STAGE2 to the root."
    fi
    return 0
}
distro_verify() {    # the stick as the BIOS will see it
    local ok=1 mp
    [ -n "$DRY" ] && return 0
    dd if="$DEVDIR/r$DISK" of="$TMPD/d.v0" bs=512 count=1 2>/dev/null
    [ "$(dhex "$TMPD/d.v0" 510 2)" = 55aa ] && ! dzero "$TMPD/d.v0" 0 440 || { warn "the stick's MBR has no boot code"; ok=0; }
    if [ "$D_METHOD" = volume ]; then
        [ "$(dhex "$TMPD/d.v0" 446 1)" = 80 ] || { warn "${DISK}s1 is not the active partition"; ok=0; }
        dd if="$DEVDIR/r${DISK}s1" of="$TMPD/d.v1" bs=512 count=1 2>/dev/null
        [ "$(dhex "$TMPD/d.v1" 510 2)" = 55aa ] || { warn "${DISK}s1 has no boot sector"; ok=0; }
        mount_restored "${DISK}s1" "" >/dev/null 2>&1; mp=$(mnt_of "${DISK}s1")
        if [ -n "$mp" ]; then
            [ -f "$mp/boot" ] || { warn "no /boot on the stick"; ok=0; }
            [ -f "$mp/mach_kernel" ] || [ -f "$mp/System/Library/Kernels/kernel" ] || [ -d "$mp/System/Installation" ] || ls -d "$mp"/Install*.app >/dev/null 2>&1 ||
                warn "no kernel or installer found on the stick's volume (it may still start: check)"
        fi
    fi
    [ $ok = 1 ]
}

# ---------------------------------------------------------------- main
distro_pick_laptop() {   # LAPD = profile id (Terminal: a menu; default the detected laptop, else the 5920G)
    local det i=0 def=1
    local -a ids names
    ids=(); names=()       # not on the local line: bash 2.05b (10.4) makes that the text "()"
    LAPD=${EFI5920G_LAPTOP:-}
    [ -n "$LAPD" ] && return 0
    EFI5920G_LIST=laptops bash "$HERE/install-efi.command" 2>/dev/null > "$TMPD/d.laps"
    det=$(awk -F '\t' '$1 == "D" { print $2 }' "$TMPD/d.laps")
    [ -n "$BATCH$LISTONLY$EFI5920G_DISTRO_INFO" ] && { LAPD=${det:-a5920g}; return 0; }
    while IFS="$(printf '\t')" read -r t b fam id nm rest; do
        [ "$t" = P ] || continue
        ids[${#ids[@]}]=$id; names[${#names[@]}]="$nm|$b, $fam"
        [ "$id" = "${det:-a5920g}" ] && def=$((${#ids[@]} + 1))
    done < "$TMPD/d.laps"
    menu "Which laptop is the stick for? (the distro is checked against its CPU, chipset and graphics)" "$def" \
        "$(this_name)|the machine this runs on, by its own CPU and graphics" "${names[@]}"
    [ "$PICK" = 0 ] && return 1
    if [ "$PICK" = 1 ]; then LAPD=auto; else LAPD=${ids[$((PICK - 2))]}; fi
    return 0
}
distro_report() {
    echo
    echo "  $D_LABEL"
    echo "    installs:    ${D_OS:+Mac OS X / macOS }${D_OS:-a release that could not be read}"
    [ -n "$D_KERNEL" ] && echo "    kernel:      $(echo "$D_KERNEL" | cut -c1-90)"
    echo "    boot loader: ${D_LOADER:-none found}"
    echo "    boot code:   MBR ${D_BOOT0:-none in the image}; volume ${D_BOOT1:-none in the image}"
    case $D_METHOD in
        volume) echo "    stick:       MBR map, the distro volume copied block for block, its loader starts it (no OpenCore)" ;;
        disk)   echo "    stick:       the whole image copied block for block (its own map and boot code)" ;;
        *)      echo "    stick:       cannot be made ($D_METHOD)" ;;
    esac
    [ -n "$D_EVID$D_NOTES" ] && echo "    found by:    ${D_EVID}${D_NOTES:+ $D_NOTES}"
    echo "  For $H_NAME ($H_CPU${H_GPUN:+, $H_GPUN}): $(echo "$G_V" | tr 'a-z' 'A-Z')"
    sed 's/^\([a-z]*\)|/    \1: /' "$TMPD/d.gate"
    logf "distro: $D_LABEL os=$D_OS loader=$D_LOADER method=$D_METHOD boot0=$D_BOOT0 boot1=$D_BOOT1 laptop=$LAPD verdict=$G_V"
}

distro_main() {
    local i f a
    local -a opts
    opts=()
    LAPD=""
    # app: one image's facts
    if [ -n "$EFI5920G_DISTRO_INFO" ]; then
        distro_pick_laptop; dis_probe "$EFI5920G_DISTRO_INFO" || { echo "DERR|$D_ERR"; return 1; }
        distro_gate "$LAPD"; dis_print_info; dis_detach; return 0
    fi
    # app: what is here
    if [ "$LISTONLY" = distros ]; then
        distro_pick_laptop; dis_find
        for f in "${DCAND[@]}"; do
            if dis_probe "$f"; then
                [ "$D_METHOD" = retail ] && { dis_detach; continue; }          # Apple's own: the normal list has it
                distro_gate "$LAPD"
                echo "DIMG|$f|$D_LABEL|${D_OS:-?}|${D_LOADER:-none}|$D_METHOD|$((D_BYTES / 1048576))|$G_V|$(dis_reasons "$G_V")"
            fi
            dis_detach
        done
        return 0
    fi
    echo
    echo "A stick that starts with the distro's own boot loader (Chameleon / Chimera / PC EFI / Clover legacy), not OpenCore."
    echo "Nothing is changed in the distro: its loader, kexts, kernel and installer stay exactly as it ships them."
    distro_pick_laptop || return 0
    if [ -n "$BATCH" ]; then
        f=$EFI5920G_DISTRO_IMG
        [ -n "$f" ] || die "batch: no image (EFI5920G_DISTRO_IMG)"
    else
        prog 2 "Looking for Hackintosh distro images"
        echo "Looking for distro images (Downloads, home folder, /Users/Shared, mounted volumes; iCloud folders are left alone)…"
        dis_find
        opts=(); a=()
        for f in "${DCAND[@]}"; do
            dis_probe "$f" || continue
            [ "$D_METHOD" = retail ] && { dis_detach; continue; }
            distro_gate "$LAPD"
            opts[${#opts[@]}]="$D_LABEL, ${D_OS:-?}, ${D_LOADER:-no loader} [$G_V]|$f"
            a[${#a[@]}]=$f
            dis_detach
        done
        menu "Which distro image? (each was read by its contents; [verdict] is for the laptop picked)" 1 \
            "Drag or paste a distro image|.iso / .dmg / .cdr / .img / .raw / .hfs, or the mounted DVD" "${opts[@]}"
        [ "$PICK" = 0 ] && return 0
        if [ "$PICK" = 1 ]; then
            askpath "Drag the distro image (or the mounted DVD) here, or paste its path, then Return:"
            f=${APATH%/}
            [ -n "$f" ] || return 0
        else
            f=${a[$((PICK - 2))]}
        fi
    fi
    say "Reading $(basename "$f")…"
    dis_probe "$f" || die "$(basename "$f"): $D_ERR"
    distro_gate "$LAPD"
    distro_report
    case $G_V in
        never) die "$D_LABEL cannot make a working stick for $H_NAME: $(dis_reasons never). Nothing was erased." ;;
        no)    if [ "$EFI5920G_DISTRO_FORCE" = 1 ]; then warn "Going on anyway (EFI5920G_DISTRO_FORCE=1): $(dis_reasons no)"
               elif [ -n "$BATCH" ]; then die "$D_LABEL does not fit $H_NAME: $(dis_reasons no). Nothing was erased."
               else
                   printf 'It will not run properly on %s. Type FORCE to make the stick anyway, or Return to stop: ' "$H_NAME"; read -r a || exit 1
                   [ "$a" = FORCE ] || return 0
               fi ;;
        warn)  if [ -n "$BATCH" ]; then [ "$EFI5920G_DISTRO_ACCEPT" = 1 ] || die "$D_LABEL on $H_NAME has gaps (above): confirm them in the window first. Nothing was erased."
               else yesno "Make the stick with these gaps?" || return 0; fi ;;
    esac
    choose_disk || return 1
    DISKNAME=$(dinfo "$DISK" 'Device / Media Name')
    case $(df "$f" 2>/dev/null | awk 'NR == 2 { print $1 }') in "$DEVDIR/${DISK}s"*|"/dev/${DISK}s"*) die "the image is on $DISK itself. Copy it to $(this_name lower) first." ;; esac
    echo
    echo "Plan for $DISK ($DISKNAME, $((DISKBYTES / 1048576)) MB). Everything on $DISK is erased:"
    if [ "$D_METHOD" = disk ]; then echo "  $DISK  the whole $D_LABEL image ($((D_BYTES / 1048576)) MB), its own partition map and boot code"
    else echo "  ${DISK}s1  $D_VOL  $((D_BYTES / 1048576)) MB  block copy; boot code: MBR ${D_BOOT0:-boot0}, active, volume ${D_BOOT1:-boot1h}"; fi
    echo "  No OpenCore: the laptop starts it with F12 like the distro's own DVD."
    if [ -n "$BATCH" ]; then a=$EFI5920G_BATCH_CONFIRM; echo "Erase confirmation from the app: $a"
    else printf 'Type %s to erase it and write the distro, or press Return to cancel: ' "$DISK"; read -r a || exit 1; fi
    [ "$a" = "$DISK" ] || { echo "Not confirmed. Nothing was written."; return 0; }
    need_sudo || return 1
    if [ -z "$DRY" ]; then
        a=$(dbytes "$DISK")
        [ "$a" = "$DISKBYTES" ] && [ "$(dinfo "$DISK" 'Device / Media Name')" = "$DISKNAME" ] ||
            die "$DISK is not the disk that was picked any more (unplugged or plugged in again?). Nothing was erased: start again."
        earlier_runs "$DISK"
    fi
    echo "$$ $(date +%s) $DISK" > "$TMPD/run"
    keep_awake
    distro_write
    prog 96 "Checking the stick"
    distro_verify || die "the stick will not start the laptop yet (see above). Make it again."
    sync
    if diskutil unmountDisk "$DISK" >/dev/null 2>&1; then
        say "STICK READY: $DISK holds $D_LABEL with its own boot loader. Pull it out and start $H_NAME from it with F12."
    else
        say "The stick is ready on $DISK. Eject it in the Finder, then start $H_NAME from it with F12."
    fi
    say "  The distro's own boot options apply (e.g. -v, cpus=1, its kext choices in the installer's Customize)."
    prog 100 "Finishing up"
    return 0
}
