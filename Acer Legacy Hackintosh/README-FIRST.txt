ACER LEGACY HACKINTOSH
for the Acer Aspire 5920G and the Acer Aspire 8730G
Mac OS X 10.4 Tiger to macOS 26 Tahoe, started with OpenCore

START HERE
1. Copy this whole folder to a Mac's disk (any Intel or Apple silicon Mac, or a working Hackintosh).
2. Double-click "Get The Missing Parts.command" once. A few parts belong to Apple or have no licence that
   lets us pass them on. This gets the ones that have a public source, checks each file and puts it in place.
   Do this on a Mac with OS X 10.9 or newer, where secure downloads work.
3. Open "USB Installer Maker" to make an installer stick, or "Install Acer EFI" to put the EFI on a disk that
   already has macOS. Choose your laptop. In "Install Acer EFI" click Advanced and set Serial Numbers to
   "Make New Ones". The ones in this package are neutral placeholders: never use them for iCloud, iMessage or
   the App Store.
4. Start the laptop, press F12 and choose the stick. If F12 does nothing, press F2 and turn on "F12 Boot Menu".

IF macOS SAYS THE APP IS FROM AN UNKNOWN DEVELOPER
The apps are not signed with an Apple developer account. Control-click the app, choose Open, then Open again.
On macOS 15 and newer: System Settings > Privacy & Security > Open Anyway.

BACK UP FIRST. Making a stick erases the stick, and installing macOS can erase a disk.

WHAT IS WHERE
USB Installer Maker         makes a stick with one or more macOS installers and the EFI
Install Acer EFI            puts the right EFI on a disk or stick
Apple Silicon               the same two apps for M-series Macs
Extras                      tools for the finished system: settings pane, sound, colours, logs and more.
                            Start with "install-all-extras.command" in this folder, on the laptop itself.
EFI, TIGER, LEOPARD, MOUNTAINLION-ELCAPITAN, SIERRA-TAHOE
                            the EFI for each group of systems. The apps choose the right one.
LAPTOPS                     setups made for the 8730G and for the Radeon versions
Missing Parts               what is not included, where to get it and where it goes
LICENSES                    who made what, and the licences

Full guide, what works, and help:
https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh
https://github.com/SlightlySuperior94/Acer-Aspire-8730G-Legacy-Hackintosh

This is a hobby project. It comes without any warranty. It is not from Acer or Apple.
