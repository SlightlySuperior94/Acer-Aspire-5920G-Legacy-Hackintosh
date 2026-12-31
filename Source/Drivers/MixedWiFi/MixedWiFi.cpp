// MixedWiFi: lets OS X 10.5 - 10.8 join WPA2/WPA3 mixed Wi-Fi networks from Apple's own Wi-Fi menu.
//
// Those systems pick the highest key suite a network offers. WPA3 is number 8, they only know 1 and 2, and joining
// fails. Every program that lists networks asks the Wi-Fi interface for its scan results with an ioctl. This driver
// stands in front of the interface's performCommand and edits the answer in the asking program's own memory, so that
// a mixed network reads as the WPA2 network it also is. Apple's drivers, their network list, the password handling
// and the keychain are not touched. WPA3-only networks cannot be joined and are left as they are.
//
// Start it with -nomixedwifi in boot-args to switch it off.
#include <mach/kmod.h>
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <libkern/OSAtomic.h>
#include "rsn_mix.h"
#if __has_include(<libkern/copyio.h>)
#include <libkern/copyio.h>
#undef copyin
#undef copyout
#else
extern "C" int copyin(const user_addr_t from, void *to, vm_size_t len);
extern "C" int copyout(const void *from, user_addr_t to, vm_size_t len);
#endif
#ifdef MIXEDWIFI_TEST          // test machine only: the asking "program" is in the kernel
#define copyin(u, k, n)  (memcpy(k, (const void *)(uintptr_t)(u), n), 0)
#define copyout(k, u, n) (memcpy((void *)(uintptr_t)(u), k, n), 0)
#endif
extern "C" const int version_major;
extern "C" boolean_t PE_parse_boot_argn(const char *name, void *to, int size);

// Place of performCommand in IO80211Interface's table; the same in 10.5.8, 10.6.8, 10.7.5 and 10.8.5.
#ifdef __LP64__
enum { kPerformCommand = 300 };
#else
enum { kPerformCommand = 2 + 329 };        // the 10.5 compiler counts from the start of the table
#endif
enum { kScanResult = 11, kMaxElements = 2048 };

typedef SInt32 (*Command)(void *self, void *controller, unsigned long cmd, void *ifnet, void *data);
static Command gApple;

// performCommand compares the request with interface request numbers (0x80..69.., 0xc0..69..) in its first 64 bytes. 1.0.2:
// any such number counts, not only the two of IO80211Interface itself, because the Broadcom and most Atheros drivers bring
// their own performCommand (it looks for 0x80206910 and hands the rest on). Holds for this entry in every Wi-Fi driver of
// 10.5.8, 10.6.8, 10.7.5 and 10.8.5. Any other release or update is only taken if it holds there too.
static bool isPerformCommand(const UInt8 *f) {
	for (int i = 0; i < 61; i++)
		if (f[i + 1] == 0x69 && f[i + 2] >= 0x10 && f[i + 2] <= 0x40 && (f[i + 3] == 0x80 || f[i + 3] == 0xc0)) return true;
	return false;
}
static SInt32 gSeen;

static SInt32 mixedCommand(void *self, void *controller, unsigned long cmd, void *ifnet, void *data) {
	bool wide = (UInt32)cmd == 0xc02869c9;                      // 64-bit program
	bool ask = data && (wide || (UInt32)cmd == 0xc02469c9 || (UInt32)cmd == 0xc02069c9)
		&& *(UInt32 *)((char *)data + 0x10) == kScanResult && *(UInt32 *)((char *)data + 0x18) == (wide ? 0x90 : 0x8c);
	if (!ask) return gApple(self, controller, cmd, ifnet, data);

	user_addr_t rec = wide ? *(UInt64 *)((char *)data + 0x20) : *(UInt32 *)((char *)data + 0x1c);
	user_addr_t lenAt = rec + (version_major == 9 ? 0x84 : 0x86);
	UInt16 room = 0, len = 0;
	bool ok = copyin(lenAt, &room, sizeof(room)) == 0;          // size of the program's buffer
	SInt32 r = gApple(self, controller, cmd, ifnet, data);
	if (r || !ok) return r;

	UInt64 list = 0;
	if (copyin(lenAt, &len, sizeof(len)) || copyin(rec + 0x88, &list, wide ? 8 : 4)) return r;
	if (!list || len < 2 || len > room || len > kMaxElements) return r;
	UInt8 *ie = (UInt8 *)IOMalloc(kMaxElements);
	if (!ie) return r;
	if (!copyin(list, ie, len)) {
		UInt16 now = (UInt16)rsnMixToWpa2(ie, len);
		if (now != len && !copyout(ie, list, len) && !copyout(&now, lenAt, sizeof(now)) && OSIncrementAtomic(&gSeen) == 0)
			IOLog("MixedWiFi: a WPA2/WPA3 network is offered to OS X as WPA2\n");
	}
	IOFree(ie, kMaxElements);
	return r;
}

class MixedWiFi : public IOService {
	OSDeclareDefaultStructors(MixedWiFi)
public:
	virtual bool start(IOService *provider);
};
OSDefineMetaClassAndStructors(MixedWiFi, IOService)

// 1.0.2: sits on IOResources from the first second and does nothing, so that this driver is in use. 10.5 and 10.6 throw out
// every injected driver that isn't in use when kextd starts, and Apple's Wi-Fi comes from the disk only after that. A class
// of its own, because snowair-clear.sh takes a MixedWiFi object as the sign that the real work is being done.
class MixedWiFiEarly : public IOService { OSDeclareDefaultStructors(MixedWiFiEarly) };
OSDefineMetaClassAndStructors(MixedWiFiEarly, IOService)

bool MixedWiFi::start(IOService *provider) {
	int off = 0;
	if (version_major < 9 || version_major > 12 || PE_parse_boot_argn("-nomixedwifi", &off, sizeof(off))) return false;
	if (!provider->metaCast("IO80211Interface") || !IOService::start(provider)) return false;
	Command *slot = *(Command **)provider + kPerformCommand;
	if (*slot != mixedCommand) {
		if (!isPerformCommand((const UInt8 *)*slot)) {
			IOLog("MixedWiFi: this version of Apple's Wi-Fi software is not known, staying off\n");
			IOService::stop(provider);
			return false;
		}
		if (gApple && gApple != *slot) {                        // another kind of Wi-Fi interface: one is enough
			IOLog("MixedWiFi: second kind of Wi-Fi interface, left alone\n");
			return true;
		}
		gApple = *slot;
		OSSynchronizeIO();
		*slot = mixedCommand;
		retain();                                               // the table now points here: never unload
	}
	IOLog("MixedWiFi: ready on %s\n", provider->getName());
	return true;
}

#ifdef __LP64__          // the 10.5 build script writes its own
extern "C" kern_return_t MixedWiFi_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
extern "C" kern_return_t MixedWiFi_stop(kmod_info_t *, void *) { return KERN_FAILURE; }
extern "C" __attribute__((visibility("default"))) kmod_info_t kmod_info = {
	nullptr, KMOD_INFO_VERSION, static_cast<uint32_t>(-1), "as.acer5920g.MixedWiFi", "1.0.2", -1, 0, 0, 0, 0,
	MixedWiFi_start, MixedWiFi_stop };
#endif
