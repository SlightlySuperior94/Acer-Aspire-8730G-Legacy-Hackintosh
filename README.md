<p align="center"><img src="images/laptop-8730g.png" width="420" alt="Drawing of an Acer Aspire 8730G"></p>

<h1 align="center">Acer Aspire 8730G Legacy Hackintosh</h1>

<p align="center">
Mac OS X on the 18.4" Acer Aspire 8730G from 2008, with OpenCore, our own drivers and a set of apps that do the hard parts.
</p>

<p align="center">
<a href="https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/releases/latest"><b>Download</b></a> ·
<a href="docs/INSTALL.md">Install guide</a> ·
<a href="docs/BIOS-TOOLS.md">BIOS tools</a> ·
<a href="docs/NOT-INCLUDED.md">Not included</a> ·
<a href="docs/TROUBLESHOOTING.md">Troubleshooting</a> ·
<a href="CREDITS.md">Credits</a>
</p>

<p align="center">
<img alt="OpenCore 1.0.8" src="https://img.shields.io/badge/OpenCore-1.0.8-1f6feb">
<img alt="Runs on the laptop with 10.9.5 and 10.11.6" src="https://img.shields.io/badge/runs%20on%20the%20laptop-10.9.5%20and%2010.11.6-2ea043">
<img alt="Set-ups for 10.5 to 26" src="https://img.shields.io/badge/set--ups%20for-10.5%20to%2026-1b7f79">
</p>

---

This laptop runs **10.9.5 Mavericks** in daily use with this package, and **10.11.6 El Capitan** has run on it too. The set-ups for 10.5 to macOS 26 are in the same download. The other systems start in a virtual machine, and we have no report of them on this laptop yet.

You get the EFI, an app that makes installer sticks, an app that puts the EFI on a disk, a menu bar app, a settings pane, and the sources of what we wrote for this laptop. The code that both laptops share is in the sister project, [Acer-Aspire-5920G-Legacy-Hackintosh](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh). Both have the same download.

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
| <img src="images/pane.png" width="40"> **AspireSMC settings pane** | Fan, battery, keyboard and trackpad, sound, displays and Wi-Fi in one place |
| <img src="images/legacy-software-update.png" width="40"> **Legacy Software Update** | Apple's update catalogue for old systems as a simple list |
| <img src="images/collect-logs.png" width="40"> **Collect Logs** | One zip with everything needed to find a fault. Look through it before you share it |
| **[BIOS tools](docs/BIOS-TOOLS.md)** | Set Acer's hidden BIOS settings, unlock the hidden menus for good, and look inside a BIOS |
| **EFI** | OpenCore 1.0.8 with OpenDuet for this laptop's BIOS |

## The laptop

| Part | What is in it |
|---|---|
| Processor | Intel Core 2 Duo P8600 |
| Chipset | Intel GM45 / PM45 with ICH9M |
| Graphics | NVIDIA GeForce 9600M GT |
| Screen | 18.4", 1920 × 1080 |
| Sound | Realtek ALC888S, with the subwoofer |
| Ethernet | Broadcom BCM5764M |
| Wi-Fi | Intel WiFi Link 5100 as it came, or a Broadcom card swapped in. See below |
| Bluetooth | Broadcom BCM2045 |
| Card reader | Realtek, on USB |
| TV tuner | On USB |
| BIOS | 1.13, old-style, no UEFI. OpenDuet takes care of that |

It starts as a `MacBookPro5,1`. There are also set-ups for the 9300M GS and for the Mobility Radeon HD 4650. Those come from other people's hardware reports, and nobody has tried them yet.

## What works

"Works" means that we saw it on the laptop itself, in its logs or in daily use. Mavericks has by far the most hours.

| Works | On | |
|---|---|---|
| ✅ Graphics | 10.9.5, 10.11.6 | Full HD on the built-in screen. Brightness was seen on 10.9.5 |
| ✅ Sound | 10.9.5 | Speakers |
| ✅ Ethernet | 10.9.5 | |
| ✅ Wi-Fi | 10.9.5, 10.11.6 | With a Broadcom card. The Wi-Fi key and its light work on 10.9.5 |
| ✅ Bluetooth | 10.9.5, 10.11.6 | On 10.11.6 we only saw its driver start |
| ✅ Trackpad and keyboard | 10.9.5 | |
| ✅ Battery, fan and temperatures | 10.9.5, 10.11.6 | |
| ✅ Sleep and wake | 10.9.5, 10.11.6 | Wake it with the power button. On 10.11.6 it was seen once |
| ✅ Hibernation | 10.9.5 | |
| ✅ YouTube with VacuumTube | 10.9.5, 10.11.6 | It plays real video. It is [a separate download](https://github.com/SlightlySuperior94/VacuumTube/releases/tag/old-macs-2.1.3.23), and not in this one yet |
| ✅ TV tuner and fingerprint reader | 10.9.5 | Seen on USB. There is no app for the fingerprint reader |

| In progress | |
|---|---|
| 🟡 Waking with the lid or a key | Only the power button wakes it for now. The cause is found, the fix is being made |
| 🟡 10.5 to 10.8, 10.10, and 10.12 to 26 | They start in a virtual machine with these set-ups. We have no report of them on this laptop yet |
| 🟡 10.5 Leopard | The normal set-up has no temperature driver, trackpad gestures or brightness. A second one, "With this laptop's own drivers", has them, and we have no report of it yet |
| 🟡 Network copies | One long copy over the network stopped halfway. Not explained yet |

| Limits | |
|---|---|
| ❌ 10.4 Tiger | No set-up was made for this laptop |
| ❌ 3D graphics on 10.14 and newer | NVIDIA's drivers for this chip end with 10.13. On 11 and newer, [OpenCore Legacy Patcher](https://dortania.github.io/OpenCore-Legacy-Patcher/) can put them back with root patches, on 26 only from 26.7. There is no way on 10.14 and 10.15 |
| ❌ Bluetooth on macOS 14.1 and newer | Needs root patches |

The built-in camera of our own 8730G was already dead, so we can't say anything about it.

### Wi-Fi

| Card | Works from | |
|---|---|---|
| Broadcom, such as BCM4321 or BCM4322 | 10.5 to 11 | Needs root patches on macOS 12 and newer |
| Intel WiFi Link 5100, as it came | 10.13, 10.14, 10.15, 11 to 14, 15.4 and newer, 26.4 and newer | No driver before 10.13, on 15.0 to 15.3 and on 26.0 to 26.3. Not tried on the laptop |

## Quick start

1. [Download](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/releases/latest) `Acer-Legacy-Hackintosh-1.0.zip` and unpack it on any Mac, or on a Hackintosh that already works.
2. Double-click **Get The Missing Parts.command**. Do this on OS X 10.9 or newer.
3. Open **USB Installer Maker**, choose the stick, the system and *Acer Aspire 8730G*, and click **Make Stick**.
4. Start the laptop, press **F12** and choose the stick. Install the system.
5. Start the installed system with the stick once more, open **Install Acer EFI**, choose the laptop's own disk, set **Serial Numbers** to **Make New Ones** (under **Advanced**) and click **Install**. The extras go in at the same time.

Every step in detail: **[Install guide](docs/INSTALL.md)**.

## Not included, and where to get it

Some parts belong to Apple or have no licence that lets us pass them on. The set-ups that use one have that entry switched off until the part is there.

| Part | What is missing without it | Where to get it |
|---|---|---|
| Drivers from OpenCore Legacy Patcher | Several things on macOS 10.13 and newer, Ethernet on 11 and newer among them | `Get The Missing Parts.command` gets them |
| A fast driver for Mac OS Extended disks | Recovery sticks take so long that they seem stuck | `Get The Missing Parts.command` gets it |
| The start-up picker's pictures and sound | You see a plain text menu | `Get The Missing Parts.command` gets them |
| SimpleHDA | Sound on **macOS 26**. Or choose "Other sound driver", which is included | [From its maker](https://github.com/laobamac/SimpleHDA) |
| AirPlay Speaker | Playing sound from an iPhone to this laptop on 10.6.8 | Nowhere: it has a key in it that belongs to Apple |
| Root patches | 3D graphics on macOS 11 and newer | [OpenCore Legacy Patcher](https://dortania.github.io/OpenCore-Legacy-Patcher/) |

The full list, with the exact file names and places: **[Not included](docs/NOT-INCLUDED.md)**.

## In this repository

| Folder | |
|---|---|
| [`Source/Drivers`](Source/Drivers) | SMC8730G (fan, temperatures, battery, radios, keys), BCM5764M (Ethernet on 10.5 to 10.6.3) and the sound layout |
| [`Source/ACPI`](Source/ACPI) | The ACPI tables for this laptop |
| [`Set-ups`](Set-ups) | The OpenCore configs, to read without the download |
| [`docs`](docs) | The guides |

The apps, the installer and everything both laptops use are in the [5920G repository](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh). The finished drivers and apps are in the download on the [Releases page](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/releases).

## Help and contributions

Open an [issue](../../issues) and say which system, which graphics chip and which Wi-Fi card you have, and what you changed. A zip from **Collect Logs** helps most, but look through it first. It leaves out serial numbers and network names and writes user1, user2 for the accounts on your Mac, but please still check.

The most useful reports right now: any system other than 10.9.5, and an 8730G with the 9300M GS or the Radeon.

## Credits and licence

This stands on the work of many others: [acidanthera](https://github.com/acidanthera), [Dortania](https://dortania.github.io), RehabMan, Slice, the VoodooHDA and VoodooPS2 authors, Adlan Razalan, chris1111, [laobamac](https://github.com/laobamac), [OpenIntelWireless](https://github.com/OpenIntelWireless) and more. The full list with every licence is in **[CREDITS.md](CREDITS.md)**.

What we wrote ourselves is under the [BSD 3-Clause licence](LICENSE). Every other part keeps its own.

This project has nothing to do with Apple, Acer or NVIDIA. Mac OS X, macOS, AirPlay and the other names belong to their owners.
