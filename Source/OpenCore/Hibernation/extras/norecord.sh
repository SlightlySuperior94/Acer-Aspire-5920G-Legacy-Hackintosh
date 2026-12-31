#!/bin/sh
# norecord.sh (acer-everything-3; acer-hib6: mounts under /var/run): at each start of this system, takes a hibernate record off every EFI partition. This system has the other
# systems' volumes open now, so an older system's memory image must not come back over them. Plain sh: it also runs on Mac OS X 10.4 and 10.5.
# acer-hib6b: a partition that will not mount is given up after 3 tries (was 30, a minute at every start); "none listed yet" still gets its 30.
ROOT=$FIX_ROOT; n=0; left=1; mf=0
while [ $left = 1 ] && [ $n -lt 30 ] && [ $mf -lt 3 ]; do
    left=0; [ $n = 0 ] || sleep 2; n=`expr $n + 1`
    if [ -n "$ROOT" ]; then parts=`ls "$ROOT/efis"`; else parts=`diskutil list 2>/dev/null | awk '$1 ~ /^[0-9]+:$/ && $2 == "EFI" {print $NF}'`; fi
    [ -n "$parts" ] || { left=1; continue; }      # too early in the start
    failed=0
    for p in $parts; do
        case "$p" in disk[0-9]*s[0-9]*) ;; *) continue ;; esac
        own=""
        if [ -n "$ROOT" ]; then mp="$ROOT/efis/$p"
        else
            mp=`mount | sed -n "s|^/dev/$p on \(.*\) (.*|\1|p" | head -1`
            if [ -z "$mp" ]; then
                mp=/var/run/norecord-$p; mkdir -p $mp
                mount -t msdos /dev/$p $mp 2>/dev/null || { rmdir $mp 2>/dev/null; left=1; failed=1; continue; }; own=$mp
            fi
        fi
        if [ -f "$mp/NVRAM/hibernate.rec" ]; then rm -f "${mp:?}/NVRAM/hibernate.rec"; sync; [ ! -f "$mp/NVRAM/hibernate.rec" ] || left=1; fi
        [ -z "$own" ] || { umount $mp 2>/dev/null; rmdir $mp 2>/dev/null; }   # acer-hib6: $mp is $own here; named so that the build's check sees it is the mount made above
    done
    [ $failed = 0 ] || mf=`expr $mf + 1`
done
exit $left
