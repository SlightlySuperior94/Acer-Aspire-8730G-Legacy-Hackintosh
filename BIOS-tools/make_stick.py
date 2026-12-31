#!/usr/bin/env python3
"""make_stick.py ACER-PACKAGE [FOLDER]

Makes the files of the BIOS stick for the Acer Aspire 8730G, from Acer's own BIOS 1.13 package that you downloaded yourself.

ACER-PACKAGE: the .zip from Acer's support page, or the folder it was unpacked to.
FOLDER: where the finished files go (default: "8730G BIOS stick" beside this script). Copy what is in it onto a FreeDOS 1.3 LiteUSB stick.

Nothing of Acer's is in this project, so this takes four files out of the package and checks each one. The two BIOS files it makes are compared
with the ones that were flashed on a real 8730G: if a single byte is different it stops. It changes nothing on this computer besides FOLDER.
Python 3.6 or later, on a Mac, Windows or Linux.
"""
import hashlib
import io
import os
import struct
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from setup_unlock import unlock  # noqa: E402

WANTED = {                                       # by content, whatever the package calls them
    '2015ab0b86d13a83bee1e10b5cbcd3eb': ('BB2-113.WPH', "Acer's BIOS 1.13"),
    '09c44a9af27b4783a9297fbf323ee253': ('PHLASH16.EXE', "the DOS flash tool"),
    '4f2ea2bdf82d8cca1a13bc8faff2f7f1': ('ACERACDC.EXE', "the charger and battery check"),
}
UNLOCKED, STOCK = '4fb692cf445ae3e83206d2c64c6232a3', '8d7d2f45e9069ac9827db216ae62325f'
OURS = ('BACKUP.BAT', 'CHECK.COM', 'FDAUTO.BAT', 'FDCONFIG.SYS', 'FLASH.BAT', 'READCHIP.COM', 'README.TXT', 'UNDO.BAT')
SIZES = range(8 << 10, 4 << 20)

LIST = 0x200000 + 0xA4C                          # in a .WPH, behind the image: the blocks the flash tool writes
SETUP_ONLY = (0x5000, 0xD0000, 0xFFED0000, 0x220000)         # length, place in the file, address, kind


def md5(b):
    return hashlib.md5(b).hexdigest()


def look(b, name, found, depth=0):
    """b: one file. Remembers the wanted ones, and looks into zip files."""
    key = md5(b)
    if key in WANTED:
        found.setdefault(key, b)
    elif depth < 3 and b[:4] == b'PK\x03\x04' and zipfile.is_zipfile(io.BytesIO(b)):
        with zipfile.ZipFile(io.BytesIO(b)) as z:
            for i in z.infolist():
                if not i.is_dir() and (i.file_size in SIZES or i.filename.lower().endswith('.zip')) and i.file_size < 256 << 20:
                    look(z.read(i), i.filename, found, depth + 1)


def collect(path):
    found = {}
    names = [path]
    if os.path.isdir(path):
        names = [os.path.join(d, f) for d, _, files in os.walk(path) for f in files]
    for n in names:
        if os.path.isfile(n) and (os.path.getsize(n) in SIZES or n.lower().endswith('.zip')) and os.path.getsize(n) < 256 << 20:
            with open(n, 'rb') as f:
                look(f.read(), n, found)
    return found


def setup_only(wph):
    """Acer's list names all 30 blocks of 64 KB. This leaves one entry in it, the 20 KB at D0000 that hold the Setup menus."""
    w = bytearray(wph)
    rows = []
    o = LIST
    while struct.unpack_from('<I', w, o)[0]:
        rows.append(struct.unpack_from('<4I', w, o))
        o += 16
    if len(rows) != 30 or rows[12] != (0x10000, 0xD0000, 0xFFED0000, 0x220000):
        sys.exit('The list of blocks in BB2-113.WPH is not the expected one. Nothing was made.')
    w[LIST:o] = bytes(o - LIST)
    struct.pack_into('<4I', w, LIST, *SETUP_ONLY)
    return bytes(w)


def main(argv):
    if not 1 <= len(argv) <= 2 or argv[0] in ('-h', '--help'):
        sys.exit(__doc__)
    if not os.path.exists(argv[0]):
        sys.exit('There is no file or folder %s' % argv[0])
    out = argv[1] if len(argv) == 2 else os.path.join(HERE, '8730G BIOS stick')
    found = collect(argv[0])
    missing = ['  %s (%s), md5 %s' % (n, what, k) for k, (n, what) in WANTED.items() if k not in found]
    if missing:
        sys.exit("Not found in that package, or a different version:\n%s\nIt has to be Acer's BIOS 1.13 for the Aspire 8730G." % '\n'.join(missing))
    files = {name: found[k] for k, (name, _) in WANTED.items()}
    print('Making the unlocked BIOS. This can take a minute on an older computer.')
    whole = files['BB2-113.WPH']
    files['BB2-113.WPH'], files['BB2-113U.WPH'] = setup_only(whole), setup_only(unlock(whole))
    if md5(files['BB2-113.WPH']) != STOCK or md5(files['BB2-113U.WPH']) != UNLOCKED:
        sys.exit('The result is not the file that was proven on a real laptop. Nothing was made, so please report this.')
    for n in OURS:
        with open(os.path.join(HERE, 'stick', n), 'rb') as f:
            files[n] = f.read()
    os.makedirs(out, exist_ok=True)
    for n, b in files.items():
        with open(os.path.join(out, n), 'wb') as f:
            f.write(b)
        with open(os.path.join(out, n), 'rb') as f:
            if f.read() != b:
                sys.exit('%s was not written right. Is the disk full?' % n)
    print('Done: %d files in "%s".\nAll of them are the expected ones. Now copy them onto the FreeDOS stick, see the guide.' % (len(files), out))


if __name__ == '__main__':
    main(sys.argv[1:])
