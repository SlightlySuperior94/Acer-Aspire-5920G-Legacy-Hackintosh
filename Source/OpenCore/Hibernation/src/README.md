# tools/hib6/src: where the hibernation parts come from (acer-hib6, 30 Dec 2026)
From the owner's main chat: OpenCore-drivers-source.zip (md5 91f9c85956c2eb9727cd2abc7ed8e430) and Acer-everything-3.zip (md5 10b9d572889665cb3f499361e35c032f).
- HibernateGuard.c / .h, NoCaches.c, build.sh: unchanged. `./build.sh <edk2>/MdePkg/Include` (clang, lld-link; the warning "/align specified
  without /driver" is expected). Rebuilt in this project's cloud on 30 Dec with Ubuntu clang 18.1.3 and the MdePkg headers of edk2 2026.05 (Ubuntu's
  source package): HibernateGuard.efi e0af8036da4f7675a13a07e57b37afd0 and NoCaches.efi 70f6917e50e75b94b2a3c240734b2116, byte for byte the files
  that ran on both laptops. ../efi holds those two. Before the source came, both were also read instruction by instruction: no port, CMOS, MSR or
  interrupt-flag instruction in either.
- ../acpi/SSDT-WAK.dsl (rev 0x1008) and SSDT-RADIO.dsl (rev 0x8001): unchanged from the zip. `iasl -oE` (20230628) and tools/strip_ext.py give
  e43db6e8c5cd6dd0922791cde433ed1e (1671 bytes) and 3bb954279a31231e6f5f3f5ccf0455b1 (1282 bytes), the tables on the 5920G since 27 Dec.
  Shipped in ../acpi since acer-hib6c: the build Mac's compile of the same .dsl (iasl 20260408 + strip_ext), f7781775d8d5e651d2a9a013c7e046d0 and
  e0ca90b912411aa31978732f5daf6533: the same bytes but for the compiler revision (header bytes 32 to 34) and the checksum (byte 9).
- ../extras/hibnv.py d8d99f9d and laptop.sh 78c6721a: unchanged. daily.sh and norecord.sh: changed for the installer, each change marked "acer-hib6".
- The main chat's emulator tests (QEMU) are in the source zip, project files build/hib-handover-1230; they were not run again here.
Not taken: the zip's SSDT-KEYW-8730G and SSDT-UPRT-8730G (the 8730G thread's; with iasl 20230628 they do not compile to the .aml files in the zip),
bluetooth.sh, tiger.sh, nvramfix.py, make-installer-usb.command (other threads'), debug=0x100.
