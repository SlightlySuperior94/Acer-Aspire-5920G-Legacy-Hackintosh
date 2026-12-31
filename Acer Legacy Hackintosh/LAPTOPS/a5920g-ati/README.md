# Acer Aspire 5920G with Radeon (`a5920g-ati`)

Configs made for this laptop from the 5920G trees (build-unified.py, 21 Nov 2026). Not run on this model yet: keep a
working way to boot until it has started once.

## Hardware seen (github.com/linuxhw LsPCI / Dmesg, 0 machines)

- Chipset: PM965 / GM965 + ICH8M (5920G board); host bridge 8086:2a00, subsystem 1025:0121
- Graphics: 
- Audio: not in the probes -> VoodooHDA 10.5 - 10.15
- Touchpad: not in the probes -> VoodooPS2
- LAN: Broadcom BCM5787M: BCM5722D 2.3.6 (10.6 - 26), AppleBCM5787MEthernet (10.5); path varies
- WiFi cards seen (fit a supported one if yours is Intel / Realtek / Ralink):
- DSDT: ?
- ACPI names (Linux dmesg): video -, EC - (no ACPI EC), lid -, battery -

## Configs

- `EFI/`: `config-installed-mkext.plist`, `config-installer.plist`, `config.plist`
- `LEOPARD/`: `config-installer.plist`, `config.plist`
- `MOUNTAINLION-ELCAPITAN/`: `config-installer.plist`, `config.plist`
- `SIERRA-TAHOE/`: `config-oclp-rootpatch.plist`, `config.plist`

Graphics: Mobility Radeon HD 3470 / HD 3650. Backlight: ACPIBacklight with SSDT-PNLF-PEG.
install-efi.command detects the laptop and installs its config; by hand, copy the tree's EFI, then the
config over EFI/OC/config.plist. Sources: LAPTOPS/README.md, tools/laptops/hardware.json.
