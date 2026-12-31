# Credits and licences

What this project wrote itself is under the BSD 3-Clause licence in [LICENSE](LICENSE). Everything below belongs to its makers and keeps their licence. The texts are in [LICENSES](LICENSES), and in the folder of the same name in the download.

**Source code of the GPL drivers.** The links go to the makers' sources. For the drivers that we changed, the changed source or our patch is in the 5920G repository, at the place in the last column.

## Starting the laptop

| Part | By | Licence |
|---|---|---|
| [OpenCore 1.0.8](https://github.com/acidanthera/OpenCorePkg) with OpenDuet, OpenHfsPlus, Ext4Dxe, AudioDxe, the emulated NVRAM scripts and its tools | acidanthera | BSD 3-Clause |
| SD card drivers for the start-up picker | [EDK II](https://github.com/tianocore/edk2) | BSD 2-Clause plus patent grant |
| btrfs driver | [rEFInd](https://sourceforge.net/projects/refind/) by Roderick W. Smith and others | GPL |

## Drivers

| Part | By | Licence | Changed by us |
|---|---|---|---|
| [Lilu](https://github.com/acidanthera/Lilu), [VirtualSMC](https://github.com/acidanthera/VirtualSMC) with SMCProcessor and SMCBatteryManager, [RestrictEvents](https://github.com/acidanthera/RestrictEvents), CSLVFixup | vit9696, usrsse2, acidanthera | BSD 3-Clause | |
| [AppleALC](https://github.com/acidanthera/AppleALC) 1.9.7 | vit9696, acidanthera | BSD 3-Clause | Sound layouts for both laptops: `Source/Drivers/Patches` |
| [CryptexFixup](https://github.com/acidanthera/CryptexFixup), [FeatureUnlock](https://github.com/acidanthera/FeatureUnlock), [RSRHelper](https://github.com/khronokernel/RSRHelper) | Mykola Grymalyuk | BSD 3-Clause | |
| [ECEnabler](https://github.com/1Revenger1/ECEnabler) | 1Revenger1 | BSD 3-Clause | |
| [AMFIPass, ASPP-Override, Bluetooth-Spoof](https://github.com/dortania/OpenCore-Legacy-Patcher) | Dhinak G, Dortania | OpenCore Legacy Patcher licence | |
| [VoodooPS2](https://github.com/acidanthera/VoodooPS2) 2.3.7 and 2.3.8, [RehabMan's 1.9.2](https://github.com/RehabMan/OS-X-Voodoo-PS2-Controller) and the older 1.1.0 | mackerintel, Slice, David Elliott, RehabMan, acidanthera and others | APSL 2.0, GPL-2.0 | `Source/Drivers/VoodooPS2` |
| [VoodooInput](https://github.com/acidanthera/VoodooInput) | Kishor Prins, acidanthera | GPL-2.0 | |
| [VoodooHDA](https://github.com/CloverHackyColor/VoodooHDA) 2.9.0, 3.2.0 and 3.7.1, and its settings pane | The FreeBSD sound team, Slice, enigma131, chris1111 and others | BSD 2-Clause | Settings for both laptops, and the volume fix in our [fork](https://github.com/SlightlySuperior94/VoodooHDA) |
| [IOAudioHDA](https://github.com/chris1111) 2.0.1 | chris1111 | GPL-3.0, APSL 2.0 | |
| BCM5722D | Adlan Razalan, chris1111, long1eu | GPL-3.0 | `Source/Drivers/BCM5722D`, and for the 8730G `Source/Drivers/BCM5764M` in its own repository |
| [RealtekRTL8111](https://github.com/Mieze/RTL8111_driver_for_OS_X) | Laura Müller (Mieze) | GPL-2.0 | |
| VoodooSDHC and IOSDHCIBlockDevice | mercurysquad, Slice and others | GPL-2.0 | `Source/Drivers/Patches/patch_voodoosdhc_*.py` |
| FakeSMC 2.5 and 3.1, ACPIMonitor, IntelThermal, NVClockX | netkas, Slice, mozodojo, usrsse2 | GPL-2.0 | |
| [ACPIBacklight](https://github.com/RehabMan/OS-X-ACPI-Backlight) | hotKoffy, RehabMan | APSL 2.0 | The Tiger and Leopard versions: `Source/Drivers/ACPIBacklight` |
| ATAPortInjector and other property-only drivers | The Chameleon and Voodoo projects, and us | | No program in them |

## Wi-Fi and Bluetooth

| Part | By | Licence |
|---|---|---|
| [itlwm and AirportItlwm](https://github.com/OpenIntelWireless/itlwm) | zxystd, OpenIntelWireless | GPL-2.0 |
| AirportItlwm for macOS 26 | [laobamac](https://github.com/laobamac/itlwm) | GPL-2.0 |
| [IntelBluetoothFirmware](https://github.com/OpenIntelWireless/IntelBluetoothFirmware) and IntelBTPatcher | zxystd, OpenIntelWireless | GPL-3.0 |
| [BrcmPatchRAM and BlueToolFixup](https://github.com/acidanthera/BrcmPatchRAM) | RehabMan, headkaze, acidanthera | GPL-2.0 |
| [AirportBrcmFixup](https://github.com/acidanthera/AirportBrcmFixup) | lvs1974 | BSD 3-Clause |
| Firmware for Intel's cards | Intel | Intel's own terms, in `LICENSES` |

## Tools inside the apps

| Part | By | Licence |
|---|---|---|
| [curl](https://curl.se) with [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) | Daniel Stenberg and others, the Mbed TLS project | curl licence, Apache 2.0 |
| Root certificates | Mozilla, by way of curl.se | MPL 2.0 |
| xzdec | [XZ Utils](https://tukaani.org/xz/), Lasse Collin | Public domain |
| TV Tuner's driver | The Linux DVB developers | GPL-2.0, the source is inside the app |
| TV Tuner's firmware | DiBcom | Free to pass on, its text is inside the app |

This product includes software developed by Dortania and OpenCore Legacy Patcher contributors.

## Got from their makers by the fetch command

Fifteen drivers from [OpenCore Legacy Patcher](https://github.com/dortania/OpenCore-Legacy-Patcher), and the picker's pictures, sounds and three disk drivers from [OcBinaryData](https://github.com/acidanthera/OcBinaryData). They are not in the download and not in this repository.

## Named in the BIOS guides, not included

[FreeDOS](https://www.freedos.org) starts the 8730G's BIOS stick. .NetRoller 3D made the 5920G's BIOS for other graphics cards. [NASM](https://www.nasm.us) builds the two small DOS programs.

## Thanks

We learned a great deal from [Dortania's guides](https://dortania.github.io), from the people who kept OS X going on Santa Rosa laptops in the forums of InsanelyMac and tonymacx86, from [linux-hardware.org](https://linux-hardware.org), and from the Linux drivers for the same chips.

Is something of yours here without the right credit, or would you rather not have it here? Open an issue and it will be put right.
