/* nvweb.h (nvweb, 23 Dec 2026): the "NVIDIA Web Driver" switch of the pane, the menu bar app and Install Acer EFI
   (UI-CONTRACT-nvweb.md, nvidia-webdriver.command 1.0). 10.8 - 10.13 on a hackintosh with an NVIDIA graphics card, and
   only where the script is there; on 11+ one line that points to Root Patches. Here: where the script is, what its
   NVWEB: lines say, the words, and the root command. The windows are each app's own.
   Script output is untrusted: words are cut to letters, digits and dots, sentences to printable ASCII, both bounded. */
#ifndef NVWEB_H
#define NVWEB_H
#define NV_LIB "/Library/Application Support/Acer5920G"
#define NV_REL "Extras/nvidia-webdriver/nvidia-webdriver.command"
#define NV_FN __attribute__((unused)) static
extern int atoi(const char *s);
typedef struct {
	int got, dar, nv, sup, avail, inst, other, boot, loaded, cfg, res;   /* got -1: no answer; avail 1 a package here, 2 online; other: the installed one is for another build */
	int run, open;                                                /* a switching runs now; one was started and its end was not seen */
	char build[24], ver[40], why[24], say[2][500];                /* cfg -1: not known; res 1 done, 2 failed (why), 3 cancelled */
} NvWeb;
static NvWeb gNv, gNvRun;                          /* the last status; the switching that runs now */
static char gNvMsg[1200];                          /* how the last switching ended, until the next one or a new opening */

NV_FN int nvRange(int darwin) { return darwin >= 12 && darwin <= 17; }   /* 10.8 - 10.13 */
/* nvgain: does the switch belong here? card: mon_nv_gain(), 1 Maxwell (10.10 on), 2 Pascal (10.12.4 on; the script looks at
   the build). Also where the driver is installed, so that it can be switched off. The script's `show` says the same */
NV_FN int nvHere(int card, int darwin) {
	static const char *const p[4] = {"/Library/Extensions/NVDAStartupWeb.kext", "/System/Library/Extensions/NVDAStartupWeb.kext",
		"/Library/Extensions/GeForceWeb.kext", "/System/Library/Extensions/GeForceWeb.kext"};   /* the last: 10.8 and 10.9 */
	for (int i = 0; i < 4; i++)
		if (access(p[i], 0) == 0)
			return 1;
	return card && darwin >= (card == 2 ? 16 : 14);
}
/* the installed script: staged, else in the installed EFI-Installer copy; also when this user can change the staged one
   (staged without a chown), as root would refuse that */
NV_FN const char *nvPath(void) {
	static const char *const p[2] = {NV_LIB "/nvidia-webdriver/nvidia-webdriver.command", NV_LIB "/EFI-Installer/" NV_REL};
	int b = access(p[1], 4) == 0;
	return access(p[0], 4) == 0 && (!b || access(p[0], 2) != 0) ? p[0] : b ? p[1] : 0;
}
static void nvWord(char *o, size_t n, const char *v) {
	size_t k = 0;
	for (; k + 1 < n && ((*v >= '0' && *v <= '9') || (*v >= 'a' && *v <= 'z') || (*v >= 'A' && *v <= 'Z') || *v == '.' || *v == '_'); v++)
		o[k++] = *v;
	o[k] = 0;
}
/* one line of the script. mach: "this Hackintosh" / "this laptop", for the script's "this Mac" */
NV_FN void nvLine(NvWeb *w, const char *l, const char *mach) {
	const char *v = strchr(l, '=');
	size_t n = 0, k = 0;
	if (!strncmp(l, "NVWEB:", 6)) {
		int yes = v && (v[1] == '1' || v[1] == 'y');   /* the script says 1 / 0, the contract yes / no */
		if (!v++)
			return;
#define NV_IS(s) (!strncmp(l + 6, s "=", sizeof(s)))
		if (NV_IS("darwin")) { w->dar = atoi(v); w->got = 1; }
		else if (NV_IS("build")) nvWord(w->build, sizeof(w->build), v);
		else if (NV_IS("gpu")) w->nv = !strncmp(v, "nvidia", 6);
		else if (NV_IS("supported")) w->sup = yes;
		else if (NV_IS("available")) w->avail = !strncmp(v, "none", 4) ? 0 : strstr(v, "online") ? 2 : 1;
		else if (NV_IS("installed")) {
			w->inst = strncmp(v, "no", 2) != 0;        /* no, none */
			nvWord(w->ver, sizeof(w->ver), w->inst ? v : "");
			w->say[0][0] = w->say[1][0] = 0;       /* that part went well: what it said is no reason */
		} else if (NV_IS("installed_ok")) w->other = v[0] == '0';   /* no line: an older script */
		else if (NV_IS("on_this_boot")) w->boot = yes;
		else if (NV_IS("loaded")) w->loaded = yes;
		else if (NV_IS("config_on")) w->cfg = yes;
		else if (NV_IS("running")) w->run = yes;   /* NV_RUNS */
		else if (NV_IS("result")) {
			w->res = !strncmp(v, "ok", 2) ? 1 : !strncmp(v, "cancel", 6) ? 3 : 2;
			nvWord(w->why, sizeof(w->why), !strncmp(v, "fail:", 5) ? v + 5 : "");
		}
#undef NV_IS
		return;
	}
	while (l[n] && l[n] != '\n') {                 /* a "say" line: a whole sentence, not a tool's own output */
		if (l[n] < ' ' || l[n] > '~')
			return;
		n++;
	}
	if (n < 8 || n > 400 || l[0] == ' ' || l[n - 1] != '.' || !strncmp(l, "installer:", 10) || !strncmp(l, "curl:", 5) ||
		!strncmp(l, "Note:", 5) || !strncmp(l, "On 10.13:", 9) || !strncmp(l + n - 4, " OK.", 4))   /* notes and good news */
		return;
	snprintf(w->say[0], sizeof(w->say[0]), "%s", w->say[1]);   /* the last two are kept */
	for (size_t i = 0; i < n && k + 60 < sizeof(w->say[1]); i++) {
		if (!strncmp(l + i, "this Mac ", 9) || !strncmp(l + i, "this Mac.", 9)) {
			k += (size_t)snprintf(w->say[1] + k, 50, "%.48s", mach);
			i += 7;
		} else if (l[i] == '\'')
			k += (size_t)snprintf(w->say[1] + k, 4, "\xE2\x80\x99");
		else
			w->say[1][k++] = l[i];
	}
	w->say[1][k] = 0;
}

/* what the config says until the restart. Only root can read it, so the switch that was set here is remembered with
   the start time it was set in (the menu bar app's preferences, shared by the pane and the installer). 2 is kept while a
   switching runs, so that an app opened again after it was closed in the middle does not show the old state as sure */
static long nvBootTime(void) {
	long tv[2] = {0, 0};
	size_t n = sizeof(tv);
	return sysctlbyname("kern.boottime", tv, &n, 0, 0) == 0 ? tv[0] : 0;
}
static int nvKept(int set) {                       /* set 0 - 2: keep it; -1: read; -2: forget. Returns 0 - 2, -1: nothing kept */
	CFStringRef k = CFStringCreateWithCString(0, "NvWebSet", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8), s = 0;
	char b[40] = "";
	long t = nvBootTime(), d;
	if (k && a && set >= 0) {
		snprintf(b, sizeof(b), "%d %ld", set, t);
		if ((s = CFStringCreateWithCString(0, b, kCFStringEncodingUTF8)) != 0) {
			CFPreferencesSetAppValue(k, s, a);
			CFPreferencesAppSynchronize(a);
		}
	} else if (k && a && set == -2) {
		CFPreferencesSetAppValue(k, 0, a);
		CFPreferencesAppSynchronize(a);
		set = -1;
	} else if (k && a) {
		CFPreferencesAppSynchronize(a);
		CFTypeRef v = CFPreferencesCopyAppValue(k, a);
		if (v && CFGetTypeID(v) == CFStringGetTypeID())
			CFStringGetCString((CFStringRef)v, b, sizeof(b), kCFStringEncodingUTF8);
		if (v) CFRelease(v);
		d = b[0] && b[1] == ' ' ? atoi(b + 2) - t : 9999;
		set = d > -300 && d < 300 && b[0] >= '0' && b[0] <= '2' ? b[0] - '0' : -1;   /* the clock may have been set since */
	}
	if (s) CFRelease(s);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return set;
}
NV_FN void nvTake(const NvWeb *w) {                /* a status answer is in (main thread) */
	int cfg = w->cfg >= 0 ? w->cfg : nvKept(-1);
	gNv = *w;
	gNv.open = cfg == 2;
	gNv.cfg = cfg == 2 ? -1 : cfg;
	if (!gNv.got)
		gNv.got = -1;
}
NV_FN void nvForget(void) {                        /* another config is in its place */
	gNv.cfg = nvKept(-2);
	gNv.open = 0;
}
NV_FN void nvStart(NvWeb *w) { memset(w, 0, sizeof(*w)); w->cfg = -1; }

NV_FN int nvOn(void) { return gNv.cfg >= 0 ? gNv.cfg : gNv.boot; }
NV_FN int nvPending(void) { return gNv.got > 0 && !gNv.run && (gNv.open || (gNv.cfg >= 0 && gNv.cfg != gNv.boot)); }
static int nvNone(void) { return (!gNv.sup || !gNv.avail) && !gNv.inst && !nvOn(); }
NV_FN int nvCan(void) { return gNv.got > 0 && gNv.nv && !gNv.run && !nvNone() && (gNv.sup || nvOn()); }   /* nvgain: no gain: off only */
NV_FN void nvText(char *b, size_t n) {
	if (gNvMsg[0])
		snprintf(b, n, "%s", gNvMsg);
	else if (!gNv.got)
		snprintf(b, n, "Checking\xE2\x80\xA6");
	else if (gNv.got < 0 || !gNv.nv)
		snprintf(b, n, "The Web Driver can\xE2\x80\x99t be checked right now.");
	else if (gNv.run)
		snprintf(b, n, "The Web Driver is being switched right now. Open this again in a few minutes.");
	else if (gNv.open)
		snprintf(b, n, "The Web Driver was being switched when the window was closed, so it is not known how that ended. Restart to see.");
	else if (nvNone())
		snprintf(b, n, "No Web Driver exists for this macOS build (%s).", gNv.build);
	else if (!gNv.sup && !nvPending())             /* nvgain: installed on a card that gains nothing */
		snprintf(b, n, nvOn() ? "On. Apple\xE2\x80\x99s own driver suits this graphics card better. Switch this off to use it." :
			"Off. Apple\xE2\x80\x99s driver runs the graphics. NVIDIA\xE2\x80\x99s own brings nothing for this card.");
	else if (nvPending())
		snprintf(b, n, "Restart to finish switching the Web Driver.%s", gNv.cfg && gNv.dar == 17 ? " If Security & Privacy "
			"says that software from NVIDIA was blocked, press Allow there first." : "");
	else if (nvOn() && gNv.inst && gNv.other && !gNv.loaded)
		snprintf(b, n, "The installed driver is for another macOS build. %s", gNv.avail ? "Switch it off and on to install the right one." :
			gNv.dar == 12 ? "The driver for this one is not on this disk." : "No Web Driver exists for this one yet.");
	else if (nvOn())
		snprintf(b, n, gNv.loaded ? "On. NVIDIA\xE2\x80\x99s own driver runs the graphics." : "On, but the driver is not running. %s",
			gNv.dar == 17 ? "Look for an Allow button in Security & Privacy, then restart." : "Restart to try again.");
	else
		snprintf(b, n, "Off. Apple\xE2\x80\x99s driver runs the graphics.%s", (gNv.inst && !gNv.other) || !gNv.avail ? "" : gNv.avail == 2 ?
			" Switching it on downloads and installs NVIDIA\xE2\x80\x99s driver." : " Switching it on installs NVIDIA\xE2\x80\x99s driver.");
}
#define NV_OLD11 "Web Drivers stop at macOS 10.13. Use Root Patching for graphics."
NV_FN const char *nvStep(int on) {                 /* while it runs: gNvRun has the lines so far */
	return !gNvRun.got ? "Enter your password when asked\xE2\x80\xA6" : on && !gNvRun.inst ?
		"Installing NVIDIA\xE2\x80\x99s driver. This can take a few minutes\xE2\x80\xA6" : "Changing the start-up settings\xE2\x80\xA6";
}
/* it ended: gNv and gNvMsg from gNvRun. nopw: the password dialog was cancelled. 1 when it was switched */
NV_FN int nvEnd(int on, int nopw) {
	gNvMsg[0] = 0;
	if (gNvRun.res == 1) {
		gNv.open = 0;
		gNv.cfg = nvKept(gNvRun.cfg >= 0 ? gNvRun.cfg : on);
		gNv.inst |= gNvRun.inst;
		if (on)
			gNv.other = 0;                         /* the driver for this build is in now */
		return 1;
	}
	nvKept(gNv.open ? 2 : gNv.cfg >= 0 ? gNv.cfg : -2);   /* not switched: back to what was kept before it */
	if (nopw)
		snprintf(gNvMsg, sizeof(gNvMsg), "Nothing was changed: no password was given.");
	else if (gNvRun.res == 3)
		snprintf(gNvMsg, sizeof(gNvMsg), "Nothing was changed.");
	else if (gNvRun.res == 2 && !strcmp(gNvRun.why, "installer"))
		snprintf(gNvMsg, sizeof(gNvMsg), "That didn\xE2\x80\x99t work. NVIDIA\xE2\x80\x99s installer could not finish. Your settings were not changed.");
	else if (gNvRun.res == 2 && !strcmp(gNvRun.why, "config_missing") && gNvRun.say[1][0])
		snprintf(gNvMsg, sizeof(gNvMsg), "%s", gNvRun.say[1]);   /* the config is gone: what to copy where, and no restart before that */
	else if (gNvRun.res == 2)
		snprintf(gNvMsg, sizeof(gNvMsg), "That didn\xE2\x80\x99t work. %s%s%s%sYour settings were not changed.", gNvRun.say[0],
			gNvRun.say[0][0] ? " " : "", gNvRun.say[1], gNvRun.say[1][0] ? " " : "");
	else if (!gNvRun.got && gNvRun.say[1][0])      /* refused before the script started (SAFE_SCRIPT says why) */
		snprintf(gNvMsg, sizeof(gNvMsg), "That didn\xE2\x80\x99t finish. %s", gNvRun.say[1]);
	else
		snprintf(gNvMsg, sizeof(gNvMsg), "That didn\xE2\x80\x99t finish. Try again in a moment.");
	return 0;
}

/* after status, in the same shell: is a switching still running (the root side goes on when its window is closed)? */
#define NV_RUNS "/bin/ps axww -o command 2>/dev/null | /usr/bin/grep -Eq '[n]vidia-webdriver\\.command (on|off)' && echo NVWEB:running=1"
/* the root side of an installed script. As Collect Logs does (SAFE_SH): run only when no one but root can change it, the
   checkers and download helpers it may run (as root), or a folder above them: owner 0, no group or other write bit (a folder: or
   sticky), no ACL that allows a change, no link. rf is Collect Logs' too (rootfix1): on 10.8 - 10.10 a / that lost its sticky
   bit gets Apple's own root:admin 1775 back, and chk still decides. A clean environment (env -i). 1 when it fitted */
#define NV_Q10 "\?\?\?\?\?\?\?\?\?\?"
NV_FN int nvRoot(char *o, size_t n, const char *path, int on) {
	int k = snprintf(o, n, "( echo NVWEB:darwin=0; s='%s'; "
		"ck() { /bin/ls -ldn \"$1\" 2>/dev/null | ( read m n u r || exit 2; [ \"$u\" = 0 ] || exit 1; "
		"case \"$m\" in $2|$3) ;; *) exit 1;; esac; case \"$m\" in " NV_Q10 "[+@]*) /bin/ls -lde \"$1\" 2>/dev/null | "
		"/usr/bin/grep -Eq '^ *[0-9]+: .* allow .*(write|append|add_|delete|chown|security)' && exit 1;; esac; exit 0 ); }; "
		"rf() { ck \"$z\" 'd\?\?\?\?-\?\?-*' 'd\?\?\?\?\?\?\?\?[tT]*' && return 0; rfo=$(/bin/ls -ldn \"$z\" 2>/dev/null); "
		"echo \"$rfo\" | ( read m n u r || exit 1; [ \"$u\" = 0 ] || exit 1; case \"$m\" in d\?\?\?\?\?\?\?\?[x-]|d\?\?\?\?\?\?\?\?[x-]@) exit 0;; esac; exit 1 ) || return 1; "
		"/usr/bin/chgrp 80 \"$z\" && /bin/chmod 1775 \"$z\" || return 1; g=/Library/Logs/Acer5920G; /bin/mkdir -p $g 2>/dev/null && "
		"[ ! -h $g ] && [ ! -h $g/root-folder-repair.log ] && echo \"$(/bin/date) NVIDIA Web Driver: / set back to Apple's root:admin "
		"drwxrwxr-t (it was: $rfo)\" >> $g/root-folder-repair.log 2>/dev/null; return 0; }; "
		"z=/; case $(/usr/bin/uname -r) in 12.*|13.*|14.*) rf;; esac; "
		"chk() { p=; ck \"$1\" '-\?\?\?\?-\?\?-*' '-\?\?\?\?-\?\?-*' || return 1; p=$1; while [ \"$p\" != \"$z\" ]; do p=${p%%/*}; "
		"[ -n \"$p\" ] || p=/; ck \"$p\" 'd\?\?\?\?-\?\?-*' 'd\?\?\?\?\?\?\?\?[tT]*' || return 1; done; }; "
		"d=${s%%/*}; l='/Library/Application Support'; for f in \"$s\" \"$d/ocvalidate\" \"$d/../Utilities/ocvalidate\" "
		"\"$l/Acer5920G/nvidia-webdriver/ocvalidate\" \"$d/net/netfetch.sh\" \"$d/../net/netfetch.sh\" \"$d/../../net/netfetch.sh\" "
		"\"$l/Acer5920G/net/netfetch.sh\" \"$l/XPSSMC/net/netfetch.sh\" \"$l/LegacySMC/net/netfetch.sh\"; do "
		"[ \"$f\" = \"$s\" ] || [ -e \"$f\" ] || continue; "
		"chk \"$f\" || { case \"$p\" in '') m=\"The file ${f##*/}\";; /) m='The folder /';; *) m=\"The folder ${p##*/}\";; esac; echo \"$m can be changed without an administrator password, so the Web Driver script was not run.\"; "
		"echo NVWEB:result=fail:unsafe; exit 1; }; done; "
		"exec /usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin HOME=\"$HOME\" LANG=en_US.UTF-8 /bin/bash \"$s\" %s --yes )",
		path, on ? "on" : "off");
	return path && !strchr(path, '\'') && k > 0 && (size_t)k < n;
}
#endif
