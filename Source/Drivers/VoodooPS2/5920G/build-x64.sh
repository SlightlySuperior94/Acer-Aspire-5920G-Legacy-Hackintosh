#!/bin/sh
# build-x64.sh <out.o> <bundle-id> <version> <include dirs...> -- <sources...>
# Mac OS X 10.6 - 10.11 x86_64 kext object (xnu-1504 headers = 10.6.8 vtables), one translation unit; mkkext.py links it.
set -e
OUT=$1; ID=$2; VER=$3; shift 3
INC=""; while [ "$1" != "--" ]; do INC="$INC -I$1"; shift; done; shift
X=/opt/build/tc/xnu1504
U=$(mktemp /tmp/x64-unity.XXXXXX.cpp)
{ for s in "$@"; do echo "#include \"$s\""; done
  cat <<EOC
#include <mach/mach_types.h>
#include <mach/kmod.h>
extern "C" kern_return_t ps2x_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
// libkmod (c_start.c) normally links these into every kext: the kext's own identity from its kmod_info
extern kmod_info_t ps2x_kmod_info __asm__("_kmod_info");
extern "C" const char *OSKextGetCurrentIdentifier(void) { return ps2x_kmod_info.name; }
extern "C" const char *OSKextGetCurrentVersionString(void) { return ps2x_kmod_info.version; }
extern "C" uint32_t OSKextGetCurrentLoadTag(void) { return (uint32_t)ps2x_kmod_info.id; }
extern "C" kern_return_t ps2x_stop(kmod_info_t *, void *) { return KERN_SUCCESS; }
// symbol _kmod_info (the sources reference "extern kmod_info_t kmod_info" inside a function; the C++ name would clash
// with struct kmod_info, so the definition gets the name through an asm label)
__attribute__((visibility("default"), used)) kmod_info_t ps2x_kmod_info __asm__("_kmod_info") = {
  nullptr, KMOD_INFO_VERSION, static_cast<uint32_t>(-1), "$ID", "$VER", -1, 0, 0, 0, 0, ps2x_start, ps2x_stop };
EOC
} > $U
clang++ -target x86_64-apple-macos10.6 -mkernel -fapple-kext -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm --disable-atexit-based-global-dtor-lowering -fno-asynchronous-unwind-tables -fno-unwind-tables \
  -fno-exceptions -fno-rtti -fno-builtin -fno-common -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -msoft-float -nostdinc -nostdinc++ \
  -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -DLOGNAME=\"5920G\" -DPS2X64 \
  -std=gnu++11 -Os -w $INC -I/opt/build/kx/src/MacKernelSDK/Headers \
  -isystem /usr/lib/llvm-18/lib/clang/18/include -fallow-unsupported -Wno-stdlibcxx-not-found -c $U -o $OUT
rm -f $U
