# BCM5764M 1.0.1 -> 1.0.2 (23 Dec, builder's review R10-1). usage: patch102.py <dir with the 1.0.1 sources>/
import sys
d=sys.argv[1]
def r(f,a,b):
    s=open(d+f).read(); assert s.count(a)==1,(f,s.count(a),a); open(d+f,'w').write(s.replace(a,b))
r('Private.cpp','  value = readCSR(BPCI_MISCHOSTCTL);\n','  // 1.0.2: from config space, as tg3: memory reads are only right once the word-swap bit is set\n  value = pciNub->extendedConfigRead32(BPCI_MISCHOSTCTL);\n')
r('Private.cpp','  UInt16 pciCommand;\n\n  enableInterrupts(false);\n','  UInt16 pciCommand;\n\n  // 1.0.2: word swap before the first register access (tg3_get_invariants), also after a sleep\n  pciNub->extendedConfigWrite32(BPCI_MISCHOSTCTL, pciMiscHostControl);\n\n  enableInterrupts(false);\n')
r('BCM5722D.cpp','BCM5764M 1.0.1 (8730G','BCM5764M 1.0.2 (8730G')
r('BCM5722D.cpp','        stopAdapter();\n\n        resetPHY();\n','        // 1.0.2: a sleep can clear the word-swap bit, and stopAdapter() already uses the registers\n        pciNub->extendedConfigWrite32(BPCI_MISCHOSTCTL, pciMiscHostControl);\n\n        stopAdapter();\n\n        resetPHY();\n')
