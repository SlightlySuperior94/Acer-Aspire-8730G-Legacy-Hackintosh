# BCM5764M 1.0.0 -> 1.0.1 (23 Dec, builder's review E8-2 to E8-8). usage: patch101.py <dir with the 1.0.0 sources>/
import sys,re
d=sys.argv[1]; F={}
def r(f,a,b):
    s=F.get(f) or re.sub(r'[ \t]+\n','\n',open(d+f).read());   # blank lines carry spaces
    assert s.count(a)==1,(f,s.count(a),a); F[f]=s.replace(a,b)
r('BCM5722D.h','  void     initializePCIConfig();\n  void     prepareDriver();','''  bool     initializePCIConfig();
  UInt8    findCapability(UInt8 capID);
  void     applyClkReq(bool allow);
  bool     prepareDriver();''')
r('BCM5722D.h','  bool          is5784AX;\n','''  bool          is5784AX;
  UInt8         pcieCap;          // 8730G 1.0.1: PCI Express capability (0xCC on the 5784 family), found at start
  UInt8         pmCap;            // power management capability, 0 = none
  bool          clkReqBug;        // CLKREQ was on at start: off at 10 / 100 Mb (tg3 CLKREQ_BUG)
''')
P='Private.cpp'
r(P,'''  UInt16 pcieDevCtl;

  pcieDevCtl = pciNub->extendedConfigRead16(PCIECAP_DEVCTL);
  pcieDevCtl &= ~(PCIECAP_DEVCTL_RELAXORD |     // Disable relaxed ordering
                  PCIECAP_DEVCTL_NOSNOOP |      // Disable no snoop
                  PCIECAP_DEVCTL_MAXPLOAD_MASK  // Max payload: 128
                  );

  pciNub->extendedConfigWrite16(PCIECAP_DEVCTL, pcieDevCtl);

  pciNub->extendedConfigWrite16(PCIECAP_DEVSTAT, (PCIECAP_DEVSTAT_CED |''','''  UInt16 pcieDevCtl;

  // 8730G 1.0.1: through the capability found at start. Max payload stays as the BIOS set it (tg3: chips with a CPMU)
  pcieDevCtl = pciNub->extendedConfigRead16(pcieCap + 0x08);
  pcieDevCtl &= ~(PCIECAP_DEVCTL_RELAXORD |     // Disable relaxed ordering
                  PCIECAP_DEVCTL_NOSNOOP        // Disable no snoop
                  );

  pciNub->extendedConfigWrite16(pcieCap + 0x08, pcieDevCtl);

  pciNub->extendedConfigWrite16(pcieCap + 0x0A, (PCIECAP_DEVSTAT_CED |''')
r(P,'''  writeCSR(RXBDI_RXBDPRINGTHOLD, value);''','''  if (is5784) {
    value = 16;   // 1.0.1, tg3_setup_rxbd_thresholds(): min(32 / 2, 200 / 8)
  }

  writeCSR(RXBDI_RXBDPRINGTHOLD, value);''')
r(P,'void BCM5722D::prepareDriver()','bool BCM5722D::prepareDriver()')
r(P,'''" (not a 5784)");
''','''" (not a 5784: not started)");

  if (!is5784) {
    return false;
  }
''')
s=F[P]; i=s.index('bool BCM5722D::prepareDriver()'); j=s.index('\n}',i); s=s[:j]+'\n\n  return true;'+s[j:]
a=s.index('void BCM5722D::initializePCIConfig()'); b=s.index('} // initializePCIConfig()',a)
F[P]=s[:a]+'''UInt8 BCM5722D::findCapability(UInt8 capID)
{
  if (!(pciNub->extendedConfigRead16(kIOPCIConfigStatus) & 0x10)) {
    return 0;
  }

  UInt8 offset = pciNub->extendedConfigRead16(kIOPCIConfigCapabilitiesPtr) & 0xFC;

  for (int i = 0; i < 48 && offset >= 0x40; i++) {
    UInt16 header = pciNub->extendedConfigRead16(offset);

    if ((header & 0xFF) == capID) {
      return offset;
    }

    offset = (header >> 8) & 0xFC;
  }

  return 0;
} // findCapability()


// tg3 "Prevent send BD corruption": CLKREQ off at 10 / 100 Mb, back on otherwise. Only when it was on at start.
void BCM5722D::applyClkReq(bool allow)
{
  if (!clkReqBug) {
    return;
  }

  UInt16 linkCtl = pciNub->extendedConfigRead16(pcieCap + 0x10);
  UInt16 wanted = allow ? (linkCtl | BIT(8)) : (linkCtl & ~BIT(8));

  if (wanted != linkCtl) {
    pciNub->extendedConfigWrite16(pcieCap + 0x10, wanted);
  }
} // applyClkReq()


bool BCM5722D::initializePCIConfig()
{
  pciNub->setBusMasterEnable(true);
  pciNub->setMemoryEnable(true);

  pcieCap = findCapability(0x10);
  pmCap = findCapability(0x01);

  if (!pcieCap) {
    IOLog("BCM5764M: no PCI Express capability found: not started\\n");
    return false;
  }

  UInt16 linkCtl = pciNub->extendedConfigRead16(pcieCap + 0x10);
  clkReqBug = (linkCtl & BIT(8)) != 0;
  IOLog("BCM5764M: PCI Express capability at %02x, device control %04x, link control %04x\\n", pcieCap,
        pciNub->extendedConfigRead16(pcieCap + 0x08), linkCtl);

  magicPacketSupported = false;

  if (pmCap) {
    magicPacketSupported = (pciNub->extendedConfigRead16(pmCap + 0x02) & kPCIPMCPMESupportFromD3Cold) ? true : false;
    pciNub->extendedConfigWrite16(pmCap + 0x04, kPCIPMCSPMEStatus);
  }

  IOSleep(10);

  return true;
'''+s[b:]
r(P,'  interruptSource->enable();\n\n','  // 1.0.1: enabled at the end of start(), when the status block exists and the chip is masked\n\n')
r(P,'    UInt32 statusTag;\n\n    statusTag =','    UInt32 statusTag;\n\n    if (!statusBlock) {\n        return;\n    }\n\n    statusTag =')
r(P,'  rxProducerIdx = rxReturnConsumerIdx = 0;\n\n  if (success) {\n    writeMailbox(HPMBX_RXPIDX_LO, kRxBDCount - 1);','  rxReturnConsumerIdx = 0;\n  rxProducerIdx = kRxBDCount - 1;   // 1.0.1: what is posted; from 0 a first full burst stopped reception\n\n  if (success) {\n    writeMailbox(HPMBX_RXPIDX_LO, rxProducerIdx);')
B='BCM5722D.cpp'
r(B,'// 5920G 2.5.0: hardware TSO on unless the boot-arg -bcm5722d-notso is set','// 8730G 1.0.1: hardware TSO only with the boot-arg -bcm5764m-tso (never run on this chip)')
r(B,'            UInt32 notso = 0;','            UInt32 tso = 0;')
r(B,'(void)notso;','(void)tso;')
r(B,'!PE_parse_boot_argn("-bcm5722d-notso", &notso, sizeof(notso))','PE_parse_boot_argn("-bcm5764m-tso", &tso, sizeof(tso))')
r(B,'BCM5764M 1.0.0 (8730G, from BCM5722D 2.5.5): TSO %s, receive','BCM5764M 1.0.1 (8730G, from BCM5722D 2.5.5): TSO %s (boot-arg -bcm5764m-tso), receive')
r(B,'        initializePCIConfig();\n\n        prepareDriver();\n','        if (!initializePCIConfig() || !prepareDriver()) {\n            break;\n        }\n')
r(B,'''            break;

        }

        success = true;

    } while (false);

    if (pciNub) {''','''            break;

        }

        interruptSource->enable();

        success = true;

    } while (false);

    if (pciNub) {''')
r(B,'    if (started && !success) {\n        super::stop(provider);','    if (started && !success) {\n        BCM5722D::stop(provider);     // 1.0.1: also takes the event sources off the work loop')
r('PHY.cpp','  if (media.state == kLinkStateUp) {\n    setLinkStatus(','  applyClkReq(media.state != kLinkStateUp || media.speed == kLinkSpeed1000);\n\n  if (media.state == kLinkStateUp) {\n    setLinkStatus(')
r('PM.cpp','      pciNub->extendedConfigWrite16(kPCIPMCS, kPCIPMCSPMEStatus);\n','      if (pmCap) {\n        pciNub->extendedConfigWrite16(pmCap + 0x04, kPCIPMCSPMEStatus);\n      }\n')
r(B,'        stopAdapter();\n\n        resetAdapter();\n\n        // 5920G 2.5.4','        stopAdapter();\n\n        resetAdapter();\n\n        applyClkReq(true);            // 1.0.1: as it was found, for sleep and the next system\n\n        // 5920G 2.5.4')
for f in F: open(d+f,'w').write(F[f])
