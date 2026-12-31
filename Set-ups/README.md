# Acer Aspire 8730 / 8730G / 8730ZG (`a8730g`)

Configs made for this laptop from the 5920G trees (build-unified.py). Installed Mac OS X 10.9.5 runs on it since
24 Dec 2026; 10.5 "With this laptop's own drivers" has not been started yet. CATALOG.tsv lists every config.

## Hardware seen (github.com/linuxhw LsPCI / Dmesg, 13 machines)

- Chipset: GM45 / PM45 + ICH9M; host bridge 8086:2a40, subsystem 1025:017e
- Graphics: 1002:9480 RV730/M96 [Mobility Radeon HD 4650/5165] (5), 10de:0649 G96CM [GeForce 9600M GT] (4), 10de:06e9 G98M [GeForce 9300M GS] (3), 10de:0649 G96M [GeForce 9600M GT] (1)
- Audio: ALC888 (6) -> VoodooHDA 10.5 - 10.15, AppleALC 1.9.7 ALC888S layout 29 rebuilt for the 8730G (AppleALC-8730G: speakers 0x14, headphones 0x15, subwoofer 0x16 / 0x17 mirrored on the speaker mixer by verbs) on 11 - 26 (config-applealc.plist: from 10.8)
- Touchpad: Synaptics (13) -> VoodooPS2
- LAN: Broadcom BCM5764M 14e4:1684: Apple's own AppleBCM5701Ethernet (10.6.4 - 10.15: 3.0.5b8 lists 1684), OCLP CatalinaBCM5701Ethernet (11 - 26); on the 8730G our BCM5764M covers 10.5 and 10.6.0 - 10.6.3; path PciRoot(0x0)/Pci(0x1c,0x0)/Pci(0x0,0x0)
- WiFi cards seen (fit a supported one if yours is Intel / Realtek / Ralink):
    - 8086:4232 WiFi Link 5100 (9): no Mac OS X driver
    - 168c:002a AR928X Wireless Network Adapter (PCI-Express) (2): Atheros AR928x: Apple (10.6 - 10.13), OCLP AirPortAtheros40 (10.14 - 26)
    - 8086:4229 PRO/Wireless 4965 AG or AGN [Kedron] Network Conne (1): no Mac OS X driver
    - 8086:08b1 Wireless 7260 (1): no Mac OS X driver
- Card reader / FireWire: 0bda:0158 Realtek USB2.0-CRW (USB, EHCI 2-4)
- DSDT: Intel CANTIGA (13)
- ACPI names (Linux dmesg): video VGA, EC \_SB_.PCI0.LPCB.EC0_, lid LID0, battery BAT0

## Configs

- `EFI/`: `config-mbp51-gpu-noinject.plist`, `config-mbp51-installed-mkext.plist`, `config-mbp51-installer.plist`, `config-mbp51.plist`
- `LEOPARD/`: `config-mbp51-installer.plist`, `config-mbp51.plist`
- `MOUNTAINLION-ELCAPITAN/`: `config-mbp51-gpu-noinject.plist`, `config-mbp51-installer.plist`, `config-mbp51.plist`
- `SIERRA-TAHOE/`: `config-mbp51-oclp-rootpatch.plist`, `config-mbp51.plist`

Graphics: GeForce 9600M GT / 9300M GS. Backlight: ACPIBacklight with SSDT-PNLF-PEG.
install-efi.command detects the laptop and installs its config; by hand, copy the tree's EFI, then the
config over EFI/OC/config.plist. Sources: LAPTOPS/README.md, tools/laptops/hardware.json.
