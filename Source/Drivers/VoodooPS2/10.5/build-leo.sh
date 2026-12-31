#!/bin/sh
# build-leo.sh <out.o> <bundle-id> <version> <include dirs...> -- <sources...>
# Mac OS X 10.5 (Darwin 9) i386 kext object: one translation unit (MH_OBJECT, no linker), MacKernelSDK headers
# with a 10.5 deployment target (10.5 vtable layouts), .cfi_* stripped (10.5's in-kernel kld has no use for __eh_frame).
set -e
OUT=$1; ID=$2; VER=$3; shift 3
INC=""; while [ "$1" != "--" ]; do INC="$INC -I$1"; shift; done; shift
M=/opt/build/kx/src/MacKernelSDK/Headers
U=$(mktemp /tmp/leo-unity.XXXXXX.cpp)
{ for s in "$@"; do echo "#include \"$s\""; done
  cat <<EOC
#include <mach/mach_types.h>
#include <mach/kmod.h>
extern "C" {
extern kern_return_t OSRuntimeInitializeCPP(kmod_info_t *, void *);
extern kern_return_t OSRuntimeFinalizeCPP(kmod_info_t *, void *);
kern_return_t _leo_start(kmod_info_t *ki, void *d) { return OSRuntimeInitializeCPP(ki, d); }
kern_return_t _leo_stop(kmod_info_t *ki, void *d) { return OSRuntimeFinalizeCPP(ki, d); }
}
EOC
} > $U
F="-target i386-apple-macos10.5 -mkernel -fapple-kext -static -nostdlib -nostdinc -nostdinc++ -fno-builtin -fno-common
   -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -fno-stack-protector -fno-jump-tables -fno-asynchronous-unwind-tables -fno-unwind-tables
   -fallow-unsupported -Wno-stdlibcxx-not-found -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -DLOGNAME=\"5920G\" -DLEO105
   -I$M -isystem /usr/lib/llvm-18/lib/clang/18/include -std=gnu++11 -Os -w"
clang++ $F $INC -S $U -o $OUT.s
python3 -I - $OUT.s > $OUT.nocfi.s <<'EOP'
# LLVM 18 lowers global destructors on i386 Darwin to a constructor that calls __cxa_atexit (not exported by 10.5).
# Turn that back into what gcc 4.0 kexts had: a __TEXT,__destructor entry, which 10.5's OSRuntimeFinalizeCPP calls
# at unload. Also drop .cfi_* (no __eh_frame) and the weak ___dso_handle reference.
import sys, re
lines = open(sys.argv[1]).read().split('\n'); out = []; skip = False; had = False
for i, l in enumerate(lines):
    if re.match(r'\s*\.cfi_', l): continue
    if 'Begin function register_call_dtors' in l: skip = True; had = True; continue
    if skip:
        if 'End function' in l: skip = False
        continue
    if l.strip() in ('.long\tl_register_call_dtors', '.weak_reference ___dso_handle'): continue
    out.append(l)
txt = '\n'.join(out)
assert '___cxa_atexit' not in txt and 'register_call_dtors' not in txt, 'unexpected atexit use'
if had:
    txt = txt.replace('.subsections_via_symbols', '\t.section\t__TEXT,__destructor\n\t.p2align\t2, 0x0\n\t.long\tl_call_dtors\n.subsections_via_symbols')
print(txt)
EOP
python3 -I - "$ID" "$VER" >> $OUT.nocfi.s <<'EOP'
import sys
i, v = sys.argv[1].encode(), sys.argv[2].encode()
assert len(i) < 64 and len(v) < 64
print('\t.section\t__DATA,__data\n\t.globl\t_kmod_info\n\t.p2align\t2\n_kmod_info:')
print('\t.long\t0\n\t.long\t1\n\t.long\t0xffffffff')                         # next, info_version KMOD_INFO_VERSION, id -1U
for s in (i, v): print('\t.ascii\t"%s"\n\t.space\t%d' % (s.decode(), 64 - len(s)))  # name[64], version[64]
print('\t.long\t0xffffffff\n\t.long\t0\n\t.long\t0\n\t.long\t0\n\t.long\t0')  # reference_count -1, reference_list, address, size, hdr_size
print('\t.long\t__leo_start\n\t.long\t__leo_stop')
EOP
clang -target i386-apple-macos10.5 -c $OUT.nocfi.s -o $OUT
# 1529q: zerofill sections (__common, __bss) last, as in every gcc-era 10.5 kext; then prove it.
python3 -I "$(dirname "$0")/../l32/zerofill_last.py" $OUT
python3 -I "$(dirname "$0")/../l32/zerofill_last.py" --check $OUT
rm -f $U
llvm-objdump --macho --section-headers $OUT | awk 'NR>3{printf "%s ", $2} END{print ""}'
