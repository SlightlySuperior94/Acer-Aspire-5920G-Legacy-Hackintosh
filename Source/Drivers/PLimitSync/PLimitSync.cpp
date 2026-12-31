//
//  PLimitSync (Mac OS X 10.5, i386) - Acer Aspire 5920G project, 14 Nov 2026.
//
//  Apple's MacBookPro4,1 thermal profile (ACPI_SMC_PlatformPlugin, IOPlatformPluginFamily 3.4.0a17 on 10.5.8) has no
//  "PLimitDict" for its CPU control loop: the loop starts with the CPU P-state limit at the last P-state (1200 MHz on
//  this T9300) and waits for the SMC to report the real limit (AppleSMC interrupt -> callPlatformFunction
//  "SMC_PLimit_Notification"). VirtualSMC never raises that event, so a MacBookPro4,1 identity stays at 6x.
//  This sends the notification the way AppleSMC does ({u16 version 1, u16 size 16, u32 cpu, u32 gpu, u32 mem}) whenever
//  the plugin's "CPUPLimit" differs from the wanted value: 0, or "PLimitHot" while the hotter core is at or above
//  "PLimitHotC" until it is back at "PLimitCoolC" (what the real SMC would do). Same logic as SMC5920G 1.3.3 (10.6+).
//
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSSymbol.h>
#include <libkern/c++/OSBoolean.h>

class org_acer5920g_PLimitSync : public IOService {
	OSDeclareDefaultStructors(org_acer5920g_PLimitSync)
	IOWorkLoop *wl;
	IOTimerEventSource *tm;
	IOService *plugin;
	const OSSymbol *sym;
	UInt32 want, sent, wait, fails, hot, hotC, coolC, tj;
	static void fire(OSObject *owner, IOTimerEventSource *sender);
	void sync();
	UInt32 cfg(const char *key, UInt32 def);
public:
	virtual bool start(IOService *provider);
};

OSDefineMetaClassAndStructors(org_acer5920g_PLimitSync, IOService)

static inline UInt64 rdmsr64(UInt32 msr) {
	UInt32 lo, hi;
	__asm__ volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
	return ((UInt64)hi << 32) | lo;
}

UInt32 org_acer5920g_PLimitSync::cfg(const char *key, UInt32 def) {
	OSNumber *n = OSDynamicCast(OSNumber, getProperty(key));
	return n ? n->unsigned32BitValue() : def;
}

bool org_acer5920g_PLimitSync::start(IOService *provider) {
	if (!IOService::start(provider))
		return false;
	wl = 0; tm = 0; plugin = 0; sym = 0;
	want = 0; sent = 0; wait = 0; fails = 0;
	hot = cfg("PLimitHot", 4);
	hotC = cfg("PLimitHotC", 100);
	coolC = cfg("PLimitCoolC", 90);
	tj = cfg("TjMax", 105);
	if (coolC >= hotC) coolC = hotC - 5;
	if (!cfg("PLimitSync", 1)) {
		IOLog("PLimitSync: disabled (PLimitSync = 0)\n");
		return true;
	}
	sym = OSSymbol::withCString("SMC_PLimit_Notification");
	wl = IOWorkLoop::workLoop();
	tm = IOTimerEventSource::timerEventSource(this, (IOTimerEventSource::Action)&org_acer5920g_PLimitSync::fire);
	if (!sym || !wl || !tm || wl->addEventSource(tm) != kIOReturnSuccess) {
		IOLog("PLimitSync: cannot create the timer\n");
		return false;
	}
	tm->setTimeoutMS(2000);
	registerService();
	IOLog("PLimitSync: started (10.5), CPU P-state limit 0, %u while >= %u C\n", (unsigned)hot, (unsigned)hotC);
	return true;
}

void org_acer5920g_PLimitSync::fire(OSObject *owner, IOTimerEventSource *sender) {
	org_acer5920g_PLimitSync *that = OSDynamicCast(org_acer5920g_PLimitSync, owner);
	if (!that)
		return;
	that->sync();
	sender->setTimeoutMS(2000);
}

void org_acer5920g_PLimitSync::sync() {
	if (wait) {
		wait--;
		return;
	}
	if (!plugin) {
		OSDictionary *m = serviceMatching("ACPI_SMC_PlatformPlugin");
		if (m) {
			OSIterator *it = getMatchingServices(m);
			m->release();
			if (it) {
				plugin = OSDynamicCast(IOService, it->getNextObject());
				if (plugin)
					plugin->retain();
				it->release();
			}
		}
		if (!plugin) {
			wait = 2;
			return;
		}
	}
	UInt64 st = rdmsr64(0x19C);                           // IA32_THERM_STATUS of the core this runs on
	if (st & 0x80000000ULL) {
		SInt32 die = (SInt32)tj - (SInt32)((st >> 16) & 0x7F);
		if (die >= (SInt32)hotC) want = hot;
		else if (die <= (SInt32)coolC) want = 0;
	}
	OSNumber *cur = OSDynamicCast(OSNumber, plugin->getProperty("CPUPLimit"));
	UInt32 was = cur ? cur->unsigned32BitValue() : 0xFF;
	if (was == want)
		return;
	struct { UInt16 version, size; UInt32 cpu, gpu, mem; } pl;
	pl.version = 1; pl.size = 16; pl.cpu = want; pl.gpu = 0; pl.mem = 0;
	IOReturn r = plugin->callPlatformFunction(sym, true, &pl, 0, 0, 0);
	sent++;
	setProperty("plimit-plugin-was", (unsigned long long)was, 32);
	setProperty("plimit-cpu", (unsigned long long)want, 32);
	setProperty("plimit-sent", (unsigned long long)sent, 32);
	setProperty("plimit-result", (unsigned long long)(UInt32)r, 32);
	if (sent <= 3 || r != kIOReturnSuccess)
		IOLog("PLimitSync: platform plugin had %u, sent %u, result 0x%x\n", (unsigned)was, (unsigned)want, r);
	if (r != kIOReturnSuccess) {
		fails++;
		wait = fails < 5 ? 5 : 30;
	} else {
		fails = 0;
	}
}
