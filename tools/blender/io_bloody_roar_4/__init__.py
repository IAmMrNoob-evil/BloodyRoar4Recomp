"""Bloody Roar 4 for Blender: models, textures and animations, in and out."""
import importlib
import os
import sys

import bpy
from bpy.props import BoolProperty, CollectionProperty, StringProperty
from bpy_extras.io_utils import ExportHelper, ImportHelper

# Installed over an older version, Blender keeps that one's files in memory until it is started again. This takes the new ones.
for _name in ('anm', 'dff', 'ground', 'mot', 'txd', 'walls', 'convert'):
    if __name__ + '.' + _name in sys.modules:
        importlib.reload(sys.modules[__name__ + '.' + _name])

from . import convert

bl_info = {
    'name': 'Bloody Roar 4',
    'author': 'dev /w ai',
    'version': (1, 3, 0),
    'blender': (4, 2, 0),
    'location': 'File > Import / Export, and the BR4 tab of the 3D view (N)',
    'description': 'Imports and exports models, textures and animations of Bloody Roar 4 (PS2)',
    'category': 'Import-Export',
}


def report(operator, work):
    """Runs work and shows what went wrong in plain words."""
    try:
        return work()
    except convert.Problem as problem:
        operator.report({'ERROR'}, str(problem))
    return None


class BR4_OT_import_model(bpy.types.Operator, ImportHelper):
    """Import Bloody Roar 4 models with their skeleton and textures"""
    bl_idname = 'import_scene.br4_model'
    bl_label = 'Import model'
    bl_options = {'UNDO'}
    filename_ext = '.dff'
    filter_glob: StringProperty(default='*.dff', options={'HIDDEN'})
    files: CollectionProperty(type=bpy.types.OperatorFileListElement, options={'HIDDEN', 'SKIP_SAVE'})
    directory: StringProperty(subtype='DIR_PATH', options={'HIDDEN', 'SKIP_SAVE'})
    textures: BoolProperty(name='Textures', default=True, description='Look for the textures in the .txd files of the same folder')
    parts: BoolProperty(name='Head and hands', default=True, description='For a fighter: also import the head and hands, which are files of their own')

    def execute(self, context):
        paths = [os.path.join(self.directory, f.name) for f in self.files if f.name] or [self.filepath]
        done = 0
        for path in paths:
            result = report(self, lambda: convert.import_fighter(context, path, self.textures, self.parts))
            if result:
                done += 1
                if result[1]:
                    self.report({'WARNING'}, 'Textures not found: ' + ', '.join(result[1]))
        return {'FINISHED'} if done else {'CANCELLED'}


class BR4_OT_export_model(bpy.types.Operator, ExportHelper):
    """Export the selected Bloody Roar 4 model. Parts that were not changed stay exactly as they were"""
    bl_idname = 'export_scene.br4_model'
    bl_label = 'Export model'
    filename_ext = '.dff'
    filter_glob: StringProperty(default='*.dff', options={'HIDDEN'})
    textures: BoolProperty(name='Changed textures as PNG', default=True, description='Save textures that were painted or replaced next to the model')
    hidden: BoolProperty(name='Leave out hidden parts', default=True, description='Parts that are hidden here, with the eye in the list of the scene, are not in the game either. Deleted ones never are')

    def invoke(self, context, event):
        armature = report(self, lambda: convert.find_armature(context))
        if not armature:
            return {'CANCELLED'}
        self.filepath = os.path.basename(armature['br4_file'])
        return super().invoke(context, event)

    def execute(self, context):
        def work():
            armature = convert.find_armature(context)
            folder = os.path.dirname(self.filepath)
            changed, gone = convert.export_model(context, armature, self.filepath, self.hidden)
            pictures = convert.export_textures(armature, folder, True) if self.textures else []
            for part in convert.changed_parts(context, armature, self.hidden):    # head and hands, next to the body
                more, less = convert.export_model(context, part, os.path.join(folder, os.path.basename(part['br4_file'])), self.hidden)
                changed += more
                gone += less
            for part in armature.children if self.textures else ():
                if part.type == 'ARMATURE':
                    pictures += convert.export_textures(part, folder, True)
            for file in convert.deleted_parts(armature):
                convert.export_nothing(file, os.path.join(folder, os.path.basename(file)))
                gone.append(os.path.basename(file))
            return changed, gone, pictures
        result = report(self, work)
        if not result:
            return {'CANCELLED'}
        if result[1]:
            self.report({'WARNING'}, 'Left out, so not in the game: ' + ', '.join(result[1]))
        self.report({'INFO'}, 'Saved. Changed parts: %d, left out: %d, textures: %d' % (len(result[0]), len(result[1]), len(result[2])))
        return {'FINISHED'}


class BR4_OT_import_stage(bpy.types.Operator, ImportHelper):
    """Import a stage with its floor, its walls and textures"""
    bl_idname = 'import_scene.br4_stage'
    bl_label = 'Import stage'
    bl_options = {'UNDO'}
    filename_ext = '.bsp'
    filter_glob: StringProperty(default='*.bsp', options={'HIDDEN'})
    textures: BoolProperty(name='Textures', default=True, description='Look for the textures in the .txd files of the same folder')
    things: BoolProperty(name='Everything else in it', default=True, description='Also import the other models of the folder: buildings, sky, lights, smoke, things that break')
    animations: BoolProperty(name='Animations', default=True, description='Give each of these models its own animation, which also puts it in its place')
    walls: BoolProperty(name='Walls', default=True, description='Also show the walls as boxes, out of the file 0000.seq of the same folder')

    def execute(self, context):
        result = report(self, lambda: convert.import_stage(context, self.filepath, self.textures, self.things, self.animations, self.walls))
        if not result:
            return {'CANCELLED'}
        if result[1]:
            self.report({'WARNING'}, 'Textures not found: ' + ', '.join(sorted(set(result[1]))))
        return {'FINISHED'}


class BR4_OT_export_stage(bpy.types.Operator, ExportHelper):
    """Export the scenery of a stage (0000_ps2.bsp), imported with Import stage. Pieces that were not changed stay exactly as they were"""
    bl_idname = 'export_scene.br4_stage'
    bl_label = 'Export scenery'
    filename_ext = '.bsp'
    filter_glob: StringProperty(default='*.bsp', options={'HIDDEN'})
    textures: BoolProperty(name='Changed textures as PNG', default=True, description='Save textures that were painted or replaced next to it')
    hidden: BoolProperty(name='Leave out hidden pieces', default=True, description='Pieces that are hidden here, with the eye in the list of the scene, are not in the game either')

    def invoke(self, context, event):
        source = report(self, lambda: convert.find_stage(context))
        if not source:
            return {'CANCELLED'}
        self.filepath = os.path.basename(source)
        return super().invoke(context, event)

    def execute(self, context):
        def work():
            source = convert.find_stage(context)
            done = convert.export_stage(context, source, self.filepath, self.hidden)
            pictures = convert.export_stage_textures(context, source, os.path.dirname(self.filepath)) if self.textures else []
            return *done, pictures
        done = report(self, work)
        if not done:
            return {'CANCELLED'}
        if done[1]:
            self.report({'WARNING'}, 'Left out, so not in the game: ' + ', '.join(done[1]))
        self.report({'INFO'}, 'Saved. Changed pieces: %d, left out: %d, textures: %d' % tuple(map(len, done)))
        return {'FINISHED'}


class BR4_OT_import_walls(bpy.types.Operator, ImportHelper):
    """Show the walls of a stage as boxes, out of its file 0000.seq. Red stops the fighters, orange is where a wall takes hits, blue is the floor they stand on"""
    bl_idname = 'import_scene.br4_walls'
    bl_label = 'Import walls'
    bl_options = {'UNDO'}
    filename_ext = '.seq'
    filter_glob: StringProperty(default='*.seq', options={'HIDDEN'})

    def execute(self, context):
        made = report(self, lambda: convert.import_walls(context, self.filepath))
        if not made:
            return {'CANCELLED'}
        self.report({'INFO'}, '%d boxes' % len(made))
        return {'FINISHED'}


class BR4_OT_export_walls(bpy.types.Operator, ExportHelper):
    """Export the walls of a stage (0000.seq) after moving their boxes or changing their size"""
    bl_idname = 'export_scene.br4_walls'
    bl_label = 'Export walls'
    filename_ext = '.seq'
    filter_glob: StringProperty(default='*.seq', options={'HIDDEN'})

    def invoke(self, context, event):
        source = report(self, lambda: convert.find_walls(context))
        if not source:
            return {'CANCELLED'}
        self.filepath = os.path.basename(source)
        return super().invoke(context, event)

    def execute(self, context):
        done = report(self, lambda: convert.export_walls(context, convert.find_walls(context), self.filepath))
        if not done:
            return {'CANCELLED'}
        if done[1]:
            self.report({'WARNING'}, 'A wall cannot be turned. The box around it was saved for: ' + ', '.join(done[1]))
        self.report({'INFO'}, 'Saved. Changed boxes: %d' % done[0])
        return {'FINISHED'}


class BR4_OT_export_ground(bpy.types.Operator, ExportHelper):
    """Export the hidden floor of a stage (0100_ps2.bsp), imported with Import stage. Fighters do not stand on it, and it is not the walls"""
    bl_idname = 'export_scene.br4_ground'
    bl_label = 'Export hidden floor'
    filename_ext = '.bsp'
    filter_glob: StringProperty(default='*.bsp', options={'HIDDEN'})

    def invoke(self, context, event):
        item = report(self, lambda: convert.find_ground(context))
        if not item:
            return {'CANCELLED'}
        self.filepath = os.path.basename(item['br4_ground'])
        return super().invoke(context, event)

    def execute(self, context):
        done = report(self, lambda: convert.export_ground(context, convert.find_ground(context), self.filepath))
        if not done:
            return {'CANCELLED'}
        if done[1]:
            self.report({'WARNING'}, '%d triangles face down. Turn them over (Mesh > Normals > Flip)' % done[1])
        self.report({'INFO'}, 'Saved. Triangles: %d' % done[0])
        return {'FINISHED'}


class BR4_OT_import_animation(bpy.types.Operator, ImportHelper):
    """Import animations onto the selected fighter or thing. Each file becomes an action. Hand animations go on the hands"""
    bl_idname = 'import_anim.br4_animation'
    bl_label = 'Import animation'
    bl_options = {'UNDO'}
    filename_ext = '.anm'
    filter_glob: StringProperty(default='*.anm;*.mot', options={'HIDDEN'})
    files: CollectionProperty(type=bpy.types.OperatorFileListElement, options={'HIDDEN', 'SKIP_SAVE'})
    directory: StringProperty(subtype='DIR_PATH', options={'HIDDEN', 'SKIP_SAVE'})

    def execute(self, context):
        armature = report(self, lambda: convert.find_armature(context))
        if not armature:
            return {'CANCELLED'}
        paths = [os.path.join(self.directory, f.name) for f in self.files if f.name] or [self.filepath]
        done, wrong = [], []
        for path in paths:
            try:
                if path.lower().endswith('.mot'):
                    done += ['%d moves' % len(convert.import_moves(context, armature, path))]
                    continue
                action, other, where = convert.import_animation(context, armature, path)
                done.append('%s on %s' % (action.name, where.name))
                if other:
                    wrong.append('%s does not fit this model. %s' % (os.path.basename(path), other))
            except convert.Problem as problem:
                wrong.append(str(problem))
        if wrong:
            more = ' (and %d more files that do not fit)' % (len(wrong) - 1) if len(wrong) > 1 else ''
            self.report({'WARNING'} if done else {'ERROR'}, wrong[0] + more)
        if done:
            self.report({'INFO'}, 'Imported: ' + (', '.join(done) if len(done) < 4 else '%d animations' % len(done)))
        return {'FINISHED'} if done else {'CANCELLED'}


class BR4_OT_export_animation(bpy.types.Operator, ExportHelper):
    """Export the animation that is playing on the selected skeleton"""
    bl_idname = 'export_anim.br4_animation'
    bl_label = 'Export animation'
    filename_ext = '.anm'
    filter_glob: StringProperty(default='*.anm', options={'HIDDEN'})
    every_frame: BoolProperty(name='Every frame', default=False, description='A key for each bone on each frame. Only needed when something other than keys moves the bones')

    def execute(self, context):
        keys = report(self, lambda: convert.export_animation(context, convert.find_armature(context), self.filepath, self.every_frame))
        if not keys:
            return {'CANCELLED'}
        self.report({'INFO'}, 'Saved with %d keys' % keys)
        return {'FINISHED'}


class BR4_OT_import_moves(bpy.types.Operator, ImportHelper):
    """Import fight moves onto the selected fighter. Each move becomes an action"""
    bl_idname = 'import_anim.br4_moves'
    bl_label = 'Import fight moves'
    bl_options = {'UNDO'}
    filename_ext = '.mot'
    filter_glob: StringProperty(default='*.mot', options={'HIDDEN'})
    moves: StringProperty(name='Moves', default='all', description='all, or numbers like this: 0, 23-30')

    def execute(self, context):
        actions = report(self, lambda: convert.import_moves(context, convert.find_armature(context), self.filepath, self.moves))
        if not actions:
            return {'CANCELLED'}
        self.report({'INFO'}, '%d moves imported' % len(actions))
        return {'FINISHED'}


class BR4_OT_export_moves(bpy.types.Operator, ExportHelper):
    """Export the fighter's moves. Moves that were not changed stay exactly as they were"""
    bl_idname = 'export_anim.br4_moves'
    bl_label = 'Export fight moves'
    filename_ext = '.mot'
    filter_glob: StringProperty(default='*.mot', options={'HIDDEN'})

    def execute(self, context):
        changed = report(self, lambda: convert.export_moves(convert.family(convert.find_armature(context))[0], self.filepath))
        if changed is None:
            return {'CANCELLED'}
        self.report({'INFO'}, 'Saved. Changed moves: ' + (', '.join(map(str, changed)) or 'none'))
        return {'FINISHED'}


class BR4_OT_export_textures(bpy.types.Operator):
    """Save all textures of the selected model as PNG"""
    bl_idname = 'export_image.br4_textures'
    bl_label = 'Export textures'
    directory: StringProperty(subtype='DIR_PATH')

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        done = report(self, lambda: convert.export_textures(convert.find_armature(context), self.directory, False))
        if done is None:
            return {'CANCELLED'}
        self.report({'INFO'}, '%d textures saved' % len(done))
        return {'FINISHED'}


class BR4_PT_panel(bpy.types.Panel):
    bl_label = 'Bloody Roar 4'
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = 'BR4'

    def draw(self, context):
        for title, buttons in (('Model', (BR4_OT_import_model, BR4_OT_export_model)),
                               ('Stage', (BR4_OT_import_stage, BR4_OT_export_stage, BR4_OT_import_walls, BR4_OT_export_walls, BR4_OT_export_ground)),
                               ('Animation', (BR4_OT_import_animation, BR4_OT_export_animation)),
                               ('Fight moves', (BR4_OT_import_moves, BR4_OT_export_moves)),
                               ('Textures', (BR4_OT_export_textures,))):
            box = self.layout.box()
            box.label(text=title)
            for button in buttons:
                box.operator(button.bl_idname, icon='IMPORT' if 'import' in button.bl_idname else 'EXPORT')
        self.layout.label(text='Version ' + convert.VERSION)


def menu_import(self, context):
    self.layout.operator(BR4_OT_import_model.bl_idname, text='Bloody Roar 4 model (.dff)')
    self.layout.operator(BR4_OT_import_stage.bl_idname, text='Bloody Roar 4 stage (.bsp)')
    self.layout.operator(BR4_OT_import_walls.bl_idname, text='Bloody Roar 4 walls of a stage (.seq)')
    self.layout.operator(BR4_OT_import_animation.bl_idname, text='Bloody Roar 4 animation (.anm)')
    self.layout.operator(BR4_OT_import_moves.bl_idname, text='Bloody Roar 4 fight moves (.mot)')


def menu_export(self, context):
    self.layout.operator(BR4_OT_export_model.bl_idname, text='Bloody Roar 4 model (.dff)')
    self.layout.operator(BR4_OT_export_stage.bl_idname, text='Bloody Roar 4 scenery of a stage (.bsp)')
    self.layout.operator(BR4_OT_export_walls.bl_idname, text='Bloody Roar 4 walls of a stage (.seq)')
    self.layout.operator(BR4_OT_export_ground.bl_idname, text='Bloody Roar 4 hidden floor of a stage (.bsp)')
    self.layout.operator(BR4_OT_export_animation.bl_idname, text='Bloody Roar 4 animation (.anm)')
    self.layout.operator(BR4_OT_export_moves.bl_idname, text='Bloody Roar 4 fight moves (.mot)')


CLASSES = (BR4_OT_import_model, BR4_OT_export_model, BR4_OT_import_stage, BR4_OT_export_stage, BR4_OT_import_walls, BR4_OT_export_walls, BR4_OT_export_ground, BR4_OT_import_animation, BR4_OT_export_animation,
           BR4_OT_import_moves, BR4_OT_export_moves, BR4_OT_export_textures, BR4_PT_panel)


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)
    bpy.types.TOPBAR_MT_file_import.append(menu_import)
    bpy.types.TOPBAR_MT_file_export.append(menu_export)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(menu_import)
    bpy.types.TOPBAR_MT_file_export.remove(menu_export)
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)
