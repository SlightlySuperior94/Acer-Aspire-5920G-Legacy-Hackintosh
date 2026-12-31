/*
 * mon_names.h - what the apps call the machine they run on (AspireSMC 2.9.8, 26 Nov 2026). Header only.
 *
 * Owner, 26 Nov: never "this Mac" or "This computer" for a hackintosh. It is "This Hackintosh", "This PC" or "This
 * Laptop"; a real Mac stays "This Mac". Now and then, very rarely, one of the project's nicknames turns up instead:
 * "This HackBook", "This HackBook Pro", "This HackBook Air", "This Thick Boi" or "Lappy". A bit more often in verbose
 * logs, as an inside joke.
 *
 * The window and pane roll once per launch (1 in 40 launches gets a nickname, the same one for the whole session, so a
 * label never changes under the pointer); a verbose log line rolls on each use (1 in 6).
 */
#ifndef MON_NAMES_H
#define MON_NAMES_H

enum { MON_NM_LAPTOP, MON_NM_HACK, MON_NM_PC, MON_NM_MAC };

extern double CFAbsoluteTimeGetCurrent(void);

static inline unsigned mon_nm_rand(void) {
	static unsigned s;
	if (!s) {
		double t = CFAbsoluteTimeGetCurrent();
		s = (unsigned)(long long)(t * 1000.0) ^ 0x9E3779B9u ^ (unsigned)(unsigned long)&s;   /* signed: no libcall on i386 */
		if (!s)
			s = 1;
	}
	s ^= s << 13;                                  /* xorshift32 */
	s ^= s >> 17;
	s ^= s << 5;
	return s;
}

static inline const char *mon_nm_egg(int e, int lower) {
	static const char *const n[2][5] = {
		{"This HackBook", "This HackBook Pro", "This HackBook Air", "This Thick Boi", "Lappy"},
		{"this HackBook", "this HackBook Pro", "this HackBook Air", "this Thick Boi", "Lappy"},
	};
	return n[lower ? 1 : 0][e >= 0 && e < 5 ? e : 0];
}

/* the session's nickname: -1 none (most launches), else an index into mon_nm_egg */
static inline int mon_nm_session(void) {
	static int e = -2;
	if (e == -2) {
		unsigned r = mon_nm_rand();
		e = r % 40 == 0 ? (int)((r / 40) % 5) : -1;
	}
	return e;
}

static inline const char *mon_nm_plain(int kind, int lower) {
	static const char *const n[2][4] = {
		{"This Laptop", "This Hackintosh", "This PC", "This Mac"},
		{"this laptop", "this Hackintosh", "this PC", "this Mac"},
	};
	return n[lower ? 1 : 0][kind >= 0 && kind <= MON_NM_MAC ? kind : MON_NM_HACK];
}

/* window and pane text: "This Laptop" etc., or (rarely, the same all session) a nickname. A real Mac never gets one;
   a desktop PC only "This Thick Boi" */
static inline const char *mon_this(int kind, int lower) {
	int e = mon_nm_session();
	if (kind == MON_NM_MAC || e < 0)
		return mon_nm_plain(kind, lower);
	if (kind == MON_NM_PC)
		return e == 3 ? mon_nm_egg(3, lower) : mon_nm_plain(kind, lower);
	return mon_nm_egg(e, lower);
}

/* a verbose log line: a nickname 1 time in 6 */
static inline const char *mon_this_log(int kind, int lower) {
	if (kind == MON_NM_MAC)
		return mon_nm_plain(kind, lower);
	unsigned r = mon_nm_rand();
	if (r % 6)
		return mon_nm_plain(kind, lower);
	int e = (int)((r / 6) % 5);
	if (kind == MON_NM_PC)
		e = 3;
	return mon_nm_egg(e, lower);
}

/* airport7d (owner, 10 Dec): Mac OS X 10.4 - 10.6 (Darwin 8 - 10) say "AirPort" (menu bar, Network, System Profiler);
   OS X Lion 10.7 (Darwin 11) renamed it "Wi-Fi". d = the running Darwin major from the caller's own helper (0: read
   here). mon_wifi_text: t with every "Wi-Fi" as "AirPort" (in b) there, else t itself. Text the user sees only: log
   lines and preference keys keep "Wi-Fi". Needs mon_sys.h first (sysctlbyname, strstr, strncmp, memcpy). */
static inline const char *mon_wifi_word(int d) {
	if (d <= 0) {
		char r[16] = "";
		size_t n = sizeof(r) - 1;
		d = 0;
		(void)n;
		if (mon_osrelease(r, sizeof(r)) == 0)      /* shots7f D (tiger-sysctl): uname() on 10.4 */
			for (const char *p = r; *p >= '0' && *p <= '9'; p++)
				d = d * 10 + (*p - '0');
	}
	return d >= 8 && d <= 10 ? "AirPort" : "Wi-Fi";
}
static inline const char *mon_wifi_text(const char *t, char *b, size_t n, int d) {
	size_t o = 0;
	if (!t || !strstr(t, "Wi-Fi") || mon_wifi_word(d)[0] != 'A')
		return t;
	while (*t && o + 8 < n) {
		if (!strncmp(t, "Wi-Fi", 5)) {
			memcpy(b + o, "AirPort", 7);
			o += 7;
			t += 5;
		} else
			b[o++] = *t++;
	}
	b[o] = 0;
	return b;
}

#endif
