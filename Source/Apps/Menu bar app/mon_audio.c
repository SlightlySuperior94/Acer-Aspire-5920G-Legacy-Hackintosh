/* mon_audio.c - see mon_audio.h */
#include "mon_audio.h"

/* ---- CoreAudio HAL (CoreAudio.framework, AudioHardware.h; all 10.4+) ---- */
typedef struct { uint32_t sel, scope, el; } AOPA;
extern int AudioObjectGetPropertyData(uint32_t obj, const AOPA *a, uint32_t qsize, const void *q, uint32_t *size, void *out);
extern int AudioObjectSetPropertyData(uint32_t obj, const AOPA *a, uint32_t qsize, const void *q, uint32_t size, const void *in);
extern int AudioObjectGetPropertyDataSize(uint32_t obj, const AOPA *a, uint32_t qsize, const void *q, uint32_t *size);
extern Boolean AudioObjectHasProperty(uint32_t obj, const AOPA *a);
extern int AudioObjectIsPropertySettable(uint32_t obj, const AOPA *a, Boolean *settable);
extern kern_return_t IOServiceOpen(io_object_t service, uint32_t owningTask, uint32_t type, uint32_t *connect);
extern kern_return_t IOServiceClose(uint32_t connect);
extern kern_return_t IOConnectCallStructMethod(uint32_t connect, uint32_t selector, const void *in, size_t inCnt, void *out, size_t *outCnt);
#ifdef __i386__
/* 2.8, the 32-bit build (10.4 / 10.5): vm_address_t is 32 bits; the AudioObject calls and IOConnectCall*Method are
   weak (IOConnectCall*Method came with 10.5): a missing one makes that control unavailable, not the app */
typedef uint32_t mapaddr_t;
#pragma weak AudioObjectGetPropertyData
#pragma weak AudioObjectSetPropertyData
#pragma weak AudioObjectGetPropertyDataSize
#pragma weak AudioObjectHasProperty
#pragma weak AudioObjectIsPropertySettable
#pragma weak AudioObjectAddPropertyListener
#pragma weak AudioObjectRemovePropertyListener
#pragma weak IOConnectCallStructMethod
#pragma weak IOConnectCallScalarMethod
#else
typedef uint64_t mapaddr_t;
#endif
extern kern_return_t IOConnectMapMemory(uint32_t connect, uint32_t type, uint32_t task, mapaddr_t *address, mapaddr_t *size, uint32_t options);
extern kern_return_t IOConnectUnmapMemory(uint32_t connect, uint32_t type, uint32_t task, mapaddr_t address);

#define FCC(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))
#define SC_GLOBAL FCC('g', 'l', 'o', 'b')
#define SC_IN     FCC('i', 'n', 'p', 't')
#define SC_OUT    FCC('o', 'u', 't', 'p')
#define SC_THRU   FCC('p', 't', 'r', 'u')
#define P_DEVICES FCC('d', 'e', 'v', '#')
#define P_DEF_OUT FCC('d', 'O', 'u', 't')
#define P_DEF_IN  FCC('d', 'I', 'n', ' ')
#define P_SYS_OUT FCC('s', 'O', 'u', 't')
#define P_NAME    FCC('l', 'n', 'a', 'm')
#define P_STREAMS FCC('s', 't', 'm', '#')
#define P_VOLUME  FCC('v', 'o', 'l', 'm')
#define P_VOL_DB  FCC('v', 'o', 'l', 'd')
#define P_DB_RANGE FCC('v', 'd', 'b', '#')       /* shots7f P13: kAudioDevicePropertyVolumeRangeDecibels */
#define P_MUTE    FCC('m', 'u', 't', 'e')
#define P_PAN     FCC('s', 'p', 'a', 'n')
#define P_STEREO  FCC('d', 'c', 'h', '2')
#define P_SOURCE  FCC('s', 's', 'r', 'c')
#define P_SOURCES FCC('s', 's', 'c', '#')
#define P_SRCNAME FCC('l', 's', 'c', 'n')
#define P_RATE    FCC('n', 's', 'r', 't')
#define P_RATES   FCC('n', 's', 'r', '#')
#define P_THRU    FCC('t', 'h', 'r', 'u')
#define SYS_OBJ 1u

static uint32_t scopeOf(int input) { return input ? SC_IN : SC_OUT; }
static int has(uint32_t o, uint32_t sel, uint32_t scope, uint32_t el) {
	AOPA a = {sel, scope, el};
#ifdef __i386__
	if (!AudioObjectHasProperty || !AudioObjectGetPropertyData || !AudioObjectSetPropertyData ||
	    !AudioObjectGetPropertyDataSize || !AudioObjectIsPropertySettable)
		return 0;
#endif
	return o && AudioObjectHasProperty(o, &a);
}
static int settable(uint32_t o, uint32_t sel, uint32_t scope, uint32_t el) {
	AOPA a = {sel, scope, el};
	Boolean b = 0;
	return has(o, sel, scope, el) && AudioObjectIsPropertySettable(o, &a, &b) == 0 && b;
}
static int get(uint32_t o, uint32_t sel, uint32_t scope, uint32_t el, void *out, uint32_t size) {
	AOPA a = {sel, scope, el};
	uint32_t n = size;
	if (!has(o, sel, scope, el))
		return -1;
	return AudioObjectGetPropertyData(o, &a, 0, 0, &n, out) == 0 && n == size ? 0 : -1;
}
static int set(uint32_t o, uint32_t sel, uint32_t scope, uint32_t el, const void *in, uint32_t size) {
	AOPA a = {sel, scope, el};
	if (!has(o, sel, scope, el))
		return -1;
	return AudioObjectSetPropertyData(o, &a, 0, 0, size, in);
}
/* up to max 4-byte items of an array property; returns the count */
static int getList(uint32_t o, uint32_t sel, uint32_t scope, uint32_t *out, int max) {
	AOPA a = {sel, scope, 0};
	uint32_t size = 0;
	uint32_t buf[64];
	if (!has(o, sel, scope, 0) || AudioObjectGetPropertyDataSize(o, &a, 0, 0, &size) || size < 4)
		return 0;
	if (size > sizeof(buf))
		size = sizeof(buf);
	if (AudioObjectGetPropertyData(o, &a, 0, 0, &size, buf))
		return 0;
	int n = (int)(size / 4);
	if (n > max)
		n = max;
	for (int i = 0; i < n; i++)
		out[i] = buf[i];
	return n;
}
static void cfName(CFStringRef s, char *out, size_t n) {
	out[0] = 0;
	if (s) {
		if (CFGetTypeID(s) == CFStringGetTypeID())
			CFStringGetCString(s, out, (CFIndex)n, 0x08000100);
		CFRelease(s);
	}
}
/* r1529u (10.9 coreaudiod SIGSEGV on the AirPods output queue at their disconnect): a device is touched only while
   kAudioDevicePropertyDeviceIsAlive ('livn') says it is there (a device without the property counts as alive), and not
   at all for a few seconds after aud_calm() (the AirPods' disconnect notification), while the HAL tears the Bluetooth
   device down and picks the next output. No device is read or set then, and the device listener is taken off. */
#define P_ALIVE   FCC('l', 'i', 'v', 'n')
static double gAudCalmUntil;
int aud_calming(void) { return gAudCalmUntil > 0 && CFAbsoluteTimeGetCurrent() < gAudCalmUntil; }
static int alive(uint32_t d) {
	uint32_t v = 0;
	if (!d || aud_calming())
		return 0;
	if (!has(d, P_ALIVE, SC_GLOBAL, 0))
		return 1;
	return get(d, P_ALIVE, SC_GLOBAL, 0, &v, 4) == 0 && v != 0;
}
static uint32_t defDev(int input) {
	uint32_t d = 0;
	if (aud_calming() || get(SYS_OBJ, input ? P_DEF_IN : P_DEF_OUT, SC_GLOBAL, 0, &d, 4))
		return 0;
	return alive(d) ? d : 0;
}
/* the two channels a stereo pair uses (1, 2 unless the device says otherwise) */
static void stereo(uint32_t d, uint32_t scope, uint32_t ch[2]) {
	ch[0] = 1;
	ch[1] = 2;
	uint32_t v[2];
	if (get(d, P_STEREO, scope, 0, v, 8) == 0 && v[0] && v[1]) {
		ch[0] = v[0];
		ch[1] = v[1];
	}
}
static int pct(float f) { int p = (int)(f * 100.0f + 0.5f); return p < 0 ? 0 : p > 100 ? 100 : p; }

static void readSide(AudSide *s, int input) {
	uint32_t scope = scopeOf(input), all[32], d = defDev(input);
	memset(s, 0, sizeof(*s));
	s->cur = s->curSrc = -1;
	if (aud_calming())
		return;                                    /* r1529u: nothing read while a device goes away */
	int n = getList(SYS_OBJ, P_DEVICES, SC_GLOBAL, all, 32);
	for (int i = 0; i < n && s->ndev < AUD_MAXDEV; i++) {
		AOPA a = {P_STREAMS, scope, 0};
		uint32_t size = 0;
		if (!alive(all[i]) || !has(all[i], P_STREAMS, scope, 0) || AudioObjectGetPropertyDataSize(all[i], &a, 0, 0, &size) || size < 4)
			continue;
		CFStringRef nm = 0;
		get(all[i], P_NAME, SC_GLOBAL, 0, &nm, sizeof(nm));
		cfName(nm, s->devName[s->ndev], sizeof(s->devName[0]));
		if (!s->devName[s->ndev][0])
			snprintf(s->devName[s->ndev], sizeof(s->devName[0]), "Unnamed device");
		if (all[i] == d)
			s->cur = s->ndev;
		s->dev[s->ndev++] = all[i];
	}
	if (!d || s->cur < 0)
		return;
	/* ports / sources */
	uint32_t cs = 0;
	s->nsrc = getList(d, P_SOURCES, scope, s->src, AUD_MAXSRC);
	int haveCur = get(d, P_SOURCE, scope, 0, &cs, 4) == 0;
	s->srcSettable = s->nsrc > 1 && settable(d, P_SOURCE, scope, 0);
	for (int i = 0; i < s->nsrc; i++) {
		struct { void *in; uint32_t inSize; void *out; uint32_t outSize; } tr;
		CFStringRef nm = 0;
		AOPA a = {P_SRCNAME, scope, 0};
		uint32_t size = sizeof(tr);
		tr.in = &s->src[i];
		tr.inSize = 4;
		tr.out = &nm;
		tr.outSize = sizeof(nm);
		if (has(d, P_SRCNAME, scope, 0))
			AudioObjectGetPropertyData(d, &a, 0, 0, &size, &tr);
		cfName(nm, s->srcName[i], sizeof(s->srcName[0]));
		if (!s->srcName[i][0]) {
			uint32_t c = s->src[i];
			snprintf(s->srcName[i], sizeof(s->srcName[0]), "%c%c%c%c", (int)(c >> 24 & 0x7f), (int)(c >> 16 & 0x7f), (int)(c >> 8 & 0x7f), (int)(c & 0x7f));
		}
		if (haveCur && s->src[i] == cs)
			s->curSrc = i;
	}
	/* volume, balance, mute */
	uint32_t ch[2];
	float m = 0, l = 0, r = 0;
	stereo(d, scope, ch);
	int hm = get(d, P_VOLUME, scope, 0, &m, 4) == 0;
	int hl = get(d, P_VOLUME, scope, ch[0], &l, 4) == 0, hr = get(d, P_VOLUME, scope, ch[1], &r, 4) == 0;
	s->channels = hl && hr ? 2 : hl ? 1 : 0;
	if (hm) {
		s->hasVol = 1;
		s->vol = pct(m);
		s->volSettable = settable(d, P_VOLUME, scope, 0);
	} else if (hl) {
		s->hasVol = 1;
		s->vol = pct(hr && r > l ? r : l);
		s->volSettable = settable(d, P_VOLUME, scope, ch[0]);
	}
	float db = 0;
	double rng[2] = {0, 0};                        /* shots7f P13: a real dB scale only (AirPods report 0 dB, no range) */
	if (get(d, P_VOL_DB, scope, hm ? 0 : ch[0], &db, 4) == 0 && get(d, P_DB_RANGE, scope, hm ? 0 : ch[0], rng, sizeof(rng)) == 0 &&
	    rng[0] < rng[1]) {
		s->hasDb = 1;
		s->db = db;
	}
	float pan = 0.5f;
	if (get(d, P_PAN, scope, 0, &pan, 4) == 0) {
		s->hasBal = 1;
		s->bal = (int)((pan - 0.5f) * 200.0f + (pan >= 0.5f ? 0.5f : -0.5f));
	} else if (hl && hr && settable(d, P_VOLUME, scope, ch[0]) && settable(d, P_VOLUME, scope, ch[1])) {
		float top = l > r ? l : r;
		s->hasBal = 1;
		s->bal = top > 0.001f ? (int)((r - l) / top * 100.0f) : 0;
	}
	uint32_t mu = 0;
	if (get(d, P_MUTE, scope, 0, &mu, 4) == 0 || get(d, P_MUTE, scope, ch[0], &mu, 4) == 0) {
		s->hasMute = 1;
		s->mute = mu != 0;
	}
	/* sample rates (a range that is not a single rate offers the common ones inside it) */
	double cur = 0;
	if (get(d, P_RATE, SC_GLOBAL, 0, &cur, 8) == 0)
		s->curRate = (int)(cur + 0.5);
	{
		AOPA a = {P_RATES, SC_GLOBAL, 0};
		struct { double lo, hi; } rg[16];
		uint32_t size = sizeof(rg);
		static const int common[] = {44100, 48000, 88200, 96000, 176400, 192000};
		if (has(d, P_RATES, SC_GLOBAL, 0) && AudioObjectGetPropertyData(d, &a, 0, 0, &size, rg) == 0)
			for (uint32_t i = 0; i < size / sizeof(rg[0]); i++)
				for (int c = 0; c < 6; c++) {
					int dup = 0;
					if (common[c] < rg[i].lo - 0.5 || common[c] > rg[i].hi + 0.5)
						continue;
					for (int k = 0; k < s->nrate; k++)
						dup |= s->rate[k] == common[c];
					if (!dup && s->nrate < AUD_MAXRATE)
						s->rate[s->nrate++] = common[c];
				}
		for (int i = 1; i < s->nrate; i++)           /* ascending */
			for (int k = i; k > 0 && s->rate[k] < s->rate[k - 1]; k--) {
				int t = s->rate[k];
				s->rate[k] = s->rate[k - 1];
				s->rate[k - 1] = t;
			}
		s->rateSettable = s->nrate > 1 && settable(d, P_RATE, SC_GLOBAL, 0);
	}
	if (input) {
		uint32_t t = 0;
		if (get(d, P_THRU, SC_THRU, 0, &t, 4) == 0 || get(d, P_THRU, SC_IN, 0, &t, 4) == 0) {
			s->hasThru = 1;
			s->thru = t != 0;
		}
	}
}

static int classLoaded(const char *cls) {
	io_object_t o = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching(cls));
	if (o)
		IOObjectRelease(o);
	return o != 0;
}

void aud_read(AudState *s) {
	readSide(&s->out, 0);
	readSide(&s->in, 1);
	s->applehda = classLoaded("AppleHDADriver");
	s->voodoohda = classLoaded("VoodooHDADevice");
}

int aud_set_default(int input, uint32_t dev) {
	if (!alive(dev))
		return -1;                                 /* r1529u: never a device that is going (or while one goes) */
	int r = set(SYS_OBJ, input ? P_DEF_IN : P_DEF_OUT, SC_GLOBAL, 0, &dev, 4);
	if (!input && r == 0)
		set(SYS_OBJ, P_SYS_OUT, SC_GLOBAL, 0, &dev, 4);   /* alerts follow, as in the Sound pane */
	return r;
}

int aud_set_source(int input, uint32_t src) {
	return set(defDev(input), P_SOURCE, scopeOf(input), 0, &src, 4);
}

/* per-channel devices: v = the louder channel, the other keeps its share (the balance) */
static int setPair(uint32_t d, uint32_t scope, float top, int bal) {
	uint32_t ch[2];
	stereo(d, scope, ch);
	float l = top, r = top;
	if (bal > 0)
		l = top * (float)(100 - bal) / 100.0f;
	if (bal < 0)
		r = top * (float)(100 + bal) / 100.0f;
	int a = set(d, P_VOLUME, scope, ch[0], &l, 4);
	int b = set(d, P_VOLUME, scope, ch[1], &r, 4);
	return a == 0 || b == 0 ? 0 : a;
}

int aud_set_volume(int input, int p) {
	uint32_t d = defDev(input), scope = scopeOf(input);
	float v = (float)(p < 0 ? 0 : p > 100 ? 100 : p) / 100.0f;
	if (!d)
		return -1;
	if (has(d, P_VOLUME, scope, 0))
		return set(d, P_VOLUME, scope, 0, &v, 4);
	AudSide s;
	readSide(&s, input);
	return setPair(d, scope, v, s.hasBal ? s.bal : 0);
}

/* pods20: the default output's volume, 0 - 100, -1 when it has none (two or three property reads, for once a second) */
int aud_vol_get(void) {
	uint32_t d = defDev(0), ch[2];
	float m = 0, r = 0;
	if (!d)
		return -1;
	if (get(d, P_VOLUME, scopeOf(0), 0, &m, 4) == 0)
		return pct(m);
	stereo(d, scopeOf(0), ch);
	int a = get(d, P_VOLUME, scopeOf(0), ch[0], &m, 4), b = get(d, P_VOLUME, scopeOf(0), ch[1], &r, 4);
	return a && b ? -1 : pct(b == 0 && r > m ? r : m);
}

int aud_set_balance(int input, int bal) {
	uint32_t d = defDev(input), scope = scopeOf(input);
	if (!d)
		return -1;
	bal = bal < -100 ? -100 : bal > 100 ? 100 : bal;
	if (has(d, P_PAN, scope, 0)) {
		float pan = 0.5f + (float)bal / 200.0f;
		return set(d, P_PAN, scope, 0, &pan, 4);
	}
	uint32_t ch[2];
	float l = 0, r = 0;
	stereo(d, scope, ch);
	if (get(d, P_VOLUME, scope, ch[0], &l, 4) || get(d, P_VOLUME, scope, ch[1], &r, 4))
		return -1;
	return setPair(d, scope, l > r ? l : r, bal);
}

int aud_set_mute(int input, int on) {
	uint32_t d = defDev(input), scope = scopeOf(input), v = on ? 1 : 0, ch[2];
	if (!d)
		return -1;
	if (has(d, P_MUTE, scope, 0))
		return set(d, P_MUTE, scope, 0, &v, 4);
	stereo(d, scope, ch);
	int a = set(d, P_MUTE, scope, ch[0], &v, 4);
	int b = set(d, P_MUTE, scope, ch[1], &v, 4);
	return a == 0 || b == 0 ? 0 : a;
}

int aud_set_rate(int input, int hz) {
	double r = (double)hz;
	return set(defDev(input), P_RATE, SC_GLOBAL, 0, &r, 8);
}

int aud_set_thru(int on) {
	uint32_t d = defDev(1), v = on ? 1 : 0;
	if (has(d, P_THRU, SC_THRU, 0))
		return set(d, P_THRU, SC_THRU, 0, &v, 4);
	return set(d, P_THRU, SC_IN, 0, &v, 4);
}

/* ---- VoodooHDA user client ---- */
#pragma pack(push, 1)
typedef struct { uint8_t mixId, value; char name[32]; uint8_t enabled, non[5]; } VhMix;                 /* 40 bytes */
typedef struct { char name[32]; VhMix mix[VH_MIX]; uint8_t numChannels, vectorize, useStereo, noiseLevel, stereoBase, empty[3]; } VhChan;   /* 1040 */
#pragma pack(pop)
typedef char vh_size_check[sizeof(VhChan) == 1040 ? 1 : -1];
#define VH_CHANNEL_NAMES 0x3000
#define VH_SET_MIXER 0x40
#define VH_SET_MATH 0x60

static uint32_t vhOpen(void) {
	io_object_t o = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("VoodooHDADevice"));
	uint32_t c = 0;
	if (!o)
		return 0;
	if (IOServiceOpen(o, mach_task_self_, 0, &c))
		c = 0;
	IOObjectRelease(o);
	return c;
}

void vh_read(VhState *s) {
	memset(s, 0, sizeof(*s));
	uint32_t c = vhOpen();
	if (!c)
		return;
	mapaddr_t addr = 0, size = 0;
	if (IOConnectMapMemory(c, VH_CHANNEL_NAMES, mach_task_self_, &addr, &size, 0x1 | 0x1000) == 0 && addr) {   /* anywhere, read-only */
		if (size >= sizeof(VhChan)) {
			const VhChan *ci = (const VhChan *)(uintptr_t)addr;
			int total = (int)(size / sizeof(VhChan));
			int n = ci[0].numChannels;
			if (n <= 0 || n > total)
				n = total;
			if (n > VH_MAXCH)
				n = VH_MAXCH;
			s->present = 1;
			s->nch = n;
			for (int i = 0; i < n; i++) {
				memcpy(s->chName[i], ci[i].name, 32);
				s->chName[i][32] = 0;
				for (int k = 0; k < VH_MIX; k++) {
					s->mix[i][k].id = ci[i].mix[k].mixId;
					s->mix[i][k].value = ci[i].mix[k].value > 100 ? 100 : ci[i].mix[k].value;
					s->mix[i][k].enabled = ci[i].mix[k].enabled != 0;
					memcpy(s->mix[i][k].name, ci[i].mix[k].name, 32);
					s->mix[i][k].name[32] = 0;
				}
				s->noise[i] = ci[i].noiseLevel & 15;
				s->base[i] = ci[i].stereoBase & 15;
				s->vectorize[i] = ci[i].vectorize != 0;
				s->stereo[i] = ci[i].useStereo != 0;
			}
		}
		IOConnectUnmapMemory(c, VH_CHANNEL_NAMES, mach_task_self_, addr);
	}
	IOServiceClose(c);
}

/* voodoo1 (Voodoo study P6): the text VoodooHDA keeps from its start (codec, pins, paths, volume controls), its message
   buffer 0x2000, mapped read-only. Bytes copied, 0 = none kept. */
int vh_report(char *o, size_t n) {
	uint32_t c = vhOpen();
	size_t k = 0;
	if (!c)
		return 0;
	mapaddr_t addr = 0, size = 0;
	if (IOConnectMapMemory(c, 0x2000, mach_task_self_, &addr, &size, 0x1 | 0x1000) == 0 && addr) {
		const char *s = (const char *)(uintptr_t)addr;
		for (size_t i = 0; i < size && s[i] && k + 1 < n; i++)
			o[k++] = s[i] == '\n' || s[i] == '\t' || (s[i] >= 32 && s[i] < 127) ? s[i] : '?';
		IOConnectUnmapMemory(c, 0x2000, mach_task_self_, addr);
	}
	IOServiceClose(c);
	o[k] = 0;
	return (int)k;
}

static int vhAction(uint8_t action, uint8_t ch, uint8_t dev, uint8_t val) {
	uint32_t c = vhOpen();
	if (!c)
		return -1;
	uint8_t in[4] = {action, ch, dev, val};
	uint32_t out = 0;
	size_t outSize = sizeof(out);
#ifdef __i386__
	if (!IOConnectCallStructMethod) {              /* voodoo-104 (shots7f D): 10.4's call */
		mon_oldStructFn f = mon_old_struct();
		uint32_t on = sizeof(out);
		int r0 = f ? f(c, 0, sizeof(in), &on, in, &out) : -1;
		IOServiceClose(c);
		return r0;
	}
#endif
	int r = IOConnectCallStructMethod(c, 0, in, sizeof(in), &out, &outSize);
	IOServiceClose(c);
	return r;
}

int vh_set_mixer(int ch, int mixId, int value) {
	return vhAction(VH_SET_MIXER, (uint8_t)ch, (uint8_t)mixId, (uint8_t)(value < 0 ? 0 : value > 100 ? 100 : value));
}

int vh_set_math(int ch, int vectorize, int stereo, int noise, int base) {
	return vhAction(VH_SET_MATH, (uint8_t)ch, (uint8_t)((vectorize ? 1 : 0) | (stereo ? 2 : 0)), (uint8_t)((noise & 15) | ((base & 15) << 4)));
}

const char *vh_mixer_title(const char *oss) {
	static const char *const map[][2] = {
		{"vol", "Master"}, {"bass", "Bass"}, {"treble", "Treble"}, {"synth", "Synth"}, {"pcm", "PCM"}, {"speaker", "Speaker"},
		{"line", "Line in"}, {"mic", "Microphone"}, {"cd", "CD"}, {"mix", "Input mix"}, {"pcm2", "PCM 2"}, {"rec", "Recording"},
		{"igain", "Input gain"}, {"ogain", "Output gain"}, {"line1", "Line 1"}, {"line2", "Line 2"}, {"line3", "Line 3"},
		{"dig1", "Digital 1"}, {"dig2", "Digital 2"}, {"dig3", "Digital 3"}, {"phin", "Phone in"}, {"phout", "Phone out"},
		{"video", "Video"}, {"radio", "Radio"}, {"monitor", "Monitor"},
	};
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
		if (!strcmp(oss, map[i][0]))
			return map[i][1];
	return oss;
}

/* ---- subwoofer through AppleALC's verb client ---- */
extern kern_return_t IOConnectCallScalarMethod(uint32_t connect, uint32_t selector, const uint64_t *in, uint32_t inCnt,
	uint64_t *out, uint32_t *outCnt);
/* a8730g-32 (24 Dec logs: the subwoofer stayed silent with its switch on): with AppleHDA loaded the codec's subsystem id
   (AFG F20) reads 106b:0700, not 1025:017e, so the 8730G got the 5920G's pins. The laptop is now known by the PCI
   subsystem of the sound controller above the codec (read only, no verb). Aspire 8730G 1025:017e = speakers 0x14,
   subwoofer 0x17 and 0x16 (which of the two is wired is unknown; an unwired pin ignores it); else the 5920G's
   0x15 / 0x16. Cached once a controller's ids have been read. */
static uint32_t getv(int nid, int v, int param);
static int pciId(io_object_t o, const char *key) {      /* a PCI id property (32 bits, little endian), -1 not there */
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = k ? IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
	int x = -1;
	if (k) CFRelease(k);
	if (v && CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)v) >= 2) {
		const uint8_t *b = CFDataGetBytePtr((CFDataRef)v);
		x = b[0] | b[1] << 8;
	}
	if (v) CFRelease(v);
	return x;
}
static int hdaIs8730(void) {                     /* 1 / 0; -1 = no controller read (yet) */
	io_object_t it = 0, o;
	int is = -1;
	if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("ALCUserClientProvider"), &it) != 0 || !it)
		return -1;
	while ((o = IOIteratorNext(it)) != 0) {
		for (int up = 0; o && up < 12; up++) {
			io_object_t par = 0;
			int ven = pciId(o, "subsystem-vendor-id"), dev = pciId(o, "subsystem-id");
			if (ven >= 0 && dev >= 0) {
				if (is != 1)
					is = ven == 0x1025 && dev == 0x017E;
				break;
			}
			if (IORegistryEntryGetParentEntry(o, "IOService", &par) != 0)
				par = 0;
			IOObjectRelease(o);
			o = par;
		}
		if (o)
			IOObjectRelease(o);
	}
	IOObjectRelease(it);
	return is;
}
static int pinIs8730(void) {
	static int c = -1;
	if (c < 0)
		c = hdaIs8730();
	return c == 1;
}
#define PIN_SPK (pinIs8730() ? 0x14 : 0x15)
#define PIN_SUB (pinIs8730() ? 0x17 : 0x16)
#define PIN_SUB2 (pinIs8730() ? 0x16 : 0)        /* a8730g-32: gets every write PIN_SUB gets; 0 = none */
static uint32_t gAlc;                            /* connection, opened once */
static int gAlcAddr = -1, gAlcCodecs;            /* 2.8.3: its codec address (IOHDACodecAddress); codecs on the link */
static int gAlcFixed;                            /* 2.8.3: the codec dump walks the codecs: verb() uses gAlc as it is */

/* 2.8.3 (21 Nov 05:40 log: a whole boot of "subwoofer: codec not usable (vendor 14f12c06 ...)" and a codec dump of
   0 nodes): AppleALC puts an ALCUserClientProvider on every codec of the HDA link - on the 5920G the ALC888 (address
   0) and the Conexant modem codec (14f1:2c06, address 1) - and IOServiceGetMatchingService returned either one.
   The connection kept is the one whose codec has an audio function group (a modem codec's is type 2); none: the
   first that opens. */
static int rawVerb(uint32_t c, int nid, int v, int param, uint32_t *resp) {
	uint64_t in[3] = {(uint64_t)nid, (uint64_t)v, (uint64_t)param}, out = 0;
	uint32_t n = 1;
#ifdef __i386__
	if (!IOConnectCallScalarMethod)
		return -1;
#endif
	if (IOConnectCallScalarMethod(c, 0, in, 3, &out, &n))
		return -1;
	*resp = (uint32_t)out;
	return 0;
}
static int audioCodec(uint32_t c) {              /* 1 = this codec has an audio function group */
	uint32_t sub = 0, t = 0;
	if (rawVerb(c, 0, 0xF00, 4, &sub) || sub == 0xFFFFFFFFu)
		return 0;
	int start = (int)((sub >> 16) & 0xFF), num = (int)(sub & 0xFF);
	for (int i = 0; i < num && i < 8; i++)
		if (!rawVerb(c, start + i, 0xF00, 5, &t) && (t & 0xFF) == 1)
			return 1;
	return 0;
}
static int codecAddr(io_object_t o) {            /* IOHDACodecAddress of the provider's IOHDACodecDevice, -1 unknown */
	io_object_t par = 0;
	long long x = -1;
	if (IORegistryEntryGetParentEntry(o, "IOService", &par) != 0 || !par)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, "IOHDACodecAddress", kCFStringEncodingUTF8);
	CFTypeRef v = k ? IORegistryEntryCreateCFProperty(par, k, 0, 0) : 0;
	if (k) CFRelease(k);
	if (v && CFGetTypeID(v) == CFNumberGetTypeID())
		CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &x);
	if (v) CFRelease(v);
	IOObjectRelease(par);
	return x < 0 || x > 15 ? -1 : (int)x;
}
/* the nth provider (registry order) opened into *c, its codec address into *addr; 0 = no such provider */
static int alcOpenNth(int nth, uint32_t *c, int *addr) {
	io_object_t it = 0, o;
	int i = 0, got = 0;
	*c = 0;
	*addr = -1;
	if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("ALCUserClientProvider"), &it) != 0 || !it)
		return 0;
	while ((o = IOIteratorNext(it)) != 0) {
		if (i++ == nth) {
			got = 1;
			*addr = codecAddr(o);
			if (IOServiceOpen(o, mach_task_self_, 0, c))
				*c = 0;
		}
		IOObjectRelease(o);
		if (got)
			break;
	}
	IOObjectRelease(it);
	return got;
}
static int alcOpen(void) {
	if (gAlc)
		return 1;
	uint32_t c, first = 0;
	int a, firstAddr = -1, n;
	for (n = 0; n < 8 && alcOpenNth(n, &c, &a); n++) {
		if (!c)
			continue;
		if (!gAlc && audioCodec(c)) {
			gAlc = c;
			gAlcAddr = a;
		} else if (!first) {
			first = c;
			firstAddr = a;
		} else
			IOServiceClose(c);
	}
	gAlcCodecs = n;
	if (gAlc) {
		if (first)
			IOServiceClose(first);
	} else {
		gAlc = first;
		gAlcAddr = firstAddr;
	}
	return gAlc != 0;
}
/* verb: 12-bit (0x701, 0xF00 ...) with an 8-bit parameter, or 4-bit (0x2, 0x3, 0xA, 0xB) with a 16-bit one */
static int verb(int nid, int v, int param, uint32_t *resp) {
	uint64_t in[3] = {(uint64_t)nid, (uint64_t)v, (uint64_t)param}, out = 0;
	uint32_t n = 1;
#ifdef __i386__
	if (!IOConnectCallScalarMethod)
		return -1;
#endif
	if (gAlcFixed ? !gAlc : !alcOpen())
		return -1;
	if (IOConnectCallScalarMethod(gAlc, 0, in, 3, &out, &n)) {
		if (gAlcFixed)
			return -1;                           /* the codec dump's connection: left to it */
		IOServiceClose(gAlc);                    /* AppleALC reloaded / the codec went away: open again next time */
		gAlc = 0;
		return -1;
	}
	if (resp)
		*resp = (uint32_t)out;
	return 0;
}
static uint32_t getv(int nid, int v, int param) {
	uint32_t r = 0;
	return verb(nid, v, param, &r) ? 0xFFFFFFFFu : r;
}
/* entry idx of a widget's connection list (short form: four 8-bit entries per response), 0 if none */
static int connEntry(int nid, int idx) {
	uint32_t len = getv(nid, 0xF00, 0x0E);
	if (len == 0xFFFFFFFFu || (len & 0x80) || idx >= (int)(len & 0x7F))
		return 0;
	uint32_t r = getv(nid, 0xF02, idx & ~3);
	return r == 0xFFFFFFFFu ? 0 : (int)((r >> (8 * (idx & 3))) & 0xFF);
}
static int widgetType(int nid) {
	uint32_t c = getv(nid, 0xF00, 0x09);
	return c == 0xFFFFFFFFu ? -1 : (int)((c >> 20) & 0xF);    /* 0 output converter, 2 mixer, 4 pin */
}
/* the DAC behind a pin's current connection: pin -> mixer -> its first converter input */
static int dacOfMixer(int mix) {
	if (widgetType(mix) == 0)
		return mix;
	for (int i = 0; i < 4; i++) {
		int c = connEntry(mix, i);
		if (c && widgetType(c) == 0)
			return c;
	}
	return 0;
}

/* 2.8: an output amplifier on this widget (caps bit 2), and its amplifier caps (the widget's own with bit 3, else the
   function group's) */
static int hasOutAmp(int nid) {
	uint32_t c = getv(nid, 0xF00, 0x09);
	return c != 0xFFFFFFFFu && (c & 0x4);
}
static uint32_t outAmpCaps(int nid) {
	uint32_t c = getv(nid, 0xF00, 0x09);
	if (c == 0xFFFFFFFFu)
		return c;
	return (c & 0x8) ? getv(nid, 0xF00, 0x12) : getv(1, 0xF00, 0x12);
}
void sub_read(SubState *s) {
	memset(s, 0, sizeof(*s));
	if (!alcOpen() || getv(0, 0xF00, 0x00) != 0x10EC0888u)
		return;
	if (widgetType(PIN_SPK) != 4 || widgetType(PIN_SUB) != 4)
		return;
	uint32_t sel = getv(PIN_SPK, 0xF01, 0);
	int spkMix = sel == 0xFFFFFFFFu ? 0 : connEntry(PIN_SPK, (int)(sel & 0xFF));
	s->spkDac = spkMix ? dacOfMixer(spkMix) : 0;
	/* a mixer on the subwoofer pin whose DAC is not the speakers' (the last such entry: the least likely to be in use) */
	for (int i = 0; i < 8; i++) {
		int m = connEntry(PIN_SUB, i);
		if (!m)
			break;
		int d = dacOfMixer(m);
		if (d && d != s->spkDac && m != spkMix && d != 0x02 && d != 0x03) {
			s->subMix = m;
			s->subDac = d;
			s->subIdx = i;
		}
	}
	if (!s->spkDac || !s->subDac)
		return;
	/* 2.8: the volume is on the DAC where it has an amplifier, else on its mixer (ALC888: mixers 0x0c - 0x0f, 0x26) */
	s->spkAmp = hasOutAmp(s->spkDac) ? s->spkDac : spkMix;
	s->subAmp = hasOutAmp(s->subDac) ? s->subDac : s->subMix;
	uint32_t caps = outAmpCaps(s->subAmp), st = getv(s->spkDac, 0xF06, 0);
	uint32_t g = getv(s->spkAmp, 0xB, 0xA000), sg = getv(s->subAmp, 0xB, 0xA000), pc = getv(PIN_SUB, 0xF07, 0);
	if (caps == 0xFFFFFFFFu || st == 0xFFFFFFFFu || g == 0xFFFFFFFFu)
		return;
	s->steps = (int)((caps >> 8) & 0x7F);
	s->running = (st & 0xF0) != 0;
	s->spkGain = (int)(g & 0xFF);                /* bit 7 = mute */
	s->subGain = (int)(sg & 0xFF);
	s->pinOn = pc != 0xFFFFFFFFu && (pc & 0x40) != 0;
	s->avail = s->steps > 0;
}

/* a8730g-32: a write to the subwoofer pin; on the 8730G to both candidates */
static void subVerb(int v, int param) {
	verb(PIN_SUB, v, param, 0);
	if (PIN_SUB2)
		verb(PIN_SUB2, v, param, 0);
}

int sub_keep(int on, int trim) {
	SubState s;
	sub_read(&s);
	if (!s.avail)
		return 0;
	if (!on) {
		if (!s.pinOn)
			return 0;
		subVerb(0x707, 0x00);           /* output off: as AppleHDA left it */
		return 1;
	}
	int sent = 0;
	uint32_t st = getv(s.spkDac, 0xF06, 0), fmt = getv(s.spkDac, 0xA, 0);
	uint32_t st2 = getv(s.subDac, 0xF06, 0), fmt2 = getv(s.subDac, 0xA, 0);
	uint32_t spkPin = getv(PIN_SPK, 0xF07, 0), sel = getv(PIN_SUB, 0xF01, 0);
	if (st == 0xFFFFFFFFu || fmt == 0xFFFFFFFFu || spkPin == 0xFFFFFFFFu)
		return 0;
	if ((fmt2 & 0xFFFF) != (fmt & 0xFFFF)) {
		verb(s.subDac, 0x705, 0x00, 0);          /* D0 */
		verb(s.subDac, 0x2, (int)(fmt & 0xFFFF), 0);
		sent = 1;
	}
	if ((st2 & 0xFF) != (st & 0xFF)) {
		verb(s.subDac, 0x706, (int)(st & 0xFF), 0);
		sent = 1;
	}
	/* volume: the speakers' step + trim; muted when they are */
	int want = (s.spkGain & 0x7F) + trim;
	want = want < 0 ? 0 : want > s.steps ? s.steps : want;
	want |= s.spkGain & 0x80;
	if (s.subGain != want) {
		verb(s.subAmp, 0x3, 0xB000 | want, 0);   /* output amp, left + right (2.8: the DAC's or its mixer's) */
		sent = 1;
	}
	if (sel == 0xFFFFFFFFu || (int)(sel & 0xFF) != s.subIdx) {
		subVerb(0x701, s.subIdx);
		verb(s.subMix, 0x3, 0x7000, 0);          /* mixer input 0 (the DAC) unmuted */
		subVerb(0x3, 0xB000);           /* pin output amp unmuted (ignored where there is none) */
		subVerb(0x70C, 0x02);           /* EAPD, as on the speaker pins */
		sent = 1;
	}
	/* on only while the speakers are (AppleHDA switches pin 0x15 off for headphones) */
	int wantPin = (spkPin & 0x40) ? 0x40 : 0x00;
	if ((s.pinOn ? 0x40 : 0) != wantPin) {
		subVerb(0x705, 0x00);
		subVerb(0x707, wantPin);
		sent = 1;
	}
	return sent;
}

/* 2.6: what the codec says now, for the log and the pane (on request) */
void sub_describe(char *out, size_t n) {
	SubState s;
	if (!classLoaded("ALCUserClientProvider")) {
		snprintf(out, n, "no AppleALC verb access");
		return;
	}
	sub_read(&s);
	if (!s.avail) {
		snprintf(out, n, "codec not usable (vendor %08x at address %d of %d codec(s), pin types %d / %d, speaker DAC 0x%02x, "
			"spare DAC 0x%02x, volume on 0x%02x / 0x%02x, %d steps)", getv(0, 0xF00, 0), gAlcAddr, gAlcCodecs,
			widgetType(PIN_SPK), widgetType(PIN_SUB), s.spkDac, s.subDac, s.spkAmp, s.subAmp, s.steps);
		return;
	}
	uint32_t st = getv(s.spkDac, 0xF06, 0), st2 = getv(s.subDac, 0xF06, 0), sel = getv(PIN_SUB, 0xF01, 0);
	uint32_t pc = getv(PIN_SUB, 0xF07, 0), pd = getv(PIN_SUB, 0xF1C, 0), ea = getv(PIN_SUB, 0xF0C, 0), spc = getv(PIN_SPK, 0xF07, 0);
	uint32_t pw = getv(s.subDac, 0xF05, 0), amp = getv(PIN_SUB, 0xB, 0xA000);
	snprintf(out, n, "pin 0x%02x default %08x ctl %02x sel %u (want %d) eapd %x amp %02x; DAC 0x%02x power %x stream %02x, volume on "
		"0x%02x gain %02x of %d; speakers pin 0x%02x ctl %02x DAC 0x%02x stream %02x, volume on 0x%02x gain %02x", PIN_SUB, pd, pc & 0xFF,
		sel & 0xFF, s.subIdx, ea & 0xF, amp & 0xFF, s.subDac, pw & 0xF, st2 & 0xFF, s.subAmp, s.subGain, s.steps, PIN_SPK, spc & 0xFF,
		s.spkDac, st & 0xFF, s.spkAmp, s.spkGain);
}

/* 2.6: every widget of the codec through AppleALC's verb client, one line each (collect-boot-logs: audio.txt) */
extern int printf(const char *, ...);
static int dumpOne(void);
/* 2.8.3: every codec on the link (one ALCUserClientProvider each), the one the subwoofer uses marked */
int sub_codec_dump(void) {
	int used = alcOpen() ? gAlcAddr : -2, a, n, rc = 1;
	uint32_t c;
	if (gAlc)
		IOServiceClose(gAlc);                    /* one connection at a time */
	gAlc = 0;
	gAlcFixed = 1;
	for (n = 0; n < 8 && alcOpenNth(n, &c, &a); n++) {
		if (!c) {
			printf("== codec at address %d: its verb client does not open\n", a);
			continue;
		}
		gAlc = c;
		printf("== codec at address %d%s\n", a, a == used ? " (the one AspireSMC uses: subwoofer)" : "");
		if (dumpOne() == 0)
			rc = 0;
		IOServiceClose(c);
		gAlc = 0;
	}
	gAlcFixed = 0;
	if (!n)
		printf("codec dump: AppleALC verb client (ALCUserClientProvider) not available\n");
	return rc;
}
static int dumpOne(void) {
	uint32_t vid = getv(0, 0xF00, 0), rev = getv(0, 0xF00, 2), fg = getv(0, 0xF00, 4);
	int fgStart = (int)((fg >> 16) & 0xFF);
	uint32_t type = getv(fgStart, 0xF00, 5), sub = getv(fgStart, 0xF20, 0), cnt = getv(fgStart, 0xF00, 4);
	printf("codec vendor %08x revision %08x subsystem %08x, function group 0x%02x (%s) nodes: start 0x%02x count %u\n", vid,
		rev, sub, fgStart, (type & 0xFF) == 1 ? "audio" : (type & 0xFF) == 2 ? "modem" : "?", (cnt >> 16) & 0xFF, cnt & 0xFF);
	int start = (int)((cnt >> 16) & 0xFF), num = (int)(cnt & 0xFF);
	if (vid == 0xFFFFFFFFu || num <= 0 || num > 64)
		return 1;
	static const char *tn[16] = {"out", "in", "mixer", "selector", "pin", "power", "volume", "beep", "?", "?", "?", "?", "?", "?", "?", "vendor"};
	for (int nid = start; nid < start + num; nid++) {
		uint32_t caps = getv(nid, 0xF00, 9), len = getv(nid, 0xF00, 0x0E);
		int type = (int)((caps >> 20) & 0xF), nc = (len & 0x80) ? 0 : (int)(len & 0x7F);
		printf("nid 0x%02x %-8s caps %08x", nid, tn[type], caps);
		if (nc) {
			printf(" conn");
			for (int i = 0; i < nc && i < 12; i++)
				printf(" %02x", connEntry(nid, i));
			if (nc > 1)
				printf(" sel %u", getv(nid, 0xF01, 0) & 0xFF);
		}
		if (type == 4) {
			uint32_t pc = getv(nid, 0xF00, 0x0C), dc = getv(nid, 0xF1C, 0);
			printf(" | default %08x ctl %02x eapd %x pincap %08x", dc, getv(nid, 0xF07, 0) & 0xFF,
				getv(nid, 0xF0C, 0) & 0xF, pc);
			/* 2.8.2 (21 Nov dump: the built-in speakers and mic read "jack empty"): port connectivity, bits 31:30 of the
			   default configuration - 01 nothing wired to the pin, 10 built in (no jack to sense) */
			if (dc != 0xFFFFFFFFu && (dc >> 30) == 1)
				printf(" | not wired");
			else if (dc != 0xFFFFFFFFu && (dc >> 30) == 2)
				printf(" | built in");
			else if (pc != 0xFFFFFFFFu && (pc & 0x4)) {     /* 2.8.1: presence detect - is something plugged into this jack */
				uint32_t se = getv(nid, 0xF09, 0), un = getv(nid, 0xF08, 0);
				printf(" | jack %s (sense %08x, unsol %02x)", se == 0xFFFFFFFFu ? "?" : (se & 0x80000000u) ? "plugged" : "empty", se,
					un & 0xFF);
			}
		}
		if (type == 0 || type == 1)
			printf(" | stream %02x format %04x power %x", getv(nid, 0xF06, 0) & 0xFF, getv(nid, 0xA, 0) & 0xFFFF, getv(nid, 0xF05, 0) & 0xFF);
		if (caps & 0x4)
			printf(" | out amp L %02x R %02x (caps %08x)", getv(nid, 0xB, 0xA000) & 0xFF, getv(nid, 0xB, 0x8000) & 0xFF, getv(nid, 0xF00, 0x12));
		if (caps & 0x2) {
			printf(" | in amp");
			for (int i = 0; i < (nc ? nc : 1) && i < 12; i++)
				printf(" %02x", getv(nid, 0xB, 0x2000 | i) & 0xFF);
		}
		printf("\n");
	}
	return 0;
}

/* 1 = the subwoofer pin is on, routed to the spare DAC, and that DAC carries the speakers' stream; 0 = not; -1 = unreadable */
int sub_active(void) {
	SubState s;
	sub_read(&s);
	if (!s.avail)
		return -1;
	uint32_t st = getv(s.spkDac, 0xF06, 0), st2 = getv(s.subDac, 0xF06, 0), sel = getv(PIN_SUB, 0xF01, 0);
	if (st == 0xFFFFFFFFu || st2 == 0xFFFFFFFFu || sel == 0xFFFFFFFFu)
		return -1;
	return s.pinOn && (int)(sel & 0xFF) == s.subIdx && (st & 0xF0) && (st2 & 0xFF) == (st & 0xFF) &&
		(s.subGain & 0x80) == (s.spkGain & 0x80);
}

int sub_present(void) {
	return classLoaded("ALCUserClientProvider");
}

/* audio7 (10.9 log: after a restart the default input was "Built-in Line Input", an empty jack whose pin was off, so
   recordings and dictation got silence): is anything in the default input's jack? CoreAudio's
   kAudioDevicePropertyJackIsConnected ('jack') where the device has it; else the codec's Line In pins (default
   device 8) through AppleALC's verb client, read verbs only: a pin that senses a plug is plugged; one that is not
   wired (default configuration 31:30 = 01, no connection), whose input is off (pin control bit 5) or whose presence
   detect says empty is empty. 1 plugged (live), 0 empty, -1 not known (nothing is switched then). */
#define P_JACK FCC('j', 'a', 'c', 'k')
int aud_in_jack(void) {
	uint32_t d = defDev(1), j = 0;
	if (!d)
		return -1;
	if (has(d, P_JACK, SC_IN, 0) && get(d, P_JACK, SC_IN, 0, &j, 4) == 0)
		return j != 0;
	if (!sub_present())
		return -1;
	uint32_t fg = getv(0, 0xF00, 4), cnt = fg == 0xFFFFFFFFu ? fg : getv((int)((fg >> 16) & 0xFF), 0xF00, 4);
	int start = (int)((cnt >> 16) & 0xFF), num = (int)(cnt & 0xFF), pins = 0, empty = 0;
	if (cnt == 0xFFFFFFFFu || num <= 0 || num > 64)
		return -1;
	for (int nid = start; nid < start + num; nid++) {
		uint32_t dc;
		if (widgetType(nid) != 4 || (dc = getv(nid, 0xF1C, 0)) == 0xFFFFFFFFu || ((dc >> 20) & 0xF) != 0x8)
			continue;                            /* Line In pins only */
		uint32_t pc = getv(nid, 0xF00, 0x0C), ctl = getv(nid, 0xF07, 0), se = 0xFFFFFFFFu;
		pins++;
		if ((dc >> 30) != 1 && pc != 0xFFFFFFFFu && (pc & 0x4))
			se = getv(nid, 0xF09, 0);
		if (se != 0xFFFFFFFFu && (se & 0x80000000u))
			return 1;                            /* a plug in it */
		if ((dc >> 30) == 1 || (ctl != 0xFFFFFFFFu && !(ctl & 0x20)) || se != 0xFFFFFFFFu)
			empty++;
	}
	return pins && empty == pins ? 0 : -1;
}

/* 2.8.5 (23 Nov logs; on request): the HAL calls audEvt
   when the default output device changes or anything on that device does (running, volume, mute, data source, format:
   one wildcard listener). aud_changed() = 1 once after such an event, 0 when nothing happened, -1 when the listeners
   could not be installed (the caller then polls as before). The listener only sets a flag (HAL thread). */
typedef int (*AOPL)(uint32_t obj, uint32_t n, const AOPA *a, void *ctx);
extern int AudioObjectAddPropertyListener(uint32_t obj, const AOPA *a, AOPL fn, void *ctx);
extern int AudioObjectRemovePropertyListener(uint32_t obj, const AOPA *a, AOPL fn, void *ctx);
/* r1529y (A-APP-10): a change count instead of one flag, so each caller (0 the subwoofer, 1 the sound log) sees every
   change once; the HAL thread only adds one. Listeners: the default output and input, the device list, and a wildcard
   one on each of the default output and input devices. */
static volatile unsigned gAudGen = 1;
static unsigned gAudSeen[2], gAudLisGen;
static uint32_t gAudLisDev, gAudLisIn;
static int gAudLisSys;
static int audEvt(uint32_t obj, uint32_t n, const AOPA *a, void *ctx) {
	__sync_fetch_and_add(&gAudGen, 1);             /* HAL thread: only the count, no HAL call from here */
	return 0;
}
static void audUnlisten(void) {
	static const AOPA any = {FCC('*', '*', '*', '*'), FCC('*', '*', '*', '*'), 0xFFFFFFFFu};
#ifdef __i386__
	if (!AudioObjectRemovePropertyListener)
		gAudLisDev = gAudLisIn = 0;
#endif
	if (gAudLisDev)
		AudioObjectRemovePropertyListener(gAudLisDev, &any, audEvt, 0);
	if (gAudLisIn && gAudLisIn != gAudLisDev)
		AudioObjectRemovePropertyListener(gAudLisIn, &any, audEvt, 0);
	gAudLisDev = gAudLisIn = 0;
	__sync_fetch_and_add(&gAudGen, 1);
}
/* r1529u: the AirPods' disconnect notification (main thread): the listener on the output comes off now, before the
   HAL removes the device, and for sec seconds no device is read or set (see alive) */
void aud_calm(int sec) {
	audUnlisten();
	gAudCalmUntil = CFAbsoluteTimeGetCurrent() + (sec > 0 ? sec : 3);
}
int aud_changed(int who) {
	static const AOPA sys[3] = {{FCC('d', 'O', 'u', 't'), SC_GLOBAL, 0}, {FCC('d', 'I', 'n', ' '), SC_GLOBAL, 0},
		{FCC('d', 'e', 'v', '#'), SC_GLOBAL, 0}};
	static const AOPA any = {FCC('*', '*', '*', '*'), FCC('*', '*', '*', '*'), 0xFFFFFFFFu};
#ifdef __i386__
	if (!AudioObjectAddPropertyListener || !AudioObjectRemovePropertyListener)
		return -1;
#endif
	if (!gAudLisSys) {
		if (AudioObjectAddPropertyListener(1, &sys[0], audEvt, 0) != 0)
			return -1;
		AudioObjectAddPropertyListener(1, &sys[1], audEvt, 0);   /* r1529y: input and device list too (best effort) */
		AudioObjectAddPropertyListener(1, &sys[2], audEvt, 0);
		gAudLisSys = 1;
	}
	/* the default devices are asked again only after an event (a default change is one) or while none is listened to */
	if (gAudGen != gAudLisGen || !gAudLisDev) {
		gAudLisGen = gAudGen;
		uint32_t d = defDev(0), in = defDev(1);    /* r1529u: 0 while calming or when the device is not alive */
		if (d != gAudLisDev || in != gAudLisIn) {
			audUnlisten();
			if (d) {
				if (AudioObjectAddPropertyListener(d, &any, audEvt, 0) != 0)
					return -1;
				gAudLisDev = d;
			}
			if (in && in != d && AudioObjectAddPropertyListener(in, &any, audEvt, 0) == 0)
				gAudLisIn = in;
			else if (in == d)
				gAudLisIn = in;
			gAudLisGen = gAudGen;
		}
	}
	who = who ? 1 : 0;
	unsigned g = gAudGen;
	int r = g != gAudSeen[who];
	gAudSeen[who] = g;
	return r;
}

int aud_out_running(void) {
	uint32_t d = defDev(0), r = 0;
	return d && get(d, FCC('g', 'o', 'n', 'e'), SC_GLOBAL, 0, &r, 4) == 0 && r != 0;
}

/* 3.3.5 (2 Dec, owner: VacuumTube playback drops the AirPods, which then go to the iPhone / iCloud Macs): read-only
   check for the AirPods source claim - the default output's transport is Bluetooth and some process runs IO on it.
   Two property reads; no IO of its own, no listener. */
int aud_is_bt(uint32_t dev) {
	uint32_t tt = 0;
	return dev && get(dev, FCC('t', 'r', 'a', 'n'), SC_GLOBAL, 0, &tt, sizeof(tt)) == 0 && tt == FCC('b', 'l', 'u', 'e');
}
int aud_dev_rate(uint32_t dev) {
	double hz = 0;
	return dev && get(dev, P_RATE, SC_GLOBAL, 0, &hz, 8) == 0 ? (int)(hz + 0.5) : 0;
}
int aud_bt_out_playing(void) {
	uint32_t dev = defDev(0), tt = 0, run = 0;              /* get() is 0 on success (OSStatus) */
	if (!dev || get(dev, FCC('t', 'r', 'a', 'n'), SC_GLOBAL, 0, &tt, sizeof(tt)) || tt != FCC('b', 'l', 'u', 'e'))
		return 0;
	return get(dev, FCC('g', 'o', 'n', 'e'), SC_GLOBAL, 0, &run, sizeof(run)) == 0 && run;
}

/* 3 Dec 2026: the pane's VoodooHDA changes are remembered ("Vhda" in org.acer5920g.monitor: m<ch>.<mixer> value,
   x<ch> vectorize,stereo,noise,base) and the app sets them again at login and after wake (VoodooHDA forgets them at a
   restart; the original VoodooHDA pane kept them in ~/Library/Preferences/VoodooHDA.settings) */
#include "mon_io.h"
int vh_save_mixer(int ch, int mixId, int value) {
	int r = vh_set_mixer(ch, mixId, value);
	char k[24], v[16];
	if (r == 0) {
		snprintf(k, sizeof k, "m%d.%d", ch, mixId);
		snprintf(v, sizeof v, "%d", value < 0 ? 0 : value > 100 ? 100 : value);
		mon_kv_put("Vhda", k, v);
	}
	return r;
}

int vh_save_math(int ch, int vectorize, int stereo, int noise, int base) {
	int r = vh_set_math(ch, vectorize, stereo, noise, base);
	char k[24], v[32];
	if (r == 0) {
		snprintf(k, sizeof k, "x%d", ch);
		snprintf(v, sizeof v, "%d,%d,%d,%d", vectorize ? 1 : 0, stereo ? 1 : 0, noise & 15, base & 15);
		mon_kv_put("Vhda", k, v);
	}
	return r;
}

int vh_restore(void) {
	char buf[4096];
	int n = 0;
	if (mon_pref_get_str("Vhda", buf, sizeof buf))
		return -1;
	VhState s;
	vh_read(&s);
	if (!s.present)
		return -1;
	for (char *p = buf; *p;) {
		char *e = strchr(p, '\n');
		if (e)
			*e = 0;
		int ch, id, val, a, b, c, d;
		if (sscanf(p, "m%d.%d\t%d", &ch, &id, &val) == 3 && ch >= 0 && ch < s.nch && !vh_set_mixer(ch, id, val))
			n++;
		else if (sscanf(p, "x%d\t%d,%d,%d,%d", &ch, &a, &b, &c, &d) == 5 && ch >= 0 && ch < s.nch && !vh_set_math(ch, a, b, c, d))
			n++;
		if (!e)
			break;
		p = e + 1;
	}
	return n;
}

void vh_forget(void) { mon_pref_set_str("Vhda", 0); }
