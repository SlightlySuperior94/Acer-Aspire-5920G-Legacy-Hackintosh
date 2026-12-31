#!/bin/sh
# tiger-update.sh (31 December 2026): takes the 5920G's Tiger from 10.4.4 - 10.4.10 to 10.4.11 and checks it. "Update to 10.4.11.command" starts it.
#   start <folder of the zip>   root, from that window: copies what it needs to the Tiger disk and starts the work in the background
#   run                         root, by launchd, now and after each restart: goes on with the step written in "stage"
# Each step is written down only when it is finished, so a new start goes on where it stopped. The window only shows run.log and progress.
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
D="/Library/Application Support/Acer5920G/tiger-update"; L="$D/logs"; G="$D/download"; P="$D/patch"
JOB=local.acer5920g.tigerupdate; PL=/Library/LaunchDaemons/$JOB.plist; LW=/Library/Preferences/loginwindow; AL=AutoLaunchedApplicationDictionary
URL=http://swcdn.apple.com/content/downloads/19/05/zzz061-4049/W3bK3CTB9kRSwr5HWcWWbKDMQq9DPhyvkY/MacOSXUpdCombo10.4.11Intel.tar
SIZE=346746880; SHA=f4e6dee7c08fdf0ac4c635cae349449dcb446386; PKG=MacOSXUpdCombo10.4.11Intel.pkg

vers() { sw_vers -productVersion; }
more() { echo "       $*" >> "$D/run.log"; }
say() { echo "`date +%H:%M`  $*" >> "$D/run.log"; }
prog() { echo "$*" > "$D/progress"; }
stage() { echo "$1" > "$D/stage.new" && mv -f "$D/stage.new" "$D/stage"; sync; }
size() { if [ -f "$1" ]; then stat -f %z "$1"; else echo 0; fi; }
end() {	# $1 = restart, done or stopped: what the window asks next. It writes into "go" when Return was pressed; its own way to restart would wait for Terminal to close
	rm -f "$D/progress" "$D/go"; : > "$D/go"; chmod 666 "$D/go"; sync; echo $1 > "$D/say"
	[ $1 = restart ] || { rm -f "$D/pid"; exit 0; }
	while [ ! -s "$D/go" ]; do sleep 1; done; rm -f "$D/say"; sync; shutdown -r now; sleep 600
}
awake() { [ -f "$D/sleep-before" ] || pmset -g | awk '$1 == "sleep" || $1 == "displaysleep" { printf "%s %d ", $1, $2 }' > "$D/sleep-before"; pmset -a sleep 0 displaysleep 0; }
away() {	# takes the start after a restart out again, and lets Tiger sleep as before
	s=`cat "$D/sleep-before" 2> /dev/null`; [ -z "$s" ] || pmset -a $s; rm -f "$D/sleep-before"
	if [ -f "$D/login-before" ]; then
		if [ -s "$D/login-before" ]; then defaults write $LW $AL "`cat "$D/login-before"`"; else defaults delete $LW $AL; fi
		chmod 644 $LW.plist; rm -f "$D/login-before"
	fi
	rm -f /Library/LaunchDaemons/local.acer5920g.tigerupdate.plist
}
stop() { say "STOPPED: $*"; say "Start \"Update to 10.4.11\" again to go on from this step. The logs of each step are in $L"; away; end stopped; }
drivers() { kextstat | awk 'NR > 1 && $6 !~ /^com\.apple\./ { print $6 }' | sort; }
note() { { echo "== `date`, `sw_vers | tr '\n\t' '  '`"; uname -v; sysctl -n kern.bootargs hw.model; uptime; echo; kextstat; echo; dmesg; echo; tail -400 /var/log/system.log; } > "$L/$1" 2>&1; }

patch() {
	say "Step 1 of 7: the newest fixes for the start setup"
	if [ ! -f "$P/5920G Quick Patch.command" ]; then		# in the Acer disk image: Install Acer EFI puts them in
		esp && grep -A 1 '>ForceExitBootServices<' "$M/EFI/OC/config.plist" | grep -q '<true/>' && grep -q '>TigerDisplay.kext<' "$M/EFI/OC/config.plist" && ! grep -q '>1\.0\.1<' "$M/EFI/OC/Kexts/TigerDisplay.kext/Contents/Info.plist"; r=$?; noesp
		[ $r = 0 ] || stop "the start setup on this disk is older. Run Install Acer EFI from this disk image first and restart."
		more "they are in"; stage copy; return
	fi
	d=`df / | sed -n 's|^/dev/\(disk[0-9]*\)s.*|\1|p'`
	sh "$P/5920G Quick Patch.command" auto $d > "$L/1-patch.txt" 2>&1 < /dev/null; r=$?
	grep '^Done: ' "$L/1-patch.txt" | sed 's/^Done:/       new:/' >> "$D/run.log"
	case $r in 0) more "everything was there already" ;; 10) : > "$D/patched" ;; *) stop "the fixes did not go in. `tail -3 "$L/1-patch.txt" | tr '\n' ' '`" ;; esac
	stage copy
}

copy() {
	say "Step 2 of 7: a safety copy of the files the update replaces (about 1 GB)"
	U="$P/files/update/tiger-1011-undo.command"
	if sh "$U" list | grep -q '^Backup made'; then more "it is there already"
	else
		sh "$U" make > "$L/2-copy.txt" 2>&1 < /dev/null & w=$!; while kill -0 $w 2> /dev/null; do prog "`du -sk "/Tiger-1 backup" 2> /dev/null | awk '{ printf "copied %d MB", $1 / 1024 }'`"; sleep 3; done
		wait $w; grep -q '^@@DONE' "$L/2-copy.txt" || stop "the safety copy was not made, so nothing was updated. `tail -1 "$L/2-copy.txt"`"
	fi
	stage download
}

fetch() {	# $1 = file, $2 = its size, $3 = where from, $4 = log. Goes on where it stopped; gives up after ten tries that brought nothing
	i=0; last=0
	while s=`size "$1"`; [ $s -lt $2 ]; do
		[ $s -le $last ] || i=0; last=$s; i=`expr $i + 1`; [ $i -le 10 ] || return 1
		curl -f -sS -C - --connect-timeout 30 -Y 500 -y 60 -o "$1" "$3" >> "$4" 2>&1 & w=$!
		while kill -0 $w 2> /dev/null; do prog "downloaded `size "$1" | awk '{ printf "%d", $1 / 1048576 }'` of `expr $2 / 1048576 + 1` MB"; sleep 2; done; wait $w || sleep 5
	done
}

download() {
	say "Step 3 of 7: Apple's 10.4.11 Combo Update (331 MB)"; mkdir -p "$G"; f="$G/combo.tar"
	fetch "$f" $SIZE "$URL" "$L/3-download.txt" || stop "the download does not go on at `expr $s / 3467469` %. Is the Ethernet cable in?"
	prog "checking the download"; h=`openssl sha1 < "$f" | sed 's/.*= *//'`; echo "sha1 $h" >> "$L/3-download.txt"
	[ "$h" = $SHA ] || { rm -f "$f"; stop "the download was damaged and is thrown away."; }
	stage first
}

first() {	# new drivers prove themselves in the old system first
	[ -f "$D/patched" ] || { stage install; return; }
	rm -f "$D/patched"; stage second; say "The new fixes need one restart before the update."; end restart
}

second() { say "Tiger `vers` started with the new fixes."; stage install; }

install() {
	awake; note 4-before.txt; drivers > "$D/drivers-before"
	say "Step 4 of 7: installing 10.4.11 (10 to 20 minutes). Leave the laptop on."
	prog "unpacking"; cd "$G" || stop "the download folder is missing."
	[ -f unpacked ] || { rm -rf "${G:?}/${PKG:?}"; tar xOf combo.tar $PKG.tar | tar xf - && [ -d $PKG/Contents ] && : > unpacked; } 2>> "$L/4-install.txt" || stop "the update could not be unpacked. Is the disk full?"
	installer -verbose -pkg "$G/$PKG" -target / >> "$L/4-install.txt" 2>&1 < /dev/null & w=$!
	while kill -0 $w 2> /dev/null; do prog "`tail -5 "$L/4-install.txt" | sed -n 's/.*Writing files: \([0-9]*%\).*/installed \1/p; s/.*Optimizing.*: \([0-9]*%\) complete.*/tidying up \1/p' | tail -1`"; sleep 2; done
	wait $w; r=$?; v=`defaults read /System/Library/CoreServices/SystemVersion ProductVersion`
	[ $r = 0 ] && [ "$v" = 10.4.11 ] || stop "Apple's installer ended with code $r, the system says $v. Don't restart yet: start this again first."
	ls -ldT /System/Library/Extensions /System/Library/Extensions.mkext >> "$L/4-install.txt" 2>&1
	stage check; say "10.4.11 is installed. The first start takes some minutes and restarts once more."; end restart
}

check() {
	[ "`vers`" = 10.4.11 ] || stop "this is Tiger `vers`, not 10.4.11: the update was taken out again."
	say "Step 5 of 7: Tiger 10.4.11 has started"; login
	prog "checking the drivers"; sleep 30; note 5-after.txt; drivers > "$D/drivers-after"; miss=''
	for k in `cat "$D/drivers-before"`; do grep -qx "$k" "$D/drivers-after" || miss="$miss $k"; done
	{ echo "before:"; cat "$D/drivers-before"; echo; echo "now:"; cat "$D/drivers-after"; echo; echo "missing:$miss"; } > "$L/5-drivers.txt"
	if [ -n "$miss" ]; then more "NOT running on 10.4.11:$miss"; else more "all `awk 'END { print NR }' "$D/drivers-before"` drivers of ours that ran before run on 10.4.11"; fi
	stage graphics
}

esp() {	# opens the partition with OpenCore on the disk Tiger runs from. M = where, OWN = close it again
	for s in `ls /dev | grep "^$(df / | sed -n 's|^/dev/\(disk[0-9]*\)s.*|\1|p')s[0-9]*$"`; do
		OWN=''; M=`mount | sed -n "s|^/dev/$s on \(/.*\) (.*|\1|p"`
		if [ -z "$M" ]; then M="/Volumes/EFI-$s"; mkdir -p "$M"; mount -t msdos /dev/$s "$M" 2> /dev/null || { sleep 2; mount -t msdos /dev/$s "$M"; } || { rmdir "$M"; continue; }; OWN=1; fi
		[ -w "$M" ] && [ -f "$M/EFI/OC/Kexts/TigerDisplay.kext/Contents/Info.plist" ] && return 0
		noesp
	done
	return 1
}
noesp() { sync; [ -z "$OWN" ] || { umount "$M" && rmdir "$M"; }; OWN=''; }

graphics() {	# only after 10.4.11 has started well with the plain picture
	V="$P/files/graphics/graphics.sh"; g=`sh "$V" state`
	case $g in
		off) say "Step 6 of 7: graphics: Tiger keeps its plain 2D picture for now"; stage finish; return ;;
		on | plain) say "Step 6 of 7: Apple's graphics driver is in already"; stage finish; return ;;
		no) say "Step 6 of 7: graphics: you switched Apple's driver off, so it stays off"; stage finish; return ;;
		*) say "Step 6 of 7: graphics: this card is not the GeForce 8600M GS, so there is nothing to do"; stage finish; return ;;
	esac
	say "Step 6 of 7: Apple's driver for the graphics card (15 MB from Apple)"; r=1
	f="$P/files/graphics/MacBookProSoftwareUpdate1.2.tar"; fetch "$f" `sed -n 's/^SIZE=\([0-9]*\).*/\1/p' "$V"` `sed -n 's/^URL=//p' "$V"` "$L/6-download.txt" || rm -f "$f"	# graphics.sh checks it
	prog "putting it in"
	if [ ! -f "$f" ]; then echo "Apple's server did not send it. Is the Ethernet cable in?" > "$L/6-graphics-on.txt"
	elif esp; then sh "$V" on "$M" / > "$L/6-graphics-on.txt" 2>&1 < /dev/null; r=$?; noesp; else echo "The EFI partition did not open." > "$L/6-graphics-on.txt"; fi
	rm -f "$f"
	if [ $r != 0 ]; then more "it did not go in, Tiger keeps the plain picture. `tail -1 "$L/6-graphics-on.txt"`"; stage finish; return; fi
	stage tried
	more "it is in. The next start tries it for the first time on this card."
	more "If the screen stays dark or stands still: wait 6 minutes. Tiger then"
	more "goes back to the plain picture and restarts by itself. If it doesn't,"
	more "hold the power button until the laptop is off and start it again:"
	more "same result."
	end restart
}

noscreen() {	# this start's WindowServer found no screen it can use, so nobody can log in. An older start's log doesn't count
	[ /var/log/windowserver.log -nt "$D/pid" ] && awk '/Server is starting up/ { b = 0 } /No Display drivers loaded/ { b = 1 } END { exit !b }' /var/log/windowserver.log
}

tried() {	# the start with Apple's driver, or the one after it when that did not go well
	V="$P/files/graphics/graphics.sh"; i=0; until who | grep -q console || noscreen || [ $i -ge 30 ]; do prog "waiting for the login"; sleep 5; i=`expr $i + 1`; done; prog "checking the graphics"; sleep 30
	sh "$V" check > "$L/6-graphics.txt" 2>&1; r=$?; g=`sed -n 1p "$L/6-graphics.txt"`; note 6-start.txt
	case $r$g in
		0*) more "FULL GRAPHICS: Quartz Extreme runs on the graphics card." ;;
		12D*) more "Apple's driver did not get through its first start, so Tiger has the plain"; more "picture again. The logs say where it stopped." ;;
		*) touch /private/var/db/.tigergfx-2d; stage plain		# maybe nobody can see the screen: back without asking
			more "Apple's driver runs, but the desktop does not use the card."; more "Tiger goes back to the plain picture and restarts by itself in one minute."
			prog "restarting in a minute"; sync; noscreen || sleep 60; shutdown -r now; sleep 600 ;;
	esac
	stage finish
}

plain() { login; more "Tiger has the plain picture again. The logs say what Apple's driver did."; stage finish; }

room() { df -k / | awk 'NR == 2 { print int($4 / 1048576) }'; }

login() { i=0; while [ $i -lt 60 ] && ! who | grep -q console; do prog "waiting for the login"; sleep 5; i=`expr $i + 1`; done; }

finish() {
	say "Step 7 of 7: tidying up"; away; stage "done"; rm -rf "${G:?}"
	say "Finished. Tiger is `vers`. The safety copy stays: \"Undo 10.4.11 Update\""; more "takes the update out again when it is started in Leopard."
	end "done"
}

case $1 in
start)
	[ "`id -u`" = 0 ] || exit 1
	case `vers` in 10.4.[4-9] | 10.4.10) ;; 10.4.11) [ -f "$D/stage" ] || { echo "This Tiger is 10.4.11 already."; exit 1; } ;; *) echo "This runs only in Tiger 10.4.4 to 10.4.10."; exit 1 ;; esac
	[ "`uname -p`" = i386 ] || { echo "This is only for Intel computers."; exit 1; }
	kill -0 `cat "$D/pid" 2> /dev/null` 2> /dev/null && exit 0		# at work already: only the window was closed
	S=/private/var/vm/sleepimage		# Tiger makes a new one by itself; the space can come back a minute late
	if [ "`room`" -lt 4 ] && [ -f $S ]; then echo "Making room: Tiger's sleep image goes."; rm -f $S; sync; i=0; while [ "`room`" -lt 4 ] && [ $i -lt 24 ]; do sleep 5; i=`expr $i + 1`; done; fi
	[ "`room`" -ge 4 ] || { echo "The Tiger disk needs 4 GB of free space for this."; exit 1; }
	mkdir -p "$L" && rm -rf "${P:?}" && mkdir "$P" && cp -R "$2/files" "$2/Collect Tiger Logs.command" "$P/" && { [ ! -f "$2/5920G Quick Patch.command" ] || cp "$2/5920G Quick Patch.command" "$P/"; } && cp "$2/files/update/tiger-update.sh" "$D/tiger-update.sh" &&
		cp "$2/Update to 10.4.11.command" "$D/Tiger Update.command" && chmod 755 "$D/Tiger Update.command" && chown -R root:wheel "$D" || { echo "The files could not be copied to the Tiger disk."; exit 1; }
	case "`cat "$D/stage" 2> /dev/null`" in '' | "done") rm -f "$D/run.log"; stage patch ;; esac
	[ -f "$D/login-before" ] || { defaults read $LW $AL > "$D/login-before" 2> /dev/null; defaults write $LW $AL -array-add "{ Hide = 0; Path = \"$D/Tiger Update.command\"; }"; chmod 644 $LW.plist; }
	cat > $PL <<X
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple Computer//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>$JOB</string><key>ProgramArguments</key><array><string>/bin/sh</string><string>$D/tiger-update.sh</string><string>run</string></array><key>RunAtLoad</key><true/></dict></plist>
X
	chmod 644 $PL; rm -f "$D/say"; touch "$D/run.log"; awake; launchctl unload $PL > /dev/null 2>&1; launchctl load $PL ;;
run)
	echo $$ > "$D/pid"; rm -f "$D/say" "$D/progress"; exec >> "$L/errors.txt" 2>&1 < /dev/null; echo "== `date` `cat "$D/stage"`"; awake
	while :; do rm -f "$D/progress"; s=`cat "$D/stage"`; case $s in patch | copy | download | first | second | install | check | graphics | tried | plain | finish) $s ;; *) away; end stopped ;; esac; done ;;
esac
