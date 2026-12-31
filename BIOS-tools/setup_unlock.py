#!/usr/bin/env python3
"""setup_unlock.py IN OUT   makes the unlocked Setup menus of the Acer Aspire 8730G (board BB2, BIOS 1.13).

IN: Acer's own BB2-113.WPH (or a 2 MB copy of a chip with BIOS 1.13). OUT: the same file with one changed part, for people who want to
look at the change. To make a USB stick use make_stick.py, which calls this and checks the result.

How it works. The Setup menus are one packed record in the chip, called _T00, at 0D0EF4. This unpacks it, changes the places in EDITS and
own_defaults(), packs it again with an lh5 packer that gets the menus into Acer's own space, and fills what is left over so that the sums of
the whole image over bytes, words and double words are still the ones of Acer's file. Nothing else in the image moves or changes.
"""
import hashlib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lh5      # noqa: E402
import lh5enc   # noqa: E402

CHIP = 0x200000
RECORD, RECORD_SIZE = 0x0D0EF4, 0x3D29           # _T00 in the chip, with its 24 byte header
PACKED, UNPACKED = 0x3D05, 0x98F4


def words(*w):
    return struct.pack('<%dH' % len(w), *w)


# A menu is a list of pairs: the item, and its sub-menu or 0. 0, 0 ends it.
BLANK = (0x15F1, 0)
ADVANCED = [(0x1025, 0), (0x146B, 0), (0x0971, 0), BLANK, (0x139B, 0x02F2), BLANK, (0x1289, 0), (0x129D, 0), (0x12BD, 0), (0x12D1, 0), (0, 0)]
# place in the unpacked record, Acer's bytes, our bytes
EDITS = [
    # the routine that says whether the Intel tab shows answered "hidden" (13h) and now answers "visible" (0)
    (0x4048, bytes.fromhex('b81300c3'), bytes.fromhex('b80000c3')),
    # a spare blank line at the end of the Intel tab becomes the way into the Advanced menu
    (0x0386, words(0x15F1, 0), words(0x1039, 0x030E)),
    # an unused sub-menu item gets the name "Advanced" and no help text
    (0x1039, bytes.fromhex('110c') + words(0x550, 0x54E), bytes.fromhex('110c') + words(0x24E, 0)),
    # Acer left the list of an old Advanced menu in the BIOS without a way in. It keeps the options whose code is still there.
    (0x030E, words(0x0971, 0, 0x258D, 0, 0x2225, 0, 0x2239, 0, 0x15F1, 0, 0x139B, 0x02F2, 0x18E3, 0x0566, 0x15F1, 0, 0x1493, 0, 0x25B5, 0, 0x15F1, 0),
     words(*[x for pair in ADVANCED for x in pair])),
]
# Set after Acer's own values when somebody picks Load Setup Defaults (F9): number of the option, value
DEFAULTS = [
    (0x13B, 1),       # Always Enable PEG: Enabled. Acer's default turns it off, and the graphics card's port may go with it
    (0x201, 1),       # F12 Boot Menu: Enabled
    (0x210, 0),       # Network Boot: Disabled
    (0x1F8, 0),       # D2D Recovery: Disabled
    (0x171, 3),       # Thermal Control Circuit: TM1 and TM2. Intel wants it on, Acer left it off
    (0x4B0, 0x0B), (0x4B3, 0x00), (0x4B6, 0x01), (0x4B9, 0x20), (0x4BC, 0x16),    # start order: USB hard disk, the two disks, CD/DVD, network
]
CAVE, CAVE_END = 0x1403, 0x1443                  # the choices of "Frequency Ratio", an option that no menu shows
HOOK, NEXT, SET_OPTION = 0x4342, 0x9898, 0x5CD3  # a call that runs after the defaults are loaded, where it went, the BIOS's own "set option"


def own_defaults(old):
    """a loop of 30 bytes that sets each entry of DEFAULTS, and the call that runs it"""
    table = CAVE + 30
    end = table + 3 * len(DEFAULTS)

    def to(at, where):
        return struct.pack('<H', (where - (at + 3)) & 0xFFFF)

    c = b'\xbe' + struct.pack('<H', table)              # mov si,table
    loop = CAVE + len(c)
    c += b'\x2e\x8b\x14'                                # mov dx,[cs:si]
    c += b'\x2e\x0f\xb6\x44\x02'                        # movzx ax,byte [cs:si+2]
    c += b'\x56\x51'                                    # push si, push cx
    c += b'\xe8' + to(CAVE + len(c), SET_OPTION)        # call set option
    c += b'\x59\x5e'                                    # pop cx, pop si
    c += b'\x83\xc6\x03'                                # add si,3
    c += b'\x81\xfe' + struct.pack('<H', end)           # cmp si,end
    c += b'\x72' + struct.pack('<b', loop - (CAVE + len(c) + 2))    # jb loop
    c += b'\xe9' + to(CAVE + len(c), NEXT)              # jmp to what was called here before
    assert len(c) <= 30
    c += b'\x90' * (30 - len(c)) + b''.join(struct.pack('<HB', n, v) for n, v in DEFAULTS)
    assert CAVE + len(c) <= CAVE_END
    return [(CAVE, old[CAVE:CAVE + len(c)], c), (HOOK, b'\xe8' + to(HOOK, NEXT), b'\xe8' + to(HOOK, CAVE))]


def sums(b):
    n = len(b)
    return sum(b), sum(struct.unpack('<%dH' % (n // 2), b)), sum(struct.unpack('<%dI' % (n // 4), b)) & 0xFFFFFFFF


def fill(chip, new, room):
    """new bytes for the record's place, with the free tail filled so that all three sums of the image stay the same"""
    start = RECORD + 0x18
    first = (start + len(new) + 3) & ~3
    last = (start + room) & ~3
    x = bytearray(chip)
    x[start:start + room] = new + b'\0' * (room - len(new))
    want = sums(bytes(chip))
    d8, d16, d32 = [a - b for a, b in zip(want, sums(bytes(x)))]
    count = (last - first) // 4
    most = 255 * count
    # how much has to go into the 1st, 2nd, 3rd and 4th byte of the free double words
    odd = (d16 - d8) // 255
    even = d8 - odd
    if (d16 - d8) % 255 == 0:
        for b3 in range(0, min(odd, most) + 1):
            q = (d32 - even - 256 * odd - (2 ** 24 - 256) * b3) % (1 << 32)
            for q in (q, q + (1 << 32), q + (2 << 32)):
                if q % 65535:
                    continue
                b2 = q // 65535
                lanes = (even - b2, odd - b3, b2, b3)
                if all(0 <= v <= most for v in lanes):
                    for lane, v in enumerate(lanes):
                        for i in range(count):
                            part = min(255, v)
                            x[first + 4 * i + lane] = part
                            v -= part
                    assert sums(bytes(x)) == want
                    return bytes(x[start:start + room])
    sys.exit('The sums of the image cannot be kept. Nothing was made.')


def unlock(image):
    """image: Acer's BB2-113.WPH, or a chip copy with BIOS 1.13. Returns the same length."""
    chip = bytearray(image[:CHIP])
    head = chip[RECORD:RECORD + 0x18]
    body = bytes(chip[RECORD + 0x18:RECORD + RECORD_SIZE])
    if head[8:12] != b'_T00' or struct.unpack_from('<II', body, 4) != (PACKED, UNPACKED):
        sys.exit('This is not BIOS 1.13 of the Aspire 8730G (board BB2) with Acer\'s own Setup menus.')
    menus = bytearray(lh5.lh5_decode(body[12:12 + PACKED], UNPACKED))
    for place, old, new in EDITS + own_defaults(bytes(menus[4:])):
        assert len(old) == len(new)
        if menus[4 + place:4 + place + len(old)] != old:
            sys.exit('The Setup menus are not the ones of Acer\'s 1.13 at %04X. Nothing was made.' % place)
        menus[4 + place:4 + place + len(new)] = new
    packed = lh5enc.encode(bytes(menus), None)
    assert len(packed) <= PACKED and lh5.lh5_decode(packed, UNPACKED) == menus
    body = fill(chip, body[:12] + packed, len(body))
    chip[RECORD + 0x18:RECORD + RECORD_SIZE] = body
    chip[RECORD + 3] = -sum(body) & 0xFF                # the record's own checksum
    return bytes(chip) + image[CHIP:]


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], 'rb') as f:
        out = unlock(f.read())
    with open(sys.argv[2], 'wb') as f:
        f.write(out)
    print(sys.argv[2], hashlib.md5(out).hexdigest())
