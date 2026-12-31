#!/usr/bin/env python3
"""phoenix_extract.py IMAGE FOLDER   takes a Phoenix TrustedCore BIOS apart into its modules.

IMAGE: a .WPH or .ROM file, or a copy of the chip (bios-chip.bin or flash-spi.bin from a LaptopDump folder, OLD.ROM from the 8730G stick).
Tried with the Aspire 5920G (1.3813, 1 MB) and the Aspire 8730G (1.13, 2 MB). Every module becomes one file, unpacked where it was packed:
_T00 is the Setup menu, _S00 its texts, _A.. the ACPI tables, _R.. the start-up code of the graphics and network cards.
It only reads IMAGE. A copy of your own chip holds your serial number, so keep that file and its parts to yourself. Python 3.6 or later.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lh5 import lh5_decode  # noqa: E402


def modules(d):
    """yields (place in the image, size, type, name, data, how it was stored)"""
    size = 1 << (len(d).bit_length() - 1)               # a .WPH is the chip image plus the flash tool's own part at the end
    d = d[:size]
    base = (1 << 32) - size
    i = d.find(b'volumedi\xffr.bin2') - 8
    if i < 0:
        sys.exit('This is not a Phoenix TrustedCore image: it has no list of its volumes.')
    head, length = struct.unpack_from('<HI', d, i + 26)
    pos = i + 24 + head
    for n in range((length - 8) // 24):
        e = d[pos + 24 * n:pos + 24 * n + 24]
        start, vol = struct.unpack('<II', e[16:])
        p = start - base
        end = p + vol
        if e[0] != 0xBA or p < 0 or end > size:
            continue
        while p + 24 <= end:
            if d[p] != 0xF8:
                p += 1
                continue
            h = d[p:p + 24]
            sz = h[4] | h[5] << 8 | h[6] << 16
            if sz < 24 or p + sz > size:
                p += 1
                continue
            raw = h[8:24].replace(b'\xff', b'').split(b'\0')[0]
            name = raw.decode('latin1') if raw and all(33 <= c < 127 for c in raw) else h[8:24].hex()
            body = d[p + 24:p + sz]
            data, how = body, 'as it is'
            if len(body) > 12 and body[3] == 1:
                packed, real = struct.unpack_from('<II', body, 4)
                if 0 < packed <= len(body) - 12 and 0 < real < 0x400000:
                    try:
                        data = lh5_decode(body[12:12 + packed], real)
                        how = 'lh5, %d packed to %d' % (real, packed)
                    except Exception as x:              # keep the packed bytes, and say so
                        how = 'lh5 failed: %r' % x
            yield p, sz, h[7], name, data, how
            p += sz


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    with open(argv[0], 'rb') as f:
        d = f.read()
    os.makedirs(argv[1], exist_ok=True)
    n = 0
    for p, sz, t, name, data, how in modules(d):
        with open(os.path.join(argv[1], '%06x_t%02x_%s.bin' % (p, t, name.replace('/', '_'))), 'wb') as f:
            f.write(data)
        print('%06x %6d type %02x  %-32s %s' % (p, sz, t, name, how))
        n += 1
    print('%d modules in %s' % (n, argv[1]))


if __name__ == '__main__':
    main(sys.argv[1:])
