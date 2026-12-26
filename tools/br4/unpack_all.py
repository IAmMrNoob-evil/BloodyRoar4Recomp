"""Unpacks every archive of the game at once, into the folders the game itself uses.
usage: python -I tools/br4/unpack_all.py [OUT folder, default extracted/files]"""
import collections
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fpk  # noqa: E402

ROOT = os.path.join(HERE, '..', '..')


def main():
    out = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'extracted', 'files'))
    done, kinds, size, archives, wrong = {}, collections.Counter(), 0, 0, []
    for base, _, files in sorted(os.walk(os.path.join(ROOT, 'game', 'FPACK'))):
        for archive in sorted(f for f in files if f.upper().endswith('.FPK')):
            archives += 1
            with open(os.path.join(base, archive), 'rb') as f:
                data = f.read()
            for name, offset, packed, full in fpk.entries(data):
                body = fpk.decompress(data[offset:offset + packed], full)
                target = os.path.abspath(os.path.join(out, name))
                if len(body) != full or not target.startswith(out + os.sep):
                    wrong.append('%s in %s' % (name, archive))
                    continue
                # Many files are in several archives, always the same ones.
                if target.lower() in done:
                    if done[target.lower()] != hash(body):
                        wrong.append('%s in %s is different from the one before' % (name, archive))
                    continue
                done[target.lower()] = hash(body)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with open(target, 'wb') as f:
                    f.write(body)
                kinds[os.path.splitext(name)[1].lower()] += 1
                size += full
    print('%d files (%.0f MB) from %d archives in %s' % (len(done), size / 1048576, archives, out))
    print('  '.join('%d %s' % (n, kind) for kind, n in kinds.most_common()))
    for line in wrong:
        print('WRONG:', line)
    return 1 if wrong or not done else 0


sys.exit(main())
