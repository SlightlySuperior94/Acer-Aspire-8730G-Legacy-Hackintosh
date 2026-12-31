Acer Aspire 8730G BIOS stick. Only for the 8730G (board BB2, BIOS 1.13).

Made on your computer by make_stick.py from the BIOS package you downloaded
from Acer. The three Acer and Phoenix files are not ours to share, so please
share the script and not this folder.

BB2-113U.WPH  unlocked BIOS 1.13 with new defaults, made from Acer's file
BB2-113.WPH   Acer's own BIOS 1.13
              In both, Acer's list of blocks to write is cut to the 20 KB
              that hold the Setup menu (D0000-D4FFF).
PHLASH16.EXE  the DOS flash tool from Acer's 1.13 package
ACERACDC.EXE  Acer's charger and battery check, from the same package
READCHIP.COM  copies the BIOS chip as plain memory, only reads
CHECK.COM     file check, only reads
BACKUP.LOG    appears after BACKUP: what each step did, no serial number
OLD.ROM       appears after BACKUP: your own chip, with your serial number.
              Copy it somewhere safe and keep it private.

What Load Setup Defaults (F9) sets with the new menu, besides Acer's values:
  F12 Boot Menu          Enabled
  Start order            USB hard disk, internal disks, CD/DVD, network
  Network Boot           Disabled
  D2D Recovery           Disabled
  Thermal Control        TM1 and TM2
  Always Enable PEG      Enabled (Acer's own default could cost the picture)
FLASH itself changes no setting. To use these: F2, then F9, Enter, F10, Enter.
If the clock battery runs flat, the BIOS still loads Acer's values by itself.
Then do the same: F2, then F9, Enter, F10, Enter.

The guide: docs/BIOS-TOOLS.md at
https://github.com/SlightlySuperior94/Acer-Aspire-8730G-Legacy-Hackintosh
The stick starts with FreeDOS 1.3 (GPL), https://www.freedos.org
