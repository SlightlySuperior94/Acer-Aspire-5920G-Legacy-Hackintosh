/* The few CoreFoundation / IOKit / libSystem declarations the monitor uses (built without an Apple SDK; the matching
 * symbols are listed in the tbd files). Types and constants as in the 10.6 SDK headers. */
#ifndef MON_SYS_H
#define MON_SYS_H
#include <stddef.h>
#include <stdint.h>

typedef const void *CFTypeRef;
typedef const struct __CFString *CFStringRef;
typedef const struct __CFBoolean *CFBooleanRef;
typedef const struct __CFNumber *CFNumberRef;
typedef const struct __CFDictionary *CFDictionaryRef;
typedef struct __CFDictionary *CFMutableDictionaryRef;
typedef const struct __CFData *CFDataRef;
typedef const struct __CFAllocator *CFAllocatorRef;
typedef struct __CFRunLoop *CFRunLoopRef;
typedef struct __CFRunLoopTimer *CFRunLoopTimerRef;
typedef const struct __CFURL *CFURLRef;
typedef unsigned long CFTypeID;
typedef long CFIndex;
typedef uint32_t CFStringEncoding;
typedef unsigned char Boolean;
typedef double CFAbsoluteTime;
typedef double CFTimeInterval;
typedef unsigned long CFOptionFlags;
#define kCFStringEncodingUTF8 0x08000100
#define kCFNumberSInt32Type 3
#define kCFNumberSInt64Type 4
typedef struct { CFIndex version; void *info; const void *(*retain)(const void *); void (*release)(const void *);
	CFStringRef (*copyDescription)(const void *); } CFRunLoopTimerContext;
typedef void (*CFRunLoopTimerCallBack)(CFRunLoopTimerRef timer, void *info);

extern CFStringRef CFStringCreateWithCString(CFAllocatorRef alloc, const char *cStr, CFStringEncoding encoding);
extern Boolean CFStringGetCString(CFStringRef s, char *buffer, CFIndex bufferSize, CFStringEncoding encoding);
extern CFTypeRef CFRetain(CFTypeRef cf);
extern void CFRelease(CFTypeRef cf);
extern CFTypeID CFGetTypeID(CFTypeRef cf);
extern CFTypeID CFBooleanGetTypeID(void);
extern Boolean CFBooleanGetValue(CFBooleanRef b);
extern CFTypeID CFNumberGetTypeID(void);
extern Boolean CFNumberGetValue(CFNumberRef n, int type, void *valuePtr);
extern CFNumberRef CFNumberCreate(CFAllocatorRef alloc, int type, const void *valuePtr);
extern CFTypeID CFStringGetTypeID(void);
extern CFTypeID CFDictionaryGetTypeID(void);
extern const void *CFDictionaryGetValue(CFDictionaryRef d, const void *key);
extern CFTypeID CFDataGetTypeID(void);
extern CFIndex CFDataGetLength(CFDataRef d);
extern const uint8_t *CFDataGetBytePtr(CFDataRef d);
extern const CFBooleanRef kCFBooleanTrue;
extern const CFBooleanRef kCFBooleanFalse;
extern CFRunLoopRef CFRunLoopGetMain(void);
#ifdef __i386__                                    /* 2.8: CFRunLoopGetMain is 10.5+; every caller runs on the main thread */
extern CFRunLoopRef CFRunLoopGetCurrent(void);
#define CFRunLoopGetMain CFRunLoopGetCurrent
#endif
extern const CFStringRef kCFRunLoopCommonModes;
extern CFAbsoluteTime CFAbsoluteTimeGetCurrent(void);
extern CFRunLoopTimerRef CFRunLoopTimerCreate(CFAllocatorRef allocator, CFAbsoluteTime fireDate, CFTimeInterval interval,
	CFOptionFlags flags, CFIndex order, CFRunLoopTimerCallBack callout, CFRunLoopTimerContext *context);
extern void CFRunLoopAddTimer(CFRunLoopRef rl, CFRunLoopTimerRef timer, CFStringRef mode);
extern void CFRunLoopTimerSetNextFireDate(CFRunLoopTimerRef timer, CFAbsoluteTime fireDate);
extern CFTypeRef CFPreferencesCopyAppValue(CFStringRef key, CFStringRef applicationID);
extern void CFPreferencesSetAppValue(CFStringRef key, CFTypeRef value, CFStringRef applicationID);
extern Boolean CFPreferencesAppSynchronize(CFStringRef applicationID);

typedef uint32_t io_object_t;
typedef int kern_return_t;
extern CFMutableDictionaryRef IOServiceMatching(const char *name);
extern io_object_t IOServiceGetMatchingService(uint32_t masterPort, CFDictionaryRef matching);
extern kern_return_t IOServiceGetMatchingServices(uint32_t masterPort, CFDictionaryRef matching, io_object_t *existing);
extern io_object_t IOIteratorNext(io_object_t iterator);
extern kern_return_t IORegistryEntryCreateCFProperties(io_object_t entry, CFMutableDictionaryRef *properties,
	CFAllocatorRef allocator, uint32_t options);
extern kern_return_t IORegistryEntrySetCFProperty(io_object_t entry, CFStringRef propertyName, CFTypeRef property);
extern kern_return_t IOObjectRelease(io_object_t object);
extern uint32_t IOPMFindPowerManagement(uint32_t masterPort);            /* 26 Nov: launch key Sleep */
extern int IOPMSleepSystem(uint32_t fb);
extern kern_return_t IOServiceClose(uint32_t connect);
extern io_object_t IORegistryEntryFromPath(uint32_t masterPort, const char *path);
extern CFTypeRef IORegistryEntryCreateCFProperty(io_object_t entry, CFStringRef key, CFAllocatorRef allocator, uint32_t options);
/* IOGraphicsLib (IOKit.framework): value 0.0-1.0 of an IODisplayParameters range, here "brightness" */
extern kern_return_t IODisplaySetFloatParameter(io_object_t service, uint32_t options, CFStringRef parameterName, float value);

extern kern_return_t IORegistryEntryGetParentEntry(io_object_t entry, const char *plane, io_object_t *parent);
extern Boolean IOObjectConformsTo(io_object_t object, const char *className);

/* 1.8: Mach host statistics, interfaces, file system (libSystem) */
extern uint32_t mach_host_self(void);
extern uint32_t mach_task_self_;
extern kern_return_t host_processor_info(uint32_t host, int flavor, uint32_t *out_count, int **out_info, uint32_t *out_info_count);
extern kern_return_t host_statistics(uint32_t host, int flavor, int *info, uint32_t *count);
extern kern_return_t vm_deallocate(uint32_t task, uintptr_t address, uintptr_t size);
extern kern_return_t mach_port_deallocate(uint32_t task, uint32_t name);
struct mon_ifaddrs { struct mon_ifaddrs *ifa_next; char *ifa_name; unsigned int ifa_flags; unsigned char *ifa_addr;
	unsigned char *ifa_netmask; unsigned char *ifa_dstaddr; unsigned char *ifa_data; };
extern int getifaddrs(struct mon_ifaddrs **out);
extern void freeifaddrs(struct mon_ifaddrs *p);
struct mon_statvfs { unsigned long f_bsize, f_frsize; unsigned int f_blocks, f_bfree, f_bavail, f_files, f_ffree, f_favail;
	unsigned long f_fsid, f_flag, f_namemax; unsigned long pad[4]; };
extern int statvfs(const char *path, struct mon_statvfs *out);
extern int getloadavg(double *avg, int n);
extern int strcmp(const char *a, const char *b);
extern void *memset(void *p, int c, size_t n);
extern void *memcpy(void *d, const void *s, size_t n);

extern int snprintf(char *str, size_t size, const char *format, ...);
extern char *strstr(const char *haystack, const char *needle);
extern int strncmp(const char *a, const char *b, size_t n);
extern size_t strlen(const char *s);
extern char *strrchr(const char *s, int c);
extern char *strchr(const char *s, int c);           /* 3 Dec: driver settings lists */
extern long long atoll(const char *s);
extern int sscanf(const char *s, const char *format, ...);
extern char *getenv(const char *name);
extern int access(const char *path, int mode);
extern int sysctlbyname(const char *name, void *oldp, size_t *oldlenp, void *newp, size_t newlen);
/* tiger-sysctl (shots7f D): Tiger's kernel (xnu-792) has kern.osrelease by number only, so sysctlbyname fails there;
   uname() (10.0+) asks by number. The release ("8.11.1") in b; 0 = ok */
struct mon_utsname { char f[5][256]; };
#ifdef __i386__
/* voodoo-104 (shots7f D): IOKitLib's struct call before IOConnectCallStructMethod (10.5): IOConnectMethodStructureIStructureO
   (10.0 - 10.5, i386 only), looked up by name; 0 when this system has neither */
typedef kern_return_t (*mon_oldStructFn)(uint32_t connect, uint32_t index, uint32_t inSize, uint32_t *outSize, void *in, void *out);
void *dlsym(void *, const char *);
static inline mon_oldStructFn mon_old_struct(void) {
	/* sym-ok: i386 only (#ifdef __i386__, where IOKit has it from 10.0); every caller tests the pointer */
	return (mon_oldStructFn)dlsym((void *)-2 /* RTLD_DEFAULT */, "IOConnectMethodStructureIStructureO");
}
#endif
extern int uname(struct mon_utsname *u);
static inline int mon_osrelease(char *b, size_t n) {
	size_t l = n - 1;
	memset(b, 0, n);
	if (sysctlbyname("kern.osrelease", b, &l, 0, 0) == 0 && b[0])
		return 0;
	struct mon_utsname u;
	memset(&u, 0, sizeof(u));
	if (uname(&u) != 0 || !u.f[2][0])
		return -1;
	snprintf(b, n, "%s", u.f[2]);
	return 0;
}
extern int unlink(const char *path);
extern int mkdir(const char *path, unsigned short mode);
typedef struct __sFILE FILE;
extern FILE *fopen(const char *path, const char *mode);
extern int fputs(const char *s, FILE *f);
extern int fclose(FILE *f);

#endif
