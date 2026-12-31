/* mon_pods.c - see mon_pods.h. Plain C on the Objective-C runtime; IOBluetooth is loaded at run time (dlopen), so
 * neither binary links against it and both still start where it is missing.
 * 2.9.8 (on request, on every legacy OS X version; "add Growl support to all the
 * things we make that produce notifications"): stem presses handled by the app (raw gestures, 0x39 / 0x19), the
 * accessibility controls (microphone, ear detection, press speed, hold duration, swipe wait, sleep detection), rename,
 * the number of AirPods paired here (the pane offers to share a pairing between the systems on this laptop), a
 * battery notification on connect, and notifications through Growl when it runs (any version), Notification Center
 * (10.8+) or an alert panel that closes itself (10.4 - 10.7, battery low only).
 * 2.9.8, second round (on request): the time left from how fast the lower pod goes down (learned, kept for the next connection), the time
 * worn today, Connect / Disconnect from the menu bar, the pane and a launch key, a volume limit while they play,
 * a choice of what one, two and three presses do (play / pause, next, previous, volume, next noise mode), pause when
 * they disconnect, and events for the app's battery card and noise-mode display.
 * 26 Nov, third round: a "running out" notice when the learned time left first reaches 15 minutes (PodsLeftAlert).
 * 26 Nov, fourth round: names shown without " - Find My"; "Last connected at 17:05: L 80 %, R 75 %, case 60 %".
 * 3.3 (27 Nov, on request):
 *   - the control channel backs off when it keeps failing or closing (6 s, 20 s, 1, 3, then 5 min; a channel that
 *     stays up 5 min resets it), so a pair that refuses it no longer gets a new L2CAP open every few seconds (each one
 *     can upset the BCM2045's audio stream);
 *   - 5 min without a packet: notifications are asked for again; a write the stack reports as failed reopens the channel;
 *   - sleep: the channel is closed before the laptop sleeps (never left half-open across a sleep) and, when the AirPods
 *     were connected, paged again 10 s and 40 s after waking (pref PodsWakeConnect, on; sleeps under 30 min);
 *   - connecting by itself (PodsAuto) pages less often after failures (1, 2, then 5 min);
 *   - the battery is asked for again at 15 s and 60 s when none came;
 *   - a "disconnected" notice with the levels and the time worn (with the connect one, PodsConnNote), the session's
 *     length and channel opens in the log, the low notice names the lower bud, and a charging-case-low notice.
 * 3.3.1 (27 Nov, on request):
 *   - new: an "AirPods charged" notice when the pods that were charging (in the open case, still connected) reach
 *     100 %, and one when the case does on its cable; once per charge, with the low-battery switch (PodsLowAlert);
 *   - the Bluetooth delegate callbacks run in their own autorelease pool (a menu bar app can go hours without an
 *     AppKit event, and until then nothing they autoreleased was freed). */
/* 3.3.2 (27 Nov, 10.11.6 logs: six drops in 40 min, each "control channel closed" then "disconnected", with the kernel's
 *   Bluetooth USB driver logging "REQUIRE failure: ( mInt1IsochInPipe != NULL )": the pipe the headset (microphone) mode
 *   needs is not there on this controller under 10.11):
 *   - new: "Keep the laptop's own microphone" (PodsKeepMic, on by default). OS X makes the AirPods the sound input
 *     when they connect, which switches them to the telephone-quality headset mode the moment anything listens. While
 *     they are connected and the input is the AirPods, the input is put back to the microphone used before (else the
 *     first one that is not the AirPods). The sound stays in the music mode, and the headset mode is never asked for.
 *     (The same logs then showed the drops came with nothing playing and no input open, on 10.9.5 too: this fixes the
 *     AirPods microphone failing over this radio, as in Photo Booth, not the drops.)
 *   - after a link loss we did not ask for, connecting by itself waits 2 min (5 then 10 min after short sessions), and
 *     the control channel's close says whether the link went with it and how long the AirPods had been quiet. */
/* r1529s (3 Dec, owner: new AirPods ideas each round; VacuumTube playback drops them and they go to the iCloud Macs /
 *   iPhone): the sound device is matched by the plain name, so the claim's hold, the volume limit, keeping the laptop's
 *   microphone and moving the sound on putting one in work when only one of the two names has " - Find My"; playback
 *   start / stop and the claim in the log; new: carry on after a short drop, the noise mode last used here put back,
 *   no loud surprise (the volume last used with them here). */
/* r1529r (3 Dec): pane commands work again (the sequence overflowed int: every one was ignored) and get an answer
 *   (PodsCmdAck; settings sent while not connected are queued until they connect); preference reads see the pane's
 *   writes on 10.4 - 10.8; low-battery notices once per discharge, not per connection; the "owns the connection" claim
 *   held 4 min and while the sound goes to them; retries, link losses and ears in the log; one model number per bud;
 *   connecting by itself on by default; new: PodsHistory (last 10 connections) and PodsCharges (last 10 charges). */
/* r1529v (owner: new AirPods ideas every round), all in the 1 s pods_tick or the menu, none with a timer, a power
 *   assertion, audio IO or a HID event of its own:
 *   1. the last 5 connections in the menu (pods_history_short: when, how long, battery used by each bud);
 *   2. sound back to the AirPods when they come back, only if they were the sound output when they went
 *      (PodsBackOut, on; PodsWasOut keeps when that was, 2 h at most): one aud_set_default, no IO started;
 *   3. a "one AirPod left out" notice: one bud in the case, the other neither in it nor in an ear for 3 min
 *      (PodsBudOut, on), so it is not left on a desk or lost; armed again once both are in the case or one is worn;
 *   4. after Bluetooth goes off and on again (a radio restart, the Bluetooth key, the system), AirPods that dropped with
 *      it are looked for 8 s after it is back (PodsWakeConnect, the "after a sleep" switch), and the 2 - 10 min wait
 *      after short drops is cleared: the radio, not the AirPods, ended the link. Bluetooth's power is read every 3 s for
 *      2 min after an unasked drop only.
 *   Not done: an ear-tip fit result or the case lid are not in the AAP packets this app receives. */
#include "mon_pods.h"
#include "mon_audio.h"

typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef signed char BOOL;
#ifdef __LP64__
typedef struct { double x, y; } PPoint;
#else
typedef struct { float x, y; } PPoint;                  /* 2.8: NSPoint of the 32-bit build */
#endif
extern id objc_msgSend(id, SEL, ...);
extern SEL sel_registerName(const char *);
extern id objc_getClass(const char *);
extern id objc_allocateClassPair(id super, const char *name, size_t extra);
extern void objc_registerClassPair(id cls);
extern BOOL class_addMethod(id cls, SEL name, void (*imp)(void), const char *types);
#ifdef __i386__
#pragma weak objc_allocateClassPair                    /* 10.5 and later; 10.4: mon_objc1.h (3.3) */
#pragma weak objc_registerClassPair
#pragma weak class_addMethod
#include "mon_objc1.h"
#endif
extern void *dlopen(const char *path, int mode);
extern void *dlsym(void *handle, const char *symbol);
extern void syslog(int, const char *, ...);
/* 2.9.8: the local day for the time worn (libSystem; the struct as Darwin lays it out) */
struct mon_tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; char *tm_zone; };
extern long time(long *t);
extern int sscanf(const char *str, const char *format, ...);   /* 26 Nov: PodsSeen */
extern struct mon_tm *localtime_r(const long *t, struct mon_tm *out);
#define RTLD_DEFAULT ((void *)-2)
#define LOGN 5
#define LOGD 7                                    /* pods7: LOG_DEBUG, which syslogd drops by default */
/* pods7: "the iPhone" but "another device" (no "the another device") */
#define THE(k) (((k) > 0 && (k) < 7) ? "the " : ""), pods_kind_name(k)
#define APPID "org.acer5920g.monitor"
#define PSM_AAP 0x1001
#include "mon_notify.h"

static SEL S(const char *n) { return sel_registerName(n); }
static id C(const char *n) { return objc_getClass(n); }
static id m0(id o, const char *s) { return o ? ((id (*)(id, SEL))objc_msgSend)(o, S(s)) : 0; }
static int responds(id o, const char *s) {
	return o && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(o, S("respondsToSelector:"), S(s));
}
static long cnt(id a) { return a ? ((long (*)(id, SEL))objc_msgSend)(a, S("count")) : 0; }
static id at(id a, long i) { return ((id (*)(id, SEL, long))objc_msgSend)(a, S("objectAtIndex:"), i); }
static int darwin(void) {                          /* 2.9.8: 8 = 10.4 ... 10 = 10.6 ... 18 = 10.14 */
	static int d;
	if (!d) {
		char r[16];
		size_t n = sizeof(r) - 1;
		memset(r, 0, sizeof(r));
		int v = 0;
		d = 99;
		(void)n;
		if (mon_osrelease(r, sizeof(r)) == 0) {    /* shots7f D (tiger-sysctl): uname() on 10.4 */
			const char *q = r;
			while (*q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0');
			if (v) d = v;
		}
	}
	return d;
}

/* ---- shared preferences (strings) ---- */
static CFStringRef cs(const char *s) { return CFStringCreateWithCString(0, s, kCFStringEncodingUTF8); }
/* r1529r: every read sees what the other process wrote (10.4 - 10.8 cache a domain until it is synchronized), with at
   most one synchronize a second for each domain (slot 0 the app's, slot 1 the Bluetooth audio agent's) */
void mon_pref_sync_once(CFStringRef app);       /* mon_io.c: r1529y (A-APP-3), one timestamp for the app's domain */
void mon_pref_written(void);                    /* mon_io.c: r1529y (A-APP-3 step 2), the pane's post after a write */
void mon_pref_dirty(void);                      /* mon_io.c: the next getter synchronizes the app's domain */
static void prefSync(const char *app, CFStringRef a) {
	static long at = -1;                           /* slot 1, the Bluetooth audio agent's domain */
	if (!strcmp(app, APPID)) {
		mon_pref_sync_once(a);
		return;
	}
	long now = time(0);
	if (a && at != now) {
		at = now;
		CFPreferencesAppSynchronize(a);
	}
}
static void prefSetStr(const char *app, const char *key, const char *val) {
	CFStringRef k = cs(key), a = cs(app), v = cs(val);
	if (k && a && v) {
		CFPreferencesSetAppValue(k, v, a);
		CFPreferencesAppSynchronize(a);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	if (v) CFRelease(v);
	if (!strcmp(app, APPID))
		mon_pref_written();
}
static int prefGetStr(const char *app, const char *key, char *out, size_t n) {
	CFStringRef k = cs(key), a = cs(app);
	int ok = 0;
	out[0] = 0;
	prefSync(app, a);
	CFTypeRef v = (k && a) ? CFPreferencesCopyAppValue(k, a) : 0;
	if (v && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)v, out, (CFIndex)n, kCFStringEncodingUTF8))
		ok = 1;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return ok;
}
static void prefSetNum(const char *app, const char *key, int val, int remove) {
	CFStringRef k = cs(key), a = cs(app);
	CFNumberRef v = remove ? 0 : CFNumberCreate(0, kCFNumberSInt32Type, &val);
	if (k && a) {
		CFPreferencesSetAppValue(k, v, a);
		CFPreferencesAppSynchronize(a);
	}
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	if (!strcmp(app, APPID))
		mon_pref_written();
}
static int prefGetNum(const char *app, const char *key, int def) {
	CFStringRef k = cs(key), a = cs(app);
	int x = def;
	prefSync(app, a);
	CFTypeRef v = (k && a) ? CFPreferencesCopyAppValue(k, a) : 0;
	if (!v || CFGetTypeID(v) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &x))
		x = def;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return x;
}

/* ---- small parsers ---- */
static const char *num(const char *p, int *out) {
	int neg = 0, v = 0, any = 0;
	if (*p == '-') { neg = 1; p++; }
	while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; any = 1; }
	*out = any ? (neg ? -v : v) : 0;
	return p;
}
/* "key=a,b,c" inside "k1=..;k2=..": up to n numbers */
static int field(const char *s, const char *key, int *out, int n) {
	size_t kl = strlen(key);
	for (const char *p = s; p && *p; ) {
		if (!strncmp(p, key, kl) && p[kl] == '=') {
			p += kl + 1;
			int i = 0;
			while (i < n) {
				p = num(p, &out[i++]);
				if (*p != ',')
					break;
				p++;
			}
			return i;
		}
		p = strstr(p, ";");
		if (p) p++;
	}
	return 0;
}
static void text(const char *s, const char *key, char *out, size_t n, int toEnd) {
	size_t kl = strlen(key);
	out[0] = 0;
	for (const char *p = s; p && *p; ) {
		if (!strncmp(p, key, kl) && p[kl] == '=') {
			p += kl + 1;
			size_t i = 0;
			while (*p && (toEnd || *p != ';') && i + 1 < n)
				out[i++] = *p++;
			out[i] = 0;
			return;
		}
		p = strstr(p, ";");
		if (p) p++;
	}
}

/* ---- the pane's side ---- */
static void blank(PodsState *s, int link) {
	memset(s, 0, sizeof(*s));
	s->link = link;
	s->batt[0] = s->batt[1] = s->batt[2] = -1;
	s->ear[0] = s->ear[1] = -1;
	s->strength = s->tone = -1;
	s->mic = s->earDet = s->press = s->hold = s->swipeLen = s->sleepDet = s->chgLim = s->paired = -1;   /* 2.9.8 */
	s->leftMin = -1;                                   /* 2.9.8, second round */
}

extern void *CFMessagePortCreateRemote(CFAllocatorRef, CFStringRef);   /* r1529y: 10.0 and later */
int pods_load(PodsState *s) {
	char b[640];
	int v[3];
	blank(s, 0);
	if (!prefGetStr(APPID, "PodsState", b, sizeof(b)))
		return 0;
	if (field(b, "t", v, 1)) s->stamp = v[0];
	if (field(b, "link", v, 1)) s->link = v[0];
	if (field(b, "err", v, 1)) s->err = v[0];
	if (field(b, "b", v, 3) == 3) { s->batt[0] = v[0]; s->batt[1] = v[1]; s->batt[2] = v[2]; }
	if (field(b, "c", v, 3) == 3) { s->chg[0] = v[0]; s->chg[1] = v[1]; s->chg[2] = v[2]; }
	if (field(b, "e", v, 2) == 2) { s->ear[0] = v[0]; s->ear[1] = v[1]; }
	if (field(b, "m", v, 1)) s->mode = v[0];
	if (field(b, "ca", v, 1)) s->ca = v[0];
	if (field(b, "st", v, 1)) s->strength = v[0];
	if (field(b, "off", v, 1)) s->allowOff = v[0];
	if (field(b, "one", v, 1)) s->oneBud = v[0];
	if (field(b, "sw", v, 1)) s->volSwipe = v[0];
	if (field(b, "av", v, 1)) s->adaptVol = v[0];
	if (field(b, "tone", v, 1)) s->tone = v[0];
	if (field(b, "cy", v, 1)) s->cycle = v[0];
	if (field(b, "mic", v, 1)) s->mic = v[0];             /* 2.9.8 */
	if (field(b, "ed", v, 1)) s->earDet = v[0];
	if (field(b, "pr", v, 1)) s->press = v[0];
	if (field(b, "ho", v, 1)) s->hold = v[0];
	if (field(b, "sl", v, 1)) s->swipeLen = v[0];
	if (field(b, "sd", v, 1)) s->sleepDet = v[0];
	if (field(b, "cl", v, 1)) s->chgLim = v[0];
	if (field(b, "pp", v, 1)) s->paired = v[0];
	if (field(b, "lm", v, 1)) s->leftMin = v[0];          /* 2.9.8, second round */
	if (field(b, "wt", v, 1)) s->wornToday = v[0];
	if (field(b, "vl", v, 1)) s->volLimited = v[0];
	if (field(b, "od", v, 1)) s->others = v[0];           /* pods-handoff */
	if (field(b, "ok", v, 1)) s->otherKind = v[0];
	if (field(b, "aw", v, 1)) s->away = v[0];
	if (field(b, "sg", v, 1)) s->signal = v[0];
	text(b, "on", s->otherName, sizeof(s->otherName), 0);   /* round 2 */
	text(b, "model", s->model, sizeof(s->model), 0);
	text(b, "fw", s->fw, sizeof(s->fw), 0);
	text(b, "name", s->name, sizeof(s->name), 1);
	/* r1529y (A-APP-8 step 1): the app writes the state only when it changes, so any state is fresh while the app's
	   one-per-login message port (main() in mon_app.c) is there - also one written before a sleep or hours ago with
	   nothing changed since; without the port (the app has quit) only the old 16 s */
	int age = (int)CFAbsoluteTimeGetCurrent() - s->stamp;
	if (age >= -5 && age <= 16)
		return 1;
	CFStringRef pn = CFStringCreateWithCString(0, "org.acer5920g.monitor.single", kCFStringEncodingUTF8);
	void *port = pn ? CFMessagePortCreateRemote(0, pn) : 0;
	if (pn) CFRelease(pn);
	if (port)
		CFRelease(port);
	return port != 0;
}

/* r1529r: the sequence was (int)(CFAbsoluteTimeGetCurrent() * 10.0), about 8.2e9 - past INT_MAX, so the conversion gave
   0x80000000 (& 0x3FFFFFFF: 0) every time and the app, which acts on a new sequence only, ignored every pane command.
   Now tenths of a second modulo 10^9, plus 1 (1 ... 10^9, never 0), and never twice the same from one process. */
int pods_cmd_seq(void) {
	static int last;
	int q = (int)((long long)(CFAbsoluteTimeGetCurrent() * 10.0) % 1000000000LL) + 1;
	if (q == last)
		q = q % 1000000000 + 1;
	return last = q;
}
int pods_cmd(int cmd, int value) {
	char b[48];
	int q = pods_cmd_seq();
	snprintf(b, sizeof(b), "%d %d %d", q, cmd, value);
	prefSetStr(APPID, "PodsCmd", b);
	return q;
}
/* r1529r: the app's answer to the pane's last command, PodsCmdAck = "<seq> <status>" */
int pods_cmd_ack(int *seq, char *status, size_t n) {
	char b[48];
	int q = 0;
	if (status && n) status[0] = 0;
	if (!prefGetStr(APPID, "PodsCmdAck", b, sizeof(b)))
		return 0;
	const char *p = num(b, &q);
	if (*p == ' ' && status)
		snprintf(status, n, "%s", p + 1);
	if (seq) *seq = q;
	return 1;
}
/* r1529r: short-string lists in the shared preferences (PodsHistory, PodsCharges): newest first, at most max. Through
   NSMutableArray (toll-free CFArray), so neither binary needs CFArray stubs. */
static int isA(id o, const char *cls) {
	return o && C(cls) && ((BOOL (*)(id, SEL, id))objc_msgSend)(o, S("isKindOfClass:"), C(cls));
}
static void prefPush(const char *key, const char *val, int max) {
	CFStringRef k = cs(key), a = cs(APPID), v = cs(val);
	id arr = m0(m0(C("NSMutableArray"), "alloc"), "init");
	if (k && a && v && arr) {
		prefSync(APPID, a);
		id old = (id)CFPreferencesCopyAppValue(k, a);
		((void (*)(id, SEL, id))objc_msgSend)(arr, S("addObject:"), (id)v);
		if (isA(old, "NSArray"))
			for (long i = 0, c = cnt(old); i < c && cnt(arr) < max; i++)
				if (isA(at(old, i), "NSString"))
					((void (*)(id, SEL, id))objc_msgSend)(arr, S("addObject:"), at(old, i));
		CFPreferencesSetAppValue(k, (CFTypeRef)arr, a);
		CFPreferencesAppSynchronize(a);
		if (old) CFRelease((CFTypeRef)old);
	}
	if (arr) m0(arr, "release");
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	if (v) CFRelease(v);
	mon_pref_written();
}
static int prefListGet(const char *key, int i, char *out, size_t n) {
	CFStringRef k = cs(key), a = cs(APPID);
	int ok = 0;
	out[0] = 0;
	prefSync(APPID, a);
	id l = (k && a) ? (id)CFPreferencesCopyAppValue(k, a) : 0;
	if (isA(l, "NSArray") && i >= 0 && i < cnt(l)) {
		id x = at(l, i);
		ok = isA(x, "NSString") && CFStringGetCString((CFStringRef)x, out, (CFIndex)n, kCFStringEncodingUTF8);
	}
	if (l) CFRelease((CFTypeRef)l);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return ok;
}
void pods_rename(const char *name) {                     /* 2.9.8: the app reads the name when the command arrives */
	prefSetStr(APPID, "PodsRename", name);
	pods_cmd(PODS_CMD_RENAME, 0);
}
/* 2.9.8: stem presses. Mac OS X 10.4 - 10.6's Bluetooth audio does not act on the AirPods' AVRCP buttons (owner, 26 Nov:
   Snow Leopard); with "raw gestures" (AAP control 0x39, bit 0 one press, 1 two, 2 three) the AirPods report the presses
   (opcode 0x19) to the app instead, which sends the keyboard's media keys. Press and hold stays with the AirPods. */
int pods_stem_get(void) {
	int v = prefGetNum(APPID, "PodsStem", -1);
	return v < 0 ? darwin() <= 10 : v != 0;
}
void pods_stem_set(int on) { prefSetNum(APPID, "PodsStem", on ? 1 : 0, 0); }
int pods_connnote_get(void) { return prefGetNum(APPID, "PodsConnNote", 1); }
void pods_connnote_set(int on) { prefSetNum(APPID, "PodsConnNote", on ? 1 : 0, 0); }

/* ---- 2.9.8, second round: settings both sides read ---- */
int pods_vollimit_get(void) {
	int v = prefGetNum(APPID, "PodsVolLimit", 0);
	return v <= 0 ? 0 : v < 20 ? 20 : v > 100 ? 100 : v;
}
void pods_vollimit_set(int pct) { prefSetNum(APPID, "PodsVolLimit", pct, pct <= 0 || pct >= 100); }
static const int kStemDef[3] = {PODS_ACT_PLAY, PODS_ACT_NEXT, PODS_ACT_PREV};
int pods_stemact_get(int presses) {
	char k[16];
	if (presses < 1 || presses > 3)
		return PODS_ACT_NONE;
	snprintf(k, sizeof(k), "PodsStem%d", presses);
	int v = prefGetNum(APPID, k, kStemDef[presses - 1]);
	return v >= 0 && v < PODS_ACT_COUNT ? v : kStemDef[presses - 1];
}
void pods_stemact_set(int presses, int act) {
	char k[16];
	if (presses < 1 || presses > 3 || act < 0 || act >= PODS_ACT_COUNT)
		return;
	snprintf(k, sizeof(k), "PodsStem%d", presses);
	prefSetNum(APPID, k, act, act == kStemDef[presses - 1]);
}
const char *pods_act_name(int act) {
	static const char *const n[PODS_ACT_COUNT] = {"Play / Pause", "Next Track", "Previous Track", "Volume Up",
		"Volume Down", "Next Noise Mode", "Nothing"};
	return act >= 0 && act < PODS_ACT_COUNT ? n[act] : "";
}
int pods_card_get(void) { return prefGetNum(APPID, "PodsCard", 1); }
void pods_card_set(int on) { prefSetNum(APPID, "PodsCard", on ? 1 : 0, 0); }
int pods_discpause_get(void) { return prefGetNum(APPID, "PodsDiscPause", 1); }
void pods_discpause_set(int on) { prefSetNum(APPID, "PodsDiscPause", on ? 1 : 0, 0); }
int pods_last_name(char *out, size_t n) { return prefGetStr(APPID, "PodsLastName", out, n) && out[0]; }
static void hm(int min, char *out, size_t n) {         /* "3 h 10 min", "45 min" */
	if (min >= 60)
		snprintf(out, n, min % 60 ? "%d h %d min" : "%d h", min / 60, min % 60);
	else
		snprintf(out, n, "%d min", min < 1 ? 1 : min);
}
void pods_left_text(const PodsState *s, char *out, size_t n) {
	char t[32];
	out[0] = 0;
	if (s->leftMin < 0)
		return;
	int m = s->leftMin > 30 ? (s->leftMin + 2) / 5 * 5 : s->leftMin;   /* to 5 minutes past half an hour */
	hm(m, t, sizeof(t));
	snprintf(out, n, "About %s left", t);
}
void pods_worn_text(const PodsState *s, char *out, size_t n) {
	char t[32];
	out[0] = 0;
	if (s->wornToday < 60)
		return;
	hm(s->wornToday / 60, t, sizeof(t));
	snprintf(out, n, "Worn today: %s", t);
}

/* Bluetooth audio quality: the SBC bit pool OS X's Bluetooth audio agent negotiates (10.6.5 - 10.11 read these from
   com.apple.BluetoothAudioAgent when a headset connects). Off = the keys are removed (Apple's defaults). */
static const char *const kQ[4] = {"Apple Bitpool Min (editable)", "Apple Initial Bitpool Min (editable)",
	"Apple Initial Bitpool (editable)", "Apple Bitpool Max (editable)"};
static const int kQv[4] = {40, 40, 48, 53};       /* 2.9.4 (owner: crackle, drops): 64 was more than the BCM2045
                                                     (Bluetooth 2.0, Wi-Fi beside it) keeps up; 53 is SBC High */
/* r1529t: while the app caps the bit pool for busy Wi-Fi (bpTick), the pane shows and changes the user's own setting */
static int bpSaved(int v[4]);
/* pods21: from 10.9 on nothing reads those keys: bluetoothaudiod has settings of its own (domain "bluetoothaudiod"), and
   its better codec is AAC, off for the AirPods on 10.9 - 10.11 and switched on for them by Apple from 10.12 on (read in
   10.9.5 - 10.14.6). It runs as root, so the switch asks for the password; written as a number
   (boolForKey: takes it), read back from /Library/Preferences. No box on 10.12 and later */
/* a blank is \\ in the AppleScript text and so "\ " for root's shell: no quote inside the quoted -e text. Off also takes a
   key out of root's own settings, where the well-known "sudo defaults write bluetoothaudiod" tip may have put it (it wins).
   The pane's own action runs the text (pods_quality_cmd), in the background, so nothing waits for the password */
#define AAC_KEY " Enable\\\\ AAC\\\\ codec"
#define AAC_SH(what) "/usr/bin/osascript -e 'do shell script \"" what "\" with administrator privileges' >/dev/null 2>&1 &"
const char *pods_quality_cmd(int on) {             /* 0: nothing to do, or the password was asked for a moment ago */
	static double at;
	double now = CFAbsoluteTimeGetCurrent();
	if (darwin() < 13 || !on == !pods_quality_get() || (now >= at && now - at < 10.0))
		return 0;
	at = now;
	return on ? AAC_SH("/usr/bin/defaults write /Library/Preferences/bluetoothaudiod" AAC_KEY " -int 1; "
		"/bin/chmod 644 /Library/Preferences/bluetoothaudiod.plist")
		: AAC_SH("/usr/bin/defaults delete /Library/Preferences/bluetoothaudiod" AAC_KEY "; "
		"/usr/bin/defaults delete /var/root/Library/Preferences/bluetoothaudiod" AAC_KEY "; true");
}
int pods_quality_get(void) {
	int u[4];
	if (darwin() >= 13)
		return prefGetNum("bluetoothaudiod", "Enable AAC codec", 0) != 0;
	if (bpSaved(u))
		return u[0] >= 40;
	return prefGetNum("com.apple.BluetoothAudioAgent", kQ[0], 0) >= 40;
}
void pods_quality_set(int on) {
	if (darwin() >= 13)                            /* pods_quality_cmd */
		return;
	prefSetStr(APPID, "PodsBitpoolCap", "");      /* r1529t: a choice made now is not undone when a cap ends (pods7: an
	                                                 empty value, not a removed key) */
	for (int i = 0; i < 4; i++)
		prefSetNum("com.apple.BluetoothAudioAgent", kQ[i], kQv[i], !on);
}

/* ---- the app's side: the link ---- */
static PodsState gS;
static id gDev, gCh, gDel;
static int gInit, gTick, gRetryAt, gOpenAt, gStage, gHaveSeq, gWePaused, gDuckFrom = -1, gDuckAt, gDirty = 1;
static int gBattGone[3], gEarGone, gLink2At, gSeenAt, gPaired = -1, gSdpAsked, gConnSaid, gNoAsync;   /* 2.9.8 */   /* 2.9.4: gSeenAt = first scan that saw them connected */       /* 2.8.1: when a held reading runs out; when the link came up */
static char gBody[560];
/* 2.9.8, second round */
static int gEvents, gModeQuietAt = -100, gDiscAt, gLastMode;
                                                   /* gPlayed: sound was playing to the AirPods a moment ago */
static char gPairName[48];                         /* the AirPods paired here that Connect pages (scan) */
static uint8_t gBuf[8][40];
static int gBufN;

static int gWorn, gLeftMin = -1;
/* 3.3: back-off, liveness, sleep and session (see the top of the file) */
static int gFails, gOkAt, gRxAt, gProbeAt, gWriteErr, gOpens, gSessAt, gSleepHad, gWakeAt, gWakeTries, gAutoFails, gCaseSaid;
static long gSleepWall;
static int gSessWorn, gSessBatt[3] = {-1, -1, -1}, gWakePage, gRxQuiet;
static int gSessBatt0[3] = {-1, -1, -1};           /* r1529r: the first levels of the connection (PodsHistory) */
static double gSessWall;
static char gSessName[48];
static void sessEnd(const char *how, int notice);
/* r1529s */
static int isPods(const char *dev);
static int gOwn, gPlayAt;                          /* gPlayAt: when playback to them began (0 = not playing) */
static int gOwnWas, gPlayWas = -1;                    /* r1529s review: both as they were when the channel went (drop) */
static int gDiscUnasked, gResumeBy, gDiscApp;   /* gDiscApp r1529u2: the player discTick paused */                /* carry on after a short drop */
static int gModeDone, gModeReports, gModeAsked, gModeSaved = -1;   /* the noise mode last used here */
static int gVolDone, gVolFirst, gVolHere = -1;     /* the volume last used with them here */
static int gBackDone;                              /* r1529v: see backOut */
static int gPbUntil, gPbRun, gPbN;                 /* pods23: see playBack */
static int gAutoHold, gShortLoss;                  /* 3.3.2: no auto-connect page before gAutoHold (see scan) */
/* r1529y (RC item 2): the reconnect wait as a clock time in the preferences (PodsHoldUntil), so an app restart or a
   sleep does not end it; PodsUnworn = 1 when they went while neither was in an ear (desk, case): no connecting by
   itself until they connect on their own or Connect is chosen */
static long gHoldWall = -1;
/* pods23 (10.10.5 log, 1 Jan): the app connected by itself while another Mac played on them; the AirPods went back to
   that Mac a second later and the link stayed up, idle, until it dropped 72 s on; 6 min later the same again.
   gAutoPaged: the last page was the app's own; gConnAuto: this connection came from it; gTakenUntil: no paging by
   itself before then (15, 30, then 60 min), ended early by 6 s of sound here or by Connect */
static int gAutoPaged, gConnAuto, gTakenN, gHereAt;
static long gTakenUntil;
static int gUnworn, gEarsOutAtDrop;
static int held(void);
static void holdSet(long until, int unworn) {
	held();                                        /* loads the saved values first */
	if (until != gHoldWall)                         /* pods7: 0 is written, the keys are never removed */
		prefSetNum(APPID, "PodsHoldUntil", (int)until, 0);
	if (unworn != gUnworn)
		prefSetNum(APPID, "PodsUnworn", unworn, 0);
	gHoldWall = until;
	gUnworn = unworn;
}
static int held(void) {
	if (gHoldWall < 0) {
		gHoldWall = prefGetNum(APPID, "PodsHoldUntil", 0);
		gUnworn = prefGetNum(APPID, "PodsUnworn", 0) == 1;
		if (gHoldWall < 0 || gHoldWall > (long)time(0) + 3600)
			gHoldWall = 0;                         /* a clock that was wrong when it was saved */
	}
	return gUnworn || (gHoldWall && (long)time(0) < gHoldWall);
}
static int gBtWatch, gBtOff;                     /* r1529v: Bluetooth off and on again (btWatch, pods_tick) */
static void btWatch(void);
static int backoff(void) {
	static const int w[6] = {6, 20, 60, 180, 300, 300};
	return w[gFails < 5 ? gFails : 5];
}
static int atLeast(int a, int b) { return a > b ? a : b; }
static int gPlayed;
/* r1529r: why a link went, for the log. OS X's IOBluetooth gives no HCI disconnect reason to a program (no public call
   returns it), so: the last error the channel reported, how long the AirPods had been quiet, and whether sound played. */
static int gHoN, gHoAway, gHoNWas, gHoAwayWas, gSig, gSigWas, gKicks, gSfPlay;   /* pods-handoff, below */
static int gStTake, gStGive, gStMsg, gStHosts, gStWeak;   /* round 3: per session, for its last log line */
static int gChanLife = -1;                         /* how long the control channel had been open when it went */
static void pods_fill_handoff(PodsState *s);
static const char *lossWhy(void) {
	static char b[260];
	char pl[48], ho[80];
	static const char *const sn[4] = {"not read", "weak", "fair", "good"};
	int hn = gCh ? gHoN : gHoNWas, ha = gCh ? gHoAway : gHoAwayWas, sg = gCh ? gSig : gSigWas;
	/* r1529s: how long it had been playing and whether this laptop held the claim, so the next logs tell a drop at the
	   start of a stream (the VacuumTube report) from a hand-off in a pause */
	/* review: "the link went after" is logged after drop() cleared both: it reports them as the channel had them */
	int own = gCh ? gOwn : gOwnWas, pf = gCh ? (gPlayAt ? gTick - gPlayAt : -1) : gPlayWas;
	if (pf >= 0)
		snprintf(pl, sizeof(pl), "playing for %d s", pf);
	else
		snprintf(pl, sizeof(pl), "%s", gPlayed ? "while playing" : "nothing playing");
	/* pods-handoff: the signal and the other hosts, so a log pass can tell range from a hand-off from a kick */
	snprintf(ho, sizeof(ho), "%d other device%s on them%s", hn, hn == 1 ? "" : "s", ha ? " (one had the sound)" : "");
	snprintf(b, sizeof(b), "reason not reported by OS X; last error 0x%x, last heard %d s ago, %s, connection %sclaimed here, "
		"signal %s, %s", gS.err, gRxAt ? gTick - gRxAt : -1, pl, own ? "" : "not ", sn[sg >= 0 && sg < 4 ? sg : 0], ho);
	return b;
}
static int podsNoAnc(const char *m);             /* pods12 */
void pods_get(PodsState *s) {
	*s = gS;
	if (podsNoAnc(gS.model)) {                     /* pods12 */
		s->mode = 0;
		s->ca = 0;
		s->strength = -1;
		s->allowOff = 0;
	}
	pods_plain_name(gS.name, s->name, sizeof(s->name));   /* 26 Nov: without " - Find My" */
	s->paired = gPaired;                           /* 2.9.8, second round */
	s->leftMin = gLeftMin;
	s->wornToday = gWorn;
	pods_fill_handoff(s);
}

static int sendPkt(const uint8_t *p, int n) {
	if (!gCh || n > 40)
		return -1;
	uint8_t *b = gBuf[gBufN++ & 7];
	memcpy(b, p, (size_t)n);
	int r = ((int (*)(id, SEL, void *, uint16_t, void *))objc_msgSend)(gCh, S("writeAsync:length:refcon:"), b, (uint16_t)n, (void *)0);
	if (r)
		gS.err = r;
	return r;
}
static int control(int ident, int v) {               /* r1529r: the write's result (0 sent) */
	uint8_t p[11] = {4, 0, 4, 0, 9, 0, (uint8_t)ident, (uint8_t)v, 0, 0, 0};
	return sendPkt(p, 11);
}
static void sendSetup(void) {
	/* 2.9.4: the bytes a Mac sends (LibrePods AAP Definitions, PacketLogger on macOS 15): features FF - D7 left Adaptive
	   and Conversation Awareness during playback off, so the AirPods answered an Adaptive request with another mode -
	   and notifications FF FF FE FF.
	   2.9.5 (26 Nov logs, AirPods Pro 2 A3064 on 10.9.5): with FF FF FE FF no battery packet (0x04) came in 3 minutes
	   (b=-1,-1,-1 from 03:23:44 to 03:26:29) while ear packets did; 2.9.3's FF FF FF FF had batteries 1 s after the
	   open (01:26:49 b=82,82). Notifications back to all bits; features stay 0x4D (Adaptive / Conversation Awareness). */
	static const uint8_t ff[14] = {4, 0, 4, 0, 0x4D, 0, 0xFF, 0, 0, 0, 0, 0, 0, 0};
	static const uint8_t rn[10] = {4, 0, 4, 0, 0x0F, 0, 0xFF, 0xFF, 0xFF, 0xFF};
	sendPkt(ff, 14);
	sendPkt(rn, 10);
	gStage = 2;
	if (pods_stem_get())
		control(0x39, 0x07);                       /* 2.9.8: one, two and three presses come to the app */
}

/* a media key as the keyboard sends it (NSSystemDefined event, subtype 8): 16 Play / Pause, 19 next (the fast-forward
   key Apple keyboards send), 20 previous (rewind) */
/* r1529u (idle sleep audit): tap 0 = kCGHIDEventTap (through IOHIDSystem: counts as user input, resets HIDIdleTime) for
   real presses (stem, launch key); tap 1 = kCGSessionEventTap (r1529u2: no longer used: the automatic pauses and
   resumes tell the player directly, playerTell below) */
/* selfix7e: -[NSEvent CGEvent] is 10.5, so 10.4 could not post a media key at all (the send raised). There the same
   event (NX_SYSDEFINED, subtype 8 = the auxiliary keys) goes to IOHIDSystem with IOHIDPostEvent (IOKit, 10.0 on), as
   a keyboard driver's own media keys do; it counts as user input like tap 0. */
struct PodsIOGPoint { short x, y; };
void (*pods_avrcp_cb)(void);                      /* wifi34: unset in the pane */
void (*pods_perm_cb)(int what);                  /* perm7h: the menu app's Permissions window (unset in the pane) */
extern int IOServiceOpen(unsigned int service, unsigned int owningTask, unsigned int type, unsigned int *connect);
extern unsigned int mach_task_self_;
static void mediaKeyOld(long key, int down) {
	static unsigned int conn;
	int (*post)(unsigned int, unsigned int, struct PodsIOGPoint, const void *, unsigned int, unsigned int, unsigned int) =
		(int (*)(unsigned int, unsigned int, struct PodsIOGPoint, const void *, unsigned int, unsigned int, unsigned int))
		dlsym(RTLD_DEFAULT, "IOHIDPostEvent");
	struct { short reserved, subType; int l[15]; } ev;   /* NXEventData.compound, in room for the whole union */
	struct PodsIOGPoint loc = {0, 0};
	if (!post)
		return;
	if (!conn) {
		io_object_t hid = IOServiceGetMatchingService(0, IOServiceMatching("IOHIDSystem"));
		if (hid) {
			if (IOServiceOpen(hid, mach_task_self_, 1, &conn) != 0)   /* kIOHIDParamConnectType */
				conn = 0;
			IOObjectRelease(hid);
		}
	}
	if (!conn)
		return;
	memset(&ev, 0, sizeof(ev));
	ev.subType = 8;                                /* NX_SUBTYPE_AUX_CONTROL_BUTTONS */
	ev.l[0] = (int)((key << 16) | ((down ? 0xAL : 0xBL) << 8));
	post(conn, 14, loc, &ev, 2, 0, 0);             /* NX_SYSDEFINED, kNXEventDataVersion */
}
static void mediaKeyT(long key, int tap) {
	void (*post)(int, void *) = (void (*)(int, void *))dlsym(RTLD_DEFAULT, "CGEventPost");
	if (darwin() >= 18 && pods_perm_cb) {          /* perm7h: 10.14 on, a posted key needs Accessibility; read live */
		unsigned char (*trusted)(void) = (unsigned char (*)(void))dlsym(RTLD_DEFAULT, "AXIsProcessTrusted");
		if (trusted && !trusted())
			pods_perm_cb(1);
	}
	id cls = C("NSEvent");
	if (!post || !cls)
		return;
	PPoint pt = {0, 0};
	for (int down = 1; down >= 0; down--) {
		long d1 = (key << 16) | ((down ? 0xAL : 0xBL) << 8);
		id e = ((id (*)(id, SEL, unsigned long, PPoint, unsigned long, double, long, id, short, long, long))objc_msgSend)(cls,
			S("otherEventWithType:location:modifierFlags:timestamp:windowNumber:context:subtype:data1:data2:"),
			14UL, pt, down ? 0xA00UL : 0xB00UL, 0.0, 0L, (id)0, (short)8, d1, -1L);
		if (!responds(e, "CGEvent")) {             /* selfix7e: 10.4 */
			mediaKeyOld(key, down);
			continue;
		}
		void *cg = (void *)m0(e, "CGEvent");
		if (cg)
			post(tap, cg);
	}
}
static void mediaKeyK(long key) { mediaKeyT(key, 0); }

/* r1529u2 (owner's sleep log pass): the app's own pauses and resumes (an AirPod out / back in, a drop or disconnect
   while playing, carrying on after a drop) no longer post a media key: a synthetic key counts as user activity and, up
   to 10.11, starts iTunes. The player is told directly instead, and only when it is already running: iTunes (Music on
   10.15+) by AppleScript, checked in the running-apps list first so it is never launched; other players get nothing.
   A pause is only sent when it is playing and a resume only when it is paused, so a stopped player is never started.
   Stem presses and the launch key stay real media keys (mediaKeyK). */
static int appRunning(const char *bid) {
	id cls = C("NSRunningApplication");
	if (cls && responds(cls, "runningApplicationsWithBundleIdentifier:")) {
		CFStringRef b = cs(bid);
		long n = b ? cnt(((id (*)(id, SEL, id))objc_msgSend)(cls, S("runningApplicationsWithBundleIdentifier:"), (id)b)) : 0;
		if (b) CFRelease(b);
		return n > 0;
	}
	id apps = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "launchedApplications");   /* 10.4 / 10.5 */
	CFStringRef key = cs("NSApplicationBundleIdentifier");
	int found = 0;
	for (long i = 0, n = cnt(apps); i < n && !found && key; i++) {
		id b = ((id (*)(id, SEL, id))objc_msgSend)(at(apps, i), S("objectForKey:"), (id)key);
		char t[64];
		if (b && CFGetTypeID((CFTypeRef)b) == CFStringGetTypeID() &&
				CFStringGetCString((CFStringRef)b, t, sizeof(t), kCFStringEncodingUTF8) && !strcmp(t, bid))
			found = 1;
	}
	if (key) CFRelease(key);
	return found;
}
enum { PLAYER_ITUNES = 1, PLAYER_MUSIC = 2 };
static int playerUp(void) {                        /* the running Apple player, 0 when none is */
	if (darwin() >= 19 && appRunning("com.apple.Music"))
		return PLAYER_MUSIC;
	return appRunning("com.apple.iTunes") ? PLAYER_ITUNES : 0;
}
/* r1529y (RC item 9): below Darwin 19 a resume the app owes (it paused iTunes) while iTunes has been quit since starts
   iTunes first, hidden and in the background; the play goes to it from pods_tick once it runs (playerLaunchTick) */
static int gLaunchAt;
static int playerScript(int app, int play, int fromStop);
static int playerTell(int app, int play) {
	if (play && app == PLAYER_ITUNES && darwin() < 19 && !playerUp() && C("NSAppleScript")) {
		id ws = m0(C("NSWorkspace"), "sharedWorkspace");
		const char *sel = "launchAppWithBundleIdentifier:options:additionalEventParamDescriptor:launchIdentifier:";
		CFStringRef b = cs("com.apple.iTunes");
		int ok = b && responds(ws, sel) && ((BOOL (*)(id, SEL, id, unsigned long, id, id *))objc_msgSend)(ws, S(sel), (id)b,
			0x00100000UL | 0x00000200UL | 0x00010000UL /* hidden, not activated, async: the menu bar is not held while
			                                              it starts; playerLaunchTick waits for it */, (id)0, (id *)0);
		if (b) CFRelease(b);
		syslog(LOGN, "AspireSMC: AirPods: iTunes was paused by us and has been quit since: %s", ok ?
			"started it in the background to carry on" : "could not start it, nothing carried on");
		if (!ok)
			return 0;
		gLaunchAt = gTick ? gTick : 1;
		return app;
	}
	return playerScript(app, play, 0);
}
static void playerLaunchTick(void) {
	if (!gLaunchAt)
		return;
	int up = playerUp() == PLAYER_ITUNES;
	if (up && gTick - gLaunchAt >= 2) {
		gLaunchAt = 0;
		syslog(LOGN, "AspireSMC: AirPods: iTunes is up, %s", playerScript(PLAYER_ITUNES, 1, 1) ? "playing again" :
			"it did not play");
	} else if (gTick - gLaunchAt > 40) {
		gLaunchAt = 0;
		syslog(LOGN, "AspireSMC: AirPods: iTunes did not start within 40 s, nothing carried on");
	}
}
/* pause (play 0) or play (play 1) the running player; returns the player it acted on, 0 when nothing was done.
   fromStop: play also when stopped (an iTunes just started for a resume) */
static int playerScript(int app, int play, int fromStop) {
	if (!app || playerUp() != app || !C("NSAppleScript"))
		return 0;
	/* "application id" is AppleScript 2.0 (10.5); 10.4 names it, which also finds the running one */
	const char *who = app == PLAYER_MUSIC ? "id \"com.apple.Music\"" : darwin() >= 9 ? "id \"com.apple.iTunes\"" : "\"iTunes\"";
	char src[320];
	snprintf(src, sizeof(src), "with timeout of 5 seconds\ntell application %s\nif player state is %s then\n%s\n"
		"return 1\nend if\nend tell\nend timeout\nreturn 0", who, !play ? "playing" : fromStop ? "not playing" : "paused",
		play ? "play" : "pause");
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	CFStringRef s = cs(src);
	id scr = s ? ((id (*)(id, SEL, id))objc_msgSend)(m0(C("NSAppleScript"), "alloc"), S("initWithSource:"), (id)s) : 0;
	id err = 0;
	id res = scr ? ((id (*)(id, SEL, id *))objc_msgSend)(scr, S("executeAndReturnError:"), &err) : 0;
	int done = res && ((int (*)(id, SEL))objc_msgSend)(res, S("int32Value")) == 1;
	if (!res) {
		CFStringRef k = cs("NSAppleScriptErrorNumber");
		id num = err && k ? ((id (*)(id, SEL, id))objc_msgSend)(err, S("objectForKey:"), (id)k) : 0;
		syslog(LOGN, "AspireSMC: AirPods: %s to %s did not work (%ld)", play ? "play" : "pause",
			app == PLAYER_MUSIC ? "Music" : "iTunes", num ? ((long (*)(id, SEL))objc_msgSend)(num, S("longValue")) : 0L);
		if (num && ((long (*)(id, SEL))objc_msgSend)(num, S("longValue")) == -1743 && pods_perm_cb)
			pods_perm_cb(2);                       /* perm7h: Automation refused */
		if (k) CFRelease(k);
	}
	m0(scr, "release");
	if (s) CFRelease(s);
	m0(pool, "drain");
	return done ? app : 0;
}
static const char *playerName(int app) { return app == PLAYER_MUSIC ? "Music" : "iTunes"; }
void pods_mediakey(void) { mediaKeyK(16); }       /* launch key: a real press */

/* r1529u (10.9 coreaudiod crash at the AirPods' disconnect): not while a device goes (aud_calming), and only on the
   AirPods: when the output is elsewhere by then, the level is put back on them at their next connection (volKeep) */
static int gDuckBack = -1, gEarRouteAt, gEarKey, gEarRouteBy;
static void unduck(void) {
	if (gDuckFrom < 0 || aud_calming())
		return;
	static AudState a;
	aud_read(&a);
	if (a.out.cur >= 0 && a.out.cur < a.out.ndev && isPods(a.out.devName[a.out.cur]))
		aud_set_volume(0, gDuckFrom);
	else
		gDuckBack = gDuckFrom;
	gDuckFrom = -1;
}

/* 2.9.8, second round: the next noise mode, in the order a newer iPhone lists them (Noise Cancellation, Adaptive,
   Transparency, Off) and only those in the AirPods' press-and-hold set when they report one */
static int command(int cmd, int v);
static int gNoisy;                                 /* the mode change is to be shown (a stem press, a launch key) */
static void noiseNext(void) {
	static const int order[4] = {2, 4, 3, 1};
	int ok[5] = {0, 0, 0, 0, 0}, at = -1;
	for (int m = 1; m <= 4; m++)
		ok[m] = gS.cycle ? (gS.cycle >> (m - 1)) & 1 : m == 2 || m == 3 || (m == 4 && pods_adaptive(&gS) > 0);
	for (int i = 0; i < 4; i++)
		if (order[i] == gS.mode) at = i;
	for (int j = 1; j <= 4; j++) {
		int m = order[(at + j + 4) % 4];
		if (ok[m] && m != gS.mode) {
			gNoisy = 1;
			command(PODS_CMD_MODE, m);
			gNoisy = 0;
			return;
		}
	}
}
/* what a stem press does (PodsStem1 / 2 / 3): media keys as the keyboard sends them (0 / 1 are the volume keys, so
   the system shows its own volume display) or the next noise mode */
static void stemDo(int act) {
	switch (act) {
	case PODS_ACT_PLAY:    mediaKeyK(16); break;
	case PODS_ACT_NEXT:    mediaKeyK(19); break;
	case PODS_ACT_PREV:    mediaKeyK(20); break;
	case PODS_ACT_VOLUP:   mediaKeyK(0); break;
	case PODS_ACT_VOLDOWN: mediaKeyK(1); break;
	case PODS_ACT_NOISE:   noiseNext(); break;
	default: break;
	}
}

/* 2.9.6 (on request): as a Mac does it, putting an AirPod
   in moves the sound to the AirPods when something else is the output (PodsEarRoute, on by default). The CoreAudio
   device is found by the AirPods' Bluetooth name, the one the HAL shows for them. */
/* audio7 (10.11 log: the sound output went between the AirPods and the built-in output 4 times in 75 s): the AirPods as
   a sound output - 0 not listed, 1 listed but not the output, 2 the output - and how many seconds that has held. The
   automatic switches to them (earRoute, backOut) act only on a state that has held PODS_SETTLE s. Sampled where the
   sound state is read anyway (outTick, backOut, a pending earRoute): no timer of its own. Nothing logs a device name. */
#define PODS_SETTLE 10
static int gPoSt = -1, gPoStAt;
static int sameDev(const char *dev, const char *nm);
static int podsOutHeld(const AudState *a, const char *nm) {
	int st = 0;
	for (int i = 0; i < a->out.ndev; i++)
		if (sameDev(a->out.devName[i], nm))
			st = i == a->out.cur ? 2 : st ? st : 1;
	if (st != gPoSt) {
		gPoSt = st;
		gPoStAt = gTick;
	}
	return gTick - gPoStAt;
}
static const char *outKind(const AudState *a, int i) {   /* an output for the log, without its name */
	const char *n = i >= 0 && i < a->out.ndev ? a->out.devName[i] : "";
	return n[0] && !aud_is_bt(a->out.dev[i]) && !strstr(n, "Digital") && !strstr(n, "HDMI") &&
		(strstr(n, "Built-in") || strstr(n, "Internal") || strstr(n, "Speaker")) ? "the built-in output" : "another output";
}
/* pods22: the AirPods can be listed twice on 10.5 - 10.7, as a telephone headset (8000 Hz) and in stereo. Opening the
   telephone one is what lost the link there: in the logs of 17, 18 and 25 Dec every link that went 21 s after its last
   packet (four of four) went silent the second sound opened on it. So never that one while the stereo one is there */
static int stereoOf(const AudState *a, int i) {
	if (aud_dev_rate(a->out.dev[i]) != 8000)
		return i;
	for (int j = 0; j < a->out.ndev; j++)
		if (j != i && isPods(a->out.devName[j]) && aud_dev_rate(a->out.dev[j]) >= 32000)
			return j;
	return i;
}
/* audio7: 0 = done or nothing to do, > 0 = ask again in that many seconds (the state has not held 10 s); asked (Use Them
   Here) acts at once */
static int earRoute(int asked) {
	static AudState a;
	aud_read(&a);
	if (!gS.name[0] || a.out.cur < 0 || a.out.cur >= a.out.ndev)
		return 0;
	int held = podsOutHeld(&a, gS.name);
	if (isPods(a.out.devName[a.out.cur]))
		return 0;                                  /* already the output */
	for (int i = 0; i < a.out.ndev; i++)
		if (isPods(a.out.devName[i])) {
			if (!asked && held < PODS_SETTLE)
				return 2;
			int r = aud_set_default(0, a.out.dev[stereoOf(&a, i)]);
			syslog(LOGN, "AspireSMC: AirPods: %s, sound output moved from %s to the AirPods (%s)",
				asked ? "asked for here" : "put in", outKind(&a, a.out.cur), r == 0 ? "ok" : "failed");
			return 0;
		}
	return 0;
}

/* r1529y (RC item 5): an ear change acts only once it has held 1.5 s (a pod turned in the ear reports out and in), and
   not in the first 10 s of a connection, while the state settles (earTick, from pods_tick) */
static int gEarPend, gEarPendWas, gEarAt;
static double gEarPendAt;
static void earChange(int was);
static void earTick(void) {
	if (!gEarPend || CFAbsoluteTimeGetCurrent() - gEarPendAt < 1.5)
		return;
	gEarPend = 0;
	if (gS.link == 2 && gLink2At && gTick - gLink2At >= 10)
		earChange(gEarPendWas);
}
static void earChange(int was) {
	int now = (gS.ear[0] == 0) + (gS.ear[1] == 0);
	if (was < 0 || now == was)
		return;
	gEarAt = gTick;                                /* pods20: avKey */
	if (was == 0 && now > 0 && prefGetNum(APPID, "PodsEarRoute", 1)) {
		gEarRouteAt = gTick + 1;                   /* r1529u: from the tick, not inside the Bluetooth callback */
		gEarRouteBy = gTick + 31;                  /* audio7: waits for a settled output 30 s at most */
	}
	if (now == 0)
		gEarRouteAt = 0;                            /* audio7: out of both ears again: no switch to them */
	if (!prefGetNum(APPID, "PodsEarPause", 1))
		return;
	if (now < was && gEarKey) {
		gEarKey = 0;                               /* out again before the pending "back in": still paused */
		return;
	}
	if (now < was && !gWePaused && aud_out_running()) {
		gWePaused = playerTell(playerUp(), 0);     /* r1529u2: the player that was paused, 0 none */
		if (gWePaused)
			syslog(LOGN, "AspireSMC: AirPods: taken out, %s paused", playerName(gWePaused));
	} else if (now > was && gWePaused) {
		if (gEarRouteAt) {
			gEarKey = 1;                           /* r1529u: after earRoute on the tick, so it does not play on the speakers */
			return;
		}
		if (playerTell(gWePaused, 1))
			syslog(LOGN, "AspireSMC: AirPods: back in, %s playing again", playerName(gWePaused));
		gWePaused = 0;
	}
}

/* 26 Nov (AirPods, new this round): when they go, the time and the last battery levels are kept (pref PodsSeen), so the
   menu and the pane can say "Last connected at 17:05: L 80 %, R 75 %, case 60 %" while they are away */
static void seenSave(void) {
	if (gS.link != 2 || (gS.batt[0] < 0 && gS.batt[1] < 0 && gS.batt[2] < 0))
		return;
	char b[64];
	snprintf(b, sizeof(b), "%.0f;%d;%d;%d", CFAbsoluteTimeGetCurrent(), gS.batt[0], gS.batt[1], gS.batt[2]);
	prefSetStr(APPID, "PodsSeen", b);
}
/* "at 17:05" today, else "on 2 Dec, 17:05" (at: CFAbsoluteTime) */
static void whenText(double at, char *out, size_t n) {
	long tt = (long)(at + 978307200.0), now = time(0);
	struct mon_tm a, c;
	localtime_r(&tt, &a);
	localtime_r(&now, &c);
	static const char *mon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	if (a.tm_year == c.tm_year && a.tm_yday == c.tm_yday)
		snprintf(out, n, "at %d:%02d", a.tm_hour, a.tm_min);
	else
		snprintf(out, n, "on %d %s, %d:%02d", a.tm_mday, mon[a.tm_mon % 12], a.tm_hour, a.tm_min);
}
/* r1529r (new idea): the last 10 connections, PodsHistory[i] = "<start> <seconds> <L>,<R>,<case> <L>,<R>,<case>
   <worn seconds> <how>" (start: CFAbsoluteTime; levels at the start, then at the end, -1 not reported; how: d went,
   a Disconnect asked, s the laptop slept). Text: "Connected at 14:05 for 1 h 20 min: left 90 to 60 %, right 88 to
   58 %, case 70 to 65 %; worn 1 h 10 min". 0 = no such entry. */
int pods_history_text(int i, char *out, size_t n) {
	char b[96], when[32], len[32], parts[112], worn[32];
	double at = 0;
	int sec = 0, ws = 0, v0[3], v1[3];
	char how = 'd';
	out[0] = 0;
	if (!prefListGet("PodsHistory", i, b, sizeof(b)) || sscanf(b, "%lf %d %d,%d,%d %d,%d,%d %d %c", &at, &sec, &v0[0], &v0[1],
			&v0[2], &v1[0], &v1[1], &v1[2], &ws, &how) < 9 || at <= 0)
		return 0;
	whenText(at, when, sizeof(when));
	hm(sec / 60, len, sizeof(len));
	static const char *nm[3] = {"left", "right", "case"};
	size_t j = 0;
	parts[0] = 0;
	for (int k = 0; k < 3; k++) {
		if (v1[k] < 0 && v0[k] < 0)
			continue;
		if (v0[k] >= 0 && v1[k] >= 0 && v0[k] != v1[k])
			j += (size_t)snprintf(parts + j, sizeof(parts) - j, "%s%s %d to %d %%", j ? ", " : "", nm[k], v0[k], v1[k]);
		else
			j += (size_t)snprintf(parts + j, sizeof(parts) - j, "%s%s %d %%", j ? ", " : "", nm[k], v1[k] >= 0 ? v1[k] : v0[k]);
		if (j >= sizeof(parts)) { j = sizeof(parts) - 1; break; }
	}
	hm(ws / 60, worn, sizeof(worn));
	snprintf(out, n, "Connected %s for %s%s%s%s%s%s", when, len, j ? ": " : "", parts, ws >= 60 ? "; worn " : "",
		ws >= 60 ? worn : "", how == 's' ? " (until the laptop slept)" : how == 'a' ? " (until you disconnected them)" : "");
	return 1;
}
/* r1529v: the menu's short form of PodsHistory[i]: "At 14:05, 1 h 20 min: left 30 %, right 28 % used" (a bud that
   charged or was not reported is left out). 0 = no such entry. */
int pods_history_short(int i, char *out, size_t n) {
	char b[96], when[32], len[32], parts[64];
	double at = 0;
	int sec = 0, ws = 0, v0[3], v1[3];
	char how = 'd';
	out[0] = 0;
	if (!prefListGet("PodsHistory", i, b, sizeof(b)) || sscanf(b, "%lf %d %d,%d,%d %d,%d,%d %d %c", &at, &sec, &v0[0], &v0[1],
			&v0[2], &v1[0], &v1[1], &v1[2], &ws, &how) < 9 || at <= 0)
		return 0;
	whenText(at, when, sizeof(when));
	if (when[0] >= 'a' && when[0] <= 'z')
		when[0] = (char)(when[0] - 32);
	hm(sec / 60, len, sizeof(len));
	size_t j = 0;
	parts[0] = 0;
	for (int k = 0; k < 2; k++)
		if (v0[k] >= 0 && v1[k] >= 0 && v0[k] > v1[k] && j + 20 < sizeof(parts))
			j += (size_t)snprintf(parts + j, sizeof(parts) - j, "%s%s %d %%", j ? ", " : "", k ? "right" : "left", v0[k] - v1[k]);
	snprintf(out, n, "%s, %s%s%s%s", when, len, j ? ": " : "", parts, j ? " used" : "");
	return 1;
}
/* r1529r: charging seen while connected (the battery packet's charging flag; the case reports while a pod is in it),
   the last 10: PodsCharges[i] = "<start> <seconds> <L|R|C> <from> <to>". Text: "Case charged 40 to 75 % at 14:05
   (50 min)". The case lid is not in the AAP battery packets, so there is no lid history. */
int pods_charge_text(int i, char *out, size_t n) {
	char b[64], when[32], len[32], w = 0;
	double at = 0;
	int sec = 0, a = -1, z = -1;
	out[0] = 0;
	if (!prefListGet("PodsCharges", i, b, sizeof(b)) || sscanf(b, "%lf %d %c %d %d", &at, &sec, &w, &a, &z) != 5 || at <= 0)
		return 0;
	whenText(at, when, sizeof(when));
	hm(sec / 60, len, sizeof(len));
	snprintf(out, n, "%s charged %d to %d %% %s (%s)", w == 'L' ? "Left AirPod" : w == 'R' ? "Right AirPod" : "Case", a, z,
		when, len);
	return 1;
}
int pods_seen_text(char *out, size_t n) {
	char b[64];
	double at = 0;
	int v[3] = {-1, -1, -1};
	out[0] = 0;
	if (!prefGetStr(APPID, "PodsSeen", b, sizeof(b)) || sscanf(b, "%lf;%d;%d;%d", &at, &v[0], &v[1], &v[2]) != 4 || at <= 0)
		return 0;
	char when[32], parts[64];
	whenText(at, when, sizeof(when));
	size_t j = 0;
	static const char *nm[3] = {"left", "right", "case"};
	parts[0] = 0;
	for (int k = 0; k < 3; k++)
		if (v[k] >= 0 && v[k] <= 100 && j + 16 < sizeof(parts))
			j += (size_t)snprintf(parts + j, sizeof(parts) - j, "%s%s %d %%", j ? ", " : "", nm[k], v[k]);
	snprintf(out, n, j ? "Last connected %s: %s" : "Last connected %s", when, parts);
	return 1;
}

/* 3.3.5 (2 Dec, on request; 27 Nov 16:15 - 16:55 on 10.11: five drops in 40 min, three "worn
   0 min"): the AirPods hand themselves to the owner's iCloud devices when this host does not say it owns the audio
   connection. While a program plays to them (aud_bt_out_playing: two passive CoreAudio reads), the AAP control
   "owns connection" (0x06) is set to 1; 30 s after the playback really ends, and at every drop - the sleep closes the
   channel first - it is given back. No power assertion, no HID or media event, no audio IO of its own.
   r1529r (owner: an iPhone took them in every pause, e.g. a paused VacuumTube video): the claim is kept while the
   sound output is still the AirPods, and given back only after 4 min with nothing played and the output elsewhere. */
static int gOwn, gOutPods, gOutPodsAt;           /* r1529v review: gOutPodsAt, the tick they were last seen as the output */
static long gOwnSeen;
int pods_owning(void) { return gOwn; }

/* ---- pods-handoff (4 Dec; on request, "often gives connection back to my icloud macs/iphone") ----
   What the logs show (10.9.5, 3 Dec 03:25 - 04:20, seven connections in a row, both buds in the ears): the whole link
   went 15 - 17 s (four times) or 27 - 30 s (three times) after the control channel opened, whatever played, with the
   AirPods still talking a second before. A radio problem does not keep time like that; a timer in the AirPods does.
   What the research shows (LibrePods, linux/README "Troubleshooting": with Apple's Device ID "the AirPods disconnect
   after a short period of time ... expecting some information from an Apple device"; its Android service and
   AACPManager.kt): AirPods hold two hosts at once. To a host whose Device ID record is Apple's - OS X's own Bluetooth
   stack, so this laptop - they speak the hand-off protocol: the list of connected hosts (0x2E), who is the sound source
   (0x0E), who owns the connection (control 0x06), and messages relayed between the hosts (0x10 out, 0x11 in). An
   iPhone or iCloud Mac that finds this laptop on the list writes to it and waits for the answers a Mac gives. Until now
   this app sent "owns connection = 1" and nothing else: no answer to the other host, no request to it, and the release
   was the wrong value (2; it is 0). So the other device and the AirPods settled it without us, and we lost the link.
   Now the laptop does what a Mac does:
   - every other host on the list is told who we are (media information + "new TiPi device"), once each;
   - when sound starts here: owns = 1, then media information, the "moved" banner and the hijack request to each other
     host, so the iPhone shows "Moved to Mac" and lets go instead of fighting for them;
   - when another host asks for them (SetOwnershipToFalse) or becomes the sound source: owns = 0, iTunes / Music is
     paused if it was playing to them, a notice says where they went, and nothing is claimed back until sound is
     started here again (10 s at least; 60 s when the other device's "give them back" banner was tapped);
   - PodsHandoff (on): off = the old behaviour, the claim only, nothing sent to or taken from the other hosts.
   The relayed messages are OPACK dictionaries (checked against the lengths in LibrePods' captures: 0x40 + n a string
   of n bytes, 0x08 + n the number n, 0x30 / 0x31 an 8 / 16 bit number, 0x01 true, 0xE0 + n a dictionary of n pairs),
   so they are built with this laptop's own address and model, not copied bytes.
   No timer, no power assertion, no audio IO: everything runs from the Bluetooth callback or the 1 s pods_tick. */
int pods_handoff_get(void) { return prefGetNum(APPID, "PodsHandoff", 1); }
void pods_handoff_set(int on) { prefSetNum(APPID, "PodsHandoff", on ? 1 : 0, 0); }
static void notifyK(const char *kind, int important, const char *title, const char *body);
static const char *shown(void);
enum { HO_MAX = 3 };
static struct { uint8_t mac[6], kind, told; char name[32]; } gHo[HO_MAX];   /* the other hosts, address as the list gives it */
static char gHoAwayName[32];                       /* round 2: the name of the device that has the sound */
static int gHoSrcAt, gHoPaused, gHoCallAway, gHoBackDo, gHoFlip;
static int gHoN, gHoSrc, gHoCall, gHoAway, gHoAwayAt, gHoRev, gHoAwayDo, gHoAwayKind, gHoTakeAt, gHoLines, gHoNoSelf;
static int gHoNWas, gHoAwayWas;                    /* as they were when the channel went (lossWhy) */
static uint8_t gSelf[6], gCtlSeen[32];
static char gSelfStr[18], gSelfName[24];
static uint8_t gBig[16][200];
static int gBigN;
const char *pods_kind_name(int k) {
	static const char *const n[7] = {"another device", "iPhone", "iPad", "Mac", "Apple Watch", "Apple TV", "Apple Vision Pro"};
	return n[k >= 0 && k < 7 ? k : 0];
}
static int macEq(const uint8_t *a, const uint8_t *b) {
	int d = 0;
	for (int i = 0; i < 6; i++) d |= a[i] ^ b[i];
	return !d;
}
/* this laptop's Bluetooth address ("00-1b-..." from IOBluetoothHostController) and the name the other hosts see: the
   Mac model this system reports (hw.model, "MacBookPro4,1"), so an iPhone files it under Macs */
static int selfMac(void) {
	if (gSelfStr[0])
		return 1;
	id hc = C("IOBluetoothHostController");        /* selfix7e: public from 10.5 only, so asked first */
	id c = responds(hc, "defaultController") ? m0(hc, "defaultController") : 0;
	id s = responds(c, "addressAsString") ? m0(c, "addressAsString") : 0;
	char t[40];
	int nib = 0;
	uint8_t m[6] = {0, 0, 0, 0, 0, 0};
	if (!s || !CFStringGetCString((CFStringRef)s, t, sizeof(t), kCFStringEncodingUTF8))
		return 0;
	for (const char *q = t; *q && nib < 12; q++) {
		int v = *q >= '0' && *q <= '9' ? *q - '0' : *q >= 'a' && *q <= 'f' ? *q - 'a' + 10 : *q >= 'A' && *q <= 'F' ? *q - 'A' + 10 : -1;
		if (v < 0)
			continue;
		m[nib / 2] = (uint8_t)(m[nib / 2] << 4 | v);
		nib++;
	}
	if (nib != 12 || !(m[0] | m[1] | m[2] | m[3] | m[4] | m[5]))
		return 0;
	memcpy(gSelf, m, 6);
	snprintf(gSelfStr, sizeof(gSelfStr), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
	char hw[40];
	size_t hn = sizeof(hw) - 1;
	memset(hw, 0, sizeof(hw));
	if (sysctlbyname("hw.model", hw, &hn, 0, 0) != 0 || !strstr(hw, "Mac") || strlen(hw) > 20)
		snprintf(hw, sizeof(hw), "Mac");
	snprintf(gSelfName, sizeof(gSelfName), "%s", hw);
	return 1;
}
static int sendBig(const uint8_t *p, size_t n) {
	if (!gCh || n > sizeof(gBig[0]))
		return -1;
	uint8_t *b = gBig[gBigN++ & 15];
	memcpy(b, p, n);
	int r = ((int (*)(id, SEL, void *, uint16_t, void *))objc_msgSend)(gCh, S("writeAsync:length:refcon:"), b, (uint16_t)n, (void *)0);
	if (r)
		gS.err = r;
	return r;
}
/* a relayed message: 04 00 04 00 | 10 00 | the target's address, last byte first | length (16 bit) | 01 | dictionary */
typedef struct { uint8_t b[200]; size_t n; int pairs, bad; } HoMsg;
static void hoBegin(HoMsg *m, const uint8_t *mac) {
	static const uint8_t h[6] = {4, 0, 4, 0, 0x10, 0};
	memcpy(m->b, h, 6);
	for (int i = 0; i < 6; i++)
		m->b[6 + i] = mac[5 - i];
	m->n = 16;
	m->pairs = m->bad = 0;
}
static void hoStr(HoMsg *m, const char *s) {
	size_t l = strlen(s);
	if (l > 32 || m->n + l + 1 > sizeof(m->b)) { m->bad = 1; return; }
	m->b[m->n++] = (uint8_t)(0x40 + l);
	memcpy(m->b + m->n, s, l);
	m->n += l;
}
static void hoNum(HoMsg *m, int v) {
	if (m->n + 3 > sizeof(m->b)) { m->bad = 1; return; }
	if (v >= 0 && v <= 39)
		m->b[m->n++] = (uint8_t)(0x08 + v);
	else if (v >= -128 && v <= 127) {
		m->b[m->n++] = 0x30;
		m->b[m->n++] = (uint8_t)v;
	} else {
		m->b[m->n++] = 0x31;
		m->b[m->n++] = (uint8_t)(v & 0xFF);
		m->b[m->n++] = (uint8_t)((v >> 8) & 0xFF);
	}
}
static void hoKS(HoMsg *m, const char *k, const char *v) { hoStr(m, k); hoStr(m, v); m->pairs++; }
static void hoKN(HoMsg *m, const char *k, int v) { hoStr(m, k); hoNum(m, v); m->pairs++; }
static void hoKT(HoMsg *m, const char *k) {
	hoStr(m, k);
	if (m->n < sizeof(m->b)) m->b[m->n++] = 0x01; else m->bad = 1;
	m->pairs++;
}
static int hoSend(HoMsg *m) {
	size_t len = m->n - 14;
	if (m->bad || m->pairs > 14)
		return -1;
	m->b[12] = (uint8_t)(len & 0xFF);
	m->b[13] = (uint8_t)(len >> 8);
	m->b[14] = 0x01;
	m->b[15] = (uint8_t)(0xE0 + m->pairs);
	return sendBig(m->b, m->n);
}
static const char *hoApp(void) {
	int a = playerUp();
	return a == PLAYER_MUSIC ? "com.apple.Music" : a == PLAYER_ITUNES ? "com.apple.iTunes" : "com.apple.Safari";
}
/* "here I am" for a host new on the list: media information for a new device, then the new-TiPi message */
static int hoHello(int i) {
	HoMsg m;
	int pl = gPlayAt != 0, r;
	hoBegin(&m, gHo[i].mac);
	hoKS(&m, "playingApp", pl ? hoApp() : "NA");
	hoKS(&m, "hostStreamingState", pl ? "YES" : "NO");
	hoKS(&m, "btAddress", gSelfStr);
	hoKS(&m, "btName", gSelfName);
	hoKN(&m, "otherDeviceAudioCategory", pl ? 301 : 100);
	r = hoSend(&m);
	hoBegin(&m, gHo[i].mac);
	hoKN(&m, "idleTime", 0);
	hoKT(&m, "newTipi");
	hoKS(&m, "btAddress", gSelfStr);
	hoKS(&m, "btName", gSelfName);
	hoKN(&m, "nearbyAudioScore", 6);
	return r | hoSend(&m);
}
/* sound started here: media information, the "moved to ..." banner, and the request to let go */
static int hoHijack(int i) {
	HoMsg m;
	int r;
	hoBegin(&m, gHo[i].mac);
	hoKS(&m, "PlayingApp", hoApp());
	hoKS(&m, "HostStreamingState", "YES");
	hoKS(&m, "btAddress", gSelfStr);
	hoKS(&m, "btName", gSelfName);
	hoKN(&m, "otherDeviceAudioCategory", 301);
	r = hoSend(&m);
	hoBegin(&m, gHo[i].mac);
	hoKT(&m, "SmartRoutingKeyShowNearbyUI");
	hoKN(&m, "localscore", 301);
	hoKS(&m, "reason", "hijackv2");
	hoKN(&m, "audioRoutingScore", 301);
	hoKT(&m, "audioRoutingSetOwnershipToFalse");
	hoKN(&m, "remotescore", 301);
	r |= hoSend(&m);
	hoBegin(&m, gHo[i].mac);
	hoKN(&m, "localscore", 100);
	hoKS(&m, "reason", "Hijackv2");
	hoKN(&m, "audioRoutingScore", 301);
	hoKT(&m, "audioRoutingSetOwnershipToFalse");
	hoKN(&m, "remotescore", 301);
	return r | hoSend(&m);
}
static void hoTake(const char *why) {
	int told = 0, bad = 0;
	control(0x06, 1);
	gOwn = 1;
	gHoAway = gHoRev = gHoAwayDo = gHoCallAway = gHoBackDo = gHoPaused = 0;
	gHoTakeAt = gTick;
	gStTake++;
	if (pods_handoff_get() && gHoN && selfMac())
		for (int i = 0; i < gHoN; i++) {
			bad |= hoHijack(i) != 0;
			told++;
		}
	if (told)
		syslog(LOGN, "AspireSMC: AirPods: %s - this laptop owns the connection; %d other device%s asked to let go%s", why,
			told, told == 1 ? "" : "s", bad ? " (a message was not sent)" : "");
	else
		syslog(LOGN, "AspireSMC: AirPods: %s - this laptop owns the connection (%s)", why,
			gHoN ? "hand-off messages are off" : "no other device is connected to them");
	gDirty = 1;
}
static int hoMayTake(void) {
	if (!pods_handoff_get())
		return 1;
	if (gHoSrc == 2 && gHoCall)                    /* a call on the other device is never taken from it */
		return 0;
	if (!gHoAway)
		return 1;
	/* round 2: the other device stopped (the AirPods said "no source" after it took them) and sound still plays here,
	   from a browser say, which hoTick cannot pause: 10 s of that and they are taken back */
	if (gHoSrc == 0 && gHoSrcAt > gHoAwayAt && gTick - gHoSrcAt >= 10 && gPlayAt && !gHoRev)
		return 1;
	/* another device has them: only for sound started here after that, 3 s into it (not for an alert sound) */
	return gPlayAt > gHoAwayAt + 2 && gTick - gPlayAt >= 3 && gTick - gHoAwayAt >= (gHoRev ? 60 : 10);
}
static int hoFind(const uint8_t *p, size_t n, const char *s) {
	size_t l = strlen(s);
	for (size_t i = 0; i + l <= n; i++) {
		size_t k = 0;
		while (k < l && p[i + k] == (uint8_t)s[k]) k++;
		if (k == l)
			return 1;
	}
	return 0;
}
/* the string after the key "btName" in a relayed dictionary: 0x40 + n and n bytes, or 0x61 and a length byte. Kept when
   it is 2 - 31 bytes of text; ';' (the state's separator) and control bytes become spaces */
static int hoName(const uint8_t *p, size_t n, char *out, size_t on) {
	static const char key[] = "btName";
	out[0] = 0;
	for (size_t i = 0; i + 6 + 2 <= n; i++) {
		size_t k = 0, l, at;
		while (k < 6 && p[i + k] == (uint8_t)key[k]) k++;
		if (k < 6)
			continue;
		at = i + 6;
		if (p[at] >= 0x41 && p[at] <= 0x60) { l = (size_t)(p[at] - 0x40); at++; }
		else if (p[at] == 0x61 && at + 1 < n) { l = p[at + 1]; at += 2; }
		else continue;
		if (l < 2 || l >= on || at + l > n)
			continue;
		for (size_t q = 0; q < l; q++)
			out[q] = p[at + q] < 0x20 || p[at + q] == ';' || p[at + q] == 0x7F ? ' ' : (char)p[at + q];
		out[l] = 0;
		return 1;
	}
	return 0;
}
static int hoIdx(const uint8_t *mac) {
	for (int i = 0; i < gHoN; i++)
		if (macEq(gHo[i].mac, mac))
			return i;
	return -1;
}
/* 0x2E: the hosts connected to the AirPods (count at 8, then 6 address bytes + 2 more for each) */
static void hoList(const uint8_t *p, size_t n) {
	uint8_t nm[HO_MAX][6], nk[HO_MAX], nt[HO_MAX];
	char nn[HO_MAX][32];
	int k = 0, self = selfMac(), changed;
	if (n < 9)
		return;
	for (int i = 0; i < p[8] && 9 + (size_t)i * 8 + 8 <= n && k < HO_MAX; i++) {
		const uint8_t *e0 = p + 9 + i * 8;
		uint8_t e[6];
		/* round 2: LibrePods reads the list's addresses first byte first. Should a firmware give them last byte first,
		   this laptop would not know itself on the list and would write to itself: both orders are tried, and the one
		   that finds this laptop is kept for the connection */
		if (self && !gHoFlip && !macEq(e0, gSelf)) {
			int rv = 1;
			for (int q = 0; q < 6; q++) rv &= e0[5 - q] == gSelf[q];
			if (rv) {
				gHoFlip = 1;
				syslog(LOGN, "AspireSMC: AirPods: the list gives addresses last byte first; read that way from here on");
			}
		}
		for (int q = 0; q < 6; q++) e[q] = gHoFlip ? e0[5 - q] : e0[q];
		if (self && macEq(e, gSelf))
			continue;
		int j = hoIdx(e);
		memcpy(nm[k], e, 6);
		nk[k] = j >= 0 ? gHo[j].kind : 0;
		nt[k] = j >= 0 ? gHo[j].told : 0;
		if (j >= 0) memcpy(nn[k], gHo[j].name, sizeof(nn[k])); else nn[k][0] = 0;
		k++;
	}
	changed = k != gHoN;
	for (int i = 0; i < k && !changed; i++)
		changed = !macEq(nm[i], gHo[i].mac);
	for (int i = 0; i < k; i++) {
		memcpy(gHo[i].mac, nm[i], 6);
		gHo[i].kind = nk[i];
		gHo[i].told = nt[i];
		memcpy(gHo[i].name, nn[i], sizeof(gHo[i].name));
	}
	gHoN = k;
	if (k > gStHosts)
		gStHosts = k;
	if (!k)
		gHoAway = gHoSrc = 0;
	if (changed) {
		syslog(LOGN, "AspireSMC: AirPods: %d device%s connected to them besides this laptop (the list has %d)", k,
			k == 1 ? " is" : "s are", p[8]);
		gDirty = 1;
	}
	if (!self) {
		if (k && !gHoNoSelf++)
			syslog(LOGN, "AspireSMC: AirPods: this system does not give its Bluetooth address: no hand-off messages");
		return;
	}
	if (!pods_handoff_get())
		return;
	for (int i = 0; i < k; i++)
		if (!gHo[i].told) {
			int r = hoHello(i);
			gHo[i].told = 1;
			syslog(LOGN, "AspireSMC: AirPods: told another device on them that this laptop is connected too (0x%x)", r);
		}
}
static int gLegStereo, gLegHeard;                  /* pods10: see legacyStereo */
static int gLegPlayAt, gLegFellBack;                /* pods11c: see legacyWatch */
static int gLegRetried, gLegBackAt;                 /* pods12: see legacyWatch */
static int gLegViaHp;                               /* pods13: this registration came from IOBluetoothAddHeadphones */
static uint32_t gLegBackTo;
/* pods12: models with no noise control at all (AirPods 1, 2, 3 and AirPods 4 without noise cancellation). Their
   firmware can still answer the listening-mode setting; the menu and the pane must not offer Pro controls for them. */
static int podsNoAnc(const char *m) {
	static const char *const k[] = {"A1523", "A1722", "A2031", "A2032", "A2564", "A2565", "A3050", "A3053", "A3054"};
	for (int i = 0; m && m[0] && i < (int)(sizeof(k) / sizeof(k[0])); i++)
		if (strstr(m, k[i]))
			return 1;
	return 0;
}
/* pods12: AirPods 4 (both kinds). Their firmware answers the first AVDTP (stereo) L2CAP connect with "refused, no
   resources" and then, about 0.4 s later, with "pending" and "success" on the same channel (developer.apple.com
   forums thread 816622). A stack that takes the refusal as final, as 10.5 / 10.6 do, never starts the stereo stream. */
static int pods4(const char *m) {
	static const char *const k[] = {"A3050", "A3053", "A3054", "A3055", "A3056", "A3057"};
	for (int i = 0; m && m[0] && i < (int)(sizeof(k) / sizeof(k[0])); i++)
		if (strstr(m, k[i]))
			return 1;
	return 0;
}
/* 0x0E: the sound source (address last byte first at 6, then 0 none, 1 a call, 2 media) */
static void hoSource(const uint8_t *p, size_t n) {
	uint8_t m[6];
	if (n < 13 || !selfMac())
		return;
	for (int i = 0; i < 6; i++)
		m[i] = p[11 - i];
	int src = p[12] == 0 ? 0 : macEq(m, gSelf) ? 1 : 2;
	if (src != gHoSrc) {
		int j = hoIdx(m);
		syslog(LOGN, "AspireSMC: AirPods: sound source is now %s (%s)", src == 0 ? "nobody" : src == 1 ? "this laptop" :
			pods_kind_name(j >= 0 ? gHo[j].kind : 0), p[12] == 1 ? "a call" : p[12] == 2 ? "media" : "none");
		gHoSrc = src;
		gHoCall = p[12] == 1;
		gDirty = 1;
		gHoSrcAt = gTick;
		if (src == 1 && p[12] == 2 && gLegStereo == 2 && !gLegHeard)
			gLegHeard = 1;                             /* pods10: acted on from pods_tick (legacyHeard) */
		if (src == 2 && !gHoAway && gTick - gHoTakeAt >= 5) {   /* not the stale report right after our own request */
			gHoAwayKind = j >= 0 ? gHo[j].kind : 0;
			snprintf(gHoAwayName, sizeof(gHoAwayName), "%s", j >= 0 ? gHo[j].name : "");
			gHoAwayDo = p[12] == 1 ? 3 : 1;
		}
		/* round 2: the call on the other device is over and it was a call that took them from sound playing here:
		   they come back and the player carries on, as between Apple devices (within 30 min; hoTick does it) */
		if (src == 0 && gHoAway && gHoCallAway && gTick - gHoAwayAt < 1800)
			gHoBackDo = 1;
	}
	if (src == 1 && gHoAway) {
		gHoAway = 0;
		gDirty = 1;
	}
}
/* 0x11: a message another host relayed to us (its address last byte first at 6) */
static void hoResp(const uint8_t *p, size_t n) {
	uint8_t m[6];
	if (n < 14)
		return;
	for (int i = 0; i < 6; i++)
		m[i] = p[11 - i];
	int j = hoIdx(m), kind = 0;
	const uint8_t *t = p + 12;
	gStMsg++;
	size_t tn = n - 12;
	if (hoFind(t, tn, "iPhone")) kind = 1;
	else if (hoFind(t, tn, "iPad")) kind = 2;
	else if (hoFind(t, tn, "Mac")) kind = 3;
	else if (hoFind(t, tn, "Watch")) kind = 4;
	else if (hoFind(t, tn, "AppleTV") || hoFind(t, tn, "Apple TV")) kind = 5;
	else if (hoFind(t, tn, "Vision") || hoFind(t, tn, "Reality")) kind = 6;
	if (j < 0 && gHoN < HO_MAX && !(selfMac() && macEq(m, gSelf))) {   /* it wrote before the list named it */
		j = gHoN++;
		memcpy(gHo[j].mac, m, 6);
		gHo[j].kind = gHo[j].told = 0;
		gHo[j].name[0] = 0;
	}
	if (j >= 0) {                                  /* round 2: its own name ("btName" in the message), for the pane and notices */
		char nm2[32];
		if (hoName(t, tn, nm2, sizeof(nm2)) && strcmp(nm2, gHo[j].name)) {
			snprintf(gHo[j].name, sizeof(gHo[j].name), "%s", nm2);
			gDirty = 1;
		}
	}
	if (j >= 0 && kind && gHo[j].kind != kind) {
		gHo[j].kind = (uint8_t)kind;
		gDirty = 1;
	}
	int off = hoFind(t, tn, "SetOwnershipToFalse"), rev = hoFind(t, tn, "ReverseBannerTapped"),
		ui = hoFind(t, tn, "ShowNearbyUI"), tipi = hoFind(t, tn, "newTipi"),
		str = hoFind(t, tn, "treamingStateCYES") ? 1 : hoFind(t, tn, "treamingStateBNO") ? 0 : -1;
	if (gHoLines < 40) {
		gHoLines++;
		syslog(LOGN, "AspireSMC: AirPods: message from %s%s (%d bytes):%s%s%s%s%s%s", THE(j >= 0 ?
			gHo[j].kind : kind), (int)n, tipi ? " it is connected too;" : "", str == 1 ? " it is playing;" : str == 0 ?
			" it is not playing;" : "", ui ? " it shows its banner;" : "", off ? " it asks for the AirPods;" : "",
			rev ? " its give-back banner was tapped;" : "", !(tipi || ui || off || rev || str >= 0) ? " nothing this app acts on" : "");
	}
	if (j >= 0 && !gHo[j].told && pods_handoff_get() && selfMac()) {
		hoHello(j);
		gHo[j].told = 1;
	}
	if (off) {
		gHoAwayKind = j >= 0 ? gHo[j].kind : kind;
		snprintf(gHoAwayName, sizeof(gHoAwayName), "%s", j >= 0 ? gHo[j].name : "");
		if (gHoAwayDo != 3)
			gHoAwayDo = rev ? 2 : 1;
	}
}
/* a packet this app has no use for: the first 24 of a connection in the log (the keys answer, 0x31, never), so the next
   log pass shows what the AirPods said before a drop */
static void podsUnknown(const uint8_t *p, size_t n) {
	char h[72];
	size_t j = 0;
	if (gHoLines >= 40)
		return;
	gHoLines++;
	h[0] = 0;
	if (p[4] != 0x31)
		for (size_t i = 6; i < n && i < 26 && j + 4 < sizeof(h); i++)
			j += (size_t)snprintf(h + j, sizeof(h) - j, "%02x ", p[i]);
	syslog(LOGD, "AspireSMC: AirPods: packet 0x%02x, not one this app uses (%d bytes): %s%s", p[4], (int)n, h,
		p[4] == 0x31 ? "not shown" : n > 26 ? "..." : "");
}
/* from pods_tick: the hand-over itself, outside the Bluetooth callback (it may run an AppleScript) */
static const char *hoWho(int kind, const char *name, char *b, size_t n) {
	if (name && name[0])
		snprintf(b, n, "%s", name);
	else
		snprintf(b, n, "%s%s", kind ? "your " : "", pods_kind_name(kind));
	return b;
}
static void letGo(void);
static void hoTick(void) {
	if (gHoBackDo && gCh && gS.link == 2) {        /* round 2: back after the other device's call */
		int app = gHoPaused;
		gHoBackDo = 0;
		if (gHoAway && gHoCallAway && pods_handoff_get() && (gS.ear[0] == 0 || gS.ear[1] == 0)) {
			hoTake("the call on the other device ended");
			int played = app && pods_resume_get() && !aud_calming() ? playerTell(app, 1) : 0;
			syslog(LOGN, "AspireSMC: AirPods: back from the call%s%s", played ? "; playing again in " : "",
				played ? playerName(app) : "");
		}
		gHoCallAway = 0;
	}
	if (!gHoAwayDo || !gCh || gS.link != 2)
		return;
	int rev = gHoAwayDo == 2, call = gHoAwayDo == 3, kind = gHoAwayKind;
	char who[40];
	hoWho(kind, gHoAwayName, who, sizeof(who));
	gHoAwayDo = 0;
	if (!pods_handoff_get()) {
		syslog(LOGN, "AspireSMC: AirPods: %s%s wants them; handing off is switched off, so nothing is given up",
			THE(kind));
		return;
	}
	int playing = !aud_calming() && aud_bt_out_playing(), had = gOwn || playing;
	if (gOwn)
		control(0x06, 0);
	gOwn = 0;
	gHoAway = 1;
	gHoAwayAt = gTick;
	gHoRev = rev;
	gDirty = 1;
	int app = playing ? playerTell(playerUp(), 0) : 0;
	gHoPaused = app;
	gHoCallAway = call;
	gStGive++;
	syslog(LOGN, "AspireSMC: AirPods: %s%s took them%s%s; the connection is given up%s%s. Sound started here brings them back",
		THE(kind), call ? " for a call" : "", rev ? " back (its banner was tapped)" : "", app ? ", paused " : "",
		app ? playerName(app) : "");
	if (gConnAuto && !had && !gPlayed) {          /* pods23: connected by itself and never used here */
		letGo();
		return;
	}
	if (had && prefGetNum(APPID, "PodsConnNote", 1)) {
		char t[120], b[140];
		snprintf(t, sizeof(t), "%s moved to %s%s", gS.name[0] ? shown() : "AirPods", who, call ? " for a call" : "");
		if (call && app)
			snprintf(b, sizeof(b), "%s is paused and carries on here when the call ends.", playerName(app));
		else
			snprintf(b, sizeof(b), "Play something here to bring them back.");
		notifyK("AirPods moved", 0, t, b);
	}
}
/* the radio signal, every 30 s while they talk: rawRSSI (dBm) where the controller gives it, else RSSI (0 = inside the
   controller's good range, below 0 = that many dB under it). One short HCI command; given up for the connection when a
   read takes over a second. gSig: 0 unknown, 1 weak, 2 fair, 3 good. */
static int gSig, gSigRaw = 127, gSigRel, gSigOff, gSigWas, gSigRawWas = 127;
static void sigTick(void) {
	if (!gCh || gS.link != 2 || !gDev) {
		gSig = gSigOff = 0;
		gSigRaw = 127;
		return;
	}
	if (gSigOff || gTick % 30 != 11 || aud_calming())
		return;
	double t0 = CFAbsoluteTimeGetCurrent();
	int v = 127, rel = 0;
	if (responds(gDev, "rawRSSI"))
		v = (signed char)((int (*)(id, SEL))objc_msgSend)(gDev, S("rawRSSI"));
	if ((v == 127 || v == 0) && responds(gDev, "RSSI")) {
		v = (signed char)((int (*)(id, SEL))objc_msgSend)(gDev, S("RSSI"));
		rel = 1;
	}
	if (CFAbsoluteTimeGetCurrent() - t0 > 1.0) {
		gSigOff = 1;
		syslog(LOGN, "AspireSMC: AirPods: reading the signal took over a second; not read again in this connection");
	}
	if (v == 127)
		return;
	int s = rel ? (v >= 0 ? 3 : v >= -8 ? 2 : 1) : (v >= -62 ? 3 : v >= -76 ? 2 : 1);
	if (s == 1 && gSig != 1)
		gStWeak++;
	if (s != gSig) {
		static const char *const sn[4] = {"unknown", "weak", "fair", "good"};
		syslog(LOGN, "AspireSMC: AirPods: signal %s (%d %s)", sn[s], v, rel ? "dB against the good range" : "dBm");
		gDirty = 1;
	}
	gSig = s;
	gSigRaw = v;
	gSigRel = rel;
}
static void pods_fill_handoff(PodsState *s) {
	s->others = s->link == 2 ? gHoN : 0;
	s->away = s->link == 2 ? gHoAway : 0;
	s->otherKind = !s->others ? 0 : s->away ? gHoAwayKind : gHo[0].kind;
	snprintf(s->otherName, sizeof(s->otherName), "%s", !s->others ? "" : s->away ? gHoAwayName : s->others == 1 ? gHo[0].name : "");
	s->signal = s->link == 2 ? gSig : 0;
}
void pods_others_text(const PodsState *s, char *out, size_t n) {
	out[0] = 0;
	if (s->link != 2)
		return;
	char who[40];
	hoWho(s->otherKind, s->otherName, who, sizeof(who));
	if (s->away)
		snprintf(out, n, "The sound is on %s now", who);
	else if (s->others == 1)
		snprintf(out, n, "Also connected to %s", who);
	else if (s->others > 1)
		snprintf(out, n, "Also connected to %d of your other devices", s->others);
}
void pods_signal_text(const PodsState *s, char *out, size_t n) {
	out[0] = 0;
	if (s->link == 2 && s->signal == 1)
		snprintf(out, n, "Weak signal: move the AirPods closer");
}

static void ownTick(void) {
	if (!gCh || gStage < 2) {
		gOwn = gPlayAt = 0;
		return;
	}
	long now = time(0);
	int pl = aud_bt_out_playing();
	if (pl != (gPlayAt != 0)) {                    /* r1529s: playback start / stop in the log, with the output rate */
		static AudState a;
		aud_read(&a);
		if (pl)
			syslog(LOGN, "AspireSMC: AirPods: playback to them started (%d Hz)", a.out.curRate);
		else
			syslog(LOGN, "AspireSMC: AirPods: playback to them stopped after %d s", gTick - gPlayAt);
		gPlayAt = pl ? (gTick ? gTick : 1) : 0;
	}
	if (pl) {
		gOwnSeen = now;
		if (!gOwn && hoMayTake())                  /* pods-handoff */
			hoTake("playing here");
	} else if (gOwn && !gOutPods && now - gOwnSeen >= 240) {
		control(0x06, 0);                          /* pods-handoff: 0 gives it up (2 was never the value) */
		gOwn = 0;
		syslog(LOGN, "AspireSMC: AirPods: nothing played for 4 min and the sound goes elsewhere - the connection is no longer "
			"claimed");
	}
}
static void drop(int link) {
	id ch = gCh, dev = gDev;
	if (ch) {                                      /* r1529s review: for lossWhy after the drop */
		gOwnWas = gOwn;
		gPlayWas = gPlayAt ? gTick - gPlayAt : -1;
		gHoNWas = gHoN;                            /* pods-handoff */
		gHoAwayWas = gHoAway;
		gSigWas = gSig;
		gSigRawWas = gSigRaw;
		gChanLife = gS.link == 2 && gOkAt ? gTick - gOkAt : -1;
	}
	if (gOwn && ch)
		control(0x06, 0);
	gHoN = gHoSrc = gHoCall = gHoAway = gHoAwayDo = gHoRev = gHoSrcAt = gHoPaused = gHoCallAway = gHoBackDo = 0;
	gSig = 0;
	if (ch && gS.link == 2 && gStage >= 2 &&       /* r1529v: for backOut at their next connection (0 = not the output) */
		(gBackDone || gOutPods || gOutPodsAt))     /* pods23: gone again before backOut could decide: what was saved stays */
		prefSetNum(APPID, "PodsWasOut", gOutPods || (gOutPodsAt && gTick - gOutPodsAt <= 10) ?
			(int)CFAbsoluteTimeGetCurrent() : 0, 0);   /* review: outTick reads every 2 - 5 s; the device may go first */
	gOutPodsAt = 0;
	gOwn = gPlayAt = 0;
	if (ch)                                        /* r1529y (RC item 2): neither in an ear when they went */
		gEarsOutAtDrop = gS.link == 2 && gS.ear[0] > 0 && gS.ear[1] > 0;
	gEarPend = 0;                                  /* r1529y (RC item 5) */
	seenSave();
	gCh = gDev = 0;
	gStage = 0;
	gEarRouteAt = gEarKey = 0;
	gPoSt = -1;                                    /* audio7: the settle clock starts again at the next connection */
	if (ch)
		aud_calm(3);                               /* r1529u: the AirPods' output may be going: hands off it for 3 s */
	if (gDuckFrom >= 0)
		gDuckAt = gTick - 21;                      /* r1529u: undone from the tick once the HAL has settled */
	gWePaused = 0;                                 /* 2.9.8: a pause from before must not become a Play next time */
	gLastMode = 0;
	if (ch) {
		((void (*)(id, SEL, id))objc_msgSend)(ch, S("setDelegate:"), (id)0);
		((int (*)(id, SEL))objc_msgSend)(ch, S("closeChannel"));
		CFRelease(ch);
	}
	if (dev)
		CFRelease(dev);
	int err = gS.err;
	blank(&gS, link);
	gS.err = err;
	gDirty = 1;
}

/* ---- delegate (informal IOBluetoothL2CAPChannelDelegate) ---- */
static void dOpen(id self, SEL c, id ch, int status) {
	if (ch != gCh)
		return;
	if (status) {
		gS.err = status;
		drop(3);
		gFails++;                                  /* 3.3 */
		gRetryAt = gTick + atLeast(20, backoff());
		/* r1529r: the retry in the log too (pods_tick's scan opens again at gRetryAt: link 3 keeps gSeenAt) */
		syslog(LOGN, "AspireSMC: AirPods: control channel (PSM 0x1001) did not open, error 0x%x; next try in %d s (failure %d)",
			status, gRetryAt - gTick, gFails);
		return;
	}
	gOkAt = gRxAt = gProbeAt = gTick;              /* 3.3 */
	gRxQuiet = 0;
	gWriteErr = 0;
	gHoLines = gHoNoSelf = gHoTakeAt = gHoFlip = 0;   /* pods-handoff */
	memset(gCtlSeen, 0, sizeof(gCtlSeen));
	gOpens++;
	gAutoFails = 0;                                /* pods7: connected (also when they came on their own) */
	if (!gSessAt) {
		gSessAt = gTick;
		gSessWall = CFAbsoluteTimeGetCurrent();    /* r1529r */
	}
	static const uint8_t hs[16] = {0, 0, 4, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	gS.err = 0;
	sendPkt(hs, 16);
	gStage = 1;
	gS.link = 2;
	gDirty = 1;
	syslog(LOGN, "AspireSMC: AirPods: control channel open to the AirPods");
	{   /* 2.9.8, second round: the pair Connect pages first when more than one is paired here */
		char last[48];
		if (gS.name[0] && (!pods_last_name(last, sizeof(last)) || strcmp(last, gS.name)))
			prefSetStr(APPID, "PodsLastName", gS.name);
	}
}
static void dClosed(id self, SEL c, id ch) {
	if (ch != gCh)
		return;
	int quick = gOkAt && gTick - gOkAt < 60;       /* 3.3: closed again soon after opening: wait longer each time */
	gFails = quick ? gFails + 1 : 0;
	/* 3.3.2: whether the whole link went with it, and how long the AirPods had been quiet, for the next drop's log */
	int up = gDev ? ((BOOL (*)(id, SEL))objc_msgSend)(gDev, S("isConnected")) : -1;
	syslog(LOGN, "AspireSMC: AirPods: control channel closed%s (link %s, last heard %d s ago, last error 0x%x); next try in %d s",
		quick ? " within a minute of opening" : "", up == 1 ? "still up" : up == 0 ? "gone" : "unknown",
		gRxAt ? gTick - gRxAt : -1, gS.err, backoff());
	if (up != 1 && !gBtOff)
		btWatch();                                 /* r1529v */
	drop(0);
	gRetryAt = gTick + backoff();
}
static void dWrote(id self, SEL c, id ch, void *refcon, int status) {
	if (status && ch == gCh)
		gS.err = gWriteErr = status;               /* 3.3: pods_tick reopens the channel */
}
static void onOff(int *field, int v) { *field = v == 1 ? 1 : v == 2 ? 2 : 0; }
static void onOffU(int *field, int v) { *field = v == 1 ? 1 : v == 2 ? 2 : -1; }   /* 2.9.8: -1 = not reported */
static void dData(id self, SEL c, id ch, const uint8_t *p, size_t n) {
	if (ch != gCh || !p)
		return;
	gRxAt = gTick;                                 /* 3.3 */
	if (gStage == 1)
		sendSetup();                               /* the handshake was answered */
	if (n < 6 || p[0] != 4 || p[1] != 0 || p[2] != 4 || p[3] != 0)
		return;
	switch (p[4]) {
	case 0x04:                                     /* battery: count, then {component, 1, level, status, 1} */
		if (n >= 7)
			for (size_t i = 0; i < p[6] && 7 + i * 5 + 4 < n; i++) {
				const uint8_t *e = p + 7 + i * 5;
				int k = e[0] == 4 ? 0 : e[0] == 2 ? 1 : e[0] == 8 ? 2 : e[0] == 1 ? 0 : -1;   /* 1 = single (Max) */
				if (k < 0)
					continue;
				int lv = e[3] == 4 || e[2] > 100 ? -1 : e[2];
				if (lv < 0 && gS.batt[k] >= 0 && gLink2At && gTick - gLink2At > 5) {
					gBattGone[k] = gTick + 20;             /* 2.8.1: hold the last reading 20 s (pane showed "-" for a */
					continue;                              /* moment while switching modes, 21 Nov 02:55 screenshots) */
				}
				gBattGone[k] = 0;
				gS.batt[k] = lv;
				gS.chg[k] = e[3] == 1;
			}
		break;
	case 0x06:
		if (n >= 8) {
			int was = gS.ear[0] < 0 ? -1 : (gS.ear[0] == 0) + (gS.ear[1] == 0);
			int e0 = p[6] <= 2 ? p[6] : -1, e1 = p[7] <= 2 ? p[7] : -1;
			if ((e0 < 0 || e1 < 0) && gS.ear[0] >= 0 && gS.ear[1] >= 0) {
				gEarGone = gTick + 20;                     /* 2.8.1: same hold for "unknown" ear states */
				break;
			}
			gEarGone = 0;
			if ((e0 != gS.ear[0] || e1 != gS.ear[1]) && gS.ear[0] >= 0 && gS.ear[1] >= 0) {   /* r1529r: one line each */
				static const char *const where[3] = {"in an ear", "out", "in the case"};
				for (int k = 0; k < 2; k++)
					if ((k ? e1 : e0) != gS.ear[k])
						syslog(LOGN, "AspireSMC: AirPods: the %s AirPod is %s now (%d in ears)", k ? "secondary" : "primary",
							(k ? e1 : e0) >= 0 ? where[k ? e1 : e0] : "unknown", (e0 == 0) + (e1 == 0));
			}
			gS.ear[0] = e0;
			gS.ear[1] = e1;
			if (!gEarPend) {                       /* r1529y: earTick acts on it once it has held */
				gEarPend = 1;
				gEarPendWas = was;
			}
			gEarPendAt = CFAbsoluteTimeGetCurrent();
		}
		break;
	case 0x09:
		if (n >= 8)
			switch (p[6]) {
			case 0x0D:
				gS.mode = p[7] >= 1 && p[7] <= 4 ? p[7] : 0;
				gModeReports++;                            /* r1529s: modeTick restores only the first one */
				/* second round: a change the menu or the pane did not just ask for (the stems, a launch key) gets
				   the app's noise-mode display */
				if (gS.mode && gLastMode && gS.mode != gLastMode && gTick - gModeQuietAt > 3)
					gEvents |= PODS_EV_MODE;
				if (gS.mode)
					gLastMode = gS.mode;
				break;
			case 0x28: onOff(&gS.ca, p[7]); if (gS.ca != 1) unduck(); break;
			case 0x2E: gS.strength = p[7] <= 100 ? p[7] : -1; break;
			case 0x34: onOff(&gS.allowOff, p[7]); break;
			case 0x1B: onOff(&gS.oneBud, p[7]); break;
			case 0x25: onOff(&gS.volSwipe, p[7]); break;
			case 0x26: onOff(&gS.adaptVol, p[7]); break;
			case 0x1F: gS.tone = p[7] <= 100 ? p[7] : -1; break;
			case 0x1A: gS.cycle = p[7] & 0x0F; break;       /* 2.9.4: press-and-hold cycle, bit 0 Off 1 ANC 2 T 3 Adaptive */
			/* 2.9.8: the accessibility settings (LibrePods control_commands.md / AccessibilitySettingsScreen.kt) */
			case 0x01: gS.mic = p[7] <= 2 ? p[7] : -1; break;            /* 0 automatic, 1 right, 2 left */
			case 0x0A: onOffU(&gS.earDet, p[7]); break;
			case 0x17: gS.press = p[7] <= 2 ? p[7] : -1; break;          /* 0 default, 1 slower, 2 slowest */
			case 0x18: gS.hold = p[7] <= 2 ? p[7] : -1; break;
			case 0x23: gS.swipeLen = p[7] == 0 ? 1 : p[7] <= 3 ? p[7] : -1; break;   /* 1 default, 2 longer, 3 longest */
			case 0x35: onOffU(&gS.sleepDet, p[7]); break;
			case 0x3B: onOffU(&gS.chgLim, p[7]); break;                  /* pods20: "Dynamic End of Charge" */
			case 0x06:                                 /* pods-handoff: who owns the connection, as the AirPods have it */
				if (gHoLines < 40) {
					gHoLines++;
					syslog(LOGN, "AspireSMC: AirPods: they report the connection as %s (%d; this laptop %s it)", p[7] == 1 ?
						"owned here" : "not owned here", p[7], gOwn ? "claims" : "does not claim");
				}
				return;
			default:                                   /* a setting this app has no use for: once a connection in the log */
				if (!(gCtlSeen[p[6] >> 3] & (1 << (p[6] & 7))) && gHoLines < 40) {
					gCtlSeen[p[6] >> 3] |= (uint8_t)(1 << (p[6] & 7));
					gHoLines++;
					syslog(LOGD, "AspireSMC: AirPods: setting 0x%02x = %d, not one this app uses", p[6], p[7]);
				}
				return;
			}
		break;
	case 0x2E: hoList(p, n); return;               /* pods-handoff */
	case 0x0E: hoSource(p, n); return;
	case 0x11: hoResp(p, n); return;
	case 0x19:                                     /* 2.9.8: a stem press (raw gestures): type 5 one, 6 two, 7 three, 8 hold */
		if (n >= 8 && pods_stem_get() && p[6] >= 5 && p[6] <= 7) {
			int act = pods_stemact_get(p[6] - 4);  /* second round: the pane's choice for one / two / three presses */
			stemDo(act);
			syslog(LOGN, "AspireSMC: AirPods: %s press on the %s stem: %s", p[6] == 5 ? "one" : p[6] == 6 ? "double" : "triple",
				p[7] == 1 ? "left" : "right", pods_act_name(act));
		}
		return;
	case 0x4B:                                     /* the wearer speaks: 1 / 2 started, 8 / 9 back to normal */
		/* pods20: their own switch alone decides. The pane's switch also set "PodsDuck", the menu's On did not: after Off
		   in the pane and On in the menu (or on a phone) speaking lowered nothing */
		if (n >= 10 && gS.ca == 1) {
			if (p[9] <= 2 && gDuckFrom < 0) {
				static AudState a;
				aud_read(&a);
				if (a.out.hasVol && a.out.volSettable && a.out.vol > 8) {
					gDuckFrom = a.out.vol;
					aud_set_volume(0, a.out.vol * 35 / 100);
				}
			} else if (p[9] >= 6)
				unduck();
			gDuckAt = gTick;
		}
		return;
	case 0x1D: {                                   /* information: zero-separated strings (name, model, maker, serial, firmware ...) */
		char str[12][48];
		int ns = 0;
		size_t i = 6;
		while (i < n && p[i]) i++;                 /* the leading binary part */
		while (i < n && ns < 12) {
			while (i < n && !p[i]) i++;
			if (i >= n) break;
			size_t j = 0;
			while (i < n && p[i]) {
				if (j + 1 < sizeof(str[0]) && p[i] >= 0x20)
					str[ns][j++] = (char)p[i];
				i++;
			}
			str[ns++][j] = 0;
		}
		/* as LibrePods reads it: the first string is dropped, then name, model number, manufacturer, serial, version */
		/* r1529r (logs: one line said A3063, the others A3064): each bud has its own model number and the one that leads
		   the link reports its own. Both are kept, in a fixed order ("A3063/A3064"), so the state no longer flips. */
		/* r1529y (RC item 5): one model number per pair, the same every time: the lower of the two, kept for these
		   AirPods' name in PodsModel ("name=model"), since the bud that leads can differ from one connection to the next */
		if (ns >= 3 && str[2][0] && strcmp(gS.model, str[2])) {
			char b[96], saved[16] = "", key[56];
			const char *keep = str[2];
			snprintf(key, sizeof(key), "%s=", gS.name);
			size_t kl = strlen(key);
			if (prefGetStr(APPID, "PodsModel", b, sizeof(b)) && !strncmp(b, key, kl))
				snprintf(saved, sizeof(saved), "%s", b + kl);
			if (gS.model[0] && strcmp(gS.model, keep) < 0)
				keep = gS.model;
			if (saved[0] && strcmp(saved, keep) < 0)
				keep = saved;
			if (strcmp(keep, str[2]))
				syslog(LOGN, "AspireSMC: AirPods: this bud reports model %s; %s is kept for the pair", str[2], keep);
			if (strcmp(saved, keep)) {
				snprintf(b, sizeof(b), "%s%s", key, keep);
				prefSetStr(APPID, "PodsModel", b);
			}
			if (keep != gS.model)
				snprintf(gS.model, sizeof(gS.model), "%s", keep);
		}
		/* 26 Nov (on request, a cut long build number): the version is the
		   first string shaped like Apple's (digit, capital, digits, optional small letter: 6F21, 7A305, 8A356b); else
		   none (shots7f P29: no raw fifth string any more) */
		int fv = -1;
		for (int k = 1; k < ns && fv < 0; k++) {
			const char *v = str[k];
			size_t l = strlen(v), d = 0;
			if (l < 4 || l > 7 || v[0] < '0' || v[0] > '9' || v[1] < 'A' || v[1] > 'Z')
				continue;
			for (size_t q = 2; q < l; q++)
				if (v[q] >= '0' && v[q] <= '9') d++;
				else if (!(q == l - 1 && v[q] >= 'a' && v[q] <= 'z')) { d = 0; break; }
			if (d >= 2)
				fv = k;
		}
		if (fv >= 0) snprintf(gS.fw, sizeof(gS.fw), "%s", str[fv]);
		for (char *q = gS.model; *q; q++) if (*q == ';') *q = ' ';
		for (char *q = gS.fw; *q; q++) if (*q == ';') *q = ' ';
		{                                          /* once per start, for Collect Logs; serial numbers left out */
			static int said;
			if (!said) {
				char all[400];
				size_t j = 0;
				all[0] = 0;
				for (int k = 1; k < ns && j + 52 < sizeof(all); k++) {
					const char *v = str[k];
					size_t l = strlen(v), up = 0;
					for (size_t q = 0; q < l; q++) if ((v[q] >= 'A' && v[q] <= 'Z') || (v[q] >= '0' && v[q] <= '9')) up++;
					/* pods20: by place too (name, model, maker, serial, two versions, hardware, updater, the left and the
					   right bud's serial): the buds' are 18 long and were shown; the name is the wearer's */
					int serial = k == 4 || k == 9 || k == 10 || (l >= 10 && up == l);
					j += (size_t)snprintf(all + j, sizeof(all) - j, "%s%s", k > 1 ? " | " : "", k == 1 ? "(name)" : serial ?
						"(serial)" : v);
				}
				syslog(LOGN, "AspireSMC: AirPods: information %s (firmware taken: %s)", all, gS.fw);
				said = 1;
			}
		}
		break;
	}
	default:
		podsUnknown(p, n);                         /* pods-handoff */
		return;
	}
	gDirty = 1;
}

static void devName(id d, char *out, size_t n) {
	id s = responds(d, "nameOrAddress") ? m0(d, "nameOrAddress") : responds(d, "getNameOrAddress") ? m0(d, "getNameOrAddress") : 0;
	out[0] = 0;
	if (s)
		CFStringGetCString((CFStringRef)s, out, (CFIndex)n, kCFStringEncodingUTF8);
}
/* 26 Nov (on request): AirPods sometimes give their Bluetooth name with
   " - Find My" added. The plain name is what the menus, the pane and the notices show; the full one still finds the
   sound device, whose name has it too. Returns 1 when something was taken off. */
int pods_plain_name(const char *in, char *out, size_t n) {
	static const char *suf[3] = {" - Find My", " \xE2\x80\x93 Find My", " \xE2\x80\x94 Find My"};
	snprintf(out, n, "%s", in ? in : "");
	size_t l = strlen(out);
	for (int i = 0; i < 3; i++) {
		size_t k = strlen(suf[i]);
		if (l > k && !strcmp(out + l - k, suf[i])) {
			out[l - k] = 0;
			return 1;
		}
	}
	return 0;
}
static const char *shown(void) {
	static char b[48];
	pods_plain_name(gS.name, b, sizeof(b));
	return b;
}
/* r1529s (26 Nov 10.11 log: the sound output was "Your Name's AirPods Pro - Find My" at 16:56:41 and 16:58:10 while the
   control channel opened to "Your Name's AirPods Pro" at 16:56:50, then the output lost the suffix at 16:58:21): the HAL
   and IOBluetooth give the name with and without " - Find My" independently, so a sound device is the AirPods when
   the plain names match. Before, strcmp missed them: the claim's hold, the volume limit, putting the input back to the
   laptop's microphone and moving the sound to them on putting one in did nothing while the two names differed. */
static int isPods(const char *dev) {
	char a[64], b[64];
	pods_plain_name(dev, a, sizeof(a));
	pods_plain_name(gS.name, b, sizeof(b));
	return b[0] && !strcmp(a, b);
}
static int nameMatch(const char *nm) {
	char l[64];
	size_t i = 0;
	for (; nm[i] && i + 1 < sizeof(l); i++)
		l[i] = nm[i] >= 'A' && nm[i] <= 'Z' ? (char)(nm[i] + 32) : nm[i];
	l[i] = 0;
	return strstr(l, "airpods") != 0 || strstr(l, "beats") != 0;
}
/* the accessory protocol's service in the device's SDP records (a renamed pair still has it) */
static int hasAap(id d) {
	static const uint8_t u[16] = {0x74, 0xEC, 0x21, 0x72, 0x0B, 0xAD, 0x4D, 0x01, 0x8F, 0x77, 0x99, 0x7B, 0x2B, 0xE0, 0x72, 0x2A};
	id cls = C("IOBluetoothSDPUUID");
	if (!cls || !responds(d, "getServiceRecordForUUID:"))
		return 0;
	id uu = ((id (*)(id, SEL, const void *, unsigned))objc_msgSend)(cls, S("uuidWithBytes:length:"), u, 16u);
	return uu && ((id (*)(id, SEL, id))objc_msgSend)(d, S("getServiceRecordForUUID:"), uu) != 0;
}

/* r1529v (new idea 2): when they connect again, the sound goes back to them only if they were the sound output when
   they went (PodsWasOut: the time that happened, 0 = they were not), within 2 h, once per connection, with the switch
   PodsBackOut (on). Runs from scan while the sound link is up, before the control channel opens (no 15 s wait);
   waits out aud_calming and up to 20 s for the HAL to list them. Sets the default output only: no IO is started. */
int pods_backout_get(void) { return prefGetNum(APPID, "PodsBackOut", 1); }
void pods_backout_set(int on) { prefSetNum(APPID, "PodsBackOut", on ? 1 : 0, 0); }
static int sameDev(const char *dev, const char *nm) {
	char a[64], b[64];
	pods_plain_name(dev, a, sizeof(a));
	pods_plain_name(nm, b, sizeof(b));
	return b[0] && !strcmp(a, b);
}
static void backDone(void) {                       /* r1529v review: decided once, so PodsWasOut is used up */
	gBackDone = 1;
	if (prefGetNum(APPID, "PodsWasOut", 0))
		prefSetNum(APPID, "PodsWasOut", 0, 0);
}
static void backOut(const char *nm, int up) {
	if (gBackDone || aud_calming())
		return;
	int was = prefGetNum(APPID, "PodsWasOut", 0);
	double ago = CFAbsoluteTimeGetCurrent() - (double)was;
	if (!was || ago < 0 || ago > 7200 || !pods_backout_get()) {
		backDone();
		return;
	}
	static AudState a;
	aud_read(&a);
	if (a.out.cur < 0 || a.out.cur >= a.out.ndev)
		return;
	int held = podsOutHeld(&a, nm);                /* audio7 */
	if (sameDev(a.out.devName[a.out.cur], nm)) {
		backDone();                                /* OS X made them the output already */
		return;
	}
	for (int i = 0; i < a.out.ndev; i++)
		if (sameDev(a.out.devName[i], nm)) {
			if (held < PODS_SETTLE) {                /* audio7: listed, not settled yet (asked again every 3 s) */
				if (up >= 60) {
					backDone();
					syslog(LOGN, "AspireSMC: AirPods: back, but the sound output did not settle in 60 s; it was left as it is");
				}
				return;
			}
			backDone();
			int r = aud_set_default(0, a.out.dev[stereoOf(&a, i)]);
			syslog(LOGN, "AspireSMC: AirPods: back, and they were the sound output when they went: sound output moved from %s to the AirPods (%s)",
				outKind(&a, a.out.cur), r == 0 ? "ok" : "failed");
			return;
		}
	if (up >= 20) {
		backDone();
		syslog(LOGN, "AspireSMC: AirPods: back, but no sound device for them after 20 s; the sound output was left as it is");
	}
}
/* r1529v (new idea 4): Bluetooth off and on again. 0 = off or no controller (an Acer's radio switch takes the USB
   controller away), 1 = on; IOBluetoothHostController's powerState where it has one (1 = kBluetoothHCIPowerStateON) */
static void btWatch(void) {                        /* an unasked drop: is Bluetooth going off with it? (pods_tick) */
	gBtWatch = gTick + 120;
	gBtOff = 0;
}
static const char *gWakeWhy = "after the sleep";   /* r1529v: what the wake page is for (sleep, Bluetooth back on) */
static int btOn(void) {
	id cls = C("IOBluetoothHostController");
	if (!cls || !responds(cls, "defaultController"))   /* selfix7e: public from 10.5 only */
		return 1;                                  /* review: no such class: unknown counts as on (no watch) */
	id c = m0(cls, "defaultController");
	if (!c)
		return 0;
	if (!responds(c, "powerState"))
		return 1;
	return ((int (*)(id, SEL))objc_msgSend)(c, S("powerState")) == 1;
}

/* 2.9.8: +pairedDevices where IOBluetooth has it, else the favourites (older IOBluetooth) */
static id pairedList(void) {
	id cls = C("IOBluetoothDevice");
	return responds(cls, "pairedDevices") ? m0(cls, "pairedDevices") : responds(cls, "favoriteDevices") ? m0(cls, "favoriteDevices") : 0;
}

static int gVolEarly;                             /* pods21 */
static void volEarly(void);
static void scan(void) {
	id arr = pairedList();
	long n = cnt(arr);
	int pods = 0;                                  /* 2.9.8: AirPods / Beats paired with this system */
	id d = 0;
	char nm[48], pn[48], last[48];
	nm[0] = pn[0] = 0;
	if (!pods_last_name(last, sizeof(last)))
		last[0] = 0;
	for (long i = 0; i < n; i++) {
		id x = at(arr, i);
		char xn[48];
		if (!x)
			continue;
		devName(x, xn, sizeof(xn));
		if (!nameMatch(xn) && !hasAap(x))
			continue;
		pods++;
		if (!pn[0] || !strcmp(xn, last))
			snprintf(pn, sizeof(pn), "%s", xn);
		if (!d && ((BOOL (*)(id, SEL))objc_msgSend)(x, S("isConnected"))) {
			d = x;
			snprintf(nm, sizeof(nm), "%s", xn);
		}
	}
	if (pods != gPaired || strcmp(pn, gPairName)) {
		gPaired = pods;
		snprintf(gPairName, sizeof(gPairName), "%s", pn);
		gDirty = 1;
	}
	if (d) {
		gAutoFails = 0;                            /* pods7: they are connected, also without a control channel */
		/* 2.9.8: a pairing shared from another system (share-bluetooth-pairing) arrives without the AirPods' service
		   records: ask for them once per connection (audio and the AAP check need them) */
		if (!gSdpAsked && responds(d, "getServices") && responds(d, "performSDPQuery:") && cnt(m0(d, "getServices")) == 0) {
			int r = ((int (*)(id, SEL, id))objc_msgSend)(d, S("performSDPQuery:"), (id)0);
			syslog(LOGN, "AspireSMC: AirPods: the AirPods have no service records here, asked for them (0x%x)", r);
		}
		gSdpAsked = 1;
		if (!responds(d, "openL2CAPChannelAsync:withPSM:delegate:")) {
			if (!gNoAsync)
				syslog(LOGN, "AspireSMC: AirPods: this IOBluetooth cannot open L2CAP channels asynchronously: sound only, no "
					"battery or controls");
			gNoAsync = 1;
			blank(&gS, 3);
			gS.err = -3;
			snprintf(gS.name, sizeof(gS.name), "%s", nm);
			gRetryAt = gTick + 600;
			gDirty = 1;
			return;
		}
	}
	if (d) {
		/* 2.9.4 (on request): the control channel waits until
		   the audio link has been up 12 s, so it never opens while A2DP is still negotiating its stream */
		if (!gSeenAt) { gSeenAt = gTick; gSfPlay = gVolEarly = 0; return; }
		if (gTick - gSeenAt >= 3)
			backOut(nm, gTick - gSeenAt);          /* r1529v */
		volEarly();
		if (gTick - gSeenAt < 12) return;
		if (gKicks >= 2 && !gOpens) {
			/* pods-handoff, the net under it: the last two connections ended 5 - 45 s after the control channel opened
			   (not on a weak signal, Bluetooth still on) - the AirPods' own timer. Sound comes first then: the channel
			   stays shut for 2 min, and after that until nothing has played to them for 20 s (30 min at most), so if they
			   end it again it is in a silence and not in the music. Shown as link 5, "connected, sound only for now". */
			int up = gTick - gSeenAt;
			if (aud_bt_out_playing())
				gSfPlay = gTick;
			if (up < 120 || (up < 1800 && gSfPlay && gTick - gSfPlay < 20)) {
				if (gS.link != 5) {
					blank(&gS, 5);
					snprintf(gS.name, sizeof(gS.name), "%s", nm);
					gDirty = 1;
					syslog(LOGN, "AspireSMC: AirPods: the last %d connections ended within 45 s of the control channel opening: "
						"sound only at first this time; battery and controls follow in a quiet moment (2 min at least)", gKicks);
				}
				return;
			}
			syslog(LOGN, "AspireSMC: AirPods: sound only for %d s; opening the control channel now", up);
		}
		if (!gOpens && !btOn()) {                  /* r1529y (RC item 5): the first open waits for the controller */
			gRetryAt = gTick + 5;
			return;
		}
		id ch = 0;
		int r = ((int (*)(id, SEL, id *, uint16_t, id))objc_msgSend)(d, S("openL2CAPChannelAsync:withPSM:delegate:"), &ch,
			(uint16_t)PSM_AAP, gDel);
		static int notReady;
		if (r == (int)0xe00002cd && !gOpens && notReady < 6) {
			/* r1529y (RC item 5): kIOReturnNotOpen right after a boot or wake: the controller is not ready yet */
			if (!notReady++)
				syslog(LOGN, "AspireSMC: AirPods: Bluetooth not ready for the control channel yet (0x%x); trying again in 5 s", r);
			gRetryAt = gTick + 5;
			return;
		}
		if (!r && ch)
			notReady = 0;
		if (r || !ch) {
			int said = gS.err == (r ? r : -1) && gS.link == 3;
			blank(&gS, 3);
			gS.err = r ? r : -1;
			snprintf(gS.name, sizeof(gS.name), "%s", nm);
			gFails++;                              /* 3.3 */
			gRetryAt = gTick + atLeast(20, backoff());
			if (!said)                             /* r1529r: with the retry */
				syslog(LOGN, "AspireSMC: AirPods: the AirPods are connected, control channel request failed (0x%x); next try "
					"in %d s", r, gRetryAt - gTick);
		} else {
			CFRetain(ch);
			CFRetain(d);
			gCh = ch;
			gDev = d;
			blank(&gS, 1);
			snprintf(gS.name, sizeof(gS.name), "%s", nm);
			gOpenAt = gTick;
		}
		gDirty = 1;
		return;
	}
	if (gSessAt) {
		/* 3.3.2 (27 Nov logs, 10.9.5 and 10.11.6: the AirPods end the link with nothing playing, and paging them straight
		   back made the next drop come 43 - 94 s later): after a loss we did not ask for, connecting by itself waits
		   2 min, and 5 then 10 min while the sessions keep ending inside 2 min. Connect from the menu is not held. */
		int len = gTick - gSessAt;
		/* pods-handoff: a kick = the channel lived 5 - 45 s, the signal was not weak, Bluetooth is still on */
		int kWas = gKicks;
		if (gChanLife >= 5 && gChanLife <= 45 && gSigWas != 1 && btOn())
			gKicks++;
		else if (gChanLife > 120)
			gKicks = 0;
		int life = gChanLife;                      /* pods7: kept for the log line below */
		char lf[48];
		if (life >= 0)
			snprintf(lf, sizeof(lf), "%d s after the control channel opened", life);
		else
			snprintf(lf, sizeof(lf), "before the control channel opened");
		gChanLife = -1;
		if (gKicks != kWas) {                      /* round 2: kept for a day, so a restart or a boot of this OS X keeps the net */
			char kb[32];
			snprintf(kb, sizeof(kb), "%d %ld", gKicks, (long)time(0));
			prefSetStr(APPID, "PodsKicks", kb);
		}
		gShortLoss = len < 120 ? gShortLoss + 1 : 0;
		int hold = gShortLoss >= 2 ? 600 : gShortLoss == 1 ? 300 : 120;
		if (gTakenUntil > (long)time(0))           /* pods23: let go for another device: its wait stands */
			hold = atLeast(hold, (int)(gTakenUntil - (long)time(0)));
		gConnAuto = 0;
		gAutoHold = gTick + hold;
		holdSet((long)time(0) + hold, gEarsOutAtDrop);   /* r1529y */
		gPbUntil = gEarsOutAtDrop ? 0 : gTick + 7200;    /* pods23 */
		gPbRun = -1;
		gPbN = 0;
		syslog(LOGN, "AspireSMC: AirPods: the link went after %d s, %s (%s); connecting by "
			"itself waits %d min%s", len, lf, lossWhy(), hold / 60, gEarsOutAtDrop ? "; neither was in an ear, so it waits until they "
			"connect on their own or Connect is chosen" : "");
		sessEnd("disconnected", 1);                /* 3.3 */
		aud_calm(3);                               /* r1529u */
		if (!gBtOff)
			btWatch();                             /* r1529v */
	}
	gSeenAt = 0;
	gBackDone = 0;                                 /* r1529v */
	gSdpAsked = gConnSaid = 0;                     /* 2.9.8: none connected: the next connection asks / tells again */
	gFails = gOpens = gSessAt = 0;                 /* 3.3: a new connection starts the back-off afresh */
	/* 3.3 (on request but no sound device and nothing in the pane): AirPods
	   paired on another OS X of this laptop know its radio and connect here too, but without the link key this
	   system cannot set up sound. Shown as link 4 ("connected, not paired here") so the pane can point to Share
	   Pairing; nothing else is done with them. */
	if (!pods) {
		id cls = C("IOBluetoothDevice"), rec = responds(cls, "recentDevices:") ?
			((id (*)(id, SEL, unsigned long))objc_msgSend)(cls, S("recentDevices:"), 20UL) : 0;
		for (long i = 0, k = cnt(rec); i < k; i++) {
			id x = at(rec, i);
			char xn[48];
			if (!x || !((BOOL (*)(id, SEL))objc_msgSend)(x, S("isConnected")))
				continue;
			devName(x, xn, sizeof(xn));
			if (!nameMatch(xn))
				continue;
			if (gS.link != 4 || strcmp(gS.name, xn)) {
				blank(&gS, 4);
				snprintf(gS.name, sizeof(gS.name), "%s", xn);
				gDirty = 1;
				syslog(LOGN, "AspireSMC: AirPods: the AirPods connected without a pairing on this system: no sound until "
					"they are paired here or Share Pairing copies the pairing another OS X on this laptop has");
			}
			return;
		}
	}
	if (gS.link != 0) {
		if (gS.link == 5)
			syslog(LOGN, "AspireSMC: AirPods: they went while it was sound only (no control channel was open)");
		blank(&gS, 0);
		gDirty = 1;
	}
}

/* 2.9.4 (on request):
   - connect by themselves: OS X 10.4 - 10.14 never reconnects AirPods on its own after they were used with a phone.
     With "PodsAuto" on, every 60 s while no AirPods are connected the app pages the paired AirPods once (async,
     5 s page timeout; taking them out of the case makes them connectable). r1529r: on by default (owner); it can
     take them from a phone that is using them, which the pane's switch turns off.
   - battery alerts: a notification (10.8+ Notification Center, else the system log) when the lower pod reaches 20 %
     and again at 10 %, once per connection each ("PodsLowAlert", on by default). */
static int gAutoAt, gLowSaid[2], gConnAsked;      /* r1529r: gLowSaid per pod, kept across connections */
static void dConn(id self, SEL c, id dev, int status) {
	(void)self; (void)c; (void)dev;
	if (status) {
		/* 3.3: by itself: 1, 2, then 5 min apart after failures. pods7 (10.5: 5 tries, 10.7: 4 in 4.5 min while another
		   device had them): after 3 in a row it stops paging and waits for them to connect on their own */
		if (!gConnAsked && !gWakePage && ++gAutoFails == 3)
			syslog(LOGN, "AspireSMC: AirPods: 3 tries in a row to connect by itself failed (another device may have them); "
				"from here one every 15 min for 2 h, or when Connect is chosen or the laptop wakes");
		gAutoAt = gTick + 60 * (gAutoFails < 3 ? 1 : 15);   /* pods20: it gave up for good (24 and 25 Dec) */
		if (gConnAsked) {                          /* 2.9.8, second round: Connect was asked for: say so */
			gEvents |= PODS_EV_CONNFAIL;
			syslog(LOGN, "AspireSMC: AirPods: could not connect (0x%x): out of reach, in the case with the lid shut, or "
				"the laptop's Bluetooth is restarting", status);   /* 3.3.3: 10.9.5 20:22, the controller had reset */
		}
	} else {
		gRetryAt = gTick + 2;                      /* connected: the scan picks it up */
		gAutoFails = 0;
		gConnAuto = gAutoPaged && !gConnAsked && !gWakePage;   /* pods23 */
		if (gWakePage)
			syslog(LOGN, "AspireSMC: AirPods: connected again %s", gWakeWhy);
	}
	gConnAsked = gWakePage = gAutoPaged = 0;
}
/* page one paired AirPods, the last used first: 0 asked, 1 one is connected already, -1 none to page */
static int pageOne(const char *why) {
	char last[48], nm[48];
	id arr = pairedList(), pick = 0;
	long n = cnt(arr);
	if (!pods_last_name(last, sizeof(last)))
		last[0] = 0;
	for (long i = 0; i < n; i++) {
		id d = at(arr, i);
		if (!d)
			continue;
		devName(d, nm, sizeof(nm));
		if (!nameMatch(nm) && !hasAap(d))
			continue;
		if (((BOOL (*)(id, SEL))objc_msgSend)(d, S("isConnected")))
			return 1;
		if (!pick || (last[0] && !strcmp(nm, last)))
			pick = d;
	}
	if (!pick || !responds(pick, "openConnection:withPageTimeout:authenticationRequired:"))
		return -1;
	devName(pick, nm, sizeof(nm));
	int r = ((int (*)(id, SEL, id, uint16_t, BOOL))objc_msgSend)(pick, S("openConnection:withPageTimeout:authenticationRequired:"),
		gDel, (uint16_t)8000, (BOOL)0);
	syslog(LOGN, "AspireSMC: AirPods: connecting to the AirPods %s (0x%x)", why, r);
	return r ? -1 : 0;
}
static void autoConnect(void) {
	if (gTakenUntil && (!pods_auto_get() || (long)time(0) >= gTakenUntil))
		gTakenUntil = 0;                           /* pods23: the wait is over */
	if (gTakenUntil && !aud_calming() && aud_out_running()) {   /* pods23: sound here for 6 s wants them back */
		if (!gHereAt)
			gHereAt = gTick;
		else if (gTick - gHereAt >= 6) {
			gTakenUntil = 0;
			gAutoAt = 0;
			holdSet(0, gUnworn);
			syslog(LOGN, "AspireSMC: AirPods: sound plays here; connecting by itself again");
		}
	} else
		gHereAt = 0;
	if (!pods_auto_get() || gTick < gAutoAt || held() || gAutoFails >= 11)  /* 3.3.2: gAutoHold; r1529y: kept in the
	                                                preferences; pods7: 3 failed pages in a row; pods20: then 8 slow ones */
		return;
	gAutoAt = gTick + 60;
	gAutoPaged = pageOne("by itself") == 0;   /* pods23 */
}
/* pods23: with an iPhone and a Mac on them too, the AirPods let go of a laptop that plays nothing (24 Dec, 16:51, 16 s
   after the iPhone took the sound), and the notice "Play something to bring them back" had no one to ask: only the 2 - 10
   min wait was left. Now sound that starts here connects them again, when they were the output here within 2 h. 4 s of it,
   so no alert sound does; sound that was playing already when they went does not count; 3 times for each loss, 30 s
   apart. Nothing when neither pod was in an ear, after Disconnect, or with either switch off (connect by themselves,
   hand off). backOut then moves the sound to them */
static void playBack(void) {
	static int at;
	if (!gPbUntil)
		return;
	if (gCh || gS.link != 0 || gTick >= gPbUntil || gUnworn || gPbN >= 3) {
		gPbUntil = 0;
		return;
	}
	if (aud_calming())
		return;
	if (!aud_out_running()) {
		gPbRun = 0;
		return;
	}
	if (gPbRun < 0 || ++gPbRun != 4 || gWakeTries || gConnAsked || !pods_auto_get() || !pods_handoff_get() || (gPbN && gTick - at < 30))
		return;
	double ago = CFAbsoluteTimeGetCurrent() - (double)prefGetNum(APPID, "PodsWasOut", 0);
	if (ago < 0 || ago > 7200)
		return;
	at = gTick;
	gPbN++;
	gWakePage = 1;                                 /* not counted as a failed try by itself */
	gWakeWhy = "because sound started here";
	if (pageOne(gWakeWhy))
		gWakePage = 0;
}
/* 2.9.8, second round (on request): Connect / Disconnect, as a newer Mac's
   Bluetooth menu has them */
static id gBbDev;                                 /* r1529y: the link an asked disconnect still has to close */
static const char *gBbWhy = "when asked";         /* pods21: or by sysAgain, to connect again */
static int gBbAt;
/* r1529y: the default output moved off the AirPods to the laptop's own analogue output (else the first other one) */
static void outBuiltIn(void) {
	static AudState a;
	if (aud_calming())
		return;
	aud_read(&a);
	if (a.out.cur < 0 || a.out.cur >= a.out.ndev || !isPods(a.out.devName[a.out.cur]))
		return;
	int pick = -1;
	for (int i = 0; i < a.out.ndev; i++) {
		const char *n = a.out.devName[i];
		if (i == a.out.cur || isPods(n) || strstr(n, "Digital") || strstr(n, "HDMI") || strstr(n, "DisplayPort"))
			continue;
		if (strstr(n, "Built-in") || strstr(n, "Internal") || strstr(n, "Speaker")) {
			pick = i;
			break;
		}
		if (pick < 0)
			pick = i;
	}
	if (pick >= 0)                                 /* audio7: asked (Disconnect), so at once; no device name */
		syslog(LOGN, "AspireSMC: AirPods: disconnecting: sound output moved from the AirPods to %s first (%s)",
			outKind(&a, pick), aud_set_default(0, a.out.dev[pick]) == 0 ? "ok" : "failed");
}
int pods_connect(void) {
	if (!gDel)
		return -1;
	if (gBbDev) {                                  /* r1529y: asked again before the link closed: keep it */
		CFRelease(gBbDev);
		gBbDev = 0;
	}
	holdSet(0, 0);                                 /* r1529y review: Connect ends the reconnect wait and the "unworn" stop */
	gAutoFails = 0;                                /* pods7: and the stop after 3 failed pages */
	gTakenUntil = gTakenN = gHereAt = 0;           /* pods23 */
	gAutoAt = gTick + 60;
	int r = pageOne("(asked)");
	gConnAsked = r == 0;
	return r < 0 ? -1 : 0;
}
int pods_disconnect(void) {
	id d = gDev;
	if (!d) {                                      /* no control channel (still opening, or it failed) */
		id arr = pairedList();
		char nm[48];
		for (long i = 0, n = cnt(arr); i < n && !d; i++) {
			id x = at(arr, i);
			if (!x || !((BOOL (*)(id, SEL))objc_msgSend)(x, S("isConnected")))
				continue;
			devName(x, nm, sizeof(nm));
			if (nameMatch(nm) || hasAap(x))
				d = x;
		}
	}
	if (!d)
		return -1;
	CFRetain(d);
	/* r1529y (RC item 1, coreaudiod crash at 03:35 on 3 Dec): in order - pause the player, move the sound to the
	   laptop's own output, close the control channel, and close the Bluetooth link only once the sound is idle
	   (bbTick), so CoreAudio never loses the device while it plays to it */
	if (gPlayed && pods_discpause_get() && !aud_calming() && aud_out_running()) {
		int app = playerTell(playerUp(), 0);
		if (app)
			syslog(LOGN, "AspireSMC: AirPods: disconnecting while playing, %s paused first", playerName(app));
	}
	gDiscAt = 0;
	gDiscUnasked = gResumeBy = 0;                  /* r1529s: no Play when they come back */
	outBuiltIn();
	if (gSessAt)
		sessEnd("disconnected when asked", 0);     /* 3.3 */
	drop(0);
	if (gBbDev)
		CFRelease(gBbDev);
	gBbDev = d;                                    /* closed from pods_tick */
	gBbWhy = "when asked";
	gBbAt = gTick;
	syslog(LOGN, "AspireSMC: AirPods: disconnecting when asked; the link closes once the sound is idle; connecting by "
		"themselves waits 10 minutes");
	gAutoAt = gTick + 600;
	holdSet((long)time(0) + 600, gUnworn);         /* r1529y (RC item 2): through a restart or a sleep too */
	gRetryAt = gTick + 6;
	gSeenAt = 0;
	return 0;
}
/* r1529y: the asked disconnect's last step: the Bluetooth link, once the HAL has settled (aud_calm) and nothing plays
   to a Bluetooth output, 8 s at most */
static void bbTick(void) {
	if (!gBbDev)
		return;
	int waited = gTick - gBbAt;
	if (waited < 1 || (waited < 8 && (aud_calming() || aud_bt_out_playing())))
		return;
	id d = gBbDev;
	gBbDev = 0;
	int r = responds(d, "closeConnection") ? ((int (*)(id, SEL))objc_msgSend)(d, S("closeConnection")) : -1;
	CFRelease(d);
	syslog(LOGN, "AspireSMC: AirPods: disconnected %s (0x%x, link closed %d s after the control channel)", gBbWhy, r, waited);
}
int pods_event(void) {
	int e = gEvents;
	gEvents = 0;
	return e;
}
int pods_pair_name(char *out, size_t n) {
	pods_plain_name(gPairName, out, n);
	return gPaired;
}
/* 2.9.8 (on request): mon_notify.h - Growl when
   it runs (any version, 10.4 on), else Notification Center (10.8+), else for battery low an alert panel that closes
   itself after 30 s. Every kind is listed with Growl, where each can be switched off. */
static void (*gNoticeOsd)(const char *kind, const char *title, const char *body);
static void notifyK(const char *kind, int important, const char *title, const char *body) {
	static const char *const kinds[] = {"AirPods connected", "AirPods battery low", "AirPods time left", "Processor slowed down",
		"Laptop battery low", "AirPods disconnected", "AirPods case low", "AirPods charged", "AirPod left out", "AirPods moved",
		"Keep awake stopped", "Extra patches", 0};   /* 3.2; 3.3; 3.3.1; r1529v; shots7f D: Keep Awake's */
	if (!nt_post("AspireSMC", kinds, kind, important, title, body) && gNoticeOsd)
		gNoticeOsd(kind, title, body);             /* shots7f D (growl): no Growl, no Notification Center: our own display */
}
void mon_notice_osd(void (*f)(const char *kind, const char *title, const char *body)) { gNoticeOsd = f; }
/* osd-hud-1: the menu bar app gives each notice a picture in the display look */
void mon_notice_images(const char *(*f)(const char *kind)) { nt_imageFor = f; }
/* 2.9.8: the menu bar app's own notices go through the same list (Growl registers the app once, with every kind) */
void mon_notice(const char *kind, const char *title, const char *body) {
	notifyK(kind, strstr(kind, "battery low") != 0, title, body);   /* 3.2: battery low is the urgent one (alert panel) */
}
/* 2.9.8: where a notice goes now, for the pane's AirPods tab */
void pods_notices(int darwin, char *out, size_t n) {   /* shots7f P26: darwin = the OS shown (a preview's own) */
	char h[64];
	int growlHere = access("/Applications/Growl.app", 0) == 0;
	if (nt_growlHelper(h, sizeof(h)))
		snprintf(out, n, "Notices show through Growl.");
	else if (darwin >= 12 && growlHere)
		snprintf(out, n, "Notices go to Notification Center. Open Growl to have them shown through it.");
	else if (darwin >= 12)
		snprintf(out, n, "Notices go to Notification Center.");
	else
		snprintf(out, n, "Battery low comes as an alert; other notices show on screen. Open Growl to keep them.");
}
static void lowBattery(void) {
	int lo = -1, lk = -1;
	for (int k = 0; k < 2; k++)
		if (gS.batt[k] >= 0 && !gS.chg[k] && (lo < 0 || gS.batt[k] < lo)) { lo = gS.batt[k]; lk = k; }
	if (!prefGetNum(APPID, "PodsLowAlert", 1))
		return;
	/* 3.3: the charging case at 10 % or less (not charging), once a connection; it is reported while a pod is in it */
	if (gS.batt[2] >= 0 && !gS.chg[2] && gS.batt[2] <= 10 && !gCaseSaid) {
		char b[140];
		gCaseSaid = 1;
		snprintf(b, sizeof(b), "The %s case is at %d %%. Charge it soon.", gS.name[0] ? shown() : "AirPods",
			gS.batt[2]);
		notifyK("AirPods case low", 0, "AirPods case low", b);
		syslog(LOGN, "AspireSMC: AirPods: charging case at %d %%", gS.batt[2]);
	} else if (gS.batt[2] > 30)                    /* r1529r: armed again above 30 %, not at every connection */
		gCaseSaid = 0;
	for (int k = 0; k < 2; k++)                    /* r1529r: a pod's notices are armed again when it is above 30 % */
		if (gS.batt[k] > 30)
			gLowSaid[k] = 0;
	if (lo < 0)
		return;
	int step = lo <= 10 ? 2 : lo <= 20 ? 1 : 0;
	if (step > gLowSaid[lk]) {
		char b[160], who[40];
		int other = gS.batt[1 - lk];
		who[0] = 0;
		if (other >= 0 && other - lo >= 10)        /* 3.3: one pod much lower (one used for calls, an older pod) */
			snprintf(who, sizeof(who), " (%s AirPod; %s %d %%)", lk ? "right" : "left", lk ? "left" : "right", other);
		snprintf(b, sizeof(b), "%s: %d %% left%s.%s", gS.name[0] ? shown() : "AirPods", lo, who, step == 2 ? " Charge them soon." : "");
		notifyK("AirPods battery low", 1, "AirPods battery low", b);
	}
	for (int k = 0; k < 2; k++) {                  /* the notice covers both pods at their step */
		int sk = gS.batt[k] < 0 || gS.chg[k] ? 0 : gS.batt[k] <= 10 ? 2 : gS.batt[k] <= 20 ? 1 : 0;
		if (sk > gLowSaid[k]) gLowSaid[k] = sk;
	}
}
/* r1529v (new idea 3): one bud in the case and the other neither in it nor in an ear (on a desk, in a pocket, dropped)
   for 3 minutes while they are connected: one notice (PodsBudOut, on), armed again once both are in the case, one is
   in an ear, or the link went. The ear packet names the primary and secondary bud, not left and right, so the notice
   does not say which. */
int pods_budout_get(void) { return prefGetNum(APPID, "PodsBudOut", 1); }
void pods_budout_set(int on) { prefSetNum(APPID, "PodsBudOut", on ? 1 : 0, 0); }
static void budOut(void) {
	static int since, said;
	int e0 = gS.ear[0], e1 = gS.ear[1];
	if (gS.link != 2 || gS.earDet == 2 || e0 == 0 || e1 == 0 || (e0 == 2 && e1 == 2)) {   /* review: ear detection off */
		since = said = 0;
		return;
	}
	if (!((e0 == 2 && e1 == 1) || (e0 == 1 && e1 == 2))) {
		since = 0;                                 /* unknown, or both out: wait */
		return;
	}
	if (said || ++since < 180)
		return;
	said = 1;
	syslog(LOGN, "AspireSMC: AirPods: one bud in the case, the other out for 3 min");
	if (!pods_budout_get())
		return;
	char b[160];
	snprintf(b, sizeof(b), "%s: one is still out of the case. Put it in so it charges.", gS.name[0] ? shown() : "AirPods");
	notifyK("AirPod left out", 0, "AirPod left out", b);
}
/* 3.3.1: "charged". A pod reports while it sits in the open case (still connected), the case while a pod is in it.
   One notice when every pod that was seen charging below 100 % is full, one when the case is; a level under 95 %
   arms the next one. Follows the low-battery switch: both are battery notices (Growl lists the kind by itself). */
static uint8_t gChgSeen[3], gFullSaid[2];
static void chargedNote(void) {
	char b[160], lv[96];
	size_t j = 0;
	static const char *const bn[3] = {"left", "right", "case"};
	int seen = 0, full = 1, one = -1;
	for (int k = 0; k < 3; k++) {
		if (gS.batt[k] < 0)
			continue;
		if (gS.chg[k] && gS.batt[k] < 100)
			gChgSeen[k] = 1;
		if (gS.batt[k] < 95) {                     /* in use again: the next charge gets its notice */
			if (k == 2) gFullSaid[1] = 0; else gFullSaid[0] = 0;
			if (!gS.chg[k]) gChgSeen[k] = 0;
		}
	}
	if (!prefGetNum(APPID, "PodsLowAlert", 1))
		return;
	for (int k = 0; k < 2; k++) {
		if (gChgSeen[k]) { one = seen ? -1 : k; seen = 1; }
		if (gS.batt[k] >= 0 && (gChgSeen[k] || gS.chg[k]) && gS.batt[k] < 100) full = 0;
	}
	lv[0] = 0;
	for (int k = 0; k < 3; k++)
		if (gS.batt[k] >= 0 && j + 24 < sizeof(lv))
			j += (size_t)snprintf(lv + j, sizeof(lv) - j, "%s%s %d %%", j ? ", " : "", bn[k], gS.batt[k]);
	if (j)
		lv[0] = (char)(lv[0] >= 'a' && lv[0] <= 'z' ? lv[0] - 32 : lv[0]);
	if (seen && full && !gFullSaid[0]) {
		gFullSaid[0] = 1;
		gChgSeen[0] = gChgSeen[1] = 0;
		snprintf(b, sizeof(b), "%s: %s.", gS.name[0] ? shown() : "AirPods", lv);
		notifyK("AirPods charged", 0, one == 0 ? "Left AirPod charged" : one == 1 ? "Right AirPod charged" : "AirPods charged", b);
		syslog(LOGN, "AspireSMC: AirPods: charged (%s)", lv);
	}
	if (gChgSeen[2] && gS.batt[2] >= 100 && !gFullSaid[1]) {
		gFullSaid[1] = 1;
		gChgSeen[2] = 0;
		snprintf(b, sizeof(b), "The %s case is at 100 %%.", gS.name[0] ? shown() : "AirPods");
		notifyK("AirPods charged", 0, "AirPods case charged", b);
		syslog(LOGN, "AspireSMC: AirPods: charging case charged (%s)", lv);
	}
}
/* 3.3: the end of a connection: the session in the log (for Collect Logs) and, with the connect notice on, a
   "disconnected" notice with the last levels and how long they were worn (not when Disconnect was asked for, not for a
   sleep, not for a connection under a minute) */
static void sessEnd(const char *how, int notice) {
	int mins = gSessAt ? (gTick - gSessAt) / 60 : 0;
	char lv[96], worn[32], t[96], b[200];
	size_t j = 0;
	static const char *const bn[3] = {"left", "right", "case"};
	lv[0] = 0;
	for (int k = 0; k < 3; k++)
		if (gSessBatt[k] >= 0 && j + 24 < sizeof(lv))
			j += (size_t)snprintf(lv + j, sizeof(lv) - j, "%s%s %d %%", j ? ", " : "", bn[k], gSessBatt[k]);
	hm(gSessWorn / 60, worn, sizeof(worn));
	syslog(LOGN, "AspireSMC: AirPods: the AirPods %s after %d min (worn %d min, control channel opened %d time%s%s%s)",
		how, mins, gSessWorn / 60, gOpens, gOpens == 1 ? "" : "s", j ? "; last " : "", lv);
	/* round 3: the hand-off in one line a session, so a log pass sees at once whether the other devices took part */
	if (gOpens)
		syslog(LOGN, "AspireSMC: AirPods: hand-off this session: %d other device%s at most, %d message%s from them, taken here "
			"%d time%s, given up %d time%s, weak signal %d time%s%s", gStHosts, gStHosts == 1 ? "" : "s", gStMsg,
			gStMsg == 1 ? "" : "s", gStTake, gStTake == 1 ? "" : "s", gStGive, gStGive == 1 ? "" : "s", gStWeak,
			gStWeak == 1 ? "" : "s", pods_handoff_get() ? "" : " (hand-off is switched off)");
	gStTake = gStGive = gStMsg = gStHosts = gStWeak = 0;
	if (notice && gConnSaid && gTick - gSessAt >= 60 && prefGetNum(APPID, "PodsConnNote", 1)) {
		snprintf(t, sizeof(t), "%s disconnected", gSessName[0] ? gSessName : "AirPods");
		if (j)
			lv[0] = (char)(lv[0] >= 'a' && lv[0] <= 'z' ? lv[0] - 32 : lv[0]);
		if (j && gSessWorn >= 60)
			snprintf(b, sizeof(b), "%s; worn %s.", lv, worn);
		else if (j)
			snprintf(b, sizeof(b), "%s.", lv);
		else if (gSessWorn >= 60)
			snprintf(b, sizeof(b), "Worn %s.", worn);
		else
			snprintf(b, sizeof(b), "Out of reach, back in the case, or taken by another device.");
		notifyK("AirPods disconnected", 0, t, b);
	}
	if (gSessAt)                                   /* pods11b: for connNote's same-outing check */
		prefSetNum(APPID, "PodsLastGone", (int)CFAbsoluteTimeGetCurrent(), 0);
	if (gSessAt && gSessWall > 0) {                /* r1529r (new idea): PodsHistory, see pods_history_text */
		char h[96];
		snprintf(h, sizeof(h), "%.0f %d %d,%d,%d %d,%d,%d %d %c", gSessWall, gTick - gSessAt, gSessBatt0[0], gSessBatt0[1],
			gSessBatt0[2], gSessBatt[0], gSessBatt[1], gSessBatt[2], gSessWorn, !strcmp(how, "disconnected when asked") ? 'a' :
			strstr(how, "sleep") ? 's' : 'd');
		prefPush("PodsHistory", h, 10);
	}
	if (gVolHere >= 0 && gVolHere <= 100)          /* r1529s: volKeep */
		prefSetNum(APPID, "PodsVolHere", gVolHere, 0);
	gVolHere = -1;
	gSessWall = 0;
	gSessBatt0[0] = gSessBatt0[1] = gSessBatt0[2] = -1;
	gSessAt = gOpens = gSessWorn = 0;              /* r1529r: gCaseSaid stays (armed again above 30 %) */
	memset(gChgSeen, 0, sizeof(gChgSeen));         /* 3.3.1 */
	gFullSaid[0] = gFullSaid[1] = 0;
	gSessBatt[0] = gSessBatt[1] = gSessBatt[2] = -1;
	gSessName[0] = 0;
}
/* 3.3: from the app's power callback (every OS X; pods_tick runs only up to 10.14) */
void pods_power(int wake) {
	if (!gInit || !gDel)
		return;
	gBtWatch = gBtOff = 0;                         /* r1529v review: a sleep ends any Bluetooth watch; after a wake the
	                                                  wake path (30 min limit) decides on paging them */
	if (!wake) {
		gSleepHad = gS.link == 2 || gS.link == 1 || gS.link == 3 || gS.link == 5 || gCh != 0;
		gSleepWall = time(0);
		gWakeTries = 0;
		if (gSessAt)
			sessEnd("left connected for the sleep", 0);
		if (gCh) {
			syslog(LOGN, "AspireSMC: AirPods: control channel closed for the sleep");
			drop(0);
		}
		gSeenAt = 0;
		gConnSaid = 0;                             /* the connection after waking gets its notice and card */
		gDiscAt = 0;                               /* no Play / Pause for a disconnect the sleep made */
		gDiscUnasked = gResumeBy = 0;              /* r1529s */
		return;
	}
	long slept = gSleepWall ? time(0) - gSleepWall : -1;
	/* 3.3.4 (new idea): a sleep starts a fresh radio session, so the count of short drops starts again.
	   r1529y (RC item 2): the reconnect wait itself is a clock time now and goes on through the sleep */
	if (held())
		syslog(LOGN, "AspireSMC: AirPods: woke - %s", gUnworn ? "they are looked for once they connect on their own or "
			"Connect is chosen (neither was in an ear)" : "the reconnect wait goes on");
	gAutoHold = gShortLoss = 0;
	gSeenAt = 0;                                   /* the 12 s wait for the sound link again */
	gBackDone = 0;                                 /* r1529v: backOut once more for the connection after the wake */
	gRetryAt = gTick + 10;
	gFails = 0;
	gAutoFails = 0;                                /* pods7: a wake pages again */
	if (gSleepHad && slept >= 0 && slept < 1800 && prefGetNum(APPID, "PodsWakeConnect", 1) && !held()) {
		gWakeTries = 2;
		gWakeAt = gTick + 10;
		gWakeWhy = "after the sleep";
	}
	gSleepHad = 0;
	gSleepWall = 0;
}
int pods_wakeconnect_get(void) { return prefGetNum(APPID, "PodsWakeConnect", 1); }
/* 3.3.2 (see the top) */
int pods_keepmic_get(void) { return prefGetNum(APPID, "PodsKeepMic", 1); }
void pods_keepmic_set(int on) { prefSetNum(APPID, "PodsKeepMic", on ? 1 : 0, 0); }
static int podsDarwin(void);                    /* pods12 */
static void keepMic(void) {
	static AudState a;
	static char was[64];                           /* the input in use before the AirPods took over */
	static int lastN, kept, keptAt;                /* pods12 */
	int since = gTick - gOkAt, n0;
	if (since < 2 || (since != 2 && since != 5 && since % 3))
		return;                                    /* pods12: every 3 s (was 15 s), only a device list read */
	if (!gS.name[0] || !pods_keepmic_get())
		return;
	aud_read(&a);
	n0 = lastN;
	lastN = a.in.ndev;
	if (a.in.cur < 0 || a.in.cur >= a.in.ndev)
		return;
	if (!isPods(a.in.devName[a.in.cur])) {
		snprintf(was, sizeof(was), "%s", a.in.devName[a.in.cur]);
		kept = 0;
		return;
	}
	/* pods12 (the owner 23 Dec: a better AirPods microphone): OS X switches the input when an AirPods device appears (the
	   connect, or the headset device pods8 registers at 25 s), so the device list changes with it. A switch with the
	   same list is someone choosing the AirPods microphone in Sound preferences or a program: keep it, once per
	   connection. 10.11 keeps putting it back: its Bluetooth driver has no microphone pipe on this radio (3.3.2). */
	if (kept && keptAt == gOkAt)
		return;
	if (since > 10 && n0 == a.in.ndev && podsDarwin() != 15) {
		kept = 1;
		keptAt = gOkAt;
		aud_set_volume(1, 100);                    /* their microphone is quiet below full input level */
		syslog(LOGN, "AspireSMC: AirPods: their microphone was picked here; kept (telephone-quality sound while it is "
			"in use), input level set to full");
		return;
	}
	int pick = -1;
	for (int i = 0; i < a.in.ndev; i++) {
		if (isPods(a.in.devName[i]))
			continue;
		if (pick < 0 || (was[0] && !strcmp(a.in.devName[i], was)))
			pick = i;
	}
	if (pick < 0)
		return;                                    /* the AirPods are the only microphone: leave it */
	if (aud_set_default(1, a.in.dev[pick]) == 0)
		syslog(LOGN, "AspireSMC: AirPods: sound input put back to another microphone (the AirPods stay in the music mode)");
}
void pods_wakeconnect_set(int on) { prefSetNum(APPID, "PodsWakeConnect", on ? 1 : 0, 0); }
/* 2.9.8: as a newer Mac shows it, the battery levels once per connection (after the first battery report, or 8 s).
   r1529y (RC item 5): asked again at 3 s, and the notice waits up to 12 s for the first reading */
static void connNote(void) {
	if (gConnSaid || gS.link != 2 || !gLink2At)
		return;
	int any = gS.batt[0] >= 0 || gS.batt[1] >= 0 || gS.batt[2] >= 0;
	if (!any && gTick - gLink2At < 12)
		return;
	gConnSaid = 1;
	if (pods_card_get())
		gEvents |= PODS_EV_CARD;                   /* 2.9.8, second round: the app's battery card */
	if (!prefGetNum(APPID, "PodsConnNote", 1))
		return;
	static const char *const bn[3] = {"left", "right", "case"};
	char b[160], t[96];
	size_t j = 0;
	b[0] = 0;
	for (int k = 0; k < 3; k++)
		if (gS.batt[k] >= 0 && j + 30 < sizeof(b))
			j += (size_t)snprintf(b + j, sizeof(b) - j, "%s%s %d %%%s", j ? ", " : "", bn[k], gS.batt[k], gS.chg[k] ? " (charging)" : "");
	if (!j)
		snprintf(b, sizeof(b), "Battery level not known yet.");
	snprintf(t, sizeof(t), "%s connected", gS.name[0] ? shown() : "AirPods");
	if (j)
		b[0] = (char)(b[0] >= 'a' && b[0] <= 'z' ? b[0] - 32 : b[0]);
	{   /* pods11b (deep pass 16 Dec, 10.9.5: two "connected" notices 13 min apart, a case close or a sleep between):
		   back within 10 min of going is the same outing, so the log gets it and no notice is shown */
		double gone = (double)prefGetNum(APPID, "PodsLastGone", 0), ago = CFAbsoluteTimeGetCurrent() - gone;
		if (gone > 0 && ago >= 0 && ago < 600) {
			syslog(LOGN, "AspireSMC: AirPods: back %d s after they went; no connected notice for that", (int)ago);
			return;
		}
	}
	notifyK("AirPods connected", 0, t, b);
}
int pods_auto_get(void) { return prefGetNum(APPID, "PodsAuto", 1); }   /* r1529r: on when never set */
void pods_auto_set(int on) { prefSetNum(APPID, "PodsAuto", on ? 1 : 0, 0); }
int pods_lowalert_get(void) { return prefGetNum(APPID, "PodsLowAlert", 1); }
void pods_lowalert_set(int on) { prefSetNum(APPID, "PodsLowAlert", on ? 1 : 0, 0); }

int pods_earpause_get(void) { return prefGetNum(APPID, "PodsEarPause", 1); }
void pods_earpause_set(int on) { prefSetNum(APPID, "PodsEarPause", on ? 1 : 0, 0); }
int pods_earroute_get(void) { return prefGetNum(APPID, "PodsEarRoute", 1); }
void pods_earroute_set(int on) { prefSetNum(APPID, "PodsEarRoute", on ? 1 : 0, 0); }
void pods_send(int cmd, int v) { command(cmd, v); }     /* 2.9.6: the app's own menu, no round trip through PodsCmd */

/* r1529r: 0 sent, 1 not connected, 2 failed (a value out of range, or the write failed) - for PodsCmdAck */
/* adaptive7b: what the connected AirPods offer of Adaptive (LibrePods AAP Definitions; Apple 104979 / 109525).
   3: the mode and its level (control 0x2E): they reported a level, or an Adaptive model on firmware 7A305 or later.
   1: the mode only: they reported mode 4 or Adaptive in the press-and-hold set (0x1A bit 3), or an Adaptive model on 6A
      firmware (Adaptive came with 6A300 / 6A301, the level with 7A305).
   0: neither (a model that is not on Apple's list). -1: not known yet (no model read, nothing reported). */
int pods_adaptive(const PodsState *p) {
	static const char *const kAd[] = {
		"A2931", "A2699", "A2698", "A3047", "A3048", "A3049",   /* AirPods Pro 2 (Lightning, USB-C) */
		"A3063", "A3064", "A3065",                              /* AirPods Pro 3 */
		"A3055", "A3056", "A3057",                              /* AirPods 4 (ANC) */
		"A3531", "A3532", "A3533", "A3439", "A3440", "A3441",   /* AirPods 5 */
		"A3454"};                                               /* AirPods Max 2 */
	int seen = p->mode == 4 || (p->cycle & 0x08), listed = 0, maj = 0, bld = 0;
	char let = 0;
	const char *f = p->fw;
	if (p->strength >= 0)
		return 3;
	for (int i = 0; i < (int)(sizeof(kAd) / sizeof(kAd[0])) && p->model[0]; i++)
		if (strstr(p->model, kAd[i]))
			listed = 1;
	while (*f >= '0' && *f <= '9')
		maj = maj * 10 + (*f++ - '0');
	if (*f >= 'A' && *f <= 'Z')
		let = *f++;
	while (*f >= '0' && *f <= '9')
		bld = bld * 10 + (*f++ - '0');
	if (listed && maj && (maj > 7 || (maj == 7 && let && (let > 'A' || bld >= 305))))
		return 3;
	if (seen || (listed && (!maj || maj >= 6)))
		return 1;
	return p->model[0] ? 0 : -1;
}

static int gPendOn[PODS_CMD_CONNECT], gPendV[PODS_CMD_CONNECT], gPendSeq, gPendAt, gAckSeq;   /* see pendTick */
static int gStrHold = -1;                          /* adaptive7b: a level held back by the debounce, -1 none */
static double gStrAt;                              /* when the last level went out */
static int command(int cmd, int v) {
	int r = 0;
	if (cmd == PODS_CMD_CONNECT)                   /* 2.9.8, second round */
		return pods_connect() < 0 ? 2 : 0;
	if (cmd == PODS_CMD_DISCONNECT)
		return pods_disconnect() < 0 ? 2 : 0;
	if (!gCh || gS.link != 2)
		return 1;
	if (cmd >= 1 && cmd < PODS_CMD_CONNECT)        /* review: a newer value sent now is not overwritten by a queued one */
		gPendOn[cmd] = 0;
	switch (cmd) {
	case PODS_CMD_NOISE_NEXT: noiseNext(); return 0;
	case PODS_CMD_TAKEBACK:                        /* pods-handoff: "Use Them Here" - from another device, now */
		hoTake("asked for here");
		earRoute(1);
		return 0;
	case PODS_CMD_MODE:
		if (v < 1 || v > 4)
			return 2;
		if (!gNoisy)
			gModeQuietAt = gTick;                  /* asked from a menu or the pane: no display */
		gModeAsked++;                              /* r1529s: modeTick does not put back over a choice made now */
		if (v == 1 && gS.allowOff != 1)
			control(0x34, 1);                      /* newer firmware: "Off" has to be allowed first */
		r = control(0x0D, v);
		break;
	case PODS_CMD_CA:        r = control(0x28, v ? 1 : 2); if (!v) unduck(); break;
	case PODS_CMD_STRENGTH: {                      /* adaptive7b: Adaptive's level, 0 lets the most in, 100 the least */
		int ad = pods_adaptive(&gS);
		double now = CFAbsoluteTimeGetCurrent();
		v = v < 0 ? 0 : v > 100 ? 100 : v;
		if (ad >= 0 && ad != 3)
			return 2;                              /* firmware without the level (before 7A305): it would be ignored */
		if (now - gStrAt < 0.7 && now >= gStrAt) {
			gStrHold = v;                          /* a quick run (the arrow keys): the last one goes out from pods_tick */
			return 0;
		}
		gStrAt = now;
		gStrHold = -1;
		if ((r = control(0x2E, v)) == 0) {
			gS.strength = v;                       /* theirs until they report it (0x2E) */
			gDirty = 1;
		}
		break;
	}
	case PODS_CMD_ALLOW_OFF: r = control(0x34, v ? 1 : 2); break;
	case PODS_CMD_ONE_BUD:   r = control(0x1B, v ? 1 : 2); break;
	case PODS_CMD_VOL_SWIPE: r = control(0x25, v ? 1 : 2); break;
	case PODS_CMD_ADAPT_VOL: r = control(0x26, v ? 1 : 2); break;
	case PODS_CMD_TONE:      r = control(0x1F, v < 0 ? 0 : v > 100 ? 100 : v); break;
	case PODS_CMD_CYCLE:                           /* 2.9.4: at least two modes, Off only when allowed */
		v &= 0x0F;
		if ((v & (v - 1)) == 0) return 2;
		if ((v & 1) && gS.allowOff != 1) control(0x34, 1);
		r = control(0x1A, v);
		break;
	/* 2.9.8 */
	case PODS_CMD_MIC:       if (v < 0 || v > 2) return 2; r = control(0x01, v); break;
	case PODS_CMD_EAR_DET:   r = control(0x0A, v ? 1 : 2); break;
	case PODS_CMD_CHARGELIM: r = control(0x3B, v ? 1 : 2); break;   /* pods20 */
	case PODS_CMD_PRESS:     if (v < 0 || v > 2) return 2; r = control(0x17, v); break;
	case PODS_CMD_HOLD:      if (v < 0 || v > 2) return 2; r = control(0x18, v); break;
	case PODS_CMD_SWIPE_LEN: if (v < 1 || v > 3) return 2;
		if (gS.volSwipe == 2) control(0x25, 1);    /* c18: the pane's one pop-up: a pause also switches the swipe on */
		r = control(0x23, v); break;
	case PODS_CMD_SLEEP:     r = control(0x35, v ? 1 : 2); break;
	case PODS_CMD_STEM:      r = control(0x39, v ? 0x07 : 0x00); break;
	case PODS_CMD_RENAME: {                        /* LibrePods createRenamePacket: 1A 00 01 <length> 00 <UTF-8 name> */
		char nm[48];
		uint8_t pk[40] = {4, 0, 4, 0, 0x1A, 0, 1, 0, 0};
		if (!prefGetStr(APPID, "PodsRename", nm, sizeof(nm)) || !nm[0])
			return 2;
		if (darwin() <= 11) {                      /* r1529y (RC item 5): 10.7 and older: plain ASCII (curly quotes made ') */
			size_t o = 0;
			for (size_t i = 0; nm[i]; i++) {
				unsigned char c = (unsigned char)nm[i];
				if (c == 0xE2 && (unsigned char)nm[i + 1] == 0x80 && ((unsigned char)nm[i + 2] == 0x98 ||
					(unsigned char)nm[i + 2] == 0x99)) {
					nm[o++] = '\'';
					i += 2;
				} else if (c >= 0x20 && c < 0x7F)
					nm[o++] = (char)c;
			}
			nm[o] = 0;
			if (!o)
				return 2;
		}
		size_t l = strlen(nm);
		if (l > 31) l = 31;                        /* 9 + 31 = the 40-byte write buffer */
		while (l && ((unsigned char)nm[l] & 0xC0) == 0x80) l--;     /* no cut UTF-8 sequence */
		pk[7] = (uint8_t)l;
		memcpy(pk + 9, nm, l);
		if ((r = sendPkt(pk, (int)(9 + l))) == 0) {
			nm[l] = 0;
			snprintf(gS.name, sizeof(gS.name), "%s", nm);
			if (gDev && responds(gDev, "remoteNameRequest:"))
				((int (*)(id, SEL, id))objc_msgSend)(gDev, S("remoteNameRequest:"), (id)0);   /* OS X's cached name */
			gDirty = 1;
		}
		break;
	}
	default: return 2;
	}
	if (r) {
		syslog(LOGN, "AspireSMC: AirPods: command %d = %d not sent (0x%x)", cmd, v, r);
		return 2;
	}
	syslog(LOGN, "AspireSMC: AirPods: command %d = %d sent", cmd, v);
	return 0;
}

static void publish(void) {
	char b[560], out[600];
	pods_fill_handoff(&gS);                        /* pods-handoff */
	/* 2.9.8, second round: lm minutes left, wt seconds worn today (in whole minutes, so the state is not written every
	   second), vl the volume limit acted */
	snprintf(b, sizeof(b), "link=%d;err=%d;b=%d,%d,%d;c=%d,%d,%d;e=%d,%d;m=%d;ca=%d;st=%d;off=%d;one=%d;sw=%d;av=%d;tone=%d;cy=%d;"
		"mic=%d;ed=%d;pr=%d;ho=%d;sl=%d;sd=%d;pp=%d;lm=%d;wt=%d;vl=%d;od=%d;ok=%d;aw=%d;sg=%d;cl=%d;fm=%d;on=%s;model=%s;fw=%s;name=%s",
		gS.link, gS.err, gS.batt[0], gS.batt[1], gS.batt[2], gS.chg[0], gS.chg[1], gS.chg[2], gS.ear[0], gS.ear[1], gS.mode,
		gS.ca, gS.strength, gS.allowOff, gS.oneBud, gS.volSwipe, gS.adaptVol, gS.tone, gS.cycle,
		gS.mic, gS.earDet, gS.press, gS.hold, gS.swipeLen, gS.sleepDet, gPaired, gLeftMin, gWorn / 60 * 60, gS.volLimited,
		gS.others, gS.otherKind, gS.away, gS.signal, gS.chgLim, strcmp(shown(), gS.name) != 0, gS.otherName, gS.model, gS.fw, shown());
	int same = !strcmp(b, gBody);
	/* 2.8.1: a heartbeat every 6 s while AirPods are connected, every 12 s otherwise - the pane's "Menu bar app not
	   running" came from no heartbeat at all while nothing was connected (21 Nov 02:44 / 02:55 screenshots).
	   r1529y (A-APP-8 step 1): the pane now asks the app's message port whether it runs (pods_load), so an unchanged
	   state is not written again (it was every 6 - 12 s: the disk never slept) */
	if (same)
		return;
	if (!same && gS.link == 2) {
		/* 2.9.8: logged when the link, mode, ear state or settings change, and every 10 min for the battery (each 1 %
		   step logged a full line before) */
		static char lastKey[480];
		static double lastAt;
		char key[480];
		snprintf(key, sizeof(key), "%d;%d;%d,%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%s;%s", gS.link, gS.err, gS.ear[0],
			gS.ear[1], gS.mode, gS.ca, gS.allowOff, gS.oneBud, gS.volSwipe, gS.adaptVol, gS.cycle, gS.mic, gS.earDet,
			gS.press, gS.hold, gS.swipeLen, gS.sleepDet, gPaired, gS.model, gS.fw);
		double now = CFAbsoluteTimeGetCurrent();
		if (strcmp(key, lastKey) || now - lastAt >= 600.0) {
			snprintf(lastKey, sizeof(lastKey), "%s", key);
			lastAt = now;
			const char *on = strstr(b, ";on=");      /* pods7: no device names in the log */
			syslog(LOGN, "AspireSMC: AirPods: %.*s;model=%s;fw=%s", on ? (int)(on - b) : (int)strlen(b), b, gS.model, gS.fw);
		}
	}
	snprintf(gBody, sizeof(gBody), "%s", b);
	gS.stamp = (int)CFAbsoluteTimeGetCurrent();
	snprintf(out, sizeof(out), "t=%d;%s", gS.stamp, b);
	prefSetStr(APPID, "PodsState", out);
}

/* ---- 2.9.8, second round: time worn, time left, volume limit, pause on disconnect ---- */
static int gWornDay, gWornSaved;
static int today(void) {
	long t = time(0);
	struct mon_tm tm;
	if (!localtime_r(&t, &tm))
		return 0;
	return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}
static void wornSave(void) {
	char b[32];
	snprintf(b, sizeof(b), "%d %d", gWornDay, gWorn);
	prefSetStr(APPID, "PodsWorn", b);
	gWornSaved = gWorn;
}
/* seconds with a pod in an ear, per local day ("PodsWorn" = "yyyymmdd seconds", kept every minute and when they go) */
static void wornTick(void) {
	if (!gWornDay || gTick % 60 == 0) {
		int td = today();
		if (!gWornDay) {
			char b[32];
			int d = 0, sec = 0;
			if (prefGetStr(APPID, "PodsWorn", b, sizeof(b))) {
				const char *q = num(b, &d);
				if (*q == ' ') num(q + 1, &sec);
			}
			gWornDay = td;
			gWorn = gWornSaved = d == td && sec > 0 ? sec : 0;
		} else if (td && td != gWornDay) {
			gWornDay = td;                         /* past midnight: a new day */
			gWorn = 0;
			wornSave();
		}
	}
	if (gS.link == 2 && (gS.ear[0] == 0 || gS.ear[1] == 0)) {
		gWorn++;
		if (gWorn - gWornSaved >= 60)
			wornSave();
	} else if (gWorn != gWornSaved)
		wornSave();
}
/* how long the lower pod in use lasts at the rate it has been going down: the clock starts at its first step down
   (the AirPods report whole steps) and a rate counts after at least 3 % in 10 minutes. The rate is kept
   ("PodsRate", seconds for each 1 %) for the next connection's first estimate. */
static int gDrainAt, gDrainLv = -1, gDrainFirst = -1, gRate, gSavedRate = -1;
static void drainTick(void) {
	int lo = -1;
	for (int k = 0; k < 2; k++)
		if (gS.batt[k] >= 0 && !gS.chg[k] && (lo < 0 || gS.batt[k] < lo))
			lo = gS.batt[k];
	if (gS.link != 2 || lo < 0) {                  /* none in use: not connected, or both charging */
		gDrainFirst = gDrainLv = -1;
		gDrainAt = gRate = 0;
		gLeftMin = -1;
		return;
	}
	if (gSavedRate < 0) {
		int r = prefGetNum(APPID, "PodsRate", 0);
		gSavedRate = r >= 30 && r <= 3600 ? r : 0;
	}
	if (gDrainFirst < 0 || lo > (gDrainAt ? gDrainLv : gDrainFirst)) {
		gDrainFirst = lo;                          /* start, or charged since: wait for the next step down */
		gDrainAt = 0;
	} else if (!gDrainAt && lo < gDrainFirst) {
		gDrainAt = gTick;
		gDrainLv = lo;
	}
	if (gDrainAt && gDrainLv - lo >= 3 && gTick - gDrainAt >= 600) {
		int r = (gTick - gDrainAt) / (gDrainLv - lo);
		if (r >= 30 && r <= 3600) {
			gRate = r;
			int d = r - gSavedRate;
			if (!gSavedRate || d * 10 > gSavedRate || d * 10 < -gSavedRate) {
				prefSetNum(APPID, "PodsRate", r, 0);
				gSavedRate = r;
			}
		}
	}
	int rate = gRate ? gRate : gSavedRate;
	gLeftMin = rate ? lo * rate / 60 : -1;
	/* 26 Nov, third round (owner: keep developing new AirPods ideas): one notice when the time left at the rate they
	   are going down first reaches 15 minutes ("PodsLeftAlert", on by default). On pods that drain slowly this comes
	   well before the 10 % warning; a charge, or a new connection, arms it again. */
	static int leftSaid;
	if (gLeftMin < 0 || gLeftMin > 20)
		leftSaid = 0;
	else if (!leftSaid && gLeftMin <= 15 && prefGetNum(APPID, "PodsLeftAlert", 1)) {
		char t[32], b[140];
		leftSaid = 1;
		hm(gLeftMin, t, sizeof(t));
		snprintf(b, sizeof(b), "%s: about %s left at this rate.", gS.name[0] ? shown() : "AirPods", t);
		notifyK("AirPods time left", 0, "AirPods running out", b);
	}
}
/* ---- r1529s (owner: new AirPods ideas every round) ----
   1. Carry on after a short drop (PodsResume, on): when the link went by itself while something played here, the
      2 s pause (PodsDiscPause) is sent as before; if they are back within 3 min, the sound goes to them again and one
      is in an ear, one Play / Pause carries on where it stopped. Not after a sleep, not after Disconnect; one key, once.
   2. Noise mode kept here (PodsKeepMode, on): the mode they had when last used on this laptop (kept 20 s into a
      connection and on every change after) is put back once when they come back in another one - an iPhone or an
      iCloud Mac changes it while they are away. Not when the menu, the pane or a queued setting chose one now.
   3. No loud surprise (PodsVolKeep, on): the first time they become the sound output in a connection, a volume more
      than 10 points above the one last used with them here is brought down to it (after a hand-off they can come back
      at the other device's level). It only ever lowers.
   None of them makes a timer, an assertion or audio IO; they run in the 1 s pods_tick (and outTick's audio read). */
int pods_resume_get(void) { return prefGetNum(APPID, "PodsResume", 1); }
void pods_resume_set(int on) { prefSetNum(APPID, "PodsResume", on ? 1 : 0, 0); }
int pods_keepmode_get(void) { return prefGetNum(APPID, "PodsKeepMode", 1); }
void pods_keepmode_set(int on) { prefSetNum(APPID, "PodsKeepMode", on ? 1 : 0, 0); }
int pods_volkeep_get(void) { return prefGetNum(APPID, "PodsVolKeep", 1); }
void pods_volkeep_set(int on) { prefSetNum(APPID, "PodsVolKeep", on ? 1 : 0, 0); }
static void resumeTick(void) {
	if (!gResumeBy)
		return;
	if (gTick > gResumeBy) {
		gResumeBy = 0;
		syslog(LOGN, "AspireSMC: AirPods: not back within 3 min of the drop; nothing carried on");
		return;
	}
	if (gS.link != 2 || gStage < 2 || gTick - gOkAt < 3 || !gOutPods)
		return;
	if (aud_out_running()) {                       /* already playing again (to them or elsewhere) */
		gResumeBy = 0;
		return;
	}
	if (gS.ear[0] != 0 && gS.ear[1] != 0)
		return;                                    /* not worn yet */
	int left = gResumeBy - gTick;
	gResumeBy = 0;
	int app = gDiscApp;
	gDiscApp = 0;
	if (!playerTell(app, 1))                       /* r1529u2: only the player the drop paused, and only if paused */
		return;
	gWePaused = 0;
	syslog(LOGN, "AspireSMC: AirPods: back %d s after the drop and worn, %s playing again", 180 - left, playerName(app));
}
static void modeTick(void) {
	if (gS.link != 2) {
		gModeDone = gModeReports = gModeAsked = 0;
		return;
	}
	if (gStage < 2 || !gLink2At)
		return;
	int up = gTick - gLink2At;
	if (!gModeDone) {
		if (!gS.mode && up < 30)
			return;                                /* no mode report yet */
		gModeDone = 1;
		int here = prefGetNum(APPID, "PodsModeHere", 0), came = gS.mode;
		if (!came || gModeReports != 1 || gModeAsked || gPendOn[PODS_CMD_MODE] || !pods_keepmode_get() || here < 1 ||
			here > 4 || here == came)
			return;
		static const char *const mn[5] = {"?", "Off", "Noise Cancellation", "Transparency", "Adaptive"};
		if (command(PODS_CMD_MODE, here) == 0)
			syslog(LOGN, "AspireSMC: AirPods: noise mode put back to %s, as last used on this laptop (they came back in %s)",
				mn[here], mn[came]);
		gModeAsked = 0;                            /* our own choice: later ones are saved as usual */
		return;
	}
	if (up >= 20 && gS.mode && gS.mode != gModeSaved) {
		prefSetNum(APPID, "PodsModeHere", gS.mode, 0);
		gModeSaved = gS.mode;
	}
}
/* pods21: what the volume comes down to at the start of a connection, or -1. From 10.10 on the slider is the AirPods'
   own volume, and full volume on 10.5 - 10.9 (pods20) or a phone leaves that at the top: with none known here yet, more
   than 75 % starts at half */
static int volStart(const AudState *a) {
	int here = prefGetNum(APPID, "PodsVolHere", -1);
	if (!pods_volkeep_get() || !a->out.hasVol || !a->out.volSettable)
		return -1;
	if (here >= 0 && here <= 100)
		return a->out.vol > here + 10 ? here : -1;
	return darwin() >= 14 && a->out.vol > 75 ? 50 : -1;
}
static void volDown(const AudState *a) {
	int to = volStart(a);
	if (to >= 0 && aud_set_volume(0, to) == 0)
		syslog(LOGN, "AspireSMC: AirPods: volume %d %% brought down to %d %%, %s", a->out.vol, to,
			prefGetNum(APPID, "PodsVolHere", -1) >= 0 ? "as last used with them here" : "the first time with them here");
}
/* from 10.10 on that also happens as soon as they are the output (scan, every 3 s), not only once the control
   channel is up 12 s later; volKeep looks once more then, in case the system read their own volume after this */
static void volEarly(void) {
	static AudState a;
	if (gVolEarly || darwin() < 14 || aud_calming())
		return;
	aud_read(&a);
	if (a.out.cur >= 0 && a.out.cur < a.out.ndev && isPods(a.out.devName[a.out.cur]) && a.out.hasVol) {
		gVolEarly = 1;                             /* one look, so a volume turned up right after connecting stays */
		volDown(&a);
	}
}
static void volKeep(const AudState *a) {
	if (!gOutPods || !a->out.hasVol || gDuckFrom >= 0)
		return;
	if (!gVolDone) {
		gVolDone = 1;
		gVolFirst = gTick;
		if (gDuckBack >= 0) {                      /* r1529u: a lowered level the last disconnect left on them */
			int to = gDuckBack, lim = pods_vollimit_get();
			gDuckBack = -1;
			if (lim && to > lim)
				to = lim;
			if (a->out.volSettable && a->out.vol < to && aud_set_volume(0, to) == 0) {
				syslog(LOGN, "AspireSMC: AirPods: volume put back to %d %% (lowered while the wearer spoke when they went)", to);
				return;
			}
		}
		volDown(a);
		return;
	}
	if (gTick - gVolFirst >= 20) {
		/* pods20: saved once it has held 10 s too. It was saved only at the end of a connection (sessEnd), so a volume
		   turned up in a session that ended with a restart was forgotten and the next one came down from it (81 to 56 %
		   on 17 Dec, 69 to 56 % on 18 Dec) */
		static int at;
		if (a->out.vol != gVolHere)
			at = gTick;
		else if (at && gTick - at >= 10) {
			at = 0;
			if (prefGetNum(APPID, "PodsVolHere", -1) != gVolHere)
				prefSetNum(APPID, "PodsVolHere", gVolHere, 0);
		}
		gVolHere = a->out.vol;                     /* kept at the end of the connection (sessEnd) */
	}
}

/* whether the AirPods are the sound output (for the volume limit and the pause on disconnect), every 2 s while the
   limit is on, else every 5 s; the limit ("PodsVolLimit", %) brings the volume down while they are the output, but
   not while Conversation Awareness has it lowered */
static void outTick(void) {
	int lim = pods_vollimit_get();
	if (gS.link != 2) {
		gOutPods = gPlayed = 0;
		gVolDone = 0;                              /* r1529s */
		return;
	}
	if (gTick % (lim ? 2 : 5) == 0) {
		static AudState a;
		aud_read(&a);
		gOutPods = gS.name[0] && a.out.cur >= 0 && a.out.cur < a.out.ndev && isPods(a.out.devName[a.out.cur]);
		if (gS.name[0])
			podsOutHeld(&a, gS.name);              /* audio7: the settle clock */
		gOutPodsAt = gOutPods ? gTick : 0;         /* r1529v review: for drop's PodsWasOut */
		if (gOutPods && lim && gDuckFrom < 0 && a.out.hasVol && a.out.volSettable && a.out.vol > lim) {
			aud_set_volume(0, lim);
			if (!gS.volLimited)
				syslog(LOGN, "AspireSMC: AirPods: volume %d %% brought down to the %d %% limit", a.out.vol, lim);
			gS.volLimited = 1;
			gDirty = 1;
			a.out.vol = lim;                       /* r1529s review: volKeep must not set a stored level above it */
		}
		volKeep(&a);                               /* r1529s */
	}
	gPlayed = gOutPods && aud_out_running();
}
/* a newer Mac or an iPhone pauses when the AirPods go, so the sound does not carry on from the speakers: 2 s after
   they disconnected while playing, Play / Pause if something still plays ("PodsDiscPause", on by default) */
static void discTick(void) {
	if (!gDiscAt || gTick < gDiscAt || aud_calming())
		return;
	gDiscAt = 0;
	int app = aud_out_running() ? playerTell(playerUp(), 0) : 0;   /* r1529u2: no media key */
	if (app) {
		syslog(LOGN, "AspireSMC: AirPods: disconnected while playing, %s paused so it does not carry on from the speakers",
			playerName(app));
		if (gDiscUnasked && pods_resume_get()) {
			gResumeBy = gTick + 180;               /* r1529s: resumeTick */
			gDiscApp = app;
		}
	}
	gDiscUnasked = 0;
}
/* 3.3.1: IOBluetooth calls these from the run loop, outside any autorelease pool of ours, and a menu bar app can go
   hours without the event that empties AppKit's: each call gets its own pool (notices, names, the OSD card) */
static id podsPool(void) { return m0(m0(C("NSAutoreleasePool"), "alloc"), "init"); }
/* ---- pods20 (31 Dec, on request) ----
   The AirPods have a volume of their own, the one a phone sets and a swipe or Personalised Volume changes. OS X 10.10's
   and 10.11's bluetoothaudiod sets it over the remote control channel (AVRCP 1.4 absolute volume, L2CAP PSM 0x17).
   10.8's and 10.9's AVRCPAgent has no such code (read in both): there the AirPods stay at whatever level they were left
   at, and this laptop's slider only scales the sound under it. So on 10.5 - 10.9, with "PodsFullVol" (on), the app
   answers that channel in AVRCPAgent's place:
   - what AVRCPAgent did stays: play, pause, stop, next, previous and volume presses become the keyboard's
     media keys, and the AirPods hear whether something plays here;
   - the AirPods' own volume is kept at the top while they play this laptop's sound, so the slider covers all of it.
     Never a jump: 10 of 127 a second while something plays, and the very first time the slider comes down by as much
     as their own volume goes up;
   - a swipe on a stem moves this laptop's slider, as on a newer Mac;
   - with Personalised Volume on they may go lower by themselves; turning the volume up here brings them back up.
   Only one program can listen on a channel and the first one gets it: blued starts AVRCPAgent when the AirPods open
   it, this app is up already. A write that comes back with 0xe00002c1 says AVRCPAgent was first (this app was started
   later): it is ended once, the channel stays, and the app takes it. Nothing is logged but levels. */
#define PSM_AVCTP 0x17
extern FILE *popen(const char *cmd, const char *mode);
extern int pclose(FILE *f);
static id gAv;                                     /* the channel (retained) */
static int gAvAt, gAvTx, gAvCaps, gAvCapsAt, gAvSup, gAvOwn = -1, gAvAsked = -1, gAvAskAt, gAvTop = 127, gAvRaise, gAvFirst,
	gAvSlider = -1, gAvTl = -1, gAvSaid, gAvKey, gAvKeyAt, gAvTries, gAvNext, gAvEnded, gAvRetake, gAvReAt, gAvOpening, gAvLines, gAvSw, gAvSwAt;
static uint8_t gAvBuf[8][48];
static int gAvBufN;

int pods_fullvol_can(void) { return darwin() >= 9 && darwin() <= 13; }
int pods_fullvol_get(void) { return prefGetNum(APPID, "PodsFullVol", 1) != 0; }
void pods_fullvol_set(int on) { prefSetNum(APPID, "PodsFullVol", on ? 1 : 0, 0); }

static void avReset(void) {
	gAvCaps = gAvSup = gAvRaise = gAvFirst = gAvKey = gAvRetake = gAvOpening = gAvLines = gAvSw = gAvAskAt = 0;
	gAvOwn = gAvAsked = gAvSlider = gAvTl = -1;
	gAvTop = 127;
}
static void avDrop(void) {
	id ch = gAv;
	gAv = 0;
	avReset();
	gAvNext = gTick + 20;
	if (ch) {
		((int (*)(id, SEL, id))objc_msgSend)(ch, S("setDelegate:"), (id)0);
		CFRelease(ch);
	}
}
static void avNotOurs(void) {                      /* 0xe00002c1 on a write: another program listens on the channel */
	if (gAvEnded || gAvRetake)
		return;
	gAvEnded = 1;                                  /* once per connection */
	gAvRetake = 1;
	gAvReAt = gTick + 1;
	syslog(LOGN, "AspireSMC: AirPods: OS X's own remote control program has their volume channel; taking it over");
}
static int avSend(const uint8_t *p, int n) {
	if (!gAv || n > 48)
		return -1;
	uint8_t *b = gAvBuf[gAvBufN++ & 7];
	memcpy(b, p, (size_t)n);
	int r = ((int (*)(id, SEL, void *, uint16_t, void *))objc_msgSend)(gAv, S("writeAsync:length:refcon:"), b, (uint16_t)n, (void *)0);
	if (r == (int)0xe00002c1)
		avNotOurs();
	return r;
}
/* one vendor (Bluetooth SIG) message: cr 0 = ours, 1 = an answer to theirs with their label tl */
static int avVendor(int tl, int cr, int type, int pdu, const uint8_t *q, int n) {
	uint8_t b[48] = {(uint8_t)((tl & 15) << 4 | cr << 1), 0x11, 0x0E, (uint8_t)type, 0x48, 0, 0, 0x19, 0x58, (uint8_t)pdu, 0,
		0, (uint8_t)n};
	if (n > 35)
		return -1;
	if (n)
		memcpy(b + 13, q, (size_t)n);
	return avSend(b, 13 + n);
}
static int avAsk(int type, int pdu, const uint8_t *q, int n) { return avVendor(gAvTx++, 0, type, pdu, q, n); }
static void avListen(void) {                       /* tell us when their own volume changes */
	static const uint8_t ev[5] = {0x0D, 0, 0, 0, 0};
	avAsk(3, 0x31, ev, 5);
}
static void avSetOwn(int v) {
	uint8_t b = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
	if (avAsk(0, 0x50, &b, 1) == 0) {
		gAvAsked = b;
		gAvAskAt = gTick;
	}
}
static int avOutHere(void) {                       /* they play this laptop's sound and nothing else has them */
	return gS.link == 2 && gOutPods && !gHoAway && gDuckFrom < 0 && !aud_calming();
}
static int avWant(int slider) { return slider >= 97 || gAvTop < 127 ? gAvTop : 126; }   /* 126: room for a swipe up to show */

/* 1 playing, 2 paused: what the AirPods are told. After a press here the new state counts at once (CoreAudio keeps a
   device running for some seconds after a pause); sound shorter than 3 s (an alert) is not playing */
static int avPlaying(void) {
	if (gAvKey && gTick - gAvKeyAt < 8)
		return gAvKey;
	gAvKey = 0;
	return gPlayAt && gTick - gPlayAt >= 3 ? 1 : 2;
}
/* a press, as the keyboard's media keys (usage: consumer page) */
static void avPress(int usage) {
	long k = usage == 0xE9 ? 0 : usage == 0xEA ? 1 : usage == 0xB5 ? 19 : usage == 0xB6 ? 20 : usage == 0xB7 ? -1 : 16;
	if (k == 16 && (usage == 0xB0) == (avPlaying() == 1))
		return;                                    /* the keyboard's key only toggles */
	if (k >= 0)
		mediaKeyK(k);
}
static void avKey(int op) {
	int st = avPlaying(), ear = gEarAt && gTick - gEarAt <= 3;
	switch (op) {
	case 0x44:                                     /* play */
		if (st != 1)
			avPress(0xB0);
		gAvKey = 1;
		gAvKeyAt = gTick;
		break;
	case 0x46: {                                   /* pause; a second one soon after ours is a press to go on */
		int on = gAvKey == 2 && gTick - gAvKeyAt < 8 && !ear;
		avPress(on ? 0xB0 : 0xB1);
		gAvKey = on ? 1 : 2;
		gAvKeyAt = gTick;
		break;
	}
	case 0x45: avPress(0xB7); gAvKey = 2; gAvKeyAt = gTick; break;
	case 0x4B: avPress(0xB5); break;
	case 0x4C: avPress(0xB6); break;
	case 0x41: if (avOutHere()) avPress(0xE9); break;
	case 0x42: if (avOutHere()) avPress(0xEA); break;
	default: break;
	}
}

/* what the AirPods ask of a remote control target; everything they send gets an answer */
static void avCommand(const uint8_t *p, int n) {
	uint8_t a[48];
	int tl = p[0] >> 4, op = p[5];
	if (n > 48)
		return;
	memcpy(a, p, (size_t)n);
	a[0] |= 2;
	if (op == 0x7C && n >= 7) {                    /* a press (0x80: let go) */
		a[3] = 9;
		avSend(a, n);
		if (!(p[6] & 0x80))
			avKey(p[6]);
		return;
	}
	if (op == 0x30 || op == 0x31) {                /* unit info, subunit info: a panel, Bluetooth SIG */
		static const uint8_t u[5] = {0x07, 0x48, 0x00, 0x19, 0x58}, s[5] = {0x07, 0x48, 0xFF, 0xFF, 0xFF};
		a[3] = 0x0C;
		a[4] = 0xFF;
		memcpy(a + 6, op == 0x30 ? u : s, 5);
		avSend(a, 11);
		return;
	}
	if (op == 0 && n >= 13 && p[6] == 0 && p[7] == 0x19 && p[8] == 0x58) {
		const uint8_t *q = p + 13;
		int qn = n - 13;
		switch (p[9]) {
		case 0x10:                                 /* capabilities: company IDs; events: play / pause changes */
			if (qn >= 1 && q[0] == 2) {
				static const uint8_t c[5] = {2, 1, 0x00, 0x19, 0x58};
				avVendor(tl, 1, 0x0C, 0x10, c, 5);
				return;
			}
			if (qn >= 1 && q[0] == 3) {
				static const uint8_t c[3] = {3, 1, 1};
				avVendor(tl, 1, 0x0C, 0x10, c, 3);
				return;
			}
			break;
		case 0x17:
		case 0x18:                                 /* their character set, their battery: noted */
			avVendor(tl, 1, 0x09, p[9], 0, 0);
			return;
		case 0x20: {                               /* the song's title and such: none */
			static const uint8_t c[1] = {0};
			avVendor(tl, 1, 0x0C, 0x20, c, 1);
			return;
		}
		case 0x30: {                               /* length and position not known, and the state */
			uint8_t c[9] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, (uint8_t)avPlaying()};
			avVendor(tl, 1, 0x0C, 0x30, c, 9);
			return;
		}
		case 0x31:
			if (qn >= 1 && q[0] == 1) {            /* wants to hear of play / pause: the state now, then each change */
				uint8_t c[2] = {1, (uint8_t)avPlaying()};
				gAvTl = tl;
				gAvSaid = c[1];
				avVendor(tl, 1, 0x0F, 0x31, c, 2);
				return;
			}
			break;
		default:
			break;
		}
		static const uint8_t bad[1] = {1};         /* rejected: a parameter this side does not have */
		avVendor(tl, 1, 0x0A, p[9], bad, 1);
		return;
	}
	a[3] = 8;                                      /* not implemented */
	avSend(a, n);
}

/* their own volume, as they report it: changed 0 = the level now (the answer to avListen), 1 = it moved. A swipe goes
   to the slider and their own volume back to the top. */
static void avOwn(int v, int changed) {
	int was = gAvOwn;
	if (gAvAsked >= 0 && gTick - gAvAskAt < 3)
		return;                                    /* on its way to what was asked: not a swipe */
	if (!changed && was >= 0 && gAvAskAt && gTick - gAvAskAt < 2)
		return;                                    /* may still be the level from before it */
	gAvOwn = v;
	if (!changed || was < 0 || v == was || !gAvFirst || !avOutHere() || !pods_fullvol_get())
		return;
	int s = aud_vol_get(), pv = gS.adaptVol == 1;
	if (s < 0)
		return;
	if (gTick - gAvSwAt > 10) {
		gAvSwAt = gTick;
		gAvSw = 0;
	}
	if (++gAvSw > 24)                              /* no hand does that: left where it is */
		return;
	if (v > was && was >= avWant(s) - 1) {         /* up at the top */
		avPress(0xE9);
	} else if (v < was && (!pv || s >= 97)) {
		int k = (was - v + 4) / 8;
		if (pv)
			aud_set_volume(0, s - atLeast(3, k * 6));   /* not their wearer's hand: no volume display */
		else
			for (int i = 0; i < (k < 1 ? 1 : k > 4 ? 4 : k); i++)
				avPress(0xEA);
	} else
		return;
	gAvSlider = -1;                                /* our own move of the slider is not the wearer turning it up */
	avSetOwn(avWant(s));
	if (gAvLines++ < 3)
		syslog(LOGN, "AspireSMC: AirPods: their own volume went %s to %d %% (%s): this laptop's volume moved instead",
			v > was ? "up" : "down", v * 100 / 127, pv ? "a swipe or Personalised Volume" : "a swipe");
}
static void avAnswer(const uint8_t *p, int n) {
	int type = p[3] & 15;
	if (p[5] != 0 || n < 13 || p[6] != 0 || p[7] != 0x19 || p[8] != 0x58)
		return;
	const uint8_t *q = p + 13;
	int qn = n - 13;
	if (p[9] == 0x10 && gAvCaps == 1) {
		gAvCaps = 2;
		gAvSup = -1;
		if (type == 0x0C && qn >= 2 && q[0] == 3)
			for (int i = 0; i < q[1] && 2 + i < qn; i++)
				if (q[2 + i] == 0x0D)
					gAvSup = 1;
		if (gAvSup == 1)
			avListen();
		else
			syslog(LOGN, "AspireSMC: AirPods: they do not let this laptop set their own volume (answer 0x%x)", type);
	} else if (p[9] == 0x31 && qn >= 2 && q[0] == 0x0D && (type == 0x0F || type == 0x0D)) {
		avOwn(q[1] & 0x7F, type == 0x0D);
		if (type == 0x0D)
			avListen();                            /* each asking brings one change */
	} else if (p[9] == 0x50) {
		int asked = gAvAsked;
		gAvAsked = -1;
		if (type == 9 && qn >= 1) {
			gAvOwn = q[0] & 0x7F;
			if (asked - gAvOwn > 2) {              /* they stop below what was asked: that is their top */
				gAvTop = gAvOwn;
				gAvRaise = 0;
				syslog(LOGN, "AspireSMC: AirPods: their own volume goes no higher than %d %%", gAvOwn * 100 / 127);
			}
		} else if (type != 9)
			gAvSup = -1;
	}
}
static void avData(const uint8_t *p, size_t len) {
	int n = (int)len;
	if (n < 3 || (p[0] >> 2 & 3))                  /* one-packet messages only: all of these are short */
		return;
	if (p[1] != 0x11 || p[2] != 0x0E) {            /* another profile: the protocol's own "no such one here" */
		if (!(p[0] & 2)) {
			uint8_t b[3] = {(uint8_t)(p[0] | 3), p[1], p[2]};
			avSend(b, 3);
		}
		return;
	}
	if (n < 6)
		return;
	if (p[0] & 2)
		avAnswer(p, n);
	else
		avCommand(p, n);
}

/* getPSM and getDevice: in the 10.4u SDK and still in 10.11.6's IOBluetooth */
static int avPsm(id ch) { return responds(ch, "getPSM") ? ((uint16_t (*)(id, SEL))objc_msgSend)(ch, S("getPSM")) : 0; }
static id avDev(id ch) { return responds(ch, "getDevice") ? m0(ch, "getDevice") : 0; }
static void avTake(id ch) {
	CFRetain(ch);
	gAv = ch;
	gAvAt = gTick;
	int r = ((int (*)(id, SEL, id))objc_msgSend)(ch, S("setDelegate:"), gDel);
	if (r)
		syslog(LOGN, "AspireSMC: AirPods: their volume channel would not take this app (0x%x)", r);
}
/* a channel was published: the AirPods opened theirs (or it was there when this app started) */
static void avSeen(id ch) {
	char nm[48];
	id d;
	if (!ch || ch == gAv || !pods_fullvol_get() || !responds(ch, "writeAsync:length:refcon:") || avPsm(ch) != PSM_AVCTP ||
		!(d = avDev(ch)))
		return;
	devName(d, nm, sizeof(nm));
	if (!nameMatch(nm) && !hasAap(d))
		return;
	if (gAvOpening)
		return;                                    /* the one being opened from here: avOpen has it */
	if (gAv)
		avDrop();                                  /* a newer one */
	avTake(ch);
}
static void avNote(id self, SEL c, id note) { (void)self; (void)c; id p = podsPool(); avSeen(m0(note, "object")); m0(p, "drain"); }
static void avNoteCh(id self, SEL c, id note, id ch) { (void)self; (void)c; (void)note; id p = podsPool(); avSeen(ch); m0(p, "drain"); }
static void avWatch(void) {
	id cls = C("IOBluetoothL2CAPChannel"), nc = m0(C("NSNotificationCenter"), "defaultCenter");
	id *nm = (id *)dlsym(RTLD_DEFAULT, "IOBluetoothL2CAPChannelPublishedNotification");
	if (nm && *nm && nc)
		((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), gDel, S("podsChannel:"), *nm, (id)0);
	if (responds(cls, "registerForChannelOpenNotifications:selector:withPSM:direction:")) {
		id u = ((id (*)(id, SEL, id, SEL, uint16_t, int))objc_msgSend)(cls,
			S("registerForChannelOpenNotifications:selector:withPSM:direction:"), gDel, S("podsChannel:channel:"),
			(uint16_t)PSM_AVCTP, 0 /* either side opened it */);
		if (u)
			CFRetain(u);                           /* kept for as long as the app runs */
	}
}
/* the AirPods did not open one in this connection: from here, twice at most */
static void avOpen(void) {
	id ch = 0;
	gAvTries++;
	gAvNext = gTick + 60;
	if (!gDev || !responds(gDev, "openL2CAPChannelAsync:withPSM:delegate:"))
		return;
	gAvOpening = 1;
	int r = ((int (*)(id, SEL, id *, uint16_t, id))objc_msgSend)(gDev, S("openL2CAPChannelAsync:withPSM:delegate:"), &ch,
		(uint16_t)PSM_AVCTP, gDel);
	if (r || !ch) {
		gAvOpening = 0;
		syslog(LOGN, "AspireSMC: AirPods: their volume channel did not open (0x%x)", r);
		return;
	}
	CFRetain(ch);
	gAv = ch;
	gAvAt = gTick;
}
static void avOpened(int status) {                 /* l2capChannelOpenComplete for gAv */
	gAvOpening = 0;
	gAvAt = gTick;
	if (status) {
		syslog(LOGN, "AspireSMC: AirPods: their volume channel did not open, error 0x%x", status);
		avDrop();
		gAvNext = gTick + 60;
	}
}

static void avLevel(void) {                        /* their own volume to the top, while they play this laptop's sound */
	int s, was = gAvSlider;
	if (!avOutHere() || (s = aud_vol_get()) < 0) {
		gAvSlider = -1;
		if (gHoAway || !gOutPods)
			gAvFirst = 0;                          /* looked at afresh when the sound is back */
		return;
	}
	gAvSlider = s;
	if (gAvOwn < 0 || (gAvAsked >= 0 && gTick - gAvAskAt < 4))
		return;
	int want = avWant(s);
	if (!gAvFirst) {
		int seen = prefGetNum(APPID, "PodsOwnSeen", 0), to = s;
		gAvFirst = 1;
		if (!seen) {
			prefSetNum(APPID, "PodsOwnSeen", 1, 0);
			if (gAvOwn < want - 4 && s < 97) {     /* the first time on this system: as loud as before, with room above */
				to = atLeast(1, (s * gAvOwn + want / 2) / want);
				if (aud_set_volume(0, to) == 0)
					gAvSlider = to;
				else
					to = s;
			}
		}
		syslog(LOGN, "AspireSMC: AirPods: their own volume was %d %%, this laptop's %d %%: now %s, %d %%", gAvOwn * 100 / 127, s,
			gAvOwn < want ? "theirs goes to the top" : "theirs is at the top", to);
		if (to != s) {
			avSetOwn(avWant(to));
			return;
		}
		gAvRaise = 1;
	}
	if (gAvOwn > want) {                           /* 127 with the slider below the top: room for a swipe up */
		avSetOwn(want);
		return;
	}
	if (gAvOwn == want) {
		gAvRaise = 0;
		return;
	}
	if (gS.adaptVol != 1 || (was >= 0 && s > was && s >= 97))
		gAvRaise = 1;
	int up = gAvRaise ? 10 : was >= 0 && s > was ? atLeast(16, (s - was) * 3) : 0;
	if (up)
		avSetOwn(gAvRaise && !gPlayAt ? want : gAvOwn + up > want ? want : gAvOwn + up);
}
static void avTick(void) {                         /* once a second from pods_tick */
	static int watch;
	if (!pods_fullvol_can() || !gDel)
		return;
	if (!watch && gTick >= 4 && pods_fullvol_get()) {
		watch = 1;
		avWatch();
	}
	if (gS.link != 2 && !gAv)
		gAvTries = gAvEnded = 0;                   /* the next connection starts afresh */
	if (!gAv) {
		if (gS.link == 2 && gStage == 2 && gTick - gOkAt >= 8 && gAvTries < 2 && gTick >= gAvNext && pods_fullvol_get())
			avOpen();
		return;
	}
	if (gTick % 5 == 0) {
		id d = avDev(gAv);
		if (d && !((BOOL (*)(id, SEL))objc_msgSend)(d, S("isConnected"))) {
			avDrop();                              /* went without a word (sleep) */
			return;
		}
	}
	if (gAvOpening) {
		if (gTick - gAvAt > 25)
			avDrop();
		return;
	}
	if (gAvRetake) {
		if (gTick < gAvReAt)
			return;
		if (gAvRetake == 1) {                      /* AVRCPAgent: the user's own, blued starts it again for the next headset */
			if (pods_avrcp_cb)
				pods_avrcp_cb();
			gAvRetake = 2;
			gAvReAt = gTick + 2;                   /* a moment for it to go */
		} else {
			gAvRetake = 0;
			((int (*)(id, SEL, id))objc_msgSend)(gAv, S("setDelegate:"), (id)0);
			((int (*)(id, SEL, id))objc_msgSend)(gAv, S("setDelegate:"), gDel);
			gAvCaps = 0;
			gAvAt = gTick;
		}
		return;
	}
	int st = avPlaying();
	if (gAvTl >= 0 && st != gAvSaid) {
		uint8_t c[2] = {1, (uint8_t)st};
		avVendor(gAvTl, 1, 0x0D, 0x31, c, 2);      /* changed; they ask again for the next one */
		gAvTl = -1;
		gAvSaid = st;
	}
	if (!pods_fullvol_get())
		return;
	if (!gAvCaps && gTick - gAvAt >= 3) {
		static const uint8_t c[1] = {3};
		gAvCapsAt = gTick;
		if (avAsk(1, 0x10, c, 1) == 0)
			gAvCaps = 1;
		else if (!gAvRetake)
			gAvAt = gTick + 10;                    /* once more in a while */
	} else if (gAvCaps == 1 && gTick - gAvCapsAt == 15) {
		gAvCaps = 2;
		syslog(LOGN, "AspireSMC: AirPods: no answer about their own volume");
	}
	if (gAvSup == 1)
		avLevel();
}

/* pods20: the volume channel (gAv) shares the delegate with the control channel */
static void dOpenP(id self, SEL c, id ch, int status) {
	id p = podsPool();
	if (ch && ch == gAv)
		avOpened(status);
	else
		dOpen(self, c, ch, status);
	m0(p, "drain");
}
static void dDataP(id self, SEL c, id ch, const uint8_t *d, size_t n) {
	id p = podsPool();
	if (ch && ch == gAv) {
		if (d)
			avData(d, n);
	} else
		dData(self, c, ch, d, n);
	m0(p, "drain");
}
static void dClosedP(id self, SEL c, id ch) {
	id p = podsPool();
	if (ch && ch == gAv)
		avDrop();
	else
		dClosed(self, c, ch);
	m0(p, "drain");
}
static void dWroteP(id self, SEL c, id ch, void *refcon, int status) {
	if (ch && ch == gAv) {
		if (status == (int)0xe00002c1)
			avNotOurs();
	} else
		dWrote(self, c, ch, refcon, status);
}
static void dConnP(id self, SEL c, id dev, int status) { id p = podsPool(); dConn(self, c, dev, status); m0(p, "drain"); }


/* r1529r: the pane's settings that came while the AirPods were not connected (see PodsCmdAck in pods_tick), sent 3 s
   after the control channel is set up, or dropped at 30 min */
static void pendTick(void) {
	int any = 0, bad = 0;
	char a[48];
	for (int c = 1; c < PODS_CMD_CONNECT; c++)
		any |= gPendOn[c];
	if (!any)
		return;
	if (gTick - gPendAt > 1800) {
		memset(gPendOn, 0, sizeof(gPendOn));
		snprintf(a, sizeof(a), "%d not-connected", gPendSeq);
		if (gAckSeq == gPendSeq)                   /* review: not over a newer command's answer */
			prefSetStr(APPID, "PodsCmdAck", a);
		syslog(LOGN, "AspireSMC: AirPods: the pane's settings were not sent: not connected in 30 min");
		return;
	}
	if (!gCh || gS.link != 2 || gStage < 2 || gTick - gOkAt < 3)
		return;
	for (int c = 1; c < PODS_CMD_CONNECT; c++)
		if (gPendOn[c]) {
			gPendOn[c] = 0;
			bad |= command(c, gPendV[c]) != 0;
		}
	snprintf(a, sizeof(a), "%d %s", gPendSeq, bad ? "failed" : "ok");
	if (gAckSeq == gPendSeq)                       /* review: not over a newer command's answer */
		prefSetStr(APPID, "PodsCmdAck", a);
}
/* r1529r (new idea): a charge seen while connected - a pod in the open case, the case while a pod is in it - goes to
   PodsCharges when it ends (charging flag off, the level gone, or the link gone), if the level rose (review: not 1 min at 100 %) */
static void chargeTick(void) {
	static double from[3];
	static int lv0[3], lvN[3];
	for (int k = 0; k < 3; k++) {
		int on = gS.link == 2 && gS.chg[k] && gS.batt[k] >= 0;
		if (on) {
			if (from[k] <= 0) {
				from[k] = CFAbsoluteTimeGetCurrent();
				lv0[k] = gS.batt[k];
			}
			lvN[k] = gS.batt[k];
		} else if (from[k] > 0) {
			int sec = (int)(CFAbsoluteTimeGetCurrent() - from[k]);
			if (lvN[k] > lv0[k]) {                 /* review: a full pod resting in the case is no charge */
				char h[64];
				snprintf(h, sizeof(h), "%.0f %d %c %d %d", from[k], sec, "LRC"[k], lv0[k], lvN[k]);
				prefPush("PodsCharges", h, 10);
				syslog(LOGN, "AspireSMC: AirPods: %s charged %d to %d %% in %d min", k == 2 ? "case" : k ? "right pod" : "left pod",
					lv0[k], lvN[k], sec / 60);
			}
			from[k] = 0;
		}
	}
}

/* r1529t ("pods-bitpool"): AirPods beside busy 2.4 GHz Wi-Fi. The 5920G's BCM4311 (wl 5.10.131.x prints BTCOEXIST off,
   airportd "BLUETOOTH COEX MGMT DISABLED") has no Bluetooth coexistence wire, so Wi-Fi frames on 2.4 GHz collide with the
   BCM2045's A2DP packets: crackle, then drops. While the AirPods are the sound output and the Wi-Fi interface is on a
   2.4 GHz channel (IO80211Channel 1 - 14; no channel published = taken as 2.4 GHz, as the BCM4311 has no 5 GHz) moving
   50 KB/s or more for 20 s, the SBC bit pool keys the pane's "Higher sound quality" writes are capped a little (Max 45 in
   place of 53; Initial no higher than 40 and both Min keys no higher than 32, so the audio agent can step down
   when packets are lost; a key the user never set stays unset). The user's values
   are kept in PodsBitpoolCap ("min initmin init max", -1 = key absent) and put back after 3 min of quiet Wi-Fi, after
   10 min without the AirPods as the output, or at the next launch if the app went before it could. A change made in the
   pane meanwhile wins (the cap is then left alone). BluetoothAudioAgent (10.6 - 10.8) reads these keys when a headset
   connects, so a cap (or its end) takes effect from the next connection, which a Wi-Fi caused drop is; no reconnect is
   forced. Checked every 10 s only while the AirPods are the output or a cap is on: one IORegistry lookup and getifaddrs,
   no timer of its own, no power assertion, no audio IO. */
#define BP_AGENT "com.apple.BluetoothAudioAgent"
static const int kBpCap[4] = {32, 32, 40, 45};     /* the cap, in kQ order */
static int gBpOn, gBpBusy, gBpQuietAt, gBpAwayAt, gBpBandSaid, gBpNegSaid;
static unsigned gBpRx, gBpTx;
static long gBpAt;
static int bpSame(const int a[4], const int b[4]) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3]; }
static void bpRead(int v[4]) {
	for (int i = 0; i < 4; i++)
		v[i] = prefGetNum(BP_AGENT, kQ[i], -1);
}
static int bpSaved(int v[4]) {
	char b[64];
	return prefGetStr(APPID, "PodsBitpoolCap", b, sizeof(b)) && sscanf(b, "%d %d %d %d", &v[0], &v[1], &v[2], &v[3]) == 4;
}
static void bpCapped(const int u[4], int c[4]) {   /* the values the cap writes over the user's u (-1 = left absent) */
	for (int i = 0; i < 3; i++)                    /* Min / Initial keys: only lowered, an absent one stays Apple's */
		c[i] = (u[i] < 0 || u[i] <= kBpCap[i]) ? u[i] : kBpCap[i];
	/* Max: 45, never above the user's own Max. pods7: an absent Max stays absent (Apple's default), so neither the cap nor
	   its end ever creates or removes a key in com.apple.BluetoothAudioAgent */
	c[3] = (u[3] >= 0 && u[3] < kBpCap[3]) ? u[3] : u[3] < 0 ? -1 : kBpCap[3];
	for (int i = 0; i < 3; i++)
		if (c[3] >= 0 && c[i] > c[3]) c[i] = c[3];
}
/* the user's values go back, unless the pane changed the setting meanwhile; why = the log reason */
static void bpRestore(const char *why) {
	int u[4], c[4], now[4];
	gBpOn = 0;
	mon_pref_dirty();                              /* pods7: read the pane's latest PodsBitpoolCap, not a cached one */
	if (!bpSaved(u))
		return;                                    /* the pane changed the setting meanwhile (pods_quality_set) */
	bpCapped(u, c);
	bpRead(now);
	if (bpSame(now, c)) {
		for (int i = 0; i < 4; i++)
			if (u[i] >= 0 && u[i] != now[i])         /* pods7: only keys the user had; none is removed */
				prefSetNum(BP_AGENT, kQ[i], u[i], 0);
		syslog(LOGN, "AspireSMC: AirPods: Bluetooth sound bit pool back to the user's setting (%s; from the next connection)",
			why);
	} else
		syslog(LOGN, "AspireSMC: AirPods: Bluetooth sound bit pool was changed while capped; left as it is (%s)", why);
	prefSetStr(APPID, "PodsBitpoolCap", "");      /* pods7: emptied, not removed */
}
/* r1529t review: the card under the interface, PCI vendor << 16 | device (0 = unknown). Only the Broadcom BCM4311 / 4312
   (2.4 GHz only, no Bluetooth coexistence wired here, never in a real Mac) get the cap: a real Mac's AirPort card has
   coexistence wired and may be on 5 GHz without publishing a channel, so capping there only lowers the sound. */
extern CFTypeRef IORegistryEntrySearchCFProperty(io_object_t entry, const char *plane, CFStringRef key, CFAllocatorRef a,
	uint32_t options);
static int gBpCard;
static unsigned bpCardId(io_object_t o) {
	static const char *const kk[2] = {"vendor-id", "device-id"};
	unsigned id = 0;
	for (int i = 0; i < 2; i++) {
		CFStringRef k = cs(kk[i]);
		CFTypeRef v = k ? IORegistryEntrySearchCFProperty(o, "IOService", k, 0, 3 /* recursively, parents */) : 0;
		if (v && CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)v) >= 2) {
			const uint8_t *b = CFDataGetBytePtr((CFDataRef)v);
			id = id << 16 | b[0] | b[1] << 8;
		} else
			id = 0, i = 2;
		if (v) CFRelease(v);
		if (k) CFRelease(k);
	}
	return id;
}
/* the Wi-Fi interface: 1 = on 2.4 GHz (or no channel published) and moving >= 50 KB/s since the last call, 0 not,
   -1 = first reading / none */
static int bpWifi(void) {
	char name[16] = "";
	int ch = 0;
	unsigned card = 0;
	io_object_t it = 0, o;
	if (IOServiceGetMatchingServices(0, IOServiceMatching("IO80211Interface"), &it) == 0 && it) {
		while ((o = IOIteratorNext(it))) {
			if (!name[0]) {
				CFStringRef k = cs("BSD Name");
				CFTypeRef v = k ? IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
				if (v && CFGetTypeID(v) == CFStringGetTypeID())
					CFStringGetCString((CFStringRef)v, name, sizeof(name), kCFStringEncodingUTF8);
				if (v) CFRelease(v);
				if (k) CFRelease(k);
				k = cs("IO80211Channel");
				v = k ? IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
				if (!v || CFGetTypeID(v) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &ch))
					ch = 0;
				if (v) CFRelease(v);
				if (k) CFRelease(k);
				if (!gBpCard)
					card = bpCardId(o);
			}
			IOObjectRelease(o);
		}
		IOObjectRelease(it);
	}
	if (!name[0]) {
		gBpAt = 0;
		return -1;
	}
	if (!gBpCard) {
		gBpCard = card == 0x14e44311 || card == 0x14e44312 ? 1 : -1;
		syslog(LOGN, "AspireSMC: AirPods: Wi-Fi card %04x:%04x%s", card >> 16, card & 0xffff,
			gBpCard > 0 ? "" : ", not the BCM4311 / 4312: no bit pool cap");
	}
	if (gBpCard < 0) {
		gBpAt = 0;
		return 0;
	}
	if (!gBpBandSaid) {
		gBpBandSaid = 1;
		if (ch > 0)
			syslog(LOGN, "AspireSMC: AirPods: Wi-Fi %s on channel %d (%s GHz)", name, ch, ch > 14 ? "5" : "2.4");
		else
			syslog(LOGN, "AspireSMC: AirPods: Wi-Fi %s publishes no channel; taken as 2.4 GHz", name);
	}
	if (ch > 14) {                                 /* 5 GHz: no clash with Bluetooth */
		gBpAt = 0;
		return 0;
	}
	struct mon_ifaddrs *list = 0, *a;
	unsigned rx = 0, tx = 0;
	int found = 0;
	if (getifaddrs(&list) != 0 || !list)
		return -1;
	for (a = list; a; a = a->ifa_next) {
		const unsigned char *sa = a->ifa_addr, *d = a->ifa_data;
		if (sa && sa[1] == 18 && d && a->ifa_name && !strcmp(a->ifa_name, name)) {   /* AF_LINK: if_data */
			found = (a->ifa_flags & 0x41) == 0x41;   /* IFF_UP | IFF_RUNNING */
			memcpy(&rx, d + 40, 4);                  /* ifi_ibytes / ifi_obytes (32 bit, wrap handled below) */
			memcpy(&tx, d + 44, 4);
			break;
		}
	}
	freeifaddrs(list);
	long now = time(0);
	int r = -1;
	if (found && gBpAt && now > gBpAt)
		r = (long)((rx - gBpRx) + (tx - gBpTx)) / (now - gBpAt) >= 50000;
	else if (!found)
		r = 0;
	gBpRx = rx;
	gBpTx = tx;
	gBpAt = found ? now : 0;
	return r;
}
static void bpTick(void) {
	if (darwin() < 10 || darwin() > 12)            /* 10.6 - 10.8: BluetoothAudioAgent and these keys (pods21: it was to
	                                                  10.11, but from 10.9 on bluetoothaudiod limits itself on 2.4 GHz) */
		return;
	if (gTick == 3) {                              /* a cap left by a run that ended before it could put it back */
		int u[4];
		/* r1529y (RC item 5): kept, so the first connection of this login already has it; it goes back after 3 min
		   of quiet Wi-Fi or 10 min without the AirPods as the output, as any cap */
		if (bpSaved(u) && !gBpOn) {
			gBpOn = 1;
			syslog(LOGN, "AspireSMC: AirPods: SBC bit pool cap from the last run kept for the first connection");
		}
	}
	if (!gOutPods) {
		if (!gBpOn) {
			gBpBusy = 0;
			gBpAt = 0;
			return;
		}
		if (!gBpAwayAt)
			gBpAwayAt = gTick;
		if (gTick - gBpAwayAt >= 600) {
			bpRestore("the AirPods have not been the output for 10 min");
			gBpAwayAt = 0;
			return;
		}
	} else {
		gBpAwayAt = 0;
		if (!gBpNegSaid && gPlayed) {              /* what the agent settled on, when it writes it (once a launch) */
			int n = prefGetNum(BP_AGENT, "Negotiated Bitpool", -1);
			gBpNegSaid = 1;
			if (n >= 0)
				syslog(LOGN, "AspireSMC: AirPods: SBC bit pool in use %d (%d - %d)", n,
					prefGetNum(BP_AGENT, "Negotiated Bitpool Min", -1), prefGetNum(BP_AGENT, "Negotiated Bitpool Max", -1));
		}
	}
	if (gTick % 10)
		return;
	int w = bpWifi();
	if (w < 0)
		w = 0;
	if (w) {
		gBpQuietAt = 0;
		if (++gBpBusy >= 2 && !gBpOn && gOutPods) {
			int u[4], c[4];
			bpRead(u);
			bpCapped(u, c);
			if (bpSame(u, c)) {
				gBpOn = 1;                         /* already at or under the cap: nothing to write or put back */
				return;
			}
			char b[64];
			snprintf(b, sizeof(b), "%d %d %d %d", u[0], u[1], u[2], u[3]);
			prefSetStr(APPID, "PodsBitpoolCap", b);
			for (int i = 0; i < 4; i++)
				if (c[i] >= 0 && c[i] != u[i])        /* pods7: lowers keys the user set; creates and removes none */
					prefSetNum(BP_AGENT, kQ[i], c[i], 0);
			gBpOn = 1;
			syslog(LOGN, "AspireSMC: AirPods: busy 2.4 GHz Wi-Fi beside them (no Bluetooth coexistence on this card): SBC bit "
				"pool capped to %d - %d (was %d - %d, -1 = Apple's default) from the next connection", c[0], c[3], u[0], u[3]);
		}
	} else {
		gBpBusy = 0;
		if (gBpOn) {
			if (!gBpQuietAt)
				gBpQuietAt = gTick;
			if (gTick - gBpQuietAt >= 180) {
				bpRestore("Wi-Fi quiet for 3 min");
				gBpQuietAt = 0;
			}
		}
	}
}

/* ---- pods8 (10 Dec, on request)
   10.6.8 log, 10 Dec 07:24 - 08:13: paired (the shared pairing), connected, the control channel talks - and the sound
   output stays the laptop's speakers, with no sound device for them at all. On 10.5 / 10.6 a Bluetooth sound device is
   not made when the headphones connect (10.7 and later do that): it is a persistent driver the Bluetooth Setup
   Assistant registers when it sets a headset up, kept through restarts, which opens the link by itself when a program
   plays to it (Apple, IOBluetoothAddSCOAudioDevice: "Creates a persistent audio driver ... will continue to exist (even
   through reboots)"). A pairing copied from another OS X never went through the assistant, so nothing was registered.
   So, on 10.5 and 10.6 only, 25 s into a connection with no sound device of theirs:
   - once per start, the log gets what this system's IOBluetooth offers for sound (function and method names only),
     so the stereo registration can be confirmed from the next Collect Logs;
   - the stereo driver is registered when this IOBluetooth has the call for it, else the headset one (the public
     call; telephone quality, also a microphone) - a sound option either way, and never both.
   PodsLegacySound: "state error": 1 = a call was started and never came back (not tried again), 2 = registered,
   3 = refused. PodsLegacyAudio = 0 switches all of it off. No timer; runs once a connection from pods_tick. */
static int podsDarwin(void) {
	static int v;
	if (!v) {
		char b[32];
		size_t n = sizeof(b) - 1;
		memset(b, 0, sizeof(b));
		v = -1;
		(void)n;
		if (!mon_osrelease(b, sizeof(b)))           /* shots7f D (tiger-sysctl) */
			num(b, &v);
	}
	return v;
}
static int podsHasOut(void) {
	static AudState a;
	aud_read(&a);
	for (int i = 0; i < a.out.ndev; i++)
		if (isPods(a.out.devName[i]))
			return 1;
	return 0;
}
/* pods9 (10 Dec; Leopard 10.5.8 log 13:52: IOBluetooth has IOBluetoothAddSCOAudioDevice and no stereo call at all, so
   the headset driver was registered - mono, as the owner heard). The stereo driver (IOBluetoothA2DPAudioDriver.kext,
   matched on a service nub of type A2DPAudioDevice) is set up by Apple's own programs, not by a framework call, and
   how they record it is written nowhere public. So the laptop reads it out itself, once per start: the words about
   stereo sound inside those programs (text only, nothing of the user's), and the names of the keys in the system's
   Bluetooth preferences with how many entries each holds (no addresses, no names, no values). */
static void legacyWords(const char *path, const char *tag) {
	void *(*fo)(const char *, const char *) = (void *(*)(const char *, const char *))dlsym(RTLD_DEFAULT, "fopen");
	size_t (*frd)(void *, size_t, size_t, void *) = (size_t (*)(void *, size_t, size_t, void *))dlsym(RTLD_DEFAULT, "fread");
	int (*fc)(void *) = (int (*)(void *))dlsym(RTLD_DEFAULT, "fclose");
	static uint8_t buf[32768];
	static char seen[40][64];
	char w[64], line[420];
	size_t wl = 0, j = 0, got, total = 0;
	int ns = 0, lines = 0;
	void *f = fo && frd && fc ? fo(path, "rb") : 0;
	if (!f) {
		syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: %s is not here", tag);
		return;
	}
	line[0] = 0;
	while ((got = frd(buf, 1, sizeof(buf), f)) > 0 && total < 24u * 1024 * 1024 && lines < 8) {
		total += got;
		for (size_t i = 0; i <= got; i++) {
			int c = i < got ? buf[i] : 0;
			if (i == got && got == sizeof(buf))
				break;                             /* a word may run on into the next block */
			if (c >= 0x20 && c < 0x7F && c != ';') {
				if (wl < sizeof(w) - 1) w[wl++] = (char)c; else wl = sizeof(w);   /* too long: dropped at its end */
				continue;
			}
			if (wl >= 6 && wl < sizeof(w)) {
				w[wl] = 0;
				if ((strstr(w, "A2DP") || strstr(w, "Stereo") || strstr(w, "stereo") || strstr(w, "Headphone") ||
					strstr(w, "AudioDevice") || strstr(w, "HeadsetDevice") || strstr(w, "ServiceNub") || strstr(w, "AudioAgent")) &&
					!strstr(w, "%") && w[0] != '_') {
					int dup = 0;
					for (int k = 0; k < ns && !dup; k++) dup = !strcmp(seen[k], w);
					if (!dup && ns < 40) {
						snprintf(seen[ns++], sizeof(seen[0]), "%s", w);
						if (j + wl + 3 >= sizeof(line) - 70) {
							syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: %s:%s", tag, line);
							lines++;
							j = 0;
							line[0] = 0;
						}
						j += (size_t)snprintf(line + j, sizeof(line) - j, " | %s", w);
					}
				}
			}
			wl = 0;
		}
	}
	fc(f);
	if (j)
		syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: %s:%s", tag, line);
	else if (!ns)
		syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: %s: no such words (%d KB read)", tag, (int)(total / 1024));
}
static void legacyKeys(void) {
	CFStringRef p = CFStringCreateWithCString(0, "/Library/Preferences/com.apple.Bluetooth.plist", kCFStringEncodingUTF8);
	id d = p && C("NSDictionary") ? ((id (*)(id, SEL, id))objc_msgSend)(C("NSDictionary"), S("dictionaryWithContentsOfFile:"), (id)p) : 0;
	id keys = d ? m0(d, "allKeys") : 0;
	char line[420];
	size_t j = 0;
	line[0] = 0;
	for (long i = 0, n = cnt(keys); i < n && i < 60; i++) {
		id k = at(keys, i), v = k ? ((id (*)(id, SEL, id))objc_msgSend)(d, S("objectForKey:"), k) : 0;
		char kn[64];
		if (!k || !responds(k, "length") || !CFStringGetCString((CFStringRef)k, kn, sizeof(kn), kCFStringEncodingUTF8))
			continue;
		long c = v && responds(v, "count") ? ((long (*)(id, SEL))objc_msgSend)(v, S("count")) : -1;
		if (j + strlen(kn) + 12 >= sizeof(line) - 70) {
			syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: Bluetooth preferences keys:%s", line);
			j = 0;
			line[0] = 0;
		}
		if (c >= 0)
			j += (size_t)snprintf(line + j, sizeof(line) - j, " %s(%ld)", kn, c);
		else
			j += (size_t)snprintf(line + j, sizeof(line) - j, " %s", kn);
		/* inside a list or table about sound devices: the names of the keys of its first entry (never the values) */
		if (c > 0 && (strstr(kn, "udio") || strstr(kn, "eadset") || strstr(kn, "eadphone") || strstr(kn, "A2DP") ||
			strstr(kn, "SCO") || strstr(kn, "ersistent"))) {
			id e = responds(v, "objectAtIndex:") ? at(v, 0) : responds(v, "objectEnumerator") ?
				m0(m0(v, "objectEnumerator"), "nextObject") : 0;
			id ek = e && responds(e, "allKeys") ? m0(e, "allKeys") : 0;
			char el[300];
			size_t q = 0;
			el[0] = 0;
			for (long x = 0, xn = cnt(ek); x < xn && x < 24; x++) {
				char en[48];
				id kk = at(ek, x);
				if (kk && responds(kk, "length") && CFStringGetCString((CFStringRef)kk, en, sizeof(en), kCFStringEncodingUTF8) &&
					q + strlen(en) + 2 < sizeof(el))
					q += (size_t)snprintf(el + q, sizeof(el) - q, " %s", en);
			}
			syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: an entry of %s has:%s", kn, q ? el : " (not a table)");
		}
	}
	if (j)
		syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: Bluetooth preferences keys:%s", line);
	else if (!d)
		syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: the Bluetooth preferences could not be read");
	if (p)
		CFRelease(p);
}
static void legacyNames(void) {
	static int said;
	static const char *const fn[] = {"IOBluetoothAddSCOAudioDevice", "IOBluetoothRemoveSCOAudioDevice",
		"IOBluetoothAddA2DPAudioDevice", "IOBluetoothRemoveA2DPAudioDevice", "IOBluetoothAddAudioDevice",
		"IOBluetoothRemoveAudioDevice", "IOBluetoothAddStereoAudioDevice", "IOBluetoothDeviceAddA2DPAudioDevice",
		"IOBluetoothAddHeadphones", "IOBluetoothRemoveHeadphones", 0};   /* pods11 */
	static const char *const cl[] = {"IOBluetoothDevice", "IOBluetoothHeadsetDevice", "IOBluetoothRFCOMMAudioController",
		"IOBluetoothA2DPAudioDevice", "IOBluetoothAudioManager", "IOBluetoothPreferences", "BluetoothAudioManager", 0};
	char line[400];
	size_t j = 0;
	if (said)
		return;
	said = 1;
	legacyKeys();                                  /* pods9 */
	legacyWords("/usr/sbin/blued", "blued");
	legacyWords("/System/Library/CoreServices/BluetoothAudioAgent.app/Contents/MacOS/BluetoothAudioAgent", "BluetoothAudioAgent");
	legacyWords("/System/Library/CoreServices/Menu Extras/Bluetooth.menu/Contents/MacOS/Bluetooth", "Bluetooth menu");
	legacyWords("/System/Library/CoreServices/Bluetooth Setup Assistant.app/Contents/MacOS/Bluetooth Setup Assistant", "Setup Assistant");
	legacyWords("/System/Library/Frameworks/IOBluetooth.framework/Versions/A/IOBluetooth", "IOBluetooth");
	line[0] = 0;
	for (int i = 0; fn[i]; i++)
		if (dlsym(RTLD_DEFAULT, fn[i]) && j + 48 < sizeof(line))
			j += (size_t)snprintf(line + j, sizeof(line) - j, " %s", fn[i]);
	syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: functions here:%s", j ? line : " none of those looked for");
	void **(*copy)(id, unsigned *) = (void **(*)(id, unsigned *))dlsym(RTLD_DEFAULT, "class_copyMethodList");
	SEL (*mname)(void *) = (SEL (*)(void *))dlsym(RTLD_DEFAULT, "method_getName");
	const char *(*sname)(SEL) = (const char *(*)(SEL))dlsym(RTLD_DEFAULT, "sel_getName");
	void (*fr)(void *) = (void (*)(void *))dlsym(RTLD_DEFAULT, "free");
	id (*meta)(const char *) = (id (*)(const char *))dlsym(RTLD_DEFAULT, "objc_getMetaClass");
	if (!copy || !mname || !sname || !fr)
		return;
	for (int c = 0; cl[c]; c++) {
		id k = C(cl[c]);
		int lines = 0;
		if (!k)
			continue;
		for (int pass = 0; pass < 2; pass++) {       /* instance methods, then class methods */
			id from = pass ? (meta ? meta(cl[c]) : 0) : k;
			unsigned n = 0;
			void **ml = from ? copy(from, &n) : 0;
			j = 0;
			line[0] = 0;
			for (unsigned i = 0; ml && i < n; i++) {
				const char *nm = sname(mname(ml[i]));
				if (!nm || !(strstr(nm, "udio") || strstr(nm, "eadset") || strstr(nm, "A2DP") || strstr(nm, "onfigur") ||
					strstr(nm, "andsFree") || strstr(nm, "avorite") || strstr(nm, "tereo")))
					continue;
				if (j + strlen(nm) + 2 >= sizeof(line) - 60) {
					if (lines++ < 6)
						syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: %c[%s]%s", pass ? '+' : '-', cl[c], line);
					j = 0;
					line[0] = 0;
				}
				j += (size_t)snprintf(line + j, sizeof(line) - j, " %s", nm);
			}
			if (j && lines < 6)
				syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: %c[%s]%s", pass ? '+' : '-', cl[c], line);
			else if (!pass && !j && !lines)
				syslog(LOGN, "AspireSMC: AirPods: sound on this OS X: -[%s] has no such methods", cl[c]);
			if (ml)
				fr(ml);
		}
	}
}
/* ---- pods10 (10 Dec, on request; Leopard 10.5.8 bundle of 14:32)
   What that bundle showed: the headset driver pods8 registered is a plain IOService named IOBluetoothServiceNub@0 under
   the Bluetooth controller, with BluetoothServiceNubType = SCOAudioDevice, BD_ADDR, DeviceName, DeviceShortName,
   DriverID ("<address>-SCO") and AgentPath (BluetoothAudioAgent). Apple's 10.5.8 IOBluetoothFamily makes such a nub in
   IOBluetoothHCIController::setPropertiesWL: the key "AddStubService" with a dictionary gives `new IOService`,
   init(dictionary), setName("IOBluetoothServiceNub@n"), attach(controller), registerService; "RemoveStubService" takes
   a matching dictionary and terminates what matches. The stereo driver (IOBluetoothA2DPAudioDriver.kext) matches a
   nub with BluetoothServiceNubType = A2DPAudioDevice and reads BD_ADDR (6 bytes, else it does not start), DriverID,
   AgentPath, DeviceName and DeviceShortName from it - so those five are always given, as the types it expects.
   The same log showed why the headset sound was "spotty": both times sound opened on it (14:17:14, 14:31:55) the
   controller logged isochronous pipe errors, the AirPods fell silent that second and the link was gone 21 s later
   (the 20 s link supervision timeout). Stereo sound does not use that pipe at all.
   So, on 10.5 / 10.6, 25 s into a connection: the stereo nub is added when it is not there (it lasts until the
   restart; nothing is written to Apple's preferences). 6 and 20 s later it is checked that Apple's driver attached.
   PodsStereoSound "state n": 1 = asked and not confirmed yet (n = how many times that was left so: after 2 it is not
   tried again, a start-up that stopped twice right after it is not an accident), 2 = attached, 3 = refused or not
   attached (n = the error; tried again after a restart). When the AirPods themselves then report media sound from this
   laptop, the stereo path is proven, and the headset driver this app registered (PodsLegacySound 2) is taken out
   again - it is the one that loses the link (PodsLegacyHeadset = 1 keeps it). PodsLegacyStereo = 0: no stereo nub,
   and one that is there is removed. No timer: pods_tick only. */
#define LEG_AGENT "/System/Library/CoreServices/BluetoothAudioAgent.app/Contents/MacOS/BluetoothAudioAgent"
static int gLegAt;                                 /* gTick of the registration (0 = none this connection) */
static id legStr(const char *t) {
	return ((id (*)(id, SEL, const char *))objc_msgSend)(C("NSString"), S("stringWithUTF8String:"), t);
}
static void legPut(id d, const char *k, id v) {
	if (d && v)
		((void (*)(id, SEL, id, id))objc_msgSend)(d, S("setObject:forKey:"), v, legStr(k));
}
static int legAddr(uint8_t m[6]) {
	id s = responds(gDev, "getAddressString") ? m0(gDev, "getAddressString") : responds(gDev, "addressString") ?
		m0(gDev, "addressString") : 0;
	char t[40];
	int nib = 0;
	memset(m, 0, 6);
	if (!s || !CFStringGetCString((CFStringRef)s, t, sizeof(t), kCFStringEncodingUTF8))
		return 0;
	for (const char *q = t; *q && nib < 12; q++) {
		int v = *q >= '0' && *q <= '9' ? *q - '0' : *q >= 'a' && *q <= 'f' ? *q - 'a' + 10 : *q >= 'A' && *q <= 'F' ? *q - 'A' + 10 : -1;
		if (v < 0)
			continue;
		m[nib / 2] = (uint8_t)(m[nib / 2] << 4 | v);
		nib++;
	}
	return nib == 12 && (m[0] | m[1] | m[2] | m[3] | m[4] | m[5]);
}
/* {IOPropertyMatch = {DriverID = id}}; retained once more for the IOKit call that consumes one */
static id legMatch(const char *did, int forKit) {
	id in = m0(C("NSMutableDictionary"), "dictionary"), md = m0(C("NSMutableDictionary"), "dictionary");
	legPut(in, "DriverID", legStr(did));
	legPut(in, "BluetoothServiceNubType", legStr("A2DPAudioDevice"));   /* pods11: the nub only, not its driver */
	legPut(md, "IOPropertyMatch", in);
	if (md && forKit)
		CFRetain((CFTypeRef)md);
	return md;
}
/* 0 = no stereo nub of theirs, 1 = the nub, no driver on it, 2 = Apple's stereo driver is on it.
   pods11 (11 Dec logs, 10.5.8 04:23 and 10.6.8 15:00 / 16:14: "did not take ... the device is there, no driver on
   it"): pods10 took DriverProperties as the sign of the driver, but the 10.5.8 driver publishes it only in
   launchAgent, which runs when sound starts on it, not in start / initHardware. So the driver is now found by its
   class, com_apple_driver_IOBluetoothA2DPAudioDevice, with the AirPods' address (BD_ADDR, which it copies from the
   nub); that also finds a stereo device the system made itself (IOBluetoothAddHeadphones). */
static io_object_t legFind(const char *cls, const uint8_t m[6], const char *type) {
	id in = m0(C("NSMutableDictionary"), "dictionary");
	id ad = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(C("NSData"), S("dataWithBytes:length:"), m, 6ul);
	CFMutableDictionaryRef md = IOServiceMatching(cls);
	if (!in || !ad || !md) {
		if (md)
			CFRelease(md);
		return 0;
	}
	legPut(in, "BD_ADDR", ad);
	if (type)
		legPut(in, "BluetoothServiceNubType", legStr(type));
	((void (*)(id, SEL, id, id))objc_msgSend)((id)md, S("setObject:forKey:"), in, legStr("IOPropertyMatch"));
	return IOServiceGetMatchingService(0, (CFDictionaryRef)md);   /* consumes md */
}
/* pods22: that address is not on the driver after all. 29 Dec, 10.7.5: the sound went to them in stereo (44100 Hz) while
   the line said "no driver on it"; 18 and 25 Dec, 10.6.8: "running for another device" with one pair of headphones here.
   So sound stayed on the telephone device, the one that loses the link. Now the driver counts as theirs when it, or the
   nub it sits on, has the address (either byte order), and a stereo output of theirs in the sound list counts too */
static int legAddrOf(io_object_t o, const uint8_t m[6]) {
	CFStringRef k = cs("BD_ADDR");
	CFTypeRef v = k ? IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
	int ok = 0;
	if (v && CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)v) == 6) {
		const uint8_t *p = CFDataGetBytePtr((CFDataRef)v);
		int a = 1, b = 1;
		for (int i = 0; i < 6; i++) {
			a &= p[i] == m[i];
			b &= p[i] == m[5 - i];
		}
		ok = a || b;
	}
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	return ok;
}
static int legDriver(const uint8_t m[6]) {
	io_object_t it = 0, o, up;
	int ok = 0;
	if (IOServiceGetMatchingServices(0, IOServiceMatching("com_apple_driver_IOBluetoothA2DPAudioDevice"), &it) != 0 || !it)
		return 0;
	while ((o = IOIteratorNext(it))) {
		up = 0;
		if (!ok && !(ok = legAddrOf(o, m)) && IORegistryEntryGetParentEntry(o, "IOService", &up) == 0 && up) {
			ok = legAddrOf(up, m);
			IOObjectRelease(up);
		}
		IOObjectRelease(o);
	}
	IOObjectRelease(it);
	return ok;
}
static int legListed(void) {
	static AudState a;
	aud_read(&a);
	for (int i = 0; i < a.out.ndev; i++)
		if (isPods(a.out.devName[i]) && aud_dev_rate(a.out.dev[i]) >= 32000)
			return 1;
	return 0;
}
static int legState(const char *did) {
	uint8_t m[6];
	io_object_t o;
	(void)did;
	if (!legAddr(m))
		return 0;
	if (legDriver(m) || legListed())
		return 2;
	if ((o = legFind("IOService", m, "A2DPAudioDevice"))) {
		IOObjectRelease(o);
		return 1;
	}
	return 0;
}
static void legPref(int st, int n) {
	char b[40];
	snprintf(b, sizeof(b), "%d %d", st, n);
	prefSetStr(APPID, "PodsStereoSound", b);
	CFStringRef ap = CFStringCreateWithCString(0, APPID, kCFStringEncodingUTF8);
	if (ap) {
		CFPreferencesAppSynchronize(ap);
		CFRelease(ap);
	}
}
/* both of their devices listed and the telephone one (8000 Hz) is the output: the stereo one takes over */
static int legPrefer(void) {                       /* 1 = moved */
	static AudState a;
	int other, r;
	aud_read(&a);
	if (a.out.cur < 0 || a.out.cur >= a.out.ndev || !isPods(a.out.devName[a.out.cur]) || a.out.curRate != 8000 ||
		(other = stereoOf(&a, a.out.cur)) == a.out.cur)
		return 0;
	if (a.in.cur >= 0 && a.in.cur < a.in.ndev && isPods(a.in.devName[a.in.cur]))
		return 0;                                  /* pods22: their microphone is in use: it needs the telephone device */
	r = aud_set_default(0, a.out.dev[other]);
	syslog(LOGN, "AspireSMC: AirPods: sound output moved from their headset (telephone) device to their stereo one (%s)",
		r == 0 ? "ok" : "failed");
	return r == 0;
}
/* pods22: from the first seconds of a connection, not only 25 s in (18 Dec: sound opened on the telephone device at 23 s
   and the link was lost). Every 5 s while they are the output, at most 3 moves a connection: a choice made by hand after
   that stays, and so does the way back legacyWatch chose */
static void legKeep(void) {
	static int at, n;
	if (at != gOkAt) {
		at = gOkAt;
		n = 0;
		/* these four are "once a connection", but only legacyStereo's own registration cleared them: with the device
		   there already (every connection after the first), one bad try switched legacyWatch off until the restart */
		gLegFellBack = gLegRetried = gLegBackAt = gLegPlayAt = 0;
		if (gLegHeard == 2)
			gLegHeard = 0;
	}
	if (n >= 3 || (gTick - gOkAt) % 5 != 2 || !gOutPods || aud_calming() || gLegFellBack || gLegBackAt ||
		podsDarwin() < 9 || podsDarwin() > 11 || !prefGetNum(APPID, "PodsLegacyStereo", 1))
		return;
	if (legPrefer()) {
		n++;
		gLegStereo = 2;                            /* legacyWatch looks after it */
	}
}
/* 1 = their stereo device is up (or was just asked for): the headset driver is not registered next to it */
static int legacyStereo(void) {
	static int said;
	int dv = podsDarwin(), st = 0, n = 0, now, r;
	char b[40], did[40], nm[80];
	uint8_t m[6];
	if (dv < 9 || dv > 11 || !gDev || !legAddr(m))  /* pods13: Lion too (10.8+ makes them by itself) */
		return 0;
	id pool = podsPool();
	snprintf(did, sizeof(did), "%02x-%02x-%02x-%02x-%02x-%02x-A2DP", m[0], m[1], m[2], m[3], m[4], m[5]);
	now = legState(did);
	if (prefGetStr(APPID, "PodsStereoSound", b, sizeof(b))) {
		const char *q = num(b, &st);
		if (*q == ' ') num(q + 1, &n);
	}
	io_object_t ctl = IOServiceGetMatchingService(0, IOServiceMatching("IOBluetoothHCIController"));
	if (!prefGetNum(APPID, "PodsLegacyStereo", 1)) {
		if (now && ctl) {
			r = IORegistryEntrySetCFProperty(ctl, (CFStringRef)legStr("RemoveStubService"), (CFTypeRef)legMatch(did, 0));
			syslog(LOGN, "AspireSMC: AirPods: stereo sound is switched off here: their stereo sound device removed (0x%x)", r);
		}
		gLegStereo = 0;
		now = 0;
		goto out;
	}
	if (now) {
		if (now == 2 && st != 2)
			legPref(2, 0);
		if (!said++)
			syslog(LOGN, "AspireSMC: AirPods: their stereo sound device is registered on this OS X (%s)", now == 2 ?
				"Apple's stereo driver is on it" : "no driver on it");
		gLegStereo = now == 2 ? 2 : -1;
		if (now == 2)
			legPrefer();
		goto out;
	}
	if (gLegStereo == -2)
		goto out;
	if (st == 1 && n >= 2) {
		gLegStereo = -2;
		syslog(LOGN, "AspireSMC: AirPods: registering their stereo sound device was left unfinished twice (this OS X or "
			"this app stopped right after it); not tried again");
		goto out;
	}
	if (!ctl || access(LEG_AGENT, 0) != 0) {
		gLegStereo = -2;
		syslog(LOGN, "AspireSMC: AirPods: no stereo sound device for them: %s", !ctl ? "no Bluetooth controller service" :
			"this OS X has no BluetoothAudioAgent");
		goto out;
	}
	{   /* pods11: 10.6's Setup Assistant sets headphones up with IOBluetoothAddHeadphones (its imports, 11 Dec log);
		   blued keeps them (addHeadphones:, mHeadphones) and makes the stereo nub itself, so the sound agent knows them.
		   The stub nub below stays for an IOBluetooth without that call (10.5.8 has none). PodsHeadphones "state err":
		   1 = called and never came back (not again), 2 = done, 3 = refused (the stub nub is used). */
		int (*hp)(void *, void *) = (int (*)(void *, void *))dlsym(RTLD_DEFAULT, "IOBluetoothAddHeadphones");
		int hs = 0;
		if (prefGetStr(APPID, "PodsHeadphones", b, sizeof(b)))
			num(b, &hs);
		if (hp && hs != 1 && hs != 3 && responds(gDev, "getDeviceRef") && prefGetNum(APPID, "PodsLegacyHeadphones", 1)) {
			void *ref = ((void *(*)(id, SEL))objc_msgSend)(gDev, S("getDeviceRef"));
			if (ref) {
				CFStringRef ap = CFStringCreateWithCString(0, APPID, kCFStringEncodingUTF8);
				prefSetStr(APPID, "PodsHeadphones", "1 0");
				if (ap) {
					CFPreferencesAppSynchronize(ap);
				}
				r = hp(ref, 0);                    /* one argument as blued's addHeadphones:; a second 0 is ignored */
				snprintf(b, sizeof(b), "%d %d", r ? 3 : 2, r);
				prefSetStr(APPID, "PodsHeadphones", b);
				if (ap) {
					CFPreferencesAppSynchronize(ap);
					CFRelease(ap);
				}
				syslog(LOGN, "AspireSMC: AirPods: set up as headphones the way the Bluetooth Setup Assistant does (%s, 0x%x)",
					r ? "refused; the stereo device is added directly instead" : "done", r);
				if (!r) {
					gLegViaHp = 1;                 /* pods13 */
					gLegStereo = 1;
					gLegAt = gTick ? gTick : 1;
					goto out;
				}
			}
		}
	}
	devName(gDev, nm, sizeof(nm));
	if (!nm[0] || !strcmp(nm, "-"))
		snprintf(nm, sizeof(nm), "AirPods");
	{
		id d = m0(C("NSMutableDictionary"), "dictionary");
		id ad = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(C("NSData"), S("dataWithBytes:length:"), m, 6ul);
		legPut(d, "BluetoothServiceNubType", legStr("A2DPAudioDevice"));
		legPut(d, "BD_ADDR", ad);
		legPut(d, "DeviceName", legStr(nm));
		legPut(d, "DeviceShortName", legStr(nm));
		legPut(d, "DriverID", legStr(did));
		legPut(d, "AgentPath", legStr(LEG_AGENT));
		if (!d || !ad || cnt(d) != 6) {
			syslog(LOGN, "AspireSMC: AirPods: no stereo sound device for them: its description could not be built");
			gLegStereo = -2;
			goto out;
		}
		legPref(1, st == 1 ? n + 1 : 1);               /* on disk before the call */
		r = IORegistryEntrySetCFProperty(ctl, (CFStringRef)legStr("AddStubService"), (CFTypeRef)d);
	}
	if (r) {
		legPref(3, r);
		gLegStereo = -2;
		syslog(LOGN, "AspireSMC: AirPods: their stereo sound device was refused by this OS X (0x%x)", r);
		goto out;
	}
	gLegStereo = 1;
	gLegAt = gTick ? gTick : 1;
	gLegFellBack = gLegPlayAt = 0;                 /* pods11c */
	gLegRetried = gLegBackAt = 0;                  /* pods12 */
	gLegViaHp = 0;                                 /* pods13 */
	syslog(LOGN, "AspireSMC: AirPods: stereo sound device asked for on this OS X (Darwin %d); checking that Apple's "
		"stereo driver takes it", dv);
out:
	if (ctl)
		IOObjectRelease(ctl);
	m0(pool, "release");
	return gLegStereo == 1 || gLegStereo == 2;
}
/* pods11: does any instance of Apple's stereo driver run (for any device)? */
static int legLoaded(void) {
	io_object_t o = IOServiceGetMatchingService(0, IOServiceMatching("com_apple_driver_IOBluetoothA2DPAudioDevice"));
	if (o) {
		IOObjectRelease(o);
		return 1;
	}
	return 0;
}
/* 6 s and 20 s after the registration: did Apple's driver attach? */
static void legacyConfirm(int last) {
	uint8_t m[6];
	char did[40];
	if (gLegStereo != 1 || !gDev || !legAddr(m))
		return;
	id pool = podsPool();
	snprintf(did, sizeof(did), "%02x-%02x-%02x-%02x-%02x-%02x-A2DP", m[0], m[1], m[2], m[3], m[4], m[5]);
	int now = legState(did);
	if (now == 2) {
		legPref(2, 0);
		gLegStereo = 2;
		gBackDone = 0;                             /* backOut may move the sound to them once the device is listed */
		syslog(LOGN, "AspireSMC: AirPods: Apple's stereo driver took their sound device; they are in the Sound "
			"preferences' Output list in stereo from now on (until the restart, then registered again)");
		legPrefer();
	} else if (last) {
		legPref(3, now);
		gLegStereo = -2;
		if (gLegViaHp) {                           /* pods13: "done" without a driver: the direct stereo device next time */
			prefSetStr(APPID, "PodsHeadphones", "3 0");
			syslog(LOGN, "AspireSMC: AirPods: set up as headphones but no stereo driver came; the next connection adds "
				"their stereo device directly");
		}
		syslog(LOGN, "AspireSMC: AirPods: Apple's stereo driver did not take their sound device in 20 s (%s; stereo "
			"driver %s); the headset driver stays", now ? "the device is there, no driver on it" : "the device is gone",
			legLoaded() ? "running for another device" : "not running at all");
	}
	m0(pool, "release");
}
/* from pods_tick: the AirPods reported media sound from this laptop while the stereo device is up */
static void legacyHeard(void) {
	int st = 0;
	char b[40];
	gLegHeard = 2;
	if (prefGetStr(APPID, "PodsLegacySound", b, sizeof(b)))
		num(b, &st);
	int (*rm)(void *) = (int (*)(void *))dlsym(RTLD_DEFAULT, "IOBluetoothRemoveSCOAudioDevice");
	if (st != 2 || prefGetNum(APPID, "PodsLegacyHeadset", 0) || !rm || !gDev || !responds(gDev, "getDeviceRef")) {
		syslog(LOGN, "AspireSMC: AirPods: stereo sound from this laptop is playing in them (their own report)%s", st == 2 ?
			"; the headset driver is kept" : "");
		return;
	}
	void *ref = ((void *(*)(id, SEL))objc_msgSend)(gDev, S("getDeviceRef"));
	int r = ref ? rm(ref) : -1;
	snprintf(b, sizeof(b), "%d %d", r ? 2 : 5, r);
	prefSetStr(APPID, "PodsLegacySound", b);
	syslog(LOGN, "AspireSMC: AirPods: stereo sound from this laptop is playing in them (their own report); the headset "
		"(telephone) driver this app registered is taken out again (0x%x)", r);
}
/* pods11c: the stereo device can be listed while nothing streams to the AirPods (BluetoothAudioAgent not taking
   them). The AirPods report "media from this laptop" (0x0E) within a second or two of real sound. So when a program
   plays to a stereo (not 8000 Hz) device of theirs for 15 s with no such report, the output goes back to their
   headset device, once per connection, and the log says so. */
static void legacyWatch(void) {
	static AudState a;
	if (gLegStereo != 2)
		return;
	if (gLegBackAt && gTick >= gLegBackAt) {       /* pods12: back to the stereo device, a fresh stream connect; before the
	                                                  gLegHeard test, or a late "media" report leaves them on the headset device */
		gLegBackAt = 0;
		gLegPlayAt = 0;
		aud_read(&a);
		if (a.out.cur < 0 || a.out.cur >= a.out.ndev || !isPods(a.out.devName[a.out.cur]))
			return;                                /* another output was picked in between: leave it */
		syslog(LOGN, "AspireSMC: AirPods: sound output back on their stereo device for a second try (%s)",
			aud_set_default(0, gLegBackTo) == 0 ? "ok" : "failed");
		return;
	}
	if (gLegBackAt || gLegHeard || gLegFellBack)
		return;
	if (!aud_bt_out_playing()) {
		gLegPlayAt = 0;
		return;
	}
	aud_read(&a);
	if (a.out.cur < 0 || a.out.cur >= a.out.ndev || !isPods(a.out.devName[a.out.cur]) || a.out.curRate == 8000) {
		gLegPlayAt = 0;
		return;
	}
	if (!gLegPlayAt)
		gLegPlayAt = gTick ? gTick : 1;
	if (gTick - gLegPlayAt < 15)
		return;
	if (!gLegRetried) {                            /* pods12: once per connection, before giving up on stereo */
		gLegRetried = 1;
		for (int i = 0; i < a.out.ndev; i++)
			if (i != a.out.cur && isPods(a.out.devName[i]) && aud_set_default(0, a.out.dev[i]) == 0) {
				gLegBackTo = a.out.dev[a.out.cur];
				gLegBackAt = gTick + 3;
				syslog(LOGN, "AspireSMC: AirPods: 15 s of sound on their stereo device and they never reported it; "
					"trying the stereo connection once more in 3 s%s", pods4(gS.model) ?
					" (AirPods 4: their firmware refuses the first stereo connection)" : "");
				return;
			}
	}
	gLegFellBack = 1;
	for (int i = 0; i < a.out.ndev; i++)
		if (i != a.out.cur && isPods(a.out.devName[i])) {
			syslog(LOGN, "AspireSMC: AirPods: 15 s of sound on their stereo device and they never reported it; sound "
				"output moved back to their headset device (%s)", aud_set_default(0, a.out.dev[i]) == 0 ? "ok" : "failed");
			return;
		}
	syslog(LOGN, "AspireSMC: AirPods: 15 s of sound on their stereo device and they never reported it (no headset "
		"device to go back to)");
}
static void legacyAudio(void) {
	static int tried;
	int dv = podsDarwin(), st = 0, err = 0;
	char b[40];
	if (dv < 9 || dv > 11 || !gDev || !prefGetNum(APPID, "PodsLegacyAudio", 1))   /* pods13: Lion too */
		return;
	legacyNames();                                 /* pods9: also when a driver is registered already */
	if (legacyStereo())
		return;                                    /* pods10: stereo is there or on its way; never both from here */
	if (podsHasOut())
		return;                                    /* set up here already (by the assistant, or by this) */
	if (tried)
		return;
	tried = 1;
	if (prefGetStr(APPID, "PodsLegacySound", b, sizeof(b))) {
		const char *q = num(b, &st);
		if (*q == ' ') num(q + 1, &err);
	}
	if (st == 5)
		return;                                    /* pods10: taken out once stereo played; not put back */
	if (st == 1) {
		syslog(LOGN, "AspireSMC: AirPods: registering their sound driver stopped this app once before; not tried again");
		return;
	}
	if (st == 2) {
		syslog(LOGN, "AspireSMC: AirPods: their sound driver was registered here before, and there is still no sound device "
			"for them (a restart of this OS X may be needed for it to show)");
		return;
	}
	if (!responds(gDev, "getDeviceRef")) {
		syslog(LOGN, "AspireSMC: AirPods: this IOBluetooth gives no device reference: no sound driver registered");
		return;
	}
	if (cnt(m0(gDev, "getServices")) == 0) {
		tried = 0;                                 /* the service records are not in yet: next connection */
		syslog(LOGN, "AspireSMC: AirPods: no service records yet; their sound driver is registered at the next connection");
		return;
	}
	void *ref = ((void *(*)(id, SEL))objc_msgSend)(gDev, S("getDeviceRef"));
	int (*a2dp)(void *, CFDictionaryRef) = (int (*)(void *, CFDictionaryRef))dlsym(RTLD_DEFAULT, "IOBluetoothAddA2DPAudioDevice");
	int (*sco)(void *, CFDictionaryRef) = (int (*)(void *, CFDictionaryRef))dlsym(RTLD_DEFAULT, "IOBluetoothAddSCOAudioDevice");
	if (!ref || (!a2dp && !sco)) {
		syslog(LOGN, "AspireSMC: AirPods: this IOBluetooth has no call to register a sound driver");
		return;
	}
	prefSetStr(APPID, "PodsLegacySound", "1 0");
	{   /* on disk before the call, so a crash in it is seen next time */
		CFStringRef ap = CFStringCreateWithCString(0, APPID, kCFStringEncodingUTF8);
		if (ap) {
			CFPreferencesAppSynchronize(ap);
			CFRelease(ap);
		}
	}
	int r = a2dp ? a2dp(ref, 0) : sco(ref, 0);
	if (r && a2dp && sco) {
		syslog(LOGN, "AspireSMC: AirPods: the stereo sound driver was refused (0x%x); registering the headset one", r);
		a2dp = 0;
		r = sco(ref, 0);
	}
	snprintf(b, sizeof(b), "%d %d", r ? 3 : 2, r);
	prefSetStr(APPID, "PodsLegacySound", b);
	syslog(LOGN, "AspireSMC: AirPods: no sound device for them on this OS X: %s sound driver %s (0x%x)%s", a2dp ? "stereo" :
		"headset", r ? "refused" : "registered", r, r ? "" : "; they are in the Sound preferences' Output list from now on");
	gBackDone = 0;                                 /* backOut may move the sound to them once the device is listed */
}

/* pods21 (the owner, 31 Dec: the full volume fix must be true on 10.10 and later too). From 10.10 on bluetoothaudiod sets
   the AirPods' own volume itself (AVRCP absolute volume; read in 10.10.5 - 10.15.7), but it decides that once per
   connection, from the service records it has at that moment: without them (a pairing that Share Pairing copied) the
   AirPods stay at whatever a phone left them at, as on 10.9. So the system is asked: XPC message BTAudioState to
   com.apple.bluetoothaudiod, AudioDevices > address > AudioDeviceProtocols > AVRCP > AVRCPAbsoluteVolume, the answer
   its own debug output prints. Asked at most 3 times a connection (10.10 copies each answer to the system log), in a
   thread of its own, as it waits for the reply. When it is off, the records are there and nothing has played for 20 s,
   the AirPods are connected again (only with PodsBackOut on, which gives them the sound back), twice at most until it has been on (PodsSysTries). */
extern int pthread_create(void **thread, const void *attr, void *(*fn)(void *), void *arg);
extern int pthread_detach(void *thread);
struct SysBlock { void *isa; int flags, reserved; void (*invoke)(void *, void *); const void *desc; };
static const struct { unsigned long reserved, size; } kSysDesc = {0, sizeof(struct SysBlock)};
static struct SysBlock gSysBlk;                    /* a global block made by hand, as optWatch in the pane */
static volatile int gSysAns;                       /* 1 on, 2 off, 3 no remote control channel, 4 not known */
static char gSysFor[40];                           /* their address, as the system writes it; never logged */
static void sysEvent(void *blk, void *ev) { (void)blk; (void)ev; }
static CFTypeRef sysGet(CFDictionaryRef d, const char *key) {
	CFStringRef k = d ? CFStringCreateWithCString(0, key, kCFStringEncodingUTF8) : 0;
	CFTypeRef v = k ? CFDictionaryGetValue(d, k) : 0;
	if (k)
		CFRelease(k);
	return v;
}
static CFDictionaryRef sysDict(CFDictionaryRef d, const char *key) {
	CFTypeRef v = sysGet(d, key);
	return v && CFGetTypeID(v) == CFDictionaryGetTypeID() ? (CFDictionaryRef)v : 0;
}
static int sysNum(CFDictionaryRef d, const char *key) {   /* a number or a boolean; -1: none */
	CFTypeRef v = sysGet(d, key);
	int x = -1;
	if (v && CFGetTypeID(v) == CFBooleanGetTypeID())
		return CFBooleanGetValue((CFBooleanRef)v) ? 1 : 0;
	if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &x))
		return x;
	return -1;
}
static int sysRead(CFDictionaryRef all) {
	CFDictionaryRef p = sysDict(sysDict(sysDict(all, "AudioDevices"), gSysFor), "AudioDeviceProtocols"), v = sysDict(p, "AVRCP");
	int st = sysNum(v, "AudioProtocolState"), on = sysNum(v, "AVRCPAbsoluteVolume");
	return !p ? 4 : on == 1 ? 1 : !v || st == 0 || st == 1 ? 3 : on == 0 ? 2 : 4;   /* 0 none, 1 disconnected, 2 connected, 3 active */
}
static void *sysAsk(void *arg) {
	static void *cn;                               /* kept, so the next ask needs no new connection */
	void *(*mk)(const char *, void *, uint64_t) = (void *(*)(const char *, void *, uint64_t))dlsym(RTLD_DEFAULT,
		"xpc_connection_create_mach_service");
	void (*hd)(void *, void *) = (void (*)(void *, void *))dlsym(RTLD_DEFAULT, "xpc_connection_set_event_handler");
	void (*go)(void *) = (void (*)(void *))dlsym(RTLD_DEFAULT, "xpc_connection_resume");
	void *(*nw)(const void *, const void *, size_t) = (void *(*)(const void *, const void *, size_t))dlsym(RTLD_DEFAULT,
		"xpc_dictionary_create");
	void (*st)(void *, const char *, const char *) = (void (*)(void *, const char *, const char *))dlsym(RTLD_DEFAULT,
		"xpc_dictionary_set_string");
	void *(*ask)(void *, void *) = (void *(*)(void *, void *))dlsym(RTLD_DEFAULT,
		"xpc_connection_send_message_with_reply_sync");
	void *(*val)(void *, const char *) = (void *(*)(void *, const char *))dlsym(RTLD_DEFAULT, "xpc_dictionary_get_value");
	void (*rel)(void *) = (void (*)(void *))dlsym(RTLD_DEFAULT, "xpc_release");
	CFTypeRef (*cf)(void *) = (CFTypeRef (*)(void *))dlsym(RTLD_DEFAULT, "_CFXPCCreateCFObjectFromXPCMessage");
	void *isa = dlsym(RTLD_DEFAULT, "_NSConcreteGlobalBlock"), *m, *r, *v;
	CFTypeRef d;
	int a = 4;
	(void)arg;
	if (mk && hd && go && nw && st && ask && val && rel && cf && isa) {
		if (!cn && (cn = mk("com.apple.bluetoothaudiod", 0, 2))) {   /* 2: a system service */
			gSysBlk.isa = isa;
			gSysBlk.flags = 1 << 28;
			gSysBlk.invoke = sysEvent;
			gSysBlk.desc = &kSysDesc;
			hd(cn, &gSysBlk);
			go(cn);
		}
		if (cn && (m = nw(0, 0, 0))) {
			st(m, "BTMethod", "BTAudioState");
			r = ask(cn, m);
			rel(m);
			v = r ? val(r, "BTReturnDictionary") : 0;   /* NULL for an error reply too */
			d = v ? cf(v) : 0;
			if (d) {
				if (CFGetTypeID(d) == CFDictionaryGetTypeID())
					a = sysRead((CFDictionaryRef)d);
				CFRelease(d);
			}
			if (r)
				rel(r);
		}
	}
	gSysAns = a;
	return 0;
}
static void sysAgain(void) {                       /* as pods_disconnect, but they are paged again 12 s later */
	id d = gDev;
	CFRetain(d);
	gDiscAt = gDiscUnasked = gResumeBy = 0;
	sessEnd("are connected again so that the system sets their volume,", 0);
	drop(0);                                       /* notes that they were the output, so backOut gives it back */
	if (gBbDev)
		CFRelease(gBbDev);
	gBbDev = d;
	gBbAt = gTick;
	gBbWhy = "to connect again";
	gAutoAt = gTick + 60;
	gRetryAt = gTick + 12;
	gSeenAt = 0;
	gWakeTries = 2;
	gWakeAt = gTick + 12;
	gWakeWhy = "again";
}
static void sysTick(void) {                        /* once a second from pods_tick */
	static int at, asks, off, asked, quiet;
	if (darwin() < 14 || darwin() > 18)
		return;
	if (gS.link != 2 || !gDev) {
		at = asks = off = quiet = 0;
		return;
	}
	if (asked && gSysAns) {
		int a = gSysAns, tries = prefGetNum(APPID, "PodsSysTries", 0);
		asked = 0;
		if (!at)
			return;                                /* asked in the connection before this one */
		if (a == 1) {
			at = -1;
			if (tries)
				prefSetNum(APPID, "PodsSysTries", 0, 0);
			syslog(LOGN, "AspireSMC: AirPods: the system sets their own volume: 100 %% here is their full volume");
		} else if (asks < (a == 4 ? 2 : 3))
			at = gTick + (asks == 1 ? 10 : 45);
		else {
			at = -1;
			off = a != 4 && tries < 2;
			syslog(LOGN, "AspireSMC: AirPods: the system %s%s", a == 4 ? "does not say whether it sets their own volume" :
				a == 3 ? "has no remote control channel to them and does not set their own volume" :
				"does not set their own volume", a == 4 ? "" : off ? "; they are connected again in a quiet moment" :
				"; connecting again did not change it");
		}
		return;
	}
	if (gOutPods && !at)
		at = gTick + 4;
	id ad = at > 0 && gTick >= at && !asked && gOutPods && responds(gDev, "addressString") ? m0(gDev, "addressString") : 0;
	if (ad && CFStringGetCString((CFStringRef)ad, gSysFor, sizeof(gSysFor), kCFStringEncodingUTF8)) {
		void *t = 0;
		gSysAns = 0;
		asked = 1;
		asks++;
		at = 1;
		if (pthread_create(&t, 0, sysAsk, 0) == 0)
			pthread_detach(t);
		else
			gSysAns = 4;
		return;
	}
	if (!off)
		return;
	quiet = gPlayAt || gHoCall || gHoAway || aud_calming() || aud_bt_out_playing() || gBbDev ? 0 : quiet + 1;
	if (quiet >= 20 && pods_backout_get() && cnt(m0(gDev, "getServices")) > 0) {
		prefSetNum(APPID, "PodsSysTries", prefGetNum(APPID, "PodsSysTries", 0) + 1, 0);
		at = asks = off = quiet = 0;
		sysAgain();
	}
}
/* pods23: close the link the app made by itself (as sysAgain: control channel first, the link once the sound is idle)
   and page by itself again only after 15, 30, then 60 min */
static void letGo(void) {
	static const int mins[3] = {15, 30, 60};
	id d = gDev;
	if (!d)
		return;
	int m = mins[gTakenN < 2 ? gTakenN : 2];
	gTakenN++;
	CFRetain(d);
	gConnAuto = 0;
	gDiscAt = gDiscUnasked = gResumeBy = 0;
	if (gSessAt)
		sessEnd("were let go for the other device", 0);
	drop(0);
	if (gBbDev)
		CFRelease(gBbDev);
	gBbDev = d;
	gBbAt = gTick;
	gBbWhy = "for the other device";
	gTakenUntil = (long)time(0) + m * 60;
	holdSet(gTakenUntil, gUnworn);
	gAutoAt = gTick + m * 60;
	gRetryAt = gTick + 6;
	gSeenAt = 0;
	syslog(LOGN, "AspireSMC: AirPods: they were connected by itself and another device plays on them, so the link is "
		"closed; connecting by itself waits %d min, or until sound plays here for 6 s or Connect is chosen", m);
}
void pods_tick(void) {
	gTick++;
	if (gStrHold >= 0) {                           /* adaptive7b: the debounced level */
		int v = gStrHold;
		gStrHold = -1;
		if (gCh && gS.link == 2) {
			gStrAt = 0;
			command(PODS_CMD_STRENGTH, v);
		}
	}
	ownTick();
	hoTick();                                      /* pods-handoff */
	sigTick();
	playerLaunchTick();                            /* r1529y */
	bbTick();                                      /* r1529y */
	if (!gInit) {
		gInit = 1;
		blank(&gS, 0);
		if (!C("IOBluetoothDevice"))
			dlopen("/System/Library/Frameworks/IOBluetooth.framework/IOBluetooth", 1);
#ifdef __i386__
		/* 3.3: 10.4 too (no objc_allocateClassPair there: the class is made the Objective-C 1 way, mon_objc1.h) */
		int v2 = objc_allocateClassPair != 0;
		id cls = !C("IOBluetoothDevice") ? 0 : v2 ? objc_allocateClassPair(C("NSObject"), "AcerPodsLink", 0) :
			(id)mon_objc1_class((void *)C("NSObject"), "AcerPodsLink");
#define PODS_ADD(c, n, f, t) do { if (v2) class_addMethod(c, S(n), (void (*)(void))(f), t); \
		else mon_objc1_method((void *)(c), (void *)S(n), (void *)(f), t); } while (0)
#define PODS_LEN "L"
#else
		id cls = C("IOBluetoothDevice") ? objc_allocateClassPair(C("NSObject"), "AcerPodsLink", 0) : 0;
#define PODS_ADD(c, n, f, t) class_addMethod(c, S(n), (void (*)(void))(f), t)
#define v2 1
#define PODS_LEN "Q"
#endif
		if (cls) {
			PODS_ADD(cls, "l2capChannelOpenComplete:status:", dOpenP, "v@:@i");
			PODS_ADD(cls, "l2capChannelClosed:", dClosedP, "v@:@");
			PODS_ADD(cls, "l2capChannelData:data:length:", dDataP, "v@:@^v" PODS_LEN);
			PODS_ADD(cls, "l2capChannelWriteComplete:refcon:status:", dWroteP, "v@:@^vi");
			PODS_ADD(cls, "podsChannel:", avNote, "v@:@");                 /* pods20 */
			PODS_ADD(cls, "podsChannel:channel:", avNoteCh, "v@:@@");
			PODS_ADD(cls, "connectionComplete:status:", dConnP, "v@:@i");   /* 2.9.4 */
			if (v2)
				objc_registerClassPair(cls);
			gDel = m0(m0(cls, "alloc"), "init");
		}
#undef PODS_ADD
#undef PODS_LEN
#ifndef __i386__
#undef v2
#endif
		if (!gDel) {
			gS.link = -1;
			syslog(LOGN, "AspireSMC: AirPods: IOBluetooth is not available, no AirPods control");
		}
		gRetryAt = 8;                              /* let the login settle */
		if (prefGetNum(APPID, "PrefsKept", 0) != 1)  /* pods7: a key nothing removes, so removing the last other key
		                                              never leaves an empty domain that cfprefsd deletes with its plist */
			prefSetNum(APPID, "PrefsKept", 1, 0);
		{   /* round 2: "kicks time" from the last day */
			char kb[32];
			int kn = 0, kt = 0;
			if (prefGetStr(APPID, "PodsKicks", kb, sizeof(kb))) {
				const char *q = num(kb, &kn);
				if (*q == ' ') num(q + 1, &kt);
				long age = (long)time(0) - kt;
				if (kn > 0 && kn < 100 && age >= 0 && age < 86400)
					gKicks = kn;
			}
		}
		{   /* 2.9.8: the 2.9.3 bit pools (64 at most: crackle on this BCM2045) were written only when the box was ticked,
			   so 2.9.4's lower values never reached a system that had them (10.9.5, 26 Nov logs: 48 / 48 / 53 / 64) */
			static const int old[4] = {48, 48, 53, 64};
			int same = 1;
			for (int i = 0; i < 4; i++)
				if (prefGetNum("com.apple.BluetoothAudioAgent", kQ[i], -1) != old[i]) same = 0;
			if (same) {
				for (int i = 0; i < 4; i++)
					prefSetNum("com.apple.BluetoothAudioAgent", kQ[i], kQv[i], 0);
				syslog(LOGN, "AspireSMC: AirPods: Bluetooth sound bit pool 48 - 64 (2.9.3) changed to 40 - 53");
			}
		}
	}
	{   /* a command from the pane: "sequence command value".
		   r1529r: acted on when the whole line differs from the last one seen, so an older pane's sequence 0 still
		   works once per new command / value; the answer goes to PodsCmdAck = "<sequence> <status>": ok, failed, queued
		   (a setting while they are not connected: kept, the last value of each setting, and sent once they are, then
		   "ok" / "failed" with the same sequence), not-connected (Next Noise Mode while not connected, or a queued
		   setting 30 min old). Without IOBluetooth a setting stays queued until it is 30 min old. */
		static char last[48];
		char b[48];
		int seq = 0, cmd = 0, v = 0;
		if (prefGetStr(APPID, "PodsCmd", b, sizeof(b))) {
			if (gHaveSeq && strcmp(b, last)) {
				const char *p = num(b, &seq);
				if (*p == ' ') p = num(p + 1, &cmd);
				if (*p == ' ') num(p + 1, &v);
				static const char *const st[3] = {"ok", "not-connected", "failed"};
				char a[48];
				int r = command(cmd, v);
				if (r == 1 && cmd >= 1 && cmd < PODS_CMD_CONNECT) {
					gPendOn[cmd] = 1;
					gPendV[cmd] = v;
					gPendSeq = seq;
					gPendAt = gTick;
					snprintf(a, sizeof(a), "%d queued", seq);
					syslog(LOGN, "AspireSMC: AirPods: command %d = %d from the pane: not connected, sent when they connect", cmd, v);
				} else
					snprintf(a, sizeof(a), "%d %s", seq, st[r < 0 || r > 2 ? 2 : r]);
				prefSetStr(APPID, "PodsCmdAck", a);
				gAckSeq = seq;
			}
			snprintf(last, sizeof(last), "%s", b);
		}
		gHaveSeq = 1;                              /* whatever was queued before this start is not replayed */
	}
	if (!gDel) {
		publish();
		return;
	}
	if (gCh) {
		if (gDev && !((BOOL (*)(id, SEL))objc_msgSend)(gDev, S("isConnected"))) {
			syslog(LOGN, "AspireSMC: AirPods: disconnected (%s)", lossWhy());
			if (!gBtOff)
				btWatch();                         /* r1529v */
			if (gPlayed && pods_discpause_get()) { /* 2.9.8, second round */
				gDiscAt = gTick + 2;
				gDiscUnasked = 1;                  /* r1529s: resumeTick may carry on when they come back */
			}
			drop(0);
		} else if (gS.link == 1 && gTick - gOpenAt > 25) {
			gFails++;                              /* 3.3 */
			syslog(LOGN, "AspireSMC: AirPods: control channel did not open in 25 s; next try in %d s", atLeast(30, backoff()));
			gS.err = -2;
			drop(3);
			gRetryAt = gTick + atLeast(30, backoff());
		} else if (gS.link == 2 && gWriteErr && gTick - gRxAt > 10) {
			/* 3.3: the stack says a write failed and nothing has come in for 10 s: the channel is gone, open a new one */
			syslog(LOGN, "AspireSMC: AirPods: a write to the control channel failed (0x%x) and nothing came back; reopening it",
				gWriteErr);
			gFails++;
			gWriteErr = 0;
			drop(0);
			gRetryAt = gTick + backoff();
		} else if (gStage == 1 && gS.link == 2)
			sendSetup();                           /* no answer to the handshake within a second: go on anyway */
		else if (gS.link == 2) {
			if (gWriteErr && gTick - gRxAt <= 10)
				gWriteErr = 0;                     /* 3.3: still answering: a write the stack gave up on, nothing more */
			if (gTick - gOkAt == 5)                /* pods20: the bundles' settings file never had these */
				syslog(LOGN, "AspireSMC: AirPods: settings here: full volume %d, limit %d, last volume %d, stem %d (%d %d %d), "
					"ear pause %d, ear route %d, back %d, connect %d, wake %d, hand off %d, keep mic %d, quality %d",
					pods_fullvol_can() ? pods_fullvol_get() : -1, pods_vollimit_get(), prefGetNum(APPID, "PodsVolHere", -1),
					pods_stem_get(), pods_stemact_get(1), pods_stemact_get(2), pods_stemact_get(3), pods_earpause_get(),
					pods_earroute_get(), pods_backout_get(), pods_auto_get(), pods_wakeconnect_get(), pods_handoff_get(),
					pods_keepmic_get(), pods_quality_get());
			if (gTick - gOkAt == 25)
				legacyAudio();                     /* pods8: 10.5 / 10.6 */
			if (gLegStereo == 1 && gLegAt && (gTick - gLegAt == 6 || gTick - gLegAt == 20))
				legacyConfirm(gTick - gLegAt == 20);   /* pods10 */
			if (gLegHeard == 1)
				legacyHeard();
			legKeep();                             /* pods22, before legacyWatch: it clears its flags */
			legacyWatch();                         /* pods11c */
			if (gFails && gTick - gOkAt >= 300)
				gFails = 0;                        /* up 5 min: the back-off starts afresh next time */
			/* pods-handoff (3 Dec 04:15: a connection that got batteries and ears only, no mode, no model, and went at
			   30 s): 6 s in with neither, the feature flags and the notification request are sent once more */
			if (gTick - gOkAt == 6 && !gS.mode && !gS.model[0]) {
				sendSetup();
				syslog(LOGN, "AspireSMC: AirPods: no settings from them 6 s in; set-up sent again");
			}
			/* 3.3: 5 min with nothing from the AirPods (they send on every change, so a quiet link is normal for a while):
			   ask for the notifications again, which they answer with the battery and the ears. Two such asks without an
			   answer (10 min of silence, while a worn pod's battery goes down every few minutes) and no sound playing to
			   them: the channel is stale, open a new one (never while they play: a reopen then can crackle). */
			if (gTick - gRxAt >= 300 && gTick - gProbeAt >= 300) {
				static const uint8_t rn[10] = {4, 0, 4, 0, 0x0F, 0, 0xFF, 0xFF, 0xFF, 0xFF};
				sendPkt(rn, 10);
				gProbeAt = gTick;
				if (!gRxQuiet++)
					syslog(LOGN, "AspireSMC: AirPods: nothing from them for 5 min, notifications asked again");
			} else if (gRxQuiet >= 2 && gProbeAt > gRxAt && gTick - gProbeAt == 45 && !gPlayed) {
				syslog(LOGN, "AspireSMC: AirPods: no answer on the control channel in 10 min; reopening it");
				gFails++;
				gRxQuiet = 0;
				drop(0);
				gRetryAt = gTick + backoff();
			}
			if (gRxAt > gProbeAt)
				gRxQuiet = 0;
		}
	} else if (gTick >= gRetryAt && gTick % 3 == 0) {
		scan();
		if (!gCh && gS.link == 0)
			autoConnect();
	}
	playBack();                                    /* pods23 */
	if (gCh && gS.link == 2 && !gBackDone && gSeenAt && gTick % 3 == 0)
		backOut(gS.name, gTick - gSeenAt);         /* r1529v: the HAL listed them only after the control channel opened */
	if (gBtWatch) {                                /* r1529v: Bluetooth off and on again after an unasked drop */
		if (!gBtOff && gTick > gBtWatch)
			gBtWatch = 0;                          /* stayed on: an ordinary drop */
		else if (gTick % (gBtOff ? 5 : 3) == 0) {
			int on = btOn();
			if (!on && !gBtOff) {
				gBtOff = 1;
				gBtWatch = gTick + 600;            /* off: watched for 10 min at most */
				syslog(LOGN, "AspireSMC: AirPods: Bluetooth went off with their link; they are looked for when it is back on");
			} else if (on && gBtOff) {
				gBtWatch = gBtOff = 0;
				gAutoHold = gShortLoss = 0;        /* the radio ended the link, not the AirPods */
				holdSet(0, gUnworn);               /* r1529y */
				if (pods_wakeconnect_get() && !gCh && gS.link != 2 && !gUnworn) {
					gWakeTries = 2;
					gWakeAt = gTick + 8;
					gWakeWhy = "after Bluetooth came back on";
				}
				syslog(LOGN, "AspireSMC: AirPods: Bluetooth is back on%s", gWakeTries ? "; looking for them in 8 s" : "");
			} else if (gBtOff && gTick > gBtWatch)
				gBtWatch = gBtOff = 0;
		}
	}
	if (gWakeTries && gTick >= gWakeAt) {          /* 3.3: connected when it went to sleep: page them after waking */
		if (gCh || gS.link == 2 || gS.link == 1)
			gWakeTries = 0;
		else {
			gWakePage = 1;
			int r = pageOne(gWakeWhy);
			if (r)
				gWakePage = 0;                     /* 1: connected already; -1: none to page */
			gWakeTries = r ? 0 : gWakeTries - 1;
			gWakeAt = gTick + 30;
		}
	}
	if (gS.link == 2) {                            /* 3.3: what the "disconnected" notice and the log line show */
		for (int k = 0; k < 3; k++)
			if (gS.batt[k] >= 0) {
				gSessBatt[k] = gS.batt[k];
				if (gSessBatt0[k] < 0)
					gSessBatt0[k] = gS.batt[k];   /* r1529r */
			}
		if (gS.name[0])
			snprintf(gSessName, sizeof(gSessName), "%s", shown());
		if (gS.ear[0] == 0 || gS.ear[1] == 0)
			gSessWorn++;
	}
	pendTick();                                    /* r1529r */
	if (gS.link == 2) {
		lowBattery();
		chargedNote();                             /* 3.3.1 */
		keepMic();                                 /* 3.3.2 */
		connNote();                                /* 2.9.8 */
	}
	budOut();                                      /* r1529v */                                              /* r1529r: gLowSaid is no longer reset when the link goes */
	chargeTick();
	wornTick();                                    /* 2.9.8, second round */
	drainTick();
	outTick();
	avTick();                                      /* pods20: their own volume */
	sysTick();                                     /* pods21: the same where the system sets it */
	bpTick();                                      /* r1529t: bit pool cap while 2.4 GHz Wi-Fi is busy */
	discTick();
	resumeTick();                                  /* r1529s */
	modeTick();
	if (gDuckFrom >= 0 && gTick - gDuckAt > 20)
		unduck();                                  /* r1529u: also after the channel went (waits out aud_calming) */
	earTick();                                     /* r1529y */
	if (gEarRouteAt && gTick >= gEarRouteAt) {
		int w = 0;
		gEarRouteAt = 0;
		if (gCh && gS.link == 2 && !aud_calming())
			w = earRoute(0);
		if (w > 0 && gTick < gEarRouteBy)
			gEarRouteAt = gTick + w;                /* audio7: the output has not held 10 s yet */
		else if (w > 0) {
			syslog(LOGN, "AspireSMC: AirPods: put in, but the sound output did not settle in 30 s; it was left as it is");
			gEarKey = 0;                           /* audio7: no Play on the speakers */
		}
		if (gEarKey && !gEarRouteAt) {
			gEarKey = 0;
			if (gWePaused) {
				if (playerTell(gWePaused, 1))      /* r1529u2: the player itself, no media key */
					syslog(LOGN, "AspireSMC: AirPods: back in, %s playing again", playerName(gWePaused));
				gWePaused = 0;
			}
		}
	}
	for (int k = 0; k < 3; k++)                    /* 2.8.1: a held battery / ear reading that did not come back */
		if (gBattGone[k] && gTick > gBattGone[k]) { gBattGone[k] = 0; gS.batt[k] = -1; gS.chg[k] = 0; }
	if (gEarGone && gTick > gEarGone) { gEarGone = 0; gS.ear[0] = gS.ear[1] = -1; }
	if (gS.link == 2 && !gLink2At) {
		gLink2At = gTick;
		if (gHoldWall > 0 || gUnworn)
			holdSet(0, 0);                         /* r1529y: connected: no wait left */
	}
	if (gS.link == 2 && gLink2At && (gTick - gLink2At == 3 || gTick - gLink2At == 15 ||
		gTick - gLink2At == 60) && gS.batt[0] < 0 && gS.batt[1] < 0 &&
		gS.batt[2] < 0) {                          /* 3.3: and once more at 60 s */
		static const uint8_t rn[10] = {4, 0, 4, 0, 0x0F, 0, 0xFF, 0xFF, 0xFF, 0xFF};   /* 2.9.5: no battery yet: ask again */
		sendPkt(rn, 10);
		syslog(LOGN, "AspireSMC: AirPods: no battery report in %d s, notifications asked again", gTick - gLink2At);
	}
	if (gS.link != 2) { gLink2At = 0; gBattGone[0] = gBattGone[1] = gBattGone[2] = gEarGone = 0; }
	gDirty = 0;
	publish();                                     /* 2.8.1: always (publish() itself rate-limits the heartbeat) */
}
