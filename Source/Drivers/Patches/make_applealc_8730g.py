#!/usr/bin/env python3
"""AppleALC 1.9.7 -> AppleALC-8730G.kext (x86_64 only), for the Acer Aspire 8730G / 8730ZG (ALC888S, sub 1025:017e).
Same base and same two AppleHDA route patches as tools/make_applealc_5920g.py (ALC888 -> AD1988 function group, Lion range),
own layout-29 resources and pins, so the 5920G kext and this one never share anything at run time (each config loads one).

8730G pins (linuxhw Dmesg 'autoconfig for ALC888: line_outs=1 (0x14) type:speaker, hp_outs=1 (0x15), Mic=0x18,
Line=0x1a, Internal Mic=0x19', 13 machines; Acer 2.1: 2 W speakers + subwoofer, service manual; sibling 7730G codec dump
1025:0142 on alsa-devel: 0x14 speaker, 0x15 HP, 0x16 / 0x17 / 0x1b N/A, the subwoofer on 0x17):
  0x14 internal speakers  <- mixer 0x0c <- DAC 0x02   (layout 29 path, unchanged)
  0x15 headphone jack     <- mixer 0x0e <- DAC 0x04   (layout 29 path, unchanged)
  0x1e S/PDIF out (optical in the headphone jack) <- 0x06
  0x19 internal mic -> 0x22 -> ADC 0x09 ; 0x18 pink mic jack -> 0x23 -> ADC 0x08 (layout 29 paths, unchanged)
  0x1a blue line-in -> 0x23 -> ADC 0x08   (NEW second path beside the mic jack; layout 29's 0x17 line-out group out)
  0x16 / 0x17 subwoofer: left out of every AppleHDA path and mirrored in hardware by ConfigData verbs: connection 0
  (mixer 0x0c = the speakers' DAC and volume), output on, amp unmuted, EAPD. AspireSMC can then move it to a spare DAC
  with its own level (tools/menubar/mon_audio.c, pins picked by codec subsystem 1025:017e). Both pins are driven
  because only the 7730G (sibling board) is proven; an unwired pin ignores it. First 8730G boot: Collect Logs
  --codec-dump settles which one is wired.
v2 (a8730g-31, 24 Dec 2026), the 5920G's microphone fix of 23 Dec (same codec, same mic pin and path, same two faults): mic() is
make_applealc_5920g.py's, word for word: voice filter first, then Apple's noise reduction (layout 29 ran it on the raw, quiet
signal and took consonants for noise). Mic pin default connection type 0: 10.8.5 takes type 3 for an external mic and then runs
no mic processing at all. Outputs, jacks and the subwoofer mirror are as in v1, byte for byte.
Every byte change asserts the original value."""
import struct, plistlib, sys, os, hashlib, zlib
src_bin, src_plist, out = sys.argv[1:4]
d = bytearray(open(src_bin, 'rb').read())
assert struct.unpack_from('<I', d, 0)[0] == 0xfeedfacf and struct.unpack_from('<I', d, 12)[0] == 11


def entry(off, find, repl, mn, mx):
    k, f, r, sz, cnt = struct.unpack_from('<5Q', d, off)
    a, b = struct.unpack_from('<2I', d, off + 0x28)
    assert bytes(d[f:f + 4]).hex() == find and bytes(d[r:r + 4]).hex() == repl and sz == 4 and cnt == 2 and (a, b) == (mn, mx), (hex(off), a, b)


entry(0x1b6560, '8b19d411', '8808ec10', 13, 0); struct.pack_into('<I', d, 0x1b6560 + 0x28, 10)
entry(0x1b6590, '8319d411', '00000000', 15, 15); struct.pack_into('<2I', d, 0x1b6590 + 0x28, 11, 11)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from alc_blobs import parse, emit


def zz(y, l, m, st):
    c = zlib.compressobj(l, zlib.DEFLATED, 15, m, st)
    return c.compress(y) + c.flush()


def blob(ent, fn):   # smallest zlib stream that fits (the platform blob is 3 bytes from full)
    p, ln, mn, mx, lay = struct.unpack_from('<QIIII', d, ent)
    assert lay == 29
    x = zlib.decompress(bytes(d[p:p + ln])); y = fn(x)
    z = min((zz(y, l, m, st) for l in range(1, 10) for m in range(1, 10) for st in range(5)), key=len)
    assert len(z) <= ln, (len(z), ln)
    d[p:p + ln] = z + bytes(ln - len(z)); struct.pack_into('<I', d, ent + 8, len(z))
    assert zlib.decompress(bytes(d[p:p + len(z)])) == y


def fbits(v):     # AppleHDA layouts carry floats as the signed 32-bit integer with the same bits
    return struct.unpack('<i',struct.pack('<f',v))[0]
# (type, Hz, Q, dB): 1 = high-pass, 4 = peak, 6 = high shelf (DspFuncEQ::calculateCoefficientsForFilter, same in 10.8.5 to 10.15.7)
MIC_EQ=[(6,100.0,0.707,6.0),(1,110.0,0.707,0.0),(4,280.0,0.8,-4.0),(4,650.0,0.8,-2.0),(4,3400.0,0.7,5.0),(6,6500.0,0.707,3.0)]
MIC_NR_DEPTH=6.0  # dB, DspNoiseReduction parameter 4: higher = cuts more noise (Apple's own mic layouts: -5 to +0.9)
MIC_PROFILE=struct.pack('<129f',*[-86.0-8*(i//18) for i in range(129)])   # dB per band: a floor; louder noise is learned at every start.
# Goes with the +6 dB above (raise both together). 5 dB more starts faster but takes quiet speech for noise.
def mic(x):       # v3: only the Mic SignalProcessing changes, every other byte of the layout stays
    o=parse(x); m=o['PathMapRef'][0]['Mic']; sd=m['SignalProcessing']['SoftwareDSP']
    f0,f1=sd['DspFunction0'],sd['DspFunction1']
    assert sorted(sd)==['DspFunction0','DspFunction1'] and f0['FunctionInfo']=={'DspFuncInstance':0,'DspFuncName':'DspNoiseReduction','DspFuncProcessingIndex':0}
    assert f1['FunctionInfo']=={'DspFuncInstance':1,'DspFuncName':'DspEqualization32','DspFuncProcessingIndex':1} and f0['PatchbayInfo']=={}
    assert f0['ParameterInfo']=={'1':0,'2':0,'3':0,'4':-1111411312} and len(f1['ParameterInfo']['Filter'])==22
    em=lambda v: emit(v).replace(b'<dict></dict>',b'<dict/>')   # the layout's own spelling
    old=em(sd); assert x.count(old)==1
    eq=[{'2':ch,'3':b,'4':0,'5':t,'6':fbits(f),'7':fbits(q),'8':fbits(g)} for ch in (0,1) for b,(t,f,q,g) in enumerate(MIC_EQ)]
    new={'DspFunction0':{'FunctionInfo':{'DspFuncInstance':0,'DspFuncName':'DspEqualization32','DspFuncProcessingIndex':0},
                         'ParameterInfo':{'1':0,'Filter':eq},'PatchbayInfo':{}},
         'DspFunction1':{'FunctionInfo':{'DspFuncInstance':1,'DspFuncName':'DspNoiseReduction','DspFuncProcessingIndex':1},
                         'ParameterInfo':{'1':0,'2':1,'3':0,'4':fbits(MIC_NR_DEPTH),'5':MIC_PROFILE,'6':1},'PatchbayInfo':f1['PatchbayInfo']}}
    y=x.replace(old,em(new)); p=parse(y); assert p['PathMapRef'][0]['Mic']['SignalProcessing']['SoftwareDSP']==new
    p['PathMapRef'][0]['Mic']['SignalProcessing']['SoftwareDSP']=sd; assert p==o
    return y


def plat(x):      # path map 29: 0x17 line-out group out; blue line-in 0x1a as a second path on ADC 0x08 (selector 0x23
    o = parse(x); pm = o['PathMaps'][0]  # picks 0x18 or 0x1a, as the output group 0x14 / 0x15 shares its pins)
    assert pm['PathMapID'] == 29 and len(pm['PathMap']) == 5
    g = pm['PathMap'].pop(3)
    assert b'<integer>23</integer>' in emit(g)
    jack = pm['PathMap'][1]                      # [[[{ADC 8 + amp}, {0x23}, {0x18}]]]
    assert len(jack) == 1 and [n['NodeID'] for n in jack[0][0]] == [8, 35, 24]
    li = parse(emit(jack[0]))
    li[0][2]['NodeID'] = 26
    pm['PathMap'][1] = [jack[0], li]
    return emit(o)


def lay(x):       # as the 5920G: VRef-80 on the internal mic 0x19 (Mic), 0x18 under LineIn; no LineOut output
    A, B = b'<integer>1342242841</integer>', b'<integer>1342242840</integer>'
    assert x.count(A) == 1 and x.count(B) == 1 and x.find(b'<key>LineIn</key>') < x.find(A) < x.find(b'<key>Mic</key>') < x.find(B)
    x = x.replace(A, b'@A@').replace(B, A).replace(b'@A@', B)
    L = b'<string>LineOut</string>'
    assert x.count(L) == 1
    x = x.replace(L, b''); o = parse(x); r = o['PathMapRef'][0]
    assert r['Outputs'] == ['Headphone', 'IntSpeaker', 'SPDIFOut'] and r['Mic']['MuteGPIO'] == 0x50010019
    return mic(x)


blob(0x1a89c8, plat); blob(0x1a8ab8, lay)
os.makedirs(out + '/Contents/MacOS', exist_ok=True)
open(out + '/Contents/MacOS/AppleALC', 'wb').write(d)
p = plistlib.load(open(src_plist, 'rb'))
pers = p['IOKitPersonalities']['as.vit9696.AppleALC']
old = [e for e in pers['HDAConfigDefault'] if e.get('CodecID') == 0x10ec0888 and e.get('LayoutID') == 29]
assert len(old) == 1


def pin(nid, cfg):
    return [(nid << 20) | ((0x71c + i) << 8) | ((cfg >> (8 * i)) & 0xff) for i in range(4)]


v = []
v += pin(0x14, 0x90130110) + [0x01470c02]   # internal speakers (BIOS 0x99130110 on the 7730G), EAPD
v += pin(0x15, 0x00211060) + [0x01570c02]   # headphone jack (BIOS 0x0221101F), EAPD
v += pin(0x16, 0x411111f0) + pin(0x17, 0x411111f0) + pin(0x1b, 0x411111f0)   # out of AppleHDA's reach
v += pin(0x18, 0x00811150)                  # pink jack, LineIn entry (as the 5920G)
v += pin(0x19, 0x90a00140)                  # internal mic (v2: type 0)
v += pin(0x1a, 0x00813051)                  # blue line-in jack (BIOS 0x0281343F on the 7730G)
v += pin(0x1e, 0x00451130)                  # S/PDIF out (BIOS 0x02451120)
SUB = []
for n in (0x16, 0x17):                       # subwoofer mirror: mixer 0x0c (index 0), out on, amp 0 dB unmuted, EAPD
    SUB += [(n << 20) | 0x70100, (n << 20) | 0x70740, (n << 20) | 0x3b000, (n << 20) | 0x70c02]
v += SUB
v += [0x02050007, 0x02043050]               # Acer EAPD COEF7 = 0x3050 (Linux ALC883_FIXUP_ACER_EAPD)
v += [0x00171601, 0x00171701, 0x00171501]   # GPIO1 high (Linux ALC882_FIXUP_ACER_ASPIRE_4930G chain on 7730G / 6930G)
wake = [0x01470c02, 0x01570c02] + SUB + [0x02050007, 0x02043050, 0x00171601, 0x00171701, 0x00171501]
ent = {'AFGLowPowerState': old[0].get('AFGLowPowerState', b'\x03\x00\x00\x00'),
       'Codec': 'ALC888S Acer Aspire 8730G (1025:017e)', 'CodecID': 0x10ec0888,
       'ConfigData': b''.join(struct.pack('>I', x) for x in v), 'FuncGroup': 1, 'LayoutID': 29,
       'WakeConfigData': b''.join(struct.pack('>I', x) for x in wake), 'WakeVerbReinit': True}
pers['HDAConfigDefault'] = [ent]
p['CFBundleVersion'] = '1.9.7'
plistlib.dump(p, open(out + '/Contents/Info.plist', 'wb'))
print('ok', hashlib.sha256(d).hexdigest()[:16], len(v), 'verbs')
