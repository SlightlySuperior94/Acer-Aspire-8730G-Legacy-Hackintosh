# BIOS settings, the picker tool

The source of `BIOSSettings-8730G.efi`, the **BIOS settings** entry in the OpenCore picker of the 8730G set-ups. The [guide](../../docs/BIOS-TOOLS.md) says what it does and how to use it.

`sh build.sh` builds it with `clang` and `lld`, and gives exactly the file that is in the download. `tokens.h` holds the place of each setting in BIOS 1.13. Don't use it with another BIOS version or another laptop.
