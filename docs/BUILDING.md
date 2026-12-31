# Sources and building

You don't need any of this to use the download. It is for people who want to read, change or reuse what we wrote.

## Where things are

| Folder | What it is |
|---|---|
| `Source/Drivers/SMC5920G` | Fan, temperatures, battery, lid, radios and keys, as a VirtualSMC plug-in (10.6 and newer), and on its own for 10.4 and 10.5 |
| `Source/Drivers/BCM5722D` | Ethernet for 10.6 and newer, from the driver by Adlan Razalan |
| `Source/Drivers/UVC5920G` | Makes Apple's camera driver accept the Crystal Eye webcam |
| `Source/Drivers/Mic5920G` | Cleans up the sound of the built-in microphone |
| `Source/Drivers/MixedWiFi` | Lets old systems join a network that has WPA2 and WPA3 at once |
| `Source/Drivers/VoodooPS2` | The trackpad and keyboard driver for 10.5, and the changes for the media keys of the 5920G |
| `Source/Drivers/ACPIBacklight` | Brightness on 10.4 and 10.5 |
| `Source/Drivers/TigerDisplay`, `Model31-Tiger` | The built-in screen, and the T9300 processor, on 10.4 |
| `Source/Drivers/PLimitFix`, `PLimitSync` | Keep the processor from staying slow |
| `Source/Drivers/Patches` | Scripts that change other people's finished drivers: sound layouts, SD card, Ethernet |
| `Source/OpenCore` | HibernateGuard and TigerStart, the small programs that run before the system |
| `Source/ACPI` | The ACPI tables, as `.dsl` |
| `Source/Apps` | The apps and the settings pane, in plain C on the Objective-C runtime |
| `Source/Package` | The programs that made the public download out of our own package |
| Branch [`package`](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/tree/package) | The download, unpacked |
| `Set-ups` | The main OpenCore configs, to read without the download |

SMC8730G, BCM5764M and the tables of the 8730G are in the [8730G repository](https://github.com/SlightlySuperior94/Acer-Aspire-8730G-Legacy-Hackintosh).

## How we build

Everything is built on Linux, without a Mac and without Xcode. That is the only way to get one set of tools to make programs for 10.4 and 26.

- **Drivers and apps**: clang and lld from LLVM 18.
- **Kernel headers**: Apple's open source releases, such as `xnu-1504.15.3` with `IONetworkingFamily-75.1` for 10.6 and `xnu-1228.9.59` for 10.5. Get them from [apple-oss-distributions](https://github.com/apple-oss-distributions).
- **ACPI tables**: `iasl -oE name.dsl`.
- **Configs**: checked with `ocvalidate` from OpenCore 1.0.8.

> [!NOTE]
> The build scripts are the ones we use, with the paths of our own build machine in them, such as `/opt/build`. They show every option that matters, but they won't run on your machine until you change those paths. The helper files for the linker (`.tbd` lists of Apple's system libraries) are not here either: use the ones from an SDK.

Each `build.sh` begins with a comment that says what comes out and what it needs.

## Rules that saved us from many panics

- Compile drivers with `-fno-register-global-dtors-with-atexit`, and with `-mllvm -disable-atexit-based-global-dtor-lowering`. Otherwise they can't be unloaded.
- 10.5 and 10.4 need the class layout of their own kernel. `checkkext.py`, `vtcheck.py` and `pad104.py` check it.
- 10.10 and older can't read zip files with Zip64 headers, and some stop at data descriptors. `Source/Package/make_zip.py` makes one that opens everywhere.

## Making the download yourself

`Source/Package/make_public.py` takes our full package and leaves out what may not be passed on: it removes the parts, switches off the entries that use them, writes the list that `Get The Missing Parts.command` works from, puts neutral serial numbers in, and signs the changed apps again. It needs that full package, which isn't public, so you can read it but not run it from scratch. To change the download, take the branch `package`, change what you like, and check it:

```
python3 ocv.py "Acer Legacy Hackintosh" /path/to/ocvalidate
python3 make_zip.py "Acer Legacy Hackintosh" out.zip
```

GitHub then does the rest by itself: [`.github/workflows/download.yml`](../.github/workflows/download.yml) zips the branch `package`, checks the signatures, the fetch command, every set-up and the apps on a Mac, and puts the zip on the release.
