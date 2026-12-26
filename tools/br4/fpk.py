"""Bloody Roar 4 FPK archives: list, unpack (the game's own LZ, as 0x10CDA0 decodes it) and pack.

python -I tools/br4/fpk.py list FILE.FPK
python -I tools/br4/fpk.py unpack FILE.FPK OUTDIR
"""
import struct
import sys
import os


def entries(data):
    count = struct.unpack_from('<I', data, 4)[0]
    for i in range(count):
        o = 0x10 + i * 0x30
        name = data[o:o + 0x24].split(b'\0')[0].decode('latin1')
        offset, packed, size = struct.unpack_from('<3I', data, o + 0x24)
        yield name, offset, packed, size


def decompress(src, size):
    if len(src) == size:
        return bytes(src)
    out = bytearray()
    pos = 0
    bits = 0x8000

    def bit():
        nonlocal bits, pos
        if bits == 0x8000:
            bits = (src[pos] << 8) | 0x80
            pos += 1
        b = bits & 0x8000
        bits = (bits << 1) & 0xFFFF
        return 1 if b else 0

    while True:
        if bit():
            out.append(src[pos])
            pos += 1
            continue
        if not bit():
            length = bit() * 2
            length += bit()
            length += 2
            distance = 0x100 - src[pos]
            pos += 1
        else:
            hi, lo = src[pos], src[pos + 1]
            pos += 2
            distance = 0x2000 - (((hi << 8) | lo) >> 3)
            if lo & 7:
                length = (lo & 7) + 2
            else:
                n = src[pos]
                pos += 1
                if n == 0:
                    break
                length = n + 1
        start = len(out) - distance
        for k in range(length):
            out.append(out[start + k])
    return bytes(out)


def main():
    cmd, path = sys.argv[1], sys.argv[2]
    data = open(path, 'rb').read()
    for name, offset, packed, size in entries(data):
        if cmd == 'list':
            print('%-32s %8d %8d' % (name, packed, size))
        elif cmd == 'unpack':
            body = decompress(data[offset:offset + packed], size)
            assert len(body) == size, (name, len(body), size)
            target = os.path.join(sys.argv[3], name)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            open(target, 'wb').write(body)


if __name__ == '__main__':
    main()
