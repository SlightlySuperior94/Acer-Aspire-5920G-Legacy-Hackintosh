#!/bin/sh
# graphics.sh (31 Dec 2026): Apple's own driver for the GeForce 8600M GS on the Tiger system that runs now (10.4.9 to 10.4.11). Run as root.
#   graphics.sh on <EFI volume or "running"> /    graphics.sh off <EFI volume> /    graphics.sh check    graphics.sh state
# on:  fetches Apple's "MacBook Pro Software Update 1.2" (16 MB, Oct 2007, the last one for this card on 10.4) from Apple, or takes the file when it
#      lies beside this script, checks it, and puts its nine parts where Apple's installer would. What was there goes to "/Tiger graphics backup".
# off: puts the old parts back.   state: on, off, plain (on, but the last start with it did not end well), na (another card or system).
# check: what the driver did at this start, for the log; its first line says ACCELERATED (exit 0), 2D or NOT ACCELERATED (exit 1).
# After a system update run "on" again: the parts kept from the older system are then left out.
# No system update, no other part of Tiger changes. Plain 2D stays the way back: TigerDisplay 1.0.2 in the OpenCore setup leaves a mark on the disk
# at each start with this driver, and the small job below takes it away when Tiger is shut down in order. Is the mark still there, the next start is plain 2D.
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
URL=http://swcdn.apple.com/content/downloads/01/30/061-3996/vJqgLxgcGdTk5spkHRvVRkyZqvpnN75JPv/MacBookProSoftwareUpdate1.2.tar
SIZE=15585280; SHA1=7d1340297595fe0bc5f38b739437b67eed97910a; MD5=b9f8e967487301acc47594c632a297c6
E=System/Library/Extensions
PARTS="$E/NVDAResman.kext $E/NVDANV50Hal.kext $E/GeForce.kext $E/GeForceGA.plugin $E/GeForceVADriver.bundle $E/GeForce8xxxGLDriver.bundle
System/Library/Frameworks/OpenGL.framework usr/libexec/oah/translate usr/libexec/oah/Shims/GLEngine.bundle"
R="${TIGER_ROOT:-}"; B="$R/Tiger graphics backup"; JOB="$R/Library/LaunchDaemons/local.acer.tigergfx.plist"
KEEP="$R/Library/Application Support/Acer/tigergfx-keeper.sh"; TRY="$R/private/var/db/.tigergfx-trying"; PLAIN="$R/private/var/db/.tigergfx-2d"
W1="$R/private/var/db/.tigergfx-way1"; W2="$R/private/var/db/.tigergfx-way2"	# TigerDisplay 1.1.0: the ways it has tried
no() { echo "$*"; exit 1; }

state() {
	v=`sw_vers -productVersion`
	case $v in 10.4.9|10.4.10|10.4.11) ;; *) echo na; return ;; esac
	i="`ioreg -l -w 0`"
	echo "$i" | grep -q '"model" = <"NVIDIA GeForce 8600M GS">' || { echo na; return; }
	if [ ! -f "$B/done" ] || [ "`cat "$B/version" 2> /dev/null`" != "$v" ]; then echo off; elif echo "$i" | grep -q '"TigerDisplay" = "plain 2D"'; then
		if [ -f "$PLAIN" ] || [ -f "$TRY" ]; then echo plain; else echo on; fi
	elif [ -f "$PLAIN" ] && [ ! "$W1" -nt "$PLAIN" ] && [ ! "$W2" -nt "$PLAIN" ]; then echo plain; else echo on; fi	# an older mark than the way that runs now says nothing
}

caches() {	# the drivers' folder gets its old date back, so the start cache stays as Tiger made it: this driver is never in it, and must not be,
		# because there it would take the card before TigerDisplay can choose. The list of all drivers is Tiger's own to make again.
	touch -r "$R/private/var/tmp/tigergfx.date" "$R/$E"; rm -f "$R/private/var/tmp/tigergfx.date" "$R/System/Library/Extensions.kextcache"
}
dated() { touch -r "$R/$E" "$R/private/var/tmp/tigergfx.date"; }

back() {	# every part of the list goes back as it was. Safe to run again
	[ -f "$B/list" ] || return 0
	dated; same=0; [ "`cat "$B/version" 2> /dev/null`" = "`sw_vers -productVersion`" ] && same=1	# after a system update the kept parts are too old
	while read how p; do
		if [ "$how" = new ]; then rm -rf "$R/$p"
		elif [ "$same" = 1 ] && [ -e "$B/$p" ]; then rm -rf "$R/$p"; mv "$B/$p" "$R/$p" || return 1; fi
	done < "$B/list"
	rm -f "$B/done" "$B/list" "$JOB" "$KEEP" "$TRY" "$PLAIN" "$W1" "$W2"; rm -rf "$B"; caches; sync
}

put() {
	W="$R/private/var/tmp/tigergfx.$$"; mkdir -p "$W/new" || no "No room for the files."
	trap 'rm -rf "$W"' 0
	F="`dirname "$0"`/MacBookProSoftwareUpdate1.2.tar"
	if [ ! -f "$F" ]; then
		F="$W/su.tar"; echo "Fetching Apple's driver from Apple (16 MB) ..."
		curl -f -# -o "$F" "$URL" || no "Apple's server didn't answer. Nothing was changed. Is Ethernet connected?"
	fi
	[ `wc -c < "$F"` -eq $SIZE ] && [ "`openssl sha1 < "$F" | sed 's/.* //'`" = $SHA1 ] && [ "`openssl md5 < "$F" | sed 's/.* //'`" = $MD5 ] ||
		no "What came is not Apple's file, or not all of it. Nothing was changed."
	echo "It is Apple's file. Unpacking ..."
	( cd "$W" && tar xf "$F" MacBookProSoftwareUpdate1.2.pkg.tar && tar xf MacBookProSoftwareUpdate1.2.pkg.tar MacBookProSoftwareUpdate1.2.pkg/Contents/Archive.pax.gz &&
		cd new && gzcat ../MacBookProSoftwareUpdate1.2.pkg/Contents/Archive.pax.gz | pax -r -p e ) || no "It could not be unpacked. Nothing was changed."
	for p in $PARTS; do [ -e "$W/new/$p" ] || no "$p is missing in Apple's file. Nothing was changed."; done
	dated; mkdir -p "$B" "$R/Library/LaunchDaemons" "`dirname "$KEEP"`"; : > "$B/list"; sw_vers -productVersion > "$B/version"
	for p in $PARTS; do
		d=`dirname "$p"`; mkdir -p "$B/$d"
		if [ -e "$R/$p" ]; then echo "old $p" >> "$B/list"; sync; mv "$R/$p" "$B/$p"; else echo "new $p" >> "$B/list"; sync; fi &&
		mkdir -p "$R/$d" && mv "$W/new/$p" "$R/$p" && chown -R root:wheel "$R/$p" || { back; no "$p could not be put in place. Everything is as it was."; }
	done
	cat > "$KEEP" <<'K'
#!/bin/sh
# When Tiger is shut down or restarted in order after a start with Apple's NVIDIA driver, that start was a good one: take its mark away.
PATH=/usr/bin:/bin:/usr/sbin:/sbin
end() { ioreg -l -w 0 | grep -q "\"TigerDisplay\" = \"Apple's driver\"" && rm -f /private/var/db/.tigergfx-trying && sync; exit 0; }
trap end TERM INT HUP
while :; do sleep 3600 & wait $!; kill $! 2> /dev/null; done
K
	cat > "$JOB" <<'K'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple Computer//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>local.acer.tigergfx</string>
<key>ProgramArguments</key><array><string>/bin/sh</string><string>/Library/Application Support/Acer/tigergfx-keeper.sh</string></array>
<key>OnDemand</key><false/>
</dict></plist>
K
	chown root:wheel "$KEEP" "$JOB"; chmod 755 "$KEEP"; chmod 644 "$JOB"
	rm -f "$TRY" "$PLAIN" "$W1" "$W2"; caches; touch "$B/done"; sync
}

case ${1:-state} in
state) state; exit 0 ;;
check) f=/private/var/tmp/tigergfx.sp; : > $f; system_profiler SPDisplaysDataType > $f 2>&1 & j=$!; n=0	# it waits for ever when the desktop has no screen
	while [ $n -lt 60 ] && kill -0 $j 2> /dev/null; do sleep 1; n=$((n+1)); done; kill -9 $j 2> /dev/null; p="`cat $f`"; rm -f $f
	[ -n "$p" ] || p="System Profiler gave no answer in a minute: the desktop has no working screen"
	i="`ioreg -l -w 0`"
	r=1; if echo "$p" | grep -q 'Quartz Extreme: *Supported'; then r=0; echo "ACCELERATED: Quartz Extreme runs on the graphics card"
	elif echo "$i" | grep -q '"TigerDisplay" = "plain 2D"'; then echo "2D: Tiger's plain picture"
	else echo "NOT ACCELERATED: Apple's driver has the card, but Quartz Extreme isn't on"; fi
	echo "switch: `state`   system: `sw_vers -productVersion` `sw_vers -buildVersion`   mark: `ls "$TRY" "$PLAIN" "$W1" "$W2" 2> /dev/null`"; date
	echo "--- System Profiler"; echo "$p"
	echo "--- drivers"; kextstat | grep -i 'nvd\|nvidia\|geforce\|IOGraphics\|IONDRV\|TigerDisplay\|Backlight'
	for k in NVDAResman.kext NVDANV50Hal.kext GeForce.kext GeForceGA.plugin GeForceVADriver.bundle GeForce8xxxGLDriver.bundle; do
		echo "$k `sed -n '/CFBundleVersion/{n;s/[^>]*>\([^<]*\).*/\1/p;}' "$R/$E/$k/Contents/Info.plist" 2> /dev/null`"; done
	echo "--- kernel, this start"; dmesg | grep -i 'nvd\|nvrm\|geforce\|ndrv\|TigerDisplay\|NVChannel\|display' | tail -80
	echo "--- kernel, system.log"; grep -i 'kernel.*\(nvd\|nvrm\|geforce\|TigerDisplay\)' /var/log/system.log | tail -80
	echo "--- WindowServer"; tail -60 /var/log/windowserver.log
	echo "--- the card"; echo "$i" | grep -i 'NVDA\|NVKernel\|IOAccel\|IOGL\|TigerDisplay\|IOFBMemorySize\|"model" = <"NVIDIA\|VRAM\|NVCAP' | cut -c1-240 | tail -80
	echo "--- last panic"; tail -45 /Library/Logs/panic.log 2> /dev/null; exit $r ;;
on|off) [ "`id -u`" = 0 ] || no "This needs an administrator's password (sudo)."
	[ "$3" = / ] || no "This works on the Tiger system that runs now, not on another disk." ;;
*) no "Use: graphics.sh on|off <EFI volume> /, or check, or state" ;;
esac
s=`state`
case $1$s in
onna|offna) no "This is only for the 5920G with the GeForce 8600M GS, on Tiger 10.4.9 to 10.4.11." ;;
onon) echo "It is on already."; exit 0 ;;
onplain) rm -f "$TRY" "$PLAIN" "$W1" "$W2"; sync; echo "The next start tries Apple's driver again."; exit 0 ;;
offoff) back; echo "It is off already."; exit 0 ;;
off*) back || no "Not every part could be put back. The old ones are in \"Tiger graphics backup\"."; echo "Tiger has its old parts back. Restart now." ;;
on*)	if [ "$2" = running ]; then	# from Extras: the start setup isn't open there, the one that runs now must hold it
		kextstat | grep -q 'local.acer.TigerDisplay (1\.\(0\.2\|1\.\)' || no "Restart Tiger once with the new start setup, then install Extras again: graphics goes in then."
		back; put; echo "Apple's driver is in place. Restart now."; exit 0
	fi
	K="$2/EFI/OC/Kexts/TigerDisplay.kext/Contents"; N="`dirname "$0"`/TigerDisplay.kext/Contents"
	case "`openssl md5 < "$K/MacOS/TigerDisplay" 2> /dev/null | sed 's/.* //'`" in
	8fdfaab00ddb380c3ac1a94c27c185dc | 8b88e2c51ecc46b52d304b171424c129) ;;		# 1.1.0, 1.0.2: there already
	5496f897ae2d6930d2dfe13d2c120371) cp "$N/MacOS/TigerDisplay" "$K/MacOS/new" && cmp -s "$N/MacOS/TigerDisplay" "$K/MacOS/new" && cp "$N/Info.plist" "$K/Info.plist" &&
		mv -f "$K/MacOS/new" "$K/MacOS/TigerDisplay" && sync || no "TigerDisplay could not be renewed in the start setup, so there would be no way back by itself. Nothing was put on the Tiger disk." ;;
	*) no "The start setup has no TigerDisplay, or a version this doesn't know. Run the Quick Patch first: without it there would be no way back by itself." ;;
	esac
	back; put; echo "Apple's driver is in place. Restart now." ;;
esac
