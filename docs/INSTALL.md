# Install guide

This takes you from the download to an Acer Aspire 8730G that starts Mac OS X or macOS from its own disk. Plan about two hours, most of it waiting.

## 1. What you need

- **The laptop**, with its battery in and the charger connected.
- **A USB stick of 8 GB or more.** 16 GB for macOS 11 and newer. Everything on it will be erased.
- **A Mac, or a Hackintosh that already works,** to make the stick. OS X 10.9 or newer is best, because the missing parts come over a secure connection. An M-series Mac is fine too: use the two apps in the folder `Apple Silicon`.
- **The system you want to install.**

| System | Where it comes from |
|---|---|
| 10.5, 10.6 | Your own install DVD for Intel Macs, or a disk image of it. Apple sold these on disc only |
| 10.7 and newer | USB Installer Maker downloads it from Apple, or takes an installer you already have |

> [!WARNING]
> Copy everything you want to keep off the laptop first. If Windows or Linux is on the same disk, make a full backup of that disk.

## 2. Get the package ready

1. Download `Acer-Legacy-Hackintosh-1.0.zip` from the [Releases page](https://github.com/SlightlySuperior94/Acer-Aspire-5920G-Legacy-Hackintosh/releases/latest) and unpack it. Keep the folder on the Mac's own disk, not on the stick.
2. Double-click **Get The Missing Parts.command**. It downloads about 30 MB, checks every file and puts it in place. At the end it lists what is still missing. That list is normal: [Not included](NOT-INCLUDED.md) says which of those parts matter for you.

If macOS says that the app or command is from an unknown developer: Control-click it, choose **Open**, then **Open** again. On macOS 15 and newer, go to **System Settings > Privacy & Security** and click **Open Anyway**.

## 3. Set up the BIOS

1. Start the laptop and press **F2** at the Acer logo.
2. Under **Main**, turn on **F12 Boot Menu**.
3. If there is a setting called **SATA Mode**, set it to **AHCI**.
   If Windows is installed in IDE mode, it stops starting after this change. Change it back to start Windows.
4. Save with **F10**.

Everything else can stay the way Acer set it. Our laptop has BIOS 1.13. If you want more out of it, see [BIOS tools](BIOS-TOOLS.md).

## 4. Make the stick

1. Open **USB Installer Maker**.
2. **Stick or Card**: choose your stick.
3. **System**: choose the system. **Installer From**: *Full Installer from Apple* downloads it, or choose your DVD or image.
4. **Laptop**: choose **Acer Aspire 8730 / 8730G / 8730ZG**.
5. Click **Make Stick**. It asks before it erases anything.

One stick can hold several systems: choose a system, click **Add**, choose the next one. Snow Leopard to El Capitan can share a stick, and Sierra and later can share a stick. Leopard needs a stick of its own.

## 5. Install

1. Put the stick in, start the laptop, press **F12** and choose the stick.
2. OpenCore's start-up picker appears. Choose the installer. The first start can take several minutes.
3. In the installer, open **Disk Utility** and erase the disk or partition for the new system:

| System | Format | Partition map |
|---|---|---|
| up to 10.12 | Mac OS Extended (Journaled) | GUID |
| 10.13 and newer | APFS on an SSD, Mac OS Extended on a hard disk with 10.13 | GUID |

4. Install the system. The laptop restarts one to four times. Press **F12** and choose the stick each time, then choose the disk you are installing on in the picker.

## 6. Start without the stick

1. Start the new system with the stick once more.
2. Copy the package folder to the laptop and open **Install Acer EFI** there.
3. **Install On**: choose the laptop's own disk. **Laptop**: it should already say **Acer Aspire 8730 / 8730G / 8730ZG**.
4. **Use For**: choose *Installed system*.
5. Click **Advanced** and set **Serial Numbers** to **Make New Ones**. The numbers in the download are placeholders that everybody has. Don't sign in to iCloud, iMessage or the App Store before this step.
6. Leave **Then install the extras** on. They bring the menu bar app, the settings pane and the fixes for sleep, the launch keys and sound.
7. Click **Install**, then restart without the stick.

If an EFI was on that disk already, the app saves it first, in `5920G-EFI-backups` in your home folder.

## 7. After the first start

- Open the **AspireSMC** pane in System Preferences (System Settings on macOS 13 and newer). Everything about the laptop is there.
- To add extra apps and browsers that still work on old systems, open Install Acer EFI and choose **File > Extra Apps & Tools…**.
- Wake the laptop with the power button. The lid and the keyboard don't wake it yet.

## Graphics on macOS 11 and newer

macOS 11 and newer have no driver for this graphics chip. You get a picture without acceleration, which is slow. To get acceleration back:

1. On macOS 26, update to 26.7 or newer first.
2. In **Install Acer EFI**, click **Advanced**, then **Other Setup…**, and pick the one called **Graphics acceleration**. Install it and restart. This lowers macOS's own protection, because the next step changes system files.
3. Get [OpenCore Legacy Patcher](https://dortania.github.io/OpenCore-Legacy-Patcher/) and click **Post-Install Root Patch**.

> [!CAUTION]
> Never use the Patcher's **Build and Install OpenCore** on this laptop. It would replace this EFI with one for a real Mac.

**File > Graphics Acceleration…** in the app says that its patch files are missing, because we can't pass them on. The Patcher does the same job.

Every macOS update takes the patches away again. Run the Patcher once more after each one. We have not tried this on the laptop itself.

## Updating this package

Download the new version, run **Get The Missing Parts.command** in it, open **Install Acer EFI** from the new folder, set **Serial Numbers** to **Keep the Ones on This Disk** and click **Install**.
