"""Between the game's models, textures and animations and Blender's."""
import hashlib
import json
import math
import os
import re
import struct
import zlib

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

from . import anm, dff, ground, mot, txd, walls

VERSION = '1.3.2'                                          # the same as in __init__.py; the BR4 tab shows it

UP = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))     # the game: Y is up. Blender: Z is up
# The game's bones point along X, Blender's along Y.
TURN = Matrix(((0, 1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))
BACK = TURN.inverted()
FPS = 60


class Problem(Exception):
    """Something the person can do something about; shown as it is."""


def matrix(rows):
    m = Matrix((list(rows[0]) + [0], list(rows[1]) + [0], list(rows[2]) + [0], list(rows[3]) + [1]))
    return m.transposed()


def bone_name(number):
    return 'bone_%d' % number


def bone_number(name):
    return int(name.split('_')[1])


def _names(clump):
    """The name of the bone for each frame. A few models have two bones with the same number: bone_134, bone_134_2."""
    names, seen = {}, {}
    for index, frame in enumerate(clump.frames):
        if frame.id is not None:
            seen[frame.id] = seen.get(frame.id, 0) + 1
            names[index] = bone_name(frame.id) + ('_%d' % seen[frame.id] if seen[frame.id] > 1 else '')
    return names


# ---------------------------------------------------------------- textures

def texture_files(path):
    """The .txd files that can belong to a model, the most likely first."""
    folder, stem = os.path.dirname(path), os.path.basename(path).lower().replace('_ps2.dff', '').replace('.dff', '')
    first = [stem + '_ps2.txd', stem + '.txd', stem.split('_')[0] + '_ps2.txd', stem[:2] + '00_ps2.txd']
    there = {n.lower(): n for n in sorted(os.listdir(folder)) if n.lower().endswith('.txd')}
    order = [there[n] for n in dict.fromkeys(first) if n in there]
    return [os.path.join(folder, n) for n in order + [n for n in there.values() if n not in order]]


def load_textures(path, names):
    images, missing = {}, set(names)
    for file in texture_files(path):
        if not missing:
            break
        with open(file, 'rb') as f:
            data = f.read()
        for picture in txd.pictures(data):
            name = picture[0]
            if name in missing:
                pixels = txd.decode(data, picture)[::-1].astype(np.float32) / 255
                pixels[:, :, 3] = np.minimum(pixels[:, :, 3] * 255 / 128, 1)
                _hide_edges(pixels)
                image = bpy.data.images.new(name, picture[1], picture[2], alpha=True)
                image.alpha_mode = 'CHANNEL_PACKED'
                image.pixels.foreach_set(pixels.reshape(-1))
                image.update()
                image.pack()
                image['br4_texture'] = name
                images[name] = image
                missing.discard(name)
    return images, sorted(missing)


def _hide_edges(pixels):
    """Invisible pixels are bright green in the game. They get the color of what is next to them, or it shines through."""
    known = pixels[:, :, 3] > 0
    if known.all() or not known.any():
        return
    color = np.where(known[:, :, None], pixels[:, :, :3], 0)
    color[~known] = color[known].mean(axis=0)
    for _ in range(16):
        total, count = np.zeros_like(color), np.zeros(known.shape, dtype=np.float32)
        for axis in (0, 1):
            for step in (1, -1):
                near = np.roll(known, step, axis)
                total += np.roll(color, step, axis) * near[:, :, None]
                count += near
        new = ~known & (count > 0)
        if not new.any():
            break
        color[new] = total[new] / count[new][:, None]
        known |= new
    pixels[:, :, :3] = color


def save_png(image, path):
    w, h = image.size
    pixels = np.empty(w * h * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    rows = (np.clip(pixels, 0, 1) * 255 + .5).astype(np.uint8).reshape(h, w * 4)[::-1]
    raw = b''.join(b'\0' + row.tobytes() for row in rows)

    def part(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>2I5B', w, h, 8, 6, 0, 0, 0)) +
                part(b'IDAT', zlib.compress(raw, 9)) + part(b'IEND', b''))


def make_material(source, index, image, colored):
    material = bpy.data.materials.new(source.texture or 'no texture')
    material['br4_material'], material['br4_texture'] = index, source.texture
    material.use_backface_culling = False
    if not material.node_tree:
        material.use_nodes = True
    tree = material.node_tree
    shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
    shader.inputs['Roughness'].default_value = 1
    shader.inputs['Base Color'].default_value = [c / 255 for c in source.color[:3]] + [1]
    if 'Specular IOR Level' in shader.inputs:
        shader.inputs['Specular IOR Level'].default_value = 0
    if image:
        node = tree.nodes.new('ShaderNodeTexImage')
        node.image, node.location = image, (-600, 300)
        tree.links.new(node.outputs['Color'], shader.inputs['Base Color'])
        tree.links.new(node.outputs['Alpha'], shader.inputs['Alpha'])
    return material


def _painted_light(material):
    """Stages are not lit in the game: their light is painted into the points, 128 is as bright as the texture."""
    tree = material.node_tree
    shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
    base, color, mix = shader.inputs['Base Color'], tree.nodes.new('ShaderNodeVertexColor'), tree.nodes.new('ShaderNodeVectorMath')
    color.layer_name, color.location = 'Color', (-600, 0)
    mix.operation, mix.location = 'MULTIPLY', (-250, 150)
    if base.links:
        tree.links.new(base.links[0].from_socket, mix.inputs[0])
        tree.links.remove(base.links[0])
    else:
        mix.inputs[0].default_value = base.default_value[:3]
    tree.links.new(color.outputs['Color'], mix.inputs[1])
    base.default_value = 0, 0, 0, 1
    tree.links.new(mix.outputs[0], shader.inputs['Emission Color'])
    shader.inputs['Emission Strength'].default_value = 2 ** 2.2


# ---------------------------------------------------------------- models: in

def import_fighter(context, path, with_textures=True, with_parts=True):
    """A model, and for a fighter's body also the head and hands, which are files of their own (_01, _02, ...)."""
    body, missing = import_model(context, path, with_textures)
    name, with_it = os.path.basename(path), []
    if with_parts and len(name) == 12 and name[:4].isdigit() and name.lower().endswith('_ps2.dff'):
        for number in range(1, 10):
            part = os.path.join(os.path.dirname(path), '%s_%02d%s' % (name[:4], number, name[4:]))
            if os.path.isfile(part) and not _placeholder(part):
                item, more = import_model(context, part, with_textures)
                missing += more
                _attach(context, item, body)
                with_it.append(item['br4_file'])
    body['br4_with'] = '\n'.join(with_it)
    context.view_layer.update()
    for item in context.selected_objects:
        item.select_set(False)
    context.view_layer.objects.active = body
    body.select_set(True)
    if with_textures:
        show_textures(context)
    return body, missing


def _placeholder(path):
    """Some beasts have a box of 35 meters where others have a part. It is never seen in the game."""
    with open(path, 'rb') as f:
        try:
            clump = dff.Clump(f.read(), bones_only=True)
        except (ValueError, struct.error, StopIteration, AttributeError):
            return False
    return [h[0] for h in clump.hierarchy] == [2000]


def _joint(item, body):
    """The bone that carries a part. Body and part use the same numbers for the same bones: a head has the neck and the
    head, a hand the arm's end and the wrist. The one that most of the part hangs on is taken, so it turns along."""
    bones, shared = item.data.bones, set()
    for bone in bones:
        if bone.parent and bone.name in body.data.bones:    # the first bone only stands on the ground
            near = (bone.head_local - body.data.bones[bone.name].head_local).length < .03
            if near or 0 <= bone_number(bone.name) < 60:
                shared.add(bone.name)
    if not shared:
        return None
    weight = dict.fromkeys(shared, 0)
    for mesh in item.children:
        carrier = {}
        for group in mesh.vertex_groups if mesh.type == 'MESH' else ():
            bone = bones.get(group.name)
            while bone and bone.name not in shared:
                bone = bone.parent
            carrier[group.index] = bone.name if bone else None
        for vertex in mesh.data.vertices if carrier else ():
            for g in vertex.groups:
                if carrier.get(g.group):
                    weight[carrier[g.group]] += g.weight
    return max(sorted(shared, key=lambda name: bones[name].get('br4_bone', 0)), key=weight.get)


def _held(armature):
    """The bones of a head or hand that only say where it is: the body moves those."""
    bone = armature.data.bones.get(armature.get('br4_joint', '')) if armature.parent and armature.parent_type == 'BONE' else None
    held = set()
    while bone:
        held.add(bone.name)
        bone = bone.parent
    return held


def _attach(context, item, body):
    joint = _joint(item, body)
    if joint:
        bone = body.data.bones[joint]
        item.parent, item.parent_type, item.parent_bone = body, 'BONE', joint
        item['br4_joint'] = joint
        for name in _held(item):
            item.pose.bones[name].matrix_basis = Matrix.Identity(4)
        # Things hang on the end of a bone. This puts the part's bone exactly onto the body's.
        own = item.data.bones[joint].matrix_local
        item.matrix_parent_inverse = Matrix.Translation((0, -bone.length, 0)) @ own.inverted()


def import_model(context, path, with_textures=True):
    with open(path, 'rb') as f:
        data = f.read()
    try:
        clump = dff.Clump(data)
    except (ValueError, struct.error, StopIteration, AttributeError) as error:
        raise Problem('%s is not a model this plugin can read (%s)' % (os.path.basename(path), error))
    title = os.path.basename(path).replace('_ps2.dff', '').replace('.dff', '')
    folder = os.path.basename(os.path.dirname(path))
    title = '%s_%s' % (folder, title) if folder else title
    collection = bpy.data.collections.new(title)
    context.scene.collection.children.link(collection)

    worlds = []
    for frame in clump.frames:
        own = matrix(frame.rows)
        worlds.append(worlds[frame.parent] @ own if frame.parent >= 0 else own)
    armature, rest = _skeleton(context, clump, worlds, title, collection)
    armature['br4_file'] = os.path.abspath(path)
    armature['br4_check'] = hashlib.sha1(data).hexdigest()

    names = {m.texture for g in clump.geometries for m in g.materials if m.texture}
    images, missing = load_textures(path, names) if with_textures else ({}, [])
    order, names = _order(clump), _names(clump)
    for frame, number in clump.atomics:
        geometry = clump.geometries[number]
        mesh = _mesh(geometry, number, '%s_part%02d' % (title, number), images)
        item = bpy.data.objects.new(mesh.name, mesh)
        collection.objects.link(item)
        item['br4_geometry'] = number
        item.parent = armature
        if geometry.skin:
            _weights(item, geometry, [names[i] for i in order])
        else:
            # Hangs on one bone; moved to where the bone is, so it goes along with it.
            mesh.transform(UP @ worlds[frame] @ UP.inverted())
            if names.get(frame, '') in armature.data.bones:
                item.vertex_groups.new(name=names[frame]).add(range(len(mesh.vertices)), 1, 'REPLACE')
        modifier = item.modifiers.new('Skeleton', 'ARMATURE')
        modifier.object = armature
        item['br4_same'] = fingerprint(item)
        if not any(m.texture for m in geometry.materials) and any(m.texture for g in clump.geometries for m in g.materials):
            item.name += '_simple'                          # a rough shape without texture, for the shadow
            item.hide_render = True
            item.hide_set(True)
    _pose(armature, clump, worlds, rest)
    return armature, missing


def import_stage(context, path, with_textures=True, with_things=True, with_animations=True, with_walls=True, with_ground=False):
    """A stage with its floor, which is a model of its own, and if wanted all other models of the folder.
    Each has an animation of the same number, which also says where it stands."""
    with open(path, 'rb') as f:
        data = f.read()
    try:
        sectors = dff.Stage(data).sectors
    except (ValueError, struct.error, StopIteration, AttributeError) as error:
        raise Problem('%s is not a stage this plugin can read (%s)' % (os.path.basename(path), error))
    if not sectors:                                         # 01xx: the hidden floor
        return [import_ground(context, path)], []
    title = 'stage_%s_%s' % (os.path.basename(os.path.dirname(path)), os.path.basename(path)[:4])
    collection = bpy.data.collections.new(title)
    context.scene.collection.children.link(collection)
    names = {m.texture for m in sectors[0].materials if m.texture}
    images, missing = load_textures(path, names) if with_textures else ({}, [])
    made, items = {}, []
    for number, sector in enumerate(sectors):
        item = bpy.data.objects.new('%s_%02d' % (title, number), _mesh(sector, number, '%s_%02d' % (title, number), images, made))
        collection.objects.link(item)
        item['br4_stage'], item['br4_check'], item['br4_sector'] = os.path.abspath(path), hashlib.sha1(data).hexdigest(), number
        item['br4_same'] = fingerprint(item)
        items.append(item)
    longest = 0
    folder, floor = os.path.dirname(path), '01%s_ps2.dff' % os.path.basename(path)[2:4]
    for name in sorted(os.listdir(folder)):
        low = name.lower()                                  # 01xx: the floors, the other one is of the other area
        if low == floor or with_things and low.endswith('.dff') and not low.startswith('01'):
            thing, more = import_model(context, os.path.join(folder, name), with_textures)
            missing += more
            for part in thing.children:
                for material in part.data.materials:
                    _painted_light(material)
                if not any(m['br4_texture'] for m in part.data.materials):
                    part.hide_render = True                 # helpers of the game, not to be seen
                    part.hide_set(True)
            moves = os.path.join(folder, name[:4] + '.anm')
            if with_animations and os.path.isfile(moves) and os.path.getsize(moves):
                try:
                    import_animation(context, thing, moves)
                except Problem as problem:
                    print(problem)
                    continue
                for curve in curves_of(thing)[1]:           # each has its own length, so all go round
                    curve.modifiers.new('CYCLES')
                longest = max(longest, context.scene.frame_end)
    if longest:
        context.scene.frame_end = longest
    script = os.path.join(folder, '0000.seq')
    if with_walls and os.path.isfile(script):
        try:
            import_walls(context, script, os.path.basename(path)[2:4] == '01')
        except Problem as problem:
            print(problem)
    under = os.path.join(folder, '01%s_ps2.bsp' % os.path.basename(path)[2:4])
    if with_ground and os.path.isfile(under):
        import_ground(context, under)
    if with_textures:
        show_textures(context)
    return items, missing


def find_stage(context):
    """The .bsp files of one area of a stage that are here: the scenery's file and the hidden floor's mesh. One of them can be None."""
    def area(file):                                         # 0000 and 0100 belong together, and so do 0001 and 0101
        return os.path.dirname(file), os.path.basename(file)[2:4]
    pieces = {o: o.get('br4_stage') or o['br4_ground'] for o in context.scene.objects if o.type == 'MESH' and ('br4_stage' in o or 'br4_ground' in o)}
    areas = {area(file) for file in pieces.values()}
    if not areas:
        raise Problem('There is no stage here. Import a stage\'s file 0000_ps2.bsp first')
    chosen = next((area(pieces[o]) for o in [context.object, *context.selected_objects] if o in pieces), None)
    if not chosen and len(areas) > 1:
        raise Problem('There is more than one stage here. Select a piece of the one you want')
    chosen = chosen or areas.pop()
    grounds = [o for o, file in pieces.items() if 'br4_ground' in o and area(file) == chosen]
    if len(grounds) > 1:
        raise Problem('The hidden floor is there twice. Delete one, or join them (Ctrl J)')
    return next((file for o, file in pieces.items() if 'br4_stage' in o and area(file) == chosen), None), grounds[0] if grounds else None


def export_stage_files(context, path, hidden=True, with_textures=True):
    """Writes the scenery to path and the hidden floor, if it was changed, next to it under its own name. Without scenery here the
    floor goes to path. Returns the changed pieces, those left out, the textures, the floor's file and its triangles that face down."""
    source, item = find_stage(context)
    if not source:
        return [], [], [], os.path.basename(path), export_ground(context, item, path)[1]
    beside = os.path.join(os.path.dirname(path), os.path.basename(item['br4_ground'])) if item else None
    if item and item.get('br4_same') == fingerprint(item) and item.matrix_world == Matrix.Identity(4):
        beside = None
    if beside and os.path.normcase(os.path.abspath(beside)) == os.path.normcase(os.path.abspath(path)):
        raise Problem('%s is the name of the hidden floor. Give the scenery its own name, %s' % (os.path.basename(path), os.path.basename(source)))
    changed, gone = export_stage(context, source, path, hidden)
    pictures = export_stage_textures(context, source, os.path.dirname(path)) if with_textures else []
    down = export_ground(context, item, beside)[1] if beside else 0
    return changed, gone, pictures, os.path.basename(beside) if beside else '', down


def export_stage(context, source, path, hidden=True):
    """Writes the scenery. Pieces that were not changed stay as they are. Returns what was changed and what was left out."""
    _keep(source, path)
    pieces = {o['br4_sector']: o for o in context.scene.objects if o.type == 'MESH' and o.get('br4_stage') == source}
    if not os.path.isfile(source):
        raise Problem('The file this stage came from is needed and is not there any more: %s' % source)
    with open(source, 'rb') as f:
        data = f.read()
    if any(o['br4_check'] != hashlib.sha1(data).hexdigest() for o in pieces.values()):
        raise Problem('The file this stage came from has changed since the import: %s' % source)
    if len(pieces) != sum(1 for o in context.scene.objects if o.type == 'MESH' and o.get('br4_stage') == source):
        raise Problem('A piece of the stage is there twice. Join the copy with the piece it came from (Ctrl J)')
    stage, changed, gone = dff.Stage(data), [], []
    for number, sector in enumerate(stage.sectors):
        item = pieces.get(number)
        if not item or not item.data.polygons or (hidden and _turned_off(context, item)):
            gone.append(item.name if item else 'piece %02d' % number)
            _empty(sector, gone[-1])
        elif item.get('br4_same') != fingerprint(item) or item.matrix_world != Matrix.Identity(4):
            _store(sector, item, {}, Matrix.Identity(4), item.matrix_world)
            changed.append(item.name)
    if changed or gone:
        stage.store()
    out = stage.write()
    dff.Stage(out)
    with open(path, 'wb') as f:
        f.write(out)
    return changed, gone


COLORS = {walls.WALL: (1, .15, .1, 1), walls.HIT: (1, .6, 0, 1), walls.FLOOR: (.2, .5, 1, 1), walls.ARENA: (.6, .3, 1, 1), walls.OTHER: (.5, .5, .5, 1)}
# The second part of stage 8 is higher up in the same scenery. Its script says so; all others are around the middle.
SECOND_PART = {'008': (17, 8.5, -2)}


def _floor_bones(folder, second):
    """Where each bone of a stage's floor is. The boxes of the walls hang on them."""
    names = ['0101_ps2.dff'] if second else ['0100_ps2.dff', '0101_ps2.dff']
    path = next((p for p in (os.path.join(folder, n) for n in names) if os.path.isfile(p)), None)
    if not path:
        raise Problem('The walls hang on the model %s, which is not in this folder' % names[0])
    with open(path, 'rb') as f:
        clump = dff.Clump(f.read(), True)
    worlds = []
    for frame in clump.frames:
        own = matrix(frame.rows)
        worlds.append(worlds[frame.parent] @ own if frame.parent >= 0 else own)
    return {frame.id: _plain(w) for frame, w in zip(clump.frames, worlds) if frame.id is not None}


def import_walls(context, path, second=None):
    """The boxes of a stage's script as wire boxes. second: only those that the scenery 0001 (True) or 0000 (False) needs."""
    try:
        with open(path, 'rb') as f:
            data = f.read()
        script = walls.Walls(data)
    except (OSError, ValueError, struct.error) as error:
        raise Problem('%s is not the script of a stage (%s)' % (os.path.basename(path), error))
    folder = os.path.dirname(path)
    stage, two = os.path.basename(folder), os.path.isfile(os.path.join(folder, '0000_ps2.bsp')) and os.path.isfile(os.path.join(folder, '0001_ps2.bsp'))
    title, bones, made, count = 'walls_%s' % stage, {}, [], {}
    collection = bpy.data.collections.new(title)
    context.scene.collection.children.link(collection)
    for number, box in enumerate(script.boxes):
        if two and second is not None and box.part and (box.part == 'B') != second:
            continue
        if box.second_floor not in bones:
            bones[box.second_floor] = _floor_bones(folder, box.second_floor)
        world = bones[box.second_floor].get(box.bone)
        if world is None:
            continue
        if box.second_floor and stage in SECOND_PART:
            world = Matrix.Translation(SECOND_PART[stage]) @ world
        name = '%s%s' % (box.kind, '_' + box.part if box.part else '')
        count[name] = count.get(name, 0) + 1
        mesh = bpy.data.meshes.new(title)
        low, high = Vector(box.low), Vector(box.high)
        corners = [Vector((high.x if i & 1 else low.x, high.y if i & 2 else low.y, high.z if i & 4 else low.z)) for i in range(8)]
        middle = (low + high) / 2
        mesh.from_pydata([UP @ (c - middle) for c in corners], [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
        item = bpy.data.objects.new('%s_%s_%d' % (stage, name, count[name]), mesh)
        item.matrix_world = UP @ world @ Matrix.Translation(middle) @ UP.inverted()
        item['br4_walls'], item['br4_check'], item['br4_box'] = os.path.abspath(path), hashlib.sha1(data).hexdigest(), number
        item['br4_bone_place'] = [v for row in world for v in row]
        item.color, item.display_type, item.hide_render = COLORS[box.kind], 'WIRE', True
        collection.objects.link(item)
        if box.kind not in (walls.WALL, walls.HIT, walls.FLOOR):         # there when they are needed, but not in the way
            item.hide_set(True)
        made.append(item)
    return made


def find_walls(context):
    boxes = [o for o in context.scene.objects if o.type == 'MESH' and 'br4_walls' in o]
    files = {o['br4_walls'] for o in boxes}
    chosen = next((o['br4_walls'] for o in [context.object, *context.selected_objects] if o in boxes), None)
    if not files:
        raise Problem('There are no walls here. Import a stage or its file 0000.seq first')
    if not chosen and len(files) > 1:
        raise Problem('There are walls of more than one stage here. Select one of those you want')
    return chosen or files.pop()


def export_walls(context, source, path):
    """Writes the boxes into the script. Deleted ones stay as they were. Returns how many changed and which are not straight."""
    _keep(source, path)
    items = [o for o in context.scene.objects if o.type == 'MESH' and o.get('br4_walls') == source]
    try:
        with open(source, 'rb') as f:
            data = f.read()
        script = walls.Walls(data)
    except (OSError, ValueError, struct.error) as error:
        raise Problem('The game\'s own file is needed too, and could not be read: %s' % error)
    if any(o['br4_check'] != hashlib.sha1(data).hexdigest() for o in items):
        raise Problem('The file these walls came from has changed since the import: %s' % source)
    if len({o['br4_box'] for o in items}) != len(items):
        raise Problem('A wall is there twice. The game has room for the ones it has, so move those instead of copying them')
    changed, crooked = 0, []
    for item in items:
        box, place = script.boxes[item['br4_box']], item['br4_bone_place']
        world = Matrix([place[4 * i:4 * i + 4] for i in range(4)])
        points = [world.inverted() @ (UP.inverted() @ (item.matrix_world @ v.co)) for v in item.data.vertices]
        if not points:
            continue
        low, high = [min(p[k] for p in points) for k in range(3)], [max(p[k] for p in points) for k in range(3)]
        turned = (world.inverted() @ UP.inverted() @ item.matrix_world @ UP).to_3x3()
        if any(sorted(abs(v) for v in axis)[1] > .02 * axis.length for axis in turned.col):
            crooked.append(item.name)
        # A few of the game's boxes name their corners the other way round. They stay that way.
        ways = [a > b for a, b in zip(box.low, box.high)]
        new_low, new_high = [h if w else l for l, h, w in zip(low, high, ways)], [l if w else h for l, h, w in zip(low, high, ways)]
        if any(round(a * 100) != round(b * 100) for a, b in zip(new_low + new_high, box.low + box.high)):
            box.low, box.high = new_low, new_high
            changed += 1
    with open(path, 'wb') as f:
        f.write(script.write())
    return changed, crooked


def import_ground(context, path):
    """The hidden floor of a stage as a wire mesh. By the game's code (0x122658) the shadows fall on it."""
    try:
        with open(path, 'rb') as f:
            data = ground.Ground(f.read())
    except (ValueError, struct.error, StopIteration, AttributeError) as error:
        raise Problem('%s is not a ground this plugin can read (%s)' % (os.path.basename(path), error))
    title = 'ground_%s_%s' % (os.path.basename(os.path.dirname(path)), os.path.basename(path)[:4])
    mesh = bpy.data.meshes.new(title)
    mesh.from_pydata([UP @ Vector(p) for p in data.points], [], [t[1:] for t in data.triangles])
    for number in range(data.materials):
        material = bpy.data.materials.new('%s_%d' % (title, number))
        material.diffuse_color = (.1, .9, .3, 1)
        mesh.materials.append(material)
    mesh.polygons.foreach_set('material_index', [min(t[0], data.materials - 1) for t in data.triangles])
    item = bpy.data.objects.new(title, mesh)
    item['br4_ground'] = os.path.abspath(path)
    item.display_type, item.hide_render, item.show_in_front = 'WIRE', True, True
    context.scene.collection.objects.link(item)
    item['br4_same'] = fingerprint(item)
    return item


def export_ground(context, item, path):
    _keep(item['br4_ground'], path)
    try:
        with open(item['br4_ground'], 'rb') as f:
            data = ground.Ground(f.read())
    except (OSError, ValueError, struct.error) as error:
        raise Problem('The game\'s own file is needed too, and could not be read: %s' % error)
    shape = item.evaluated_get(context.evaluated_depsgraph_get())
    mesh = shape.to_mesh()
    try:
        mesh.calc_loop_triangles()
        place = UP.inverted() @ item.matrix_world
        flip = place.determinant() < 0
        points = [tuple(place @ v.co) for v in mesh.vertices]
        triangles = []
        for t in mesh.loop_triangles:
            a, b, c = t.vertices
            if t.area > 1e-8:
                triangles.append((min(t.material_index, data.materials - 1), a, c, b) if flip else (min(t.material_index, data.materials - 1), a, b, c))
    finally:
        shape.to_mesh_clear()
    used = sorted({i for t in triangles for i in t[1:]})
    number = {old: new for new, old in enumerate(used)}
    try:
        data.replace([points[i] for i in used], [(t[0], *(number[i] for i in t[1:])) for t in triangles])
    except ValueError as error:
        raise Problem(str(error))
    with open(path, 'wb') as f:
        f.write(data.write())
    return len(triangles), sum(1 for t in data.triangles if _faces_down(data.points, t))


def _faces_down(points, triangle):
    a, b, c = (Vector(points[i]) for i in triangle[1:])
    return (b - a).cross(c - a).y < -1e-9


def _order(clump):
    """The frames in the order of the skeleton's bones."""
    places = {}
    for i, frame in enumerate(clump.frames):
        places.setdefault(frame.id, []).append(i)
    return [places[h[0]].pop(0) if len(places[h[0]]) > 1 else places[h[0]][0] for h in clump.hierarchy if h[0] in places]


def _skeleton(context, clump, worlds, title, collection):
    data = bpy.data.armatures.new(title)
    armature = bpy.data.objects.new(title, data)
    collection.objects.link(armature)
    for item in context.selected_objects:
        item.select_set(False)
    context.view_layer.objects.active = armature
    armature.select_set(True)
    armature.show_in_front, data.display_type = True, 'STICK'
    order, rest, unique = _order(clump), list(worlds), _names(clump)
    for geometry in clump.geometries:                       # the pose the mesh was made in
        if geometry.skin and len(geometry.skin.inverse) == len(order):
            for bone in {b for m in geometry.meshes for w in m.weights or () for b, _ in w}:
                if bone < len(order):
                    inverse = matrix(geometry.skin.inverse[bone])
                    if abs(inverse.determinant()) > 1e-6:
                        rest[order[bone]] = inverse.inverted()
    bpy.ops.object.mode_set(mode='EDIT')
    made = {}
    for index in order:
        bone = data.edit_bones.new(unique[index])
        bone.head, bone.tail = (0, 0, 0), (0, .03, 0)
        bone.matrix = UP @ _plain(rest[index]) @ TURN
        # As long as the way to the next bone, but only when that lies ahead. Others would stick out to the side.
        ways = [(UP @ rest[i]).translation - bone.head for i in order if clump.frames[i].parent == index]
        ahead = [way.length for way in ways if way.length > .03 and way.normalized().dot(bone.y_axis) > .9]
        bone.length = max(ahead) if ahead else min(.05, max([.03] + [way.length for way in ways]))
        made[index] = bone
    for index in order:
        parent = clump.frames[index].parent
        while parent >= 0 and parent not in made:
            parent = clump.frames[parent].parent
        if parent >= 0:
            made[index].parent = made[parent]
    names = [made[i].name for i in order]
    bpy.ops.object.mode_set(mode='OBJECT')
    for number, name in enumerate(names):
        data.bones[name]['br4_bone'] = number
    for bone in armature.pose.bones:
        bone.rotation_mode = 'QUATERNION'
    return armature, rest


def _plain(m):
    """Without scale."""
    place, turn, _ = m.decompose()
    return Matrix.LocRotScale(place, turn, None)


def _pose(armature, clump, worlds, rest):
    """The model's own pose, where it is not the one the mesh was made in."""
    names = _names(clump)
    for index in _order(clump):
        bone = armature.pose.bones[names[index]]
        turn = _rest_local(bone.bone).inverted() @ _world_local(bone.bone, _plain(worlds[index]), clump, worlds)
        basis = BACK @ turn @ TURN
        if max(abs(basis[i][j] - (i == j)) for i in range(3) for j in range(4)) > 1e-3:
            bone.location, bone.rotation_quaternion = basis.translation, basis.to_quaternion()


def _game_rest(bone):
    return UP.inverted() @ bone.matrix_local @ BACK


def _rest_local(bone):
    own = _game_rest(bone)
    return _game_rest(bone.parent).inverted() @ own if bone.parent else own


def _world_local(bone, world, clump, worlds):
    if not bone.parent:
        return world
    place = {name: i for i, name in _names(clump).items()}
    return _plain(worlds[place[bone.parent.name]]).inverted() @ world


def _mesh(geometry, number, name, images, made=None):
    """A Blender mesh: points that are in the same place with the same bones become one."""
    points, place, loops, faces, slots = [], {}, [], [], []
    for slot, part in enumerate(geometry.meshes):
        ids = []
        for i, point in enumerate(part.points):
            key = (point, tuple(part.weights[i]) if part.weights else None)
            if key not in place:
                place[key] = len(points)
                points.append(point)
            ids.append(place[key])
        for corners in part.triangles():
            face = [ids[c] for c in corners]
            if len(set(face)) == 3:
                faces.append(face)
                slots.append(slot)
                loops += [(part, c) for c in corners]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(x, -z, y) for x, y, z in points], [], faces)
    colored = any(p.colors for p in geometry.meshes)
    for part in geometry.meshes:
        source = geometry.materials[part.material]
        material = made.get(part.material) if made else None
        if not material:
            material = make_material(source, part.material, images.get(source.texture), colored)
            if made is not None:
                _painted_light(material)
                made[part.material] = material
        mesh.materials.append(material)
    if faces:
        mesh.polygons.foreach_set('material_index', slots)
        layer = mesh.uv_layers.new(name='UVMap')
        layer.uv.foreach_set('vector', [v for p, c in loops for v in ((p.uvs[c][0], 1 - p.uvs[c][1]) if p.uvs else (0, 0))])
        if colored:
            colors = mesh.color_attributes.new('Color', 'BYTE_COLOR', 'CORNER')
            colors.data.foreach_set('color_srgb', [v / 255 for p, c in loops for v in p.colors[c]])
        normals = [Vector(p.normals[c]) for p, c in loops]
        mesh.polygons.foreach_set('use_smooth', [True] * len(faces))
        mesh.normals_split_custom_set([(n.x, -n.z, n.y) if n.length else (0, 0, 1) for n in (v.normalized() for v in normals)])
    mesh.update()
    _mesh.weights = list(place)
    return mesh


def _weights(item, geometry, frames):
    groups = {}
    for vertex, (_, weights) in enumerate(_mesh.weights):
        for bone, weight in weights or ():
            if bone < len(frames):
                if bone not in groups:
                    groups[bone] = item.vertex_groups.new(name=frames[bone])
                groups[bone].add((vertex,), weight, 'REPLACE')


def fingerprint(item):
    """Says whether a mesh was changed since it was imported."""
    mesh, check = item.data, hashlib.sha1()

    def add(values, name, width, kind=np.float32):
        data = np.empty(len(values) * width, dtype=kind)
        values.foreach_get(name, data)
        check.update(data.tobytes())
    add(mesh.vertices, 'co', 3)
    add(mesh.loops, 'vertex_index', 1, np.int32)
    add(mesh.polygons, 'loop_total', 1, np.int32)
    add(mesh.polygons, 'material_index', 1, np.int32)
    if mesh.loops:
        add(mesh.corner_normals, 'vector', 3)
    if mesh.uv_layers.active:
        add(mesh.uv_layers.active.uv, 'vector', 2)
    if mesh.color_attributes.get('Color'):
        add(mesh.color_attributes['Color'].data, 'color', 4)
    names = [g.name for g in item.vertex_groups]
    check.update(repr([(v.index, sorted((names[g.group], round(g.weight, 6)) for g in v.groups)) for v in mesh.vertices]).encode())
    check.update(repr([(s.material.get('br4_material') if s.material else None) for s in item.material_slots]).encode())
    return check.hexdigest()


# ---------------------------------------------------------------- models: out

def find_armature(context):
    item = context.object
    while item and item.type != 'ARMATURE':
        item = item.parent or next((m.object for m in item.modifiers if m.type == 'ARMATURE'), None)
    if item is None or 'br4_file' not in item:
        there = [o for o in context.scene.objects if o.type == 'ARMATURE' and 'br4_file' in o and family(o)[0] == o]
        if len(there) != 1:                                 # with only one there is nothing to choose
            raise Problem('Select the model first. Click on any part of it' if there else 'Import a model with this plugin first')
        return there[0]
    return item


def family(armature):
    """The body first, then its head and hands."""
    body = armature
    while body.parent and body.parent.type == 'ARMATURE' and 'br4_file' in body.parent:
        body = body.parent
    return [body] + [o for o in body.children if o.type == 'ARMATURE' and 'br4_file' in o]


def _part_number(path):
    """'02' for 0000_02_ps2.dff and 0010_02_cmp.anm, '' for a body."""
    found = re.match(r'\d{4}_(\d\d)(?!\d)', os.path.basename(path))
    return found[1] if found else ''


def _meant_for(armature, animation, path):
    """The body, head or hand an animation goes on, whichever of them is selected."""
    group = [armature] + [o for o in family(armature) if o != armature]
    fits = [o for o in group if len(_tracks(o)) == len(animation.tracks)]
    same = [o for o in group if _part_number(o['br4_file']) == _part_number(path)]
    return next((o for o in fits if o in same), None) or (same or fits or group)[0]


def _keep(source, path):
    """The original is the base of every export, so it must stay."""
    if os.path.normcase(os.path.abspath(source)) == os.path.normcase(os.path.abspath(path)):
        raise Problem('Save it in another folder. This is the original file, and it is needed for the next export')


def _parts(armature):
    """The meshes of a model by the number of the part they stand for."""
    found = {}
    for item in bpy.data.objects:
        if item.type == 'MESH' and 'br4_geometry' in item and item.parent == armature:
            number = item['br4_geometry']
            if number in found:
                raise Problem('%s and %s both stand for part %d. Join them into one' % (found[number].name, item.name, number))
            found[number] = item
    return found


def _off_collections(context):
    """The collections that are switched off in the list of the scene, with all in them."""
    found = set()

    def look(layer, off):
        off = off or layer.exclude or layer.hide_viewport or layer.collection.hide_viewport
        if off:
            found.add(layer.collection)
        for child in layer.children:
            look(child, off)
    look(context.view_layer.layer_collection, False)
    return found


def _turned_off(context, item):
    """Whether someone hid a part. The rough shapes for the shadow are always hidden, so with them it says nothing."""
    if '_simple' in item.name:
        return False
    if item.hide_viewport or item.name not in context.view_layer.objects or item.hide_get():
        return True
    off = _off_collections(context)
    return bool(item.users_collection) and all(c in off for c in item.users_collection)


def _left_out(context, armature, clump, hidden=True):
    """The parts that are not to be in the game: deleted, without faces, or hidden."""
    found = _parts(armature)
    return [n for _, n in clump.atomics if n not in found or not found[n].data.polygons or (hidden and _turned_off(context, found[n]))]


def _tiny(mesh):
    """Makes it one triangle that is too small to see."""
    x, y, z = mesh.points[0]
    for what in ('uvs', 'normals', 'colors', 'weights'):
        if getattr(mesh, what) is not None:
            setattr(mesh, what, [getattr(mesh, what)[0]] * 3)
    mesh.points = [(x, y, z), (x + .0005, y, z), (x, y + .0005, z)]
    return mesh


def _empty(geometry, name):
    """For a part that is left out. The game needs every part to be there with all its materials: if one is missing,
    loading never ends."""
    if geometry.morph or any(m.locked for m in geometry.meshes):
        raise Problem('%s cannot be left out: it is in a form that can only be imported' % name)
    for mesh in geometry.meshes:
        _tiny(mesh)
    geometry.store()


def changed_parts(context, armature, hidden=True):
    """The head and hands of a fighter that were changed. They are files of their own."""
    def changed(part):
        with open(part['br4_file'], 'rb') as f:
            clump = dff.Clump(f.read())
        return _left_out(context, part, clump, hidden) or any(m.get('br4_same') != fingerprint(m) for m in _parts(part).values())
    return [a for a in armature.children if a.type == 'ARMATURE' and os.path.isfile(a.get('br4_file', '')) and changed(a)]


def deleted_parts(armature):
    """The files of a head or hands that were imported with the body and are not in the scene any more."""
    there = {a.get('br4_file') for a in armature.children}
    return [f for f in armature.get('br4_with', '').split('\n') if f and f not in there and os.path.isfile(f)]


def export_nothing(source, path):
    _keep(source, path)
    with open(source, 'rb') as f:
        clump = dff.Clump(f.read())
    for number, geometry in enumerate(clump.geometries):
        _empty(geometry, '%s, part %d' % (os.path.basename(source), number))
    with open(path, 'wb') as f:
        f.write(clump.write())


def export_model(context, armature, path, hidden=True):
    """Writes the model. The file it came from is the base: everything that was not changed stays as it is.
    Returns the names of what was changed and of what was left out."""
    source = armature['br4_file']
    _keep(source, path)
    if not os.path.isfile(source):
        raise Problem('The file this model came from is needed and is not there any more: %s' % source)
    with open(source, 'rb') as f:
        data = f.read()
    if hashlib.sha1(data).hexdigest() != armature['br4_check']:
        raise Problem('The file this model came from has changed since the import: %s' % source)
    clump = dff.Clump(data)
    order = _order(clump)
    names = _names(clump)
    numbers = {names[i]: n for n, i in enumerate(order)}
    worlds = []
    for frame in clump.frames:
        own = matrix(frame.rows)
        worlds.append(worlds[frame.parent] @ own if frame.parent >= 0 else own)
    frame_of, found, changed = {g: f for f, g in clump.atomics}, _parts(armature), []
    left_out = _left_out(context, armature, clump, hidden)
    names_out = []
    for number in left_out:
        names_out.append(found[number].name if number in found else '%s_part%02d' % (armature.name, number))
        _empty(clump.geometries[number], names_out[-1])
    for number, item in sorted(found.items()):
        if number not in left_out and item.get('br4_same') != fingerprint(item):
            _store(clump.geometries[number], item, numbers, worlds[frame_of[number]])
            changed.append(item.name)
    out = clump.write()
    dff.Clump(out)
    with open(path, 'wb') as f:
        f.write(out)
    return changed, names_out


def _store(geometry, item, numbers, world, place=None):
    if geometry.morph:
        raise Problem('%s changes its shape in the game (morph). That cannot be exported yet' % item.name)
    if any(m.locked for m in geometry.meshes):
        raise Problem('%s is in a form that can only be imported' % item.name)
    mesh = item.data.copy()
    try:
        place = item.matrix_local if place is None else place
        if place != Matrix.Identity(4):
            mesh.transform(place)
            if place.determinant() < 0:                     # mirrored: the faces would look the other way
                mesh.flip_normals()
        mesh.transform(UP.inverted() if geometry.skin else (UP @ world).inverted())
        mesh.calc_loop_triangles()
        if not mesh.loop_triangles:
            raise Problem('%s has no faces left. The game needs at least one' % item.name)
        normals, uvs = mesh.corner_normals, mesh.uv_layers.active
        colors = mesh.color_attributes.get('Color')
        names, limit = [g.name for g in item.vertex_groups], geometry.skin.bones if geometry.skin else 0
        # A few of the game's own points hang on no bone. Those may stay that way.
        loose = {tuple(round(x, 3) for x in p) for m in geometry.meshes if m.weights for p, w in zip(m.points, m.weights)
                 if not sum(x for _, x in w)}
        weights = {}
        parts = {}
        for triangle in mesh.loop_triangles:
            slot = item.material_slots[triangle.material_index].material if item.material_slots else None
            material = slot.get('br4_material', 0) if slot else 0
            if material >= len(geometry.materials):
                raise Problem('%s uses the material %s, which this part did not have before' % (item.name, slot.name))
            corners, ids, faces = parts.setdefault(material, ([], {}, []))
            face = []
            for loop in triangle.loops:
                vertex = mesh.loops[loop].vertex_index
                if geometry.skin and vertex not in weights:
                    point = mesh.vertices[vertex]
                    weights[vertex] = _bones(item, point, names, numbers, limit, tuple(round(x, 3) for x in point.co) in loose)
                uv = uvs.uv[loop].vector if uvs else (0, 0)
                n = normals[loop].vector
                corner = (tuple(mesh.vertices[vertex].co), (uv[0], 1 - uv[1]), tuple(max(-127, min(127, round(v * 127))) for v in n),
                          _color(colors, loop, vertex) if geometry.meshes[0].colors is not None else None, weights.get(vertex))
                if corner not in ids:
                    ids[corner] = len(corners)
                    corners.append(corner)
                face.append(ids[corner])
            if len(set(face)) == 3:
                faces.append(tuple(face))
    finally:
        bpy.data.meshes.remove(mesh)
    built = {material: dff.build_mesh(geometry, material, corners, faces) for material, (corners, _, faces) in parts.items() if faces}
    if not built:
        raise Problem('%s has no faces left. The game needs at least one' % item.name)
    # Every material stays, also one that nothing uses any more. See _empty.
    geometry.meshes = [built.pop(m.material, None) or _tiny(m) for m in geometry.meshes] + [built[m] for m in sorted(built)]
    if geometry.skin:
        used = {b for m in geometry.meshes for w in m.weights for b, _ in w}
        if used - set(geometry.skin.used):
            geometry.skin.used = sorted(used | set(geometry.skin.used))
        geometry.skin.most = max(geometry.skin.most, max(len(w) for m in geometry.meshes for w in m.weights))
        geometry.skin.store()
    geometry.store()


def _color(colors, loop, vertex):
    if colors is None:
        return 128, 128, 128, 128
    place = loop if colors.domain == 'CORNER' else vertex
    return tuple(max(0, min(255, round(v * 255))) for v in colors.data[place].color_srgb)


def _bones(item, vertex, names, numbers, limit, loose=False):
    """Up to four bones, the strongest first, adding up to 1."""
    found = sorted(((g.weight, numbers[names[g.group]]) for g in vertex.groups if names[g.group] in numbers and g.weight > 1e-4), reverse=True)[:4]
    found = [(w, b) for w, b in found if b < limit]
    total = sum(w for w, _ in found)
    if not total and loose:
        return ((0, 0.0),)
    if not total:
        raise Problem('%s has points that hang on no bone (point %d). Give them a weight' % (item.name, vertex.index))
    if abs(total - 1) > 1e-3:
        found = [(w / total, b) for w, b in found]
    return tuple((b, w) for w, b in found)


# ---------------------------------------------------------------- animations

def _tracks(armature):
    bones = sorted((b for b in armature.pose.bones if 'br4_bone' in b.bone), key=lambda b: b.bone['br4_bone'])
    if not bones:
        raise Problem('Select the skeleton of a model that was imported with this plugin')
    return bones


def _curve(action, armature, bone, what, index):
    path = bone.path_from_id(what)
    if hasattr(action, 'fcurve_ensure_for_datablock'):      # Blender 5
        return action.fcurve_ensure_for_datablock(armature, path, index=index, group_name=bone.name)
    return action.fcurves.new(path, index=index, action_group=bone.name)


def import_animation(context, armature, path):
    with open(path, 'rb') as f:
        data = f.read()
    try:
        animation = anm.Animation.read(data)
    except (ValueError, struct.error) as error:
        raise Problem('%s is not an animation this plugin can read (%s)' % (os.path.basename(path), error))
    armature = _meant_for(armature, animation, path)
    bones, held = _tracks(armature), _held(armature)
    if len(bones) != len(animation.tracks):
        raise Problem('%s does not fit this model. %s' % (os.path.basename(path), _other_body(armature, bones, animation, path)))
    action = new_action(armature, os.path.splitext(os.path.basename(path))[0])
    action['br4_kind'], action['br4_length'], action['br4_flags'] = animation.kind, animation.length, animation.flags
    # A hand's animation also says where the hand is in the scene. The arm does that here, so it is only kept for the export.
    action['br4_held'] = json.dumps({b.name: t for b, t in zip(bones, animation.tracks) if b.name in held})
    for bone, track in zip(bones, animation.tracks):
        if bone.name in held:
            continue
        rest = _rest_local(bone.bone).inverted()
        rows = [(time, Matrix.LocRotScale(Vector(place), Quaternion((turn[3], *turn[:3])), None)) for time, turn, place in track]
        write_keys(action, armature, bone, [(time, BACK @ (rest @ m) @ TURN) for time, m in rows])
    show(context, animation.length)
    return action, _other_body(armature, bones, animation, path), armature


def _misplaced(animation, places):
    """How many bones are somewhere else than in the skeleton, 0 to 1. The first ones move the whole body."""
    pairs = list(zip(animation.tracks, places))[3:]
    return sum((Vector(t[0][2]) - Vector(p)).length > .03 for t, p in pairs) / max(1, len(pairs))


def _other_body(armature, bones, animation, source):
    """None when the animation fits, or else a hint for which model it is."""
    own = armature.get('br4_file', '')
    if len(bones) == len(animation.tracks):
        same = [re.sub(r'(_ps2|_cmp)?\.\w+$', '', os.path.basename(p).lower()) for p in (own, source)]
        # Small things often have all their bones moved, which says nothing. The same file name does.
        if len(bones) <= 6 or same[0] == same[1] or _misplaced(animation, [_rest_local(b.bone).translation for b in bones]) < .3:
            return None
    folder = os.path.dirname(own)
    # Scenes with two fighters have the animations of both, so the other fighters' bodies are looked at too.
    others = [os.path.join(os.path.dirname(folder), f) for f in sorted(os.listdir(os.path.dirname(folder)))] if os.path.isdir(folder) else []
    for place in [[folder], [f for f in others if f != folder and os.path.isdir(f)]]:
        better = []
        for where in place:
            for name in sorted(os.listdir(where)) if os.path.isdir(where) else ():
                path = os.path.join(where, name)
                if name.lower().endswith('.dff') and path != own and (where == folder or name[:4].isdigit()):
                    rows = _skeleton_of(path)
                    if len(rows) == len(animation.tracks) and _misplaced(animation, rows) < .1:
                        better.append(os.path.basename(where) + '/' + name)
        if better:
            return 'It was made for ' + ' or '.join(better[:3])
    return 'It was made for another model'


def _skeleton_of(path, known={}):
    """Where a model's bones are, each inside its parent."""
    key = path, os.path.getmtime(path)
    if key not in known:
        try:
            with open(path, 'rb') as f:
                clump = dff.Clump(f.read(), bones_only=True)
            known[key] = [clump.frames[i].rows[3] for i in _order(clump)]
        except (ValueError, struct.error, StopIteration, AttributeError):
            known[key] = []
    return known[key]


def new_action(armature, name):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    if not armature.animation_data:
        armature.animation_data_create()
    armature.animation_data.action = action
    if hasattr(action, 'slots') and not action.slots:
        slot = action.slots.new(id_type='OBJECT', name=armature.name)
        armature.animation_data.action_slot = slot
    for bone in armature.pose.bones:
        bone.matrix_basis = Matrix.Identity(4)
    return action


def write_keys(action, armature, bone, keys, what=('location', 'rotation_quaternion')):
    """keys: (seconds, matrix for the pose bone)."""
    turns, before = [], None
    for _, m in keys:
        turn = m.to_quaternion()
        if before and before.dot(turn) < 0:
            turn.negate()
        turns.append(turn)
        before = turn
    values = [('location', i, [m.translation[i] for _, m in keys]) for i in range(3)]
    values += [('rotation_quaternion', i, [t[i] for t in turns]) for i in range(4)]
    for channel, index, numbers in values:
        if channel not in what:
            continue
        points = _curve(action, armature, bone, channel, index).keyframe_points
        points.add(len(keys))
        points.foreach_set('co', [v for (time, _), n in zip(keys, numbers) for v in (time * FPS, n)])
        for point in points:
            point.interpolation = 'LINEAR'


def show_textures(context):
    if context.scene.render.engine == 'BLENDER_WORKBENCH':
        return                                              # it has no such view
    for area in context.screen.areas if context.screen else ():
        if area.type == 'VIEW_3D' and area.spaces.active.shading.type == 'SOLID':
            area.spaces.active.shading.type = 'MATERIAL'


def show(context, length):
    scene = context.scene
    scene.render.fps, scene.render.fps_base = FPS, 1
    scene.frame_start, scene.frame_end = 0, max(1, math.ceil(length * FPS))
    scene.frame_set(0)


def curves_of(armature):
    """The curves of the action that is playing on the armature."""
    data = armature.animation_data
    action = data.action if data else None
    if not action:
        raise Problem('This skeleton has no animation. Import or make one first')
    if hasattr(action, 'layers') and action.layers:
        slot, out = data.action_slot, []
        for layer in action.layers:
            for strip in layer.strips:
                bag = strip.channelbag(slot) if slot else None
                out += list(bag.fcurves) if bag else []
        return action, out
    return action, list(getattr(action, 'fcurves', ()))


def export_animation(context, armature, path, every_frame=False):
    bones = _tracks(armature)
    action, curves = curves_of(armature)
    scene = context.scene
    first, last = action.frame_range
    first = min(0, first)
    length = max(1, last - first) / scene.render.fps * scene.render.fps_base
    if 'br4_length' in action and abs(action['br4_length'] - length) < .5 / FPS:
        length = action['br4_length']
    fps = scene.render.fps / scene.render.fps_base
    times = {bone.name: {first, last} for bone in bones}
    whole = {first + i for i in range(int(last - first) + 1)} | {last}
    paths = {bone.path_from_id(what): bone.name for bone in bones
             for what in ('location', 'rotation_quaternion', 'rotation_euler', 'rotation_axis_angle')}
    for curve in curves:
        name = paths.get(curve.data_path)
        if name:
            times[name].update(p.co[0] for p in curve.keyframe_points)
            if any(p.interpolation != 'LINEAR' for p in curve.keyframe_points):
                times[name].update(whole)                   # soft curves: the game only knows straight lines
    if every_frame or any(bone.constraints for bone in armature.pose.bones):
        times = {name: set(whole) for name in times}
    here, tracks = scene.frame_current, {bone.name: [] for bone in bones}
    simple = not every_frame and not armature.animation_data.drivers and not any(
        bone.constraints or bone.rotation_mode != 'QUATERNION' for bone in armature.pose.bones)
    if simple:                                              # only keys move the bones: no need to play it
        own = {}
        for curve in curves:
            own.setdefault(curve.data_path, {})[curve.array_index] = curve
        for bone in bones:
            rest, place, turn = _rest_local(bone.bone), own.get(bone.path_from_id('location'), {}), own.get(bone.path_from_id('rotation_quaternion'), {})
            for time in sorted(times[bone.name]):
                basis = Matrix.LocRotScale(
                    Vector([place[i].evaluate(time) if i in place else bone.location[i] for i in range(3)]),
                    Quaternion([turn[i].evaluate(time) if i in turn else bone.rotation_quaternion[i] for i in range(4)]).normalized(), None)
                m = rest @ TURN @ basis @ BACK
                q = m.to_quaternion()
                tracks[bone.name].append((min(length, max(0, (time - first) / fps)), (q.x, q.y, q.z, q.w), tuple(m.translation)))
    for time in () if simple else sorted(set().union(*times.values())):
        scene.frame_set(math.floor(time), subframe=time - math.floor(time))
        context.view_layer.update()
        for bone in bones:
            if time in times[bone.name]:
                m = UP.inverted() @ bone.matrix @ BACK
                if bone.parent:
                    m = (UP.inverted() @ bone.parent.matrix @ BACK).inverted() @ m
                turn = m.to_quaternion()
                tracks[bone.name].append((min(length, max(0, (time - first) / fps)), (turn.x, turn.y, turn.z, turn.w), tuple(m.translation)))
    if not simple:
        scene.frame_set(here)
    moved = {curve.data_path for curve in curves}
    for name, track in json.loads(action.get('br4_held', '{}')).items():
        if name in tracks and not any(path.startswith('pose.bones["%s"]' % name) for path in moved):
            tracks[name] = [(min(length, time), tuple(turn), tuple(place)) for time, turn, place in track]
    for track in tracks.values():
        track[-1] = (length,) + track[-1][1:]
        for i in range(1, len(track)):
            if sum(a * b for a, b in zip(track[i][1], track[i - 1][1])) < 0:
                track[i] = (track[i][0], tuple(-v for v in track[i][1]), track[i][2])
    animation = anm.Animation([tracks[b.name] for b in bones], length, action.get('br4_kind', anm.NORMAL), flags=action.get('br4_flags', 0))
    with open(path, 'wb') as f:
        f.write(animation.write())
    return sum(len(t) for t in animation.tracks)


def export_textures(armature, folder, only_changed):
    """Saves the model's textures as PNG, with the names a costume needs."""
    return _export_textures(armature.children, folder, only_changed)


def export_stage_textures(context, source, folder):
    return _export_textures([o for o in context.scene.objects if o.get('br4_stage') == source], folder, True)


def _export_textures(items, folder, only_changed):
    done = []
    for item in items:
        for slot in item.material_slots:
            material = slot.material
            for node in material.node_tree.nodes if material and material.node_tree else ():
                image = node.image if node.type == 'TEX_IMAGE' else None
                name = material.get('br4_texture')
                if image and name and name not in done and (not only_changed or image.is_dirty or 'br4_texture' not in image):
                    save_png(image, os.path.join(folder, os.path.splitext(name)[0] + '.png'))
                    done.append(name)
    return done


# ---------------------------------------------------------------- fight moves

UNIT = .1                                                    # places in fight moves are in tenths of a meter


def _aim(x, y, z, twist):
    """The bone's X axis turned to a direction by the shortest way, twisted around itself before (the game: 0x1122A0)."""
    way = Vector((x, y, z))
    way = way.normalized() if way.length > 1e-6 else Vector((1, 0, 0))
    return Vector((1, 0, 0)).rotation_difference(way).to_matrix().to_4x4() @ Matrix.Rotation(math.radians(twist), 4, 'X')


def _unaim(m, before):
    """The other way round. before: the twist of the key before, to stay near it."""
    m = m.to_3x3().normalized()
    way = m.col[0].normalized()
    rest = Vector((1, 0, 0)).rotation_difference(way).to_matrix().inverted() @ m
    twist = math.degrees(math.atan2(rest[2][1], rest[1][1]))
    if before is not None:
        twist += 360 * round((before - twist) / 360)
    return way.x, way.y, way.z, twist


def numbers_of(text, there):
    """'all', or numbers and ranges: 0, 23-30"""
    if text.strip().lower() in ('', 'all'):
        return list(there)
    out = []
    for piece in text.replace(';', ',').split(','):
        ends = piece.strip().split('-')
        try:
            out += range(int(ends[0]), int(ends[-1]) + 1)
        except ValueError:
            raise Problem('Write the moves like this: 0, 23-30') from None
    out = [n for n in dict.fromkeys(out) if n in there]
    if not out:
        raise Problem('There are no moves with these numbers. The file has: ' + _ranges(sorted(there)))
    return out


def _ranges(numbers):
    out = []
    for n in numbers:
        if out and out[-1][1] == n - 1:
            out[-1][1] = n
        else:
            out.append([n, n])
    return ', '.join('%d-%d' % (a, b) if a != b else str(a) for a, b in out)


# What the moves show. Up to 143 the numbers mean the same for every fighter, the ones after are each fighter's own attacks.
MOVE_NAMES = {0: 'stance', 1: 'walk forward', 2: 'walk back', 3: 'run start', 4: 'run start stop', 5: 'run', 6: 'run stop', 7: 'hop back',
              8: 'turn around', 14: 'crouch down', 15: 'crouch up', 16: 'crouch', 17: 'crouch walk forward', 18: 'crouch walk back',
              19: 'crouch turn around', 23: 'low up', 24: 'low down', 25: 'low', 30: 'get up from front', 31: 'get up from back',
              46: 'fall on front', 48: 'jump start', 49: 'jump land', 50: 'jump', 51: 'jump fall', 102: 'fall on back',
              103: 'lie on back', 104: 'lie on front'}


def import_moves(context, armature, path, wanted='all'):
    with open(path, 'rb') as f:
        data = f.read()
    try:
        moves = mot.Moves(data)
    except struct.error as error:
        raise Problem('%s has no fight moves this plugin can read (%s)' % (os.path.basename(path), error))
    armature = family(armature)[0]                          # the head and hands go along
    bones = {b.name: b for b in _tracks(armature)}
    actions, longest = [], 0
    for number in numbers_of(wanted, moves.parts):
        move = moves.move(number)
        name = '%s_move_%03d' % (os.path.basename(os.path.dirname(path)), number)
        action = new_action(armature, name + (' ' + MOVE_NAMES[number] if number in MOVE_NAMES else ''))
        action['br4_move'], action['br4_moves'] = number, os.path.abspath(path)
        action['br4_check'] = hashlib.sha1(data).hexdigest()
        # A bone that is in the list twice: the game takes the last one.
        for track in {(t.bone, t.what): t for t in move.tracks if t.kind != mot.TIMES}.values():
            bone = bones.get(bone_name(track.bone))
            if not bone or track.what not in (mot.PLACE, mot.TURN) or not track.keys:
                continue
            if track.what == mot.TURN:
                keys = [(t, BACK @ _aim(*k) @ TURN) for t, k in track.keys]
                write_keys(action, armature, bone, keys, ('rotation_quaternion',))
            else:
                keys = [(t, Matrix.Translation(BACK @ (Vector(k[:3]) * UNIT))) for t, k in track.keys]
                write_keys(action, armature, bone, keys, ('location',))
        action['br4_same'] = curve_print(action)
        actions.append(action)
        longest = move.length
    if actions:
        show(context, longest)
    return actions


def all_curves(action):
    if hasattr(action, 'layers'):
        return [c for layer in action.layers for strip in layer.strips for bag in strip.channelbags for c in bag.fcurves]
    return list(action.fcurves)


def curve_print(action):
    check = hashlib.sha1()
    for curve in sorted(all_curves(action), key=lambda c: (c.data_path, c.array_index)):
        check.update(repr((curve.data_path, curve.array_index, [(round(p.co[0], 4), round(p.co[1], 6), p.interpolation)
                                                                for p in curve.keyframe_points])).encode())
    return check.hexdigest()


def export_moves(armature, path):
    """Writes the fighter's .mot again with all moves that were changed. The others stay as they are."""
    actions = [a for a in bpy.data.actions if 'br4_move' in a]
    if not actions:
        raise Problem('There are no fight moves here. Import some first')
    active = armature.animation_data.action if armature.animation_data else None
    source = active['br4_moves'] if active and 'br4_moves' in active else actions[0]['br4_moves']
    _keep(source, path)
    actions = [a for a in actions if a['br4_moves'] == source]
    if not os.path.isfile(source):
        raise Problem('The file the moves came from is needed and is not there any more: %s' % source)
    with open(source, 'rb') as f:
        data = f.read()
    if hashlib.sha1(data).hexdigest() != actions[0]['br4_check']:
        raise Problem('The file the moves came from has changed since the import: %s' % source)
    moves, changed, taken = mot.Moves(data), [], {}
    for action in actions:
        if action.get('br4_same') == curve_print(action):
            continue
        number = action['br4_move']
        if number in taken:
            raise Problem('%s and %s both stand for move %d' % (taken[number], action.name, number))
        if number not in moves.parts:
            raise Problem('%s: the file has no move %d' % (action.name, number))
        taken[number] = action.name
        moves.replace(_move(action, armature, moves.move(number)))
        changed.append(number)
    with open(path, 'wb') as f:
        f.write(moves.write())
    return sorted(changed)


def _move(action, armature, old):
    curves = {}
    for curve in all_curves(action):
        curves.setdefault(curve.data_path, {})[curve.array_index] = curve
    kinds = {(t.bone, t.what): t.kind for t in old.tracks}
    own_bones = {bone_number(b.name) for b in _tracks(armature)}
    # Tracks for bones that only other bodies of the fighter have (a beast's ears) stay as they are.
    tracks, kept = [], [t for t in old.tracks if t.kind != mot.TIMES and (t.what not in (mot.PLACE, mot.TURN) or t.bone not in own_bones)]
    last = max([p.co[0] for paths in curves.values() for c in paths.values() for p in c.keyframe_points] or [0])
    length = old.length if abs(last / FPS - old.length) < .5 / FPS else last / FPS
    for bone in _tracks(armature):
        number = bone_number(bone.name)
        if bone.name != bone_name(number):
            continue
        if curves.get(bone.path_from_id('rotation_euler')):
            raise Problem('%s: %s turns with euler angles. Set its rotation mode to quaternion' % (action.name, bone.name))
        for what, channel, count in ((mot.PLACE, 'location', 3), (mot.TURN, 'rotation_quaternion', 4)):
            own = curves.get(bone.path_from_id(channel))
            if not own:
                continue
            points = [p for c in own.values() for p in c.keyframe_points]
            times = {round(p.co[0], 3) for p in points}
            if any(p.interpolation != 'LINEAR' for p in points):    # the game only knows straight lines
                times |= {float(f) for f in range(math.floor(min(times)), math.ceil(max(times)) + 1)}
            keys, twist = [], None
            for time in sorted(times):
                values = [own[i].evaluate(time) if i in own else float(channel != 'location' and i == 0) for i in range(count)]
                if what == mot.PLACE:
                    keys.append((time / FPS, tuple(v / UNIT for v in TURN @ Vector(values)) + (0,)))
                else:
                    aim = _unaim(TURN @ Quaternion(values).normalized().to_matrix().to_4x4() @ BACK, twist)
                    if abs(aim[3]) > 270 and keys and time / FPS - keys[-1][0] < 1.5 / FPS:
                        # Large numbers get coarse. From one frame to the next nothing is blended, so a full turn may go.
                        aim = aim[:3] + (aim[3] - 360 * round(aim[3] / 360),)
                    twist = aim[3]
                    keys.append((time / FPS, aim))
            tracks.append(mot.Track(kinds.get((number, what), 0x02020020 | what), number, keys, length))
    order = {(t.bone, t.what): i for i, t in enumerate(old.tracks)}
    tracks = sorted(tracks + kept, key=lambda t: order.get((t.bone, t.what), 999))
    times = sorted({t for track in tracks for t, _ in track.keys})
    return mot.Move(old.number, old.step, length, [mot.Track(mot.TIMES, -1, [(t, None) for t in times], length)] + tracks)
