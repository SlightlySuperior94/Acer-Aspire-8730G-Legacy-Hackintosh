# Troubleshooting

## Starting

**F12 does nothing.** Press F2 at the Acer logo and turn on **F12 Boot Menu** under **Main**.

**The stick is not in the F12 list.** Try another USB port, and a USB 2 stick if you have one. Make sure that the stick was finished: USB Installer Maker says "Stick ready" at the end.

**The laptop starts the old system, or shows a blinking line.** The EFI is not on this disk yet, or the BIOS starts another disk. Start from the stick, then use Install Acer EFI on the laptop's own disk.

**The keyboard doesn't work in the start-up picker.** Plug in a USB keyboard. Then make the stick or install the EFI again with another keyboard setting: it is under **Advanced**.

**The picker shows plain text.** The pictures are missing. Run `Get The Missing Parts.command`, then install the EFI again.

**It stops while starting.** In the picker, hold the Windows key and **V** while you press Return: you then see text instead of the Apple logo. Take a photo of the last lines. On 10.4 to 10.9 you can also press the space bar in the picker and choose **No caches this time**. Then try one of the set-ups under **Advanced > Other Setup…** in Install Acer EFI. For each problem there is one, with a sentence on when to use it.

**A recovery stick seems stuck at the start.** Run `Get The Missing Parts.command` and make the stick again. OpenCore's own disk driver is very slow with recovery images, and the command gets a fast one.

**Lion waits for ever.** Make the serial numbers new in Install Acer EFI: **Advanced > Serial Numbers > Make New Ones**.

## When it runs

**No Ethernet on macOS 11 or newer.** This needs a part that `Get The Missing Parts.command` gets.

**No Wi-Fi.** Look up your card. Broadcom cards of this age work up to macOS 11.
The Intel 5100 works only from 10.13, and not on 15.0 to 15.3 and 26.0 to 26.3.

**No sound on macOS 26.** Add SimpleHDA, or pick **Other sound driver** under **Other Setup…**.

**The laptop wakes up by itself or doesn't wake.**
Use the power button. The lid and the keyboard don't wake it yet.
On newer systems, run `Extras/setup-sleep.command`.

**The apps don't open on macOS 15 or newer.** Go to **System Settings > Privacy & Security** and click **Open Anyway**.

**Something got worse after an update of this package.** Install Acer EFI saved the old EFI first, in `5920G-EFI-backups` in your home folder.

## Getting help

Open an [issue](../../../issues). Say which system, processor, graphics chip and Wi-Fi card you have, what you did, and what happened.

**Collect Logs** (in the `Extras` folder, and in the pane) makes one zip that helps most. Look through it before you put it on the internet. It leaves out serial numbers and network names and writes user1, user2 for the accounts on your Mac, but please still check. A download from before the [renewal on 1 January 2027](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/blob/main/CHANGELOG.md) still writes the account names, so [download it again](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/releases/latest).
