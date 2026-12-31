# BIOS tools for the Aspire 5920G

What we made for this laptop's BIOS, how to use it and how it works. The tools are in the folder [BIOS-tools](../BIOS-tools). You don't need any of them to run Mac OS X. The settings in the [Install guide](INSTALL.md) are enough for that.

| Tool | What it is for | Does it write to the BIOS chip? | Tried on a real 5920G? |
|---|---|---|---|
| [BIOS settings in the settings pane](#bios-settings-in-the-settings-pane) | Changes ten BIOS settings from Mac OS X, without F2 | No, only the saved settings | The places of the settings, yes. No report of a change made this way yet |
| [Hardware dump](#hardware-dump) | Saves everything about the laptop to a stick, the BIOS chip too | No, it only reads | Yes, and on other laptops |
| [Compare two dumps](#compare-two-dumps) | Shows which byte a BIOS setting changes | No, it only reads files | Yes |
| [Look inside a BIOS](#look-inside-a-bios) | Takes a BIOS file apart and lists every menu and setting | No, it only reads a file | Not needed |
| [BIOS for newer graphics cards](#bios-for-newer-graphics-cards) | A modded BIOS by .NetRoller 3D. Not ours, and not in here | **Yes** | Yes, our laptop runs it |

The Aspire 8730G has its own [unlocked BIOS and guide](https://github.com/SlightlySuperior94/Acer-Aspire-8730G-Legacy-Hackintosh/blob/main/docs/BIOS-TOOLS.md).

## BIOS settings in the settings pane

1. Open **System Preferences** (System Settings from macOS 13) and then the **AspireSMC** pane.
2. Go to the page with **This Laptop**, **Storage**, **BIOS** and **Lights**, and choose **BIOS**. It shows the settings that matter for Mac OS X. A ✓ means right, a ⚠ means that you should change it in the BIOS with F2.
3. Click **Change BIOS Settings…** for the ones that are safe to change here: the Acer logo at start, F12 boot menu, network boot, D2D recovery, QuickBoot, the summary screen, the second processor core, virtualization, Num Lock and the key click.

Each change is saved at once and counts from the next start. This needs BIOS 1.3813 and our SMC5920G driver. It is there on 10.6 and newer, not on 10.4 and 10.5.

**How it works.** The BIOS keeps its settings in the battery-backed memory of the clock chip. SMC5920G reads that memory and knows where 17 of the settings are. The other 7 are only shown, because a wrong value there could stop the laptop from starting. Before it changes anything it checks the BIOS's own checksum, and that every setting has a value that exists. If something doesn't fit, it refuses and says why. The list is in [`acer_bios.h`](../Source/Apps/Settings%20pane/acer_bios.h).

**Undo it.** Change it back in the same place, or with F2. To switch the whole feature off, add `-smc5920g-nobios` to the boot arguments.

### The settings that matter

| Setting | Best for Mac OS X | What we saw |
|---|---|---|
| SATA Mode | AHCI | IDE needs other drivers and is slower |
| F12 Boot Menu | Enabled | Lets you pick a USB stick |
| Network Boot | Disabled | Starts faster. Enabled works too |
| D2D Recovery | Disabled | It is for Acer's Windows recovery |
| Core Multi-Processing | Enabled | Both processor cores |
| Legacy USB Support | Enabled | Keyboards and sticks work in the picker |
| Disable ACPI _Sx | None | Anything else takes sleep away |
| Local Bus IDE adapter | Both or Primary | Secondary makes the DVD or Blu-ray drive disappear |
| Native Mode Operation | Auto | Both started fine too |
| ASF: Minimum WatchDog Timeout | 5 | At 60 our laptop didn't switch off when Mac OS X shut down. At 5 it did |
| Installed O/S, Large Disk Access Mode | Leave | No difference to the hardware |
| IGD, ME Devices, BIA Control, GMCH BLC | Leave | They do nothing on this board. The Intel graphics are off for good when a graphics card is in |

Acer's own BIOS hides many of these. They show with the modded BIOS below.

## Hardware dump

LaptopDump is our tool in the OpenCore picker. It works on nearly any PC laptop, also with a UEFI BIOS, and not only on the Acers.

1. Start OpenCore from the stick or disk. In the picker choose **Hardware dump (BIOS, ACPI, EC, PCI, audio)**. Press **Space** first if you don't see it.
2. Leave it alone while it names its steps on the screen. At one step it asks for the special keys: press them one after the other, or press Esc to skip that.
3. It takes a few minutes. If the screen doesn't change for five minutes, hold the power button until the laptop is off and start the dump again. It leaves that step out and finishes the rest.
4. The result is in `LAPTOP-DUMP/<date-time>` on the EFI partition you started from.

To use it on a laptop without OpenCore, format a stick as FAT32, copy `EFI/OC/Tools/LaptopDump.efi` from the download to `EFI/BOOT/BOOTX64.efi` on it, and start from it. That needs a UEFI BIOS with Secure Boot off.

**What it saves:** the BIOS chip, the saved settings (`cmos.bin`, `cmos-ext.bin`), the ACPI tables, SMBIOS, every PCI device, the keyboard controller's memory (`ec-1.bin`), the sound chip, the screen's data, the graphics card's BIOS, memory modules and disks. `summary.txt` says what it found and what it skipped.

**It only reads.** No chip, setting or drive gets written, apart from the address registers that any read needs, and those are put back. The files go to the EFI partition, and it stops before that is full.

[More about it, and the source](../BIOS-tools/LaptopDump/README.md). For a laptop with a UEFI BIOS, `setupmap.py` in the same folder lists every BIOS setting from the chip copy, hidden ones too.

## Compare two dumps

This is how we found where each setting is. Make a dump, change **one** setting in the BIOS, make another dump, and compare:

```
python3 BIOS-tools/dumpdiff.py 20261125-225936 20261125-230339
```

It names the settings that changed on a 5920G, the bytes of the settings memory, and the PCI registers that moved with them. It leaves out what changes at every start, such as the clock. With `--chain` and more than two dumps it compares each with the one before, and `--table` prints them side by side.

The names come from [`5920G-setup-options.txt`](../BIOS-tools/5920G-setup-options.txt), a list of 111 settings of BIOS 1.3813 with their place, their choices and Acer's default. We read it out of the BIOS, and the 17 settings that the driver uses match our dumps.

You need [Python](https://www.python.org/downloads/) 3.6 or newer for all the scripts on this page.

## Look inside a BIOS

Two small scripts for Phoenix TrustedCore BIOSes. They were tried with the 5920G and the 8730G and may work with other laptops of that time. They only read the file you give them.

```
python3 BIOS-tools/phoenix_extract.py bios.wph inside
python3 BIOS-tools/phoenix_menu.py inside
```

The first one takes the BIOS apart into its modules and unpacks them: `_T00` is the Setup menu, `_S00` its texts, `_A..` the ACPI tables, `_R..` the start-up code of the graphics and network cards. It works with a .WPH file, or with `bios-chip.bin` from a dump.

The second one prints the Setup menus as a tree, with the choices and the number the BIOS keeps each option under.

**How the 5920G's BIOS stores a setting.** Each setting has a number. A table in the BIOS turns that into a bit in one of two memory banks: the clock chip's own (ports 70h/71h) or the upper one (72h/73h). Bytes 2Eh and 2Fh hold the sum of bytes 10h to 2Dh. If that sum is wrong at start, the BIOS loads its defaults.

## BIOS for newer graphics cards

Acer's BIOS only knows the graphics card the laptop came with. For another MXM card, such as a GeForce 9600M GT, people use the modded BIOS **5920G_MXM_V3.WPH** by **.NetRoller 3D**. It also shows the hidden menus. Our laptop runs it.

- It isn't ours and has no licence, so it isn't in here. A copy of .NetRoller 3D's list is in [this VOGONS thread](https://www.vogons.org/viewtopic.php?p=1427929). The download links there are old, and may not work any more.
- The author calls it a beta and reports one bad flash on a 5920G. Read the notes there before you start, and make a hardware dump first: `bios-chip.bin` in it is the copy you need if you ever have to write the chip with a programmer.
- The file on our laptop has the SHA-256 `92622ffa51e170c54c4e0c1b15b50250b397305e5eeeb8d4b9fae292f231cf81`.
- Acer's own BIOS 1.3813 is on [Acer's support site](https://www.acer.com/support).

We didn't make a flash tool for the 5920G. Flashing a BIOS can break a laptop for good.

## Keep these files to yourself

A dump holds your serial number, network addresses, and sometimes a Windows key. In the text files they are blanked, but `bios-chip.bin`, `flash-spi.bin`, `smbios*.bin`, `cmos*.bin` and the other `.bin` files are exact copies. Please don't put them in a bug report or on a website. The [LaptopDump page](../BIOS-tools/LaptopDump/README.md#private-files) has the whole list.
