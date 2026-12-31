#!/bin/bash
# build.sh <edk2 MdePkg/Include>: clang and lld-link, no EDK2 build needed
cd "$(dirname "$0")" && for x in "HibernateGuard efi_boot_service_driver" "NoCaches efi_application"; do set -- "$1" $x
clang --target=x86_64-unknown-windows -ffreestanding -fshort-wchar -mno-red-zone -mno-sse -mno-mmx -mno-stack-arg-probe -fno-stack-protector -Os -Wall -Wno-microsoft-static-assert -Wno-unused-parameter -isystem "$1" -isystem "$1/X64" -c $2.c -o /tmp/$2.o && lld-link -nodefaultlib -entry:Main -subsystem:$3 -align:4096 -filealign:4096 -timestamp:0 -out:$2.efi /tmp/$2.o || exit 1; done; ls -l *.efi; md5sum *.efi
