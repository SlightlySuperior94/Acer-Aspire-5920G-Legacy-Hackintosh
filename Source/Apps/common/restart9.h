/* restart9.h (24 Dec 2026): "Restart first". update-old-macos.command makes /var/run/acer-restart-needed (as root) once an
   Apple update that needs a restart is in; the system empties /var/run at each start. Until then the old system runs on new
   files: on the 8730G (10.9.5, Security Update 2016-004) every password box was refused. While the marker is there, no job
   that needs the password starts. Its second line is the
   start it was made in (kern.bootsessionuuid, 10.9+): a marker from another start does not count, so it can never block for
   good. No times are compared, the clock can jump. The same rule as rsdue() in the scripts (round wfh2-f). */
#ifndef RESTART9_H
#define RESTART9_H
#ifndef RS9_MARK
#define RS9_MARK "/var/run/acer-restart-needed"
#endif
static int rs9Pending(void) {
	if (access(RS9_MARK, 0) != 0)
		return 0;
	char l[200] = "", now[64] = "";                /* l: line 2 */
	size_t n = sizeof(now) - 1;
	FILE *f = fopen(RS9_MARK, "r");
	if (f) {
		int nl = 0, k = 0;
		char c[2];
		while (nl < 2 && fgets(c, 2, f))           /* one character at a time: line 1 can be any length */
			if (c[0] == '\n')
				nl++;
			else if (nl == 1 && k < (int)sizeof(l) - 1)
				l[k++] = c[0];
		fclose(f);
	}
	if (sysctlbyname("kern.bootsessionuuid", now, &n, 0, 0) != 0)
		now[0] = 0;
	return !l[0] || !now[0] || !strcmp(l, now);
}
#ifdef RS9_GO                                         /* RS9_GO: the app's own "restart now" */
/* 1 = a restart is waiting: said, nothing may start */
static int rs9Stop(void) {
	if (!rs9Pending())
		return 0;
	char b[64] = "";                               /* still installing? the marker can come before Apple's installer ends */
	FILE *f = popen("/bin/ps -axww -o command= 2>/dev/null | /usr/bin/grep -c '[u]pdate-old-macos.command'", "r");
	if (f) {
		if (!fgets(b, sizeof(b), f))
			b[0] = 0;
		pclose(f);
	}
	int busy = atoi(b) > 0;
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns(busy ? "An Apple update is still being installed." : "Restart first: an Apple update is waiting for it."));
	m1(al, "setInformativeText:", ns(busy ? "Wait until Legacy Software Update is done, restart, then try again. Nothing was changed. If nothing "
		"has moved there for half an hour, restart from the Apple menu." : "Until the restart, Mac OS X can refuse your password, and what is installed now may not work. "
		"Nothing was changed. Save your work, restart, then try again."));
	m1(al, "addButtonWithTitle:", ns(busy ? "OK" : "Restart"));
	if (busy)
		ask7jEsc(al);
	else
		m1(al, "addButtonWithTitle:", ns("Cancel"));
	long a = mGetLong(al, "runModal");
	m0(al, "release");
	say(busy ? "Not started: an Apple update is still being installed." : "Not started: restart first, an Apple update is waiting for it.");
	if (a == 1000 && !busy)
		RS9_GO;
	return 1;
}
#endif
#endif
