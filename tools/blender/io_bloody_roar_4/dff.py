"""Reads and writes Bloody Roar 4 models (.dff): RenderWare clumps with meshes in the PS2's own form.

Everything that is not understood or not changed is kept as it is, so a model that is read and written again
is the same file. Works without Blender."""
import math
import struct

STRUCT, STRING, EXTENSION, TEXTURE, MATERIAL, MATLIST = 1, 2, 3, 6, 7, 8
SECTOR, PLANE, WORLD = 9, 0xA, 0xB
FRAMELIST, GEOMETRY, CLUMP, ATOMIC, GEOMETRYLIST = 0xE, 0xF, 0x10, 0x14, 0x1A
MORPH, SKIN, HANIM, USERDATA, BINMESH, NATIVE = 0x105, 0x116, 0x11E, 0x11F, 0x50E, 0x510
NESTED = {EXTENSION, TEXTURE, MATERIAL, MATLIST, FRAMELIST, GEOMETRY, CLUMP, ATOMIC, GEOMETRYLIST, SECTOR, PLANE, WORLD}


MATFX = 0x120

# How many points fit into one batch: (has weights, has colors, is a strip, has an effect on the material).
BATCH = {(True, False, True, False): 46, (True, False, True, True): 30, (True, True, True, False): 42,
         (True, True, True, True): 34, (True, True, False, False): 36, (False, True, True, False): 68,
         (False, True, True, True): 56, (False, True, False, False): 60}


class Chunk:
    """A piece of the file: either raw data or more chunks."""

    def __init__(self, kind, version, data=b'', children=None):
        self.kind, self.version, self.data, self.children = kind, version, data, children

    @staticmethod
    def read(data, at, end):
        out = []
        while at + 12 <= end:
            kind, size, version = struct.unpack_from('<3I', data, at)
            stop = at + 12 + size
            if stop > end:
                raise ValueError('damaged file: a part at %#x is longer than what is around it' % at)
            if kind in NESTED:
                out.append(Chunk(kind, version, children=Chunk.read(data, at + 12, stop)))
            else:
                out.append(Chunk(kind, version, bytes(data[at + 12:stop])))
            at = stop
        return out

    def write(self):
        body = self.data if self.children is None else b''.join(c.write() for c in self.children)
        return struct.pack('<3I', self.kind, len(body), self.version) + body

    def find(self, kind):
        return next((c for c in self.children or () if c.kind == kind), None)

    def all(self, kind):
        return [c for c in self.children or () if c.kind == kind]

    def plugin(self, kind):
        extension = self.find(EXTENSION)
        return extension.find(kind) if extension else None


class Mesh:
    """The part of a geometry with one material. Points are in drawing order: a strip, or three for each triangle.

    points: (x, y, z), uvs: (u, v), normals: (x, y, z), colors: (r, g, b, a) 0-255 or None,
    weights: [(place in the skin's bone list, weight), ...] or None"""

    def __init__(self, material, strip):
        self.material, self.strip = material, strip
        self.points, self.uvs, self.normals, self.colors, self.weights = [], [], [], None, None
        self.batch, self.tail, self.plain = 0, None, 0
        self.locked = False                        # in a form that can be read but not written

    def triangles(self):
        """Places in points, three for each triangle, with the strip's flips undone and empty ones left out."""
        n, out = len(self.points), []
        if not self.strip:
            return [(i, i + 1, i + 2) for i in range(0, n - 2, 3)]
        for i in range(n - 2):
            a, b, c = (i, i + 1, i + 2) if i % 2 == 0 else (i + 1, i, i + 2)
            p = self.points
            if p[a] != p[b] and p[b] != p[c] and p[a] != p[c]:
                out.append((a, b, c))
        return out


def _weights(words):
    """Bone and weight share a number: the bone sits in its lowest 10 bits."""
    return [((w & 0x3FF) // 4 - 1, struct.unpack('<f', struct.pack('<I', w & ~0x3FF))[0]) for w in words if w & 0x3FF]


def _padded(data):
    return data + bytes(-len(data) % 16)


def _unpack(data, at, code, count):
    """Values of one UNPACK command and where the next command is."""
    if code == 0x68:
        values, size = [struct.unpack_from('<3f', data, at + 12 * i) for i in range(count)], count * 12
    elif code == 0x64:
        values, size = [struct.unpack_from('<2f', data, at + 8 * i) for i in range(count)], count * 8
    elif code == 0x6A:
        values, size = [struct.unpack_from('<3b', data, at + 3 * i) for i in range(count)], count * 3
    elif code == 0x6C:
        values, size = [struct.unpack_from('<4I', data, at + 16 * i) for i in range(count)], count * 16
    elif code == 0x6E:
        values, size = [struct.unpack_from('<4B', data, at + 4 * i) for i in range(count)], count * 4
    else:
        raise ValueError('unknown mesh data %#x' % code)
    return values, at + (size + 3) // 4 * 4


def read_native(data, materials, strip):
    """The meshes of a native geometry. data is the whole plugin chunk."""
    if struct.unpack_from('<I', data, 12)[0] != 4:
        raise ValueError('not a PS2 mesh')
    at, out = 16, []
    for material in materials:
        size, plain = struct.unpack_from('<2I', data, at)
        body = _padded(data[at + 8:at + 8 + size])
        at += 8 + size
        mesh = Mesh(material, strip)
        mesh.plain = plain
        here, start = 0, 0
        while True:
            tag, address, first, second = struct.unpack_from('<4I', body, here)
            kind, length = tag >> 28 & 7, (tag & 0xFFFF) * 16
            if kind == 3:                          # bone weights, kept apart
                if mesh.weights is None:
                    mesh.weights = []
                skip = 2 if strip and mesh.weights else 0
                mesh.weights += [_weights(struct.unpack_from('<4I', body, address * 16 + i * 16)) for i in range(skip, length // 16)]
                here += 16
                continue
            stop = here + 16 + length
            here += 8
            while here < stop:
                command = struct.unpack_from('<I', body, here)[0]
                here += 4
                code, count = command >> 24 & 0x7F, command >> 16 & 0xFF
                if code >= 0x60:
                    values, here = _unpack(body, here, code, count)
                    if code == 0x68:
                        mesh.batch = max(mesh.batch, count)
                        start = 2 if strip and mesh.points else 0
                        mesh.points += values[start:]
                    elif code == 0x64:
                        mesh.uvs += values[start:]
                    elif code == 0x6A:
                        mesh.normals += values[start:]
                    elif code == 0x6C:             # one model of the game has them with the rest
                        mesh.weights = (mesh.weights or []) + [_weights(v) for v in values[start:]]
                        mesh.locked = True
                    else:
                        mesh.colors = (mesh.colors or []) + values[start:]
            here = stop
            if kind == 6:
                break
        used = here + (len(mesh.weights) * 16 if mesh.weights is not None else 0)
        mesh.tail = data[at - size + used:at]      # left over from how the files were made, nothing uses it
        out.append(mesh)
    return out


def _block(code, address, cycle, count, data):
    return struct.pack('<4I', 0, 0x05000000, 0x01000100 | cycle, code << 24 | count << 16 | address) + _padded(data)


def _mesh(mesh):
    n, size, skinned = len(mesh.points), mesh.batch, mesh.weights is not None
    cycle = 5 if skinned and mesh.colors is not None else 4
    step = size - 2 if mesh.strip else size
    starts = [0]
    while starts[-1] + size < n:
        starts.append(starts[-1] + step)
    parts = []
    for i, s in enumerate(starts):
        points = mesh.points[s:s + size]
        c, slot = len(points), 2
        body = _block(0x68, 0x8000, cycle, c, b''.join(struct.pack('<3f', *p) for p in points))
        body += _block(0x64, 0x8001, cycle, c, b''.join(struct.pack('<2f', *p) for p in mesh.uvs[s:s + size]))
        if mesh.colors is not None:
            body += _block(0x6E, 0xC002, cycle, c, b''.join(struct.pack('<4B', *p) for p in mesh.colors[s:s + size]))
            slot = 3
        body += _block(0x6A, 0x8000 | slot, cycle, c, b''.join(struct.pack('<3b', *p) for p in mesh.normals[s:s + size]))
        last = i == len(starts) - 1
        body += struct.pack('<4I', 0x04000000 | c, 0x17000000 if i else 0x15000000, *((0x11000000,) * 2 if last else (0, 0)))
        parts.append((s, c, body))
    if not skinned:
        inline = b''.join(p[2] for p in parts)
        return struct.pack('<4I', 0x60000000 | len(inline) // 16, 0, 0x11000000, 0x11000000) + inline
    weights = sum(48 + len(p[2]) for p in parts) // 16
    out = b''
    for i, (s, c, body) in enumerate(parts):
        out += struct.pack('<4I', 0x30000000 | c, weights + s, 0x01000100 | cycle, 0x6C000000 | c << 16 | 0x8000 | slot + 1)
        out += struct.pack('<4I', 0x10000000, 0, 0, 0)
        out += struct.pack('<4I', (0x60000000 if i == len(parts) - 1 else 0x10000000) | len(body) // 16, 0, 0, 0) + body
    for bones in mesh.weights:
        words = [struct.unpack('<I', struct.pack('<f', w))[0] & ~0x3FF | (b + 1) * 4 for b, w in bones[:4]]
        out += struct.pack('<4I', *words + [0] * (4 - len(words)))
    return out


def write_native(meshes, version, size_field=None):
    out = struct.pack('<I', 4)
    for mesh in meshes:
        body = _mesh(mesh) + (mesh.tail if mesh.tail is not None else bytes(15))
        out += struct.pack('<2I', len(body), mesh.plain) + body
    return struct.pack('<3I', STRUCT, len(out) if size_field is None else size_field, version) + out


class Geometry:
    def __init__(self, chunk):
        self.chunk = chunk
        head = chunk.find(STRUCT)
        self.flags, self.triangle_count, self.point_count, _ = struct.unpack_from('<4I', head.data)
        self.materials = [Material(m) for m in chunk.find(MATLIST).all(MATERIAL)]
        table = chunk.plugin(BINMESH).data
        kind, count, _ = struct.unpack_from('<3I', table)
        self.strip = bool(kind & 1)
        used = [struct.unpack_from('<2I', table, 12 + 8 * i)[1] for i in range(count)]
        self.meshes = read_native(chunk.plugin(NATIVE).data, used, self.strip)
        skin = chunk.plugin(SKIN)
        self.skin = Skin(skin) if skin else None
        self.morph = chunk.plugin(MORPH) is not None

    def store(self):
        """Puts the meshes back into the file, with the counts and the size around them."""
        chunk, head = self.chunk, self.chunk.find(STRUCT)
        native = chunk.plugin(NATIVE)
        native.data = write_native(self.meshes, struct.unpack_from('<I', native.data, 8)[0])
        lengths = [len(m.points) for m in self.meshes]
        chunk.plugin(BINMESH).data = struct.pack('<3I', int(self.strip), len(lengths), sum(lengths)) + b''.join(
            struct.pack('<2I', n, m.material) for n, m in zip(lengths, self.meshes))
        points = [p for m in self.meshes for p in m.points]
        self.point_count = len({(p, u, n) for m in self.meshes for p, u, n in zip(m.points, m.uvs, m.normals)})
        self.triangle_count = sum(len(m.triangles()) for m in self.meshes)
        middle = [(min(p[i] for p in points) + max(p[i] for p in points)) / 2 for i in range(3)]
        radius = max(math.dist(p, middle) for p in points)
        head.data = struct.pack('<4I', self.flags, self.triangle_count, self.point_count, 1) + struct.pack(
            '<4f', *middle, radius) + head.data[32:]


class Sector:
    """A piece of a stage."""
    skin, morph = None, False

    def __init__(self, chunk, materials):
        first = struct.unpack_from('<I', chunk.find(STRUCT).data)[0]
        self.chunk, self.materials, self.meshes, self.strip = chunk, materials, [], True
        native, table = chunk.plugin(NATIVE), chunk.plugin(BINMESH)
        if native and table:
            kind, count, _ = struct.unpack_from('<3I', table.data)
            self.strip = bool(kind & 1)
            used = [first + struct.unpack_from('<2I', table.data, 12 + 8 * i)[1] for i in range(count)]
            self.meshes = read_native(native.data, used, self.strip)

    def store(self):
        """Puts the meshes back into the file, with the counts and the box around them."""
        native, head = self.chunk.plugin(NATIVE), self.chunk.find(STRUCT)
        native.data = write_native(self.meshes, struct.unpack_from('<I', native.data, 8)[0])
        first, lengths = min(m.material for m in self.meshes), [len(m.points) for m in self.meshes]
        self.chunk.plugin(BINMESH).data = struct.pack('<3I', int(self.strip), len(lengths), sum(lengths)) + b''.join(
            struct.pack('<2I', n, m.material - first) for n, m in zip(lengths, self.meshes))
        points = [p for m in self.meshes for p in m.points]
        head.data = struct.pack('<3I6f', first, sum(len(m.triangles()) for m in self.meshes),
                                len({(p, u, n) for m in self.meshes for p, u, n in zip(m.points, m.uvs, m.normals)}),
                                *(min(p[k] for p in points) for k in range(3)), *(max(p[k] for p in points) for k in range(3))) + head.data[36:]


class Stage:
    """The scenery of a stage (.bsp): pieces in a tree, so that the game quickly finds those that can be seen."""

    def __init__(self, data):
        self.parts = Chunk.read(data, 0, len(data))
        self.world = next(c for c in self.parts if c.kind == WORLD)
        materials, out, todo = [Material(m) for m in self.world.find(MATLIST).all(MATERIAL)], [], [self.world]
        while todo:
            chunk = todo.pop(0)
            if chunk.kind == SECTOR:
                out.append(Sector(chunk, materials))
            else:
                todo += [c for c in chunk.children if c.kind in (SECTOR, PLANE)]
        self.sectors = [s for s in out if s.meshes]

    def store(self):
        """After pieces were stored: the counts and boxes around them."""
        def around(chunk):
            """The box and the counts of everything in it."""
            if chunk.kind == SECTOR:
                _, faces, points, *box = struct.unpack_from('<3I6f', chunk.find(STRUCT).data)
                return box, faces, points
            (one, faces, points), (two, more, others) = (around(c) for c in chunk.children if c.kind in (SECTOR, PLANE))
            head = bytearray(chunk.find(STRUCT).data)       # axis * 4, where it is cut, what follows, how far both sides go
            axis, _, _, _, left, right = struct.unpack_from('<Ifii2f', head)
            struct.pack_into('<2f', head, 16, max(left, one[3 + axis // 4]), min(right, two[axis // 4]))
            chunk.find(STRUCT).data = bytes(head)
            return [min(a, b) for a, b in zip(one[:3], two)] + [max(a, b) for a, b in zip(one[3:], two[3:])], faces + more, points + others

        box, faces, points = around(next(c for c in self.world.children if c.kind in (SECTOR, PLANE)))
        head = bytearray(self.world.find(STRUCT).data)
        struct.pack_into('<2I', head, 16, faces, points)
        high, low = struct.unpack_from('<3f', head, 40), struct.unpack_from('<3f', head, 52)
        struct.pack_into('<6f', head, 40, *map(max, high, box[3:]), *map(min, low, box))
        self.world.find(STRUCT).data = bytes(head)

    def write(self):
        return b''.join(p.write() for p in self.parts)


class Material:
    def __init__(self, chunk):
        self.chunk = chunk
        data = chunk.find(STRUCT).data
        self.color = tuple(data[4:8])
        texture = chunk.find(TEXTURE)
        self.texture = texture.all(STRING)[0].data.split(b'\0')[0].decode('latin1') if texture else ''


class Skin:
    """bones: how many the skeleton has; used: which of them this mesh uses; inverse: for each bone the matrix
    from the model to the bone, 4 rows of 3."""

    def __init__(self, chunk):
        self.chunk = chunk
        data = chunk.data
        self.bones, count, self.most, _ = struct.unpack_from('<4B', data, 16)
        self.used = list(data[20:20 + count])
        self.start = 20 + count
        self.inverse = []
        for i in range(self.bones):
            row = struct.unpack_from('<16f', data, self.start + 64 * i)
            self.inverse.append([row[0:3], row[4:7], row[8:11], row[12:15]])

    def store(self):
        data = self.chunk.data
        self.chunk.data = data[:16] + bytes((self.bones, len(self.used), self.most, 0)) + bytes(self.used) + data[self.start:]
        self.start = 20 + len(self.used)


class Frame:
    def __init__(self, rows, parent):
        self.rows, self.parent = rows, parent      # rows: right, up, at, position
        self.id, self.name, self.bones = None, '', []


class Clump:
    def __init__(self, data, bones_only=False):
        self.parts = Chunk.read(data, 0, len(data))
        self.rest = data[sum(len(p.write()) for p in self.parts):]
        self.chunk = next(p for p in self.parts if p.kind == CLUMP)
        self._frames(self.chunk.find(FRAMELIST))
        if bones_only:
            return
        self.geometries = [Geometry(g) for g in self.chunk.find(GEOMETRYLIST).all(GEOMETRY)]
        self.atomics = [struct.unpack_from('<2I', a.find(STRUCT).data) for a in self.chunk.all(ATOMIC)]

    def _frames(self, chunk):
        data, self.frames, self.hierarchy = chunk.find(STRUCT).data, [], []
        for i in range(struct.unpack_from('<I', data)[0]):
            v = struct.unpack_from('<12f2i', data, 4 + 56 * i)[:13]
            self.frames.append(Frame([v[0:3], v[3:6], v[6:9], v[9:12]], v[12]))
        for frame, extension in zip(self.frames, chunk.all(EXTENSION)):
            hanim, user = extension.find(HANIM), extension.find(USERDATA)
            if hanim:
                _, frame.id, count = struct.unpack_from('<3i', hanim.data)
                if count:
                    # (id, number in the animation, 1 = last child, 2 = has brothers)
                    self.hierarchy = [struct.unpack_from('<3i', hanim.data, 20 + 12 * i) for i in range(count)]
            if user:
                text = user.data
                at = text.find(b'BONETAG=')
                frame.name = text[at:].split(b'\0')[0].decode('latin1') if at >= 0 else ''

    def write(self):
        return b''.join(p.write() for p in self.parts) + self.rest


def make_strip(triangles):
    """One long strip that draws all triangles (three points each) and keeps the side they face."""
    edges = {}
    for n, (a, b, c) in enumerate(triangles):
        for edge in ((a, b), (b, c), (c, a)):
            edges.setdefault(edge, []).append(n)
    done, strip = [False] * len(triangles), []

    def follow(first, second, taken):
        """Points that go on from the edge first-second, as long as there are neighbors."""
        out, odd = [first, second], False
        while True:
            a, b = out[-2], out[-1]
            edge = (b, a) if odd else (a, b)
            n = next((n for n in edges.get(edge, ()) if not done[n] and n not in taken), None)
            if n is None:
                return out
            taken.add(n)
            out.append(next((p for p in triangles[n] if p not in edge), triangles[n][2]))
            odd = not odd

    for n, (a, b, c) in enumerate(triangles):
        if done[n]:
            continue
        best, used = None, None
        for edge in ((a, b), (b, c), (c, a)):
            taken = set()
            points = follow(*edge, taken)
            if best is None or len(points) > len(best):
                best, used = points, taken
        for t in used:
            done[t] = True
        if strip:
            strip += [strip[-1], best[0]]
            if len(strip) % 2:
                strip.append(best[0])
        strip += best
    return strip


def build_mesh(geometry, material, corners, triangles):
    """A mesh from corners (point, uv, normal, color, weights) and triangles of them.
    Points and texture places are as in the file, normals -127 to 127."""
    effect = geometry.materials[material].chunk.plugin(MATFX) is not None
    old = geometry.meshes[0]
    mesh = Mesh(material, geometry.strip)
    order = make_strip(triangles) if geometry.strip else [p for t in triangles for p in t]
    rows = [corners[i] for i in order]
    mesh.points, mesh.uvs, mesh.normals = [r[0] for r in rows], [r[1] for r in rows], [r[2] for r in rows]
    mesh.colors = [r[3] for r in rows] if old.colors is not None else None
    mesh.weights = [r[4] for r in rows] if old.weights is not None else None
    mesh.plain = old.plain
    key = (mesh.weights is not None, mesh.colors is not None, mesh.strip)
    mesh.batch = BATCH.get(key + (effect,)) or BATCH.get(key + (False,)) or 30
    return mesh
