#!/usr/bin/env python3
"""phoenix_menu.py FOLDER   prints the Setup menus of a Phoenix TrustedCore BIOS as a tree, hidden entries too.

FOLDER is what phoenix_extract.py made. For each option it shows the number the BIOS keeps it under and its choices.
Being in the list doesn't mean that the option shows on the screen, that this board has the part, or that it is safe to change.
It only reads. Python 3.6 or later.
"""
import glob
import os
import struct
import sys


class Setup:
    def __init__(self, folder):
        found = {}
        for part in ('T00', 'S00'):
            f = glob.glob(os.path.join(glob.escape(folder), '*__%s.bin' % part))
            if not f:
                sys.exit('No _%s module in %s. Run phoenix_extract.py first.' % (part, folder))
            with open(f[0], 'rb') as h:
                found[part] = h.read()
        self.body, self.texts = found['T00'][4:], found['S00']

    def word(self, o):
        return struct.unpack_from('<H', self.body, o)[0] if o + 2 <= len(self.body) else 0

    def text(self, t):
        if t + 0x22 > len(self.texts):
            return '?'
        o = struct.unpack_from('<H', self.texts, 0x20 + t)[0] + 0x20
        s = self.texts[o:self.texts.find(b'\0', o)].decode('cp437').replace('\r', ' ').replace('\n', ' ').strip(' :')
        return s if s.isascii() and s.isprintable() else ''        # the rest are placeholders

    def rows(self, p):
        """a menu is a list of (item, its sub-menu or 0), closed by 0, 0"""
        out = []
        while p + 4 <= len(self.body) and (self.word(p) or self.word(p + 2)):
            out.append((self.word(p), self.word(p + 2)))
            p += 4
        return out

    def item(self, i):
        """type, name, number, choices"""
        kind, size = self.body[i], self.body[i + 1]
        w = [self.word(i + k) for k in range(2, size - 1, 2)]
        name = self.text(w[0]) if w else ''
        if kind == 0 and len(w) >= 8:
            n = [self.text(t) for t in w[7:]]
            return kind, name, w[6], n
        return kind, name, None, []

    def main(self):
        """the list that holds the tabs: the first one with "Main" and "Exit" in it"""
        for p in range(0x20, 0x800, 2):
            r = self.rows(p)
            if 3 <= len(r) <= 12 and all(s and i + 2 < len(self.body) for i, s in r):
                names = [self.item(i)[1] for i, _ in r]
                if 'Main' in names and 'Exit' in names:
                    return p
        sys.exit('The list of tabs was not found.')

    def show(self, p, depth=0, seen=()):
        for i, sub in self.rows(p):
            if i + 2 >= len(self.body):
                continue
            kind, name, number, choices = self.item(i)
            if name:
                line = '    ' * depth + name
                if number is not None:
                    line += '   [%03x]   %s' % (number, ' / '.join(c for c in choices if c))
                print(line)
            if sub and kind in (0x10, 0x11) and sub not in seen and depth < 6:
                self.show(sub, depth + 1, seen + (sub,))


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    s = Setup(sys.argv[1])
    s.show(s.main())
