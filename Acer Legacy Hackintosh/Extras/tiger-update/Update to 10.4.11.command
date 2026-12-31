#!/bin/sh
# Update to 10.4.11 (31 December 2026): double-click it in Tiger on the 5920G. files/update/tiger-update.sh does the work; this window shows it.
# A copy of this file opens by itself after each restart until the update is finished.
D="/Library/Application Support/Acer5920G/tiger-update"; W=`dirname "$0"`; clear
echo "Update to 10.4.11"; echo
if [ "$W" != "$D" ]; then
	echo "This puts the newest fixes in, makes a safety copy, downloads Apple's 10.4.11"
	echo "update, installs it and checks our drivers afterwards. It asks before each"
	echo "restart and goes on by itself after it. Please have the power adapter and the"
	echo "Ethernet cable in."; echo
	echo "Type your password and press Return. Nothing shows while you type."
	sudo sh "$W/files/update/tiger-update.sh" start "$W" || { echo; echo "Press Return to close."; read a; exit 1; }
	echo
fi
n=0; old=''
while :; do
	s=`cat "$D/say" 2> /dev/null`
	t=`awk 'END { print NR }' "$D/run.log"`
	if [ $t -gt $n ]; then [ -z "$old" ] || printf '\r                                        \r'; old=''; sed -n "`expr $n + 1`,${t}p" "$D/run.log" | fold -s -w 78; n=$t; fi
	p=`cat "$D/progress" 2> /dev/null`; [ -z "$p" ] || [ "$p" = "$old" ] || { printf '\r       %-33s' "$p"; old=$p; }
	case $s in
		restart) echo; echo "Save your work, then press Return here. The laptop restarts at once."; read a; echo go > "$D/go"; echo "Restarting..."; exit ;;
		"done") echo; echo "Now the logs, so we can see how 10.4.11 runs."; echo; sh "$D/patch/Collect Tiger Logs.command"; echo; echo "Press Return to close."; read a; exit ;;
		stopped) echo; echo "Press Return to close."; read a; exit ;;
	esac
	sleep 1
done
