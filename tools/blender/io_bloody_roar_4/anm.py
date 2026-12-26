"""Reads and writes Bloody Roar 4 animations (.anm): RenderWare skeleton animations, normal and packed.

An animation has one track for each bone, in the order of the model's skeleton. Works without Blender."""
import struct

ANIMATION = 0x1B
NORMAL, PACKED = 1, 2


def _small(value):
    """The packed form's own 16 bit number: sign, 4 bits of exponent, 11 of fraction."""
    if value & 0x7FFF == 0:
        return 0.0
    bits = (value & 0x8000) << 16 | ((value >> 11 & 15) + 112) << 23 | (value & 0x7FF) << 12
    return struct.unpack('<f', struct.pack('<I', bits))[0]


def _to_small(value):
    bits = struct.unpack('<I', struct.pack('<f', value))[0]
    power = (bits >> 23 & 0xFF) - 112
    fraction = (bits & 0x7FFFFF) + 0x800 >> 12
    if fraction > 0x7FF:
        power, fraction = power + 1, 0
    if power < 0:
        return 0
    if power > 15:
        power, fraction = 15, 0x7FF
    return bits >> 16 & 0x8000 | power << 11 | fraction


class Animation:
    """tracks: for each bone a list of (seconds, (x, y, z, w), (x, y, z)): turn and place."""

    def __init__(self, tracks=None, length=0.0, kind=NORMAL, version=0x1400FFFF, flags=0):
        self.tracks, self.length, self.kind, self.version, self.flags = tracks or [], length, kind, version, flags

    @classmethod
    def read(cls, data):
        chunk, size, version = struct.unpack_from('<3I', data)
        if chunk != ANIMATION:
            raise ValueError('not an animation')
        _, kind, count, flags, length = struct.unpack_from('<4If', data, 12)
        if kind not in (NORMAL, PACKED):
            raise ValueError('unknown kind of animation: %d' % kind)
        step, at, keys = 36 if kind == NORMAL else 22, 32, []
        if kind == PACKED:
            offset, scale = struct.unpack_from('<3f', data, at + step * count), struct.unpack_from('<3f', data, at + step * count + 12)
        for i in range(count):
            if kind == NORMAL:
                v = struct.unpack_from('<8fI', data, at + step * i)
                keys.append((v[0], v[1:5], v[5:8], v[8]))
            else:
                v = struct.unpack_from('<f7HI', data, at + step * i)
                keys.append((v[0], tuple(_small(x) for x in v[1:5]),
                             tuple(_small(x) * s + o for x, s, o in zip(v[5:8], scale, offset)), v[8]))
        # Every key names the one before it on the same bone. The first keys, one for each bone, name nothing.
        bones = 0
        while bones < count and keys[bones][0] == 0 and (bones == 0 or keys[bones][3] == keys[0][3] or keys[bones][3] > count * 64):
            bones += 1
        owner, tracks, width = list(range(count)), [[] for _ in range(bones)], 36 if kind == NORMAL else 24
        for i, (time, turn, place, before) in enumerate(keys):
            if i >= bones:
                if before % width or before // width >= i:
                    raise ValueError('damaged animation')
                owner[i] = owner[before // width]
            tracks[owner[i]].append((time, turn, place))
        return cls(tracks, length, kind, version, flags)

    def write(self):
        """The keys in the order the game wants them: by when the key before them is reached."""
        order = sorted((track[i - 1][0] if i > 1 else i - 2, bone, i) for bone, track in enumerate(self.tracks) for i in range(len(track)))
        place_of, width, out = {}, 36 if self.kind == NORMAL else 24, b''
        if self.kind == PACKED:
            every = [k[2] for t in self.tracks for k in t]
            low = [min(p[i] for p in every) for i in range(3)]
            size = [max(p[i] for p in every) - low[i] or 1.0 for i in range(3)]
        for n, (_, bone, i) in enumerate(order):
            time, turn, place = self.tracks[bone][i]
            before = place_of[bone] * width if i else 0xE0000000
            place_of[bone] = n
            if self.kind == NORMAL:
                out += struct.pack('<8fI', time, *turn, *place, before)
            else:
                out += struct.pack('<f7HI', time, *(_to_small(v) for v in turn),
                                   *(_to_small((p - o) / s) for p, o, s in zip(place, low, size)), before)
        if self.kind == PACKED:
            out += struct.pack('<6f', *low, *size)
        head = struct.pack('<4If', 0x100, self.kind, len(order), self.flags, self.length)
        return struct.pack('<3I', ANIMATION, len(head) + len(out), self.version) + head + out
