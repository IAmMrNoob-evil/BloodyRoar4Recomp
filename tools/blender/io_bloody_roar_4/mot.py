"""Reads and writes the fight moves of Bloody Roar 4 (.mot): one file for each fighter with a few hundred numbered moves.

A move has a track for each bone it moves. A key of a turn says where the bone points (x, y, z) and how far it is
twisted (degrees); a key of a place is x, y, z. Numbers are the upper half of a normal 32 bit number, big end first.
Works without Blender."""
import struct

TIMES, PLACE, TURN = 0x40, 1, 8


def _wide(half):
    return struct.unpack('>f', struct.pack('>H', half) + b'\0\0')[0]


def _half(value):
    bits = struct.unpack('>I', struct.pack('>f', value))[0]
    return min(0xFFFF, bits + 0x8000 >> 16)


class Track:
    """kind: the game's own number, the lowest four bits say what it is. keys: (seconds, (x, y, z, twist))."""

    def __init__(self, kind, bone, keys, length):
        self.kind, self.bone, self.keys, self.length = kind, bone, keys, length

    @property
    def what(self):
        return self.kind & 0xF


class Move:
    def __init__(self, number, step, length, tracks):
        self.number, self.step, self.length, self.tracks = number, step, length, tracks

    @classmethod
    def read(cls, data, start, number=0):
        count, at, step, length = struct.unpack_from('>2I2f', data, start)
        tracks = []
        for i in range(count):
            kind, bone, keys, end, _, times, values = struct.unpack_from('>IhHf3I', data, start + at + 32 * i)
            when = struct.unpack_from('>%df' % keys, data, start + times)
            if values:
                what = [tuple(_wide(h) for h in struct.unpack_from('>4H', data, start + values + 8 * k)) for k in range(keys)]
            else:
                what = [None] * keys
            tracks.append(Track(kind, bone, list(zip(when, what)), end))
        return cls(number, step, length, tracks)

    def write(self):
        head, body = struct.pack('>2I2f', len(self.tracks), 16, self.step, self.length), b''
        place = 16 + 32 * len(self.tracks)
        for track in self.tracks:
            times = b''.join(struct.pack('>f', t) for t, _ in track.keys)
            times += bytes(-len(times) % 16)
            values = b'' if track.kind == TIMES else b''.join(struct.pack('>4H', *(_half(v) for v in k)) for _, k in track.keys)
            values += bytes(-len(values) % 16)
            head += struct.pack('>IhHf5I', track.kind, track.bone, len(track.keys), track.length, 0, place + len(body),
                                place + len(body) + len(times) if values else 0, 0, 0)
            body += times + values
        return head + body


class Moves:
    """All moves of a file. parts: the bytes of each move by its number; only changed ones are written anew."""

    def __init__(self, data):
        self.data = data
        self.first, self.count, self.table, _ = struct.unpack_from('>4I', data)
        self.places = struct.unpack_from('>%dI' % self.count, data, self.table)
        starts = sorted(set(p for p in self.places if p)) + [len(data)]
        self.parts = {i: data[p:starts[starts.index(p) + 1]] for i, p in enumerate(self.places) if p}
        self.order = sorted(self.parts, key=lambda i: self.places[i])

    def move(self, number):
        return Move.read(self.parts[number], 0, number)

    def replace(self, move):
        self.parts[move.number] = move.write()
        if move.number not in self.order:
            self.order.append(move.number)

    def write(self):
        places, body = [0] * self.count, b''
        start = self.table + 4 * self.count
        start += -start % 16
        for number in self.order:
            places[number] = start + len(body)
            part = self.parts[number]
            body += part + bytes(-len(part) % 16)
        head = struct.pack('>4I', self.first, self.count, self.table, start + len(body)) + struct.pack('>%dI' % self.count, *places)
        return head + bytes(start - len(head)) + body
