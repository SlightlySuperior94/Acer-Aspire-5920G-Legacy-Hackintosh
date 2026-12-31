/* run_dir.h (c7b): is this still the private folder this run of the app made? macOS clears old folders from /tmp, and once
   the name is free another account could take it. Yes only for a real folder (no link), ours, mode 0700.
   Darwin open flags: O_NONBLOCK 0x4, O_NOFOLLOW 0x100. fstat's struct as in ddc_core.c lockFileOk(); the Linux offsets are
   for the click harness. */
extern void *dlsym(void *handle, const char *symbol);
extern unsigned getuid(void);
static int runDirOk(const char *path) {
	int (*op)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");
	int (*fs)(int, void *) = (int (*)(int, void *))dlsym((void *)-2, "fstat");
	int (*cl)(int) = (int (*)(int))dlsym((void *)-2, "close");
	union { unsigned char b[256]; long long a; } st;
#if defined(__linux__)
	const int mo = sizeof(long) == 8 ? 24 : 16, uo = sizeof(long) == 8 ? 28 : 24, fl = 0x20000 | 0x800;
#elif defined(__arm64__) || defined(__aarch64__)
	const int mo = 4, uo = 16, fl = 0x0004 | 0x0100;
#else
	const int mo = 8, uo = 12, fl = 0x0004 | 0x0100;
#endif
	unsigned short mode = 0;
	unsigned uid = 0;
	int fd, ok;
	if (!path[0] || !op || !fs || !cl || (fd = op(path, fl)) < 0)
		return 0;
	memset(&st, 0, sizeof(st));
	ok = fs(fd, st.b) == 0;
	cl(fd);
	memcpy(&mode, st.b + mo, 2);
	memcpy(&uid, st.b + uo, 4);
	return ok && mode == (0040000 | 0700) && uid == getuid();
}
/* c7c: the same question asked by root, in front of its own command: the password dialog can stay open for days. A real
   folder, ours, 0700 (newer systems add @ or + to the mode); else the command ends there. 0 = it does not fit. */
static int runDirRoot(const char *path, const char *cmd, char *out, size_t n) {
	int k = snprintf(out, n, "( set -- $(/bin/ls -ldn '%s' 2>/dev/null); case \"$1 $3\" in (drwx------*\" %u\") exit 0;; esac; exit 1 ) "
		"|| exit 1; %s", path, getuid(), cmd);
	return k > 0 && (size_t)k < n;
}
