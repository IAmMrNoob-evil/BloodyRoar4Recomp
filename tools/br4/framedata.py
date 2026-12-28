"""The frame data of a fighter: when each attack can hit, for how long, and how long it takes.

python -I tools/br4/framedata.py nag [OUT.csv]

Reads extracted/files/chr/<fighter>/0000.seq (the actions) and the .mot files (how long each animation is).
All numbers are frames, 60 a second. Attacks only have numbers here: the game keeps no names for them."""
import csv
import os
import struct
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from seqvm import VM  # noqa: E402

PLAY = (0xDBC, 0xDD4, 0xDE4, 0xE5C)  # the pieces that play animation t2, at the same place in every fighter's file
CHR = os.path.join(ROOT, 'extracted', 'files', 'chr')


def lengths(path):
    """Animation number -> frames, from a .mot file."""
    d = open(path, 'rb').read()
    _, count, table, _ = struct.unpack_from('>4I', d)
    places = struct.unpack_from('>%dI' % count, d, table)
    return {i: round(struct.unpack_from('>f', d, p + 12)[0] * 60) for i, p in enumerate(places) if p}


class Actions:
    def __init__(self, fighter, vm=None):
        self.data = open(os.path.join(CHR, fighter, '0000.seq'), 'rb').read()
        self.vm = vm or VM(os.path.join(ROOT, 'game', 'SLUS_207.95'))
        self.known = {}
        self.animations = lengths(os.path.join(CHR, 'cmn', '0000.mot'))
        self.animations.update(lengths(os.path.join(CHR, fighter, '0000.mot')))  # its own go first
        self.table, o = [], 0x30
        while self.word(o) < len(self.data) and not self.word(o) & 3:
            self.table.append(self.word(o))
            o += 4

    def word(self, o):
        return struct.unpack_from('<I', self.data, o)[0]

    def size(self, o):
        """Length of a command; the same kind with the same operands is always as long."""
        d = self.data
        wide = d[o + 2] & 0xC0 or d[o + 2] & 0x3F >= 0x30
        key = d[o:o + 4] + (d[o + 8:o + 9] if wide else b'')
        if key not in self.known:
            ahead = sorted(n - o for n in self.vm.step(d, o).next if 0 < n - o <= 0x80)
            self.known[key] = ahead[0] if ahead else 0
        return self.known[key]

    def read(self, number):
        """What an action does if no condition sends it elsewhere."""
        out = {'action': number, 'animation': None, 'frames': None, 'hits': [], 'branches': False}
        self.t2 = self.now = 0
        self.follow(self.table[number], out, 0)
        out['waited'] = self.now
        return out

    def follow(self, o, out, deep):
        d = self.data
        for _ in range(400):
            if o + 8 > len(d):
                return
            g, n = d[o], d[o + 1]
            if (g, n) in ((0, 0), (0, 1), (1, 0x45)) or (g, n) == (0x13, 6):
                return
            if (g, n) == (1, 0):
                self.now += struct.unpack_from('<h', d, o + 2)[0]
                o += 4
                continue
            if (g, n) == (1, 0x3C):
                to = self.word(o + 4)
                if to in PLAY:
                    out['animation'], out['frames'] = self.t2, self.animations.get(self.t2)
                    out['since'] = self.now
                elif deep < 4:
                    self.follow(to, out, deep + 1)
                o += 8
                continue
            if (g, n) == (1, 0x32):
                to = self.word(o + 4)
                if to <= o:
                    return
                o = to
                continue
            if g == 1 and 0x33 <= n <= 0x3B:
                out['branches'] = True
                o += 8
                continue
            size = self.size(o)
            if not size:
                return
            if d[o:o + 4] in (b'\x04\x02\x02\x3f',):
                self.t2 = self.word(o + 4)
            if g == 0x31 and n in (4, 5, 7) and size >= 8:
                a, b = struct.unpack_from('<2h', d, o + size - (8 if n == 4 else 4))
                if n == 7:
                    out['hits'].append({'number': len(out['hits']) + 1, 'from': self.now + a, 'to': self.now + b, 'damage': None, 'blocked': None, 'parts': []})
                elif out['hits']:
                    if n == 5 and d[o + 2] == 0:
                        out['hits'][-1]['damage'], out['hits'][-1]['second'] = a, b
                    elif n == 4:
                        out['hits'][-1]['parts'].append(a)
            o += size


def rows(fighter, vm=None):
    actions, seen = Actions(fighter, vm), {}
    for i, place in enumerate(actions.table):
        if place in seen:
            seen[place]['same'].append(i)
            continue
        a = actions.read(i)
        a['same'] = []
        seen[place] = a
        a['hits'] = [h for h in a['hits'] if h['parts'] and h['damage']]
    return [a for a in seen.values() if a['hits']]


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out = csv.writer(open(sys.argv[2], 'w', newline='') if len(sys.argv) > 2 else sys.stdout)
    out.writerow(['action', 'hit', 'first frame', 'last frame', 'damage', 'second damage', 'body parts', 'animation', 'animation frames', 'frames after the last hit', 'depends on conditions'])
    for a in rows(sys.argv[1]):
        for k, h in enumerate(a['hits']):
            total = a['frames'] + a.get('since', 0) if a['frames'] else None
            after = total - h['to'] if total and k == len(a['hits']) - 1 else ''
            if after != '' and after < 0:  # the animation repeats or changes before the attack is over
                after = ''
            out.writerow([a['action'], h['number'], h['from'], h['to'], h['damage'], h.get('second'), ' '.join(map(str, h['parts'])), a['animation'], a['frames'], after, 'yes' if a['branches'] else ''])
