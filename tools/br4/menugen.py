"""Writes the table of the game's list menus for ps2_game_br4_menus.cpp from the unpacked scripts.
usage: menugen.py OUT.inc      (python -I tools/br4/menugen.py PS2Recomp/ps2xRuntime/src/lib/modding_framework/ps2_game_br4_menu_table.inc)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from seqdis import text_at, word
from menutable import Menus, V

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'extracted', 'seq', 'game')
# script, entry, menu, layout, then what the script does not say plainly.
WANTED = [
    ('g_game2d', 10, 'PAUSE', 'kPanel', {}),
    ('g_game2d', 11, 'PAUSE', 'kPanel', {}),
    ('g_game2d', 12, 'PAUSE', 'kPanel', {}),
    ('g_game2d', 13, 'PAUSE', 'kPanel', {}),
    ('g_game2d', 14, 'PAUSE', 'kPanel', {}),
    ('g_game2d', 16, 'PAUSE', 'kPanel', {}),
    ('g_title', 5, 'OPTIONS', 'kHexList', {'from': (360, 352)}),
    ('g_title', 6, 'GAME_SETTINGS', 'kHexList', {'from': (120, 112)}),
    ('g_title', 7, 'AUDIO_SETTINGS', 'kHexList', {'from': (120, 168)}),
    ('g_title', 8, 'PLAYER_DATA', 'kHexList', {'from': (120, 196)}),
    ('g_title', 9, 'MEMORY_CARD', 'kHexList', {'from': (120, 224)}),
    ('g_game2d', 15, 'QUIT', 'kPanel', {'lines': 1}),
    ('g_game2d', 20, 'TRAINING_ACTIONS', 'kPanel', {'width': 14}),
    ('g_game2d', 21, 'TRAINING_DISPLAY', 'kPanel', {'width': 12}),
    ('g_select', 10, 'RULES', 'kPanel', {'width': 8, 'create': 0x86D0, 'highest': 262, 'lowest': 408, 'last': True}),
    ('g_ikusei', 5, 'CAREER', 'kHexList', {}),
    ('g_ikusei', 11, 'CAREER_HELP', 'kHexList', {}),
]
MAIN = """    {PS2X_MENU_MAIN, 0, kTwoColumns, // g_title, entry 4; two columns, unlike all others, so written by hand
     {0x7B44, 0x7C28, 0x7D54, 0x4898, 0x48D8, 0x4938, 0x4BA4, 0x4830, 0x53C8, 0x0, 0x0, 0x0, 0x0},
     {4, 4, 4, 12, 12, 16, 24, 8, 8, 0, 0, 0, 0},
     0x0, 0x0, 0x4B98, 0, -1, 0x00, 0x21, 0x3D, 0x00, 0xFFE0E0E0u, 0xFF908080u,
     {15, 15, 14}, {0, 0},
     0x00, 0, 0, 0, 0, 0, 9, 0, 8, 314,
     {
         {"ARCADE", 0x79AC, 0x3E, 0x22, 0x23, 0x34, {}, {}, {}},
         {"TIME ATTACK", 0x79BC, 0x3F, 0x24, 0x25, 0x35, {}, {}, {}},
         {"VERSUS", 0x79D0, 0x40, 0x26, 0x27, 0x36, {}, {}, {}},
         {"TRAINING", 0x79E0, 0x41, 0x28, 0x29, 0x37, {}, {}, {}},
         {"SPARRING", 0x79F4, 0x42, 0x2A, 0x2B, 0x38, {}, {}, {}},
         {"SURVIVAL", 0x7A08, 0x43, 0x2C, 0x2D, 0x39, {}, {}, {}},
         {"COM BATTLE", 0x7A1C, 0x44, 0x2E, 0x2F, 0x3A, {}, {}, {}},
         {"CAREER", 0x7A30, 0x45, 0x30, 0x31, 0x3B, {}, {}, {}},
         {"OPTIONS", 0x7A40, 0x46, 0x32, 0x33, 0x3C, {}, {}, {}},
     }},"""
RETURN, JUMP, CALL, CALL_IF = (1, 0x45), (1, 0x32), (1, 0x3C), (1, 0x3E)


def fnv(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


class One:
    def __init__(self, m, entry, layout, given):
        self.m, self.d, self.given = m, m.d, given
        s, d = m.s, m.d
        start = s.entries[entry]
        end = min([e for e in s.entries if e > start], default=len(d))
        self.start, self.end = start, end
        self.code = [o for o in m.order if start <= o < end]
        self.funcs = sorted({word(d, o + 4) for o in self.code if m.key(o) in (CALL, CALL_IF) and start <= word(d, o + 4) < end})
        w = lambda o, i: word(d, o + 4 * i)
        # the loop: "take 1 from the cursor" and the check before it
        up = min(o for o in self.code if d[o:o + 4] == b'\x23\x02\0\0' and w(o, 1) == 1 and V(w(o, 2)) == 0 and d[o + 12:o + 14] == b'\x16\x05')
        down = min(o for o in self.code if o > up and d[o:o + 4] == b'\x23\x01\0\0' and w(o, 1) == 1 and V(w(o, 2)) == 0)
        self.up, self.down = up, down
        self.back = w(up + 28, 1)
        self.last = V(w(down + 28, 2))
        check = [o for o in self.code if m.key(o) in (CALL_IF, (1, 0x34)) and w(o, 1) == up][0]
        wait = max(o for o in self.code if o < check and m.key(o) == (1, 0))
        self.tick = wait + 4
        assert m.key(self.tick)[0] == 6
        loop = [o for o in self.code if wait < o < wait + 0x90]
        self.confirm = 0
        for i, o in enumerate(loop):
            if m.key(o) in (CALL_IF, (1, 0x34)) and ((d[loop[i - 1] + 2:loop[i - 1] + 3] and w(loop[i - 1], 1) == 64) or 64 in [w(loop[i - 1], k) for k in range(1, (o - loop[i - 1]) // 4)]):
                self.confirm = w(o, 1)
        # functions with a case per item
        self.draw = self.glint = 0
        cases = []
        for f in self.funcs:
            for sw, var, table in m.switches(f):
                if var != 0:
                    continue
                ops = [m.ops(c) for c in table]
                keys = {m.key(o) for case in ops for o in case} - {RETURN, JUMP}
                if keys == {(0x1E, 8)} and not self.glint:
                    self.glint = f
                    self.glintVar = V(w(ops[0][0], 1))
                elif (0x21, 1) in keys and not self.draw:
                    self.draw, cases = f, ops
        count = len(cases)
        flow = m.flow(self.draw)
        firsts = [o for o in flow if m.key(o) == (0x21, 1)]
        colours = {V(w(o, 1)): w(o, 2) for o in reversed(firsts)}
        info = m.elements(0)
        self.items = []
        self.shared = self.helpFor = 0
        for case in cases:
            item = {'hex': 0, 'glow': 0, 'line': 0, 'extras': [], 'help': []}
            pictures = [V(w(o, 1)) for o in case if m.key(o) == (0x1E, 0x0B)]
            item['hex'], item['line'] = (pictures + [0, 0])[:2]
            item['glow'] = ([V(w(o, 1)) for o in case if m.key(o) == (0x1E, 0x14) and d[o + 2] == 3] + [0])[0]
            texts = [o for o in case if m.key(o) == (0x21, 1) and V(w(o, 1)) != item['hex']]
            item['var'] = V(w(texts[0], 1))
            item['extras'] = [V(w(o, 1)) for o in texts[1:]]
            self.on, self.off = w(texts[0], 2), colours[item['var']]
            for o in case:
                if m.key(o) == (0x1D, 0x12) and d[o + 2] == 2:
                    self.shared = w(o, 1)
                    item['help'].append(w(o, 2))
            inline = [w_ for w_ in self.texts(item['var']) if text_at(d, w_)]
            item['texts'] = inline
            self.items.append(item)
        self.helps(count)
        labels = [i['var'] for i in self.items]
        # the code that makes the rows: the last place where a label gets its position
        placed = max(o for o in self.code if m.key(o) == (0x1E, 4) and V(w(o, 1)) in labels)
        self.create = given.get('create') or min(o for o in self.code if o > placed and m.key(o) == RETURN)
        self.show = self.hide = self.close = 0
        for f in self.funcs + [t for o in m.order for t in [w(o, 1) if m.key(o) == CALL else 0] if start <= t < end]:
            ops = m.ops(f)
            kinds = {(m.key(o), d[o + 2]) for o in ops[:-1]}
            if m.key(ops[-1]) == RETURN and labels[0] in [V(w(o, 1)) for o in ops[:-1]]:
                if kinds == {((0x1E, 0x14), 3)}:
                    self.show = ops[-1]
                elif kinds == {((0x1E, 0x14), 4)}:
                    self.hide = ops[-1]
        if layout == 'kHexList':
            blank = [o for o in self.code if m.key(o) == (0x1E, 0x12) and d[o + 2] == 2 and V(w(o, 1)) == labels[0] and not text_at(d, o + 8)]
            for f in self.funcs:
                ops = m.ops(f)
                if any(o in blank for o in ops) and any(m.key(o) == (0x1F, 2) for o in ops) and not any(m.key(o) == (0x1E, 0) for o in ops):
                    self.close = f
            bottom = [i['hex'] for i in self.items][-1]
            self.container = [V(w(o, 2)) for o in self.code if m.key(o) == (0x1E, 8) and V(w(o, 1)) == bottom][0]
        # the pictures an added row needs; the layers are the same everywhere
        self.pictures = {}
        for part, layer in (('var', 98), ('hex', 97), ('glow', 97), ('line', 98)) if layout == 'kHexList' else (('var', 0),):
            found = {tuple([x for o, what, x in info[i[part]] if what == 'new' and start <= o < end][0]) for i in self.items}
            assert len(found) == 1, (part, found)
            zero, self.pictures[part], zero2, at = found.pop()
            assert zero == zero2 == 0 and at == layer and (part != 'var' or self.pictures[part] == 1), (part, at)
        # "get shared value 11": the place of the item chosen in the menu before
        reads = sorted(o for o in self.code if m.key(o) == (0x1D, 0x12) and d[o + 2] == 3 and w(o, 1) == 11) if given.get('from') else []
        assert len(reads) <= 2
        self.start_at = (reads + [0, 0])[:2]
        self.setup = 0
        first = [o for o in self.code if m.key(o) == CALL][0]
        if m.name == 'g_game2d':
            assert w(first, 1) == 0x300
            self.setup = first
        self.geometry(layout, labels)
        for i in self.items:
            t = text_at(d, i['texts'][0])
            i['label'] = t.split('<')[0].strip()
            i['text'] = i['texts'][0]
            if '<' not in t:
                i['texts'] = []
        # the text of a yes/no box is written twice to measure it
        if m.name == 'g_game2d' and entry == 15:
            self.items[0]['label'] = 'YES'
            self.items[0]['text'] = [o for o in self.texts(self.items[0]['var']) if text_at(d, o) == 'YES'][0]

    def texts(self, var):
        """Script offsets of every text the code gives an element."""
        d, m = self.d, self.m
        return [o + 8 for o in self.code if m.key(o) == (0x1E, 0x12) and d[o + 2] == 2 and V(word(d, o + 4)) == var and text_at(d, o + 8)]

    def helps(self, count):
        if self.shared:
            return
        d, m = self.d, self.m
        best = None
        for f in self.funcs:
            flow = m.flow(f)
            for sw, var, table in m.switches(f):
                for c in table:
                    flow += m.flow(c)
            sets = [o for o in flow if m.key(o) == (0x1D, 0x12) and d[o + 2] == 2 and word(d, o + 4) == 10 and word(d, o + 8)]
            if len(sets) < count:
                continue
            if m.switches(f):
                for sw, var, table in m.switches(f):
                    if var == 0 and len(table) == count:
                        for i, c in enumerate(table):
                            self.items[i]['help'] = [word(d, o + 8) for o in m.flow(c) if o in sets]
                        best = f
            else:
                for i in range(count):   # "if the cursor is not N go on"
                    test = [o for o in flow if d[o:o + 4] == b'\x22\x02\0\0' and word(d, o + 8) == i and V(word(d, o + 12)) == 0]
                    if test:
                        self.items[i]['help'] = [word(d, m.s.length(test[0]) + 8)]
                        best = f
            if best:
                self.shared = 10
                self.helpFor = best
                return

    def geometry(self, layout, labels):
        d, m, w = self.d, self.m, lambda o, i: word(self.d, o + 4 * i)
        self.box = self.title = 0
        self.boxY = self.boxW = self.boxH = self.first = self.titleY = 0
        if layout != 'kPanel':
            return
        ys = {}
        for o in self.code:
            if m.key(o) == (0x1E, 4):
                ys[V(w(o, 1))] = w(o, 3)
        rows = [ys[v] for v in labels]
        self.first = rows[0]
        assert self.given.get('lines') or rows == [rows[0] + 18 * i for i in range(len(rows))], rows
        if 0x3F in ys:
            self.box, self.title, self.titleY = 0x20, 0x3F, ys[0x3F]
            self.boxY = ys[0x20]
            rect = [o for o in self.code if m.key(o) == (0x1E, 0x0B) and V(w(o, 1)) == 0x20][0]
            self.boxW, self.boxH = w(rect, 4), w(rect, 5)
        else:
            self.boxH = 18 * len(rows)
            self.boxY = self.first + self.boxH // 2


def windows(m):
    """Help texts by number: "if the number is not N go on", "show text", N = 1, 2, ..."""
    d, out = m.d, []
    for o in m.order:
        if d[o:o + 4] != b'\x22\x02\0\0' or word(d, o + 8) != 1:
            continue
        n = m.s.length(o)
        if n in m.s.code and d[n:n + 4] == b'\x1e\x12\x01\0':
            after = m.s.length(n)
            back = 0 if m.key(after) == RETURN else word(d, after + 4)
            out.append((o, V(word(d, n + 4)), V(word(d, o + 12)), back))
    return out


def main():
    scripts, lines, wins = {}, [], []
    for name in dict.fromkeys(['g_title'] + [w[0] for w in WANTED]):
        m = scripts[name] = Menus(os.path.join(ROOT, name + '.seq'))
        m.name = name
        m.wins = windows(m)
        for w in m.wins:
            wins.append((name, w))
    lines.append('// Made by tools/br4/menugen.py from the game\'s scripts; do not edit.')
    order = list(scripts)
    lines.append('const std::vector<Script> kScripts = {')
    for name in order:
        lines.append('    {%d, 0x%016Xull, "%s"},' % (len(scripts[name].d), fnv(scripts[name].d), name))
    lines.append('};')
    lines.append('const std::vector<HelpWindow> kHelpWindows = {')
    for name, (at, element, number, back) in wins:
        lines.append('    {%d, 0x%X, 0x%02X, 0x%02X, 0x%X},' % (order.index(name), at, element, number, back))
    lines.append('};')
    lines.append('const std::vector<Variant> kVariants = {')
    lines += MAIN.split('\n')
    for name, entry, menu, layout, given in WANTED:
        m = scripts[name]
        x = One(m, entry, layout, given)
        size = lambda o: (m.s.length(o) or o + 4) - o if o else 0
        window = -1
        if x.shared:
            mine = [i for i, (n, w) in enumerate(wins) if n == name]
            window = {'g_title': lambda: mine[0], 'g_ikusei': lambda: [i for i in mine if wins[i][1][0] == 0x39E88][0],
                      'g_game2d': lambda: min([i for i in mine if wins[i][1][0] > x.start and wins[i][1][0] < x.end + 0x8000], key=lambda i: wins[i][1][0])}[name]()
        roles = [x.create, x.show, x.hide, x.up, x.down, x.confirm, x.draw, x.tick, x.glint, x.close, *x.start_at, x.helpFor]
        sizes = [size(o) for o in roles]
        resume = 0
        if menu == 'PAUSE':
            resume = [word(m.d, o + 4) for o in m.flow(x.confirm) if m.d[o:o + 4] == b'\x22\x01\0\0' and word(m.d, o + 8) == 0][0]
        lines.append('    {%s, %d, %s, // %s, entry %d' % ('PS2X_MENU_' + menu, order.index(name), layout, name, entry))
        lines.append('     {%s},' % ', '.join('0x%X' % r for r in roles))
        lines.append('     {%s},' % ', '.join('%d' % r for r in sizes))
        lines.append('     0x%X, 0x%X, 0x%X, %d, %d, 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%08Xu, 0x%08Xu,' % (
            x.setup, resume, x.back, x.shared, window, x.last if given.get('last') else 0, getattr(x, 'container', 0), x.glintVar if x.glint else 0, x.box, x.on, x.off))
        lines.append('     {%d, %d, %d}, {%d, %d},' % (*(x.pictures.get(p, 0) for p in ('hex', 'glow', 'line')), *given.get('from', (0, 0))))
        lines.append('     0x%02X, %d, %d, %d, %d, %d, %d, %d, %d, %d,' % (
            x.title, x.titleY, x.boxY, x.boxW, x.boxH, x.first, given.get('lines', len(x.items)), given.get('width', 0), given.get('highest', 8), given.get('lowest', 314)))
        lines.append('     {')
        for i in x.items:
            lines.append('         {"%s", 0x%X, 0x%02X, 0x%02X, 0x%02X, 0x%02X, {%s}, {%s}, {%s}},' % (
                i['label'], i['text'], i['var'], i['hex'], i['glow'], i['line'], ', '.join('0x%02X' % e for e in i['extras']),
                ', '.join(str(h) for h in i['help']), ', '.join('0x%X' % t for t in i['texts'])))
        lines.append('     }},')
    lines.append('};')
    open(sys.argv[1], 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
    print(len(WANTED), 'menus,', len(wins), 'help windows')


if __name__ == '__main__':
    main()
