# tv-tuner-step.sh (tvt3, 23 Dec 2026): TV Tuner.app for the Aspire 8730G's built-in TV tuner (Lite-On TT1260DA, USB
# 04ca:f01a / f01b). Sourced by install-acer-extras.command, which has place, asuser, mu_put, btm_note and the R / TGT /
# MINOR / UID_ / EX variables. tv_wanted: does this laptop get it; tv_tuner: put the app and its login start in place;
# tv_leftover / tv_remove: take the login start away again where it has nothing to do.
# No kext and no change to the system: an ordinary program talks to the tuner. Mac OS X 10.4 - macOS 26, plain sh.
TVLABEL=org.acer5920g.tvtuner
TVLOGIN="/Library/Application Support/Acer5920G/TV Tuner Login.app"
tv_on_usb() {        # stdin: ioreg -p IOUSB -l; true when a tuner TV Tuner knows is there (also in another laptop)
	awk '/\+-o / { v = p = "" } /"idVendor" = /{ v = $NF } /"idProduct" = /{ p = $NF }
		(v == 1226 && (p == 61466 || p == 61467)) || (v == 4280 && p == 102) { f = 1 } END { exit !f }'
}
tv_picked() {        # the tuner was picked in Install Acer EFI: the installed config says so, else the EFI that started this system.
	# This system's copy goes first: every system starts from the same EFI, and the copy on $TGT is only renewed later in this run
	local c
	for c in "${EFI5920G_CONFIG:-}" "/Library/Application Support/Acer5920G/installed-config.plist" "$TGT/Library/Application Support/Acer5920G/installed-config.plist"; do
		[ -n "$c" ] && [ -f "$c" ] && { grep -q 'tv=tt1260da' "$c"; return; }
	done
	nvram 7C436110-AB2A-4BBB-A880-FE41995C9F82:acer5920g-devices 2>/dev/null | grep -q 'tv=tt1260da'
}
tv_wanted() {        # where the running laptop has the tuner on USB, or it is an 8730G and the tuner was picked (it was an option)
	[ "$ROOT" = 1 ] && [ "$ARM" != 1 ] && [ "$MACHINE" != mac ] || return 1
	ioreg -p IOUSB -l -w 0 2>/dev/null | tv_on_usb && return 0
	case "$MODEL" in
	(a8730g|a8730g-*)
		tv_picked && { echo "The TV tuner is not on USB in this start, but it was picked in Install Acer EFI, so TV Tuner goes on all the same."; return 0; }
		echo "TV Tuner was skipped: no TV tuner that it knows is on USB, and none was picked in Install Acer EFI (it was an option on this laptop)." ;;
	(*)	tv_picked && echo "TV Tuner was skipped: the tuner was picked in Install Acer EFI, but it is not on USB in this start and this laptop is not known as an Aspire 8730G (its id: ${MODEL:-none})." ;;
	esac
	return 1
}
tv_leftover() {      # not wanted here, yet it still starts at login: a disk from another laptop, or the app went to the Trash
	[ "$ROOT" = 1 ] && [ -z "$TGT" ] || return 1
	[ -e "/Library/LaunchAgents/$TVLABEL.plist" ] || [ -e "$TVLOGIN" ] || return 1
	[ "$MACHINE" = mac ] && return 0
	# an 8730G keeps it while the app is there: a tuner that was missed once must not take it away. The same where the model isn't known
	case "$MODEL" in a8730g|a8730g-*|'') [ ! -d "/Applications/TV Tuner.app" ] ;; esac
}
tv_pids() {          # the window and the background part of our own app, whoever runs them
	ps -axww -o pid= -o command= 2>/dev/null | awk '$2 " " $3 " " $4 ~ /^\/Applications\/TV Tuner\.app\/Contents\// { print $1 }'
}
tv_stop() {          # $1 = the agent's plist
	local p
	if [ "$MINOR" -ge 11 ]; then launchctl bootout "gui/$UID_/$TVLABEL" >/dev/null 2>&1
	elif [ "$MINOR" -ge 5 ] && [ -f "$1" ]; then asuser launchctl unload "$1" 2>/dev/null; fi
	p=$(tv_pids); [ -n "$p" ] || return 0
	kill $p 2>/dev/null; sleep 1
	p=$(tv_pids); [ -n "$p" ] && { kill -9 $p 2>/dev/null; sleep 1; }
	echo "  Quit the running TV Tuner."
}
tv_start() {         # $1 = the agent's plist (10.4: opening TV Tuner starts the background part)
	[ -z "$TGT" ] && [ "$U" != root ] && [ -f "$1" ] || return 0
	if [ "$MINOR" -ge 11 ]; then launchctl bootstrap "gui/$UID_" "$1" 2>/dev/null; btm_note $TVLABEL
	elif [ "$MINOR" -ge 5 ]; then asuser launchctl load "$1" 2>/dev/null; fi
	return 0
}
tv_no_links() {      # we are root: never write or delete through somebody's link
	local d
	for d in "$@"; do [ -L "$d" ] && { echo "  FAILED: $d is a link; not writing through it."; return 1; }; done
	return 0
}
tv_lw_ok() {         # $1 = loginwindow's settings without .plist
	[ -L "$1.plist" ] || { [ -e "$1.plist" ] && [ "$(stat -f %u "$1.plist")" != 0 ]; } && { echo "  FAILED: $1.plist is a link or not root's; not writing it."; return 1; }
	return 0
}
tv_login_tiger() {   # 10.4 has no all-users LaunchAgents: a small background app in loginwindow's all-users login items
	local a="$TVLOGIN" lw="$R/Library/Preferences/loginwindow"
	tv_no_links "$R/Library" "$R/Library/Preferences" "$R/Library/Application Support" "$R/Library/Application Support/Acer5920G" "$R$a" || return 1
	tv_lw_ok "$lw" || return 1
	rm -rf "$R$a"; mkdir -p "$R$a/Contents/MacOS" || return 1
	printf '#!/bin/sh\nexec "/Applications/TV Tuner.app/Contents/Resources/tvtuner32" --engine\n' > "$R$a/Contents/MacOS/TVTunerLogin" || return 1
	cat > "$R$a/Contents/Info.plist" <<'TVEOF' || return 1
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key>
	<string>TVTunerLogin</string>
	<key>CFBundleIdentifier</key>
	<string>org.acer5920g.tvtuner.login</string>
	<key>CFBundleName</key>
	<string>TV Tuner Login</string>
	<key>CFBundlePackageType</key>
	<string>APPL</string>
	<key>LSBackgroundOnly</key>
	<string>1</string>
</dict>
</plist>
TVEOF
	chown -R root:wheel "$R$a" && chmod -R u+rwX,go+rX,go-w "$R$a" && chmod 755 "$R$a/Contents/MacOS/TVTunerLogin" || return 1
	defaults read "$lw" AutoLaunchedApplicationDictionary 2>/dev/null | grep -q "TV Tuner Login.app" && return 0
	defaults write "$lw" AutoLaunchedApplicationDictionary -array-add "<dict><key>Hide</key><true/><key>Path</key><string>$a</string></dict>" || return 1
	chmod 644 "$lw.plist" 2>/dev/null; return 0
}
tv_unlogin_tiger() { # takes only our own entry out of loginwindow's list (10.4's defaults can add to a list, not take from it)
	local lw="/Library/Preferences/loginwindow" t
	defaults read "$lw" AutoLaunchedApplicationDictionary 2>/dev/null | grep -q "Acer5920G/TV Tuner Login.app" || return 0
	tv_lw_ok "$lw" || return 1
	t=$(mktemp "$lw.XXXXXX") && cp "$lw.plist" "$t" && plutil -convert xml1 "$t" >/dev/null \
		&& perl -0pi -e 's{\s*<dict>(?:(?!</?dict>).)*/Acer5920G/TV Tuner Login\.app</string>(?:(?!</?dict>).)*</dict>}{}gs' "$t" \
		&& plutil -lint "$t" >/dev/null && ! grep -q "Acer5920G/TV Tuner Login.app" "$t" && chown root:wheel "$t" && chmod 644 "$t" && mv -f "$t" "$lw.plist" || {
			[ -n "$t" ] && rm -f "$t"
			echo "  FAILED: TV Tuner's entry could not be taken out of $lw.plist. The file was not changed."; return 1; }
	[ "$MINOR" -ge 8 ] && killall -u root cfprefsd 2>/dev/null      # root's own copy only, so that it reads the new file
	return 0
}
tv_clear_tiger() {   # the login item of 10.4, on any system: a disk that was updated since still has it
	tv_no_links /Library /Library/Preferences "/Library/Application Support" "/Library/Application Support/Acer5920G" || return 1
	tv_unlogin_tiger || return 1
	rm -rf "$TVLOGIN"; [ -e "$TVLOGIN" ] || return 0
	echo "  FAILED: TV Tuner's old login item could not be removed."; return 1
}
tv_login_agent() {   # 10.5 and later; $1 = the plist. No KeepAlive: opening TV Tuner starts the background part if it is not there.
	# 10.5 would pick the 64-bit half of a fat program and can't load it
	local x="/Applications/TV Tuner.app/Contents/MacOS/TVTuner"
	[ "$MINOR" -le 5 ] && x="/Applications/TV Tuner.app/Contents/Resources/tvtuner32"
	tv_no_links "$R/Library" "$R/Library/LaunchAgents" || return 1
	mkdir -p "$R/Library/LaunchAgents" || return 1
	mu_put "$1" 644 <<TVEOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>$TVLABEL</string>
	<key>ProgramArguments</key>
	<array>
		<string>$x</string>
		<string>--engine</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>LimitLoadToSessionType</key>
	<string>Aqua</string>
	<key>ProcessType</key>
	<string>Interactive</string>
</dict>
</plist>
TVEOF
}
tv_tuner() {
	local la="$R/Library/LaunchAgents/$TVLABEL.plist" app="$R/Applications/TV Tuner.app"
	if diff -rq "$EX/tv-tuner/TV Tuner.app" "$app" >/dev/null 2>&1 \
		&& [ -z "$(find "$app" \( ! -user root -o -perm -020 -o -perm -002 \) -print 2>/dev/null | head -1)" ]; then
		echo "  TV Tuner is up to date, so it was not replaced (a channel that plays goes on)."
	else
		# a newer copy stays where it is, so it can go on running too
		[ -n "$TGT" ] || { [ "${EFI5920G_ALLOW_DOWNGRADE:-0}" != 1 ] && [ -d "$app" ] && vnewer "$(ver "$app")" "$(ver "$EX/tv-tuner/TV Tuner.app")"; } || tv_stop "$la"
		place "$EX/tv-tuner/TV Tuner.app" "$app" || { [ -x "$app/Contents/MacOS/TVTuner" ] && tv_start "$la"; return 1; }
	fi
	if [ "$MINOR" -le 4 ]; then tv_login_tiger || return 1
	else
		tv_login_agent "$la" || return 1
		[ -n "$TGT" ] || tv_clear_tiger || echo "  The login item from Mac OS X 10.4 is still there; it does no harm."
	fi
	tv_start "$la"
	echo "  Open TV Tuner in Applications, connect a TV aerial and click Scan for Channels. Channels open in VLC; EyeTV finds the tuner as an HDHomeRun."
	return 0
}
tv_remove() {        # only after tv_leftover. The app itself stays: it does nothing until somebody opens it
	local la="/Library/LaunchAgents/$TVLABEL.plist"
	tv_no_links /Library /Library/LaunchAgents || return 1
	tv_stop "$la"
	rm -f "$la"; tv_clear_tiger || return 1
	[ -e "$la" ] && { echo "  FAILED: TV Tuner's login item could not be removed."; return 1; }
	if [ -d "/Applications/TV Tuner.app" ]; then echo "  No TV tuner was found in this laptop, so TV Tuner no longer starts at login. The app is still in Applications. If the tuner comes back, run Extras again."
	else echo "  TV Tuner is no longer in Applications, so its login item was removed."; fi
	return 0
}
