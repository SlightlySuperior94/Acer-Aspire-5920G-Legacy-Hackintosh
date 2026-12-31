#!/bin/bash
# build-all.sh <source folder> <out folder> <version>: BCM5722D-5920G (x86_64, 10.7+) and -SL (x86_64 + i386, 10.6)
# Needs /opt/build/tc/{xnu1504,ionet75inc,ionet65,iopci115} and /opt/build/kx (build/toolchain-kx + Apple's
# IONetworkingFamily-75.1 / -65.2.1 and IOPCIFamily-115 headers), clang/lld/llvm 18.
set -e; SRC=$(cd "$1" && pwd); mkdir -p "$2"; O=$(cd "$2" && pwd); VER=$3; cd "$SRC"
T=/opt/build/tc; X=$T/xnu1504; S=/opt/build/kx/t/stub; K=/opt/build/kx/smc5920g; R=/usr/lib/llvm-18/lib/clang/18/include
inc() { echo "-I$1 -I$T/iopci115 -I$S -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/pexpert -I$X/EXTERNAL_HEADERS -I$X/osfmk/libsa -isystem $R"; }
D="-DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__"
F64="-target x86_64-apple-macosx10.6 -mkernel -fapple-kext -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-exceptions -fno-rtti -fno-builtin -fno-common -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -msoft-float -nostdinc -nostdinc++ $D -std=gnu++98 -O2 -Wall -Wno-unused-parameter -Wno-deprecated-declarations -Wno-inconsistent-missing-override -Wno-mismatched-tags -Wno-sometimes-uninitialized -Wno-overloaded-virtual"
one64() { clang++-18 $F64 $2 $(inc $1) -c all.cpp -o $O/$3.o 2>$O/$3.warn
  python3 $K/mkkext.py $O/$3.o $O/$3
  ld64.lld-18 -arch x86_64 -platform_version macos 10.6 10.6 -dylib -undefined dynamic_lookup -o $O/$3.ref $O/$3.o 2>/dev/null
  PYTHONPATH=$K python3 $K/checkkext.py $O/$3.o $O/$3 $O/$3.ref | tail -2; }
one64 $T/ionet75inc "" lion64
one64 $T/ionet65 "-DBCM_SL" sl64
# i386, 10.6: a relocatable MH_OBJECT, as kextd links it
F32="-target i386-apple-macos10.6 -mkernel -fapple-kext -static -nostdlib -nostdinc -nostdinc++ -fno-builtin -fno-common -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -fno-stack-protector -fno-jump-tables -fno-asynchronous-unwind-tables -fno-unwind-tables -fallow-unsupported -mno-sse -mno-mmx -msoft-float $D -std=gnu++98 ${OPT32:--O2} -w -Di386 -DBCM_SL"
clang++-18 $F32 $(inc $T/ionet65) -S all.cpp -o $O/sl32.s
clang++-18 $F32 $(inc $T/ionet65) -S -emit-llvm all.cpp -o $O/sl32.ll
echo "virtual calls in the IR: $(grep -cE '^ *(%[^ ]+ = )?(tail |musttail |notail )*call .* %[0-9A-Za-z._]+\(' $O/sl32.ll)"
python3 -I - $O/sl32.s > $O/sl32.n.s <<'P'
import sys,re
out=[]; skip=had=False
for l in open(sys.argv[1]).read().split('\n'):
    if re.match(r'\s*\.cfi_',l): continue
    if 'Begin function register_call_dtors' in l: skip=had=True; continue
    if skip:
        if 'End function' in l: skip=False
        continue
    if l.strip() in ('.long\tl_register_call_dtors','.weak_reference ___dso_handle'): continue
    if re.match(r'\s*\.(build_version|macosx_version_min|ios_version)',l): continue
    out.append(l)
t='\n'.join(out); assert '___cxa_atexit' not in t and 'register_call_dtors' not in t
if had: t=t.replace('.subsections_via_symbols','\t.section\t__TEXT,__destructor\n\t.p2align\t2, 0x0\n\t.long\tl_call_dtors\n.subsections_via_symbols')
# gcc-era vtable layout (vptr = __ZTV+0), what the 32-bit kext loader patches: clang stores __ZTV+8 (tools/l32/ztv.py checks it)
t=re.sub(r'(__ZTV\w+)\+8\b',r'\1',t)
# and every call through a vtable 8 further on. All indirect calls of this driver are such calls: checked against the IR below
n=[0]
def up(m): n[0]+=1; return '%s*%d(%s)'%(m[1],int(m[2] or 0)+8,m[3])
t=re.sub(r'(?m)^(\s*(?:calll|jmpl)\s+)\*(-?\d+)?\((%\w+)\)',up,t)
assert not re.search(r'(?m)^\s*(?:calll|jmpl)\s+\*%',t), 'indirect call through a register: look at it by hand'
sys.stderr.write('virtual calls moved to the gcc layout: %d\n'%n[0])
print(t)
P
llvm-mc-18 -triple=i386-apple-darwin10 -mcpu=i386 -filetype=obj $O/sl32.n.s -o $O/sl32
python3 -I ${L32:-$SRC/../l32}/zerofill_last.py $O/sl32      # __common / __bss last, as kextd wants them
python3 -I - $O/sl32 <<'P'
# LC_SEGMENT + LC_SYMTAB only (what 10.6 has been loading since 2.5.6): the other commands are cut out in place
import struct,sys
b=bytearray(open(sys.argv[1],'rb').read()); m,ct,cs,ft,n,sz,fl=struct.unpack_from('<7I',b); assert m==0xfeedface and ft==1
p=28; out=b''; k=0
for _ in range(n):
    c,l=struct.unpack_from('<2I',b,p)
    if c in (1,2): out+=bytes(b[p:p+l]); k+=1
    p+=l
b[28:28+sz]=out+b'\0'*(sz-len(out)); struct.pack_into('<2I',b,16,k,len(out)); open(sys.argv[1],'wb').write(b)
P
python3 -I ${L32:-$SRC/../l32}/ztv.py $O/sl32 | tail -1
llvm-lipo-18 -create $O/sl64 $O/sl32 -output $O/slfat 2>&1 | head -3
ls -l $O/lion64 $O/sl64 $O/sl32 $O/slfat
