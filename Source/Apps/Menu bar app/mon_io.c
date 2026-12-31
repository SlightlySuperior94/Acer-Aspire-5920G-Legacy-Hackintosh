/* Acer 5920G Monitor - IORegistry reads (SMC5920G, AppleSmartBattery or another IOPMPowerSource, the panel's IODisplay) and the
 * writes the menu offers. */
#include "mon_sys.h"
#include "mon_model.h"
#include "mon_io.h"
extern void syslog(int, const char *, ...);   /* 1529v: libSystem (freestanding build, no <syslog.h>) */
extern kern_return_t IOObjectGetClass(io_object_t object, char *className);
extern long time(long *t);                         /* r1529y: libSystem */

static io_object_t smcEntry, batEntry, lcdEntry, kbdEntry, lsmcEntry;   /* lsmcEntry: 26 Nov, LaptopSMC */
static io_object_t dsmmEntry;                      /* r1529y (A-APP-7): DellSMM, released with lsmcEntry */

static io_object_t service(io_object_t *cache, const char *cls) {
	if (!*cache)
		*cache = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching(cls));
	if (!*cache && !strcmp(cls, "LaptopSMC")) {    /* ui7l: ThinkSMC / EnvySMC speak LaptopSMC's keys (thinksmc1) */
		static const char *lap[2] = {"AcerThinkSMC", "AcerEnvySMC"};
		io_object_t first = 0;
		for (int c = 0; c < 2 && !*cache; c++) {   /* ui7m-c5 (reviewer): more than one instance can match; the one */
			io_object_t it = 0;                    /* that publishes "kind" carries the keys, else the first */
			io_object_t o;
			if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching(lap[c]), &it) != 0 || !it)
				continue;
			while ((o = IOIteratorNext(it))) {
				CFStringRef kk = CFStringCreateWithCString(0, "kind", kCFStringEncodingUTF8);
				CFTypeRef k = kk ? IORegistryEntryCreateCFProperty(o, kk, 0, 0) : 0;
				if (kk) CFRelease(kk);
				if (k) {
					CFRelease(k);
					*cache = o;
					break;
				}
				if (!first)
					first = o;
				else
					IOObjectRelease(o);
			}
			IOObjectRelease(it);
		}
		if (*cache && first)
			IOObjectRelease(first);
		else if (!*cache)
			*cache = first;
	}
	return *cache;
}
static char gLapName[20];                              /* ui7l: ThinkSMC / IdeaSMC / YogaSMC / LegionSMC / EnvySMC */

static CFDictionaryRef props(io_object_t *cache, const char *cls) {
	io_object_t e = service(cache, cls);
	if (!e)
		return 0;
	CFMutableDictionaryRef d = 0;
	if (IORegistryEntryCreateCFProperties(e, &d, 0, 0) != 0 || !d) {
		IOObjectRelease(e);                        /* gone (kext unloaded?): look it up again next time */
		*cache = 0;
		return 0;
	}
	return d;
}

/* r1529y (A-APP-11): the refresh's own lookups (ApplePS2Keyboard, SMC5920G, LaptopSMC, DellSMM): a driver that is not
   there is looked for again after 60 s, not on every refresh. Static reads and the writes keep service(). */
static io_object_t polled(io_object_t *cache, long *missAt, const char *cls) {
	long now = time(0);
	if (!*cache && *missAt && now - *missAt < 60 && now >= *missAt)
		return 0;
	io_object_t e = service(cache, cls);
	*missAt = e ? 0 : now;
	return e;
}
static CFDictionaryRef propsPolled(io_object_t *cache, long *missAt, const char *cls) {
	if (!polled(cache, missAt, cls))
		return 0;
	CFDictionaryRef d = props(cache, cls);
	if (!d)
		*missAt = time(0);
	return d;
}
static CFTypeRef prop1(io_object_t e, const char *key);

static CFTypeRef get(CFDictionaryRef d, const char *key) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	if (!k)
		return 0;
	CFTypeRef v = CFDictionaryGetValue(d, k);
	CFRelease(k);
	return v;
}

static int num(CFDictionaryRef d, const char *key) {
	CFTypeRef v = get(d, key);
	long long x = 0;
	if (!v || CFGetTypeID(v) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &x))
		return MON_NA;
	if (x > 0x7FFFFFFFLL || x < -0x7FFFFFFFLL)
		return MON_NA;
	return (int)x;
}

/* AppleSmartBattery "Amperage": signed, but some providers publish the raw 16- or 32-bit register */
static int snum(CFDictionaryRef d, const char *key) {
	CFTypeRef v = get(d, key);
	long long x = 0;
	if (!v || CFGetTypeID(v) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &x))
		return MON_NA;
	if (x >= 0x8000LL && x <= 0xFFFFLL)
		x -= 0x10000LL;
	else if (x >= 0x80000000LL && x <= 0xFFFFFFFFLL)
		x -= 0x100000000LL;
	return (int)x;
}

static int boolean(CFDictionaryRef d, const char *key) {
	CFTypeRef v = get(d, key);
	if (!v || CFGetTypeID(v) != CFBooleanGetTypeID())
		return MON_NA;
	return CFBooleanGetValue((CFBooleanRef)v) ? 1 : 0;
}

static int u32s(CFDictionaryRef d, const char *key, uint32_t *out, int count) {
	CFTypeRef v = get(d, key);
	if (!v || CFGetTypeID(v) != CFDataGetTypeID() || CFDataGetLength((CFDataRef)v) < (CFIndex)(count * 4))
		return 0;
	const uint8_t *p = CFDataGetBytePtr((CFDataRef)v);
	for (int i = 0; i < count; i++)
		out[i] = (uint32_t)p[i * 4] | ((uint32_t)p[i * 4 + 1] << 8) | ((uint32_t)p[i * 4 + 2] << 16) | ((uint32_t)p[i * 4 + 3] << 24);
	return 1;
}

static int str(CFTypeRef v, char *out, size_t n) {
	if (!v || CFGetTypeID(v) != CFStringGetTypeID() || !CFStringGetCString((CFStringRef)v, out, (CFIndex)n, kCFStringEncodingUTF8)) {
		out[0] = 0;
		return 0;
	}
	return 1;
}

static void smcSensors(MonReadings *r);
static void hidSensors(MonReadings *r);   /* realmac7f2 */
static int na(int v) { return v == MON_NA; }

/* leo7b: the fallbacks below are used on Darwin 9 and older only (10.5 / 10.4, where the owner's screenshot came from);
   10.6 and later read AppleSmartBattery and AppleBacklightDisplay exactly as before */
static int oldDarwin(void) {
	static int v = -1;
	if (v < 0) {
		char rel[32] = "";
		size_t len = sizeof(rel) - 1;
		(void)len;                                 /* shots7f D (tiger-sysctl): uname() on 10.4 */
		v = mon_osrelease(rel, sizeof(rel)) == 0 && rel[0] >= '1' && rel[0] <= '9' && rel[1] == '.';
	}
	return v;
}

/* leo7b (10.5.8 screenshot: Battery "Not installed"): the battery's IOPMPowerSource. AppleSmartBattery (Apple, RehabMan's
   ACPIBatteryManager); on Darwin 9 and older, else AppleACPIBatteryDevice (AppleACPIBatteryManager for Leopard, 1.0.15),
   else any IOPMPowerSource (an IORegistry IOPMPowerSource is always the internal battery: powerd lists every one as
   InternalBattery; a UPS or AirPods are user-space power sources, never in the IORegistry). All publish the IOPMPowerSource
   keys (CurrentCapacity, MaxCapacity, IsCharging, ExternalConnected ...). AppleSmartBattery is asked on every call as
   before; the fallbacks at most once a minute while none is there. batFb: batEntry is one of the fallbacks. */
static int batFb;
static io_object_t batService(void) {
	static long missAt;
	if (batEntry)
		return batEntry;
	if (service(&batEntry, "AppleSmartBattery")) {
		batFb = 0;
		return batEntry;
	}
	if (!oldDarwin())
		return 0;
	long now = time(0);
	if (missAt && now - missAt < 60 && now >= missAt)
		return 0;
	if (!service(&batEntry, "AppleACPIBatteryDevice"))
		service(&batEntry, "IOPMPowerSource");
	batFb = batEntry != 0;
	missAt = batEntry ? 0 : now;
	return batEntry;
}

/* leo7b (brightness): the panel's IODisplay. AppleBacklightDisplay first; on Darwin 9 and older, else the IODisplay
   whose IODisplayParameters has a "brightness" range: RehabMan's ACPIBacklight (ACPIBacklightPanel, an
   IODisplayParameterHandler on the PNLF device) merges its brightness into the IODisplay it drives, which is a plain
   AppleDisplay where AppleBacklight does not attach (10.5); IODisplaySetFloatParameter on that display reaches the
   handler. Never another display's brightness (an Apple display's own, over USB): the built-in one (IODisplayConnectFlags
   has kIOConnectionBuiltIn) if one has a range, else the only display that has one; two or more and none built-in: none.
   Looked for at most once a minute while none is there; none: "No brightness control" as before. */
static int brightIn(io_object_t e) {             /* the display's brightness percent, MON_NA without one */
	int v = MON_NA;
	CFTypeRef p = prop1(e, "IODisplayParameters");
	if (p && CFGetTypeID(p) == CFDictionaryGetTypeID()) {
		CFTypeRef br = get((CFDictionaryRef)p, "brightness");
		if (br && CFGetTypeID(br) == CFDictionaryGetTypeID()) {
			int lo = num((CFDictionaryRef)br, "min"), hi = num((CFDictionaryRef)br, "max"), cur = num((CFDictionaryRef)br, "value");
			if (!na(lo) && !na(hi) && !na(cur) && hi > lo)
				v = mon_percent(lo, hi, cur);
		}
	}
	if (p) CFRelease(p);
	return v;
}
static int builtIn(io_object_t e) {              /* IODisplayConnectFlags & kIOConnectionBuiltIn (0x800) */
	int r = 0;
	CFTypeRef f = prop1(e, "IODisplayConnectFlags");
	if (f && CFGetTypeID(f) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)f) >= 4) {
		const uint8_t *b = CFDataGetBytePtr((CFDataRef)f);
		r = b && (b[1] & 0x08);                    /* little-endian UInt32 0x00000800 */
	}
	if (f) CFRelease(f);
	return r;
}
static long lcdMiss, panelMiss;                  /* bri7e: file scope, so mon_bright_again() can forget them */
static io_object_t lcdService(void) {
	if (lcdEntry || service(&lcdEntry, "AppleBacklightDisplay"))
		return lcdEntry;
	if (!oldDarwin())
		return 0;
	long now = time(0);
	if (lcdMiss && now - lcdMiss < 60 && now >= lcdMiss)
		return 0;
	io_object_t it = 0, e, one = 0, bi = 0;
	int n = 0;
	if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IODisplay"), &it) == 0 && it) {
		while ((e = IOIteratorNext(it)) != 0) {
			if (na(brightIn(e))) {
				IOObjectRelease(e);
				continue;
			}
			n++;
			if (!bi && builtIn(e))
				bi = e;
			else if (!one)
				one = e;
			else
				IOObjectRelease(e);
		}
		IOObjectRelease(it);
	}
	lcdEntry = bi ? bi : n == 1 ? one : 0;
	if (one && one != lcdEntry)
		IOObjectRelease(one);
	lcdMiss = lcdEntry ? 0 : now;
	return lcdEntry;
}

/* bri7e (owner, 10.5: no brightness control in the pane or the menu): without an IODisplay that has a "brightness"
   range (untested whether 10.5's NVIDIA framebuffer gets one), the brightness driver itself. ACPIBacklightPanel
   (ACPIBacklight-Leopard / -Tiger, RehabMan's ACPIBacklight 2.0.3) publishes "RawBrightness" = the last _BQC level and
   its setProperties takes {RawBrightness = number}: _BCM(number) through its command gate, then RawBrightness is
   published again. No privilege check there or in 10.4 / 10.5's is_io_registry_entry_set_properties: any user's
   IORegistryEntrySetCFProperty reaches it, as the pane's fade setting (Smooth* on the same service) already does.
   The top level: "AppleMaxBrightness" of the panel's provider (PNLF) when published (upstream and the 10 Dec
   snapshots have that line under #if 0), else 100 - _BCL levels are percentages - and then only on Darwin 9 and older
   and only while RawBrightness is 0 - 100 (an XBCM panel's raw values are not percentages). panelMax: -1 = not asked
   yet for this panelEntry, 0 = not published. A missing panel is looked for at most once a minute (polled). */
static io_object_t panelEntry;
static int panelMax = -1;
static int panelLevel(int *raw, int *max) {
	io_object_t e = polled(&panelEntry, &panelMiss, "ACPIBacklightPanel");
	if (!e)
		return 0;
	int v = -1, ok = 0;
	CFTypeRef rb = prop1(e, "RawBrightness");
	if (rb && CFGetTypeID(rb) == CFNumberGetTypeID())
		ok = CFNumberGetValue((CFNumberRef)rb, kCFNumberSInt32Type, &v) && v >= 0;
	if (rb) CFRelease(rb);
	if (!ok) {                                     /* gone (kext unloaded), or no level: look it up again later */
		IOObjectRelease(e);
		panelEntry = 0;
		panelMax = -1;
		panelMiss = time(0);
		return 0;
	}
	if (panelMax < 0) {
		io_object_t p = 0;
		panelMax = 0;
		if (IORegistryEntryGetParentEntry(e, "IOService", &p) == 0 && p) {
			CFTypeRef m = prop1(p, "AppleMaxBrightness");
			int x = 0;
			if (m && CFGetTypeID(m) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)m, kCFNumberSInt32Type, &x) && x > 0)
				panelMax = x;
			if (m) CFRelease(m);
			IOObjectRelease(p);
		}
	}
	if (panelMax <= 0 && !(oldDarwin() && v <= 100))
		return 0;
	*raw = v;
	*max = panelMax > 0 ? panelMax : 100;
	return 1;
}
/* The display path only when the display really has a "brightness" range, the test mon_read makes: an
   AppleBacklightDisplay without one must not take the sets away from the driver. */
static io_object_t lcdUsable(void) {
	io_object_t e = lcdService();
	return e && !na(brightIn(e)) ? e : 0;
}
/* shots7f P09: a real Mac whose panel has no IODisplay "brightness" (Apple silicon, recent Intel Macs): the private
   DisplayServices calls System Settings makes, through dlopen / dlsym (10.12+), on the main display */
void *dlsym(void *, const char *);
void *dlopen(const char *, int);
static int dsBright(int set, int percent) {       /* the percent (set 0) or 0 = ok (set 1); MON_NA / -1 without it */
	static int (*get)(uint32_t, float *), (*put)(uint32_t, float);
	static uint32_t (*mainId)(void);
	static int tried;
	if (!tried) {
		char rel[32] = "";
		size_t len = sizeof(rel) - 1;
		tried = 1;
		int maj = 0;
		(void)len;
		if (mon_osrelease(rel, sizeof(rel)) == 0)  /* shots7f D (tiger-sysctl) */
			for (const char *q = rel; *q >= '0' && *q <= '9'; q++)
				maj = maj * 10 + (*q - '0');
		if (maj >= 16) {
			void *h = dlopen("/System/Library/PrivateFrameworks/DisplayServices.framework/DisplayServices", 1 /* RTLD_LAZY */);
			if (h) {
				get = (int (*)(uint32_t, float *))dlsym(h, "DisplayServicesGetBrightness");
				put = (int (*)(uint32_t, float))dlsym(h, "DisplayServicesSetBrightness");
			}
			mainId = (uint32_t (*)(void))dlsym((void *)-2 /* RTLD_DEFAULT */, "CGMainDisplayID");
		}
	}
	if (!get || !put || !mainId)
		return set ? -1 : MON_NA;
	if (set)
		return put(mainId(), (float)percent / 100.0f) == 0 ? 0 : -1;
	float f = -1.0f;
	if (get(mainId(), &f) != 0 || f < 0.0f || f > 1.0f)
		return MON_NA;
	return (int)(f * 100.0f + 0.5f);
}
/* bri-acer1: the built-in panel through DisplayServices (10.12+), as macOS's slider and keys see it; MON_NA / -1 without
   it, with no built-in display that macOS can dim, or with the pref UnlockBrightness on (the raw IODisplay range) */
static int dsPanel(int set, int percent) {
	static int (*get)(uint32_t, float *), (*put)(uint32_t, float);
	static _Bool (*can)(uint32_t);
	static int32_t (*list)(uint32_t, uint32_t *, uint32_t *);
	static uint32_t (*isIn)(uint32_t);
	static int tried;
	if (!tried) {
		char rel[32] = "";
		int maj = 0;
		tried = 1;
		if (mon_osrelease(rel, sizeof(rel)) == 0)
			for (const char *q = rel; *q >= '0' && *q <= '9'; q++)
				maj = maj * 10 + (*q - '0');
		if (maj >= 16) {
			void *h = dlopen("/System/Library/PrivateFrameworks/DisplayServices.framework/DisplayServices", 1 /* RTLD_LAZY */);
			if (h) {
				get = (int (*)(uint32_t, float *))dlsym(h, "DisplayServicesGetBrightness");
				put = (int (*)(uint32_t, float))dlsym(h, "DisplayServicesSetBrightness");
				can = (_Bool (*)(uint32_t))dlsym(h, "DisplayServicesCanChangeBrightness");
			}
			list = (int32_t (*)(uint32_t, uint32_t *, uint32_t *))dlsym((void *)-2 /* RTLD_DEFAULT */, "CGGetOnlineDisplayList");
			isIn = (uint32_t (*)(uint32_t))dlsym((void *)-2, "CGDisplayIsBuiltin");
		}
	}
	if (!get || !put || !list || !isIn || mon_pref_get_int("UnlockBrightness", 0, 1, 0))
		return set ? -1 : MON_NA;
	uint32_t ids[8], n = 0, id = 0;
	if (list(8, ids, &n) != 0)
		return set ? -1 : MON_NA;
	for (uint32_t i = 0; i < n && i < 8 && !id; i++)
		if (isIn(ids[i]))
			id = ids[i];
	if (!id || (can && !can(id)))
		return set ? -1 : MON_NA;
	if (set)
		return put(id, (float)percent / 100.0f) == 0 ? 0 : -1;
	float f = -1.0f;
	if (get(id, &f) != 0 || f < 0.0f || f > 1.0f)
		return MON_NA;
	return (int)(f * 100.0f + 0.5f);
}
int mon_bright_via(void) {
	int raw, max;
	return lcdUsable() ? 1 : panelLevel(&raw, &max) ? 2 : !na(dsBright(0, 0)) ? 3 : 0;
}
void mon_bright_again(void) { lcdMiss = panelMiss = 0; }
int mon_old_os(void) { return oldDarwin(); }
void mon_read(MonReadings *r) {
	static long kbdMiss, smcMiss, lsmcMiss, dsmmMiss;
	mon_clear(r);
	/* LEDMask: only the 5920G build has it. r1529y (A-APP-4): that one value, not all 17 KB of the driver's settings */
	CFTypeRef k = prop1(polled(&kbdEntry, &kbdMiss, "ApplePS2Keyboard"), "LEDMask");
	if (k && CFGetTypeID(k) == CFNumberGetTypeID()) {
		int v = 0;
		if (CFNumberGetValue((CFNumberRef)k, kCFNumberSInt32Type, &v))
			r->kbd_leds = v;
	}
	if (k) CFRelease(k);
	CFDictionaryRef s = propsPolled(&smcEntry, &smcMiss, "SMC5920G");
	if (s) {
		uint32_t w[8];
		r->have_smc = 1;
		if (u32s(s, "cpu-temps", w, 2))
			for (int i = 0; i < 2; i++)
				r->cpu_t[i] = (w[i] > 0 && w[i] < 150) ? (int)w[i] : MON_NA;
		r->cpu_mhz[0] = num(s, "cpu0-mhz");      r->cpu_mhz[1] = num(s, "cpu1-mhz");
		r->cpu_busy_pm[0] = num(s, "cpu0-busy"); r->cpu_busy_pm[1] = num(s, "cpu1-busy");
		r->gpu_t = num(s, "gpu-temp");
		r->gpu_core = num(s, "gpu-core-mhz"); r->gpu_shader = num(s, "gpu-shader-mhz"); r->gpu_mem = num(s, "gpu-mem-mhz");
		r->ec_t = num(s, "ec-cpu-temp");
		r->mch_t = num(s, "mch-temp");
		r->fan_rpm = num(s, "fan-rpm");
		r->fan_auto = num(s, "fan-level-auto");
		r->fan_held = num(s, "fan-level-held");
		r->fan_menu = num(s, "fan-menu-level");
		r->cool = num(s, "cool-mode");
		if (u32s(s, "fan-level-rpm", w, 8))
			for (int l = 0; l < 4; l++) {
				r->lvl_rpm[l][0] = (int)w[l * 2];
				r->lvl_rpm[l][1] = (int)w[l * 2 + 1];
			}
		r->ida_s[0] = num(s, "cpu0-ida-sec"); r->ida_s[1] = num(s, "cpu1-ida-sec");
		r->tcc_s = num(s, "cpu-tcc-sec"); r->prochot_s = num(s, "cpu-prochot-sec");
		r->vid = num(s, "cpu-vid");
		r->cpu_ratio[0] = num(s, "cpu0-ratio-x10"); r->cpu_ratio[1] = num(s, "cpu1-ratio-x10");
		r->cpu_mhz_max[0] = num(s, "cpu0-mhz-max"); r->cpu_mhz_max[1] = num(s, "cpu1-mhz-max");
		r->cpu_nominal_khz = num(s, "cpu-nominal-khz");
		r->cpu_tsc_khz = num(s, "cpu-tsc-khz");
		r->max_ratio_x10 = num(s, "platform-id-max-ratio-x10");
		r->tjmax = num(s, "tjmax");
		r->plimit = num(s, "plimit-cpu");
		r->plimit_now = num(s, "plimit-now");      /* 2.9.8: SMC5920G 1.5.23 */
		r->plimit_mhz = num(s, "plimit-mhz");
		r->plimit_target = num(s, "plimit-target");
		r->throttle_s = num(s, "throttle-sec");
		r->throttle_ev = num(s, "throttle-events");
		str(get(s, "throttle"), r->throttle, sizeof(r->throttle));
		r->speed_cap = num(s, "speed-cap-mhz");    /* 26 Nov: SMC5920G 1.5.26 */
		r->speed_full = num(s, "speed-full-mhz");
		r->guard_stage = num(s, "guard-stage");
		r->guard_t = num(s, "guard-temp");
		r->up_core = num(s, "speedup-core-c");
		r->up_sensor = num(s, "speedup-sensor-c");
		str(get(s, "thermal-guard"), r->guard, sizeof(r->guard));   /* 2.9.1 */
		r->ec_gpu_t = num(s, "ec-gpu-temp");
		r->wakes = num(s, "wake-count");
		r->lid = boolean(s, "lid-open");
		r->ec_blvl = num(s, "ec-backlight");
		str(get(s, "bt-wake"), r->bt_wake, sizeof(r->bt_wake));
		str(get(s, "radio-gates"), r->gates, sizeof(r->gates));
		{
			CFTypeRef ec = get(s, "ec-ram");
			if (ec && CFGetTypeID(ec) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)ec) >= 256) {
				memcpy(r->ec, CFDataGetBytePtr((CFDataRef)ec), 256);
				r->ec_ok = 1;
			}
		}
		r->wlan = boolean(s, "wlan-radio");
		r->led_mode = num(s, "wlan-led-mode");
		r->led_user = num(s, "wlan-led-user");
		r->led_gpio = num(s, "wlan-led-gpio");
		str(get(s, "wlan-led"), r->led, sizeof(r->led));
		r->bt = boolean(s, "bt-radio");
		char tmp[200];
		if (str(get(s, "sata-boot"), tmp, sizeof(tmp))) {
			const char *h = strstr(tmp, "host LPM");
			snprintf(r->sata, sizeof(r->sata), "%s", h ? h : tmp);
		}
		/* live wake monitor of this boot first (1.5.3: "wake #1 +12s stage 5: ..."), else the previous boot's record */
		if (str(get(s, "wake-monitor"), tmp, sizeof(tmp))) {
			const char *st = strstr(tmp, "stage ");
			if (st && st[6] >= '0' && st[6] <= '7')
				r->wake_stage = st[6] - '0';
		} else {
			CFTypeRef ls = get(s, "last-sleep");
			if (ls && CFGetTypeID(ls) == CFDictionaryGetTypeID())
				r->wake_stage = num((CFDictionaryRef)ls, "stage");
		}
		CFRelease(s);
	}
	if (!r->have_smc) {
		smcSensors(r);                             /* 26 Nov: the other laptops and the real Macs */
		if (na(r->cpu_t[0]) && na(r->cpu_t[1]))
			hidSensors(r);                         /* realmac7f2: Apple silicon */
		CFDictionaryRef l = na(r->fan_rpm) || na(r->cpu_t[0]) || na(r->gpu_t) ?
			propsPolled(&lsmcEntry, &lsmcMiss, "LaptopSMC") : 0;
		if (l) {                                   /* the ThinkPads' EC fan speed (LaptopSMC fan-rpm) */
			if (na(r->fan_rpm) && boolean(l, "fan-ok") == 1)
				r->fan_rpm = num(l, "fan-rpm");
			if (na(r->cpu_t[0]))                   /* hpx7g: the HPs' thermal zones, where no SMC sensor gave them */
				r->cpu_t[0] = num(l, "temp-cpu");
			if (na(r->gpu_t))
				r->gpu_t = num(l, "temp-gpu");
			CFRelease(l);
		}
		/* r1529y (A-APP-7): the Dells' CPU temperature and fan speed from DellSMM, where nothing else gave them */
		io_object_t dm = na(r->cpu_t[0]) || na(r->fan_rpm) ? polled(&dsmmEntry, &dsmmMiss, "DellSMM") : 0;
		if (dm) {
			CFTypeRef t = na(r->cpu_t[0]) ? prop1(dm, "CPU Temperature") : 0, f = na(r->fan_rpm) ? prop1(dm, "Fan Speed") : 0;
			int v = 0;
			if (t && CFGetTypeID(t) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)t, kCFNumberSInt32Type, &v) &&
				v >= 1 && v <= 124)
				r->cpu_t[0] = v;
			if (f && CFGetTypeID(f) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)f, kCFNumberSInt32Type, &v) &&
				v >= 0 && v <= 12000)
				r->fan_rpm = v;
			if (t) CFRelease(t);
			if (f) CFRelease(f);
		}
	}
	CFDictionaryRef b = batService() ? props(&batEntry, "AppleSmartBattery") : 0;   /* leo7b: or its fallbacks */
	if (b) {
		int inst = boolean(b, "BatteryInstalled");
		r->bat_design = num(b, "DesignCapacity");
		r->bat_max = num(b, "MaxCapacity");
		/* leo7b: a fallback driver without BatteryInstalled (older IOPMPowerSource ones) has a battery when it reports a
		   capacity; AppleSmartBattery as before */
		r->bat_present = inst == 1 || (batFb && na(inst) && !na(r->bat_max) && r->bat_max > 0);
		r->bat_cycles = num(b, "CycleCount");
		r->bat_temp_c100 = num(b, "Temperature");
		r->bat_mv = num(b, "Voltage");
		r->bat_ma = snum(b, "Amperage");
		r->bat_cur = num(b, "CurrentCapacity");
		{   /* realmac7f: Apple silicon gives MaxCapacity / CurrentCapacity in percent; the mAh are in the Raw keys */
			int rm = num(b, "AppleRawMaxCapacity"), rc = num(b, "AppleRawCurrentCapacity");
			if (!na(r->bat_max) && r->bat_max <= 100 && !na(rm) && rm > 100) {
				r->bat_max = rm;
				if (!na(rc)) r->bat_cur = rc;
			}
		}
		r->bat_charging = boolean(b, "IsCharging");
		r->bat_ac = boolean(b, "ExternalConnected");
		r->bat_full = boolean(b, "FullyCharged");
		r->bat_time = num(b, "TimeRemaining");
		str(get(b, "Manufacturer"), r->bat_maker, sizeof(r->bat_maker));
		str(get(b, "DeviceName"), r->bat_name, sizeof(r->bat_name));
		CFRelease(b);
	}
	/* built-in panel: IOGraphics' AppleBacklightDisplay, whose "brightness" parameter ACPIBacklight.kext (EFI) handles
	   through LCD._BCM -> EC BLVL; the Fn keys change it too (EC -> _Q8E/_Q8F -> notify 0x86/0x87 -> ACPIBacklight) */
	/* leo7b: AppleBacklightDisplay, else the IODisplay ACPIBacklight drives (lcdService); only its IODisplayParameters */
	r->bright = mon_read_bright();
}
/* ddc1 (S1): the built-in brightness on its own; the menu app sends its changes to the external screens */
int mon_read_bright(void) {
	int v = dsPanel(0, 0);                     /* bri-acer1: as macOS sees it (10.12+) */
	io_object_t d = na(v) ? lcdService() : 0;
	if (d) {
		v = brightIn(d);
		if (na(v)) {                       /* gone, or no brightness any more: look it up again next time */
			IOObjectRelease(d);
			lcdEntry = 0;
		}
	}
	if (na(v)) {                           /* leo7b2, bri7e: the brightness driver's own level (panelLevel) */
		int raw, max;
		if (panelLevel(&raw, &max))
			v = mon_raw_to_percent(raw, max);
	}
	if (na(v))                             /* shots7f P09 */
		v = dsBright(0, 0);
	return v;
}
/* ddc1 (A10-2): the percent as the panel will read back: ACPIBacklightPanel (10.4 / 10.5) has about ten levels */
int mon_bright_round(int percent) {
	int raw, max;
	if (!na(dsPanel(0, 0)) || lcdUsable() || !panelLevel(&raw, &max))
		return percent;
	raw = mon_percent_to_raw(percent, max);
	int v = na(raw) ? MON_NA : mon_raw_to_percent(raw, max);
	return na(v) ? percent : v;
}

/* 1.8: the things the on-screen display follows, read on their own (cheap enough for twice a second):
   panel brightness percent, radio bits (bit 0 WiFi, bit 1 Bluetooth; MON_NA without SMC5920G), AC adapter (1 / 0),
   battery charge percent */
static CFTypeRef prop1(io_object_t e, const char *key) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = (e && k) ? IORegistryEntryCreateCFProperty(e, k, 0, 0) : 0;
	if (k) CFRelease(k);
	return v;
}
/* a service that is not there (other laptops: no SMC5920G) is looked up again only every 20th call */
static io_object_t lazy(io_object_t *cache, const char *cls, int *skip) {
	if (*cache)
		return *cache;
	if (*skip > 0) {
		(*skip)--;
		return 0;
	}
	if (!service(cache, cls))
		*skip = 20;
	return *cache;
}
void mon_read_quick(int *bright, int *radios, int *ac, int *charge) {
	static int skipS, skipB;
	*bright = *radios = *ac = *charge = MON_NA;    /* r1529y (A-APP-1): brightness is not read here (no caller used it) */
	io_object_t s = lazy(&smcEntry, "SMC5920G", &skipS);
	CFTypeRef w = prop1(s, "wlan-radio"), b = prop1(s, "bt-radio");
	if (w && b && CFGetTypeID(w) == CFBooleanGetTypeID() && CFGetTypeID(b) == CFBooleanGetTypeID())
		*radios = (CFBooleanGetValue((CFBooleanRef)w) ? 1 : 0) | (CFBooleanGetValue((CFBooleanRef)b) ? 2 : 0);
	if (w) CFRelease(w);
	if (b) CFRelease(b);
	io_object_t bat = skipB > 0 ? (skipB--, batEntry) : batService();   /* leo7b: with its fallbacks */
	if (!bat)
		skipB = 20;
	CFTypeRef x = prop1(bat, "ExternalConnected");
	if (x && CFGetTypeID(x) == CFBooleanGetTypeID())
		*ac = CFBooleanGetValue((CFBooleanRef)x) ? 1 : 0;
	if (x) CFRelease(x);
	CFTypeRef c = prop1(bat, "CurrentCapacity"), m = prop1(bat, "MaxCapacity");
	long long cv = 0, mv = 0;
	if (c && m && CFGetTypeID(c) == CFNumberGetTypeID() && CFGetTypeID(m) == CFNumberGetTypeID() &&
		CFNumberGetValue((CFNumberRef)c, kCFNumberSInt64Type, &cv) && CFNumberGetValue((CFNumberRef)m, kCFNumberSInt64Type, &mv) && mv > 0)
		*charge = (int)((cv * 100 + mv / 2) / mv);
	if (c) CFRelease(c);
	if (m) CFRelease(m);
}

static int set(const char *key, CFTypeRef value) {
	io_object_t e = service(&smcEntry, "SMC5920G");
	if (!e || !value)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	if (!k)
		return -1;
	int kr = IORegistryEntrySetCFProperty(e, k, value);
	CFRelease(k);
	return kr;
}

int mon_set_fan(int level) {
	int v = level < 0 ? 0 : level > 4 ? 4 : level;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	if (!n)
		return -1;
	int kr = set("fan-menu-level", n);
	CFRelease(n);
	return kr;
}

int mon_set_radio(int dev, int action) {
	static const char key[2][2][20] = {{"wlan-radio", "wlan-radio-cycle"}, {"bt-radio", "bt-radio-cycle"}};
	if (dev < 0 || dev > 1)
		return -1;
	if (action == MON_RADIO_RESTART)
		return set(key[dev][1], kCFBooleanTrue);
	return set(key[dev][0], action == MON_RADIO_ON ? kCFBooleanTrue : kCFBooleanFalse);
}

/* bri7e: without a display that has a brightness, the driver's own level: {RawBrightness = level} to ACPIBacklightPanel
   (panelLevel). Nothing is sent when the panel is at that level already (a drag sends every whole percent; the ten
   levels change far less often). */
static int setPanelRaw(int percent) {
	int raw, max;
	if (!panelLevel(&raw, &max))
		return -1;
	int want = mon_percent_to_raw(percent, max);
	if (na(want) || want <= 0)
		return -1;
	if (want == raw)
		return 0;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &want);
	CFStringRef k = CFStringCreateWithCString(0, "RawBrightness", kCFStringEncodingUTF8);
	int kr = (n && k) ? IORegistryEntrySetCFProperty(panelEntry, k, n) : -1;
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	return kr;
}

/* the same call System Preferences > Displays makes (IOGraphicsLib); no privileges needed */
int mon_set_brightness(int percent) {
	if (!na(dsPanel(0, 0)))                        /* bri-acer1: the level macOS's slider and keys use (10.12+) */
		return dsPanel(1, percent < 0 ? 0 : percent > 100 ? 100 : percent);
	io_object_t e = lcdUsable();                   /* leo7b: AppleBacklightDisplay or ACPIBacklight's IODisplay */
	if (!e) {
		int kr = setPanelRaw(percent);               /* bri7e */
		return kr == -1 && !na(dsBright(0, 0)) ? dsBright(1, percent < 0 ? 0 : percent > 100 ? 100 : percent) : kr;   /* shots7f P09 */
	}
	if (percent < 0) percent = 0;
	if (percent > 100) percent = 100;
	CFStringRef k = CFStringCreateWithCString(0, "brightness", kCFStringEncodingUTF8);
	if (!k)
		return -1;
	int kr = IODisplaySetFloatParameter(e, 0, k, (float)percent / 100.0f);
	CFRelease(k);
	return kr;
}

/* org.acer5920g.monitor: written by the app and the pane, re-applied by the app at login.
   r1529y (A-APP-3 step 1): the getters synchronize the domain at most once a second (mon_pods.c's too); a setter
   synchronizes as before and lets the next getter synchronize again */
static long gPrefSyncAt = -1;
/* r1529y (A-APP-3 step 2): the pane posts "org.acer5920g.monitor.prefs" (distributed) after each write; the app, once it
   observes that (mon_pref_watch), synchronizes only after such a post, after its own write, or 10 s after the last
   synchronize - so a pane from before this round is still seen within 10 s. The pane leaves gPrefLazy 0 (once a second). */
static int gPrefLazy;
static volatile int gPrefDirty = 1;
void mon_pref_watch(void) { gPrefLazy = 1; }
void mon_pref_dirty(void) { gPrefDirty = 1; gPrefSyncAt = -1; }   /* c7b: also when this second was read already */
void (*mon_pref_hook)(void);                       /* the pane's poster, called after each write to the domain */
void mon_pref_written(void) {
	if (mon_pref_hook)
		mon_pref_hook();
}
void mon_pref_sync_once(CFStringRef app) {
	long now = time(0);
	if (!app || gPrefSyncAt == now)
		return;
	if (gPrefLazy && !gPrefDirty && gPrefSyncAt >= 0 && now > gPrefSyncAt && now - gPrefSyncAt < 10)
		return;
	gPrefDirty = 0;
	gPrefSyncAt = now;
	CFPreferencesAppSynchronize(app);
}
void mon_pref_set_int(const char *key, int v) {
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	if (n && k && app) {
		CFPreferencesSetAppValue(k, n, app);
		CFPreferencesAppSynchronize(app);
		gPrefSyncAt = -1;
	}
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	mon_pref_written();
}

int mon_pref_get_int(const char *key, int lo, int hi, int def) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	mon_pref_sync_once(app);                       /* 1.8: the pane and the app share these (ShowOSD) */
	CFTypeRef v = (k && app) ? CFPreferencesCopyAppValue(k, app) : 0;
	int x = def;
	if (!v || CFGetTypeID(v) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &x) || x < lo ||
		x > hi)
		x = def;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	return x;
}

/* 26 Nov: KeyApp<id> / KeyBid<id> (the launch keys' "Other..." choice) */
void mon_pref_set_str(const char *key, const char *v) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	CFStringRef s = v && v[0] ? CFStringCreateWithCString(0, v, kCFStringEncodingUTF8) : 0;
	if (k && app) {
		CFPreferencesSetAppValue(k, s, app);           /* 0 removes the key */
		CFPreferencesAppSynchronize(app);
		gPrefSyncAt = -1;
	}
	if (s) CFRelease(s);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	mon_pref_written();
}

int mon_pref_get_str(const char *key, char *out, int n) {
	if (!out || n < 1)
		return -1;
	out[0] = 0;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	mon_pref_sync_once(app);
	CFTypeRef v = (k && app) ? CFPreferencesCopyAppValue(k, app) : 0;
	int ok = v && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)v, out, n, kCFStringEncodingUTF8);
	if (!ok)
		out[0] = 0;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	return ok && out[0] ? 0 : -1;
}

void mon_save_fan_pref(int level) { mon_pref_set_int("FanFloorLevel", level); }
/* 2.9.3: cool mode (SMC5920G 1.5.19). The choice is kept as CoolModeC and applied by the menu bar app at login. */
int mon_set_cool(int c) {
	int v = c <= 0 ? 0 : c < 70 ? 70 : c > 100 ? 100 : c;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	if (!n)
		return -1;
	int kr = set("cool-mode", n);
	CFRelease(n);
	/* 2.9.8: SMC5920G 1.5.19 - 1.5.21 answer kIOReturnUnsupported (0xe00002c7) for a call that holds only cool-mode,
	   after applying it (fixed in 1.5.22). The property read back says whether it took. */
	if ((uint32_t)kr == 0xE00002C7u) {
		CFDictionaryRef d = props(&smcEntry, "SMC5920G");
		if (d) {
			if (num(d, "cool-mode") == v)
				kr = 0;
			CFRelease(d);
		}
	}
	return kr;
}

int mon_set_led_gpio(int code) {
	int v = (code == 0xFF || !(code & ~0x83)) ? code : 0xFF;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	if (!n)
		return -1;
	int kr = set("wlan-led-user", n);
	CFRelease(n);
	return kr;
}

/* 3.3.2: the trackpad (VoodooPS2Trackpad 5920G tp30) logs its next `touches` extended-button touches again, for
   Collect Logs > Media keys test. An older trackpad build keeps the number and logs nothing more: still 0. */
int mon_set_tp_log(int touches) {
	static io_object_t tpEntry;
	io_object_t e = service(&tpEntry, "ApplePS2SynapticsTouchPad");
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &touches);
	CFStringRef k = CFStringCreateWithCString(0, "ExtButtonLog", kCFStringEncodingUTF8);
	int kr = (e && n && k) ? IORegistryEntrySetCFProperty(e, k, n) : -1;
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	if (kr != 0 && e) {
		IOObjectRelease(e);                        /* gone (kext reloaded?): look it up again next time */
		tpEntry = 0;
	}
	return kr;
}

/* the keyboard driver's own setProperties (command gate): which lock lights may light; the lock state is unchanged */
int mon_set_kbd_leds(int mask) {
	io_object_t e = service(&kbdEntry, "ApplePS2Keyboard");
	int v = mask & MON_KBD_ALL;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	CFStringRef k = CFStringCreateWithCString(0, "LEDMask", kCFStringEncodingUTF8);
	int kr = (e && n && k) ? IORegistryEntrySetCFProperty(e, k, n) : -1;
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	return kr;                                     /* r1529y (A-APP-6): no longer saved (KbdLedMask) or re-applied at login */
}

/* "All Lights Off": the WiFi light to Always Off and every keyboard light off, the old settings kept in the
   preferences (LightsOffLed / LightsOffKbd) for "Lights Back On". Returns the first failure, 0 = ok. */
int mon_lights_off(int off) {
	MonReadings r;
	mon_read(&r);
	int kr = 0, k2 = 0;
	if (off) {
		if (r.led_mode != MON_NA && r.led_mode != MON_LED_OFF)
			mon_pref_set_int("LightsOffLed", r.led_mode);
		if (r.kbd_leds != MON_NA && r.kbd_leds != 0)
			mon_pref_set_int("LightsOffKbd", r.kbd_leds);
		if (r.led_mode != MON_NA && (kr = mon_set_led(MON_LED_OFF)) == 0)
			mon_pref_set_int("WlanLedMode", MON_LED_OFF);
		if (r.kbd_leds != MON_NA && (k2 = mon_set_kbd_leds(0)) == 0)
			mon_pref_set_int("KbdLightsOff", 1);   /* r1529y review: the app sets them off again at login */
	} else {
		int m = mon_pref_get_int("LightsOffLed", MON_LED_AUTO, MON_LED_ON, MON_LED_AUTO);
		int b = mon_pref_get_int("LightsOffKbd", 1, MON_KBD_ALL, MON_KBD_ALL);
		if (r.led_mode != MON_NA && (kr = mon_set_led(m)) == 0)
			mon_pref_set_int("WlanLedMode", m);
		if (r.kbd_leds != MON_NA)
			k2 = mon_set_kbd_leds(b);
		mon_pref_set_str("KbdLightsOff", 0);
	}
	if (r.led_mode == MON_NA && r.kbd_leds == MON_NA)
		return -1;
	return kr ? kr : k2;
}

int mon_set_led(int mode) {
	int v = mode < MON_LED_AUTO || mode > MON_LED_OFF ? MON_LED_AUTO : mode;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	if (!n)
		return -1;
	int kr = set("wlan-led-mode", n);
	CFRelease(n);
	return kr;
}

/* CFString or CFData (AppleEFINVRAM gives unknown variables as data) -> C string */
static void text(CFTypeRef v, char *out, size_t n) {
	out[0] = 0;
	if (!v || !n)
		return;
	if (CFGetTypeID(v) == CFStringGetTypeID()) {
		str(v, out, n);
	} else if (CFGetTypeID(v) == CFDataGetTypeID()) {
		const uint8_t *p = CFDataGetBytePtr((CFDataRef)v);
		CFIndex len = CFDataGetLength((CFDataRef)v), i = 0;
		for (; i < len && (size_t)i + 1 < n && p[i] >= 0x20 && p[i] < 0x7F; i++)
			out[i] = (char)p[i];
		out[i] = 0;
	}
}

static void nvram(io_object_t opts, const char *key, char *out, size_t n) {
	out[0] = 0;
	CFStringRef k = opts ? CFStringCreateWithCString(0, key, kCFStringEncodingUTF8) : 0;
	if (!k)
		return;
	CFTypeRef v = IORegistryEntryCreateCFProperty(opts, k, 0, 0);
	CFRelease(k);
	text(v, out, n);
	if (v) CFRelease(v);
}

/* a string sysctl (its length includes the NUL); too long for out: empty */
static void sysctlStr(const char *name, char *out, size_t n) {
	/* shots7f: sysctl gives nothing at all (ENOMEM) when the value is longer than the buffer: read it into 1024 bytes
	   (xnu's longest boot line) and cut it to fit */
	char t[1024];
	size_t len = sizeof(t) - 1;
	out[0] = 0;
	if (sysctlbyname(name, t, &len, 0, 0) != 0)
		return;
	t[len < sizeof(t) ? len : sizeof(t) - 1] = 0;
	snprintf(out, n, "%s", t);
}

static void sysPlist(const char *key, char *out, size_t n) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef f = CFStringCreateWithCString(0, "/System/Library/CoreServices/SystemVersion", kCFStringEncodingUTF8);
	CFTypeRef v = (k && f) ? CFPreferencesCopyAppValue(k, f) : 0;     /* an absolute path is a valid preferences domain */
	if (!str(v, out, n))
		out[0] = 0;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (f) CFRelease(f);
}

/* little-endian number from a CFData property (vendor-id etc.), or 0 */
static uint32_t dataNum(io_object_t e, const char *key) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = k ? IORegistryEntryCreateCFProperty(e, k, 0, 0) : 0;
	uint32_t x = 0;
	if (k) CFRelease(k);
	if (v && CFGetTypeID(v) == CFDataGetTypeID()) {
		const uint8_t *p = CFDataGetBytePtr((CFDataRef)v);
		CFIndex len = CFDataGetLength((CFDataRef)v);
		for (CFIndex i = len < 4 ? len : 4; i > 0; i--)
			x = (x << 8) | p[i - 1];
	}
	if (v) CFRelease(v);
	return x;
}

/* nvgain: looked up once. By PCI id, as gain_card in nvidia-webdriver.command. It has to be the display card (class 0300) and
   the only one: beside Intel graphics (Optimus) the NVIDIA card has no screen. Tesla, Fermi and Kepler run on Apple's driver */
int mon_nv_gain(void) {
	static int n = -1;
	io_object_t it = 0, e;
	if (n < 0) {
		int intel = 0;
		n = 0;
		if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IOPCIDevice"), &it) == 0 && it) {
			while ((e = IOIteratorNext(it)) != 0) {
				if (dataNum(e, "class-code") >> 8 == 0x0300) {
					uint32_t v = dataNum(e, "vendor-id") & 0xFFFF, d = dataNum(e, "device-id") & 0xFFFF;
					if (v == 0x8086)
						intel = 1;
					else if (v == 0x10de && ((d >= 0x1340 && d < 0x1480) || (d >= 0x1600 && d < 0x1800)))
						n = 1;
					else if (v == 0x10de && d >= 0x1b00 && d < 0x1d80)
						n = 2;
				}
				IOObjectRelease(e);
			}
			IOObjectRelease(it);
		}
		if (intel)
			n = 0;
	}
	return n;
}
/* 15 Nov: the PCI ids say which laptop this is (host bridge subsystem) and what the display controller is */
static void pciInfo(MonSysInfo *s, uint32_t *hb, uint32_t *gv, int *mv) {
	io_object_t it = 0, e;
	*hb = 0; *gv = 0; *mv = 0;
	if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IOPCIDevice"), &it) != 0 || !it)
		return;
	while ((e = IOIteratorNext(it)) != 0) {
		uint32_t ven = dataNum(e, "vendor-id") & 0xFFFF, dev = dataNum(e, "device-id") & 0xFFFF;
		uint32_t cls = dataNum(e, "class-code") >> 8;
		if (ven == 0x8086 && (dev == 0x2a00 || dev == 0x2a40) && !*hb) {
			*mv = dev == 0x2a40;
			*hb = ((dataNum(e, "subsystem-vendor-id") & 0xFFFF) << 16) | (dataNum(e, "subsystem-id") & 0xFFFF);
		}
		if (cls == 0x0300 && (!*gv || ven != 0x8086)) {          /* the discrete GPU wins over the Intel one */
			*gv = ven;
			char m[48];
			CFStringRef k = CFStringCreateWithCString(0, "model", kCFStringEncodingUTF8);
			CFTypeRef v = k ? IORegistryEntryCreateCFProperty(e, k, 0, 0) : 0;
			if (k) CFRelease(k);
			text(v, m, sizeof(m));
			if (v) CFRelease(v);
			const char *t = m;
			if (!strncmp(t, "NVIDIA ", 7)) t += 7;               /* "NVIDIA GeForce 8600M GS" -> "GeForce 8600M GS" */
			if (!strncmp(t, "ATI ", 4)) t += 4;
			if (!strncmp(t, "Intel ", 6)) t += 6;
			{   /* video memory: "VRAM,totalsize" (bytes, data) or "VRAM,totalMB" */
				uint32_t vb = dataNum(e, "VRAM,totalsize"), vm = dataNum(e, "VRAM,totalMB");
				if (vb >= (1u << 20)) s->vram_mb = (int)(vb >> 20);
				else if (vm) s->vram_mb = (int)vm;
			}
			if (t[0]) snprintf(s->gpu, sizeof(s->gpu), "%s", t);
			else snprintf(s->gpu, sizeof(s->gpu), "%s", ven == 0x10de ? "NVIDIA" : ven == 0x1002 ? "ATI Radeon" :
						  dev == 0x2a02 ? "GMA X3100" : dev == 0x2a42 ? "GMA 4500MHD" : "");
		}
		IOObjectRelease(e);
	}
	IOObjectRelease(it);
	/* realmac7f (10 Dec 2026, M1 Air shots: "Unknown Unknown"): Apple silicon has no PCI display controller. Its GPU is
	   AGXAccelerator, an IOAccelerator whose "model" is "Apple M1" and "gpu-core-count" the cores; any other
	   IOAccelerator with a usable model name serves the same way. */
	if (!s->gpu[0] || !strncmp(s->gpu, "Unknown", 7)) {
		io_object_t ai = 0, a;
		if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IOAccelerator"), &ai) == 0 && ai) {
			while ((a = IOIteratorNext(ai)) != 0) {
				char m[40] = "";
				CFTypeRef v = prop1(a, "model");
				text(v, m, sizeof(m));
				if (v) CFRelease(v);
				int cores = 0;
				CFTypeRef c = prop1(a, "gpu-core-count");
				if (c && CFGetTypeID(c) == CFNumberGetTypeID())
					CFNumberGetValue((CFNumberRef)c, kCFNumberSInt32Type, &cores);
				if (c) CFRelease(c);
				IOObjectRelease(a);
				if (!m[0] || !strncmp(m, "Unknown", 7))
					continue;
				if (cores > 0) snprintf(s->gpu, sizeof(s->gpu), "%s GPU (%d-core)", m, cores);
				else snprintf(s->gpu, sizeof(s->gpu), "%s", m);
				break;
			}
			IOObjectRelease(ai);
		}
		if (!strncmp(s->gpu, "Unknown", 7))
			s->gpu[0] = 0;                      /* never show "Unknown Unknown" */
	}
}

/* 2.9.7: IODeviceTree:/efi firmware-vendor (gST->FirmwareVendor, UTF-16): "Apple" on every Intel Mac - also one started
   by OpenCore Legacy Patcher -, the BIOS maker (or EDK II) on a PC, whatever SMBIOS OpenCore shows */
static int appleFirmware(void) {
	io_object_t efi = IORegistryEntryFromPath(0, "IODeviceTree:/efi");
	CFTypeRef v = efi ? prop1(efi, "firmware-vendor") : 0;
	int apple = 0;
	if (v && CFGetTypeID(v) == CFDataGetTypeID()) {
		static const uint8_t want[10] = {'A', 0, 'p', 0, 'p', 0, 'l', 0, 'e', 0};
		const uint8_t *b = CFDataGetBytePtr((CFDataRef)v);
		apple = b && CFDataGetLength((CFDataRef)v) >= 10;
		for (int i = 0; apple && i < 10; i++)
			apple = b[i] == want[i];
	}
	if (v)
		CFRelease(v);
	if (efi)
		IOObjectRelease(efi);
	return apple;
}

/* E02 (ctl7f): the front-side bus from the CPU model, in MT/s; 0 = not a known front-side-bus CPU. Core 2 mobile
   (Merom / Penryn): T7xxx / T8xxx / T9xxx and the other 800 MT/s parts 800, T5xxx 667; the known exceptions by name. */
static int mon_fsb_model(const char *cpu) {
	static const struct { const char *n; int mts; } ex[] = {
		{"T5200", 533}, {"T5300", 533}, {"T5670", 800}, {"T5800", 800}, {"T5870", 800}, {"T5900", 800},
		{"T7200", 667}, {"T7400", 667}, {"T7600", 667},
		{"T9400", 1066}, {"T9550", 1066}, {"T9600", 1066}, {"T9800", 1066}, {"T9900", 1066},
		{"X7800", 800}, {"X7900", 800}, {"X9000", 800}, {"X9100", 1066},
		{"L7300", 800}, {"L7500", 800}, {"L7700", 800}, {0, 0}};
	const char *p;
	int i;
	if (!cpu || !strstr(cpu, "Core 2"))
		return 0;
	for (i = 0; ex[i].n; i++)
		if (strstr(cpu, ex[i].n))
			return ex[i].mts;
	for (p = cpu; *p; p++) {
		if ((p == cpu || p[-1] == ' ') && (*p == 'T' || *p == 'P') && p[1] >= '0' && p[1] <= '9' && p[2] >= '0' &&
			p[2] <= '9' && p[3] >= '0' && p[3] <= '9' && p[4] >= '0' && p[4] <= '9') {
			if (*p == 'P') return 1066;            /* P7xxx - P9xxx (Penryn, Montevina) */
			if (p[1] == '7' || p[1] == '8' || p[1] == '9') return 800;
			if (p[1] == '5') return 667;
		}
	}
	return 0;
}

void mon_sysinfo(MonSysInfo *s) {
	char tmp[96];
	uint32_t hb, gv;
	int mv;
	s->os_ver[0] = s->os_build[0] = s->model[0] = s->oc[0] = s->cfg[0] = s->smc[0] = 0;
	s->lap[0] = s->cpu[0] = s->gpu[0] = 0;
	s->kernel[0] = s->bootargs[0] = s->cpusig[0] = 0;
	s->vram_mb = s->ncpu = s->l2_kb = s->fsb_mhz = s->microcode = 0;
	s->ncore = s->l3_kb = s->fsb_raw = 0;
	s->mem_bytes = 0;
	sysctlStr("machdep.cpu.brand_string", tmp, sizeof(tmp));
	mon_cpu_short(tmp, s->cpu, sizeof(s->cpu));
	pciInfo(s, &hb, &gv, &mv);
	sysPlist("ProductVersion", s->os_ver, sizeof(s->os_ver));
	sysPlist("ProductBuildVersion", s->os_build, sizeof(s->os_build));
	if (!s->os_build[0])
		sysctlStr("kern.osversion", s->os_build, sizeof(s->os_build));
	sysctlStr("hw.model", s->model, sizeof(s->model));
	{   /* 1.8: kernel, boot arguments, CPU signature, cache, bus, memory */
		char rel[24], mach[16];
		int fam = 0, mod = 0, step = 0, mc = 0, n = 0;
		long long v = 0;
		size_t len;
		if (mon_osrelease(rel, sizeof(rel)))       /* shots7f D (tiger-sysctl): uname() on 10.4 */
			rel[0] = 0;
		sysctlStr("hw.machine", mach, sizeof(mach));
		snprintf(s->kernel, sizeof(s->kernel), "Darwin %s %s", rel, mach);
		sysctlStr("kern.bootargs", s->bootargs, sizeof(s->bootargs));
		if (!s->bootargs[0]) {                     /* shots7f D (tiger-sysctl): 10.4 has no kern.bootargs: the loader's */
			io_object_t ch = IORegistryEntryFromPath(0, "IODeviceTree:/chosen");
			CFStringRef k = ch ? CFStringCreateWithCString(0, "boot-args", kCFStringEncodingUTF8) : 0;
			CFTypeRef v = k ? IORegistryEntryCreateCFProperty(ch, k, 0, 0) : 0;
			if (v && CFGetTypeID(v) == CFDataGetTypeID()) {
				CFIndex bl = CFDataGetLength((CFDataRef)v);
				if (bl > (CFIndex)sizeof(s->bootargs) - 1)
					bl = (CFIndex)sizeof(s->bootargs) - 1;
				memcpy(s->bootargs, CFDataGetBytePtr((CFDataRef)v), (size_t)bl);
				s->bootargs[bl] = 0;
			} else if (v && CFGetTypeID(v) == CFStringGetTypeID())
				CFStringGetCString((CFStringRef)v, s->bootargs, sizeof(s->bootargs), kCFStringEncodingUTF8);
			if (v) CFRelease(v);
			if (k) CFRelease(k);
			if (ch) IOObjectRelease(ch);
		}
		len = sizeof(fam); sysctlbyname("machdep.cpu.family", &fam, &len, 0, 0);
		len = sizeof(mod); sysctlbyname("machdep.cpu.model", &mod, &len, 0, 0);
		len = sizeof(step); sysctlbyname("machdep.cpu.stepping", &step, &len, 0, 0);
		len = sizeof(mc); sysctlbyname("machdep.cpu.microcode_version", &mc, &len, 0, 0);
		snprintf(s->cpusig, sizeof(s->cpusig), "Family %d" " \xC2\xB7 " "model %d" " \xC2\xB7 " "stepping %d", fam, mod, step);
		s->microcode = mc;
		len = sizeof(n); s->ncpu = sysctlbyname("hw.ncpu", &n, &len, 0, 0) == 0 ? n : 0;
		len = sizeof(v); v = 0; s->l2_kb = sysctlbyname("hw.l2cachesize", &v, &len, 0, 0) == 0 ? (int)(v >> 10) : 0;
		len = sizeof(n); n = 0; s->ncore = sysctlbyname("hw.physicalcpu", &n, &len, 0, 0) == 0 ? n : 0;
		len = sizeof(v); v = 0; s->l3_kb = sysctlbyname("hw.l3cachesize", &v, &len, 0, 0) == 0 ? (int)(v >> 10) : 0;
		len = sizeof(v); v = 0; s->fsb_mhz = sysctlbyname("hw.busfrequency", &v, &len, 0, 0) == 0 ? (int)((v + 500000) / 1000000) : 0;
		s->fsb_raw = s->fsb_mhz;                   /* E02: the bus from the CPU model; the reported clock x 4 only for an
		                                             unknown CPU (a base clock: under 500 MHz; a figure above is kept) */
		s->fsb_mhz = mon_fsb_model(s->cpu) ? mon_fsb_model(s->cpu) : s->fsb_raw > 0 && s->fsb_raw < 500 ? s->fsb_raw * 4 : s->fsb_raw;
		len = sizeof(v); v = 0; s->mem_bytes = sysctlbyname("hw.memsize", &v, &len, 0, 0) == 0 ? v : 0;
	}
	/* the EFI's own variables (Apple GUID: 10.5 - 10.7's AppleEFINVRAM shows no other namespace), then OpenCore's */
	io_object_t o = IORegistryEntryFromPath(0, "IODeviceTree:/options");
	nvram(o, "acer5920g-opencore", s->oc, sizeof(s->oc));
	if (!s->oc[0])
		nvram(o, "4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version", s->oc, sizeof(s->oc));
	nvram(o, "acer5920g-config", s->cfg, sizeof(s->cfg));
	nvram(o, "acer5920g-model", s->lap, sizeof(s->lap));     /* install-efi's laptop profile */
	{   /* 2.9.6: the PC's own SMBIOS names (OpenCore ExposeSensitiveData 0x8) */
		char bv[48] = "", bp[48] = "";
		nvram(o, "4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:oem-vendor", s->oem_vendor, sizeof(s->oem_vendor));
		nvram(o, "4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:oem-product", s->oem_product, sizeof(s->oem_product));
		nvram(o, "4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:oem-board-vendor", bv, sizeof(bv));
		nvram(o, "4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:oem-board-product", bp, sizeof(bp));
		snprintf(s->oem_board, sizeof(s->oem_board), "%s%s%s", bv, bv[0] && bp[0] ? " " : "", bp);
	}
	if (!s->lap[0])
		snprintf(s->lap, sizeof(s->lap), "%s", mon_lap_detect(hb, gv, mv));
	if (o)
		IOObjectRelease(o);
	CFDictionaryRef d = props(&smcEntry, "SMC5920G");
	s->smc_loaded = d != 0;
	if (d) {
		char cls[128] = "";                    /* io_name_t */
		if (IOObjectGetClass(smcEntry, cls) == 0 && !strncmp(cls, "SMC", 3))
			snprintf(s->smc_name, sizeof(s->smc_name), "%s", cls);
		s->smc_radio = get(d, "wlan-radio") || get(d, "bt-radio");
		s->smc_led = get(d, "wlan-led-card") != 0;   /* voodoo1 */
		str(get(d, "smc5920g-version"), tmp, sizeof(tmp));
		snprintf(s->smc, sizeof(s->smc), "%s", tmp);
		CFRelease(d);
	}
	{   /* 2.9: firmware description and the identity tier */
		io_object_t rom = IORegistryEntryFromPath(0, "IODeviceTree:/rom");
		static const char *key[3] = {"vendor", "version", "release-date"};
		char *out[3] = {s->fw_vendor, s->fw_ver, s->fw_date};
		size_t len[3] = {sizeof(s->fw_vendor), sizeof(s->fw_ver), sizeof(s->fw_date)};
		for (int i = 0; i < 3; i++) {
			CFTypeRef v = prop1(rom, key[i]);
			text(v, out[i], len[i]);
			if (v) CFRelease(v);
		}
		if (rom)
			IOObjectRelease(rom);
		io_object_t mem = IORegistryEntryFromPath(0, "IODeviceTree:/memory");   /* 26 Nov: the first slot's type and speed */
		CFTypeRef mv1 = prop1(mem, "dimm-types");
		text(mv1, s->mem_type, sizeof(s->mem_type));
		if (mv1) CFRelease(mv1);
		mv1 = prop1(mem, "dimm-speeds");
		text(mv1, s->mem_speed, sizeof(s->mem_speed));
		if (mv1) CFRelease(mv1);
		if (mem)
			IOObjectRelease(mem);
		static io_object_t vsmc, fsmc, asmc;
		CFDictionaryRef l = props(&lsmcEntry, "LaptopSMC");    /* 26 Nov */
		s->lsmc[0] = s->lsmc_kind[0] = 0;
		if (l) {
			str(get(l, "laptopsmc-version"), s->lsmc, sizeof(s->lsmc));
			str(get(l, "kind"), s->lsmc_kind, sizeof(s->lsmc_kind));
			gLapName[0] = 0;                       /* ui7l: the driver's own app-name, else from its kind */
			str(get(l, "app-name"), gLapName, sizeof(gLapName));
			if (!gLapName[0]) {
				const char *k = s->lsmc_kind;
				snprintf(gLapName, sizeof(gLapName), "%s", !strcmp(k, "ThinkPad") || !strcmp(k, "ThinkBook") ? "ThinkSMC" :
					!strcmp(k, "IdeaPad") ? "IdeaSMC" : !strcmp(k, "Yoga") ? "YogaSMC" : !strcmp(k, "Legion") ||
					!strcmp(k, "LOQ") ? "LegionSMC" : !strcmp(k, "HP") ? "EnvySMC" : "LaptopSMC");
			}
			if (!s->lsmc[0])
				snprintf(s->lsmc, sizeof(s->lsmc), "1.0");
			CFRelease(l);
		}
		if (s->smc_loaded)
			s->tier = MON_TIER_ASPIRE;
		else if (s->lsmc[0])
			s->tier = MON_TIER_LAPTOP;
		else if (s->oc[0] && appleFirmware() && !service(&vsmc, "VirtualSMC") && !service(&fsmc, "FakeSMC"))
			s->tier = MON_TIER_VINTAGE;         /* 2.9.7: a real Mac started by OpenCore Legacy Patcher */
		else if (s->oc[0] || service(&vsmc, "VirtualSMC") || service(&fsmc, "FakeSMC") || !service(&asmc, "AppleSMC"))
			s->tier = MON_TIER_LEGACY;
		else
			s->tier = MON_TIER_VINTAGE;
	}
	s->mac_name[0] = 0;
	if (s->tier == MON_TIER_VINTAGE) {             /* shots7f P02 / P12: a real Mac's own name and firmware */
		io_object_t root = IORegistryEntryFromPath(0, "IODeviceTree:/");
		CFTypeRef v = prop1(root, "product-name");    /* Apple silicon: "MacBook Air (M1, 2020)" */
		text(v, s->mac_name, sizeof(s->mac_name));
		if (v) CFRelease(v);
		if (!s->fw_ver[0]) {                       /* Apple silicon has no IODeviceTree:/rom */
			v = prop1(root, "system-firmware-version");
			text(v, s->fw_ver, sizeof(s->fw_ver));
			if (v) CFRelease(v);
			if (s->fw_ver[0] && !s->fw_vendor[0])
				snprintf(s->fw_vendor, sizeof(s->fw_vendor), "Apple");
		}
		if (root)
			IOObjectRelease(root);
		static const struct { const char *id, *name; } kMacs[] = {   /* Intel: the family of the model ID */
			{"MacBookPro", "MacBook Pro"}, {"MacBookAir", "MacBook Air"}, {"MacBook", "MacBook"}, {"iMacPro", "iMac Pro"},
			{"iMac", "iMac"}, {"Macmini", "Mac mini"}, {"MacPro", "Mac Pro"}, {"Xserve", "Xserve"}, {0, 0}};
		for (int i = 0; !s->mac_name[0] && kMacs[i].id; i++) {
			size_t l = strlen(kMacs[i].id);
			if (!strncmp(s->model, kMacs[i].id, l) && s->model[l] >= '0' && s->model[l] <= '9')
				snprintf(s->mac_name, sizeof(s->mac_name), "%s", kMacs[i].name);
		}
	}
}

const char *mon_tier_name(int tier) {
	return tier == MON_TIER_VINTAGE ? "MacintoshSMC" : tier == MON_TIER_LEGACY ? "LegacySMC" : tier == MON_TIER_LAPTOP ?
		(gLapName[0] ? gLapName : "LaptopSMC") : "AspireSMC";             /* ui7l: the owner's naming family */
}

/* ---- 26 Nov: LaptopSMC.kext (HP / Lenovo vendor controls; tools/laptopsmc/README.md) */

/* a switch the kext publishes as a boolean (most) or a number (kbd-light on the IdeaPads) */
static int onoff(CFDictionaryRef d, const char *key) {
	int b = boolean(d, key);
	if (b != MON_NA)
		return b;
	b = num(d, key);
	return b == MON_NA ? MON_NA : b != 0;
}

/* hpcare1: CFArray through dlsym (CoreFoundation 10.4+), as mon_lsmc_set_curve's CFDataCreate */
static CFIndex (*lsArrN)(CFTypeRef);
static CFTypeRef (*lsArrAt)(CFTypeRef, CFIndex);
static int lsArr(CFTypeRef a) {                /* 1 = an array, and its two functions are there */
	CFTypeID (*t)(void) = (CFTypeID (*)(void))dlsym((void *)-2, "CFArrayGetTypeID");   /* sym-ok: CoreFoundation 10.4+ */
	lsArrN = (CFIndex (*)(CFTypeRef))dlsym((void *)-2, "CFArrayGetCount");             /* sym-ok: CoreFoundation 10.4+ */
	lsArrAt = (CFTypeRef (*)(CFTypeRef, CFIndex))dlsym((void *)-2, "CFArrayGetValueAtIndex");   /* sym-ok: CoreFoundation 10.4+ */
	return t && lsArrN && lsArrAt && CFGetTypeID(a) == t();
}
void mon_lsmc_read(MonLaptop *l) {
	memset(l, 0, sizeof(*l));
	int *na[] = {&l->events, &l->last_event, &l->perf, &l->start[0], &l->start[1], &l->stop[0], &l->stop[1],
		&l->inhibit[0], &l->inhibit[1], &l->discharge[0], &l->discharge[1], &l->kbd, &l->kbd_max, &l->fan_rpm,
		&l->cons, &l->rapid, &l->fnlock, &l->usb, &l->hotkeys};
	for (unsigned i = 0; i < sizeof(na) / sizeof(na[0]); i++)
		*na[i] = MON_NA;
	CFDictionaryRef d = props(&lsmcEntry, "LaptopSMC");
	if (!d)
		return;
	l->loaded = 1;
	str(get(d, "kind"), l->kind, sizeof(l->kind));
	str(get(d, "laptopsmc-version"), l->ver, sizeof(l->ver));
	l->events = num(d, "event-count");
	l->last_event = num(d, "event-last");
	l->perf_ok = boolean(d, "perf-mode-ok") == 1;
	l->perf = l->perf_ok ? num(d, "perf-mode") : MON_NA;
	for (int b = 0; b < 2; b++) {
		char k[24];
		l->thr_ok[b] = boolean(d, b ? "charge-thresholds-2" : "charge-thresholds") == 1;
		snprintf(k, sizeof(k), "charge-start-%d", b + 1); l->start[b] = num(d, k);
		snprintf(k, sizeof(k), "charge-stop-%d", b + 1);  l->stop[b] = num(d, k);
		snprintf(k, sizeof(k), "inhibit-charge-%d", b + 1); l->inhibit[b] = onoff(d, k);
		snprintf(k, sizeof(k), "force-discharge-%d", b + 1); l->discharge[b] = onoff(d, k);
	}
	l->inhibit_ok = boolean(d, "inhibit-charge-ok") == 1;
	l->discharge_ok = boolean(d, "force-discharge-ok") == 1;
	l->kbd_ok = boolean(d, "kbd-light-ok") == 1;
	l->kbd = num(d, "kbd-light");
	l->kbd_max = num(d, "kbd-light-max");
	l->mute_ok = boolean(d, "mute-led-ok") == 1;
	l->mic_ok = boolean(d, "mic-led-ok") == 1;
	l->fan_ok = boolean(d, "fan-ok") == 1;
	l->fan_rpm = l->fan_ok ? num(d, "fan-rpm") : MON_NA;
	l->cons_ok = boolean(d, "conservation-ok") == 1;     l->cons = onoff(d, "conservation");
	l->rapid_ok = boolean(d, "rapid-charge-ok") == 1;    l->rapid = onoff(d, "rapid-charge");
	l->fnlock_ok = boolean(d, "fn-lock-ok") == 1;        l->fnlock = onoff(d, "fn-lock");
	l->usb_ok = boolean(d, "usb-charging-ok") == 1;      l->usb = onoff(d, "usb-charging");
	l->hotkeys = onoff(d, "hotkeys-on");
	{   /* hpx7g: LaptopSMC 1.2.0 */
		static const char *const tk[7] = {"temp-cpu", "temp-gpu", "temp-ext", "temp-local", "temp-battery", "temp-charger",
			"temp-chipset"};
		l->cpu_policy = num(d, "cpu-nobattery-policy");
		l->cpu_ok = l->cpu_policy != MON_NA;   /* (na is the list above here) */
		l->cpu_ratio = num(d, "cpu-ratio");
		l->cpu_bdph = onoff(d, "cpu-bdprochot");
		l->cpu_phseen = onoff(d, "cpu-prochot-seen");
		l->cpu_limit = num(d, "cpu-limit-reasons");
		l->cpu_pl2 = num(d, "cpu-pl2-watts");
		l->cpu_nobat = onoff(d, "cpu-nobattery-active");
		l->cpu_reasserts = num(d, "cpu-bdprochot-reasserts");
		l->fan_tgt = num(d, "fan-target-rpm");
		l->fan_tgt_ok = l->fan_tgt != MON_NA;
		l->fan_set = num(d, "fan-rpm-set");
		l->fan_ctl_ok = boolean(d, "fan-control-ok") == 1;
		for (int i = 0; i < 7; i++)
			if ((l->temp[i] = num(d, tk[i])) != MON_NA)
				l->temp_n++;
		l->tab_ok = get(d, "tablet-input-on") != 0;
		l->tab_off = onoff(d, "tablet-input-off");
	}
	if (boolean(d, "battery-care-ok") == 1 || get(d, "hp-sensors")) {   /* hpcare1: EnvySMC 1.0.2 */
		CFTypeRef a = get(d, "battery-care-values"), h = get(d, "hp-sensors");
		str(get(d, "battery-care-name"), l->care_name, sizeof(l->care_name));
		str(get(d, "battery-care"), l->care, sizeof(l->care));
		str(get(d, "battery-care-pending"), l->care_pend, sizeof(l->care_pend));
		l->care_ro = boolean(d, "battery-care-readonly") == 1;
		l->care_err = num(d, "battery-care-error");
		if (l->care_err == MON_NA)
			l->care_err = 0;
		if (a && lsArr(a))
			for (CFIndex i = 0; i < lsArrN(a) && l->care_n < 8; i++)
				l->care_n += str(lsArrAt(a, i), l->care_val[l->care_n], sizeof(l->care_val[0]));
		l->care_ok = boolean(d, "battery-care-ok") == 1 && l->care_n > 0;
		if (h && lsArr(h))
			for (CFIndex i = 0; i < lsArrN(h) && l->sen_n < 16; i++) {
				CFTypeRef e = lsArrAt(h, i);
				char k[8];
				if (!e || CFGetTypeID(e) != CFDictionaryGetTypeID() || !str(get((CFDictionaryRef)e, "kind"), k, sizeof(k)) ||
					!str(get((CFDictionaryRef)e, "name"), l->sen[l->sen_n].name, sizeof(l->sen[0].name)))
					continue;
				l->sen[l->sen_n].kind = k[0];
				l->sen[l->sen_n].v = num((CFDictionaryRef)e, "value");
				l->sen_n += l->sen[l->sen_n].v != MON_NA;
			}
	}
	{   /* ui7m-b: ThinkSMC / EnvySMC 1.0.1 */
		CFTypeRef c = get(d, "fan-curve");
		if (c && CFGetTypeID(c) == CFDataGetTypeID()) {
			CFIndex n = CFDataGetLength((CFDataRef)c);
			if (n > 16)
				n = 16;
			n &= ~(CFIndex)1;
			if (n > 0)
				memcpy(l->curve, CFDataGetBytePtr((CFDataRef)c), (size_t)n);
			l->curve_n = (int)(n / 2);
			l->curve_ok = 1;
		}
		l->curve_on = onoff(d, "fan-curve-on");
		l->curve_temp = num(d, "fan-curve-temp");
		l->stop_ok = boolean(d, "fan-stop-ok") == 1;
		l->safe = boolean(d, "safe-mode") == 1;
		l->lap_mode = onoff(d, "lap-mode") == 1;
		l->skin = onoff(d, "skin-protect") == 1;
		l->fan_n = num(d, "fan-count");
		l->fan_rpm2 = num(d, "fan-rpm-2");
		l->max_ok = boolean(d, "fan-max-ok") == 1;
		l->fan_max = onoff(d, "fan-max");
		l->posture_ok = boolean(d, "posture-ok") == 1;
		l->posture = num(d, "posture");
		l->tab_mode = onoff(d, "tablet-mode") == 1;
		if (!l->tab_ok && l->posture_ok)       /* Lenovo 1.0.1: tablet-input-on where posture-ok */
			l->tab_ok = get(d, "tablet-input-on") != 0;
	}
	CFRelease(d);
}

/* ui7m-b: a boolean key (fan-curve-on, fan-max) and the fan-curve data; the driver reads each back */
int mon_lsmc_set_bool(const char *key, int on) {
	io_object_t e = service(&lsmcEntry, "LaptopSMC");
	if (!e)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	int kr = k ? IORegistryEntrySetCFProperty(e, k, on ? kCFBooleanTrue : kCFBooleanFalse) : -1;
	if (k) CFRelease(k);
	return kr;
}
int mon_lsmc_set_curve(const unsigned char *c, int n) {
	static CFDataRef (*mk)(CFAllocatorRef, const uint8_t *, CFIndex);
	if (!mk)
		mk = (CFDataRef (*)(CFAllocatorRef, const uint8_t *, CFIndex))dlsym((void *)-2, "CFDataCreate");   /* sym-ok: CoreFoundation 10.4+ */
	io_object_t e = service(&lsmcEntry, "LaptopSMC");
	if (!e || !mk || n < 1 || n > 8)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, "fan-curve", kCFStringEncodingUTF8);
	CFDataRef v = mk(0, c, (CFIndex)(2 * n));
	int kr = (k && v) ? IORegistryEntrySetCFProperty(e, k, v) : -1;
	if (k) CFRelease(k);
	if (v) CFRelease(v);
	return kr;
}
int mon_lsmc_set_str(const char *key, const char *v) {   /* hpcare1 */
	io_object_t e = service(&lsmcEntry, "LaptopSMC");
	if (!e)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8), s = CFStringCreateWithCString(0, v, kCFStringEncodingUTF8);
	int kr = (k && s) ? IORegistryEntrySetCFProperty(e, k, s) : -1;
	if (k) CFRelease(k);
	if (s) CFRelease(s);
	return kr;
}
int mon_lsmc_curve_parse(const char *s, unsigned char *c) {
	int n = 0;
	while (s && *s && n < 8) {
		int t = 0, lv = 0;
		if (sscanf(s, "%d:%d", &t, &lv) != 2 || t < 20 || t > 84 || lv < 1 || (lv > 7 && lv != 0x40))
			break;
		c[2 * n] = (unsigned char)t, c[2 * n + 1] = (unsigned char)lv, n++;
		s = strchr(s, ',');
		if (s)
			s++;
	}
	return n;
}

/* one control: the kext's setProperties takes a number (or a boolean) per key and answers kIOReturnUnsupported for a
   control the firmware does not have; 0 = ok */
int mon_lsmc_set(const char *key, int v) {
	io_object_t e = service(&lsmcEntry, "LaptopSMC");
	if (!e)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	int kr = (k && n) ? IORegistryEntrySetCFProperty(e, k, n) : -1;
	if (k) CFRelease(k);
	if (n) CFRelease(n);
	return kr;
}

/* ThinkPad thresholds: the firmware takes a start below the stop, so the order depends on the direction (raising: the
   stop first; lowering: the start first). Start = stop - 5 %; full = start 0 (the firmware's default) and stop 100.
   Both batteries when there are two. 0 = ok */
int mon_lsmc_charge(const MonLaptop *l, int stop) {
	int start = stop >= 100 ? 0 : stop - 5, r = 0, any = 0;
	if (stop < 20 || stop > 100)
		return -1;
	for (int b = 0; b < 2; b++) {
		if (!l->thr_ok[b])
			continue;
		char ks[24], kt[24];
		snprintf(ks, sizeof(ks), "charge-start-%d", b + 1);
		snprintf(kt, sizeof(kt), "charge-stop-%d", b + 1);
		int cur = l->stop[b] == MON_NA ? 100 : l->stop[b];
		any = 1;
		if (stop >= cur) {
			r |= mon_lsmc_set(kt, stop);
			r |= mon_lsmc_set(ks, start);
		} else {
			r |= mon_lsmc_set(ks, start);
			r |= mon_lsmc_set(kt, stop);
		}
	}
	return any ? r : -1;
}

/* events (hot keys, system events) arrive as IOGeneralInterest messages kLaptopSMCEvent = 0xE3FF81C1, argument = the
   event code. The port's run-loop source goes on the main run loop; 0 = watching, -1 no LaptopSMC (yet) */
typedef struct IONotificationPort *IONotificationPortRef;
typedef struct __CFRunLoopSource *CFRunLoopSourceRef;
typedef void (*MonInterestCb)(void *refcon, io_object_t service, uint32_t type, void *arg);
extern IONotificationPortRef IONotificationPortCreate(uint32_t masterPort);
extern CFRunLoopSourceRef IONotificationPortGetRunLoopSource(IONotificationPortRef port);
extern kern_return_t IOServiceAddInterestNotification(IONotificationPortRef port, io_object_t service,
	const char *interestType, MonInterestCb cb, void *refcon, io_object_t *notification);
extern void CFRunLoopAddSource(CFRunLoopRef rl, CFRunLoopSourceRef source, CFStringRef mode);
static void (*lsmcFn)(unsigned code, void *ctx);
static void *lsmcCtx;
static io_object_t lsmcNote, lsmcWatched;
static void lsmcCb(void *refcon, io_object_t svc, uint32_t type, void *arg) {
	if (type == 0xE3FF81C1u && lsmcFn)
		lsmcFn((unsigned)(uintptr_t)arg, lsmcCtx);
	else if (type == 0xE0000010u) {                    /* kIOMessageServiceIsTerminated: watch again when it is back */
		if (lsmcNote) IOObjectRelease(lsmcNote);
		lsmcNote = 0;
		lsmcWatched = 0;
		if (lsmcEntry) IOObjectRelease(lsmcEntry);
		lsmcEntry = 0;
		if (dsmmEntry) IOObjectRelease(dsmmEntry);   /* r1529y */
		dsmmEntry = 0;
	}
}
int mon_lsmc_watch(void (*fn)(unsigned code, void *ctx), void *ctx) {
	static IONotificationPortRef port;
	io_object_t e = service(&lsmcEntry, "LaptopSMC");
	lsmcFn = fn;
	lsmcCtx = ctx;
	if (!e)
		return -1;
	if (lsmcNote && lsmcWatched == e)
		return 0;
	if (!port) {
		port = IONotificationPortCreate(0);
		if (!port)
			return -2;
		CFRunLoopAddSource(CFRunLoopGetMain(), IONotificationPortGetRunLoopSource(port), kCFRunLoopCommonModes);
	}
	if (lsmcNote) {
		IOObjectRelease(lsmcNote);
		lsmcNote = 0;
	}
	if (IOServiceAddInterestNotification(port, e, "IOGeneralInterest", lsmcCb, 0, &lsmcNote) != 0) {
		lsmcNote = 0;
		return -3;
	}
	lsmcWatched = e;
	return 0;
}

/* B1 (review 3, 9 Dec): SMC5920G sends kIOMessageServicePropertyChange (0xE000000B) to its interest clients whenever its
   own 2 s poll (pollRadios) finds wlan-radio / bt-radio changed, and at once after a switch asked for here or in the pane:
   the front buttons and the pane's switches show without fast polling. Called after each mon_read_quick: no lookup of
   its own (the read's SMC5920G), nothing to do once watching, one try per SMC5920G (a failed one is not retried) */
static void (*radioFn)(void);
static io_object_t radioNote, radioWatched;
static void radioCb(void *refcon, io_object_t svc, uint32_t type, void *arg) {
	if (type == 0xE000000Bu && radioFn)
		radioFn();
	else if (type == 0xE0000010u) {                    /* kIOMessageServiceIsTerminated: watch the next one */
		if (radioNote) IOObjectRelease(radioNote);
		radioNote = radioWatched = 0;
	}
}
int mon_radio_watch(void (*fn)(void)) {
	static IONotificationPortRef port;
	io_object_t e = smcEntry;
	radioFn = fn;
	if (!e)
		return -1;
	if (radioWatched == e)
		return radioNote ? 0 : -3;
	if (radioNote) {
		IOObjectRelease(radioNote);
		radioNote = 0;
	}
	radioWatched = e;
	if (!port) {
		port = IONotificationPortCreate(0);
		if (!port)
			return -2;
		CFRunLoopAddSource(CFRunLoopGetMain(), IONotificationPortGetRunLoopSource(port), kCFRunLoopCommonModes);
	}
	if (IOServiceAddInterestNotification(port, e, "IOGeneralInterest", radioCb, 0, &radioNote) != 0) {
		radioNote = 0;
		return -3;
	}
	return 0;
}

/* 1.8: VoodooHDA's per-device sound treatment has no Info.plist defaults for "Enhance stereo" / "Stereo base" and
   forgets them at every start; the owner's defaults are sent the way its preference pane does (user client method 0,
   action 0x60 = set math: byte 1 device tab, byte 2 bit 0 SSE2 / bit 1 enhance stereo, byte 3 noise | base << 4).
   Device tabs on the 5920G: 0 speakers, 1 S/PDIF, 2 HDMI, 3 microphone, 4 line-in. Outputs: SSE2 + enhance stereo,
   noise reduction 8, base 7 (centre). Inputs: SSE2 only, noise reduction 4 (it works by dropping low bits: more than
   that roughens speech). Returns 0 when every call was accepted, -1 when VoodooHDA is not loaded. */
extern kern_return_t IOServiceOpen(io_object_t service, uint32_t owningTask, uint32_t type, uint32_t *connect);
extern kern_return_t IOServiceClose(uint32_t connect);
extern kern_return_t IOConnectCallStructMethod(uint32_t connect, uint32_t selector, const void *in, size_t inCnt, void *out, size_t *outCnt);
#ifdef __i386__
#pragma weak IOConnectCallStructMethod                 /* 10.5 and later */
#endif
int mon_vhda_defaults(void) {
	io_object_t s = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("VoodooHDADevice"));
	uint32_t c = 0;
	int kr = 0;
	if (!s)
		return -1;
#ifdef __i386__
	mon_oldStructFn old = IOConnectCallStructMethod ? 0 : mon_old_struct();   /* voodoo-104 (shots7f D): 10.4's call */
	if (!IOConnectCallStructMethod && !old) {
		IOObjectRelease(s);
		return -3;
	}
#endif
	if (IOServiceOpen(s, mach_task_self_, 0, &c) != 0 || !c) {
		IOObjectRelease(s);
		return -2;
	}
	for (int ch = 0; ch < 5; ch++) {
		uint8_t in[4] = {0x60, (uint8_t)ch, (uint8_t)(ch < 3 ? 3 : 1), (uint8_t)((ch < 3 ? 8 : 4) | (7 << 4))}, out[8];
		size_t n = 4;
#ifdef __i386__
		uint32_t on = 4;
		int r = old ? old(c, 0, 4, &on, in, out) : IOConnectCallStructMethod(c, 0, in, 4, out, &n);
#else
		int r = IOConnectCallStructMethod(c, 0, in, 4, out, &n);
#endif
		if (r && !kr)
			kr = r;
	}
	IOServiceClose(c);
	IOObjectRelease(s);
	return kr;
}

/* ---- 26 Nov: the sensors on a machine without SMC5920G, through Apple's SMC interface (the AppleSMC user client):
   VirtualSMC answers it on the PCs with its plug-ins (SMCProcessor: CPU package and cores, the Intel GPU; SMCSuperIO /
   SMCDellSensors: the fan), a real Mac's own SMC on a Mac. Struct method 2 with Apple's 80-byte SMCParamStruct:
   command 9 reads a key's size and type, command 5 its bytes (big-endian). */
typedef struct {
	uint32_t key;
	uint8_t vers[6], pad0[2];
	uint8_t plimit[16];
	uint32_t size, type;
	uint8_t attr, pad1[3];
	uint8_t result, status, data8, pad2;
	uint32_t data32;
	uint8_t bytes[32];
} SmcParam;
_Static_assert(sizeof(SmcParam) == 80, "SMCParamStruct is 80 bytes");
static uint32_t smcConn;
static int smcState;                                   /* 0 not open yet, 1 open, -1 none on this machine */
static int smcOpen(void) {
	static int tries;
	if (smcState)
		return smcState > 0;
#ifdef __i386__
	if (!IOConnectCallStructMethod) {                  /* 10.4 */
		smcState = -1;
		return 0;
	}
#endif
	io_object_t s = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("AppleSMC"));
	if (!s) {
		if (++tries >= 5)                              /* VirtualSMC is up long before the login: give up after a few */
			smcState = -1;
		return 0;
	}
	int r = IOServiceOpen(s, mach_task_self_, 0, &smcConn);
	IOObjectRelease(s);
	smcState = r == 0 && smcConn ? 1 : -1;
	return smcState > 0;
}
static uint32_t k4(const char *k) {
	return (uint32_t)(uint8_t)k[0] << 24 | (uint32_t)(uint8_t)k[1] << 16 | (uint32_t)(uint8_t)k[2] << 8 | (uint8_t)k[3];
}
static int smcCall(SmcParam *in, SmcParam *out) {
	size_t n = sizeof(*out);
	memset(out, 0, sizeof(*out));
	/* sym-ok: weak and NULL on 10.4, but smcOpen() refuses there and smcSensors() returns before any smcKey() */
	return IOConnectCallStructMethod(smcConn, 2, in, sizeof(*in), out, &n) == 0 && out->result == 0 ? 0 : -1;
}
/* a key as a whole number (temperatures in degrees, fans in rpm), MON_NA when the SMC does not have it; sizes and types
   are looked up once per key (a missing key is remembered as missing) */
static int smcKey(const char *name) {
	static struct { uint32_t key, type, size; } cache[40];
	static int nc;
	uint32_t key = k4(name);
	SmcParam in, out;
	int i = 0;
	while (i < nc && cache[i].key != key)
		i++;
	if (i == nc) {
		if (nc == (int)(sizeof(cache) / sizeof(cache[0])))
			return MON_NA;
		memset(&in, 0, sizeof(in));
		in.key = key;
		in.data8 = 9;                                  /* read key info */
		cache[nc].key = key;
		cache[nc].size = smcCall(&in, &out) == 0 && out.size > 0 && out.size <= 32 ? out.size : 0;
		cache[nc].type = out.type;
		nc++;
	}
	if (!cache[i].size)
		return MON_NA;
	memset(&in, 0, sizeof(in));
	in.key = key;
	in.size = cache[i].size;
	in.data8 = 5;                                      /* read bytes */
	if (smcCall(&in, &out) != 0)
		return MON_NA;
	const uint8_t *b = out.bytes;
	uint32_t t = cache[i].type, z = cache[i].size;
	if (t == k4("sp78") && z == 2) {                   /* signed 7.8 */
		int v = (int16_t)(b[0] << 8 | b[1]);
		return (v + (v >= 0 ? 128 : -128)) / 256;
	}
	if (t == k4("fpe2") && z == 2)                     /* unsigned 14.2 */
		return (b[0] << 8 | b[1]) >> 2;
	if (t == k4("ui8 ") && z >= 1)
		return b[0];
	if (t == k4("ui16") && z == 2)
		return b[0] << 8 | b[1];
	if (t == k4("flt ") && z == 4) {                   /* little-endian float (the newer Macs) */
		float f;
		memcpy(&f, b, 4);
		return f > -1000.0f && f < 100000.0f ? (int)(f + (f >= 0 ? 0.5f : -0.5f)) : MON_NA;
	}
	return MON_NA;
}
static int smcTemp(const char *const *keys, int n) {
	for (int i = 0; i < n; i++) {
		int v = smcKey(keys[i]);
		if (v > 0 && v < 125)
			return v;
	}
	return MON_NA;
}
static void smcSensors(MonReadings *r) {
	if (!smcOpen())
		return;
	static const char *const pkg[] = {"TC0P", "TC0D", "TC0E", "TC0F", "TCXC", "TC0H"};
	static const char *const gpu[] = {"TG0P", "TG0D", "TGDD", "TG0H", "TCGC"};
	int t = smcTemp(pkg, 6);
	if (na(t))                                         /* no package sensor: the hottest core (SMCProcessor TCnC) */
		for (int c = 0; c < 8; c++) {
			char k[5] = {'T', 'C', (char)('0' + c), 'C', 0};
			int v = smcKey(k);
			if (v > 0 && v < 125 && (na(t) || v > t))
				t = v;
		}
	if (na(r->cpu_t[0]) && na(r->cpu_t[1]))
		r->cpu_t[0] = t;
	if (na(r->gpu_t))
		r->gpu_t = smcTemp(gpu, 5);
	if (na(r->fan_rpm)) {
		int f = smcKey("F0Ac");
		r->fan_rpm = f >= !!r->have_smc && f < 12000 ? f : MON_NA;   /* SMC5920G there without a fan speed: 0 = not read */
	}
}


/* realmac7f2 (item 17): Apple silicon has none of the TC0P-style SMC keys; its die sensors are IOHIDEventSystem
   services (usage page 0xff00, usage 5), "PMU tdie1".. on M1, "pACC MTR Temp Sensor".. on M1 Pro and later. Hottest die
   sensor = processor, "GPU MTR" ones = graphics. Every symbol through dlsym: private API, so nothing is imported and a
   missing one just leaves the readings at MON_NA. Services are looked up once a minute at most. */
void *dlsym(void *, const char *);
typedef const struct __CFArray *CFArrayRef_rm;
static struct {
	int tried; double next;
	void *client; CFArrayRef_rm svcs;
	CFIndex (*count)(CFArrayRef_rm); const void *(*at)(CFArrayRef_rm, CFIndex);
	CFTypeRef (*copyProp)(const void *, CFStringRef); void *(*copyEvent)(const void *, long, int, long);
	double (*fval)(void *, int);
} gHid;
static void hidOpen(void) {
	void *D = (void *)-2;                          /* RTLD_DEFAULT */
	double now = CFAbsoluteTimeGetCurrent();
	if (gHid.svcs || now < gHid.next)
		return;
	gHid.next = now + 60;
	void *(*create)(CFAllocatorRef) = (void *(*)(CFAllocatorRef))dlsym(D, "IOHIDEventSystemClientCreate");
	void (*setm)(void *, CFDictionaryRef) = (void (*)(void *, CFDictionaryRef))dlsym(D, "IOHIDEventSystemClientSetMatching");
	CFArrayRef_rm (*copyS)(void *) = (CFArrayRef_rm (*)(void *))dlsym(D, "IOHIDEventSystemClientCopyServices");
	CFDictionaryRef (*dcreate)(CFAllocatorRef, const void **, const void **, CFIndex, const void *, const void *) =
		(CFDictionaryRef (*)(CFAllocatorRef, const void **, const void **, CFIndex, const void *, const void *))
		dlsym(D, "CFDictionaryCreate");
	const void *kcb = dlsym(D, "kCFTypeDictionaryKeyCallBacks"), *vcb = dlsym(D, "kCFTypeDictionaryValueCallBacks");
	gHid.count = (CFIndex (*)(CFArrayRef_rm))dlsym(D, "CFArrayGetCount");
	gHid.at = (const void *(*)(CFArrayRef_rm, CFIndex))dlsym(D, "CFArrayGetValueAtIndex");
	gHid.copyProp = (CFTypeRef (*)(const void *, CFStringRef))dlsym(D, "IOHIDServiceClientCopyProperty"); /* sym-ok: NULL-tested with the other gHid lookups below */
	gHid.copyEvent = (void *(*)(const void *, long, int, long))dlsym(D, "IOHIDServiceClientCopyEvent"); /* sym-ok: NULL-tested with the other gHid lookups below */
	gHid.fval = (double (*)(void *, int))dlsym(D, "IOHIDEventGetFloatValue"); /* sym-ok: NULL-tested with the other gHid lookups below */
	if (!create || !setm || !copyS || !dcreate || !kcb || !vcb || !gHid.count || !gHid.at || !gHid.copyProp ||
		!gHid.copyEvent || !gHid.fval)
		return;
	if (!gHid.client && !(gHid.client = create(0)))
		return;
	int page = 0xff00, use = 5;
	const void *k[2] = {CFStringCreateWithCString(0, "PrimaryUsagePage", kCFStringEncodingUTF8),
		CFStringCreateWithCString(0, "PrimaryUsage", kCFStringEncodingUTF8)};
	const void *v[2] = {CFNumberCreate(0, kCFNumberSInt32Type, &page), CFNumberCreate(0, kCFNumberSInt32Type, &use)};
	CFDictionaryRef m = k[0] && k[1] && v[0] && v[1] ? dcreate(0, k, v, 2, kcb, vcb) : 0;
	if (m) {
		setm(gHid.client, m);
		gHid.svcs = copyS(gHid.client);
		CFRelease(m);
	}
	for (int i = 0; i < 2; i++) {
		if (k[i]) CFRelease(k[i]);
		if (v[i]) CFRelease(v[i]);
	}
}
static void hidSensors(MonReadings *r) {
	hidOpen();
	if (!gHid.svcs)
		return;
	CFStringRef pk = CFStringCreateWithCString(0, "Product", kCFStringEncodingUTF8);
	int cpu = MON_NA, gpu = MON_NA;
	CFIndex n = gHid.count(gHid.svcs);
	for (CFIndex i = 0; pk && i < n && i < 128; i++) {
		const void *s = gHid.at(gHid.svcs, i);
		CFTypeRef nm = s ? gHid.copyProp(s, pk) : 0;
		char name[64] = "";
		if (nm) {
			if (CFGetTypeID(nm) == CFStringGetTypeID())
				CFStringGetCString((CFStringRef)nm, name, sizeof(name), kCFStringEncodingUTF8);
			CFRelease(nm);
		}
		int isCpu = strstr(name, "tdie") || strstr(name, "pACC MTR") || strstr(name, "eACC MTR") || strstr(name, "SOC MTR");
		int isGpu = strstr(name, "GPU MTR") != 0;
		if (!isCpu && !isGpu)
			continue;
		void *e = gHid.copyEvent(s, 15 /* kIOHIDEventTypeTemperature */, 0, 0);
		if (!e)
			continue;
		double t = gHid.fval(e, 15 << 16);
		CFRelease(e);
		if (t <= 0 || t >= 125)
			continue;
		int c = (int)(t + 0.5);
		if (isGpu) { if (na(gpu) || c > gpu) gpu = c; }
		else if (na(cpu) || c > cpu) cpu = c;
	}
	if (pk) CFRelease(pk);
	if (na(r->cpu_t[0]) && na(r->cpu_t[1]))
		r->cpu_t[0] = cpu;
	if (na(r->gpu_t))
		r->gpu_t = gpu;
}
/* realmac7f2: SMC FNum, the number of fans (0 on the fanless MacBook Airs); MON_NA when the SMC has no such key */
int mon_fan_count(void) {
	return smcOpen() ? smcKey("FNum") : MON_NA;
}

/* 26 Nov: the launch keys' Sleep the Display / Sleep. IORequestIdle is what pmset displaysleepnow sets (10.9) and works on
   10.6 too; IOPMSleepSystem is open to the console user. */
int mon_display_sleep(void) {
	io_object_t w = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("IODisplayWrangler"));
	if (!w)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, "IORequestIdle", kCFStringEncodingUTF8);
	int kr = k ? IORegistryEntrySetCFProperty(w, k, kCFBooleanTrue) : -1;
	if (k) CFRelease(k);
	IOObjectRelease(w);
	return kr;
}

int mon_system_sleep(void) {
	uint32_t fb = IOPMFindPowerManagement(0);
	if (!fb)
		return -1;
	int kr = IOPMSleepSystem(fb);
	IOServiceClose(fb);
	return kr;
}

/* ---- 3 Dec 2026: driver settings (the pane's Input tab and its other driver controls). A change goes to the driver's
   own property (setProperties: live) and is remembered in org.acer5920g.monitor "Drv:<class>"; the app sets them all
   again at login (mon_drv_reapply). The value the driver had before the first change is kept in "DrvDef:<class>", so
   Reset puts the driver back. The lists are "key<TAB>value" lines; a driver value starts with its kind: n 32-bit,
   l 64-bit (times in ns), b bool, s string. */
#define KV_MAX 4096

int mon_kv_get(const char *pref, const char *key, char *out, int n) {
	char buf[KV_MAX];
	size_t kl = strlen(key);
	if (out && n > 0)
		out[0] = 0;
	if (mon_pref_get_str(pref, buf, sizeof buf))
		return -1;
	for (char *p = buf; *p;) {
		char *e = strchr(p, '\n');
		size_t l = e ? (size_t)(e - p) : strlen(p);
		if (l > kl && !strncmp(p, key, kl) && p[kl] == '\t') {
			size_t vl = l - kl - 1;
			if (out && n > 0) {
				if (vl >= (size_t)n)
					vl = (size_t)n - 1;
				memcpy(out, p + kl + 1, vl);
				out[vl] = 0;
			}
			return 0;
		}
		p += l + (e ? 1 : 0);
	}
	return -1;
}

/* val 0 removes the key; returns 0 when the list was written */
int mon_kv_put(const char *pref, const char *key, const char *val) {
	char buf[KV_MAX], nb[KV_MAX];
	size_t kl = strlen(key), o = 0;
	if (!kl || strchr(key, '\t') || strchr(key, '\n') || (val && (strchr(val, '\t') || strchr(val, '\n'))))
		return -1;
	if (mon_pref_get_str(pref, buf, sizeof buf))
		buf[0] = 0;
	for (char *p = buf; *p;) {
		char *e = strchr(p, '\n');
		size_t l = e ? (size_t)(e - p) : strlen(p);
		if (!(l > kl && !strncmp(p, key, kl) && p[kl] == '\t') && l && o + l + 2 < sizeof nb) {
			memcpy(nb + o, p, l);
			o += l;
			nb[o++] = '\n';
		}
		p += l + (e ? 1 : 0);
	}
	if (val) {
		int w = snprintf(nb + o, sizeof nb - o, "%s\t%s\n", key, val);
		if (w < 0 || o + (size_t)w >= sizeof nb)
			return -1;                                 /* full: the old list stays */
		o += (size_t)w;
	}
	nb[o] = 0;
	mon_pref_set_str(pref, nb);
	return 0;
}

/* one service's properties, kept 1 s so a tab of rows reads the registry once */
static char drvCacheCls[64];
static CFDictionaryRef drvCache;
static double drvCacheT;
static void drvDrop(void) {
	if (drvCache)
		CFRelease(drvCache);
	drvCache = 0;
	drvCacheCls[0] = 0;
}
static CFDictionaryRef drvProps(const char *cls) {
	double now = CFAbsoluteTimeGetCurrent();
	if (drvCache && !strcmp(drvCacheCls, cls) && now - drvCacheT < 1.0 && now >= drvCacheT)
		return drvCache;
	drvDrop();
	io_object_t e = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching(cls));
	if (!e)
		return 0;
	CFMutableDictionaryRef d = 0;
	if (IORegistryEntryCreateCFProperties(e, &d, 0, 0) != 0)
		d = 0;
	IOObjectRelease(e);
	if (!d)
		return 0;
	drvCache = d;
	snprintf(drvCacheCls, sizeof drvCacheCls, "%s", cls);
	drvCacheT = now;
	return drvCache;
}

int mon_drv_present(const char *cls) {
	io_object_t e = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching(cls));
	if (e)
		IOObjectRelease(e);
	return e != 0;
}

int mon_drv_get(const char *cls, const char *key, long long *v) {
	CFDictionaryRef d = drvProps(cls);
	CFTypeRef p = d ? get(d, key) : 0;
	long long x = 0;
	if (p && CFGetTypeID(p) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)p, kCFNumberSInt64Type, &x)) {
		if (v) *v = x;
		return 0;
	}
	if (p && CFGetTypeID(p) == CFBooleanGetTypeID()) {
		if (v) *v = CFBooleanGetValue((CFBooleanRef)p) ? 1 : 0;
		return 0;
	}
	return -1;
}

int mon_drv_get_str(const char *cls, const char *key, char *out, int n) {
	CFDictionaryRef d = drvProps(cls);
	if (!out || n < 1)
		return -1;
	return d && str(get(d, key), out, (size_t)n) ? 0 : -1;
}

static int drvSendE(io_object_t e, const char *key, int kind, long long v, const char *s) {   /* ui7m-b2: one instance */
	CFTypeRef val = 0;
	if (kind == 'b')
		val = CFRetain(v ? kCFBooleanTrue : kCFBooleanFalse);
	else if (kind == 's')
		val = CFStringCreateWithCString(0, s ? s : "", kCFStringEncodingUTF8);
	else if (kind == 'l')
		val = CFNumberCreate(0, kCFNumberSInt64Type, &v);
	else {
		int32_t x = (int32_t)v;
		val = CFNumberCreate(0, kCFNumberSInt32Type, &x);
	}
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	int kr = (k && val) ? IORegistryEntrySetCFProperty(e, k, val) : -1;
	if (kr == 0 && !strcmp(key, "Resolution")) {
		/* the pointer's speed is read when the pointer is reset (IOHIPointing "HIDResetPointer") */
		CFStringRef r = CFStringCreateWithCString(0, "HIDResetPointer", kCFStringEncodingUTF8);
		if (r) {
			IORegistryEntrySetCFProperty(e, r, kCFBooleanTrue);
			CFRelease(r);
		}
	}
	if (k) CFRelease(k);
	if (val) CFRelease(val);
	IOObjectRelease(e);
	return kr;
}
static int drvSend(const char *cls, const char *key, int kind, long long v, const char *s) {   /* ui7m-b2: every instance */
	io_object_t it = 0, e;
	int kr = -1;
	if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching(cls), &it) != 0 || !it)
		return -1;
	while ((e = IOIteratorNext(it)) != 0)
		if (drvSendE(e, key, kind, v, s) == 0)
			kr = 0;
	IOObjectRelease(it);
	drvDrop();
	return kr;
}

static void drvEncode(char *out, size_t n, int kind, long long v, const char *s) {
	if (kind == 's') {
		size_t o = 0;
		out[o++] = 's';
		for (; s && *s && o + 1 < n; s++)
			out[o++] = (*s == '\t' || *s == '\n') ? ' ' : *s;
		out[o] = 0;
	} else
		snprintf(out, n, "%c%lld", kind == 'l' || kind == 'b' ? kind : 'n', kind == 'b' ? (long long)(v != 0) : v);
}

static void drvListAdd(const char *cls) {
	char list[512], one[80];
	snprintf(one, sizeof one, ",%s,", cls);
	if (mon_pref_get_str("DrvList", list + 1, sizeof list - 2))
		list[1] = 0;
	list[0] = ',';
	size_t l = strlen(list);
	if (l < 2 || list[l - 1] != ',') { list[l++] = ','; list[l] = 0; }
	if (strstr(list, one))
		return;
	if (l + strlen(cls) + 2 >= sizeof list)
		return;
	snprintf(list + l, sizeof list - l, "%s,", cls);
	mon_pref_set_str("DrvList", list + 1);
}

/* r1529u: driver logs (the trackpad's touch log, ExtButtonLog; the keyboard's key-code log, LogScanCodes) are for one
   test run: never remembered, never set again at login or by Reset (a remembered ExtButtonLog armed the touch log at
   every login; the trackpad keeps the last request in its property, so even DrvDef could hold 200) */
static int drvOneShot(const char *key) { return !strcmp(key, "ExtButtonLog") || !strcmp(key, "LogScanCodes"); }

int mon_drv_set(const char *cls, const char *key, int kind, long long v, const char *s, int save) {
	char pk[96], dk[96], enc[600];
	if (drvOneShot(key))
		save = 0;
	if (save) {
		snprintf(pk, sizeof pk, "Drv:%s", cls);
		snprintf(dk, sizeof dk, "DrvDef:%s", cls);
		if (mon_kv_get(dk, key, 0, 0)) {               /* first change: keep what the driver had */
			char old[520];
			long long x;
			if (kind == 's' ? !mon_drv_get_str(cls, key, old, sizeof old) : !mon_drv_get(cls, key, &x)) {
				drvEncode(enc, sizeof enc, kind, kind == 's' ? 0 : x, old);
				mon_kv_put(dk, key, enc);
			}
		}
	}
	int kr = drvSend(cls, key, kind, v, s);
	if (save && kr == 0) {
		drvEncode(enc, sizeof enc, kind, v, s);
		mon_kv_put(pk, key, enc);
		drvListAdd(cls);
	}
	return kr;
}

int mon_drv_saved(const char *cls, const char *key) {
	char pk[96];
	snprintf(pk, sizeof pk, "Drv:%s", cls);
	return !mon_kv_get(pk, key, 0, 0);
}

/* every line of a list sent to the driver; returns how many were accepted */
static int drvSendList(const char *cls, const char *pref) {
	char buf[KV_MAX];
	int ok = 0;
	if (mon_pref_get_str(pref, buf, sizeof buf))
		return 0;
	for (char *p = buf; *p;) {
		char *e = strchr(p, '\n');
		if (e)
			*e = 0;
		char *t = strchr(p, '\t');
		if (t && t[1])
			*t = 0;
		if (t && t[1] && !drvOneShot(p)) {
			int kind = t[1];
			const char *val = t + 2;
			if (kind == 's' ? !drvSend(cls, p, 's', 0, val) : !drvSend(cls, p, kind, atoll(val), 0))
				ok++;
		}
		if (!e)
			break;
		p = e + 1;
	}
	return ok;
}

int mon_drv_reset(const char *cls) {
	char pk[96], dk[96];
	snprintf(pk, sizeof pk, "Drv:%s", cls);
	snprintf(dk, sizeof dk, "DrvDef:%s", cls);
	int n = drvSendList(cls, dk);
	mon_pref_set_str(pk, 0);
	mon_pref_set_str(dk, 0);
	return n;
}

void mon_drv_reapply(void) {
	char list[512], pk[96];
	/* 1529v (security): a keyboard driver left logging key codes writes every key pressed, passwords included, to the
	   system log. At login it is always switched off, whatever set it (an Info.plist, an old pane, a test left armed). */
	{
		static const char *const kb[] = {"ApplePS2Keyboard", 0};
		long long x = 0;
		for (int i = 0; kb[i]; i++)
			if (!mon_drv_get(kb[i], "LogScanCodes", &x) && x != 0 && !drvSend(kb[i], "LogScanCodes", 'n', 0, 0))
				syslog(5 /* LOG_NOTICE */, "AspireSMC: key-code logging was on in %s: switched off", kb[i]);
	}
	if (mon_pref_get_str("DrvList", list, sizeof list))
		return;
	for (char *c = list; *c;) {
		char *e = strchr(c, ',');
		if (e)
			*e = 0;
		if (*c && mon_drv_present(c)) {
			snprintf(pk, sizeof pk, "Drv:%s", c);
			for (int i = 0; i < 2; i++) {            /* r1529u: a log remembered by an older build is forgotten */
				const char *one = i ? "LogScanCodes" : "ExtButtonLog";
				if (!mon_kv_get(pk, one, 0, 0))
					mon_kv_put(pk, one, 0);
			}
			drvSendList(c, pk);
		}
		if (!e)
			break;
		c = e + 1;
	}
}

void mon_drv_forget(const char *cls, const char *key) {
	char pk[96];
	snprintf(pk, sizeof pk, "Drv:%s", cls);
	mon_kv_put(pk, key, 0);
}

/* the value the driver had before the first remembered change (else its current one); 0 = found */
int mon_drv_default(const char *cls, const char *key, long long *v) {
	char dk[96], b[64];
	snprintf(dk, sizeof dk, "DrvDef:%s", cls);
	if (!mon_kv_get(dk, key, b, sizeof b) && b[0] && b[0] != 's') {
		*v = atoll(b + 1);
		return 0;
	}
	return mon_drv_get(cls, key, v);
}

/* 3 Dec 2026: one NVRAM variable as text ("" when missing) */
void mon_nvram_str(const char *key, char *out, int n) {
	io_object_t o = IORegistryEntryFromPath(0, "IODeviceTree:/options");
	if (n > 0)
		out[0] = 0;
	if (!o || n < 1)
		return;
	nvram(o, key, out, (size_t)n);
	IOObjectRelease(o);
}
