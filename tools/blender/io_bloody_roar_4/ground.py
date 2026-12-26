"""Reads and writes the hidden floor of a stage (0100_ps2.bsp, 0101_ps2.bsp): a mesh in one piece, with a tree for finding
its triangles quickly. Raising or shrinking it did not move the fighters, so its use is not known. Works without Blender."""
import struct

from .dff import BINMESH, EXTENSION, MATERIAL, MATLIST, SECTOR, STRUCT, WORLD, Chunk

COLLISION, LEAF = 0x11D, 2


class Ground:
    """points: (x, y, z); triangles: (material, a, b, c). Y is up, in meters."""

    def __init__(self, data):
        self.parts = Chunk.read(data, 0, len(data))
        self.world = next((c for c in self.parts if c.kind == WORLD), None)
        self.sector = self.world.find(SECTOR) if self.world else None
        if not self.sector or not self.sector.plugin(COLLISION):
            raise ValueError('no ground in one piece')
        raw = self.sector.find(STRUCT).data
        self.first, count, many = struct.unpack_from('<3i', raw)
        if len(raw) != 44 + many * 28 + count * 8:
            raise ValueError('unknown kind of ground')
        self.points = [struct.unpack_from('<3f', raw, 44 + 12 * i) for i in range(many)]
        self.triangles = [struct.unpack_from('<4H', raw, 44 + many * 28 + 8 * i) for i in range(count)]
        self.materials = len(self.world.find(MATLIST).all(MATERIAL))

    def replace(self, points, triangles):
        if not triangles or len(points) > 65535 or len(triangles) > 65535:
            raise ValueError('a ground needs 1 to 65535 triangles')
        self.points, self.triangles = points, triangles
        low = [min(p[k] for p in points) for k in range(3)]
        high = [max(p[k] for p in points) for k in range(3)]
        normals = [[0.0] * 3 for _ in points]
        for _, *corners in triangles:
            a, b, c = (points[i] for i in corners)
            u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            for i in corners:
                normals[i] = [normals[i][k] + n[k] for k in range(3)]
        packed = b''
        for n in normals:
            size = sum(x * x for x in n) ** .5 or 1
            packed += struct.pack('<3bB', *(round(x / size * 127) for x in n), 0)
        old = self.sector.find(STRUCT).data
        self.sector.find(STRUCT).data = (
            struct.pack('<3i6f', self.first, len(triangles), len(points), *low, *high) + old[36:44]
            + b''.join(struct.pack('<3f', *p) for p in points) + packed + b'\xff' * 4 * len(points) + bytes(8 * len(points))
            + b''.join(struct.pack('<4H', *t) for t in triangles))
        head = bytearray(self.world.find(STRUCT).data)
        struct.pack_into('<2I', head, 16, len(triangles), len(points))
        struct.pack_into('<I', head, 36, struct.unpack_from('<I', head, 36)[0] & ~1)    # triangles, no strip
        struct.pack_into('<6f', head, 40, *high, *low)
        self.world.find(STRUCT).data = bytes(head)
        used = sorted({t[0] for t in triangles})
        table = struct.pack('<3I', 0, len(used), 3 * len(triangles))
        for m in used:
            corners = [i for t in triangles if t[0] == m for i in t[1:]]
            table += struct.pack('<2I%dI' % len(corners), len(corners), m, *corners)
        self.sector.plugin(BINMESH).data = table
        self.sector.plugin(COLLISION).data = self._tree()

    def _tree(self):
        spans = [[(min(self.points[i][k] for i in t[1:]), max(self.points[i][k] for i in t[1:])) for k in range(3)] for t in self.triangles]
        branches, leaves, order = [], [], []

        def add(those):
            """Returns the kind (1 a leaf, 2 a branch) and its number."""
            if len(those) <= LEAF:
                leaves.append((len(order), len(those)))
                order.extend(those)
                return 1, len(leaves) - 1
            best = None
            for axis in range(3):
                line = sorted(those, key=lambda i: sum(spans[i][axis]))
                half = len(line) // 2
                left, right = max(spans[i][axis][1] for i in line[:half]), min(spans[i][axis][0] for i in line[half:])
                wide = max(spans[i][axis][1] for i in line) - min(spans[i][axis][0] for i in line)
                if wide > 0 and (best is None or (left - right) / wide < best[0]):
                    best = ((left - right) / wide, axis, line[:half], line[half:], left, right)
            number = len(branches)
            branches.append(None)
            _, axis, one, two, left, right = best
            a, b = add(one), add(two)
            branches[number] = struct.pack('<2B3H2f', b[0], a[0], axis * 4, b[1], a[1], left, right)  # the high side first
            return 2, number

        add(list(range(len(self.triangles))))
        return (struct.pack('<2I', len(leaves), len(self.triangles)) + b''.join(branches)
                + b''.join(struct.pack('<2H', *x) for x in leaves) + b''.join(struct.pack('<I', i) for i in order))

    def write(self):
        return b''.join(p.write() for p in self.parts)
