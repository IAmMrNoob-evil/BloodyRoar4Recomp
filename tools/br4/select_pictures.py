"""Saves the pictures of character select as PNG, for painting on: big, small and name of each fighter.
usage: python -I tools/br4/select_pictures.py [OUT folder, default extracted/select]"""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fpk  # noqa: E402
import txd  # noqa: E402

ROOT = os.path.join(HERE, '..', '..')
# fighter: big picture, name, place of the small one in cselwin.png (56x76 each)
FIGHTERS = {
    'nagi': ('csel_fnag', 'nag', 0, 0), 'yugo': ('csel_fyug', 'yug', 56, 0), 'bakuryu': ('csel_fbak', 'bak', 112, 0),
    'gado': ('csel_fgad2', 'gad', 168, 0), 'shenlong': ('csel_fshe', 'she', 336, 76), 'stun': ('csel_fstu', 'stu', 280, 0),
    'uriko': ('csel_fuli', 'uri', 336, 0), 'alice': ('csel_fali', 'ali', 392, 0), 'xion': ('csel_fxio', 'xio', 448, 0),
    'ryoho_mana': ('csel_frma', 'ryo_man', 0, 76), 'busuzima': ('csel_fbus', 'bus', 56, 76), 'long': ('csel_flon', 'lon', 112, 76),
    'shina': ('csel_fmar', 'shi', 168, 76), 'ryoho_dragon': ('csel_fdra', 'ryo_dra', 224, 0), 'uranus': ('csel_fura', 'ura', 224, 76),
    'kohryu': ('csel_fkou', 'koh', 280, 76), 'jenny': ('csel_fjen', 'jen', 392, 76), 'reiji': ('csel_frei', 'rei', 448, 76),
}


def save(path, width, height, pixels):
    rows = b''.join(b'\0' + b''.join(bytes(p) for p in pixels[y * width:(y + 1) * width]) for y in range(height))
    part = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as out:
        out.write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)) +
                  part(b'IDAT', zlib.compress(rows, 9)) + part(b'IEND', b''))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'extracted', 'select')
    data = open(os.path.join(ROOT, 'game', 'FPACK', 'GAME', '0001.FPK'), 'rb').read()
    name, contents = next((n, c) for n, c in files(data) if n.endswith('1002_ps2.txd'))
    pictures = {p[0]: p for p in txd.pictures(contents)}

    def pixels(which):
        picture = pictures[which + '.png']
        return picture[1], picture[2], [(r, g, b, min(255, a * 255 // 128)) for r, g, b, a in txd.decode(contents, picture)]

    grid = pixels('cselwin')
    for folder in ('big', 'small', 'name'):
        os.makedirs(os.path.join(out, folder), exist_ok=True)
    for fighter, (big, title, u, v) in FIGHTERS.items():
        save(os.path.join(out, 'big', fighter + '.png'), *pixels(big))
        save(os.path.join(out, 'name', fighter + '.png'), *pixels(title))
        save(os.path.join(out, 'small', fighter + '.png'), 56, 76, [grid[2][(v + y) * grid[0] + u + x] for y in range(76) for x in range(56)])
    print('%d pictures in %s' % (3 * len(FIGHTERS), os.path.normpath(out)))


def files(data):
    for name, offset, packed, size in fpk.entries(data):
        yield name, fpk.decompress(data[offset:offset + packed], size)


main()
