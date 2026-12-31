#!/usr/bin/env python3
"""SMC8730G Info.plist from SMC5920G 1.5.58's: one personality, ACSM8730 only,
every switch explicit with the 8730G value. Usage: make_smc8730g_plist.py <SMC5920G Info.plist> <out Info.plist>"""
import copy, plistlib, sys
p = plistlib.load(open(sys.argv[1], 'rb'))
pers = p['IOKitPersonalities']
src = [k for k, v in pers.items() if 'ACSM0001' in str(v.get('IONameMatch'))]
assert len(src) == 1, 'ACSM0001 personality'
n = copy.deepcopy(pers[src[0]])
n.update({'IOClass': 'SMC8730G', 'IOMatchCategory': 'SMC8730G', 'IONameMatch': 'ACSM8730',
          'CFBundleIdentifier': 'as.acer5920g.SMC8730G',
          # off: compiled out in SMC8730G as well (hibernation, CMOS, PATA/SATA restore); defaults 0 for the rest
          'HibernateAssist': 0, 'PataRestore': 0, 'FanControl': 0, 'LidControl': 0, 'BtWakeFix': 0, 'BtWakeCycle': 0,
          'WlanLed': 0, 'WlanLedPin': 0, 'GpuGuard': 0, 'BcmTest': 0, 'EcDumpSec': 0, 'SleepTrace': 0,
          # on: CPU-local or read-only
          'PLimitSync': 1, 'IdaEngage': 1, 'ThermalGuard': 1,
          # Wi-Fi / Bluetooth through Acer's WMI method (off switch: boot-arg -smc5920g-nowmi)
          'WmiRadio': 1,
          # scripts test `ioreg -rc SMC5920G | grep -q SMC5920G`: the class line says SMC8730G, this property answers
          'SMC5920G-family': '1.5.58'})
p['IOKitPersonalities'] = {'SMC8730G': n}
p.update({'CFBundleIdentifier': 'as.acer5920g.SMC8730G', 'CFBundleExecutable': 'SMC8730G', 'CFBundleName': 'SMC8730G',
          'CFBundleShortVersionString': '1.2.3', 'CFBundleVersion': '1.2.3',
          'CFBundleGetInfoString': 'SMC8730G 1.2.3 (Acer Aspire 8730G; from SMC5920G 1.5.58)'})
plistlib.dump(p, open(sys.argv[2], 'wb'), sort_keys=True)
print('SMC8730G Info.plist: personality keys', sorted(k for k in n if k[0].isupper() and not k.startswith('IO')))
