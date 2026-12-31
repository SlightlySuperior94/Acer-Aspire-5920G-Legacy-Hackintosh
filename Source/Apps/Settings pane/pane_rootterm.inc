/* rootterm2 (24 Dec 2026, 8730G on 10.9.5): the system can refuse its own password box ("Unapproved caller. SecurityAgent may only
   be invoked by Apple software."). Install Acer EFI has the same (rootterm1). The root command first makes the folder ran; when the
   dialog failed, ran is not there and it was no Cancel (-128), nothing has run: the very same command runs from Terminal, where sudo
   asks for the password. In the job's private folder (0700): s.applescript, cmd.sh, run.command; ro and err are the job's output;
   the folder up = Terminal runs it, g = it ended (rc holds its result) or nobody waits any more. @ is the folder. */
#define RT_TERM "#!/bin/sh\n{\n" \
	"D=@\nr=\nw='(-128)'\n" \
	"fin() { trap '' 0 1 2 15; [ -n \"$r\" ] || { r=1; echo \"$w\" >> $D/err; }; echo $r > $D/rc; /bin/mkdir $D/g 2>/dev/null || /bin/rm -rf $D; }\n" \
	"gone() { [ -d $D ] && [ ! -d $D/g ] && return; trap '' 0 1 2 15; /usr/bin/sudo -k; [ -f $D/rc ] || /bin/rm -rf $D\n" \
	"echo; echo 'The AspireSMC pane no longer waits, so nothing was done. You can close this window.'; exit 1; }\n" \
	"/bin/mkdir $D/up 2>/dev/null\ngone\n" \
	"trap fin 0\ntrap 'exit 1' 1 2 15\ncd /\nclear\nc=$(/bin/cat $D/cmd.sh)\n" \
	"echo 'Mac OS X did not show its password box, so the AspireSMC pane asks here instead.'\n" \
	"echo 'Type your login password and press Return. It is not shown while you type.'\n" \
	"echo 'To cancel, press Control-C.'\necho\n" \
	"/usr/bin/sudo -k\n/usr/bin/sudo -v || { w='The password was refused, or this account is not an administrator.'; exit 1; }\n" \
	"trap '' 1 2\ntrap : 15\ngone\necho 'Thank you. Working...'\n" \
	"/usr/bin/sudo /bin/sh -c \"$c\" < /dev/null > $D/ro 2> $D/err\nr=$?\n/usr/bin/sudo -k\n" \
	"echo\necho 'Finished. Go back to the AspireSMC pane. You can close this window.'\nexit\n}\n"
#define RT_CMD "unset SUDO_USER SUDO_COMMAND SUDO_UID SUDO_GID\nPATH=/usr/bin:/bin:/usr/sbin:/sbin\nexport PATH\ntrap '' 1\n"
/* the background jobs' shell: the dialog, then Terminal when it was refused; leaves the result in r. Without up for a minute it
   gives up: g made first, so a late Terminal window does nothing */
#define RT_SH "/usr/bin/osascript @/s.applescript > @/ro 2> @/err; r=$?; " \
	"if [ $r != 0 ] && [ ! -d @/ran ] && ! /usr/bin/grep '(-128)' @/err > /dev/null 2>&1; then " \
	"/bin/chmod 700 @/run.command; if /usr/bin/open -a Terminal @/run.command > /dev/null 2>&1; then i=0; " \
	"while [ ! -d @/up ] && [ $i -lt 60 ]; do i=$((i+1)); sleep 1; done; " \
	"if [ -d @/up ] || ! /bin/mkdir @/g 2>/dev/null; then while [ -d @ ] && [ ! -d @/g ]; do sleep 1; done; " \
	"r=$(/bin/cat @/rc 2>/dev/null); r=${r:-1}; fi; fi; fi"
static char gRtSrc[20000];                     /* the last job's AppleScript */
extern int getpid(void);
static int shSource(const char *cmd, char *src, size_t n);
static void c5RmTmp(const char *d);
/* t with @ = the folder d, into o; 1 = it fits */
static int rtFill(char *o, size_t n, const char *t, const char *d) {
	size_t k = 0, l = strlen(d);
	for (; *t; t++) {
		if (k + l + 1 >= n)
			return 0;
		if (*t == '@') {
			memcpy(o + k, d, l);
			k += l;
		} else
			o[k++] = *t;
	}
	o[k] = 0;
	return 1;
}
static int rtPut(const char *d, const char *name, const char *a, const char *b) {
	char p[300];
	snprintf(p, sizeof(p), "%s/%s", d, name);
	FILE *f = fopen(p, "w");
	if (!f)
		return 0;
	int ok = fputs(a, f) >= 0 && fputs(b, f) >= 0;
	return fclose(f) == 0 && ok;
}
static int rtPrep(const char *d, const char *cmd) {   /* the job's files in its folder; 0 = not one command cut short */
	static char c[13000], t[4000];
	int n = snprintf(c, sizeof(c), "/bin/mkdir %s/ran; %s", d, cmd);
	return n > 0 && n < (int)sizeof(c) && shSource(c, gRtSrc, sizeof(gRtSrc)) && rtFill(t, sizeof(t), RT_TERM, d) &&
		rtPut(d, "s.applescript", gRtSrc, "") && rtPut(d, "cmd.sh", RT_CMD, c) && rtPut(d, "run.command", t, "");
}
static int rtDir(char *d, size_t n) {          /* a new private folder in /tmp */
	for (int i = 0; i < 20; i++) {
		snprintf(d, n, "/tmp/aspire-rt-%u-%d-%d", getuid(), getpid(), i);
		if (mkdir(d, 0700) == 0)
			return 1;
	}
	d[0] = 0;
	return 0;
}
static int rtHas(const char *d, const char *name) {
	char p[300];
	snprintf(p, sizeof(p), "%s/%s", d, name);
	return access(p, 0) == 0;
}
/* efiRoot's jobs (the pane waits for them): Terminal does the job while an alert waits here, so nothing hangs.
   0 done, -128 cancelled, -1 failed */
static int rtAsk(const char *d) {
	char c[400], b[40] = "";
	snprintf(c, sizeof(c), "%s/run.command", d);
	int (*op)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");   /* sym-ok: POSIX, 10.0 */
	int (*fc)(int, int) = (int (*)(int, int))dlsym((void *)-2, "fchmod");   /* sym-ok: POSIX, 10.0 */
	int (*cl)(int) = (int (*)(int))dlsym((void *)-2, "close");   /* sym-ok: POSIX, 10.0 */
	int fd = op && fc && cl ? op(c, 0) : -1, x = fd >= 0 ? fc(fd, 0700) : -1;   /* no shell here: the pane waits for this */
	if (fd >= 0)
		cl(fd);
	if (x || !openWith(c, "Terminal"))
		return -1;
	for (int again = 0; !rtHas(d, "g"); again = 1) {
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		setStr(al, "setMessageText:", again ? "Terminal isn\xE2\x80\x99t finished yet" : "Type your password in Terminal");
		setStr(al, "setInformativeText:", "Mac OS X did not show its password box, so Terminal asks for your password instead. "
			"When Terminal says Finished, click Continue.");
		CFStringRef s = CFStringCreateWithCString(0, "Continue", kCFStringEncodingUTF8);
		m1(al, "addButtonWithTitle:", (id)s);
		CFRelease(s);
		s = CFStringCreateWithCString(0, "Cancel", kCFStringEncodingUTF8);   /* Escape */
		m1(al, "addButtonWithTitle:", (id)s);
		CFRelease(s);
		long k = mGetLong(al, "runModal");
		m0(al, "release");
		if (k != 1000 && !rtHas(d, "ran") && !rtHas(d, "g")) {   /* nothing has run: Terminal's window sees g and stops */
			snprintf(c, sizeof(c), "%s/g", d);
			mkdir(c, 0700);
			return -128;
		}
	}
	snprintf(c, sizeof(c), "%s/rc", d);
	FILE *f = fopen(c, "r");
	int rc = f && fgets(b, sizeof(b), f) ? atoi(b) : 1;
	if (f)
		fclose(f);
	if (rc == 0)
		return 0;
	snprintf(c, sizeof(c), "%s/err", d);
	f = fopen(c, "r");
	while (f && fgets(c, sizeof(c), f))
		if (strstr(c, "(-128)"))
			rc = -128;
	if (f)
		fclose(f);
	return rc == -128 ? -128 : -1;
}
