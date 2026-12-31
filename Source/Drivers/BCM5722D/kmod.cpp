/* kmod_info for the cloud build (Xcode generates this as _info.c) */
#include <mach/mach_types.h>
#include <mach/kmod.h>
extern "C" kern_return_t BCM5722D_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
extern "C" kern_return_t BCM5722D_stop(kmod_info_t *, void *) { return KERN_SUCCESS; }
extern "C" {
__attribute__((visibility("default"))) kmod_info_t kmod_info = {
	0, KMOD_INFO_VERSION, (uint32_t)-1, "my.name.adlan.BCM5722D", "2.5.9", -1, 0, 0, 0, 0,
	BCM5722D_start, BCM5722D_stop
};
}
