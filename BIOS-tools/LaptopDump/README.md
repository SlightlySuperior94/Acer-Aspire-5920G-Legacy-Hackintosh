# LaptopDump 1.8

Saves everything that can be read from a PC laptop before a system starts: the BIOS chip, ACPI tables, PCI devices, sound, graphics, memory, disks and more. It runs from the OpenCore picker or straight from a stick. The [guide](../../docs/BIOS-TOOLS.md#hardware-dump) shows how to use it.

## Good to know

- **Esc** in the first 3 seconds cancels. After that leave it alone, except at step 20, which asks for the special keys. Esc skips that step.
- If the screen doesn't change for five minutes, hold the power button until the laptop is off, and start the dump again. It leaves that step out and finishes the rest. **R** at the start tries the left out steps again.
- The result is in `LAPTOP-DUMP/<date-time>` on the EFI partition it was started from. `full-dump.txt` means that every file is whole, `partial-dump.txt` that some are missing. `summary.txt` says which, and what was found.
- A new dump replaces this laptop's older ones, but only once it is complete.
- It needs 8 MB of free space, and about 25 MB for a new laptop. It never fills the partition.

## What it does to the laptop

It only reads. No chip, setting, BIOS variable or drive gets written, apart from the address registers that any read needs, and those are put back. Some laptops keep the Wi-Fi card's or the sound chip's memory switched off at the picker. That is switched on for the read and off again.

It was used on an Acer Aspire 5920G and 8730G, a Dell XPS 15 9550 and others. The part for laptops from 2011 and 2012 has not been tried on a real one yet.

## Private files

Serial numbers, network addresses and the Windows key are blanked in the text files. These files are exact copies or name your hardware, so keep them to yourself:

| Files | What is in them |
|---|---|
| `bios-chip*.bin`, `flash-spi.bin`, `rom-top4m.bin`, `rom-window.bin` | The whole BIOS chip, with serial number, network address and sometimes the Windows key |
| `*-chip-*.bin`, `gpu-bios-*.bin`, `gpu-nvhm.bin` | Memory of the network, Wi-Fi and graphics chips |
| `smbios*.bin`, `cmos*.bin`, `ec-*.bin`, `hii.bin` | The laptop's identity, settings and passwords area |
| `acpi-orig`, `acpi-????.bin`, `pciext`, `igd-opregion.bin` | Memory the ACPI tables use |
| `vars`, `uefi-vars.txt`, `boot-options.txt`, `vpd*` | BIOS variables and start entries |
| `edid*`, `dpcd.txt`, `spd-*.bin`, `mem-*.bin`, `late-*.bin`, `*-at-*.bin` | Serial numbers of the screen and memory modules, raw memory |
| `disk-*-identify.bin`, `nvme-*-controller.bin`, `nvme-*-namespace1.bin` | Serial numbers of the disks |
| `md5.txt` | Checksums of the files above |

If `summary.txt` says that the laptop's own SMBIOS was not found, the `acpi` folder is private too.

The BIOS in a dump also belongs to the laptop's maker, so it isn't yours to share.

## List every BIOS setting of a newer laptop

`setupmap.py` works with the chip copy of a laptop with a UEFI BIOS by Insyde or AMI:

```
python3 setupmap.py flash-spi.bin
```

It writes `setup-map.txt` and `setup-map.csv`: every setting, hidden ones too, with its place, its choices, the default and what is set now. It never prints passwords. For the 5920G and 8730G use `phoenix_extract.py` and `phoenix_menu.py` in the folder above.

## Build it

You need `clang` and `lld`. Nothing else is used.

```
sh build.sh
```

| File | For |
|---|---|
| `LaptopDump.efi`, `LaptopDump-IA32.efi` | The picker's Tools list, or `EFI/BOOT/BOOTX64.efi` on a stick. The second is for a 32-bit OpenCore |
| `LaptopDumpDrv.efi`, `LaptopDumpDrv-IA32.efi` | An OpenCore driver that saves a few late readings by itself at start |
| `LaptopDumpOnce.efi`, `LaptopDumpOnce-IA32.efi` | Runs every step once by itself, for a picker that takes no keys |
