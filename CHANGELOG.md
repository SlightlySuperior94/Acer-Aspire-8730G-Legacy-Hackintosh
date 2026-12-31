# Changelog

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
