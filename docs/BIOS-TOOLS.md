# BIOS tools for the Aspire 8730G

What we made for this laptop's BIOS, how to use it and how it works. The tools are in the folder [BIOS-tools](../BIOS-tools). You don't need any of them to run Mac OS X. The settings in the [Install guide](INSTALL.md) are enough for that.

| Tool | What it is for | Does it write to the BIOS chip? | Tried on a real 8730G? |
|---|---|---|---|
| [BIOS settings in the picker](#bios-settings-in-the-picker) | Sets the best settings for macOS, or shows Acer's hidden Intel tab | No, only the saved settings | No, only in an emulator |
| [Unlocked BIOS](#the-unlocked-bios) | Shows the hidden menus for good and brings better defaults | **Yes, 20 KB of 2 MB** | Yes, since 24 December 2026 |
| [Look inside a BIOS](#look-inside-a-bios) | Takes a BIOS file apart and lists every menu and setting | No, it only reads a file | Not needed |
| [Hardware dump](#hardware-dump) | Saves everything about the laptop to a stick, the BIOS chip too | No, it only reads | Yes |

**Flashing a BIOS can break a laptop for good**, for example when the power goes at the wrong moment. Only do it if you accept that risk. You do everything on this page at your own risk.

## BIOS settings in the picker

This is the safe way in. It doesn't flash anything. It has only run in an emulator so far, so check the result in the BIOS afterwards.

1. Start OpenCore from your stick or disk, and choose **BIOS settings** in the picker. It is there in the 8730G's set-ups for 10.6 and newer.
2. It shows six settings with what they are now and what is best. Press a number:
   - **1** uses the best settings. It first saves the ones you have to `BIOS-SETTINGS/before.txt` on the EFI partition.
   - **2** shows or hides the Intel tab, and nothing else. Press it again to undo it.
   - **3** puts back the settings from `before.txt`.
3. Restart and press **F2** to look.

| Setting | Best for macOS | Why |
|---|---|---|
| Intel tab | shown | Lets you reach Acer's hidden settings |
| F12 boot menu | on | You need it to pick a USB stick |
| Network boot | off | The laptop starts a little sooner |
| D2D recovery | off | Alt+F10 can't start Acer's Windows recovery by accident |
| HPET timer | on | OS X needs it |
| Virtualization | on | For virtual machines |

**How it works.** The BIOS keeps these settings in the small battery-backed memory of the clock chip, with checksums over them. The hidden tab is one bit in there: byte 20h, bit 3. The tool changes that memory the way the BIOS's own Setup does, works out both checksums (2Eh/2Fh and 3Ah/3Bh) and reads every byte back. It stops before it does anything if the laptop isn't an Aspire 8730 with BIOS 1.13, or if the checksums don't match. It can only write bytes 20h, 37h, B8h, E1h and the checksums.

**Undo it without the tool.** Press F2, open **Main** and set Network Boot and D2D Recovery to Enabled. A visible Intel tab does no harm.

Source: [picker-tool](../BIOS-tools/picker-tool).

## The unlocked BIOS

### What you get

- The hidden **Intel** tab always shows in Setup. It holds the processor, chipset, PCI Express, USB, SATA and ACPI menus that Acer kept to itself.
- A new **Advanced** menu at the bottom of that tab: second processor core, QuickBoot, installed system, keyboard repeat and Num Lock, hotkey beep, dimming, power-on display and screen expansion.
- **Load Setup Defaults** (F9) sets better values: F12 menu on, USB first, Network Boot and D2D Recovery off, processor heat protection on, and the graphics port kept on. Acer's own defaults turn that port off, which could cost you the picture.

There is no list of allowed Wi-Fi or graphics cards in this BIOS, so there was nothing to unlock there.

### Is it for your laptop?

Only for the **Aspire 8730G with BIOS 1.13** (board BB2). It was flashed on one laptop. The stick compares your chip with Acer's 1.13 and stops if it is anything else. If you have an older version, install Acer's 1.13 first, with Acer's own instructions.

### What you need

- **Acer's BIOS 1.13 package** for the Aspire 8730, 8730G and 8730ZG, from [Acer's support site](https://www.acer.com/ee-en/support/product-support/Aspire_8730/answers). Look under Drivers and Manuals, then BIOS. We can't pass on Acer's files, so the script takes what it needs out of your own download.
- **FreeDOS 1.3 LiteUSB**: [FD13-LiteUSB.zip](https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/distributions/1.3/official/), 16 MB.
- An empty USB stick. Everything on it gets erased.
- A computer with [Python](https://www.python.org/downloads/) 3.6 or newer: Mac, Windows or Linux.
- The charger, and a battery that is over 30 percent and works.

### Make the stick

1. Download this repository (green **Code** button, **Download ZIP**) and unpack it.
2. Open Terminal, or the command prompt on Windows. Type `python3 ` (on Windows `python `), drag `make_stick.py` from the folder `BIOS-tools` into the window, type a space, drag Acer's package in, and press Enter:

   ```
   python3 BIOS-tools/make_stick.py BIOS_Acer_1.13.zip
   ```

   It makes the folder **8730G BIOS stick** next to the script. It stops if Acer's files aren't the right version, or if the result isn't byte for byte the file that runs on our laptop.
3. Unpack the FreeDOS download and write `FD13LITE.img` to the stick, for example with [balenaEtcher](https://etcher.balena.io).
4. Take the stick out and put it in again. Copy everything **inside** the folder "8730G BIOS stick" onto it, and replace the two files that are already there (FDAUTO.BAT and FDCONFIG.SYS).

### Use it

1. Plug in the charger and leave the battery in.
2. Plug in the stick, press **F12** at the Acer logo and pick it. If F12 does nothing, turn on **F12 Boot Menu** in the Main tab of Setup (F2).
3. Type `BACKUP` and press Enter. It copies your BIOS chip to the stick as `OLD.ROM` and compares it with Acer's 1.13. This only reads.
4. **Copy `OLD.ROM` to another computer** and keep it. If the laptop ever stops starting, this file is the way back. It holds your serial number, so keep it to yourself.
5. Start from the stick again, type `FLASH` and press Enter. Read the text, then press a key to go on, or Ctrl-C to stop.
6. Don't touch anything until the laptop restarts by itself. That should take less than a minute.
7. Take the stick out, press **F2** and look for the Intel tab.
8. To load the new defaults: **F9**, Enter, **F10**, Enter. Flashing alone changes no setting.

`FLASH` refuses to run without a backup, with a damaged file, with another BIOS version, without the charger, or with the battery at 30 percent or less.

Use the stick's own commands, and don't try `phlash16` with other options. Its `/CS` option sounds like a check, but it flashes.

### Undo it

Start from the stick and type `UNDO`. That puts Acer's own Setup menus back, and the chip holds plain BIOS 1.13 again. We tested this in an emulator, where the chip came out byte for byte as before. It hasn't been needed on the real laptop.

After that, don't use F9 without looking: Acer's defaults turn off **Always Enable PEG** and the F12 menu, and put the internal disk first.

### If something goes wrong

- **A red box appears, or it stands still.** Take a photo before you press a key, and leave the laptop on. The box says what failed. A wrong chip stops it before anything is erased. After a failed write the laptop is still running, so you can type `FLASH` or `UNDO` again.
- **It starts, but something is off.** Use `UNDO`.
- **A hidden setting stops it from starting.** Take out the charger, the battery and the small clock battery for a few minutes. By the BIOS code that brings every setting back to Acer's value, but only if the BIOS still gets far enough to notice. We haven't tried it.
- **It is dead after a flash.** A 3.3 V SPI programmer with an 8-pin clip can write your `OLD.ROM` back to the chip. Take out the charger and the battery first. If you don't have one, a laptop repair shop can do it. The flash never erases the BIOS's own emergency start-up part, but we have no proven way to start from it.
- **The clock battery ran flat.** The BIOS loads Acer's values by itself. Press F2, F9, Enter, F10, Enter.

### How it works

The BIOS is a Phoenix TrustedCore. Its Setup menus are one packed record in the chip, called `_T00`, at 0D0EF4. [`setup_unlock.py`](../BIOS-tools/setup_unlock.py) does this:

1. It unpacks the record. Phoenix uses the old lh5 method, so [`lh5.py`](../BIOS-tools/lh5.py) reads it.
2. It changes four things in it. The routine that answered "hide the Intel tab" now answers "show it". A blank line at the end of that tab becomes the way into the Advanced menu. The name of that menu is set. And Acer's forgotten Advanced list keeps only the options whose code is still in the BIOS.
3. It adds a 30-byte routine in the place of an option that no menu shows. It runs right after Acer's defaults are loaded and sets ten values through the BIOS's own "set option" routine.
4. It packs the record again with our own packer, [`lh5enc.py`](../BIOS-tools/lh5enc.py), which gets it into Acer's space. It fills the bytes that are left so that three checksums of the whole image stay exactly what they were.

Nothing else in the 2 MB changes. Acer's flash tool normally rewrites almost the whole chip, the keyboard controller's program and the start-up part too. `make_stick.py` cuts the tool's list of blocks down to the 20 KB from D0000 to D4FFF, which hold the menus. So the start-up part stays as it is, whatever happens.

The two small DOS programs are ours. `READCHIP` reads the chip as plain memory, twice, and compares both. `CHECK` compares the files and your copy. It leaves out the areas that are different on every laptop: the serial number and the saved settings.

### What was checked

| Check | Result |
|---|---|
| What differs from Acer's file | One packed record and the flash tool's list. All checksums match |
| The BIOS's own unpacker | Accepts the new record |
| Acer's flash tool on a simulated chip | Writes only the 20 KB, keeps the serial number, and going back restores the chip byte for byte |
| The BIOS's own Setup code | Shows both menus and stores every value |
| Failures, simulated | A wrong chip stops it before it erases. A failed write is found when it reads the chip back |
| The stick from this repository | Starts in a virtual PC, and its stops work: no backup, wrong BIOS, no charger |
| A real 8730G | Runs it since 24 December 2026, with the new defaults loaded |

The simulations used a private copy of a real chip, so they aren't in this repository.

## The settings in the Intel tab

Most of them already have their best value for macOS. The ones marked **Danger** are used before the screen comes on. A wrong value there can leave the laptop dead until the chip is written with a programmer. "Now" is what our laptop has with the unlocked BIOS's defaults.

| Setting | What it does | Now | Best for macOS | Risk |
|---|---|---|---|---|
| Legacy OS Boot | The normal start-up. Off adds no EFI start, and skips F12 | Enabled | Enabled | **Danger** |
| Thermal Control Circuit | The processor slows itself when it gets too hot. Intel requires it, Acer left it off | TM1 and TM2 | TM1 and TM2 | Safe |
| PROCHOT# Enable | Lets other parts of the board slow the processor | Disabled | Disabled | Safe, can make it slow |
| SpeedStep, CX States, Enhanced C-states, Deep C4, Hard C4, C6 | Lower speed and voltage when idle | Enabled | Enabled | Safe |
| T States | An old way to slow the processor that saves no power | Disabled | Disabled | Safe |
| No Execute, Virtualization Technology | Memory protection, virtual machines | Enabled | Enabled | Safe |
| TXT, VTD | Security and device virtualisation, no use here | Disabled | Disabled | **Danger** |
| Dynamic FSB | Halves the bus speed when idle | Enabled | Enabled | **Danger** |
| Option For System Memory Frequency | Enabled holds the memory at 667 | Disabled | Disabled | **Danger** |
| PCI Express Size | Address space for PCI Express | 256 MB | 256 MB | **Danger** |
| DMI Link ASPM Control, with L0s and L1 | Lets the link between the two chipset chips sleep | Disabled | Disabled | **Danger** |
| Stop Grant | How the processor enters sleep states | Auto | Auto | **Danger** |
| Always Enable PEG | Keeps the graphics card's port on | Enabled | Enabled | **Danger: no picture** |
| Force X1 | Cuts the graphics card to one lane | Disabled | Disabled | Slow graphics |
| PEG Port ASPM Support | The graphics card's link sleeps when idle | Auto | Auto | Safe |
| Extended Synch, MDA Support | A lab test mode, and screen cards from the 1980s | Disabled | Disabled | Leave alone |
| Everything in Video (Intel IGD) | Intel's own graphics, which this chipset doesn't have | Any | Leave | No effect |
| PCI Express Port #1 | Wired Ethernet. Off takes all the other ports with it | Enabled | Enabled | **Danger** |
| PCI Express Port #2 | Wi-Fi | Enabled | Enabled | Wi-Fi gone |
| PCI Express Port #3 | Nothing answers there | Auto | Auto | Safe |
| PCI Express Ports #4 and #6 | Off in Acer's design | Disabled | Disabled | No gain |
| PCI Express Port #5 | Most likely the ExpressCard slot | Enabled | Enabled | Slot dead |
| Aspm lines of ports #1 and #2 | Ethernet and Wi-Fi links sleep when idle | Enabled | Enabled | Safe |
| Aspm of port #5 | The same for a card in the slot | Disabled | Disabled | Some cards drop out |
| USB Dev #29, #26 and USB 2.0 | How many USB controllers are on | All on | All on | Ports go dead |
| Legacy USB Support | USB keyboards and sticks before the system starts | Enabled | Enabled | No USB start |
| SATA Mode | How the disks talk to the system | AHCI | AHCI | macOS may not start |
| DFOROM (Robson) | Start-up code for an Intel Turbo Memory card. None is fitted | Enabled | Either | No effect |
| Azalia Modem PME Enable | Lets the sound and modem chip wake the laptop | Enabled | Disabled only if it wakes by itself | Safe |
| On-board LAN | Intel's own Ethernet, not fitted | Disabled | Disabled | Leave alone |
| PCI Clock Run, Pop Up and Pop Down Mode | Save power when idle | Enabled | Enabled | Safe |
| HPET Support and address | The timer that OS X relies on | Enabled, FED00000 | Same | macOS may not start |
| Video Repost | No code in this BIOS seems to read it | Linux | Leave | No effect |
| Core Multi-Processing (Advanced) | The second processor core | Enabled | Enabled | Half the speed |
| QuickBoot, Installed O/S (Advanced) | A shorter self-test, and who sets up the cards | Enabled, WinXP | Leave | Safe |
| Hotkey Beep, LCD Auto Dim, Power on Display, Screen Expansion (Advanced) | Beep, dimming, which screen starts, stretched text | On, Off, Auto, On | Your taste | Safe |

This comes from the code of BIOS 1.13, a dump of our laptop, and Intel's datasheets. Most values other than "Now" were never tried on the laptop.

## Look inside a BIOS

Two small scripts for Phoenix TrustedCore BIOSes. They were tried with the 8730G and the 5920G and may work with other laptops of that time. They only read the file you give them.

```
python3 BIOS-tools/phoenix_extract.py BB2-113.WPH inside
python3 BIOS-tools/phoenix_menu.py inside
```

The first one takes the BIOS apart into its modules and unpacks them: `_T00` is the Setup menu, `_S00` its texts, `_A..` the ACPI tables, `_R..` the start-up code of the graphics and network cards. It works with a .WPH or .ROM file, or with a copy of your own chip.

The second one prints all Setup menus as a tree, hidden entries too, with the choices and the number the BIOS keeps each option under. That an option is in the list doesn't mean that this board has the part, or that it is safe to change.

## Hardware dump

**Hardware dump** in the picker (press **Space** if you don't see it) saves the BIOS chip, its settings memory, the ACPI tables, PCI devices, sound chip and more to `LAPTOP-DUMP` on the EFI partition. It only reads. On this laptop it takes a few minutes, because the keyboard controller answers slowly.

How to use it, what is in each file and the source are in the [5920G's guide](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/blob/main/docs/BIOS-TOOLS.md#hardware-dump).

## Keep these files to yourself

`OLD.ROM`, `bios-chip.bin`, `flash-spi.bin` and the files that `phoenix_extract.py` makes from them are copies of your own chip. They hold your serial number and network address, and sometimes a Windows key. Please don't put them in a bug report or on a website.

## Not included, and where to get it

| Part | Why | Where |
|---|---|---|
| Acer's BIOS 1.13, and an image that is ready to flash | They are Acer's and Phoenix's | [Acer's support site](https://www.acer.com/ee-en/support/product-support/Aspire_8730/answers), then `make_stick.py` |
| PHLASH16.EXE, ACERACDC.EXE | The same. They are in Acer's package | The script takes them from there |
| FreeDOS 1.3 | Free software, better straight from its makers | [freedos.org](https://www.freedos.org) |
| OpenCore inside the BIOS chip | An experiment that only ran in an emulator. It would replace the network start code, and its way back isn't proven | Not released |
