"""Puts the shaders of the folder "shaders" into shaders.inc, which is built into the game. Run it after changing one:
python -I pack.py"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(HERE, 'shaders.inc'), 'w', encoding='utf-8', newline='\n') as out:
    out.write('// Made by pack.py from the folder "shaders"; change those files instead.\n')
    for base, folders, files in os.walk(os.path.join(HERE, 'shaders')):
        folders.sort()
        for name in sorted(files):
            if name.endswith('Tex.h') or name.endswith('.txt'):
                continue
            path = os.path.join(base, name)
            # Only comments have other letters.
            text = open(path, encoding='latin-1').read().encode('ascii', 'replace').decode()
            assert ')PACK"' not in text
            out.write('{"%s", {\n' % os.path.relpath(path, os.path.join(HERE, 'shaders')).replace('\\', '/'))
            piece = ''
            for line in text.splitlines(True) + [None]: # the compiler takes at most 16 KB at once
                if piece and (line is None or len(piece) + len(line) > 12000):
                    out.write('R"PACK(' + piece + ')PACK",\n')
                    piece = ''
                piece += line or ''
            out.write('}},\n')
