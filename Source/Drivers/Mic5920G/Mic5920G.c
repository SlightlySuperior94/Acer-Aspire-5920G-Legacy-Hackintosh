/* Mic5920G.kext - clear voice and noise reduction for the Aspire 5920G internal microphones on Mac OS X 10.4 to 10.7.
 *
 * There VoodooHDA plays the part of AppleHDA. Its own "noise reduction" only clears the low bits of each sample, which
 * removes the quiet detail of speech, and it has no filter for the microphone. From 10.8 on, AppleHDA does this work
 * (AppleALC-5920G, layout 29). This kext adds the same kind of processing (mic_dsp.h) to VoodooHDA's internal microphone.
 *
 * How: when VoodooHDA publishes the engine named "Internal Microphone" / "Microphone (Internal)", that one object gets a
 * private copy of its virtual function table with convertInputSamples replaced. The place is found from its neighbours in
 * the table (IOAudioEngine::resetClipPosition before it, IOAudioEngine::takeTimeStamp after it); if they are not where
 * they should be, nothing is changed. VoodooHDA's files, its other engines and its output are never touched.
 *
 * 1.1: the microphone's hardware is set as AppleHDA sets it on 10.8 and later (see hardware_level), the input slider in
 * Sound works for it, and the log gets the raw level of the first recordings.
 *
 * Plain C without classes of its own, so nothing here depends on the C++ layout of a particular Mac OS X.
 * Off switch: boot argument -mic5920goff. */
#include "mic_dsp.h"
typedef unsigned char u8;
#ifdef __LP64__
#define SYM_M "j"
typedef unsigned int UInt32; typedef int SInt32;
#else
#define SYM_M "m"
typedef unsigned long UInt32; typedef long SInt32;
#endif
typedef unsigned long uptr;
typedef struct { UInt32 channels, format, numeric; u8 depth, width, align, order, mixable; } StreamFormat;     /* IOAudioStreamFormat */
typedef struct { UInt32 whole, fraction; } SampleRate;
typedef int (*ConvertFn)(void *, const void *, void *, UInt32, UInt32, const StreamFormat *, void *);

/* mach/kmod.h (4-byte packing in both kernels) */
#pragma pack(4)
typedef struct kmod_info { struct kmod_info *next; int info_version; unsigned id; char name[64], version[64]; int reference_count;
	void *reference_list; uptr address, size, hdr_size; int (*start)(struct kmod_info *, void *); int (*stop)(struct kmod_info *, void *); } kmod_info_t;
#pragma pack()

extern void *IOMalloc(uptr); extern void IOFree(void *, uptr);
extern void *IOLockAlloc(void); extern void lck_mtx_lock(void *); extern void lck_mtx_unlock(void *);
extern void IOLog(const char *, ...);
extern unsigned long long mach_absolute_time(void);      /* nanoseconds on every Intel Mac OS X */
extern int version_major;
#ifdef __LP64__
extern int PE_parse_boot_argn(const char *, void *, int);
#define BOOTARG(n, v) PE_parse_boot_argn(n, &(v), sizeof(v))
extern void *addNotification(const void *, void *, int (*)(void *, void *, void *, void *), void *, void *, SInt32) __asm("__ZN9IOService23addMatchingNotificationEPK8OSSymbolP12OSDictionaryPFbPvS5_PS_P10IONotifierES5_S5_i");
#else
extern int PE_parse_boot_arg(const char *, void *);
#define BOOTARG(n, v) PE_parse_boot_arg(n, &(v))
extern void *addNotification(const void *, void *, int (*)(void *, void *, void *, void *), void *, void *, SInt32) __asm("__ZN9IOService15addNotificationEPK8OSSymbolP12OSDictionaryPFbPvS5_PS_ES5_S5_l");
#endif
extern const void *gIOFirstPublishNotification;
extern const void *OSString_metaClass __asm("__ZN8OSString9metaClassE");
extern void *serviceMatching(const char *, void *) __asm("__ZN9IOService15serviceMatchingEPKcP12OSDictionary");
extern void *getProperty(const void *, const char *) __asm("__ZNK15IORegistryEntry11getPropertyEPKc");
extern int setProperty(void *, const char *, const char *) __asm("__ZN15IORegistryEntry11setPropertyEPKcS1_");
extern void *safeMetaCast(const void *, const void *) __asm("__ZN15OSMetaClassBase12safeMetaCastEPKS_PK11OSMetaClass");
extern const char *getCString(const void *) __asm("__ZNK8OSString16getCStringNoCopyEv");
extern const SampleRate *getSampleRate(void *) __asm("__ZN13IOAudioEngine13getSampleRateEv");
extern UInt32 getBufferFrames(void *) __asm("__ZN13IOAudioEngine27getNumSampleFramesPerBufferEv");
extern void resetClipPosition(void) __asm("__ZN13IOAudioEngine17resetClipPositionEP13IOAudioStream" SYM_M);
#ifdef __LP64__
extern void takeTimeStamp(void) __asm("__ZN13IOAudioEngine13takeTimeStampEbPy");
#else
extern void takeTimeStamp(void) __asm("__ZN13IOAudioEngine13takeTimeStampEbP12UnsignedWide");
#endif
extern void *toggleCreate(int, UInt32, const char *, UInt32, UInt32, UInt32) __asm("__ZN20IOAudioToggleControl6createEb" SYM_M "PKc" SYM_M SYM_M SYM_M);
#ifdef __LP64__
extern void setValueChangeHandler(void *, int (*)(void *, void *, SInt32, SInt32), void *) __asm("__ZN14IOAudioControl21setValueChangeHandlerEPFiP8OSObjectPS_iiES1_");
#else
extern void setValueChangeHandler(void *, int (*)(void *, void *, SInt32, SInt32), void *) __asm("__ZN14IOAudioControl21setValueChangeHandlerEPFiP8OSObjectPS_llES1_");
#endif
extern int addDefaultAudioControl(void *, void *) __asm("__ZN13IOAudioEngine22addDefaultAudioControlEP14IOAudioControl");
extern void OSObject_release(const void *) __asm("__ZNK8OSObject7releaseEv");

/* The hardware level. VoodooHDA gives the internal microphone 20 dB at its socket (mixer "Monitor") and 4.5 dB at the
 * converter ("Rec"); AppleHDA gives it nothing at the socket and all 30 dB at the converter, and its recordings on the same
 * laptop have 10 to 12 dB less hiss and a clearer voice. "Rec" in VoodooHDA's Info.plist would also raise the two front
 * jacks, so the change is made here, for this one input, with VoodooHDA's own audioCtlOssMixerSet: it also repeats the
 * values after sleep. That function is not exported. Its place is known for the two builds we ship and used only when both
 * it and the conversion function start with exactly the expected bytes; else nothing changes and the old gain stays. */
enum { DEV_MIC = 7, DEV_REC = 11, DEV_MONITOR = 24 };
typedef int (*MixerSetFn)(void *, void *, UInt32, UInt32, UInt32);
typedef struct { unsigned back; u8 conv[12], set[20]; } Build;
#ifdef __LP64__
enum { E_CHAN = 0x130, E_DEV = 0x138, C_FUNC = 0x18, C_PCM = 0x20, P_REC = 0x14, P_LEFT = 0x18 };
static const Build builds[] = {
	{ 0x16002 - 0x4f1c, { 0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54 }, { 0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec,0x38,0x44,0x89,0x45 } } };      /* 2.9.0d10 */
#else
enum { E_CHAN = 0xc4, E_DEV = 0xc8, C_FUNC = 0x14, C_PCM = 0x18, P_REC = 0x10, P_LEFT = 0x14 };
static const Build builds[] = {
	{ 0x14f44 - 0x3c50, { 0x55,0x89,0xe5,0x53,0x57,0x56,0x83,0xec,0x2c,0x8b,0x45,0x1c }, { 0x55,0x89,0xe5,0x53,0x57,0x56,0x83,0xec,0x4c,0x8b,0x75,0x0c,0x8b,0x06,0x89,0x45,0xd0,0x8b,0x4d,0x08 } },        /* 2.9.0d10 */
	{ 0x152c4 - 0x50a6, { 0x55,0x89,0xe5,0x57,0x56,0x53,0x83,0xec,0x2c,0x8b,0x75,0x14 }, { 0x55,0x89,0xe5,0x57,0x56,0x53,0x83,0xec,0x7c,0x8b,0x45,0x0c,0x8b,0x00,0x89,0x45,0xb4,0xc7,0x44,0x24 } } };      /* 3.2.0 */
#endif
#define AT(p, o, t) (*(t *)((u8 *)(p) + (o)))

#define SLOTS 8                                /* programs that record at the same moment; a ninth takes the oldest place */
#define PRE 256
#define VTMAX 1024
typedef struct { void *engine; UInt32 next; unsigned long long time; MicState *st; } Slot;
static struct { void *lock; MicTables *tab; Slot slot[SLOTS]; int reduce, learned; float noise[MIC_NMAX/2+1], pre[PRE * 8];
	void **from, **copy; ConvertFn orig; const u8 *left; void *engine; int voice;
	struct { Slot *s; UInt32 n, w; float last, sum, dif, peak, qsum, qdif; int left; } m; } G = { .reduce = 1, .voice = 1, .m = { .left = 4 } };

static int same(const u8 *a, const u8 *b, UInt32 n) { while (n--) if (a[n] != b[n]) return 0; return 1; }
static int hardware_level(void *engine)
{
	const u8 *conv = (const u8 *)G.orig; const Build *b; void *chan, *dev, *pcm; u8 *left; UInt32 i; MixerSetFn set;
	for (i = 0; i < sizeof(builds) / sizeof(builds[0]); i++) {
		b = &builds[i];
		if (!same(conv, b->conv, sizeof(b->conv)) || !same(conv - b->back, b->set, sizeof(b->set))) continue;
		chan = AT(engine, E_CHAN, void *); dev = AT(engine, E_DEV, void *);
		if (!chan || !dev || !(pcm = AT(chan, C_PCM, void *)) || AT(pcm, 0, void *) != AT(chan, C_FUNC, void *)) return 0;
		left = &AT(pcm, P_LEFT, u8);
		if (AT(pcm, P_REC, unsigned) > 31 || left[DEV_MIC] > 100 || left[DEV_REC] > 100 || left[DEV_MONITOR] > 100) return 0;
		IOLog("Mic5920G: socket %d, converter %d, input level %d; now socket +0 dB, converter +30 dB\n", left[DEV_MONITOR], left[DEV_REC], left[DEV_MIC]);
		set = (MixerSetFn)(uptr)(conv - b->back);
		set(dev, pcm, DEV_REC, 100, 100); set(dev, pcm, DEV_MONITOR, 1, 1);     /* 1 of 100: 0 dB. 0 would also mute. */
		G.left = left; G.engine = engine; G.voice = 2;
		return 1;
	}
	return 0;
}
/* VoodooHDA's input slider never reached the internal microphone. 35 is where it starts: there nothing changes; 0 is silence, 100 is +6 dB. */
static float slider(void *engine)
{
	int v; if (!G.left || engine != G.engine) return 1.0f;
	v = G.left[DEV_MIC]; return v <= 35 ? (float)v / 35.0f : 1.0f + (float)(v - 35) / 65.0f;
}
/* What the converter really delivers, once per recording after ten seconds, for the first four recordings after a start. */
static int db(float power) { float x = 3.0103f * mic_log2(power + 1e-14f); return (int)(x - 0.5f); }
static int meter(Slot *s, const float *x, UInt32 frames, UInt32 ch, UInt32 rate, int *out)
{
	UInt32 i, w = rate / 10; float d;
	if (G.m.left <= 0) return 0;
	if (G.m.s != s) {
		if (G.m.s && G.m.n && s->time - G.m.s->time < 1000000000ULL) return 0;      /* another recording is being measured */
		G.m.s = s; G.m.n = G.m.w = 0; G.m.sum = G.m.dif = G.m.peak = 0; G.m.last = x[0]; G.m.qsum = G.m.qdif = 1e9f;
	}
	for (i = 0; i < frames; i++, x += ch) {
		d = x[0] - G.m.last; G.m.last = x[0]; G.m.sum += x[0] * x[0]; G.m.dif += d * d;
		if (mic_fabs(x[0]) > G.m.peak) G.m.peak = mic_fabs(x[0]);
		if (++G.m.w < w) continue;
		if (G.m.n++ > 4) { if (G.m.sum < G.m.qsum) G.m.qsum = G.m.sum; if (G.m.dif < G.m.qdif) G.m.qdif = G.m.dif; }
		G.m.w = 0; G.m.sum = G.m.dif = 0;
	}
	if (G.m.n < 100) return 0;
	out[0] = db(G.m.peak * G.m.peak); out[1] = db(G.m.qsum / (float)w); out[2] = db(G.m.qdif / (2.0f * (float)w));
	G.m.left--; G.m.n = 0; G.m.s = 0;
	return 1;
}

/* What VoodooHDA's own conversion does with its noise setting at 0: full detail, whatever that setting says now. */
static int full_detail(const StreamFormat *f, const u8 *src, float *dst, UInt32 n)
{
	UInt32 i;
	if (f->numeric != 0x73696e74 /* 'sint' */ || f->order != 1 /* little endian */) return 0;
	if (f->width == 16 && f->depth == 16) { const short *s = (const short *)(const void *)src; for (i = 0; i < n; i++) dst[i] = (float)s[i] * (1.0f / 32768.0f); return 1; }
	if (f->width == 32 && f->depth >= 20 && f->depth <= 32) {
		const int *s = (const int *)(const void *)src; int m = f->depth == 32 ? -1 : -1 << (32 - f->depth);
		for (i = 0; i < n; i++) dst[i] = (float)(s[i] & m) * (1.0f / 2147483648.0f);
		return 1;
	}
	return 0;
}
static int fetch(void *engine, const void *samples, float *dst, UInt32 first, UInt32 frames, const StreamFormat *f, void *stream)
{
	if (full_detail(f, (const u8 *)samples + first * f->channels * (f->width / 8), dst, frames * f->channels)) return 0;
	return G.orig(engine, samples, dst, first, frames, f, stream);
}
/* A program is recognised by reading on from where it stopped. The latest one wins: an earlier recording may have ended at
 * the same place. After a second without a call a place in the ring says nothing any more. */
static Slot *slot_for(void *engine, UInt32 first, unsigned long long now)
{
	Slot *s, *old = &G.slot[0], *hit = 0; int i;
	for (i = 0; i < SLOTS; i++) {
		s = &G.slot[i]; if (s->time < old->time) old = s;
		if (s->engine == engine && s->next == first && now - s->time < 1000000000ULL && (!hit || s->time > hit->time)) hit = s;
	}
	if (hit) return hit;
	mic_reset(old->st, G.learned ? G.noise : 0, G.tab->n);         /* a new recording starts with the noise the last one learned */
	old->engine = engine; old->next = ~(UInt32)0;
	return old;
}
static int convert(void *engine, const void *samples, void *dest, UInt32 first, UInt32 frames, const StreamFormat *f, void *stream)
{
	UInt32 ch, ring, i; const SampleRate *sr; Slot *s; unsigned csr, mine = 0x9FC0;      /* flush tiny numbers to zero, no traps */
	int ret, say = 0, lv[3]; unsigned long long now;
	if (!f || !dest || !samples || f->format != 0x6c70636d /* 'lpcm' */ || !f->mixable || !(ch = f->channels) || ch > 8 || !frames)
		return G.orig(engine, samples, dest, first, frames, f, stream);
	__asm__ volatile("stmxcsr %0" : "=m"(csr)); __asm__ volatile("ldmxcsr %0" : : "m"(mine));
	ret = fetch(engine, samples, (float *)dest, first, frames, f, stream);
	sr = getSampleRate(engine); ring = getBufferFrames(engine);
	if (!ret && sr && sr->whole >= 8000 && sr->whole <= 192000 && ring) {
		lck_mtx_lock(G.lock);
		if (G.tab->rate != sr->whole) { mic_setup(G.tab, (mu32)sr->whole, G.voice); G.learned = 0; for (i = 0; i < SLOTS; i++) G.slot[i].engine = 0; }
		now = mach_absolute_time(); s = slot_for(engine, first, now);
		/* A recording that starts or jumps: run in on what the ring already holds, so that nothing is missing at the seam.
		 * Not from the first moments of the ring: before them lies the end of an earlier recording. */
		if (s->next != first && first >= 2 * G.tab->n)
			for (i = first - 2 * G.tab->n; i < first; i += PRE) {
				if (fetch(engine, samples, G.pre, i, PRE, f, stream)) break;
				mic_process(G.tab, s->st, G.pre, PRE, (mu32)ch, G.reduce);
			}
		say = meter(s, (float *)dest, frames, ch, sr->whole, lv); G.tab->vol = slider(engine);
		mic_process(G.tab, s->st, (float *)dest, (mu32)frames, (mu32)ch, G.reduce);
		s->next = first + frames >= ring ? first + frames - ring : first + frames; s->time = now;
		if (s->st->frames >= 8) { for (i = 0; i <= G.tab->n / 2; i++) G.noise[i] = s->st->noise[i]; G.learned = 1; }
		lck_mtx_unlock(G.lock);
	}
	__asm__ volatile("ldmxcsr %0" : : "m"(csr));
	if (say) IOLog("Mic5920G: raw level: loudest %d dB, quietest %d dB, hiss %d dB\n", lv[0], lv[1], lv[2]);
	return ret;
}
__attribute__((used)) static int toggled(void *target, void *control, SInt32 was, SInt32 now) { (void)target; (void)control; (void)was; G.reduce = now != 0; return 0; }

static int has(const char *s, const char *w) { int i; for (; *s; s++) { for (i = 0; w[i] && s[i] == w[i]; i++) {} if (!w[i]) return 1; } return 0; }
static void **private_table(void **vt)         /* a copy of the class's table with our function in it, or 0 */
{
	int z = !vt[0] && !vt[1] ? 2 : 0, n, at = 0, i; void **c;     /* 32-bit kexts: the pointer names the two empty words before the first function */
	if (G.copy) return G.from == vt ? G.copy : 0;
	for (n = z; n < VTMAX && vt[n]; n++) if (n >= z + 2 && vt[n] == (void *)takeTimeStamp && vt[n - 2] == (void *)resetClipPosition) at = n - 1;
	if (!at || n >= VTMAX) return 0;
	if (!(c = (void **)IOMalloc((n + 3) * sizeof(void *)))) return 0;
	for (i = 0; i < n + 3; i++) c[i] = i < n + 2 ? vt[i - 2] : 0;       /* with the two words in front */
	c += 2; G.orig = (ConvertFn)c[at]; c[at] = (void *)convert; G.from = vt; G.copy = c;
	return c;
}
static int published(void *target, void *ref, void *service, void *notifier)
{
	void *o = getProperty(service, "IOAudioEngineDescription"); const char *name; void **vt, *t; int e;
	(void)target; (void)ref; (void)notifier;
	if (!(o = safeMetaCast(o, OSString_metaClass)) || !(name = getCString(o)) || !has(name, "nternal") || !has(name, "icrophone")) return 1;
	lck_mtx_lock(G.lock); vt = private_table(*(void ***)service); if (vt) *(void ***)service = vt; lck_mtx_unlock(G.lock);
	if (vt && !hardware_level(service)) IOLog("Mic5920G: hardware level left as it is\n");
	IOLog("Mic5920G: %s %s\n", name, vt ? "has voice clean-up and noise reduction" : "left as it is (unknown VoodooHDA build)");
	/* "Use ambient noise reduction" in System Preferences, Sound, Input (10.5 and later). Sound asks for the property 'nzca'.
	 * CoreAudio itself doesn't know it: Apple's small plug-in in /System/Library/Extensions/AppleHDA.kext answers, for any
	 * engine that names it, by looking for a 'donz' switch under that engine. Without the name the switch is there, unseen. */
	if (vt && version_major >= 9 && (t = toggleCreate(1, 0, "All Channels", 0x4d696335, 0x646f6e7a /* 'donz' */, 0x696e7074 /* 'inpt' */))) {
		setValueChangeHandler(t, toggled, service); e = addDefaultAudioControl(service, t); OSObject_release(t);
		if (e) IOLog("Mic5920G: no noise reduction switch (%x)\n", e);
		else setProperty(service, "IOAudioEngineCoreAudioPlugIn", "AppleHDA.kext/Contents/PlugIns/AppleHDAHALPlugIn.bundle");
	}
	return 1;
}
static int mic_start(kmod_info_t *ki, void *d)
{
	int i, off = 0; void *m; (void)ki; (void)d;
	if (BOOTARG("-mic5920goff", off)) return 0;
	if (!(G.lock = IOLockAlloc()) || !(G.tab = (MicTables *)IOMalloc(sizeof(MicTables)))) return 0;
	G.tab->rate = 0; G.tab->n = 0;
	for (i = 0; i < SLOTS; i++) if (!(G.slot[i].st = (MicState *)IOMalloc(sizeof(MicState)))) return 0;
	if ((m = serviceMatching("VoodooHDAEngine", 0))) addNotification(gIOFirstPublishNotification, m, published, 0, 0, 0);
	return 0;
}
static int mic_stop(kmod_info_t *ki, void *d) { (void)ki; (void)d; return 5; }      /* stays: VoodooHDA's engine points here */
__attribute__((visibility("default"))) kmod_info_t kmod_info = { 0, 1, ~0u, "org.aspire5920g.Mic5920G", "1.1.0", -1, 0, 0, 0, 0, mic_start, mic_stop };
