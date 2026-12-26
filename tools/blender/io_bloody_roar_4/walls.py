"""Reads and writes the boxes in a stage's script (stg/NNN/0000.seq) that nobody sees: what stops the fighters, where the
walls take hits, what they stand on and where the arena ends. Everything else in the file stays as it is. Works without Blender."""
import struct

WALL, HIT, FLOOR, ARENA, OTHER = 'wall', 'wall_hit', 'floor', 'arena', 'other'
KINDS = {0x140000: WALL, 0x1E0000: HIT, 0x200000: FLOOR, 0x3F0000: ARENA}
SECOND = 5                                                  # the place for the skeleton of the second floor, 0101


class Box:
    def __init__(self, at, first, bone, box, flags):
        self.at, self.second_floor, self.bone, self.flags = at, first == SECOND, bone, flags
        self.low, self.high = [v / 100 for v in box[:3]], [v / 100 for v in box[3:]]     # meters, seen from the bone
        self.kind = KINDS.get(flags & 0x3F0000, OTHER)
        self.part = {0x1000: 'A', 0x2000: 'B'}.get(flags & 0x3000, '')      # some stages have two parts


class Walls:
    def __init__(self, data):
        self.data, self.boxes = bytearray(data), []
        for at in range(0, len(data) - 36, 4):
            if data[at] != 0x14 or data[at + 1] not in (6, 7):
                continue
            slot, bone, *box = struct.unpack_from('<2h6i', data, at + 4)
            if 0 <= slot < 64 and 0 <= bone < 64 and all(abs(v) < 20000 for v in box):
                self.boxes.append(Box(at, data[at + 3], bone, box, struct.unpack_from('<I', data, at + 32)[0]))
        if not self.boxes:
            raise ValueError('no walls in it')

    def write(self):
        for b in self.boxes:
            struct.pack_into('<6i', self.data, b.at + 8, *(round(v * 100) for v in (*b.low, *b.high)))
        return bytes(self.data)
