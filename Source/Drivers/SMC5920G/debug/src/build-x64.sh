#!/bin/sh
# TOOLCHAIN.md build.sh; extra -D flags come from $SMC_DEFS (empty = the shipped RELEASE build)
set -e
X=/opt/build/tc/xnu1504
R=/usr/lib/llvm-18/lib/clang/18/include
S=/opt/build/kx/t/stub
INC="-I/opt/build/kx/smc5920g/inc -I/opt/build/kx/src/VirtualSMC -I/opt/build/kx/src/Lilu/Lilu -I/opt/build/kx/src/Lilu -I$S -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/pexpert -I$X/EXTERNAL_HEADERS -I$X/osfmk/libsa -isystem $R"
clang++ -target x86_64-apple-macosx10.6 -mkernel -fapple-kext -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering -fno-asynchronous-unwind-tables -fno-unwind-tables \
  -fno-exceptions -fno-rtti -fno-builtin -fno-common -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -msoft-float -nostdinc -nostdinc++ \
  -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -DPRODUCT_NAME=SMC5920G -DMODULE_VERSION=1.0.0 $SMC_DEFS \
  -std=gnu++17 -O2 -Wall -Wno-unused-parameter -Wno-deprecated-declarations -Wno-register -Wno-mismatched-tags $INC -c SMC5920G.cpp -o SMC5920G.o
