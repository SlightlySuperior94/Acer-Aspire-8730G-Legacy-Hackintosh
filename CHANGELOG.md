# Changelog

## 1.0, renewed on 1 January 2027

Collect Logs no longer writes the names of the accounts on your Mac into its zip. They are user1, user2 there, in the text, in folder paths and in file names, and names of computers and mail addresses go as well. An account that is called like an everyday word, such as mark or max, is replaced where a name stands. That covers the small collectors for Ethernet, the SD card and Tiger too. Nothing else in the download changed. If you got it earlier, download it again before you share a zip from Collect Logs.

## 1.0 (1 January 2027)

The first public release.

- OpenCore 1.0.8 with OpenDuet for Mac OS X 10.4 Tiger to macOS 26 Tahoe
- Set-ups for the Aspire 5920G and the Aspire 8730G, and for their sister models with other graphics chips
- USB Installer Maker, Install Acer EFI, the AspireSMC menu bar app and settings pane, Legacy Software Update, Collect Logs and TV Tuner
- `Get The Missing Parts.command` downloads the parts that we can't pass on ourselves, checks them and switches them on
- A fix for Snow Leopard 10.6.8 stopping at start-up. The fault is in Apple's AppleHPET driver in 10.5 to 10.7. **It still waits for a test on the laptop**
- [BIOS tools](docs/BIOS-TOOLS.md) for both laptops, with a guide: change BIOS settings, unlock the 8730G's hidden menus, save a copy of the BIOS, and look inside one

What is different from the package on the laptops it was made on:

- No serial numbers. Install Acer EFI makes your own
- No drivers, patches or pictures that belong to Apple, NVIDIA or people whose licence doesn't allow it. [Not included](docs/NOT-INCLUDED.md) lists every one
- No AirPlay Speaker
- Only the two Acers, not the other laptops that we have set-ups for
- Own drawings in place of product pictures
