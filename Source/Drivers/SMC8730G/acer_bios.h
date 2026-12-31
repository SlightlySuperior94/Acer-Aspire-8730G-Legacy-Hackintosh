/*
 * acer_bios.h - the Acer Aspire 5920G BIOS setup items SMC5920G may read and change (on request). Shared by the
 * kext (which only accepts these, and only the ones marked writable) and the preference pane.
 *
 * Where they live (Phoenix TrustedCore v1.3813, MXM V3 setup; decoded from the token table and checked against nine
 * LaptopDump CMOS dumps of 25 Nov 2026, notes/5920G-bios-setting-dumps-cmos-map-2026-11-26.md):
 *   bank 0 = RTC CMOS (ports 70/71), the setup token's byte as is; bank 1 = the ICH8 upper bank (ports 72/73), byte + 1
 *   (the index below already has the + 1). value = (byte >> bit) & ((1 << width) - 1) = the option's index.
 *   RTC 0x2E (high) / 0x2F (low) is the 16-bit sum of RTC 0x10 - 0x2D: every write there updates it (the dumps
 *   230837 / 231048 / 231321 match that sum exactly). Nothing else changes with a setting: the upper bank has no checksum
 *   (225936 changed 0xBD alone), RTC 0x40 / 0x41 change on every start and 0x51 / 0x52 are POST state.
 * Left out on purpose (as xps_bios.h): SATA mode, the IDE adapter (the Blu-ray drive is its primary master), PEG / IGD,
 * ACPI and _Sx, Legacy USB, the ME items, the caches and every item that spans two bytes. Those are shown read-only
 * (writable = 0), so the pane can say whether each is right for Mac OS X.
 */
#ifndef ACER_BIOS_H
#define ACER_BIOS_H

/* the kext's copy: numbers only (no pointer tables in the kext), the same order as kAcerBios:
   bank, index, bit, width, options, writable */
static const unsigned char kAcerBiosLoc[][6] = {
	{0, 0x21, 4, 1, 2, 1},   /* Quiet Boot */
	{1, 0xBC, 4, 1, 2, 1},   /* F12 Boot Menu */
	{1, 0xBC, 5, 1, 2, 1},   /* Network Boot */
	{1, 0xBC, 6, 1, 2, 1},   /* D2D Recovery */
	{0, 0x23, 2, 1, 2, 1},   /* QuickBoot Mode */
	{1, 0xD6, 5, 1, 2, 1},   /* Summary screen */
	{0, 0x11, 7, 1, 2, 1},   /* Core Multi-Processing */
	{0, 0x22, 2, 1, 2, 1},   /* Intel Virtualization Technology */
	{0, 0x24, 1, 2, 3, 1},   /* NumLock */
	{0, 0x23, 3, 1, 2, 1},   /* Key Click */
	{0, 0x21, 5, 1, 2, 0},   /* SATA Mode */
	{0, 0x11, 0, 1, 2, 0},   /* Primary video */
	{0, 0x11, 6, 1, 2, 0},   /* IGD Device 2 */
	{1, 0xD8, 5, 2, 3, 0},   /* Video Repost */
	{1, 0xAD, 3, 1, 2, 0},   /* ME Devices */
	{0, 0x70, 0, 1, 2, 0},   /* Legacy USB */
	{0, 0x62, 5, 2, 4, 0},   /* ACPI sleep states */
};
#define ACER_BIOS_COUNT ((int)(sizeof(kAcerBiosLoc) / sizeof(kAcerBiosLoc[0])))
#define ACER_BIOS_RTC_SUM_LO 0x10                  /* 0x2E / 0x2F = sum of 0x10 - 0x2D */
#define ACER_BIOS_RTC_SUM_HI 0x2D

#ifndef ACER_BIOS_NO_TEXT
typedef struct {
	const char *group, *name;
	unsigned char bank, index, bit, width, n;
	const char *opt[4];
	const char *help;
	signed char on;                                /* a switch: on = this option; -1: a pop-up */
	signed char good;                              /* the option that is right for Mac OS X (-1: either) */
	unsigned char writable;                        /* 0: shown only */
	const char *chk;                               /* the switch's short title */
} AcerBiosSetting;

static const AcerBiosSetting kAcerBios[] = {
	{"Startup", "Quiet Boot", 0, 0x21, 4, 1, 2, {"Enabled", "Disabled"},
	 "Shows the Acer logo at start instead of the memory and disk test text.\nNot sure? Leave it on.", 0, -1, 1, "Acer logo at start"},
	{"Startup", "F12 Boot Menu", 1, 0xBC, 4, 1, 2, {"Disabled", "Enabled"},
	 "Lets F12 at start pick a USB stick or disc to start from. Handy for installers; OpenCore does not need it.\nRecommended: On.", 1, -1, 1, "F12 boot menu"},
	{"Startup", "Network Boot", 1, 0xBC, 5, 1, 2, {"Disabled", "Enabled"},
	 "Lets the Ethernet card\xE2\x80\x99s boot ROM try to start from the network. Off gives a faster start and keeps the boot ROM away from the Ethernet chip before Mac OS X.\nRecommended: Off.", 1, 0, 1, "Network boot"},
	{"Startup", "D2D Recovery", 1, 0xBC, 6, 1, 2, {"Enabled", "Disabled"},
	 "Alt + F10 at start opens Acer\xE2\x80\x99s recovery partition. There is none once Mac OS X is installed.\nNot sure? Leave it.", 0, -1, 1, "Acer recovery (Alt + F10)"},
	{"Startup", "QuickBoot Mode", 0, 0x23, 2, 1, 2, {"Disabled", "Enabled"},
	 "Skips some of the start-up tests, so the laptop starts a little faster.\nEither works.", 1, -1, 1, "Quick boot"},
	{"Startup", "Summary screen", 1, 0xD6, 5, 1, 2, {"Disabled", "Enabled"},
	 "Shows a page about the processor, memory and disks at every start.\nNot sure? Leave it off.", 1, -1, 1, "Summary screen at start"},
	{"Performance", "Core Multi-Processing", 0, 0x11, 7, 1, 2, {"Disabled", "Enabled"},
	 "Off leaves only one of the two processor cores working: much slower. Only for fault finding.\nRecommended: On.", 1, 1, 1, "Both processor cores"},
	{"Performance", "Intel Virtualization Technology", 0, 0x22, 2, 1, 2, {"Disabled", "Enabled"},
	 "VT-x, needed to run virtual machines (Parallels, VMware Fusion, VirtualBox). Harmless when you do not use them.\nEither works.", 1, -1, 1, "VT-x"},
	{"Keyboard", "NumLock", 0, 0x24, 1, 2, 3, {"Auto", "On", "Off"},
	 "Whether Num Lock is on when the laptop starts.\nNot sure? Leave it on Auto.", -1, -1, 1, 0},
	{"Keyboard", "Key Click", 0, 0x23, 3, 1, 2, {"Disabled", "Enabled"},
	 "A click from the speaker for every key press, before Mac OS X starts.\nNot sure? Leave it off.", 1, -1, 1, "Key click"},
	/* read-only: right for Mac OS X, or not */
	{"Mac OS X", "SATA Mode", 0, 0x21, 5, 1, 2, {"IDE Mode", "AHCI Mode"},
	 "AHCI: what Mac OS X\xE2\x80\x99s disk driver needs. Change it only in BIOS setup (F2).", -1, 1, 0, 0},
	{"Mac OS X", "Primary video", 0, 0x11, 0, 1, 2, {"IGD", "PEG"},
	 "PEG: the GeForce drives the screen. Change it only in BIOS setup (F2).", -1, 1, 0, 0},
	{"Mac OS X", "IGD Device 2", 0, 0x11, 6, 1, 2, {"Disabled", "Auto"},
	 "Disabled keeps a phantom Intel graphics device out of the PCI tree (this board hides it either way).", -1, -1, 0, 0},
	{"Mac OS X", "Video Repost", 1, 0xD8, 5, 2, 3, {"Disabled", "Linux", "Enabled"},
	 "Disabled: the GeForce driver restores the card itself on wake; a repost can garble the screen.", -1, 0, 0, 0},
	{"Mac OS X", "ME Devices", 1, 0xAD, 3, 1, 2, {"Disabled", "Enabled"},
	 "Mac OS X has no driver for the ME devices (this board has no ME firmware either way).", -1, -1, 0, 0},
	{"Mac OS X", "Legacy USB", 0, 0x70, 0, 1, 2, {"Disabled", "Enabled"},
	 "Enabled: USB keyboards and USB sticks work in the OpenCore picker and the installers.", -1, 1, 0, 0},
	{"Mac OS X", "ACPI sleep states", 0, 0x62, 5, 2, 4, {"All on", "S1 off", "S2 off", "S3 off"},
	 "All on: sleep (S3) needs every state. Change it only in BIOS setup (F2).", -1, 0, 0, 0},
};
typedef char acer_bios_same_count[(int)(sizeof(kAcerBios) / sizeof(kAcerBios[0])) == ACER_BIOS_COUNT ? 1 : -1];
#endif /* ACER_BIOS_NO_TEXT */
#endif
