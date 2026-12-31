/* bg_sys7m.h (ui-round 7m-c5, 17 Dec 2026): the "( ... ) &" launchers of the window apps start their /bin/sh on a
   worker thread, so no process starts on the main thread outside a click (open-gate check_open_main2). The command is
   copied into an NSData, bytes as they are (the caller's static buffer can change at once; an NSString could change
   a byte the shell then runs); the worker copies it out again (16 KB, the largest launcher buffer is 12 KB) and runs it. The job itself was already in the background (&): nothing waits.
   Needs gTarget, m0(), C(), S(), memcpy and system(); add {"bgSysWork:", (IMP)bgSysWork} to the app's method table. */
static id bgSysData(const char *cmd) {             /* cmd with its 0, or nil when it is too long */
	size_t n = cmd ? strlen(cmd) + 1 : 0;
	if (!n || n > 16384)
		return 0;
	return ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(C("NSData"), S("dataWithBytes:length:"), cmd, (unsigned long)n);
}
static int bgSysCopy(id d, char *c, size_t cn) {   /* the worker's copy; 0 when it is not a whole command */
	unsigned long n = d ? ((unsigned long (*)(id, SEL))objc_msgSend)(d, S("length")) : 0;
	const char *b = d ? ((const char *(*)(id, SEL))objc_msgSend)(d, S("bytes")) : 0;
	if (!b || !n || n > cn || b[n - 1])
		return 0;
	memcpy(c, b, n);
	return 1;
}
static void bgSysWork(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char c[16384];
	(void)self; (void)_c;
	if (bgSysCopy(arg, c, sizeof(c)))
		system(c);
	m0(pool, "release");
}
static int bgSys(const char *cmd) {                /* 1 when the worker was started */
	id s = gTarget ? bgSysData(cmd) : 0;
	if (!s)
		return 0;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("bgSysWork:"), gTarget, s);
	return 1;
}
/* the root runs' launcher (rootLaunch): the same, and when the shell can't start the worker leaves rc 1 and the g
   folder, so rootPoll ends the run as failed (as system() != 0 did on the main thread) */
extern int mkdir(const char *path, unsigned short mode);
static char gBgRootDir[64];
static volatile int gBgRootStarted;                /* 1 once the worker is about to run the shell (rootAbandon) */
static void bgSysRootWork(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char c[16384], p[96];
	(void)self; (void)_c;
	int ok = bgSysCopy(arg, c, sizeof(c));
	gBgRootStarted = 1;
	ok = ok && system(c) == 0;
	if (!ok && gBgRootDir[0] == '/') {
		snprintf(p, sizeof(p), "%s/rc", gBgRootDir);
		FILE *f = fopen(p, "w");
		if (f) {
			fputs("1\n", f);
			fclose(f);
		}
		snprintf(p, sizeof(p), "%s/g", gBgRootDir);
		mkdir(p, 0700);
	}
	m0(pool, "release");
}
static int bgSysRoot(const char *cmd, const char *dir) {
	id s = dir && gTarget ? bgSysData(cmd) : 0;
	if (!s)
		return 0;
	snprintf(gBgRootDir, sizeof(gBgRootDir), "%s", dir);
	gBgRootStarted = 0;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("bgSysRootWork:"), gTarget, s);
	return 1;
}
