/* mon_istat9.inc - the menus istat8 left out (on request): a weather item, network and disk use per program, disk health.
 * Included by mon_istat.inc after isRowOf / isTemp (patch_istat9.py). Shared as it is by the XPS and E6230 menu apps.
 *
 * Everything is off until its reading is ticked in the pane (MenuItems holds "weather"; the program lists and
 * disk health sit in the Network and Disk menus, which are readings of their own). No root, no timer, no power
 * assertion: the numbers come from isBgWork's worker thread, asked for when a menu opens and while it stays open; only
 * the weather also asks by itself, every 30 minutes while its reading is shown and the screen is on.
 *   network per program  /usr/bin/nettop -P -L 1 (10.7+; the section is left out where nettop has no byte columns)
 *   disk per program     proc_pid_rusage (10.9+), the user's own programs: other users' need root
 *   disk health          Apple's own S.M.A.R.T. plug-ins (ATA 10.4+, NVMe where the driver has one); read only, nothing
 *                        is switched on in the drive; diskutil's own line where neither answers
 *   weather              one HTTPS request to api.open-meteo.com (no key, no account) with a place rounded to 0.1 degree:
 *                        the time zone's own city, or the one picked in the menu; through net/bin/curl (10.4 - 10.14)
 */
struct app_tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; char *tm_zone; };
extern long time(long *t);
extern struct app_tm *localtime_r(const long *t, struct app_tm *out);

/* 0: starts no program and asks nothing outside the laptop. 1 (patch_istat9.py --approved) only with the owner's typed OK:
   nettop, diskutil, curl on isBgWork, and proc_pid_rusage: weather, network and disk use per program */
#define IS9_ASK 1
enum { J9_NET = 3, J9_PROC, J9_SMART, J9_WX, J9_AVRCP };   /* isBgWork's jobs after ps, ps and df */
static CFAbsoluteTime is9At[IS_JOBS];              /* when each job was last asked for */
static volatile unsigned is9Seq[IS_JOBS];          /* results so far (the worker counts up) */
static volatile CFAbsoluteTime is9Done[IS_JOBS];

/* the cities: appended to only (MenuWeatherPlace is the row + 1). lat, lon in tenths */
static const struct { const char *name; short lat, lon; } kIs9City[] = {
	{"Adelaide", -349, 1386}, {"Auckland", -368, 1748},
	{"Berlin", 525, 134}, {"Brisbane", -275, 1530},
	{"Chicago", 419, -876}, {"Darwin", -125, 1308},
	{"Denver", 397, -1050}, {"Dubai", 252, 553},
	{"Hobart", -429, 1473}, {"Hong Kong", 223, 1142},
	{"London", 515, -1}, {"Los Angeles", 341, -1182},
	{"Melbourne", -378, 1450}, {"Mumbai", 191, 729},
	{"New York", 407, -740}, {"Paris", 489, 24},
	{"Perth", -320, 1159}, {"S\xC3\xA3o Paulo", -236, -466},
	{"Shanghai", 312, 1215}, {"Singapore", 14, 1038},
	{"Sydney", -339, 1512}, {"Tokyo", 357, 1397},
	{"Toronto", 437, -794}};
#define IS9_CITIES ((int)(sizeof(kIs9City) / sizeof(kIs9City[0])))
static volatile int is9Place;                      /* the worker's copy of the setting */

/* ---- plain text helpers (no Cocoa: tested on Linux, test_istat9.c) ---- */
/* "-12.34" -> -123 (tenths, rounded); 0 when there is no number */
static int is9Tenths(const char *p, int *out) {
	int neg = 0, v = 0, d = 0, any = 0;
	while (*p == ' ') p++;
	if (*p == '-' || *p == '+') neg = *p++ == '-';
	for (; *p >= '0' && *p <= '9'; p++, any = 1)
		if (v < 10000000) v = v * 10 + (*p - '0');
	if (!any) return 0;
	v *= 10;
	if (*p == '.') {
		p++;
		if (*p >= '0' && *p <= '9') { d = *p++ - '0'; if (*p >= '5' && *p <= '9') d++; }
	}
	*out = neg ? -(v + d) : v + d;
	return 1;
}
static int is9Round(int tenths) { return tenths >= 0 ? (tenths + 5) / 10 : -((-tenths + 5) / 10); }
/* inside JSON object `obj` ("current", "daily"): the value text of `key`, element idx of its array (or the plain value) */
static const char *is9Json(const char *js, const char *obj, const char *key, int idx) {
	char k[64];
	snprintf(k, sizeof(k), "\"%s\":{", obj);
	const char *p = strstr(js, k), *e;
	if (!p) return 0;
	p += strlen(k);
	e = strchr(p, '}');
	snprintf(k, sizeof(k), "\"%s\":", key);
	p = strstr(p, k);
	if (!p || (e && p > e)) return 0;
	p += strlen(k);
	if (*p == '[') {
		p++;
		for (; idx > 0; idx--) {
			while (*p && *p != ',' && *p != ']') p++;
			if (*p != ',') return 0;
			p++;
		}
	} else if (idx)
		return 0;
	return *p && *p != ']' && strncmp(p, "null", 4) ? p : 0;
}
static int is9JNum(const char *js, const char *obj, const char *key, int idx) {   /* tenths, MON_NA */
	const char *p = is9Json(js, obj, key, idx);
	int v;
	return p && is9Tenths(p, &v) ? v : MON_NA;
}
static int is9JClock(const char *js, const char *key, int idx) {   /* "2026-12-24T05:55" -> minutes after midnight */
	const char *p = is9Json(js, "daily", key, idx);
	int h, m;
	return p && strlen(p) > 16 && p[0] == '"' && sscanf(p + 12, "%2d:%2d", &h, &m) == 2 ? h * 60 + m : MON_NA;
}
/* zone.tab's "+DDMM-DDDMM" or "+DDMMSS-DDDMMSS" -> tenths of a degree */
static int is9LatLon(const char *s, int *lat, int *lon) {
	int *o[2] = {lat, lon};
	for (int i = 0; i < 2; i++) {
		int neg = *s == '-', dg = i ? 3 : 2, d = 0, m = 0, n = 0;
		if (*s != '-' && *s != '+') return 0;
		s++;
		for (; s[n] >= '0' && s[n] <= '9'; n++)
			if (n < dg) d = d * 10 + (s[n] - '0');
			else if (n < dg + 2) m = m * 10 + (s[n] - '0');
		if (n < dg + 2 || d > 180 || m > 59) return 0;
		s += n;
		int v = d * 10 + (m + 3) / 6;
		*o[i] = neg ? -v : v;
	}
	return 1;
}
static const char *is9Sky(int code) {              /* WMO weather codes, as Open-Meteo sends them */
	switch (code) {
	case 0: return "Clear";
	case 1: return "Mostly clear";
	case 2: return "Partly cloudy";
	case 3: return "Cloudy";
	case 45: case 48: return "Fog";
	case 51: case 53: case 55: return "Drizzle";
	case 56: case 57: case 66: case 67: return "Freezing rain";
	case 61: case 80: return "Light rain";
	case 63: case 81: return "Rain";
	case 65: case 82: return "Heavy rain";
	case 71: case 73: case 75: case 77: case 85: case 86: return "Snow";
	case 95: case 96: case 97: case 99: return "Thunderstorms";
	}
	return "\xE2\x80\x94";
}
static int is9Wday(int y, int m, int d) {          /* m 0-11; 0 = Sunday (Sakamoto) */
	static const char t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
	if (m < 2) y--;
	return (y + y / 4 - y / 100 + y / 400 + t[m] + d) % 7;
}
/* per-program counters: "bytes since it started" per process, from two results the bytes per second between them */
#define IS9_MAXP 400
typedef struct { int pid; long long b; char name[36]; } Is9P;
typedef struct { Is9P cur[IS9_MAXP]; int n, pid0[IS9_MAXP], n0, top[5], topn, ready, bad, none; long long b0[IS9_MAXP], rate[IS9_MAXP];
	double at; unsigned seq; } Is9Use;
static Is9Use is9Net, is9Dsk;
static long long is9Bytes(const char *p) {         /* "123456", or "1.2 MiB" from a nettop that rounds */
	long long v = 0;
	int f = 0, any = 0;
	while (*p == ' ' || *p == '"') p++;
	for (; *p >= '0' && *p <= '9'; p++, any = 1) v = v * 10 + (*p - '0');
	if (!any) return 0;
	if (*p == '.') { p++; if (*p >= '0' && *p <= '9') f = *p - '0'; while (*p >= '0' && *p <= '9') p++; }
	while (*p == ' ') p++;
	int s = *p == 'K' || *p == 'k' ? 10 : *p == 'M' ? 20 : *p == 'G' ? 30 : 0;
	return (v << s) + (s ? ((long long)f << s) / 10 : 0);
}
static int is9Cols(char *line, char **c, int max) {   /* splits at the commas */
	int n = 0;
	char *p = line;
	while (n < max) {
		c[n++] = p;
		p = strchr(p, ',');
		if (!p) break;
		*p++ = 0;
	}
	return n;
}
static void is9Add(Is9Use *u, int pid, const char *name, long long b) {
	if (pid <= 0 && strcmp(name, "kernel_task")) return;
	for (int i = 0; i < u->n; i++)
		if (u->cur[i].pid == pid) { u->cur[i].b += b; return; }
	if (u->n >= IS9_MAXP) return;
	Is9P *p = &u->cur[u->n++];
	p->pid = pid;
	p->b = b;
	snprintf(p->name, sizeof(p->name), "%s", !strcmp(name, "kernel_task") ? "System (kernel)" :
		!strcmp(name, "Acer5920GMonitor") ? "AspireSMC" : name);
}
/* txt: nettop's CSV (net) or "bytes pid name" lines; at: when it was taken */
static void is9Take(Is9Use *u, const char *txt, int net, double at) {
	char line[512], *c[40];
	const char *pos = txt;
	int ci = -1, co = -1, ln = 0;
	u->n0 = u->n;
	for (int i = 0; i < u->n; i++) { u->pid0[i] = u->cur[i].pid; u->b0[i] = u->cur[i].b; }
	u->n = 0;
	while (isGets(line, sizeof(line), &pos)) {
		size_t l = strlen(line);
		if (l && line[l - 1] == '\n') line[l - 1] = 0;
		if (!net) {
			long long b;
			int pid;
			char nm[64];
			if (sscanf(line, "%lld %d %63[^\n]", &b, &pid, nm) == 3) is9Add(u, pid, nm, b);
			continue;
		}
		int n = is9Cols(line, c, 40);
		if (!ln++) {                               /* the heading: the columns by name (they differ between systems) */
			for (int i = 0; i < n; i++) {
				if (!strcmp(c[i], "bytes_in")) ci = i;
				if (!strcmp(c[i], "bytes_out")) co = i;
			}
			if (ci < 0 || co < 0) break;
			continue;
		}
		if (n < 3 || ci >= n || co >= n) continue;
		char *dot = strrchr(c[1], '.');            /* "Google Chrome H.1234" */
		if (!dot || dot == c[1]) continue;
		*dot = 0;
		is9Add(u, (int)atoll(dot + 1), c[1], is9Bytes(c[ci]) + is9Bytes(c[co]));
	}
	if (net && !ln) {                              /* istat9b: stopped by its time limit; the next look may do better */
		if (++u->none >= 3) u->bad = 1;            /* revc10b: three in a row: this nettop has no list */
		return;
	}
	if (net) u->none = 0;
	if (net && (ci < 0 || co < 0)) { u->bad = 1; return; }
	double dt = at - u->at;
	u->at = at;
	u->ready = u->n0 > 0 && dt > 0.4 && dt < 30.0;   /* an older sample says nothing about now */
	u->topn = 0;
	for (int i = 0; i < u->n; i++) {
		long long r = 0;
		for (int j = 0; u->ready && j < u->n0; j++)
			if (u->pid0[j] == u->cur[i].pid) {
				if (u->cur[i].b > u->b0[j]) r = (long long)((double)(u->cur[i].b - u->b0[j]) / dt);
				break;
			}
		u->rate[i] = r;
		if (r <= 0) continue;
		int k = u->topn;                           /* the five biggest, biggest first */
		while (k > 0 && u->rate[u->top[k - 1]] < r) k--;
		if (k >= 5) continue;
		if (u->topn < 5) u->topn++;
		for (int j = u->topn - 1; j > k; j--) u->top[j] = u->top[j - 1];
		u->top[k] = i;
	}
}

/* ---- the worker's part: isBgWork runs each command is9Step names and hands its output back in is9Raw ---- */
static char is9Raw[49152];
static void is9Put(char *o, size_t n, size_t *at, const char *a, const char *b) {   /* "a\tb\n" */
	if (*at + strlen(a) + strlen(b) + 3 < n)
		*at += (size_t)snprintf(o + *at, n - *at, "%s\t%s\n", a, b);
}
typedef int (*Is9Rusage)(int pid, int flavor, void *buf);
static Is9Rusage is9Ru(void) {                     /* 10.9+ */
	static Is9Rusage fn;
	static int tried;
	if (!tried) {
		fn = darwinMajor() >= 13 ? (Is9Rusage)cam7Sym("proc_pid_rusage") : 0;
		tried = 1;
	}
	return fn;
}
static void is9Disk(char *o, size_t n) {           /* ps's "pid name" lines -> "bytes pid name", this user's programs */
	const char *pos = is9Raw;
	char line[256], nm[64];
	size_t at = 0;
	Is9Rusage fn = is9Ru();
	while (fn && isGets(line, sizeof(line), &pos)) {
		unsigned long long r[40];                  /* rusage_info_v2: 160 bytes, read at 144, written at 152 */
		int pid;
		if (sscanf(line, " %d %63[^\n]", &pid, nm) != 2) continue;
		memset(r, 0, sizeof(r));
		if (fn(pid, 2, r) != 0) continue;
		if (at + 110 < n) at += (size_t)snprintf(o + at, n - at, "%lld %d %s\n", (long long)(r[18] + r[19]), pid, nm);
	}
}
/* S.M.A.R.T. through the drive's own IOKit plug-in (COM: slot 1 QueryInterface, 3 Release, 4 version + revision) */
#define IS9_SLOT(o, i) (((void **)*(void **)(o))[i])
static void *is9Smart(io_object_t e, int nvme) {
	CFUUIDRef type = nvme ? cam7Uuid(0, 0xAA, 0x0F, 0xA6, 0xF9, 0xC2, 0xD6, 0x45, 0x7F, 0xB1, 0x0B, 0x59, 0xA1, 0x32, 0x53, 0x29, 0x2F) :
		cam7Uuid(0, 0x24, 0x51, 0x4B, 0x7A, 0x28, 0x04, 0x11, 0xD6, 0x8A, 0x02, 0x00, 0x30, 0x65, 0x70, 0x48, 0x66);
	CFUUIDRef plug = cam7Uuid(0, 0xC2, 0x44, 0xE8, 0x58, 0x10, 0x9C, 0x11, 0xD4, 0x91, 0xD4, 0x00, 0x50, 0xE4, 0xC6, 0x42, 0x6F);
	static const CamdIID ata = {{0x08, 0xAB, 0xE2, 0x1C, 0x20, 0xD4, 0x11, 0xD6, 0x8D, 0xF6, 0x00, 0x03, 0x93, 0x5A, 0x76, 0xB2}},
		nv = {{0xCC, 0xD1, 0xDB, 0x19, 0xFD, 0x9A, 0x4D, 0xAF, 0xBF, 0x95, 0x12, 0x45, 0x4B, 0x23, 0x0A, 0xB6}};
	void **pl = 0, *s = 0;
	SInt32 score = 0;
	if (cam7Plug(e, type, plug, (void ***)&pl, &score) != 0 || !pl) return 0;
	long hr = (int)((CamdQIFn)IS9_SLOT(pl, 1))(pl, nvme ? nv : ata, &s);
	((CamdRelFn)IS9_SLOT(pl, 3))(pl);
	return hr == 0 ? s : 0;
}
static int is9Flag(io_object_t e, const char *key) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = k ? IORegistryEntryCreateCFProperty(e, k, 0, 0) : 0;
	int y = v && (CFGetTypeID(v) != CFBooleanGetTypeID() || CFBooleanGetValue((CFBooleanRef)v));
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	return y;
}
static void is9Chars(io_object_t e, const char *key, char *o, size_t n) {   /* a string of "Device Characteristics" */
	CFStringRef d = CFStringCreateWithCString(0, "Device Characteristics", kCFStringEncodingUTF8);
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef c = d ? IORegistryEntryCreateCFProperty(e, d, 0, 0) : 0;
	const void *v = c && k && CFGetTypeID(c) == CFDictionaryGetTypeID() ? CFDictionaryGetValue((CFDictionaryRef)c, k) : 0;
	o[0] = 0;
	if (v && CFGetTypeID(v) == CFStringGetTypeID() && !CFStringGetCString((CFStringRef)v, o, (CFIndex)n, kCFStringEncodingUTF8))
		o[0] = 0;
	if (c) CFRelease(c);
	if (d) CFRelease(d);
	if (k) CFRelease(k);
	size_t l = strlen(o), b = 0;
	while (l && o[l - 1] == ' ') o[--l] = 0;
	while (o[b] == ' ') b++;
	if (b)
		for (size_t i = 0; i <= l - b; i++) o[i] = o[i + b];
}
static unsigned long long is9Le(const unsigned char *p, int n) {
	unsigned long long v = 0;
	while (n > 0) v = v << 8 | p[--n];
	return v;
}
/* the rows for one drive from its 512 bytes; st: 1 passing, 0 failing, -1 not told */
static void is9SmartRows(const unsigned char *d, int nvme, int ssd, int st, char *o, size_t n, size_t *at) {
	char t[64];
	int temp = 0, life = -1, bad = -1, wait = 0;
	unsigned long long hours = 0, wrote = 0, cyc = 0;
	if (nvme && d) {
		if (st < 0) st = !(d[0] & 0x1D);           /* spare low, unreliable, read only, backup failed: not the warm bit */
		temp = (int)is9Le(d + 1, 2) - 273;
		life = d[5] >= 100 ? 0 : 100 - d[5];
		wrote = is9Le(d + 48, 8);
		wrote = wrote < 1ULL << 44 ? wrote * 512000ULL : 0;
		cyc = is9Le(d + 112, 8);
		hours = is9Le(d + 128, 8);
	} else if (d)
		for (int i = 0; i < 30; i++) {
			const unsigned char *a = d + 2 + i * 12;
			switch (a[0]) {
			case 194: temp = a[5]; break;
			case 190: if (!temp) temp = a[5]; break;
			case 9: hours = is9Le(a + 5, 4) & 0xFFFFFF; break;
			case 12: cyc = is9Le(a + 5, 4); break;
			case 5: bad = (int)(is9Le(a + 5, 2)); break;
			case 197: wait = (int)(is9Le(a + 5, 2)); break;
			case 177: case 202: case 231: case 233:   /* the makers' life-left values, 100 when new */
				if (ssd && a[3] > 0 && a[3] <= 100 && (life < 0 || a[3] < life)) life = a[3];
				break;
			}
		}
	is9Put(o, n, at, "Health", st == 0 ? "Failing: back up now" : st < 0 ? "\xE2\x80\x94" : wait > 0 ? "Fair: back up soon" : "Good");
	if (temp > 0 && temp < 100) { snprintf(t, sizeof(t), "%d", temp); is9Put(o, n, at, "~t", t); }
	if (life >= 0) { snprintf(t, sizeof(t), "%d %%", life); is9Put(o, n, at, "Life left", t); }
	if (bad > 0) { snprintf(t, sizeof(t), "%d", bad); is9Put(o, n, at, "Bad spots replaced", t); }
	if (wait > 0) { snprintf(t, sizeof(t), "%d", wait); is9Put(o, n, at, "Bad spots waiting", t); }
	if (wrote > 0) { mon_bytes((long long)wrote, t, sizeof(t)); is9Put(o, n, at, "Written so far", t); }
	if (hours > 0 && hours < 200000) {
		if (hours < 72) snprintf(t, sizeof(t), "%d hours", (int)hours);
		else snprintf(t, sizeof(t), "%d days", (int)(hours / 24));
		is9Put(o, n, at, "Time in use", t);
	}
	if (cyc > 0 && cyc < 1000000) { snprintf(t, sizeof(t), "%d", (int)cyc); is9Put(o, n, at, "Times switched on", t); }
}
/* what a drive has read and written so far; -1 not told. Asks the system's counters, never the drive */
extern CFTypeRef IORegistryEntrySearchCFProperty(io_object_t entry, const char *plane, CFStringRef key, CFAllocatorRef a,
	unsigned int options);
static long long is9Moved(io_object_t e) {
	CFStringRef ks = CFStringCreateWithCString(0, "Statistics", kCFStringEncodingUTF8);
	CFTypeRef d = ks ? IORegistryEntrySearchCFProperty(e, "IOService", ks, 0, 1 /* recursively */) : 0;
	long long tot = -1;
	if (d && CFGetTypeID(d) == CFDictionaryGetTypeID())
		for (int j = 0; j < 2; j++) {
			CFStringRef k = CFStringCreateWithCString(0, j ? "Bytes (Write)" : "Bytes (Read)", kCFStringEncodingUTF8);
			const void *v = k ? CFDictionaryGetValue((CFDictionaryRef)d, k) : 0;
			long long x = 0;
			if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &x))
				tot = (tot < 0 ? 0 : tot) + x;
			if (k) CFRelease(k);
		}
	if (d) CFRelease(d);
	if (ks) CFRelease(ks);
	return tot;
}
/* up to four drives and what each last answered. A drive is asked only when it moved data within the last 10 seconds, so
   it is awake already (no system lets one spin down sooner than a minute); a resting one keeps its last answer */
static struct { char nm[80]; long long moved; CFAbsoluteTime seen, read; char txt[512]; } is9Hd[4];
static int is9Awake(int i, long long moved, CFAbsoluteTime now) {
	int y = is9Hd[i].seen > 0 && now >= is9Hd[i].seen && now - is9Hd[i].seen < 10.0 && moved > is9Hd[i].moved && is9Hd[i].moved >= 0;
	is9Hd[i].moved = moved;
	is9Hd[i].seen = now;
	return y && (!is9Hd[i].read || now < is9Hd[i].read || now - is9Hd[i].read > 300.0);
}
static int is9Health(char *o, size_t n) {          /* 1: no drive answers by itself, ask diskutil */
	io_object_t it = 0, e;
	int i = 0, told = 0, ask = 0;
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	if (IOServiceGetMatchingServices(0, IOServiceMatching("IOBlockStorageDevice"), &it) == 0 && it) {
		while ((e = IOIteratorNext(it))) {
			int nvme = is9Flag(e, "NVMe SMART Capable");
			if (i < 4 && (nvme || is9Flag(e, "SMART Capable") || IOObjectConformsTo(e, "IOATABlockStorageDevice"))) {
				char nm[80], med[32];
				is9Chars(e, "Product Name", nm, sizeof(nm));
				if (strcmp(nm, is9Hd[i].nm)) {         /* another drive in this place */
					memset(&is9Hd[i], 0, sizeof(is9Hd[i]));
					snprintf(is9Hd[i].nm, sizeof(is9Hd[i].nm), "%s", nm);
				}
				if (is9Awake(i, is9Moved(e), now)) {
					unsigned char d[512], over = 0;
					int ok = 0, st = -1;
					void *s = is9Smart(e, nvme);
					is9Hd[i].read = now;
					memset(d, 0, sizeof(d));
					if (s && nvme)
						ok = ((int (*)(void *, void *))IS9_SLOT(s, 5))(s, d) == 0;
					else if (s) {
						if (((int (*)(void *, unsigned char *))IS9_SLOT(s, 7))(s, &over) == 0) st = !over;
						ok = ((int (*)(void *, void *))IS9_SLOT(s, 9))(s, d) == 0;
					}
					if (s) ((CamdRelFn)IS9_SLOT(s, 3))(s);
					if (ok || st >= 0) {
						size_t at = 0;
						is9Chars(e, "Medium Type", med, sizeof(med));
						is9Put(is9Hd[i].txt, sizeof(is9Hd[i].txt), &at, "Drive", nm[0] ? nm : nvme ? "NVMe drive" : "Drive");
						is9SmartRows(ok ? d : 0, nvme, !strncmp(med, "Solid", 5), st, is9Hd[i].txt, sizeof(is9Hd[i].txt), &at);
					} else if (i == 0) ask = 1;
				}
				i++;
			}
			IOObjectRelease(e);
		}
		IOObjectRelease(it);
	}
	size_t at = 0;
	for (int k = 0; k < i; k++) {
		size_t l = strlen(is9Hd[k].txt);
		if (l && at + l + 1 < n) {
			memcpy(o + at, is9Hd[k].txt, l + 1);
			at += l;
			told = 1;
		}
	}
	return ask && !told;
}
static void is9HealthText(char *o, size_t n) {     /* no plug-in answered: diskutil's own line */
	size_t at = 0;
	const char *p = strstr(is9Raw, "SMART Status:");
	if (!p) p = strstr(is9Raw, "S.M.A.R.T. Status:");
	if (!p) return;
	p = strstr(p, "Status:") + 7;
	while (*p == ' ') p++;
	if (!strncmp(p, "Verified", 8)) is9Put(is9Hd[0].txt, sizeof(is9Hd[0].txt), &at, "Health", "Good");
	else if (!strncmp(p, "Fail", 4) || !strncmp(p, "About", 5)) is9Put(is9Hd[0].txt, sizeof(is9Hd[0].txt), &at, "Health", "Failing: back up now");
	snprintf(o, n, "%s", is9Hd[0].txt);
}
/* the weather's request; o gets the place's name first ("?" when there is none). zone: is9Raw holds zone.tab's row */
static const char *is9WxCmd(int zone, char *cmd, size_t cn, char *o, size_t n) {
	char name[64], la[16], lo[16];
	int lat = 0, lon = 0, p = is9Place;
	if (!zone && p > 0 && p <= IS9_CITIES) {
		snprintf(name, sizeof(name), "%s", kIs9City[p - 1].name);
		lat = kIs9City[p - 1].lat;
		lon = kIs9City[p - 1].lon;
	} else if (!zone)                              /* the time zone's own city, from the system's list */
		return "LC_ALL=C; Z=$(/bin/ls -l /etc/localtime | /usr/bin/sed 's/.*zoneinfo[^\\/]*\\///'); "
			"/usr/bin/awk -v z=\"$Z\" '$3 == z { print $2, $3; exit }' /usr/share/zoneinfo/zone.tab 2>/dev/null";
	else {
		char co[32] = "", z[64] = "";
		if (sscanf(is9Raw, "%31s %63s", co, z) != 2 || !is9LatLon(co, &lat, &lon)) {
			snprintf(o, n, "?\n");
			return 0;
		}
		char *s = strrchr(z, '/');
		snprintf(name, sizeof(name), "%s", s ? s + 1 : z);
		for (char *q = name; *q; q++)
			if (*q == '_') *q = ' ';
	}
	snprintf(la, sizeof(la), "%s%d.%d", lat < 0 ? "-" : "", (lat < 0 ? -lat : lat) / 10, (lat < 0 ? -lat : lat) % 10);
	snprintf(lo, sizeof(lo), "%s%d.%d", lon < 0 ? "-" : "", (lon < 0 ? -lon : lon) / 10, (lon < 0 ? -lon : lon) % 10);
	snprintf(o, n, "%s\n", name);
	snprintf(cmd, cn, "c=/usr/bin/curl; for d in Acer5920G XPSSMC LegacySMC; do "
		"f=\"/Library/Application Support/$d/net/bin/curl\"; [ -x \"$f\" ] && c=$f && break; done; "
		"\"$c\" -s -f -m 10 'https://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s"
		"&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,weather_code&hourly=temperature_2m"
		"&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
		"&timezone=auto&forecast_days=6&forecast_hours=24' 2>/dev/null </dev/null", la, lo);
	return cmd;
}
/* job k: the next command to run, 0 when the result is whole in o. step 0 first; later steps find the last command's
   output in is9Raw */
static const char *is9Step(int k, int step, char *cmd, size_t cn, char *o, size_t n) {
	if (!step) o[0] = 0;
	if (k == J9_AVRCP)                             /* pods20: the user's own AVRCPAgent; blued starts it again */
		return step ? 0 : "/usr/bin/killall AVRCPAgent 2>/dev/null";
	if (!IS9_ASK) {                                /* only the drive's own answer, no command */
		if (k == J9_SMART) is9Health(o, n);
		return 0;
	}
	switch (k) {
	case J9_NET:                                   /* never longer than 5 s: a nettop that hangs would hold the worker */
		if (!step)
			return "n() { /usr/bin/nettop -P -L 1 \"$@\" </dev/null 2>/dev/null & p=$!; (sleep 5; kill $p) >/dev/null 2>&1 & "
				"k=$!; wait $p; r=$?; kill $k 2>/dev/null; return $r; }; n -t external || { [ $? -lt 128 ] && n; }";
		snprintf(o, n, "%s", is9Raw);
		return 0;
	case J9_PROC:
		if (!step) return "LC_ALL=C /bin/ps -xco pid,comm 2>/dev/null";
		is9Disk(o, n);
		return 0;
	case J9_SMART:
		if (!step) return is9Health(o, n) ? "LC_ALL=C /usr/sbin/diskutil info disk0 2>/dev/null" : 0;
		is9HealthText(o, n);
		return 0;
	case J9_WX:
		if (!step) return is9WxCmd(0, cmd, cn, o, n);
		if (!o[0]) return is9WxCmd(1, cmd, cn, o, n);   /* o is empty: that was the look-up of the zone's city */
		if (o[0] != '?') {
			size_t l = strlen(o);
			snprintf(o + l, n - l, "%s", is9Raw);
		}
		return 0;
	}
	return 0;
}

/* ---- when to ask (main thread) ---- */
static int is9Stale(int k, double s) {             /* 1 at most every s seconds */
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	if (is9At[k] && now >= is9At[k] && now - is9At[k] < s) return 0;
	is9At[k] = now;
	return 1;
}
static int is9HasNettop(void) {
	static int y = -1;
	if (!IS9_ASK) return 0;
	if (y < 0) y = !isClassic() && darwinMajor() >= 11 && access("/usr/bin/nettop", 1) == 0;
	return y && !is9Net.bad;
}
static int is9HasDisk(void) { return !isClassic() && is9Ru() != 0; }
static struct { char place[48]; int ok, none, temp, feels, hum, wind, code, hour[24], nh, rise, set, day[6], hi[6], lo[6], rain[6], nd;
	int y, mo, d, tried; unsigned seq; CFAbsoluteTime at; } is9W;
static int is9Mask(int mid) {
	int m = 0;
	if (mid == RD_DISK) {
		if (is9HasDisk()) m |= 1 << J9_PROC;
		m |= 1 << J9_SMART;                        /* looks at the counters; a drive itself at most every 5 minutes */
	} else if (mid == RD_NETWORK) {
		if (is9HasNettop() && is9Stale(J9_NET, 3.5)) m |= 1 << J9_NET;
	} else if (mid == RD_WEATHER) {
		is9Place = mon_pref_get_int("MenuWeatherPlace", 0, IS9_CITIES, 0);
		double old = CFAbsoluteTimeGetCurrent() - is9W.at;   /* a good answer lasts 30 minutes */
		if (IS9_ASK && !(is9W.ok && old >= 0 && old < 1800.0) && is9Stale(J9_WX, 60.0)) m |= 1 << J9_WX;
	}
	return m;
}
static void is9WxTake(void) {                      /* a new answer into is9W; the last good one stays when there is none */
	if (is9W.seq == is9Seq[J9_WX] || isCur[J9_WX] < 0) return;
	const char *t = isOut[J9_WX][isCur[J9_WX]], *js = strchr(t, '\n');
	is9W.seq = is9Seq[J9_WX];
	is9W.tried = 1;
	is9W.none = t[0] == '?';
	if (is9W.none || !js) { is9W.ok = 0; return; }
	size_t l = (size_t)(js - t);
	char place[48];
	if (l >= sizeof(place)) l = sizeof(place) - 1;
	memcpy(place, t, l);
	place[l] = 0;
	int temp = is9JNum(js, "current", "temperature_2m", 0);
	if (temp == MON_NA) {
		if (strcmp(place, is9W.place)) is9W.ok = 0;   /* never another place's weather under this name */
		snprintf(is9W.place, sizeof(is9W.place), "%s", place);
		return;
	}
	snprintf(is9W.place, sizeof(is9W.place), "%s", place);
	is9W.temp = temp;
	is9W.feels = is9JNum(js, "current", "apparent_temperature", 0);
	is9W.hum = is9JNum(js, "current", "relative_humidity_2m", 0);
	is9W.wind = is9JNum(js, "current", "wind_speed_10m", 0);
	int c = is9JNum(js, "current", "weather_code", 0);
	is9W.code = c == MON_NA ? -1 : c / 10;
	for (is9W.nh = 0; is9W.nh < 24; is9W.nh++) {
		int v = is9JNum(js, "hourly", "temperature_2m", is9W.nh);
		if (v == MON_NA) break;
		is9W.hour[is9W.nh] = v;
	}
	is9W.rise = is9JClock(js, "sunrise", 0);
	is9W.set = is9JClock(js, "sunset", 0);
	const char *dt = is9Json(js, "daily", "time", 0);
	if (!dt || sscanf(dt, "\"%4d-%2d-%2d", &is9W.y, &is9W.mo, &is9W.d) != 3) is9W.y = 0;
	for (is9W.nd = 0; is9W.y && is9W.nd < 6; is9W.nd++) {
		int i = is9W.nd, h = is9JNum(js, "daily", "temperature_2m_max", i), lw = is9JNum(js, "daily", "temperature_2m_min", i);
		if (h == MON_NA || lw == MON_NA) break;
		is9W.hi[i] = h;
		is9W.lo[i] = lw;
		c = is9JNum(js, "daily", "weather_code", i);
		is9W.day[i] = c == MON_NA ? -1 : c / 10;
		is9W.rain[i] = is9JNum(js, "daily", "precipitation_probability_max", i);
	}
	is9W.at = is9Done[J9_WX];
	is9W.ok = 1;
}
static void isStart(int m);
static void launchBundle(const char *bid, const char *fallback);
/* from rdValue: the weather for the bar; asks again after 30 minutes (5 when it failed), never while the screen sleeps */
static int is9WxNow(void) {
	is9WxTake();
	is9Place = mon_pref_get_int("MenuWeatherPlace", 0, IS9_CITIES, 0);
	double old = CFAbsoluteTimeGetCurrent() - is9W.at;   /* istat9g: a good answer lasts 30 minutes, a failed try 5 */
	if (IS9_ASK && !gScreensAsleep && gTarget && !(is9W.ok && old >= 0 && old < 1800.0) && is9Stale(J9_WX, is9W.tried ? 300.0 : 60.0)) isStart(1 << J9_WX);
	if (is9W.ok && CFAbsoluteTimeGetCurrent() - is9W.at > 3 * 3600.0) return MON_NA;   /* too old to show as now */
	return is9W.ok ? is9W.temp : MON_NA;
}

static int is9WxPic(void) {                        /* the bar's icon: 0 sun, 1 sun and cloud, 2 cloud, 3 rain or snow */
	return !is9W.ok ? 2 : is9W.code < 0 || is9W.code == 3 || is9W.code == 45 || is9W.code == 48 ? 2 : is9W.code == 0 ? 0 :
		is9W.code < 3 ? 1 : 3;
}

/* ---- the system's own date and time habits ---- */
static CFTypeRef is9Global(const char *key) {      /* +1, or 0 */
	CFStringRef *any = (CFStringRef *)cam7Sym("kCFPreferencesAnyApplication");
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = any && k ? CFPreferencesCopyAppValue(k, *any) : 0;
	if (k) CFRelease(k);
	return v;
}
static int is9Truth(const char *key) {
	CFTypeRef v = is9Global(key);
	int y = v && CFGetTypeID(v) == CFBooleanGetTypeID() && CFBooleanGetValue((CFBooleanRef)v);
	if (v) CFRelease(v);
	return y;
}
static int is9InList(const char *list, const char *cc) { return cc[0] && strstr(list, cc) != 0; }
static struct { char cc[4]; int h24, us; } is9L;
static void is9Locale(void) {                      /* read when a menu opens */
	char b[64] = "";
	CFTypeRef v = is9Global("AppleLocale");
	if (v && CFGetTypeID(v) == CFStringGetTypeID()) CFStringGetCString((CFStringRef)v, b, sizeof(b), kCFStringEncodingUTF8);
	if (v) CFRelease(v);
	char *at = strchr(b, '@');
	if (at) *at = 0;
	char *u = strrchr(b, '_');
	snprintf(is9L.cc, sizeof(is9L.cc), "%s", u && strlen(u + 1) == 2 ? u + 1 : "");
	is9L.us = !strcmp(is9L.cc, "US");
	is9L.h24 = !is9InList("US CA AU NZ IN PH PK MY EG SA CO MX", is9L.cc);
	if (!is9L.cc[0]) is9L.h24 = 0;
	if (is9Truth("AppleICUForce24HourTime")) is9L.h24 = 1;
	if (is9Truth("AppleICUForce12HourTime")) is9L.h24 = 0;
}
static const char *const is9Day[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static void is9Hm(int min, char *o, size_t n) {    /* minutes after midnight, as the system shows them */
	int h = min / 60 % 24, m = min % 60;
	if (is9L.h24) snprintf(o, n, "%02d:%02d", h, m);
	else snprintf(o, n, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h < 12 ? "AM" : "PM");
}

/* ---- the menus ---- */
static void is9Uses(id m, int net) {               /* five programs; the rows are always there, so the menu keeps its size */
	Is9Use *u = net ? &is9Net : &is9Dsk;
	int k = net ? J9_NET : J9_PROC;
	if (net ? !is9HasNettop() : !is9HasDisk()) return;
	if (isCur[k] >= 0 && u->seq != is9Seq[k]) {
		u->seq = is9Seq[k];
		is9Take(u, isOut[k][isCur[k]], net, is9Done[k]);
		if (u->bad) return;
	}
	const char *tip = net ? "The five apps using the network most right now." : "The five apps using the disk most right now.";
	isHeader(m, net ? "Most Network Use" : "Most Disk Use", net ? MON_ICON_NET : MON_ICON_DISK);
	for (int i = 0; i < 5; i++) {
		char v[32];
		if (!u->ready || i >= u->topn) {
			isProcRow(m, i ? "" : !u->ready ? "Measuring\xE2\x80\xA6" : "Nothing right now", "", tip);
			continue;
		}
		long long r = u->rate[u->top[i]];
		mon_rate(r > 0x7fffffff ? 0x7fffffff : (int)r, v, sizeof(v));
		isProcRow(m, u->cur[u->top[i]].name, v, tip);
	}
}
static const char *is9DiskTip(const char *l) {     /* r1: the help tag of a disk health row */
	static const char *const t[][2] = {{"Drive", "The disk this is about."}, {"Health", "What the disk says about itself."},
		{"Life left", "How much of the SSD\xE2\x80\x99s life is left."},
		{"Bad spots replaced", "Worn spots the disk has replaced with spare ones."},
		{"Bad spots waiting", "Spots the disk could not read. Back up soon."},
		{"Written so far", "Everything ever written to this disk."}, {"Time in use", "How long the disk has been switched on in all."},
		{"Times switched on", "How often the disk has been switched on."}};
	for (int i = 0; i < 8; i++)
		if (!strcmp(l, t[i][0]))
			return t[i][1];
	return "What the disk says about itself.";
}
static int is9Shown;                               /* the rows of disk health */
static int is9More(int mid) {                      /* 1: a new answer has more or fewer rows than the menu shows */
	static unsigned seen;
	int k = J9_SMART, n = 0;
	if (mid != RD_DISK || isCur[k] < 0 || seen == is9Seq[k]) return 0;
	seen = is9Seq[k];
	for (const char *s = isOut[k][isCur[k]]; *s; s++) n += *s == '\n';
	return n != is9Shown;
}
static void is9HealthRows(id m) {
	const char *f = isResult(J9_SMART);
	char line[256];
	int n = 0;
	is9Shown = 0;
	if (!f) return;
	while (n < 40 && isGets(line, sizeof(line), &f)) {
		size_t l = strlen(line);
		if (l && line[l - 1] == '\n') line[l - 1] = 0;
		char *v = strchr(line, '\t');
		if (!v) continue;
		*v++ = 0;
		if (!n++) isHeader(m, "Disk Health", MON_ICON_DISK);
		is9Shown = n;
		if (!strcmp(line, "~t")) isTemp(m, "Temperature", (int)atoll(v), "How hot the disk is.");
		else isKV(m, line, v, -1, is9DiskTip(line));
	}
}
static int is9F(int tenths) { return is9Round(mon_pref_get_int("MenuTempUnit", 0, 1, 0) ? tenths * 9 / 5 + 320 : tenths); }
static id is9DayGraph(CGFloat h) {                 /* the next 24 hours */
	MonHi hi;
	id img = isImgNew(IS_GW, h, &hi);
	do {
		int v[24], lo = 100000, hi = -100000;
		char s[24];
		isFrame(IS_GW, h);
		for (int i = 0; i < is9W.nh; i++) {
			if (is9W.hour[i] < lo) lo = is9W.hour[i];
			if (is9W.hour[i] > hi) hi = is9W.hour[i];
		}
		int span = hi - lo < 40 ? 40 : hi - lo;
		for (int i = 0; i < is9W.nh; i++) v[i] = is9W.hour[i] - lo + span / 5;
		isSeries(v, is9W.nh, is9W.nh < 2 ? 2 : is9W.nh, span * 1.5, isBlue(), 0, IS_GW, 3, h - 6, 1);
		snprintf(s, sizeof(s), "%d\xC2\xB0", is9F(hi));
		isSmallText(6, h - 15, s, rdAlpha(rdInk, 0.55), 0);
		snprintf(s, sizeof(s), "%d\xC2\xB0", is9F(lo));
		isSmallText(6, 2, s, rdAlpha(rdInk, 0.55), 0);
		isSmallText(IS_GW - 6, 2, "24 hours", rdAlpha(rdInk, 0.45), 1);
	} while (mon_hi_next(&hi));
	return img;
}
static void is9WeatherRows(id m) {
	char a[64], b[32], t[96];
	is9Locale();
	is9WxTake();
	if (!is9W.ok) {
		isKV(m, is9W.none ? "Place" : "Weather", is9W.none ? "Pick one below" : is9W.tried ? "No answer: is this laptop online?" :
			"Asking\xE2\x80\xA6", -1, is9W.none ? "Choose the city for the weather under Place, below." : "The weather comes from the internet.");
		if (!is9W.tried) isEmpty = 1;              /* the rows come with the first answer */
		return;
	}
	isKV(m, "Place", is9W.place, -1, "The city the weather is for. Change it under Place, below.");
	snprintf(t, sizeof(t), "%d\xC2\xB0, %s", is9F(is9W.temp), is9Sky(is9W.code));
	isKV(m, "Now", t, -1, "The temperature and sky there now.");
	if (is9W.nh > 2 && !isClassic()) isPic(m, is9DayGraph(56), 56, "The temperature over the next hours.");
	if (is9W.feels != MON_NA) { snprintf(t, sizeof(t), "%d\xC2\xB0", is9F(is9W.feels)); isKV(m, "Feels like", t, -1, "How warm it feels, with wind and humidity."); }
	if (is9W.hum != MON_NA) { snprintf(t, sizeof(t), "%d %%", is9Round(is9W.hum)); isKV(m, "Humidity", t, -1, "How damp the air is."); }
	if (is9W.wind != MON_NA) {
		int mph = is9L.us || !strcmp(is9L.cc, "GB");
		snprintf(t, sizeof(t), "%d %s", mph ? is9Round(is9W.wind * 621 / 1000) : is9Round(is9W.wind), mph ? "mph" : "km/h");
		isKV(m, "Wind", t, -1, "How strong the wind is.");
	}
	if (is9W.rise != MON_NA && is9W.set != MON_NA) {
		is9Hm(is9W.rise, a, sizeof(a));
		is9Hm(is9W.set, b, sizeof(b));
		snprintf(t, sizeof(t), "%s / %s", a, b);
		isKV(m, "Sunrise / sunset", t, -1, "When the sun comes up and goes down today.");
	}
	if (is9W.nd > 0) isHeader(m, "Next Days", MON_ICON_SUN);
	for (int i = 0; i < is9W.nd; i++) {
		const char *dn = i ? is9Day[(is9Wday(is9W.y, is9W.mo - 1, is9W.d) + i) % 7] : "Today";   /* three letters: the row's room goes to the weather */
		int wet = is9W.rain[i] != MON_NA && is9W.rain[i] >= 200;
		snprintf(b, sizeof(b), ", %d %%", wet ? is9Round(is9W.rain[i]) : 0);
		snprintf(t, sizeof(t), "%s%s  %d\xC2\xB0 / %d\xC2\xB0", is9Sky(is9W.day[i]), wet ? b : "", is9F(is9W.lo[i]), is9F(is9W.hi[i]));
		char dd[8];
		snprintf(dd, sizeof(dd), i ? "%.3s" : "%s", dn);
		isKV(m, dd, t, -1, "The sky, the chance of rain, and the lowest and highest temperature.");
	}
}
/* riNine: 300 + place the weather's */
static void aRiNine(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	if (t >= 300 && t <= 300 + IS9_CITIES) {
		mon_pref_set_int("MenuWeatherPlace", (int)t - 300);
		is9W.ok = is9W.tried = 0;
		is9At[J9_WX] = 0;
	}
	refresh();
}
static id is9Sub(id m, const char *title) {        /* a submenu; the item holds it */
	id s = newMenu(title), it = addItem(m, title, 0, 0);
	setTip(it, "The city the weather is for.");
	m1(it, "setSubmenu:", s);
	m0(s, "release");
	return s;
}
static void is9Actions(id m) {
	int p = mon_pref_get_int("MenuWeatherPlace", 0, IS9_CITIES, 0);
	id s = is9Sub(m, "Place");
	mLong(addItem(s, "Time Zone\xE2\x80\x99s City", "riNine:", 300), "setState:", p == 0);
	addSeparator(s);
	for (int i = 0; i < IS9_CITIES; i++)
		mLong(addItem(s, kIs9City[i].name, "riNine:", 301 + i), "setState:", p == i + 1);
	riAdd(m, "Weather data by Open-Meteo.com", 0, 0);
}
