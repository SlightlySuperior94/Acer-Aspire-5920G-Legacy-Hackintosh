/*
 * PLimitFix 1.0.1 - lifts the CPU P-state cap that ACPI_SMC_PlatformPlugin keeps on laptops with an emulated SMC.
 *
 * Why: some Mac thermal profiles have no "PLimitDict" for the CPU control loop, so the plugin starts with a P-state
 * limit above 0 and waits for the SMC to send the real one (AppleSMC interrupt -> platform plugin
 * callPlatformFunction("SMC_PLimit_Notification", true, &{u16 version 1, u16 size 16, u32 cpu, u32 gpu, u32 mem})).
 * An emulated SMC (VirtualSMC, FakeSMC) never raises that interrupt, so ioreg CPUPLimit stays above 0 and the CPU never
 * reaches its top P-state. SMC5920G sends this notification on the Aspire laptops; this is the same call, alone, for
 * every other Intel laptop.
 *
 * What it does: after start and after each wake it reads the plugin's limit (CPUPLimit, or on 10.9
 * IOPPFDiagDict.CPUPLimitDict.currentLimit) and, when it is above 0, asks for 0. It never sends a limit above 0 and
 * stands back (sends nothing) while there is a real thermal reason: the CPU's own thermal status (IA32_THERM_STATUS:
 * PROCHOT / thermal trip active, or the digital sensor within HotMargin C of TjMax) until the sensor is CoolMargin C
 * under TjMax again. If the plugin raises its limit again three times within ten minutes while the CPU is cool,
 * something in the plugin wants it: PLimitFix stops correcting until the next wake.
 *
 * What it never does: it does nothing when SMC5920G is loaded (that driver owns the limit and its thermal guard), on
 * a CPU that is not Intel or has no digital thermal sensor, outside Darwin 10 - 15 (10.6 - 10.11; 10.5 has its own
 * PLimitSync), or when ACPI_SMC_PlatformPlugin does not appear within 3 minutes (X86PlatformPlugin systems). It holds no
 * power assertion and does no activity tickle; its one timer backs off from 2 s to 60 s after start or wake, to 5 min
 * once the limit has read 0 four times in a row (1.0.1; back to 2 s at wake), and is cancelled before sleep. Off with personality key PLimitFix = 0 or boot-arg -plimitfix-off.
 *
 * ioreg (class AS_PLimitFix): plimit-state, plimit-plugin (255 = unreadable), plimit-sent, plimit-result,
 * plimit-dts-margin (C under TjMax).
 */
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOCommandGate.h>
#include <IOKit/pwr_mgt/RootDomain.h>
extern "C" const int version_major;        /* libkern/version.h (generated, not in the xnu tree) */
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSSymbol.h>
#include <libkern/c++/OSDictionary.h>
#include <pexpert/pexpert.h>

#define LOGP "PLimitFix: "
#define kMinMS      2000
#define kMaxMS      60000
#define kIdleMS     300000          /* 1.0.1: tick once the limit has read 0 (no cap) kIdleN times in a row */
#define kIdleN      4
#define kFindMS     180000          /* give up looking for the plugin after this long */
#define kFightN     3               /* plugin re-raised its limit this often ... */
#define kFightMS    600000          /* ... within this long while cool: stand back until the next wake */

static inline void cpuid4(UInt32 leaf, UInt32 r[4])
{
	__asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0));
}

class AS_PLimitFix : public IOService
{
	OSDeclareDefaultStructors(AS_PLimitFix)
	IOWorkLoop *loop;
	IOTimerEventSource *timer;
	IOCommandGate *gate;
	IOService *plugin;
	const OSSymbol *sym;
	IOPMPowerState powerStates[2];
	UInt32 nextMS, elapsedMS, hotMargin, coolMargin, sent, fails, lastPlugin;
	UInt32 fightN, fightMS, sinceWakeMS, noCapN, lastMargin;     /* lastMargin: margin + 1, 0 = none published */
	bool asleep, dead, hot, hold, saidFix, saidHot, saidHold;
	UInt32 cfg(const char *key, UInt32 def);
	void say(const char *state) { setProperty("plimit-state", state); }
	void giveUp(const char *why);
	void check();
	void arm(UInt32 ms) { nextMS = ms; timer->setTimeoutMS(ms); }
	UInt32 readPlugin();
	bool smcOwner();
	static void timerFired(OSObject *o, IOTimerEventSource *) { ((AS_PLimitFix *)o)->check(); }
	static IOReturn gatePower(OSObject *o, void *s, void *, void *, void *);
	static IOReturn gateStop(OSObject *o, void *, void *, void *, void *);
public:
	virtual bool start(IOService *provider);
	virtual void stop(IOService *provider);
	virtual IOReturn setPowerState(unsigned long state, IOService *device);
};

OSDefineMetaClassAndStructors(AS_PLimitFix, IOService)

UInt32 AS_PLimitFix::cfg(const char *key, UInt32 def)
{
	OSNumber *n = OSDynamicCast(OSNumber, getProperty(key));
	return n ? n->unsigned32BitValue() : def;
}

void AS_PLimitFix::giveUp(const char *why)
{
	dead = true;
	timer->cancelTimeout();
	say(why);
	IOLog(LOGP "%s\n", why);
}

/* SMC5920G owns the limit (and its thermal guard) wherever it runs */
bool AS_PLimitFix::smcOwner()
{
	bool found = false;
	if (OSDictionary *m = serviceMatching("SMC5920G")) {
		if (OSIterator *it = getMatchingServices(m)) {
			found = it->getNextObject() != 0;
			it->release();
		}
		m->release();
	}
	return found;
}

UInt32 AS_PLimitFix::readPlugin()
{
	UInt32 v = 0xFF;
	OSObject *o = plugin->copyProperty("CPUPLimit");
	if (OSNumber *n = OSDynamicCast(OSNumber, o))
		v = n->unsigned32BitValue();
	if (o)
		o->release();
	if (v != 0xFF)
		return v;
	o = plugin->copyProperty("IOPPFDiagDict");
	if (OSDictionary *d = OSDynamicCast(OSDictionary, o))
		if (OSDictionary *c = OSDynamicCast(OSDictionary, d->getObject("CPUPLimitDict")))
			if (OSNumber *n = OSDynamicCast(OSNumber, c->getObject("currentLimit")))
				v = n->unsigned32BitValue();
	if (o)
		o->release();
	return v;
}

void AS_PLimitFix::check()
{
	if (asleep || dead)
		return;
	elapsedMS += nextMS;
	sinceWakeMS += nextMS;
	UInt32 next = nextMS * 2 > kMaxMS ? kMaxMS : nextMS * 2;
	if (smcOwner()) {
		giveUp("off: SMC5920G sends the P-state limit here");
		return;
	}
	if (!plugin) {
		if (OSDictionary *m = serviceMatching("ACPI_SMC_PlatformPlugin")) {
			if (OSIterator *it = getMatchingServices(m)) {
				plugin = OSDynamicCast(IOService, it->getNextObject());
				if (plugin)
					plugin->retain();
				it->release();
			}
			m->release();
		}
		if (!plugin) {
			if (elapsedMS >= kFindMS)
				giveUp("off: no ACPI_SMC_PlatformPlugin on this system");
			else
				arm(next);
			return;
		}
	}
	/* the CPU's own thermal state; any core is as good here (Core 2 cores share the die) */
	UInt32 lo, hi;
	__asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(0x19C));
	if (lo & 0x80000000) {
		UInt32 margin = (lo >> 16) & 0x7F;
		if (margin + 1 != lastMargin) {
			lastMargin = margin + 1;
			setProperty("plimit-dts-margin", (unsigned long long)margin, 32);
		}
		if ((lo & 1) || margin <= hotMargin)
			hot = true;
		else if (margin >= coolMargin)
			hot = false;
	} else if (lo & 1)
		hot = true;
	UInt32 was = readPlugin();
	if (was != lastPlugin)
		setProperty("plimit-plugin", (unsigned long long)was, 32);
	if (hot) {
		lastPlugin = was;
		noCapN = 0;
		say("standing back: CPU near its thermal limit");
		if (!saidHot) {
			IOLog(LOGP "CPU near its thermal limit, leaving the platform's P-state limit (%u) alone\n", (unsigned)was);
			saidHot = true;
		}
		arm(kMinMS * 5);
		return;
	}
	if (hold) {
		lastPlugin = was;
		arm(kMaxMS);
		return;
	}
	/* the plugin raised its limit again after we had it at 0, while the CPU is cool: count it */
	if (was != 0xFF && was > 0 && lastPlugin == 0 && sent) {
		if (fightN == 0 || sinceWakeMS - fightMS > kFightMS) {
			fightN = 0;
			fightMS = sinceWakeMS;
		}
		if (++fightN >= kFightN) {
			hold = true;
			lastPlugin = was;
			say("standing back: the platform keeps setting its limit");
			if (!saidHold) {
				IOLog(LOGP "the platform set P-state limit %u again %u times, leaving it alone until the next wake\n",
				      (unsigned)was, (unsigned)fightN);
				saidHold = true;
			}
			arm(kMaxMS);
			return;
		}
	}
	lastPlugin = was;
	/* unreadable limit: send 0 twice after start / wake (harmless when it is 0 already), then trust it */
	bool need = was == 0xFF ? sinceWakeMS <= 3 * kMinMS : was > 0;
	if (!need) {
		say("no cap");
		if (++noCapN >= kIdleN) {                         /* steady: stretch toward 5 min (reset by a send, hot, wake) */
			next = nextMS * 2 > kIdleMS ? kIdleMS : nextMS * 2;
			if (next < kMaxMS)
				next = kMaxMS;
		}
		arm(next);
		return;
	}
	noCapN = 0;
	struct { UInt16 version, size; UInt32 cpu, gpu, mem; } msg = { 1, 16, 0, 0, 0 };
	IOReturn r = plugin->callPlatformFunction(sym, true, &msg, 0, 0, 0);
	sent++;
	setProperty("plimit-sent", (unsigned long long)sent, 32);
	setProperty("plimit-result", (unsigned long long)(UInt32)r, 32);
	if (r != kIOReturnSuccess) {
		if (++fails >= 5) {
			giveUp("off: the platform plugin refused the notification");
			return;
		}
		arm(kMaxMS);
		return;
	}
	fails = 0;
	if (was != 0xFF)
		lastPlugin = 0;
	say("no cap (lifted)");
	if (!saidFix) {
		IOLog(LOGP "platform P-state limit was %u, asked for 0 (no cap)\n", (unsigned)was);
		saidFix = true;
	}
	arm(kMinMS);
}

IOReturn AS_PLimitFix::gatePower(OSObject *o, void *s, void *, void *, void *)
{
	AS_PLimitFix *me = (AS_PLimitFix *)o;
	bool sleeping = s != 0;
	if (sleeping == me->asleep)
		return kIOReturnSuccess;
	me->asleep = sleeping;
	if (sleeping) {
		me->timer->cancelTimeout();
	} else if (!me->dead) {
		me->hold = false;
		me->fightN = 0;
		me->sinceWakeMS = 0;
		me->noCapN = 0;
		me->arm(kMinMS);
	}
	return kIOReturnSuccess;
}

IOReturn AS_PLimitFix::setPowerState(unsigned long state, IOService *)
{
	if (gate)
		gate->runAction(gatePower, (void *)(uintptr_t)(state == 0));
	return kIOPMAckImplied;
}

bool AS_PLimitFix::start(IOService *provider)
{
	if (!IOService::start(provider))
		return false;
	char flag[8];
	if (!cfg("PLimitFix", 1) || PE_parse_boot_argn("-plimitfix-off", flag, sizeof(flag))) {
		setProperty("plimit-state", "off (PLimitFix = 0 or -plimitfix-off)");
		IOLog(LOGP "off (PLimitFix = 0 or -plimitfix-off)\n");
		return false;
	}
	if (version_major < 10 || version_major > 15) {
		IOLog(LOGP "off: Darwin %d (works on 10 - 15)\n", version_major);
		return false;
	}
	UInt32 r[4];
	cpuid4(0, r);
	bool intel = r[1] == 0x756E6547 && r[3] == 0x49656E69 && r[2] == 0x6C65746E;   /* GenuineIntel */
	UInt32 maxLeaf = r[0];
	if (intel && maxLeaf >= 6)
		cpuid4(6, r);
	if (!intel || maxLeaf < 6 || !(r[0] & 1)) {
		IOLog(LOGP "off: no Intel digital thermal sensor\n");
		return false;
	}
	hotMargin = cfg("HotMargin", 10);
	coolMargin = cfg("CoolMargin", 20);
	if (hotMargin < 3 || hotMargin > 40)
		hotMargin = 10;
	if (coolMargin <= hotMargin)
		coolMargin = hotMargin + 10;
	lastPlugin = 0xFF;
	sym = OSSymbol::withCString("SMC_PLimit_Notification");
	loop = IOWorkLoop::workLoop();
	timer = loop ? IOTimerEventSource::timerEventSource(this, timerFired) : 0;
	gate = loop ? IOCommandGate::commandGate(this) : 0;
	if (!sym || !timer || !gate || loop->addEventSource(timer) != kIOReturnSuccess ||
	    loop->addEventSource(gate) != kIOReturnSuccess) {
		stop(provider);
		return false;
	}
	powerStates[0].version = powerStates[1].version = 1;
	powerStates[1].capabilityFlags = powerStates[1].outputPowerCharacter = powerStates[1].inputPowerRequirement = kIOPMPowerOn;
	PMinit();
	getPMRootDomain()->joinPMtree(this);
	registerPowerDriver(this, powerStates, 2);
	say("waiting for the platform plugin");
	IOLog(LOGP "1.0.1 on Darwin %d: CPU P-state limit 0 unless the CPU is within %u C of TjMax\n",
	      version_major, (unsigned)hotMargin);
	arm(kMinMS);
	registerService();
	return true;
}

IOReturn AS_PLimitFix::gateStop(OSObject *o, void *, void *, void *, void *)
{
	AS_PLimitFix *me = (AS_PLimitFix *)o;
	me->dead = true;
	me->timer->cancelTimeout();
	return kIOReturnSuccess;
}

void AS_PLimitFix::stop(IOService *provider)
{
	if (pm_vars)
		PMstop();
	if (gate && timer)
		gate->runAction(gateStop);
	if (timer) {
		timer->cancelTimeout();
		loop->removeEventSource(timer);
		timer->release();
		timer = 0;
	}
	if (gate) {
		loop->removeEventSource(gate);
		gate->release();
		gate = 0;
	}
	if (loop) {
		loop->release();
		loop = 0;
	}
	if (plugin) {
		plugin->release();
		plugin = 0;
	}
	if (sym) {
		sym->release();
		sym = 0;
	}
	IOService::stop(provider);
}

#include <mach/kmod.h>
extern "C" kern_return_t PLimitFix_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
extern "C" kern_return_t PLimitFix_stop(kmod_info_t *, void *) { return KERN_SUCCESS; }
extern "C" {
__attribute__((visibility("default"))) kmod_info_t kmod_info = {
	0, KMOD_INFO_VERSION, (uint32_t)-1, "as.acer5920g.PLimitFix", "1.0.1", -1, 0, 0, 0, 0, PLimitFix_start, PLimitFix_stop
};
}
