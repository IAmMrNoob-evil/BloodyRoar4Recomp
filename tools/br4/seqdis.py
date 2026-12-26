"""Bloody Roar 4 script (.seq) disassembler.

python -I tools/br4/seqdis.py extracted/seq/game/g_title.seq [OUT.txt]

Operands: t0..t23 thread registers, o0..o23 object registers (o23 = the script's own address), literals as
numbers, text or script addresses (@xxxx), and the game's own structs: sys (0x3EE710), g32 (0x3EE140), g33,
g39, g3A, pause (0x3EFDE0), session (0x3FEED0), g3D, g3E. "a+b" is a plus an offset."""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from seqvm import VM, SCRIPT  # noqa: E402

ELF = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'game', 'SLUS_207.95')
GLOBALS = {0x30: 'sys', 0x32: 'g32', 0x33: 'g33', 0x39: 'g39', 0x3A: 'g3A', 0x3B: 'pause', 0x3C: 'session',
           0x3D: 'g3D', 0x3E: 'g3E'}
NAMES = {(0, 0): 'end', (1, 0): 'wait', (1, 2): 'thread', (1, 0x3C): 'call', (1, 0x3E): 'call_if', (1, 0x45): 'return',
         (1, 0x48): 'return_if', (1, 0x4B): 'return_if', (1, 0x50): 'switch', (4, 2): 'set', (4, 1): 'set1', (4, 6): 'add'}
# The first number of a header: 8 menus, 7 stages, 4 effects, 5 and 6 other objects.
KINDS = (4, 5, 6, 7, 8)
# Script addresses these instructions keep are data (text, tables), not code.
DATA = {(0x1E, 0x12), (0x20, 0x09), (0x1D, 0x07)}


def word(d, o):
    return struct.unpack_from('<I', d, o)[0]


def register(i):
    return 't%d' % i if i < 0x18 else 'o%d' % (i - 0x18) if i < 0x30 else GLOBALS.get(i, 'g%02X' % i)


def text_at(d, o):
    e = o
    while e < len(d) and 0x20 <= d[e] < 0x7F:
        e += 1
    if e - o >= 2 and e < len(d) and d[e] == 0:
        return d[o:e].decode('ascii')
    return None


def number(d, v):
    s = v - (1 << 32) if v >> 31 else v
    if -0x10000 < s < 0x10000:
        return str(s)
    f = struct.unpack('<f', struct.pack('<I', v))[0]
    if 1e-4 < abs(f) < 1e7:
        return '%gf' % f
    return '0x%X' % v


def operands(d, o, end):
    """Reads operands the way 0x1F4340 / 0x1F4500 do, as long as they fit exactly in the instruction."""
    def one(desc, at):
        i = desc & 0x3F
        if desc & 0x40:
            return (register(i) if i != 0x3F else '@') + '+%#x' % word(d, at + 4), at + 8, True
        if desc & 0x80:
            w = word(d, at + 4)
            return '%s+%s%+d' % (register(i), register(w & 0xFFFF), struct.unpack('<h', d[at + 6:at + 8])[0]), at + 8, True
        if i == 0x3F or i in (0x31, 0x34, 0x35, 0x36, 0x37, 0x38):
            return number(d, word(d, at + 4)), at + 8, True
        return register(i), at, False

    tries = []
    for first in (2, 3):
        out, at, desc, moved = [], o, d[o + first], False
        ok = True
        while True:
            if at + 8 > len(d) + 4:
                ok = False
                break
            try:
                t, new, wide = one(desc, at)
            except struct.error:
                ok = False
                break
            out.append(t)
            if wide:
                at = new
                if at >= end:
                    ok = at == end
                    break
                desc = d[at]
                moved = True
            else:
                if not moved and first == 2 and len(out) == 1:
                    desc = d[o + 3]
                    continue
                at += 4
                ok = at == end
                break
        if ok:
            tries.append(out)
    return tries[0] if tries else None


def inline(d, a, b):
    out = []
    while a < b:
        t = text_at(d, a)
        if t and len(t) >= 3 and a + len(t) < b:
            out.append('"%s"' % t)
            a += (len(t) + 4) & ~3
        else:
            out.append(number(d, word(d, a)))
            a += 4
    return ' '.join(out)


class Script:
    def __init__(self, path, vm=None):
        self.data = open(path, 'rb').read()
        self.vm = vm or VM(ELF)
        d = self.data
        self.entries = []
        o = 0
        while o + 24 <= len(d) and word(d, o) in KINDS and word(d, o + 16) == 0x3201:
            self.entries.append(word(d, o + 20))
            o += 24
        self.header_end = o
        self.code = {}      # offset -> Step
        self.labels = {}    # offset -> set of reasons
        self.tables = {}    # offset of a switch table -> targets
        self.refs = {}      # data offset -> set of instruction offsets
        for i, e in enumerate(self.entries):
            self.label(e, 'entry %d' % i)
        self.walk(list(self.entries))
        self.switches()
        self.started()

    def started(self):
        """1D.0F / 1D.0E start another object: their third number is the place of a header like the first ones."""
        d = self.data
        done = set(range(0, self.header_end, 24))
        while True:
            new = set()
            for o in self.code:
                if (d[o], d[o + 1]) in ((0x1D, 0x0F), (0x1D, 0x0E)) and o + 16 <= len(d):
                    h = word(d, o + 12)
                    if h not in done and h + 24 <= len(d) and not h & 3 and word(d, h) in KINDS and self.header_end < word(d, h + 20) < len(d):
                        new.add(h)
            if not new:
                return
            for h in sorted(new):
                done.add(h)
                self.entries.append(word(d, h + 20))
                self.label(word(d, h + 20), 'entry %d (header %04x)' % (len(self.entries) - 1, h))
                self.walk([word(d, h + 20)])
            self.switches()

    def label(self, o, why):
        self.labels.setdefault(o, set()).add(why)

    def walk(self, todo):
        d = self.data
        while todo:
            o = todo.pop()
            if o in self.code or o + 4 > len(d) or o & 3:
                continue
            s = self.code[o] = self.vm.step(d, o)
            key = d[o], d[o + 1]
            for n in s.next:
                todo.append(n)
            for where, n in s.stores:
                if key in DATA:
                    self.refs.setdefault(n, set()).add(o)
                else:
                    todo.append(n)

    def switches(self):
        d = self.data
        done = set()
        while True:
            new = [o for o in self.code if (d[o], d[o + 1]) == (1, 0x50) and o not in done]
            if not new:
                break
            for o in new:
                done.add(o)
                found = re.search(r'\+0x(1[0-9a-f]{7})\]\)$', ' '.join(self.code[o].other))
                if not found:
                    continue
                base = int(found.group(1), 16) - SCRIPT
                table, limit, at = [], len(d), base
                while at < limit:
                    t = word(d, at)
                    if t >= len(d) or t & 3 or t < self.header_end or (at in self.code and at != base):
                        break
                    table.append(t)
                    if t > at:
                        limit = min(limit, t)
                    at += 4
                self.tables[base] = table
                self.walk(list(table))

    def length(self, o):
        """Where the instruction ends: the nearest following position it can go on to, else the next known one."""
        s = self.code[o]
        kept = [] if (self.data[o], self.data[o + 1]) in DATA else [n for _, n in s.stores]
        ahead = [n for n in list(s.next) + kept if n > o and n - o <= 0x80]
        return min(ahead) if ahead else None

    def listing(self):
        d = self.data
        code = self.code
        order = sorted(code)
        for o in order:
            s = code[o]
            end = self.length(o)
            for n in s.next | {n for _, n in s.stores}:
                if n != end:
                    self.label(n, 'from %04x' % o)
        for base, table in self.tables.items():
            for i, t in enumerate(table):
                self.label(t, 'case %d of %04x' % (i, base))
        out = []
        at = 0
        pos = sorted(set(order) | set(self.tables))
        covered = self.header_end
        for o in pos:
            if o > covered:
                out += self.raw(covered, o)
            if o in self.tables:
                out.append('%05x: table %s' % (o, ' '.join('@%04x' % t for t in self.tables[o])))
                covered = max(covered, o + 4 * len(self.tables[o]))
                if o not in code:
                    continue
            s = code[o]
            if o in self.labels:
                out.append('')
                out.append('@%04x:   ; %s' % (o, ', '.join(sorted(self.labels[o])[:6])))
            end = self.length(o)
            key = d[o], d[o + 1]
            stop = end if end else o + 4
            if end is None and key in ((1, 0x3C), (1, 0x01)):
                stop = o + 4
            ops = operands(d, o, stop) if end else None
            jumps = sorted(n for n in s.next | {n for _, n in s.stores} if n != end)
            name = NAMES.get(key, '%02x.%02x' % key)
            line = '%05x: %-10s' % (o, name)
            if ops is not None:
                line += ' ' + ', '.join(ops)
            elif stop - o > 4:
                line += ' ' + ' '.join('%02x' % b for b in d[o + 2:o + 4]) + ' | ' + inline(d, o + 4, stop)
            elif d[o + 2] or d[o + 3]:
                line += ' %02x %02x' % (d[o + 2], d[o + 3])
            if jumps:
                line += '  -> ' + ' '.join('@%04x' % j for j in jumps)
            for j in range(o + 4, stop, 4):
                w = word(d, j)
                if self.header_end < w < len(d) - 2:
                    t = text_at(d, w)
                    if t:
                        line += '  "%s"' % t
            if s.exhausted:
                line += '  ; not fully explored'
            if key == (0x1D, 0x07) or key == (0x1E, 0x12):
                pass
            out.append(line)
            covered = max(covered, stop)
        if covered < len(d):
            out += self.raw(covered, len(d))
        return out

    def raw(self, a, b):
        """Bytes no instruction reached: text or tables."""
        d = self.data
        out = []
        o = a
        while o < b:
            t = text_at(d, o)
            if t:
                refs = self.refs.get(o)
                out.append('%05x: text "%s"' % (o, t))
                o += (len(t) + 4) & ~3
                continue
            row = []
            start = o
            while o < b and len(row) < 8 and not text_at(d, o):
                row.append(number(d, word(d, o)) if o + 4 <= len(d) else '?')
                o += 4
            out.append('%05x: data %s' % (start, ' '.join(row)))
        return out


if __name__ == '__main__':
    script = Script(sys.argv[1])
    lines = script.listing()
    if len(sys.argv) > 2:
        open(sys.argv[2], 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
        print('%d instructions, %d tables, %d lines' % (len(script.code), len(script.tables), len(lines)))
    else:
        print('\n'.join(lines))
