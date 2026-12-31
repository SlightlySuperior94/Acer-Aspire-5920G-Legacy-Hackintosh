#!/bin/sh
# BCM5722D-5920G, built against the 10.6 headers (xnu-1504.15.3, IONetworkingFamily-75.1)
set -e
X=/opt/build/tc/xnu1504
S=/opt/build/kx/t/stub
R=/usr/lib/llvm-18/lib/clang/18/include
N=/opt/build/tc/ionet75inc
P=/opt/build/tc/iopci115
INC="-I$N -I$P -I$S -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/pexpert -I$X/EXTERNAL_HEADERS -I$X/osfmk/libsa -isystem $R"
clang++ -target x86_64-apple-macosx10.6 -mkernel -fapple-kext -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering -fno-asynchronous-unwind-tables -fno-unwind-tables \
  -fno-exceptions -fno-rtti -fno-builtin -fno-common -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -msoft-float -nostdinc -nostdinc++ \
  -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ \
  -std=gnu++98 -O2 -Wall -Wno-unused-parameter -Wno-deprecated-declarations -Wno-inconsistent-missing-override -Wno-mismatched-tags -Wno-sometimes-uninitialized $INC -c all.cpp -o BCM5722D.o
