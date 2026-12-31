#!/usr/bin/env python3
# SMC5920G 1.5.56 -> 1.5.58: radios through Acer's WMI firmware calls (Aspire 8730G). usage: patch1558.py SMC5920G.cpp Info*.plist
import sys
MARK = '1.5.58: radios through WMI'


def rep(s, a, b, what):
    if s.count(a) != 1:
        sys.exit('STOP patch1558: "%s" found %d times' % (what, s.count(a)))
    return s.replace(a, b)


src = sys.argv[1]
s = open(src).read()
if MARK in s:
    sys.exit('already patched')
s = rep(s, '#define SMC5920G_VERSION "1.5.56"', '#define SMC5920G_VERSION "1.5.58"', 'version')
s = rep(s, '\tuint32_t radioSwitchFails {0};\n', '''	uint32_t radioSwitchFails {0};
	// 1.5.58: radios through WMI (personality key WmiRadio = 1, the 8730G only). See wmiFind().
	bool wmiOn {false}, wmiLooked {false};
	uint32_t wmiPolls {0};
	uint32_t wmiHas {0};                           // bit 0 WLAN, bit 1 Bluetooth: the firmware answered 0 or 1
	IOACPIPlatformDevice *wmiDev {nullptr};
	char wmiMethod[8] {};
	void wmiFind();
	bool wmiCall(uint32_t id, uint32_t in, uint32_t &out);
	bool wmiState(uint32_t dev, uint32_t &on);
	bool wmiSet(uint32_t dev, bool on);
''', 'members')
s = rep(s, 'void SMC5920G::pollRadios() {\n', '''// 1.5.58: radios through WMI. The 8730G's EC layout is not the 5920G's, so nothing here touches an EC offset. These are
// the documented Acer calls Linux acer-wmi makes (GUID 6AF4F258-..., method ids 1 / 2 read WLAN / Bluetooth, 4 / 5 set
// them, 32-bit argument and answer); acer-wmi loads on every public 8730 log. The PNP0C14 device and the method's name
// come from _WDG at run time. The wireless button switches the radio in the EC; the next read sees it and
// "wlan-radio" changes, as on the 5920G. ioreg: "wmi-radio" (what was found), "wmi-wdg" (raw _WDG of each device).
void SMC5920G::wmiFind() {
	static const uint8_t guid[16] = {0x58, 0xF2, 0xF4, 0x6A, 0x01, 0xB4, 0xFD, 0x42, 0xBE, 0x91, 0x3D, 0x4A, 0xC2, 0xD7, 0xC0, 0xD3};
	wmiLooked = true;
	uint32_t devs = 0;
	OSArray *raw = OSArray::withCapacity(3);
	if (OSDictionary *m = nameMatching("PNP0C14")) {
		if (OSIterator *it = getMatchingServices(m)) {
			while (OSObject *o = it->getNextObject()) {
				IOACPIPlatformDevice *d = OSDynamicCast(IOACPIPlatformDevice, o);
				OSObject *res = nullptr;
				if (!d || d->evaluateObject("_WDG", &res) != kIOReturnSuccess) {
					OSSafeReleaseNULL(res);
					continue;
				}
				devs++;
				if (OSData *w = OSDynamicCast(OSData, res)) {
					if (raw)
						raw->setObject(w);
					const uint8_t *b = static_cast<const uint8_t *>(w->getBytesNoCopy());
					for (uint32_t p = 0; b && !wmiDev && p + 20 <= w->getLength(); p += 20) {
						if (memcmp(b + p, guid, 16) || !(b[p + 19] & 2) || b[p + 16] < '0' || b[p + 16] > 'Z' ||
							b[p + 17] < '0' || b[p + 17] > 'Z')
							continue;
						snprintf(wmiMethod, sizeof(wmiMethod), "WM%c%c", b[p + 16], b[p + 17]);
						wmiDev = d;
						wmiDev->retain();
					}
				}
				OSSafeReleaseNULL(res);
			}
			it->release();
		}
		m->release();
	}
	if (raw) {
		if (raw->getCount())
			setProperty("wmi-wdg", raw);
		raw->release();
	}
	uint32_t v[2] = {0xFF, 0xFF};
	for (uint32_t i = 0; wmiDev && i < 2; i++)
		if (wmiState(i, v[i]))
			wmiHas |= 1U << i;
	char t[112];
	snprintf(t, sizeof(t), "%s, %u WMI devices, WLAN %s, Bluetooth %s", wmiDev ? wmiMethod : "no Acer radio method", devs,
			 !(wmiHas & 1) ? "not answered" : v[0] ? "on" : "off", !(wmiHas & 2) ? "not answered" : v[1] ? "on" : "off");
	setProperty("wmi-radio", t);
	IOLog(LOGP "WMI radio: %s\\n", t);
}

bool SMC5920G::wmiCall(uint32_t id, uint32_t in, uint32_t &out) {
	if (!wmiDev || asleep)
		return false;
	OSNumber *a = OSNumber::withNumber(0ULL, 32), *b = OSNumber::withNumber(static_cast<unsigned long long>(id), 32);
	OSData *c = OSData::withBytes(&in, sizeof(in));
	OSObject *res = nullptr;
	IOReturn r = kIOReturnNoMemory;
	if (a && b && c) {
		OSObject *params[3] = {a, b, c};
		r = wmiDev->evaluateObject(wmiMethod, &res, params, 3);
	}
	OSSafeReleaseNULL(a);
	OSSafeReleaseNULL(b);
	OSSafeReleaseNULL(c);
	bool ok = false;
	if (OSNumber *n = OSDynamicCast(OSNumber, res)) {
		out = n->unsigned32BitValue();
		ok = true;
	} else if (OSData *d = OSDynamicCast(OSData, res)) {
		if (d->getLength() >= sizeof(out)) {
			memcpy(&out, d->getBytesNoCopy(), sizeof(out));
			ok = true;
		}
	}
	OSSafeReleaseNULL(res);
	return r == kIOReturnSuccess && ok;
}

bool SMC5920G::wmiState(uint32_t dev, uint32_t &on) {
	uint32_t v = 0;
	if (!wmiCall(1 + (dev & 1), 0, v) || (v & 0xFF) > 1)
		return false;
	on = v & 0xFF;
	return true;
}

bool SMC5920G::wmiSet(uint32_t dev, bool on) {
	uint32_t v = 0, now = 0xFF;
	bool ok = (wmiHas & (1U << (dev & 1))) && wmiCall(4 + (dev & 1), on ? 1 : 0, v);
	for (int i = 0; ok && i < 10; i++) {           // up to 1 s for the firmware to report it
		if (wmiState(dev, now) && now == (on ? 1U : 0U))
			break;
		IOSleep(100);
	}
	ok = ok && now == (on ? 1U : 0U);
	char t[64];
	snprintf(t, sizeof(t), "%s %s: %s", (dev & 1) ? "Bluetooth" : "WLAN", on ? "on" : "off", ok ? "ok (WMI)" : "FAILED (WMI)");
	setProperty("radio-last-switch", t);
	IOLog(LOGP "radio %s\\n", t);
	return ok;
}

void SMC5920G::pollRadios() {
	if (wmiOn) {
		if (!acpi || !ecReady || asleep)
			return;
		if (!wmiLooked)
			wmiFind();
		uint32_t bits = 0, on = 0;
		for (uint32_t i = 0; i < 2; i++) {
			if (!(wmiHas & (1U << i)))
				continue;
			if (!wmiState(i, on))
				return;                            // no answer this time: keep the last state
			bits |= on << i;
		}
		if (!wmiHas || static_cast<int32_t>(bits) == radioBits)
			return;
		radioBits = static_cast<int32_t>(bits);
		if (wmiHas & 1)
			setProperty("wlan-radio", (bits & 1) ? kOSBooleanTrue : kOSBooleanFalse);
		if (wmiHas & 2)
			setProperty("bt-radio", (bits & 2) ? kOSBooleanTrue : kOSBooleanFalse);
		messageClients(kIOMessageServicePropertyChange);
		return;
	}
''', 'pollRadios')
s = rep(s, 'bool SMC5920G::setRadio(uint32_t dev, bool on) {\n', '''bool SMC5920G::setRadio(uint32_t dev, bool on) {
	if (wmiOn)
		return wmiSet(dev, on);
''', 'setRadio')
s = rep(s, 'bool SMC5920G::cycleRadio(uint32_t dev) {\n', '''bool SMC5920G::cycleRadio(uint32_t dev) {
	if (wmiOn) {
		bool off = wmiSet(dev, false);
		IOSleep(500);
		bool ok = wmiSet(dev, true) && off;
		radioCycles[dev & 1]++;
		setProperty((dev & 1) ? "bt-radio-cycles" : "wlan-radio-cycles", static_cast<unsigned long long>(radioCycles[dev & 1]), 32);
		return ok;
	}
''', 'cycleRadio')
s = rep(s, '\t\tif (cfg("WlanLed", 1) == 0 ||', '\t\twmiOn = cfg("WmiRadio", 0) != 0 && !PE_parse_boot_argn("-smc5920g-nowmi", flag, sizeof(flag));   // 1.5.58\n'
        '\t\tif (cfg("WlanLed", 1) == 0 ||', 'cfg')
s = s.replace('	uint32_t wmiPolls {0};\n', '')
open(src, 'w').write(s)
for p in sys.argv[2:]:
    t = open(p).read()
    if t.count('<string>1.5.56</string>') != 2:
        sys.exit('STOP patch1558: version in ' + p)
    t = t.replace('<string>1.5.56</string>', '<string>1.5.58</string>')
    i = t.index('<key>SMC5920G-8730G</key>')
    j = t.index('<dict>', i) + len('<dict>')
    t = t[:j] + '\n\t\t\t<key>WmiRadio</key>\n\t\t\t<integer>1</integer>' + t[j:]
    open(p, 'w').write(t)
print('SMC5920G 1.5.58')
