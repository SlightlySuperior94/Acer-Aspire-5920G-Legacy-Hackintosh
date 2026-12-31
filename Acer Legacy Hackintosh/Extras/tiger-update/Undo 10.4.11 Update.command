#!/bin/sh
# Undo 10.4.11 Update (31 December 2026): only if Tiger does not start any more after the update to 10.4.11. Runs in another system on the laptop and
# puts the files back that 5920G Quick Patch copied before the update. files/update/tiger-1011-undo.command does the work.
PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH
if [ "`id -u`" != 0 ]; then
	echo "Undo 10.4.11 Update"; echo
	echo "Type your password and press Return. Nothing shows while you type."
	sudo sh "$0"; exit
fi
T="`dirname "$0"`/files/update/tiger-1011-undo.command"
graphics() {	# $1 = the Tiger disk: Apple's newer graphics driver, if the update put it there, goes out first and the parts it replaced come back
	g="$1/Tiger graphics backup"; [ -f "$g/list" ] || return 0
	while read how p; do
		case $p in System/Library/*/* | usr/libexec/oah/*) ;; *) continue ;; esac; case $p in *..*) continue ;; esac
		[ "$how" = new ] || [ -e "$g/$p" ] || continue
		rm -rf "${1:?}/${p:?}"; [ "$how" = new ] || mv "$g/$p" "$1/$p"
	done < "$g/list"
	rm -f "$1/Library/LaunchDaemons/local.acer.tigergfx.plist" "$1/private/var/db/.tigergfx-trying" "$1/private/var/db/.tigergfx-2d" "$g/list" "$g/done"
}
n=0; for v in /Volumes/*; do [ ! -L "$v" ] && [ -f "$v/Tiger-1 backup/update-10.4.11/complete" ] && { n=`expr $n + 1`; echo "  $n) $v"; }; done
if [ $n = 0 ]; then echo "No Tiger disk with a copy from before the update was found."
else
	echo; echo "Type the number of the Tiger disk and press Return. It goes back to the system"; echo "from before the 10.4.11 update. This takes 10 to 20 minutes."
	read a; n=0
	for v in /Volumes/*; do [ ! -L "$v" ] && [ -f "$v/Tiger-1 backup/update-10.4.11/complete" ] && { n=`expr $n + 1`; [ "$n" = "$a" ] && graphics "$v" && sh "$T" undo "$v" 2>&1 | grep -v '^@@'; }; done
fi
echo; echo "Press Return to close."; read a
