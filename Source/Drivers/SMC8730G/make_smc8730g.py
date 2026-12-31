#!/usr/bin/env python3
"""make_smc8730g.py (a8730g-6, 1.2.0 in a8730g-8, 1.2.1 in a8730g-10, 1.2.2 in a8730g-12, 1.2.3 in a8730g-17): SMC8730G.cpp, the Aspire 8730G's own SMC kext, from SMC5920G 1.5.58.

1.0.0 (other chat, from 1.5.56) kept only what is safe on a machine whose EC, CMOS and GPIO maps are unknown. 1.1.0 adds
the radios: Wi-Fi / Bluetooth state and on / off through Acer's WMI method (WmiRadio, see wmiFind in the source).

  kept: CPU core / die temperature (MSR), 9600M GT die temperature, P-state limit, IDA clear, battery, TCPU / TJMX, logging
  removed at compile time (no key or boot-arg turns them on):
    hibernation assist, every CMOS write, the 5920G BIOS-settings control, PATA and SATA wake restore
  default 0: FanControl, LidControl, BtWakeFix, BtWakeCycle, WlanLed, GpuGuard, BcmTest. ThermalGuard stays 1 (CPU MSRs only).
  wake reason: the PM base comes from the LPC bridge (0x400 on the 8730, 0x1000 on the 5920G), GPE0_STS at + 0x20 (ICH9);
    the lid-wake test, which writes a fixed 5920G port, is off for good.
  From the DSDT (23 Dec): _Q10 / _Q23 report a Wi-Fi / Bluetooth change the EC made itself; SSDT-KEYS-8730G passes them on.

Identity (changed in 1.1.0): class SMC8730G is a thin subclass of SMC5920G. Every lookup by class ("ioreg -c SMC5920G",
IOServiceMatching("SMC5920G") in the pane, menu app, acer-wifi-sync, collectors) follows subclasses, so they all find it
unchanged, and the settings they write (smc5920g-* boot-args) still reach it. Never load it together with SMC5920G.kext.
Log prefix "SMC8730G/SMC5920G: ".

Usage: python3 make_smc8730g.py SMC5920G-1.5.58.cpp SMC8730G.cpp   (exact-string edits; STOP on any anchor miss)
"""
import hashlib, sys

SRC_MD5 = '13461dd5f99860842faa8126cc96f233'      # SMC5920G-1.5.58.cpp (1.5.56 e76b5aa1 + patch1558.py)


def stop(m):
    print('STOP: ' + m)
    sys.exit(1)


def rep(s, old, new, what, count=1):
    n = s.count(old)
    if n != count:
        stop('%s: anchor found %d times (want %d)' % (what, n, count))
    return s.replace(old, new)


src, dst = sys.argv[1], sys.argv[2]
raw = open(src, 'rb').read()
if hashlib.md5(raw).hexdigest() != SRC_MD5:
    stop('%s is not SMC5920G 1.5.58 (md5 %s)' % (src, hashlib.md5(raw).hexdigest()))
s = raw.decode('utf-8')

# 1b. 1.2.0 (a8730g-8, reviewer A7-1 to A7-4): the radio read may be a firmware SMI, so it runs every 30 s, at start, after a
# wake, after a switch and when the firmware sends a WMI notification; always after the thermal guard; short waits only
s = rep(s, '	bool wmiOn {false}, wmiLooked {false};\n', '	bool wmiOn {false}, wmiLooked {false};\n'
        '	uint32_t wmiAt {0}, wmiTry {0};                // SMC8730G: tick of the last read, retries of an unanswered radio\n'
        '	IONotifier *wmiNote {nullptr};\n', 'wmi fields')
s = rep(s, 'The wireless button switches the radio in the EC; the next read sees it and\n// "wlan-radio" changes, as on the 5920G.',
        'Assumed, not verified on an 8730G: the firmware switches the radio when\n// its button is pressed; the next read then sees it and "wlan-radio" changes.', 'comment')
s = rep(s, '	uint32_t v[2] = {0xFF, 0xFF};\n	for (uint32_t i = 0; wmiDev && i < 2; i++)\n		if (wmiState(i, v[i]))\n			wmiHas |= 1U << i;\n	char t[112];\n',
"""	if (wmiDev && !wmiNote)                        // a button may send a WMI event: read then, not on the slow clock
		wmiNote = wmiDev->registerInterest(gIOGeneralInterest, [](void *t, void *, UInt32 type, IOService *, void *, vm_size_t) -> IOReturn {
			if (type == kIOACPIMessageDeviceNotification) {
				static_cast<SMC5920G *>(t)->radioBits = -1;
				static_cast<SMC5920G *>(t)->radioDirty = true;
			}
			return kIOReturnSuccess;
		}, this);
	wmiAnswers(devs);
}

// which radios answer; called again 10, 30 and 60 s after the first look while one of them has not
void SMC5920G::wmiAnswers(uint32_t devs) {
	uint32_t v[2] = {0xFF, 0xFF};
	for (uint32_t i = 0; wmiDev && i < 2; i++)
		if (wmiState(i, v[i]))
			wmiHas |= 1U << i;
	char t[112];
""", 'answers')
s = rep(s, '	void pollRadios();\n	void pollFan();\n', '	void pollRadios();\n	void wmiAnswers(uint32_t devs);\n	void pollFan();\n', 'decl')
s = rep(s, '	for (int i = 0; ok && i < 10; i++) {           // up to 1 s for the firmware to report it\n',
        '	for (int i = 0; ok && i < 3; i++) {            // up to 0.3 s: this holds the work loop, and the thermal guard with it\n', 'confirm loop')
s = rep(s, """		if (!wmiLooked)
			wmiFind();
""", """		static const uint32_t retry[3] = {10, 30, 60};
		if (!wmiLooked) {
			wmiFind();
			wmiAt = ticks;
		} else if (wmiDev && wmiHas != 3 && wmiTry < 3 && ticks - wmiFirst >= retry[wmiTry]) {
			wmiTry++;
			wmiAnswers(1);
		} else if (radioBits != -1 && ticks - wmiAt < 30) {
			return;
		}
		if (wmiTry == 0 && wmiFirst == 0)
			wmiFirst = ticks ? ticks : 1;
		wmiAt = ticks;
		if (radioBits == -1)
			radioBits = -2;                        // asked once; without an answer the next try is 30 s away
""", 'poll rate')
s = rep(s, 'uint32_t wmiAt {0}, wmiTry {0}; ', 'uint32_t wmiAt {0}, wmiTry {0}, wmiFirst {0}; ', 'wmiFirst')
s = rep(s, """		radioDirty = false;
		pollRadios();
		wlanLed();
""", """		radioDirty = false;
		if (!wmiOn)
			pollRadios();
		wlanLed();
""", 'tick')
s = rep(s, """	thermalGuard();                                // 1.5.48: its duty reaches the MSR in the next tick's rendezvous
""", """	thermalGuard();                                // 1.5.48: its duty reaches the MSR in the next tick's rendezvous
	if (wmiOn)
		pollRadios();                              // SMC8730G: firmware calls only after the guard has run
""", 'after guard')
s = rep(s, """			t->wakeAge = 0;
			t->powerLogIn = 1;
""", """			t->wakeAge = 0;
			t->radioBits = -1;                         // SMC8730G: read the radios once after a wake
			t->powerLogIn = 1;
""", 'wake')
s = rep(s, """		resumeFallback = false;
		woke = true;
		wakeAge = 0;
""", """		resumeFallback = false;
		woke = true;
		wakeAge = 0;
		radioBits = -1;
""", 'wake fallback')

# 1c. 1.2.1 (a8730g-10, review R8-1 and R8-5): a radio that reports its switch late is read again on the next three ticks
s = rep(s, 'wmiFirst {0}; ', 'wmiFirst {0}, wmiDevs {0}, wmiSoon {0}, wmiWant {0}; ', 'wmiSoon')
s = rep(s, """	for (int i = 0; ok && i < 3; i++) {            // up to 0.3 s: this holds the work loop, and the thermal guard with it
		if (wmiState(dev, now) && now == (on ? 1U : 0U))
			break;
		IOSleep(100);
	}
	ok = ok && now == (on ? 1U : 0U);
""", """	bool sent = ok;
	for (int i = 0; ok && i < 4; i++) {            // up to 0.3 s: this holds the work loop, and the thermal guard with it
		if ((wmiState(dev, now) && now == (on ? 1U : 0U)) || i == 3)
			break;
		IOSleep(100);
	}
	ok = ok && now == (on ? 1U : 0U);
	wmiSoon = sent && !ok ? 4 : 0;                 // the read right after the switch and the next three ticks
	wmiWant = (dev & 1) << 1 | (on ? 1U : 0U);
""", 'late confirm')
s = rep(s, '	wmiAnswers(devs);\n}\n', '	wmiDevs = devs;\n	wmiAnswers(devs);\n}\n', 'device count')
s = rep(s, 'wmiAnswers(1);', 'wmiAnswers(wmiDevs);', 'retry count')
s = rep(s, 'radioBits != -1 && ticks - wmiAt < 30', 'radioBits != -1 && !wmiSoon && ticks - wmiAt < 30', 'soon')
s = rep(s, """			radioBits = -2;                        // asked once; without an answer the next try is 30 s away
""", """			radioBits = -2;                        // asked once; without an answer the next try is 30 s away
		if (wmiSoon)
			wmiSoon--;
""", 'soon count')
s = rep(s, """		if (!wmiHas || static_cast<int32_t>(bits) == radioBits)
""", """		if ((bits >> (wmiWant >> 1) & 1) == (wmiWant & 1))
			wmiSoon = 0;                           // the switch has shown up
		if (!wmiHas || static_cast<int32_t>(bits) == radioBits)
""", 'soon end')

# 1. hard switches (before the rename, on the 1.5.56 text)
s = rep(s, 'hibOn = !PE_parse_boot_argn("-smc5920g-nohib", f, sizeof(f)) && cfg("HibernateAssist", 1) != 0;',
        'hibOn = false; (void)f;                       // SMC8730G: no hibernation assist (8730G CMOS map unknown)',
        'hibStart')
s = rep(s, """static void cmosOut(int bank, uint8_t i, uint8_t v) {
	outb8(bank ? 0x72 : 0x70, bank ? i : static_cast<uint8_t>(i & 0x7F));
	outb8(bank ? 0x73 : 0x71, v);
}""", """static void cmosOut(int bank, uint8_t i, uint8_t v) {   // SMC8730G: never writes CMOS (8730G map unknown)
	(void)bank; (void)i; (void)v;
}""", 'cmosOut')
s = rep(s, """	char ba[4];
	if (PE_parse_boot_argn("-smc5920g-nobios", ba, sizeof(ba)))
		return 3;""", """	(void)out; (void)req;                          // SMC8730G: the 5920G BIOS-settings layout is not the 8730G's
	return 3;""", 'biosRun')
s = rep(s, """	setupSataCfg();
""", """	// SMC8730G: no SATA PCS wake restore (ICH8M D31:F2 0x92 rule, not mapped for ICH9M)
""", 'setupSataCfg call')
s = rep(s, """	setupPataCfg();                                // 1.5.54
""", """	// SMC8730G: no PATA wake restore (ICH9M has no PATA function)
""", 'setupPataCfg call')
for key in ('FanControl', 'LidControl', 'BtWakeFix', 'BtWakeCycle', 'WlanLed', 'GpuGuard', 'BcmTest'):
    s = rep(s, 'cfg("%s", 1)' % key, 'cfg("%s", 0)' % key, 'default ' + key)

s = rep(s, 'lidWake = PE_parse_boot_argn("-smc5920g-lidwake", flag, sizeof(flag));',
        'lidWake = false;                              // SMC8730G: the test writes the 5920G\'s GPE port', 'lidWake')
s = rep(s, """	wakePm1 = static_cast<uint32_t>(inb8(0x1000) | (inb8(0x1001) << 8));
	wakeGpe = inl32(0x1028);
	hibWokeS4""", """	// SMC8730G: PMBASE from the LPC bridge (D31:F0 + 0x40). One CPU, interrupts off here, so CF8 / CFC cannot be raced
	asm volatile("outl %0, %1" :: "a"(0x8000F840u), "Nd"(static_cast<uint16_t>(0xCF8)));
	uint16_t pm = static_cast<uint16_t>(inl32(0xCFC) & 0xFF80);
	if (pm) {
		wakePm1 = static_cast<uint32_t>(inb8(pm) | (inb8(static_cast<uint16_t>(pm + 1)) << 8));
		wakeGpe = inl32(static_cast<uint16_t>(pm + 0x20));
	}
	hibWokeS4""", 'PM base')

# 1d. 1.2.2 (a8730g-12): the real DSDT gives the Acer WMI device (\\_SB.AMW0) the string _HID "*pnp0c14"; only WMI0, the NVIDIA one, is
#     PNP0C14. 1.2.1 looked for PNP0C14 alone and would never have found the radio calls.
#     1.2.3: OS X drops the star. The first 10.9.5 log has "name" = <"pnp0c14"> on AMW0 / AMW1 ("no Acer radio method"), so that comes first.
s = rep(s, """	if (OSDictionary *m = nameMatching("PNP0C14")) {
""", """	static const char hids[3][9] = {"pnp0c14", "*pnp0c14", "PNP0C14"};
	for (uint32_t h = 0; h < 3 && !wmiDev; h++) if (OSDictionary *m = nameMatching(hids[h])) {
""", 'wmi hids')

# 1e. 1.2.3: SSDT-SENS-8730G v3 answers the same radio calls (ACSM.WMRA) through EC0's own fields. WMCA reads them through a second EC
#     region under AMW0, outside EC0; the fan speed read through that region never arrived on 10.9.5. WMCA stays the fallback.
s = rep(s, """	OSNumber *a = OSNumber::withNumber(0ULL, 32), *b = OSNumber::withNumber(static_cast<unsigned long long>(id), 32);
	OSData *c = OSData::withBytes(&in, sizeof(in));
""", """	bool own = acpi && acpi->validateObject("WMRA") == kIOReturnSuccess;
	OSNumber *a = OSNumber::withNumber(0ULL, 32), *b = OSNumber::withNumber(static_cast<unsigned long long>(id), 32);
	OSData *c = OSData::withBytes(&in, sizeof(in));
""", 'wmra 1')
s = rep(s, "		r = wmiDev->evaluateObject(wmiMethod, &res, params, 3);\n", "		r = own ? acpi->evaluateObject(\"WMRA\", &res, params, 3) : wmiDev->evaluateObject(wmiMethod, &res, params, 3);\n", 'wmra 2')

# 2. identity
s = rep(s, '#define SMC5920G_VERSION "1.5.58"', '#define SMC5920G_VERSION "1.2.3"', 'version')
s = rep(s, '#define LOGP "SMC5920G: "', '#define LOGP "SMC8730G/SMC5920G: "', 'log prefix')
s = rep(s, '"as.acer5920g.SMC5920G", SMC5920G_VERSION', '"as.acer5920g.SMC8730G", SMC5920G_VERSION', 'kmod name')
s = rep(s, """extern "C" kern_return_t SMC5920G_start(""", """// The 8730G's driver: SMC5920G with the hard switches above. A subclass, so every tool that looks for SMC5920G finds it.
class SMC8730G : public SMC5920G {
	OSDeclareDefaultStructors(SMC8730G)
};
OSDefineMetaClassAndStructors(SMC8730G, SMC5920G)

extern "C" kern_return_t SMC5920G_start(""", 'subclass')
open(dst, 'w').write(s)
print('%s: SMC8730G source written (md5 %s)' % (dst, hashlib.md5(s.encode()).hexdigest()))
