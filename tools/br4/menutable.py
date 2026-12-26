"""Describes every list menu of a script: loop, cursor code, confirm targets, highlight blocks and the rows' pieces.
usage: menutable.py FILE.seq [-v]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from seqdis import Script, word, text_at

def V(w): return w - 0x7FFFFF00 if 0x7FFFFF00 <= w < 0x80000000 else None

class Menus:
    def __init__(self, path):
        self.s = Script(path); self.d = self.s.data
        d = self.d
        self.key = lambda o: (d[o], d[o + 1])
        self.text, self.parent, self.made, self.pos = {}, {}, {}, {}
        order = sorted(self.s.code)
        self.order = order

    def flow(self, start, calls=False):
        seen, todo, out = set(), [start], []
        while todo:
            o = todo.pop(0)
            if o in seen or o not in self.s.code: continue
            seen.add(o); out.append(o)
            if self.key(o) in ((1, 0x3C), (1, 0x3E)):
                todo.append(o + 8)
                if calls: todo.append(word(self.d, o + 4))
            else: todo += sorted(self.s.code[o].next)
        return sorted(out)

    def switches(self, start):
        """(switch offset, variable, cases) reached from start without calls."""
        out = []
        fl = self.flow(start)
        for i, o in enumerate(fl):
            if self.key(o) == (1, 0x50):
                prev = max((p for p in fl if p < o), default=None)
                var = V(word(self.d, prev + 4)) if prev is not None and self.key(prev) == (0x1D, 0x11) else None
                n = word(self.d, o + 4)
                table = [t for t in self.s.tables.get(o + 8, [])][:n]
                out.append((o, var, table))
        return out

    def ops(self, start):
        """Straight-line instructions from start up to a return/jump/switch."""
        out, o = [], start
        while o in self.s.code:
            k = self.key(o)
            out.append(o)
            if k in ((1, 0x45), (1, 0x32), (1, 0x50), (0, 1), (0, 0)): break
            e = self.s.length(o)
            if not e: break
            o = e
        return out

    def loops(self):
        d = self.d
        found = []
        for o in self.order:
            if self.key(o) != (1, 0x3E): continue
            t = word(d, o + 4)
            if t in self.s.code and d[t:t + 4] in (b'\x23\x02\0\0',) and word(d, t + 4) == 1:
                found.append((o, t, V(word(d, t + 8))))
        return found

    def elements(self, near, reach=0x3000):
        """What the create code says about each variable's element: picture, text, parent. The nearest one after `near`."""
        d = self.d
        info = {}
        prev = None
        for o in self.order:
            k = self.key(o)
            if k == (0x1E, 0) and d[o + 2] == 1:
                prev = (o, [word(d, o + 4 + 4 * i) for i in range(4)])
            elif k == (0x23, 0) and word(d, o + 4) == 0x7FFFFF10 and prev and o - prev[0] == 20:
                info.setdefault(V(word(d, o + 8)), []).append((o, 'new', prev[1]))
            elif k == (0x1E, 8): info.setdefault(V(word(d, o + 4)), []).append((o, 'parent', V(word(d, o + 8))))
            elif k == (0x1E, 0x12) and d[o + 2] == 2:
                info.setdefault(V(word(d, o + 4)), []).append((o, 'text', text_at(d, o + 8 + 4) or text_at(d, o + 8)))
        return info

def name(menus, o):
    d = menus.d
    k = menus.key(o)
    e = menus.s.length(o) or o + 4
    return '%02x.%02x.%02x ' % (k[0], k[1], d[o + 2]) + ' '.join(('v%02X' % V(w)) if V(w) is not None else ('%d' % w if w < 0x10000 else hex(w)) for w in (word(d, a) for a in range(o + 4, e, 4)))

if __name__ == '__main__':
    m = Menus(sys.argv[1]); d = m.d; verbose = '-v' in sys.argv
    info = m.elements(0)
    entries = sorted(m.s.entries)
    for call, up, cur in m.loops():
        entry = max([e for e in entries if e <= call], default=0)
        end = min([e for e in entries if e > call], default=len(d))
        loopcalls = [(o, word(d, o + 4)) for o in m.order if call <= o <= call + 0x60 and m.key(o) == (1, 0x3E)]
        before = [(o, word(d, o + 4)) for o in m.order if call - 0x60 <= o < call and m.key(o) == (1, 0x3C)]
        print('\n== loop call %05x entry %05x..%05x (#%s) up %05x cursor v%02X' % (call, entry, end, m.s.entries.index(entry) if entry in m.s.entries else '?', up, cur or 0))
        print('   call_ifs', [('%05x' % a, '%05x' % b) for a, b in loopcalls], 'before', [('%05x' % a, '%05x' % b) for a, b in before])
        for a, target in loopcalls[2:3]:
            print('   confirm', [(word(d, o + 8), '%05x' % word(d, o + 4)) for o in m.flow(target) if d[o:o + 4] == b'\x22\x01\0\0' and V(word(d, o + 12)) == cur])
        seen = set()
        for o in m.order:
            if entry <= o < end and m.key(o) == (1, 0x3C):
                t = word(d, o + 4)
                if t in seen or not entry <= t < end: continue
                seen.add(t)
                for sw, var, table in m.switches(t):
                    if var != cur: continue
                    print('   func %05x switch %05x n=%d' % (t, sw, len(table)))
                    for i, c in enumerate(table):
                        ops = [name(m, x) for x in m.ops(c)]
                        vs = [w for x in m.ops(c) for w in [V(word(d, x + 4))] if w is not None and m.key(x)[0] in (0x21,)]
                        labels = [t2 for v in vs for (at, what, t2) in info.get(v, []) if what == 'text' and entry <= at < end and t2]
                        print('     %d @%05x %s %s' % (i, c, sorted(set(labels)), ops if verbose else ''))
