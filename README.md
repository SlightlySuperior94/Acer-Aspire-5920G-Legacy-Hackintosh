<p align="center"><img src="images/laptop-5920g.png" width="420" alt="Drawing of an Acer Aspire 5920G"></p>

<h1 align="center">Acer Aspire 5920G Legacy Hackintosh</h1>

<p align="center">
Mac OS X 10.4 Tiger to macOS 26 Tahoe on a laptop from 2007, with OpenCore, our own drivers and a set of apps that do the hard parts.
</p>

<p align="center">
<a href="../../releases/latest"><b>Download</b></a> ·
<a href="docs/INSTALL.md">Install guide</a> ·
<a href="docs/BIOS-TOOLS.md">BIOS tools</a> ·
<a href="docs/NOT-INCLUDED.md">Not included</a> ·
<a href="docs/TROUBLESHOOTING.md">Troubleshooting</a> ·
<a href="docs/BUILDING.md">Sources and building</a> ·
<a href="CREDITS.md">Credits</a>
</p>

<p align="center">
<img alt="OpenCore 1.0.8" src="https://img.shields.io/badge/OpenCore-1.0.8-1f6feb">
<img alt="Mac OS X 10.4 to macOS 26" src="https://img.shields.io/badge/OS%20X%20%7C%20macOS-10.4%20to%2026-1b7f79">
<img alt="No root patches needed up to 10.13" src="https://img.shields.io/badge/root%20patches-none%20up%20to%2010.13-2ea043">
</p>

---

One download starts every Mac OS X and macOS release from 10.4 to 26 on this laptop. It has the EFI for each system, an app that makes installer sticks, an app that puts the right EFI on a disk, a menu bar app, a settings pane, and the sources of what we wrote ourselves.

The same download also has the set-ups for the **Aspire 8730G**. Its own pages are in [Acer-Aspire-8730G-Legacy-Hackintosh](https://github.com/SlightlySuperior94/Acer-Aspire-8730G-Legacy-Hackintosh).

> [!IMPORTANT]
> - **Back up first.** Making a stick erases the stick, and installing a system can erase a disk. This is a hobby project, and you use it at your own risk.
> - **Run `Get The Missing Parts.command` once before you make a stick.** A few parts may not be passed on by us. This gets the ones with a public source and puts them in place.
> - **Make your own serial numbers.** The ones in the download are neutral placeholders. In Install Acer EFI, click **Advanced** and set **Serial Numbers** to **Make New Ones**.

## What you get

| | |
|---|---|
| <img src="images/usb-installer-maker.png" width="40"> **USB Installer Maker** | Makes an installer stick, with one system or several. It can download 10.7 and newer from Apple |
| <img src="images/install-acer-efi.png" width="40"> **Install Acer EFI** | Puts the right EFI on a disk or stick, backs up the old one, and installs the extras |
| <img src="images/aspiresmc.png" width="40"> **AspireSMC** | Menu bar app: processor, graphics, battery, fan, temperatures, network, Keep Awake, AirPods, on-screen displays |
| <img src="images/pane.png" width="40"> **AspireSMC settings pane** | Fan, battery, keyboard and trackpad, sound, webcam, displays and Wi-Fi in one place |
| <img src="images/legacy-software-update.png" width="40"> **Legacy Software Update** | Apple's update catalogue for old systems as a simple list |
| <img src="images/collect-logs.png" width="40"> **Collect Logs** | One zip with everything needed to find a fault. Look through it before you share it |
| **[BIOS tools](docs/BIOS-TOOLS.md)** | Change BIOS settings from Mac OS X, save a copy of the BIOS and everything else about the laptop, and look inside a BIOS |
| **EFI** | OpenCore 1.0.8 with OpenDuet for this laptop's BIOS, and 318 ready set-ups that all pass OpenCore's own check |

The apps run on every system from 10.4 to 26, on Intel. There are separate copies of USB Installer Maker and Install Acer EFI for M-series Macs.

## The laptop

| Part | What is in it |
|---|---|
| Processor | Intel Core 2 Duo. Made and tested with a T9300 (Penryn); the first models came with Merom chips |
| Graphics | NVIDIA GeForce 8600M GS |
| Screen | 15.4", 1280 × 800 |
| Sound | Realtek ALC888S, with the subwoofer |
| Ethernet | Broadcom BCM5787M |
| Wi-Fi | Dell DW1390 (Broadcom BCM4311), swapped in. The Intel card it came with has no driver |
| Bluetooth | Broadcom BCM2045 |
| Card reader | Ricoh SD |
| Webcam | Acer Crystal Eye |
| Trackpad | Synaptics |
| BIOS | Old-style BIOS, no UEFI. OpenDuet takes care of that |

There are also set-ups for the 5920 with Intel GMA X3100 graphics and for a 5920G with a Radeon card. Those come from other people's hardware reports, and nobody has tried them yet.

## What works

"Works" means that we saw it on the laptop itself, in its logs or in daily use. Mavericks (10.9.5) is the system it was used with most.

| Works | On | |
|---|---|---|
| ✅ Starting from its own disk | 10.4.10, 10.4.11, 10.5.8, 10.6.8, 10.7.5, 10.8.5, 10.9.5, 10.10.5, 10.11.6 | See 10.6.8 under "In progress" |
| ✅ Graphics | 10.6 to 10.11 | Quartz Extreme and Core Image. On 10.4 a plain 1280 × 800 desktop |
| ✅ Sound | 10.4 to 10.11 | Speakers and volume keys. The subwoofer plays from 10.6 on |
| ✅ Ethernet | 10.4 to 10.11 | Our own driver from 10.6. On 10.4 and 10.5 it needs [one part you add yourself](docs/NOT-INCLUDED.md) |
| ✅ Wi-Fi and Bluetooth | 10.6 to 10.11 | With the Wi-Fi card above. AirPods too, with battery levels in the menu bar |
| ✅ Trackpad and keyboard | 10.4 to 10.11 | Two-finger scrolling everywhere, more gestures on newer systems |
| ✅ Brightness | 10.4 to 10.11 | |
| ✅ Battery, fan and temperatures | 10.4 to 10.11 | |
| ✅ Sleep and wake | 10.6 to 10.11 | |
| ✅ Hibernation | 10.9.5 | Saves the memory to the disk and comes back where you were |
| ✅ Webcam | 10.9 | Photo Booth, QuickTime Player and FaceTime |
| ✅ SD card reader | 10.6 to 10.11 | |
| ✅ YouTube with VacuumTube | 10.8 to 10.11 | It plays real video. It is [a separate download](https://github.com/SlightlySuperior94/VacuumTube/releases/tag/old-macs-2.1.3.23), and not in this one yet. These four systems are where it runs most steadily |

| In progress | |
|---|---|
| 🟡 Snow Leopard 10.6.8 stopping at start-up | **Fixed, waiting for a test on the laptop.** The cause is a fault in Apple's own AppleHPET driver in 10.5 to 10.7. OpenCore now corrects it while the system starts |
| 🟡 macOS 10.12 to 26 | They start in a virtual machine with this package and its drivers. We have no report of them on the laptop yet |
| 🟡 Tiger 10.4: Quartz Extreme and Core Image | The desktop works without them. Full graphics on the built-in screen is being worked on |
| 🟡 Tiger 10.4: webcam and the "e" key | The camera gives a green picture |
| 🟡 Tiger 10.4 and Leopard 10.5: sleep | They go to sleep and don't wake. Switch sleep off there |
| 🟡 HDMI | The laptop can freeze when a TV is connected |
| 🟡 Hibernation on 10.6.8, 10.7.5, 10.8.5, 10.10.5 and 10.11.6 | Set up, never seen coming back. The system goes back to plain sleep by itself if it fails |

| Limits | |
|---|---|
| ❌ 3D graphics on 10.14 and newer | NVIDIA's drivers for this chip end with 10.13. On 11 and newer, [OpenCore Legacy Patcher](https://dortania.github.io/OpenCore-Legacy-Patcher/) can put them back with root patches, on 26 only from 26.7. There is no way on 10.14 and 10.15 |
| ❌ This Wi-Fi card on macOS 12 and newer | Needs root patches too |
| ❌ Bluetooth on macOS 14.1 and newer | Needs root patches too |

## Which system should I install?

**10.9.5 Mavericks** is the one with the most hours on this laptop, and everything in the first table works on it. **10.11.6 El Capitan** is the newest one we ran on the laptop itself. Take 10.4 or 10.5 for the fun of it, and 10.12 or newer if you like to try things and can report back.

## Quick start

1. [Download](../../releases/latest) `Acer-Legacy-Hackintosh-1.0.zip` and unpack it on any Mac, or on a Hackintosh that already works.
2. Double-click **Get The Missing Parts.command**. Do this on OS X 10.9 or newer.
3. Open **USB Installer Maker**, choose the stick, the system and *Acer Aspire 5920G*, and click **Make Stick**.
4. Start the laptop, press **F12** and choose the stick. Install the system.
5. Start the installed system with the stick once more, open **Install Acer EFI**, choose the laptop's own disk, set **Serial Numbers** to **Make New Ones** (under **Advanced**) and click **Install**. The extras go in at the same time.

Every step in detail: **[Install guide](docs/INSTALL.md)**.

## Not included, and where to get it

Some parts belong to Apple or have no licence that lets us pass them on. The set-ups that use one have that entry switched off until the part is there.

| Part | What is missing without it | Where to get it |
|---|---|---|
| Drivers from OpenCore Legacy Patcher | Several things on macOS 10.13 and newer | `Get The Missing Parts.command` gets them |
| A fast driver for Mac OS Extended disks | Recovery sticks take so long that they seem stuck | `Get The Missing Parts.command` gets it |
| The start-up picker's pictures and sound | You see a plain text menu | `Get The Missing Parts.command` gets them |
| AppleBCM5787MEthernet | Ethernet on **10.4 and 10.5** | An old community build. You add it yourself |
| SimpleHDA | Sound on **macOS 26**. Or choose "Other sound driver", which is included | [From its maker](https://github.com/laobamac/SimpleHDA) |
| AirPlay Speaker | Playing sound from an iPhone to this laptop on 10.6.8 | Nowhere: it has a key in it that belongs to Apple |
| Root patches | 3D graphics on macOS 11 and newer | [OpenCore Legacy Patcher](https://dortania.github.io/OpenCore-Legacy-Patcher/) |

The full list, with the exact file names and places: **[Not included](docs/NOT-INCLUDED.md)**.

## In this repository

| Folder | |
|---|---|
| [`Source/Drivers`](Source/Drivers) | Our drivers and our changes to other people's |
| [`Source/ACPI`](Source/ACPI) | The ACPI tables for this laptop |
| [`Source/OpenCore`](Source/OpenCore) | Hibernation, starting Tiger, and the SD card reader inside OpenCore |
| [`Source/Apps`](Source/Apps) | The apps, the pane and the installer |
| [`Source/Package`](Source/Package) | The scripts that made this public package |
| [`Set-ups`](Set-ups) | The main OpenCore configs, to read without the download |
| [`docs`](docs) | The guides |

The finished drivers and apps are in the download on the [Releases page](../../releases), not in the repository.

## Help and contributions

Open an [issue](../../issues) and say which system, which processor and which Wi-Fi card you have, and what you changed. A zip from **Collect Logs** helps most, but look through it first. It leaves out serial numbers and network names and writes user1, user2 for the accounts on your Mac, but please still check.

The most useful reports right now: Snow Leopard 10.6.8, anything on 10.12 or newer, and a 5920 with Intel or Radeon graphics.

## Credits and licence

This stands on the work of many others: [acidanthera](https://github.com/acidanthera), [Dortania](https://dortania.github.io), RehabMan, Slice, the VoodooHDA, VoodooPS2 and VoodooSDHC authors, Adlan Razalan, chris1111, [laobamac](https://github.com/laobamac), [OpenIntelWireless](https://github.com/OpenIntelWireless) and more. The full list with every licence is in **[CREDITS.md](CREDITS.md)**.

What we wrote ourselves is under the [BSD 3-Clause licence](LICENSE). Every other part keeps its own.

This project has nothing to do with Apple, Acer or NVIDIA. Mac OS X, macOS, AirPlay and the other names belong to their owners.
