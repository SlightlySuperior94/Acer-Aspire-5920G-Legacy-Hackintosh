# Acer Aspire 5920 (GMA X3100) (`a5920`)

Configs made for this laptop from the 5920G trees (build-unified.py, 21 Nov 2026). Not run on this model yet: keep a
working way to boot until it has started once.

## Hardware seen (github.com/linuxhw LsPCI / Dmesg, 17 machines)

- Chipset: PM965 / GM965 + ICH8M (5920G board); host bridge 8086:2a00, subsystem 1025:0121
- Graphics: 8086:2a02 Mobile GM965/GL960 Integrated Graphics Con (17)
- Audio: ALC1200 (8) -> VoodooHDA 10.5 - 10.15
- Touchpad: Synaptics (8) -> VoodooPS2
- LAN: Broadcom BCM5787M: BCM5722D 2.3.6 (10.6 - 26), AppleBCM5787MEthernet (10.5); path PciRoot(0x0)/Pci(0x1c,0x5)/Pci(0x0,0x0)
- WiFi cards seen (fit a supported one if yours is Intel / Realtek / Ralink):
    - 8086:4222 PRO/Wireless 3945ABG [Golan] Network Conne (14): no Mac OS X driver
    - 8086:4229 PRO/Wireless 4965 AG or AGN [Kedron] Netwo (1): no Mac OS X driver
    - 8086:4237 PRO/Wireless 5100 AGN [Shiloh] Network Con (1): no Mac OS X driver
- Card reader / FireWire: 1180:0592 R5C592 Memory Stick Bus Host Adapter, 1180:0822 R5C822 SD/SDIO/MMC/MS/MSPro Host Adapter, 1180:0832 R5C832 IEEE 1394 Controller, 1180:0852 xD-Picture Card Controller
- DSDT: INTEL CRESTLNE (7)
- ACPI names (Linux dmesg): video GFX0, EC \_SB_.PCI0.LPCB.EC0_, lid LID, battery BAT1

## Configs

- `EFI/`: `config-installed-mkext.plist`, `config-installer.plist`, `config-x3100-duallink.plist`, `config.plist`
- `LEOPARD/`: `config-installer.plist`, `config-x3100-duallink.plist`, `config.plist`
- `MOUNTAINLION-ELCAPITAN/`: `config-installer.plist`, `config.plist`
- `SIERRA-TAHOE/`: `config-oclp-rootpatch.plist`, `config.plist`

Graphics: GMA X3100. Backlight: ACPIBacklight with SSDT-PNLF-IGPU.
install-efi.command detects the laptop and installs its config; by hand, copy the tree's EFI, then the
config over EFI/OC/config.plist. Sources: LAPTOPS/README.md, tools/laptops/hardware.json.
