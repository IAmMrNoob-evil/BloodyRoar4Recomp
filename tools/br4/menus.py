"""Finds the list menus in a script: loops with a cursor variable moved by up/down and a confirm handler.
usage: menus.py FILE.seq"""
import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from seqdis import Script, word

def V(w): return w - 0x7FFFFF00 if w >= 0x7FFFFF00 and w < 0x80000000 else None

def routine(s, start):
    """Instructions reachable from start without following calls, until return/end."""
    seen, todo = set(), [start]
    while todo:
        o = todo.pop()
        if o in seen or o not in s.code: continue
        seen.add(o)
        st = s.code[o]; key = s.data[o], s.data[o+1]
        if key in ((1, 0x3C), (1, 0x3E)):
            todo.append(o + 8)
            continue
        todo += list(st.next)
    return sorted(seen)

if __name__ == '__main__':
    s = Script(sys.argv[1]); d = s.data
    calls = {}
    for o in s.code:
        if (d[o], d[o+1]) in ((1, 0x3C), (1, 0x3E)):
            calls.setdefault(word(d, o+4), []).append(o)
    for down in sorted(s.code):
        if d[down:down+4] == b'\x23\x01\0\0' and word(d, down+4) == 1 and V(word(d, down+8)) is not None:
            cur = V(word(d, down+8))
            ups = [u for u in s.code if d[u:u+4] == b'\x23\x02\0\0' and word(d, u+4) == 1 and V(word(d, u+8)) == cur and 0 < down - u < 0x200]
            if not ups: continue
            up = max(ups)
            wrap = [o for o in routine(s, down) if d[o:o+4] == b'\x22\x06\0\0'][:1]
            last = [ (V(word(d,o+8)), word(d,o+8)) for o in wrap]
            loop = calls.get(down), calls.get(up)
            # confirm: next call_if after down's
            conf = None
            if loop[0]:
                later = sorted(o for o in s.code if (d[o], d[o+1]) == (1, 0x3E) and o > loop[0][0])
                conf = word(d, later[0]+4) if later else None
            chain = [(word(d,o+8), hex(word(d,o+4))) for o in routine(s, conf) if d[o:o+4] == b'\x22\x01\0\0' and V(word(d,o+12)) == cur] if conf else []
            draws = [hex(word(d, o+4)) for r in [routine(s, down)] for o in r if (d[o], d[o+1]) == (1, 0x3C)]
            print('down %05x up %05x cursor v%02x last %s callers %s/%s confirm %s %s draw %s' % (down, up, cur, ['v%02x'%l[0] if l[0] is not None else l[1] for l in last],
                  [hex(x) for x in loop[1] or []], [hex(x) for x in loop[0] or []], hex(conf) if conf else None, chain, draws))
