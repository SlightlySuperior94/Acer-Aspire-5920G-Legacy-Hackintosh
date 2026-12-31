#!/bin/sh
set -e
cd "$(dirname "$0")"
X=/opt/build/tc/xnu1504
R=/usr/lib/llvm-18/lib/clang/18/include
S=/opt/build/kx/t/stub
INC="-I$S -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/pexpert -I$X/EXTERNAL_HEADERS -I$X/osfmk/libsa -isystem $R"
clang++ -target x86_64-apple-macosx10.6 -mkernel -fapple-kext -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering -fno-asynchronous-unwind-tables -fno-unwind-tables \
  -fno-exceptions -fno-rtti -fno-builtin -fno-common -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -msoft-float -nostdinc -nostdinc++ \
  -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -DPRODUCT_NAME=UVC5920G -DMODULE_VERSION=1.2.0 \
  -std=gnu++17 -O2 -Wall -Wno-unused-parameter -Wno-deprecated-declarations -Wno-register -Wno-mismatched-tags $INC -D__dso_handle=__dso_handle_ref -c UVC5920G.cpp -o ref.o
