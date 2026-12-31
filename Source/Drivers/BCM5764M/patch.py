import re,sys
d='/tmp/leo/drv/'
def sub(f,a,b,n=1):
    s=open(d+f).read(); assert s.count(a)==n,(f,a,s.count(a)); open(d+f,'w').write(s.replace(a,b))
sub('BCM5722D.h','#define BCM5722D my_name_adlan_BCM5722D','#define BCM5722D org_acer8730g_BCM5764M')
sub('BCM5722D.cpp','{ DEVICEID_BCM5784,  "BCM5784 NetLink Gigabit Ethernet" },','{ 0x1684, "BCM5764M NetXtreme Gigabit Ethernet" },\n    { DEVICEID_BCM5784,  "BCM5784 NetLink Gigabit Ethernet" },')
s=open(d+'BCM5722D.cpp').read()
s=re.sub(r'IOLog\("BCM5722D-5920G 2\.5\.5: TSO %s, receive checksums checked\\n", tsoEnabled \? "on" : "off \(-bcm5722d-notso\)"\);','IOLog("BCM5764M 1.0.0 (8730G, from BCM5722D 2.5.5): TSO %s, receive checksums checked\\\\n", tsoEnabled ? "on" : "off");',s)
assert 'BCM5764M 1.0.0' in s
s=s.replace('tsoEnabled = !PE_parse_boot_argn("-bcm5722d-notso", &notso, sizeof(notso));','''#ifdef LEO105
            (void)notso; tsoEnabled = false;      // 10.5 has no TCP segmentation offload
#else
            tsoEnabled = !PE_parse_boot_argn("-bcm5722d-notso", &notso, sizeof(notso));
#endif''')
a='''        if (tsoEnabled && iface && iface->getIfnet()) {
            ifnet_set_tso_mtu(iface->getIfnet(), AF_INET, 65535 - ETHER_HDR_LEN - 4);
        }
'''
assert a in s; s=s.replace(a,'#ifndef LEO105\n'+a+'#endif\n')
a=s[s.index('UInt32 BCM5722D::getFeatures() const'):s.index('} // getFeatures()')+len('} // getFeatures()')]
s=s.replace(a,'#ifndef LEO105\n'+a+'\n#endif')
i=s.index('    mbuf_tso_request_flags_t tsoRequest = 0;'); j=s.index('    } else {\n        UInt32 bdChecksumFlags',i)
s=s[:i]+'#ifndef LEO105\n'+s[i:j]+'    } else\n#endif\n    {\n'+s[j+len('    } else {\n'):]
open(d+'BCM5722D.cpp','w').write(s)
# --- BCM5784 family (Linux tg3 v6.1) ---
sub('Private.cpp','  asicRevision = (value >> BPCI_MISCHOSTCTL_ASICREV_SHFT);','''  asicRevision = (value >> BPCI_MISCHOSTCTL_ASICREV_SHFT);
  // 8730G: revision nibble 0xF = "read the product id register" (tg3 ASIC_REV_USE_PROD_ID_REG)
  chipRev = (GET_ASICREV(asicRevision) == 0xF) ? pciNub->extendedConfigRead32(0xBC) : 0;
  is5784 = ((chipRev >> 12) & 0xFFFF) == 0x5784;
  is5784AX = ((chipRev >> 8) & 0xFFFFF) == 0x57840;
  IOLog("BCM5764M: MISC_HOST_CTRL %08x, chip %08x%s\\n", (unsigned int)value, (unsigned int)chipRev,
        is5784 ? (is5784AX ? " (5784 Ax)" : " (5784 Bx)") : " (not a 5784)");''')
sub('Private.cpp','  writeCSR(RDMA_MODE, value);\n','''  if (is5784) {
    value |= 0x00000800 | 0x00001000 | 0x00002000;     // tg3 RDMAC_MODE_BD_SBD / MBUF_RBD / MBUF_SBD_CRPT_ENAB
    writeCSR(0x4900, readCSR(0x4900) | 0x4);           // tg3 TG3_RDMA_RSRVCTRL_FIFO_OFLW_FIX
  }

  writeCSR(RDMA_MODE, value);
''')
sub('BCM5722D.h','  UInt16        asicRevision;','  UInt16        asicRevision;\n  UInt32        chipRev;          // 8730G: product id register, 0 on older chips\n  bool          is5784;\n  bool          is5784AX;')
sub('BCM5722D.h','  bool          is5784AX;','  bool          is5784AX;\n  UInt32        phyOtp;\n  void          dspWrite(UInt16 reg, UInt16 value);\n  UInt32        readOtpPhyCfg();\n  void          applyOtp();')
sub('Private.cpp','is5784AX = ((chipRev >> 8) & 0xFFFFF) == 0x57840;','is5784AX = ((chipRev >> 8) & 0xFFFFF) == 0x57840;\n  phyOtp = 0;')
sub('Private.cpp','''  reset = (GCR_MISCCFG_CORECLOCKRST |
           GCR_MISCCFG_GPHYPWRDWN |
           GCR_MISCCFG_TP_66MHZ
           );
''','''  // 8730G: bit 26 is tg3's KEEP_GPHY_POWER; chips with a CPMU (5784) manage the PHY power themselves
  reset = (GCR_MISCCFG_CORECLOCKRST |
           (is5784 ? 0 : GCR_MISCCFG_GPHYPWRDWN) |
           GCR_MISCCFG_TP_66MHZ
           );
''')
sub('Private.cpp','''  if (readCSR(EMAC_MIMODE) & EMAC_MIMODE_PORTPOLL) {
    writeCSR(EMAC_MIMODE, EMAC_MIMODE_CLOCK_66MHZ);
  }
''','''  if (is5784) {
    writeCSR(EMAC_MIMODE, EMAC_MIMODE_CLOCK_66MHZ | 0x8000);   // tg3 MAC_MI_MODE_500KHZ_CONST with a CPMU
    IODelay(80);
  } else if (readCSR(EMAC_MIMODE) & EMAC_MIMODE_PORTPOLL) {
    writeCSR(EMAC_MIMODE, EMAC_MIMODE_CLOCK_66MHZ);
  }
''')
# after chip reset, first thing in initializeAdapter: CPMU clocks of the Ax stepping (tg3_reset_hw)
sub('Private.cpp','''  writeCSR(BPCI_MEMWINBASEADDR, 0);

  // #tg3
''','''  if (is5784AX) {
    writeCSR(0x3600, readCSR(0x3600) & ~(0x400 | 0x200));                 // CPMU_CTRL: link aware / idle mode off
    writeCSR(0x3604, (readCSR(0x3604) & ~0x001F0000) | 0x00130000);       // 10 Mb MAC clock 6.25 MHz
    writeCSR(0x3610, (readCSR(0x3610) & ~0x001F0000) | 0x00130000);       // link aware MAC clock 6.25 MHz
    writeCSR(0x361C, (readCSR(0x361C) & ~0x001F0000) | 0x00130000);       // host access MAC clock 6.25 MHz
  }

  writeCSR(BPCI_MEMWINBASEADDR, 0);

  // #tg3
''')
s=open(d+'PHY.cpp').read()
i=s.index('  status = writeMII(PHY_MIICTL, PHY_MIICTL_RESET);')
s=s[:i]+'''  // 8730G: tg3_phy_reset around the BMCR reset for the 5784 steppings after Ax
  UInt32 cpmuCtrl = 0;
  if (is5784 && !is5784AX) {
    cpmuCtrl = readCSR(0x3600);
    if (cpmuCtrl & 0x10000) {
      writeCSR(0x3600, cpmuCtrl & ~0x10000);
    }
  }

'''+s[i:]
a='''  if (i == 5000) {
    return kIOReturnBusy;
  }
'''
j=s.index(a,i); 
s=s[:j]+'''  if (cpmuCtrl & 0x10000) {
    dspWrite(0x0F08, 0x0201);             // MII_TG3_DSP_EXP8: AEDW | REJ2MHz
    writeCSR(0x3600, cpmuCtrl);
  }

'''+a+'''
  if (is5784AX && (readCSR(0x360C) & 0x001F0000) == 0x00110000) {
    IODelay(40);
    writeCSR(0x360C, readCSR(0x360C) & ~0x001F0000);      // 1000 Mb MAC clock back to 62.5 MHz
    readCSR(0x360C);
  }

  if (is5784 && !is5784AX) {
    applyOtp();
  }
'''+s[j+len(a):]
k=s.index('IOReturn BCM5722D::resetPHY()')
s=s[:k]+'''void BCM5722D::dspWrite(UInt16 reg, UInt16 value)
{
  writeMII(PHY_DSPADDR, reg);
  writeMII(PHY_DSPRWPORT, value);
}


// tg3_read_otp_phycfg: the analogue trim values Broadcom stored in the chip (read only)
UInt32 BCM5722D::readOtpPhyCfg()
{
  static const UInt16 address[3] = { 0, 0xA0, 0x80 };
  UInt32 half[3] = { 0, 0, 0 };

  writeCSR(0x7500, 1);

  for (int step = 0; step < 3; step++) {
    UInt32 command = step ? 0 : 8;      // INIT, then two READs
    int i;

    if (step) {
      writeCSR(0x750C, address[step]);
    }

    writeCSR(0x7504, command | 1);
    writeCSR(0x7504, command);

    for (i = 0; i < 100; i++) {
      if (readCSR(0x7508) & 1) {
        break;
      }
      IODelay(10);
    }

    if (i == 100) {
      return 0;
    }

    half[step] = readCSR(0x7514);
  }

  return ((half[1] & 0xFFFF) << 16) | (half[2] >> 16);
}


void BCM5722D::applyOtp()
{
  if (phyOtp == 0) {
    phyOtp = readOtpPhyCfg();
    if (phyOtp == 0) {
      phyOtp = 0x286C1640;              // TG3_OTP_DEFAULT
    }
  }

  UInt32 otp = phyOtp;

  writeMII(PHY_AUXCTL, 0x0C00);
  dspWrite(0x0001, ((otp & 0xE0) >> 1) | 0x0007);
  dspWrite(0x001F, ((otp & 0x300) >> 1) | ((otp & 0x400) >> 1));
  dspWrite(0x601F, ((otp & 0x800) >> 11) | 0x0002);
  dspWrite(0x0F75, otp >> 24);
  dspWrite(0x0F96, (otp & 0xF000) >> 8);
  dspWrite(0x0F97, ((otp & 0xE00000) >> 11) | ((otp & 0x1C0000) >> 16));
  writeMII(PHY_AUXCTL, 0x0400);
}


'''+s[k:]
open(d+'PHY.cpp','w').write(s)
