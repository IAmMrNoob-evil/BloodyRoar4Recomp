"""Writes the notes in tools/br4/runner_notes into the runner files, as comments.

    python -I tools/br4/annotate.py            write the notes (run it again after the runner was made again)
    python -I tools/br4/annotate.py --check    only check, change nothing
    python -I tools/br4/annotate.py --remove   take the comments out again

Only lines that start with //| are added or taken out. The code stays as it is and every file keeps its date,
so nothing has to be built again.

How a notes file looks:

    = 0x20CA78 | Moves and draws a menu        a function and its short title
    Any text.                                  goes above the function
    3: text                                    goes above case 3 of the function's (first) table of cases
    3,4: text                                  the same text for more cases
    @0x20CC5C: text                            goes above that instruction
"""
import glob, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import readfn

MARK = b'//| '
HERE = os.path.dirname(os.path.abspath(__file__))


def read_notes():
    notes = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'runner_notes', '*.txt'))):
        now = None
        for n, line in enumerate(open(path, encoding='ascii'), 1):
            line = line.rstrip()
            where = '%s line %d' % (os.path.basename(path), n)
            if line.startswith('#'):
                continue
            m = re.match(r'= 0x([0-9A-F]+) \| (.+)$', line)
            if m:
                a = int(m[1], 16)
                if a in notes:
                    sys.exit('%s: 0x%X is there twice' % (where, a))
                now = notes[a] = {'title': m[2], 'text': [], 'case': {}, 'at': {}}
                continue
            if not line or now is None:
                continue
            m = re.match(r'(\d+(?:,\d+)*): (.+)$', line)
            if m:
                for k in m[1].split(','):
                    if int(k) in now['case']:
                        sys.exit('%s: case %s is there twice' % (where, k))
                    now['case'][int(k)] = m[2]
                continue
            m = re.match(r'@0x([0-9A-F]+): (.+)$', line)
            if m:
                now['at'][int(m[1], 16)] = m[2]
                continue
            now['text'].append(line)
    return notes


def without(data):
    return b''.join(l for l in data.splitlines(True) if not l.lstrip(b' ').startswith(MARK))


def with_notes(a, note, data):
    at = {}
    if note['case']:
        tables = readfn.Reader(a).tables
        if not tables:
            sys.exit('0x%X has no table of cases' % a)
        table = tables[min(tables)]
        for k, text in sorted(note['case'].items()):
            if k >= len(table):
                sys.exit('0x%X has no case %d' % (a, k))
            at.setdefault(table[k], []).append('%d: %s' % (k, text))
    for x, text in note['at'].items():
        at.setdefault(x, []).append(text)
    out, head, left = [], False, set(at)
    for line in data.splitlines(True):
        # files of functions that the port has its own code for begin with the function itself
        if line.startswith((b'// Function:', b'void ')) and not head:
            head = True
            for text in [note['title']] + note['text']:
                out.append(MARK + text.encode() + b'\r\n')
        m = re.match(rb'    // 0x([0-9a-f]+): ', line)
        if m and int(m[1], 16) in left:
            x = int(m[1], 16)
            left.discard(x)
            for text in at[x]:
                out.append(b'    ' + MARK + text.encode() + b'\r\n')
        out.append(line)
    if not head or left:
        sys.exit('0x%X: no place for %s' % (a, ' '.join('0x%X' % x for x in sorted(left)) or 'the text'))
    return b''.join(out)


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ''
    if what not in ('', '--check', '--remove'):
        sys.exit(__doc__)
    files = dict(readfn.STARTS)
    notes = read_notes()
    ready = []
    for a, note in sorted(notes.items()):                   # everything is worked out before the first file is written
        if a not in files:
            sys.exit('no function starts at 0x%X' % a)
        path = os.path.join(readfn.RUNNER, files[a])
        old = open(path, 'rb').read()
        bare = without(old)
        new = bare if what == '--remove' else with_notes(a, note, bare)
        if without(new) != bare:
            sys.exit('0x%X: the code would change' % a)
        ready.append((path, old, new))
    changed = 0
    for path, old, new in ready:
        if old == new:
            continue
        changed += 1
        if what != '--check':
            date = os.stat(path)
            with open(path, 'wb') as f:
                f.write(new)
            os.utime(path, ns=(date.st_atime_ns, date.st_mtime_ns))
    lines = sum(n['text'].__len__() + 1 + len(n['case']) + len(n['at']) for n in notes.values())
    print('%d functions, %d lines of notes, %d files %s' % (len(notes), lines, changed,
          'would change' if what == '--check' else 'written'))


if __name__ == '__main__':
    main()
