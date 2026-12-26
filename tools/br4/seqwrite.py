"""Saves what you changed in the text of seqread.py into a stage's script.

python -I tools/br4/seqwrite.py extracted/files/stg/008/0000.seq MY_STAGE.txt NEW.seq

The first file is the one the text was made from, and stays as it is. You can change numbers, colors and the wall types
SOLID, BREAKABLE and UNTOUCHABLE. Lines and names have to stay: this puts new numbers in the places of the old ones,
it does not make new commands. Comments behind // and empty lines do not matter."""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from seqread import MARK, Reader, WALLS, plain  # noqa: E402


class Wrong(Exception):
    pass


def bare(line):
    return ' '.join(line.split('//')[0].split())


def pack(kind, text):
    """The bytes of a number, kept the way the game wants it there."""
    try:
        if kind == 'type':
            known = {name: v for v, name in WALLS.items()}
            return struct.pack('<I', known[text] if text in known else int(text, 0))
        if kind == 'rgb':
            if not re.fullmatch('#[0-9a-fA-F]{6}', text):
                raise ValueError
            return bytes.fromhex(text[1:])  # red, green, blue; the fourth byte stays
        if kind in ('f', 'F'):
            return struct.pack('<f', float(text) * (100 if kind == 'F' else 1))
        if kind == 'cm':
            return struct.pack('<i', round(float(text) * 100))
        v = int(text, 0)
        return struct.pack('<h', v) if kind == 'h' else struct.pack('<I', v & 0xFFFFFFFF)
    except (ValueError, KeyError, struct.error):
        want = {'type': 'SOLID, BREAKABLE or UNTOUCHABLE', 'rgb': 'a color like #ff8000', 'h': 'a whole number from -32768 to 32767',
                'n': 'a whole number'}.get(kind, 'a number')
        raise Wrong('"%s" does not fit there, it has to be %s' % (text, want))


def write(source, text):
    """The new script, and a list of what changed."""
    reader = Reader(source)
    reader.read()
    new, changes = bytearray(reader.data), []
    old = [l for l in reader.marked if bare(plain(l))]
    mine = [(i + 1, bare(l)) for i, l in enumerate(text.splitlines()) if bare(l)]
    for (row, line), marked in zip(mine, old):
        cut = marked if '//' not in plain(marked) else marked.split('//')[0]
        if line == bare(plain(cut)):
            continue
        cut = ' '.join(cut.split())
        shape, at = '', 0
        spots = list(MARK.finditer(cut))
        for m in spots:
            shape += re.escape(cut[at:m.start()]) + r'([^\s,()]+)'
            at = m.end()
        found = re.fullmatch(shape + re.escape(cut[at:]), line)
        if not found:
            raise Wrong('line %d: "%s" was "%s". Only its numbers can change.' % (row, line, plain(cut)))
        for m, value in zip(spots, found.groups()):
            if value != m[3]:
                try:
                    b = pack(m[2], value)
                except Wrong as e:
                    raise Wrong('line %d: %s' % (row, e))
                o = int(m[1], 16)
                new[o:o + len(b)] = b
                changes.append('line %d: %s -> %s   (%s)' % (row, m[3], value, line))
    if len(mine) != len(old):
        raise Wrong('there are %d lines, the script has %d: lines cannot be added or taken away' % (len(mine), len(old)))
    return bytes(new), changes


if __name__ == '__main__':
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    source, text, out = sys.argv[1:]
    if os.path.abspath(source) == os.path.abspath(out):
        sys.exit('Give the new script another name, the text only fits the old one.')
    try:
        data, changes = write(source, open(text, encoding='utf-8').read())
    except Wrong as e:
        sys.exit('Nothing saved. %s\nIf you did not touch that line, the text is from another seqread.py: make a new one.' % e)
    if os.path.dirname(out):
        os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, 'wb').write(data)
    print('\n'.join(changes) or 'nothing was changed')
    print('%d changes saved in %s' % (len(changes), out))
