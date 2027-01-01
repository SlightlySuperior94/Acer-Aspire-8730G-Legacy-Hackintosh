# Not included, and where to get it

Some parts belong to Apple, or came without a licence that lets us pass them on. They are not in the download. Every set-up that uses one has that entry switched off until the part is there.

The command **Get The Missing Parts.command** in the download puts parts in place and switches their entries on. You can run it as often as you like.

## Got for you by the command

These have a public source. The command downloads each one from there, checks it against a fixed checksum and puts it in every folder that needs it.

| Part | What it is for | From |
|---|---|---|
| HfsPlusLegacy.efi | Starting from Mac OS Extended disks quickly. Without it OpenCore's own OpenHfsPlus is used, which is very slow. In our test in a virtual machine a recovery stick for 10.13 took 17 minutes to start. With this one it took two | [OcBinaryData](https://github.com/acidanthera/OcBinaryData) |
| apfs_aligned.efi | APFS disks. Without it OpenCore uses the driver on the disk itself | OcBinaryData |
| ExFatDxeLegacy.efi | Seeing exFAT disks in the picker | OcBinaryData |
| Pictures and sounds of the picker | Without them you see a plain text menu | OcBinaryData |
| AAAMouSSE, telemetrap | macOS 10.13 and 10.14 and newer on these processors | [OpenCore Legacy Patcher](https://github.com/dortania/OpenCore-Legacy-Patcher) |
| NoAVXFSCompressionTypeZlib, three versions | macOS 12.4 and newer | OpenCore Legacy Patcher |
| AppleIntelCPUPowerManagement and its Client | Processor speed and heat on macOS 13 and newer | OpenCore Legacy Patcher |
| USB1.1-Injector | Bluetooth and other USB 1.1 parts on macOS 13 to 14.0 | OpenCore Legacy Patcher |
| AppleIntelPIIXATA, two versions | The DVD drive on macOS 11 and newer | OpenCore Legacy Patcher |
| IO80211ElCap, corecaptureElCap | Older Broadcom Wi-Fi cards on macOS 10.12 and newer | OpenCore Legacy Patcher |
| AirPortAtheros40-Tahoe | Atheros Wi-Fi cards on macOS 10.14 and newer | OpenCore Legacy Patcher |
| CatalinaBCM5701Ethernet, MarvelYukonEthernet | Ethernet on macOS 11 and newer, on some models. The 8730G uses the first one | OpenCore Legacy Patcher |

## Add yourself, if you need it

Put the part into `Missing Parts/My Own Parts` with exactly this name, and run the command again.

| Part | Do you need it? | Where to get it |
|---|---|---|
| `AppleBCM5787MEthernet.kext` | **Yes, for Ethernet on 10.4 and 10.5 on the 5920G.** | An old community build of Apple's driver, version 2.1.0d21 from 2008. Search for its name on Hackintosh forums |
| `AppleBCM5787MEthernet-T8.kext` | The same driver, copied and given this second name, for the 10.4 set-ups in the folder `EFI` | |
| `SimpleHDA.kext` | For sound on macOS 26. Without it, pick **Other sound driver** under **Other Setup…** in Install Acer EFI | [laobamac/SimpleHDA](https://github.com/laobamac/SimpleHDA), Releases |
| `SimpleBCM.kext` | Only for some Broadcom Wi-Fi cards on macOS 14 to 26 | [laobamac/SimpleBCM](https://github.com/laobamac/SimpleBCM) |
| `AppleHDADisabler-Leopard.kext` | Only if Apple's own sound driver gets in the way on 10.5 | Hackintosh forums |
| `AppleACPIPlatform-135-Apple1067.kext`, `IOPCIFamily-261-Apple1067.kext` | Only for the "rollback" set-ups of 10.6.8 | Your own copy of Mac OS X 10.6.7 |
| `NVDAResmanTesla.kext`, `NVDANV50HalTesla.kext` | Only for the "Screen driver for GeForce" set-up on 10.14 and 10.15, which nobody has tried yet | Your own copy of macOS 10.13.6 |

Files that you take from a system you own are for your own laptop. Please don't pass them on.

## Left out, with nothing in its place

| Part | Why, and what to do |
|---|---|
| **AirPlay Speaker** for 10.6.8 | It holds a key that belongs to Apple. Its page in the settings pane stays hidden |
| **Root patches** for macOS 11 and newer | They are Apple's and NVIDIA's files. Use [OpenCore Legacy Patcher](https://dortania.github.io/OpenCore-Legacy-Patcher/), as the [Install guide](INSTALL.md) says |
| **NVIDIA Web Driver** for 10.13.6 | It is NVIDIA's. The graphics chips these laptops came with don't need it |
| **Set-ups for our 150 other laptops** | This release is about the two Acers |
| **Rescue EFI, wallpapers, the old picker theme** | Not ours to give |
| **VacuumTube** and **InterWeb** in the Extra Apps list | The list names them, but 1.0 doesn't hold the apps, so they stop with "not in this package". [VacuumTube for old Macs](https://github.com/SlightlySuperior94/VacuumTube/releases/tag/old-macs-2.1.3.23) is a separate download. Every other entry fetches its app from the internet |
| **Acer's BIOS files** | They are Acer's. [BIOS tools](BIOS-TOOLS.md) says which one you need and where it is on Acer's site. The 8730G's tool makes the unlocked BIOS from it on your own computer |
| **5920G_MXM_V3.WPH**, the modded BIOS for other graphics cards in the 5920G | It is by .NetRoller 3D and has no licence. The list of it is in [this VOGONS thread](https://www.vogons.org/viewtopic.php?p=1427929) |
| **BIOS dumps** | They hold serial numbers, and Acer's BIOS |
| **Mac OS X itself** | From Apple, or from your own discs |
| **Serial numbers** | Install Acer EFI makes your own: **Advanced > Serial Numbers > Make New Ones** |
