"""Packs the plugin into io_bloody_roar_4.zip, the file Blender installs: python tools/blender/pack.py"""
import os
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = 'io_bloody_roar_4'

with zipfile.ZipFile(os.path.join(HERE, NAME + '.zip'), 'w', zipfile.ZIP_DEFLATED) as out:
    for name in sorted(os.listdir(os.path.join(HERE, NAME))):
        if name.endswith('.py'):
            with open(os.path.join(HERE, NAME, name), 'rb') as f:   # always the same date, so the same files make the same zip
                out.writestr(zipfile.ZipInfo(NAME + '/' + name), f.read(), zipfile.ZIP_DEFLATED)
print('Made', NAME + '.zip')
