/* vlog32 (the owner, 31 Dec): one switch for verbose start-up and more logging, in Debug view's Boot chain card. It does what the installer's
   Troubleshooting choice does, without a reinstall: start-up text and kernel messages, OpenCore's own log file on the EFI partition, and the
   logging builds of our drivers. OpenCore and the drivers are traded only against the package on this system, and only when that has the
   very same version; without it the switch changes the config alone and says so. Source of the script: c9/next32/vlog/vlog.sh. */
#define VLG_F "/Library/Application Support/Acer5920G/logging-switch"
static const char kVlgSh[] =
	"PATH=/usr/bin:/bin:/usr/sbin:/sbin; LC_ALL=C; export PATH LC_ALL\n"
	"v=$1; P=$2; shift 2\n"
	"case $v in on) on=1;; off) on=0;; *) echo VLOG:2; exit 0;; esac\n"
	"S=\"/Library/Application Support/Acer5920G/logging-switch\"\n"
	"mp() { mount | sed -n \"s|^/dev/$1 on \\(.*\\) (.*|\\1|p\" | head -1; }\n"
	"by() { case $u in 1) diskutil unmount \"$d\";; 2) umount \"$m\"; rmdir \"$m\";; esac >/dev/null 2>&1; }\n"
	"put() { mkdir -p \"${2%/*}\" && cat \"$1\" > \"$2\" && cmp -s \"$1\" \"$2\"; } 2>/dev/null\n"
	"kput() { (cd \"$1\" && find . -type f ! -name '._*' ! -name .DS_Store) > \"$T/k\" && [ -s \"$T/k\" ] || return 1\n"
	"\twhile read -r f; do put \"$1/$f\" \"$2/$f\" || return 1; done < \"$T/k\"; }\n"
	"exe() { for f in \"$1/Contents/MacOS/\"*; do case $f in */._*) ;; *) [ -f \"$f\" ] && { echo \"$f\"; return; };; esac; done; }\n"
	"same() { local a b; a=`exe \"$1\"`; b=`exe \"$2\"`; [ -n \"$a\" ] && [ -n \"$b\" ] && cmp -s \"$a\" \"$b\"; }\n"
	"new() { [ -s \"$T/oc\" ] && while read -r f; do rm -f \"$m/$f.new\"; done < \"$T/oc\"; rm -f \"$c.new\"; }\n"
	"out() { new; sync; by; [ -d \"$T\" ] && rm -rf \"${T:?}\"; echo \"VLOG:$1\"; exit 0; }\n"
	"T=`mktemp -d /tmp/acer-vlog.XXXXXX` || { echo VLOG:7; exit 0; }\n"
	"r=5; m=\n"
	"for d in \"$@\"; do\n"
	"\tcase $d in disk[0-9]*s[0-9]*) ;; *) continue;; esac\n"
	"\tcase $d in *[!a-z0-9]*) continue;; esac\n"
	"\tm=`mp $d`; u=\n"
	"\tif [ -z \"$m\" ]; then diskutil mount \"$d\" >/dev/null 2>&1; m=`mp $d`; u=1; fi\n"
	"\tif [ -z \"$m\" ]; then\n"
	"\t\tm=/Volumes/EFI-$d; u=2; mkdir \"$m\" 2>/dev/null || { r=8; m=; continue; }\n"
	"\t\tmount -t msdos /dev/$d \"$m\" >/dev/null 2>&1 || { rmdir \"$m\"; r=8; m=; continue; }\n"
	"\tfi\n"
	"\tc=\"$m/EFI/OC/config.plist\"\n"
	"\t[ -f \"$c\" ] && [ -f \"$m/EFI/OC/OpenCore.efi\" ] && break\n"
	"\tby; m=\n"
	"done\n"
	"[ -n \"$m\" ] || { rm -rf \"${T:?}\"; echo \"VLOG:$r\"; exit 0; }\n"
	"trap 'out 7' 1 2 15\n"
	"oc=; tr=; : > \"$T/oc\"\n"
	"for t in \"\" TIGER LEOPARD MOUNTAINLION-ELCAPITAN SIERRA-TAHOE; do\n"
	"\tD=\"$P${t:+/$t}\"; R=\"$P/RELEASE${t:+/$t}\"\n"
	"\t[ -f \"$D/EFI/OC/OpenCore.efi\" ] && [ -f \"$R/EFI/OC/OpenCore.efi\" ] || continue\n"
	"\tif [ $on = 1 ]; then A=$R B=$D; else A=$D B=$R; fi\n"
	"\tif cmp -s \"$m/EFI/OC/OpenCore.efi\" \"$A/EFI/OC/OpenCore.efi\" || cmp -s \"$m/EFI/OC/OpenCore.efi\" \"$B/EFI/OC/OpenCore.efi\"; then\n"
	"\t\toc=\" oc\"; tr=$t\n"
	"\t\t(cd \"$R\" && find EFI -type f -name '*.efi' ! -name '._*') | while read -r f; do\n"
	"\t\t\t[ -f \"$m/$f\" ] && [ -f \"$B/$f\" ] && cmp -s \"$m/$f\" \"$A/$f\" && ! cmp -s \"$A/$f\" \"$B/$f\" && echo \"$f\"\n"
	"\t\tdone > \"$T/oc\"\n"
	"\t\tbreak\n"
	"\tfi\n"
	"done\n"
	"awk '/<dict>/ { b = \"\" } /<key>/ { k = $0; next } k ~ />BundlePath</ { b = $0; sub(/^[^>]*>/, \"\", b); sub(/<.*$/, \"\", b) }\n"
	"\tk ~ />Enabled</ && /<true\\/>/ && b ~ /^[A-Za-z0-9_.-]*\\.kext$/ { print b } { k = \"\" }' \"$c\" | sort -u > \"$T/b\"\n"
	"x=\"|\"; K=\"$P${tr:+/$tr}/EFI/OC/Kexts\"\n"
	"while read -r b; do\n"
	"\tcase $on$b in 1*-dbg.kext) continue;; 1*) n=${b%.kext}-dbg.kext;; 0*-dbg.kext) n=${b%-dbg.kext}.kext;; *) continue;; esac\n"
	"\tk=\"$K\"; [ -d \"$k/$n\" ] || k=\"$P/EFI/OC/Kexts\"\n"
	"\tE=\"$m/EFI/OC/Kexts\"\n"
	"\tif [ -d \"$k/$n\" ] && same \"$E/$b\" \"$k/$b\"; then\n"
	"\t\tsame \"$E/$n\" \"$k/$n\" || kput \"$k/$n\" \"$E/$n\" || { [ $on = 0 ] || rm -rf \"$E/${n:?}\"; out 7; }\n"
	"\telif [ $on = 1 ] || [ -z \"`exe \"$E/$n\"`\" ]; then continue; fi\n"
	"\tx=\"$x$b=$n|\"\n"
	"done < \"$T/b\"\n"
	"awk -v on=$on -v oc=\"$oc\" -v x=\"$x\" '\n"
	"\tfunction val(s) { sub(/^[^>]*>/, \"\", s); sub(/<.*$/, \"\", s); return s }\n"
	"\tfunction put(s) { t = $0; sub(/<.*$/, \"\", t); print t s }\n"
	"\t/<key>/ { k = val($0); if (k == \"Debug\" && !d) d = 1; print; next }\n"
	"\td == 1 && /<\\/dict>/ { d = 2 }\n"
	"\td == 1 && (k == \"AppleDebug\" || k == \"ApplePanic\") && /<(true|false)\\/>/ { put(on ? \"<true/>\" : \"<false/>\"); n++; k = \"\"; next }\n"
	"\td == 1 && k == \"Target\" && /<integer>/ { put(\"<integer>\" (on ? 65 : 0) \"</integer>\"); n++; k = \"\"; next }\n"
	"\td == 1 && k == \"DisplayLevel\" && /<integer>/ { put(\"<integer>\" (on ? \"2147483714\" : \"0\") \"</integer>\"); n++; k = \"\"; next }\n"
	"\tk == \"boot-args\" && /<string/ { j = split(val($0), a, \" \"); s = \"\"; q = 0\n"
	"\t\tfor (i = 1; i <= j; i++) { if (a[i] == \"-v\" || a[i] ~ /^(keepsyms|debug)=/) continue; if (a[i] ~ /^msgbuf=/) q = 1; s = s (s == \"\" ? \"\" : \" \") a[i] }\n"
	"\t\tif (on) s = \"-v keepsyms=1 debug=0x100\" (q ? \"\" : \" msgbuf=1048576\") (s == \"\" ? \"\" : \" \" s)\n"
	"\t\tput(\"<string>\" s \"</string>\"); g++; k = \"\"; next }\n"
	"\tk == \"acer5920g-opencore\" && oc != \"\" { if (on) sub(/ RELEASE</, \" DEBUG<\"); else sub(/ DEBUG</, \" RELEASE<\") }\n"
	"\tk == \"BundlePath\" { b = val($0); i = index(x, \"|\" b \"=\"); if (i) { s = substr(x, i + length(b) + 2); put(\"<string>\" substr(s, 1, index(s, \"|\") - 1) \"</string>\"); k = \"\"; next } }\n"
	"\t{ k = \"\"; print }\n"
	"\tEND { exit !(n == 4 && g == 1) }' \"$c\" > \"$T/new\" || out 3\n"
	"[ \"`tail -n 1 \"$T/new\"`\" = \"</plist>\" ] && [ `wc -l < \"$T/new\"` = `wc -l < \"$c\"` ] || out 3\n"
	"[ ! -x /usr/bin/plutil ] || plutil -lint \"$T/new\" >/dev/null 2>&1 || out 3\n"
	"put \"$T/new\" \"$c.new\" && put \"$c\" \"$m/EFI/OC/config-before-logging.plist\" || out 7\n"
	"while read -r f; do put \"$B/$f\" \"$m/$f.new\" || out 7; done < \"$T/oc\"\n"
	"sync\n"
	"trap '' 1 2 15\n"
	"bad=\n"
	"while read -r f; do mv -f \"$m/$f.new\" \"$m/$f\" && cmp -s \"$B/$f\" \"$m/$f\" || { bad=1; break; }; done < \"$T/oc\"\n"
	"[ -n \"$bad\" ] || { mv -f \"$c.new\" \"$c\" && cmp -s \"$T/new\" \"$c\"; } || bad=1\n"
	"if [ -n \"$bad\" ]; then\n"
	"\tn=7; put \"$m/EFI/OC/config-before-logging.plist\" \"$c\" || n=9\n"
	"\twhile read -r f; do put \"$A/$f\" \"$m/$f\" || n=9; done < \"$T/oc\"\n"
	"\tout $n\n"
	"fi\n"
	"mkdir -p \"${S%/*}\" && echo \"$v `date +%s`\" > \"$S.new\" && chmod 644 \"$S.new\" && mv -f \"$S.new\" \"$S\"\n"
	"[ \"$x\" = \"|\" ] || oc=\"$oc kext\"\n"
	"out \"0$oc\"\n";
static id gVlgSw[3], gVlgRb[3];
static int gVlgOn, gVlgCfg;                       /* how this start was, and what the config says now */
static long cdBoot(void);
static int vlgArg(const char *a) {                /* a word of the boot arguments */
	size_t n = strlen(a);
	for (const char *p = gSys.bootargs; (p = strstr(p, a)) != 0; p += n)
		if ((p == gSys.bootargs || p[-1] == ' ') && (!p[n] || p[n] == ' '))
			return 1;
	return 0;
}
static void vlgRead(void) {
	char b[40] = "";
	gVlgOn = gVlgCfg = vlgArg("-v") && vlgArg("keepsyms=1");   /* Command-V at the picker gives only -v */
	FILE *f = gPreview ? 0 : fopen(VLG_F, "r");
	if (!f)
		return;
	char *g = fgets(b, sizeof(b), f), *t = g ? strchr(b, ' ') : 0;
	fclose(f);
	if (t && cdBoot() && atoi(t + 1) > cdBoot())   /* switched since this start */
		gVlgCfg = !strncmp(b, "on", 2);
}
static void vlgSync(void) {
	for (int m = 0; m < 3; m++) {
		if (!gVlgSw[m])
			continue;
		mLong(gVlgSw[m], "setState:", gVlgCfg);   /* sel-ok: gVlgSw is check()'s NSSwitch (10.15) or NSButton check box (10.0) */
		hide(gVlgRb[m], gVlgCfg == gVlgOn);
	}
}
static void vlgTg(id self, SEL _cmd, id sender) {
	char a[160], out[1500] = "";
	int on = mGetLong(sender, "state") != 0, fix = 0;   /* sel-ok: vlgTg: is wired only to check()'s NSSwitch (10.15) or check box (10.0) */
	const char *say = 0;
	if (gPreview || on == gVlgCfg) {
		if (gPreview)
			note("Preview: logging was not changed.");
		vlgSync();
		return;
	}
	if (efiList() <= 0 || !gEfi[0].boot)
		say = "Logging not changed: the startup disk\xE2\x80\x99s EFI partition was not found.";
	else {
		size_t o = (size_t)snprintf(a, sizeof(a), "logging %s \"" VTD_DIR "\"", on ? "on" : "off");
		for (int i = 0; i < gEfiN && gEfi[i].boot && o + 24 < sizeof(a); i++)
			o += (size_t)snprintf(a + o, sizeof(a) - o, " %s", gEfi[i].id);   /* efiList's ids are checked (efiIdOk) */
		const char *cmd = d7ShCmd(kVlgSh, a), *p;
		int r = cmd ? efiRoot(cmd, out, sizeof(out)) : -1;
		p = r == 0 ? strstr(out, "VLOG:") : 0;
		int c = p ? atoi(p + 5) : -1;
		if (c == 0) {
			gVlgCfg = on;
			say = !on ? "The start is quiet again, with no logs, from the next start." : strstr(p, " oc") ?
				"Start-up text and full logs are on from the next start." :
				"Start-up text is on from the next start. For OpenCore\xE2\x80\x99s log too, install the EFI again.";
		} else if (c == 9) {
			say = "Before you restart, install the EFI again: its files could not be put back.";
			fix = 1;
		} else
			say = r == -128 ? "Logging not changed: no password was given." :
				c == 5 ? "Logging not changed: no EFI of ours is on the startup disk." :
				c == 3 ? "Logging not changed: the EFI\xE2\x80\x99s config is not as Install Acer EFI wrote it." :
				c == 7 ? "Logging not changed: the EFI partition may be full." :
				c == 8 ? "Logging not changed: the EFI partition could not be opened." : "Logging could not be changed.";
	}
	vlgSync();
	done(say);
	if (fix) {                                     /* a line that goes away would not do here */
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		setStr(al, "setMessageText:", "Repair the start-up files before you restart");
		setStr(al, "setInformativeText:", say);
		mGetLong(al, "runModal");
		m0(al, "release");
	}
}
static CGFloat vlgRow(id v, CGFloat x, CGFloat y) {
	int m = (int)(gU - gUIs);
	vlgRead();
	gVlgSw[m] = check(v, R(x - 2, y + 3, COL_W - 104, 18), "Verbose start, full logs", "vlgTg:", 0);
	setStr(gVlgSw[m], "setToolTip:", "Shows text at start-up and logs OpenCore and our drivers. Works from the next start, which is slower.");
	gVlgRb[m] = keep(button(v, R(x + COL_W + (flatBtns() ? 0 : 4) - 96, y, 96, 24), "Restart", "vtdRst:", 0));
	setStr(gVlgRb[m], "setToolTip:", "Restarts this laptop, so the change takes effect.");
	vlgSync();
	return y + 27;
}
