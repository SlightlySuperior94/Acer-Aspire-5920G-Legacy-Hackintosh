#!/bin/bash
# build.sh: clang and lld-link, nothing else needed
cd "$(dirname "$0")" && clang --target=x86_64-unknown-windows -ffreestanding -mno-red-zone -mno-sse -mno-mmx -mno-stack-arg-probe -fno-stack-protector -Os -Wall -Wextra -Wno-deprecated-non-prototype -c TigerStart.c -o /tmp/TigerStart.o &&
lld-link -nodefaultlib -entry:efi_main -subsystem:efi_boot_service_driver -align:4096 -filealign:4096 -timestamp:0 -out:TigerStart.efi /tmp/TigerStart.o; ls -l TigerStart.efi; md5sum TigerStart.efi
