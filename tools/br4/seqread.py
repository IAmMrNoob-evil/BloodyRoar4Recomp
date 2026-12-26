"""UNFINISHED: works, but some names and comments are guesses.

Turns a stage's script (stg/NNN/0000.seq) into something that reads like normal code.

python -I tools/br4/seqread.py extracted/files/stg/008/0000.seq [OUT.txt]

The names are ours, the game has none. A command whose purpose is not known is written as cmd_1a3d(...): group 1a,
number 3d. seqdis.py shows the same script command by command, without any interpretation."""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import seqdis  # noqa: E402
from seqdis import Script, number, text_at, word  # noqa: E402

BASES = {0x30: 'message', 0x3A: 'frame', 0x3B: 'pause', 0x3C: 'session'}
OBJECTS = {2: 'my_state', 3: 'my_call', 4: 'my_flags', 5: 'my_handler', 6: 'my_message', 14: 'stage', 15: 'match', 17: 'model', 20: 'my_data'}
FIELDS = {
    'stage': {0: 'flags', 4: 'number', 0x78: 'wall_count', 0x7C: 'walls', 0x80: 'solid_boxes', 0x84: 'wall_boxes', 0x88: 'arena_box',
              0xA0: 'floor_height', 0xF0: 'center.x', 0xF4: 'center.y', 0xF8: 'center.z', 0x10: 'scenery', 0x14: 'bones_a',
              0x34: 'bones_b', 0x20: 'floor_a', 0x30: 'scenery_2', 0x40: 'floor_b', 0x18: 'extra_model'},
    'match': {0: 'flags', 0x24: 'wall_reset', 0x30: 'stage', 0x34: 'camera', 0x38: 'question[0]', 0x3C: 'question[1]', 0x40: 'question[2]'},
    'message': {0x70: '[0]', 0x74: '[1]', 0x78: '[2]'},
    'session': {0: 'flags', 0xC: 'state', 0x10: 'mode'},
    'pause': {0: 'state'},
    'frame': {0x2E: 'step'},
    'model': {0: 'flags'},
    'my_data': {0xC0: 'other_boxes'},
}
BITS = {('stage', 0x8000): 'IN_PART_B', ('stage', 0x8000000): 'BUSY', ('match', 0x2000000): 'CHANGING_PART',
        ('session', 0x200): 'DEMO'}
EVENTS = {1: 'wall_was_hit', 14: 'wall_broke'}
SENT = {0x100: 'TO_MATCH', 0x200: 'STAGE_EVENT', 0x8000: 'TO_EVERYONE'}
WALLS = {0x802: 'BREAKABLE', 0x42: 'SOLID', 0x0A: 'UNTOUCHABLE'}
# What a piece of code is called when it has this in it, first match wins.
HINTS = [('question[0] = 27', 'fall_down'), ('stage_setup(', 'load_stage'), ('stage.scenery_2 = ', 'load_scenery_2'), ('> 255', 'fade_stage'), ('o19.xd0 = message[1]', 'start_fade'), ('o19.xd4 = 0', 'no_fade'),
         ('random(0, ', 'camera_intro'), ('stage.walls = ', 'set_walls'), ('new_boxes(', 'make_boxes'), ('boxes_on(t19, PART_', 'switch_boxes'), ('fog_start(', 'set_look'),
         ('light_color(', 'set_lights'), ('stage.center.x = ', 'set_center'), ('animate(', 'animate_models'), ('box_on(', 'break_wall'),
         ('load_model(', 'load_model'), ('play_sound(', 'play_sound'),
         ('use_floor(stage.floor_b)', 'set_part'), ('switch_boxes_', 'change_part'), ('goto set_look_', 'set_look_of_part'),
         ('camera_mode(t2, 3)', 'camera_back'), ('camera_path(', 'camera_fall')]
# a OP= b, and the ones that only compare: the next "if" looks at the result.
MATH = {(4, 2): '=', (4, 4): '&= ~', (4, 6): '+=', (4, 7): '+=', (4, 8): '-=', (4, 9): '*=', (4, 0x0E): '|=', (8, 2): '=', (8, 3): '+=',
        (8, 4): '-=', (8, 5): '*=', (5, 2): '=', (6, 2): '=', (6, 0x16): '='}
IFS = {0x33: '==', 0x34: '!=', 0x36: '>=', 0x38: '<='}
NOT = {'==': '!=', '!=': '==', '>=': '<', '<=': '>'}
# (group, number): (how many operands, text). {0} and {1} are the operands, {p0}.. what was pushed before.
CALLS = {
    (2, 5): (2, 'start_script({0}, {1}, {p})'), (2, 6): (1, 'send({0})'), (2, 7): (1, 'activate({0})'),
    (0x0F, 0x0A): (2, '{0} = file_name({0}, {p})'),
    (0x12, 1): (2, 't19 = load_file({0}, {1}, {p})'), (0x12, 6): (2, 'animate({0}, {1})'), (0x12, 0x33): (2, 't19 = find_model({0}, {1})'),
    (0x12, 0x35): (2, 't19 = load_model({0}, {1})'), (0x12, 9): (2, 'move_model({0}, {1})'),
    (0x14, 0): (2, 't19 = new_boxes({0}, {1})'), (0x14, 8): (1, 'boxes_ready({0})'),
    (0x14, 0x0A): (2, 'box_off({0}, {1})'), (0x14, 0x0B): (2, 'box_on({0}, {1})'),
    (0x15, 3): (1, 'freeze_fight({0})'), (0x16, 5): (2, 'play_sound({0}, {1})'), (0x16, 7): (1, 'play_music({0})'),
    (0x16, 8): (2, 'load_sounds({0}, {1})'),
    (0x1A, 7): (2, 'light_kind({0}, {1})'), (0x1A, 8): (1, 't19 = light({0})'), (0x1A, 9): (2, 'light_color({0}, {rgb})'),
    (0x1A, 0x0A): (2, 'light_direction({0}, {1}, {p})'), (0x1A, 0x0B): (2, 'light_position({0}, {1}, {p})'), (0x1A, 0x0C): (0, 'new_light()'),
    (0x1A, 0x17): (1, 't19 = fog({0})'), (0x1A, 0x18): (2, 'fog_start({0}, {1})'), (0x1A, 0x19): (2, 'fog_end({0}, {1})'),
    (0x1A, 0x1A): (2, 'fog_color({0}, {rgb})'),
    (0x2D, 2): (1, 't19 = session_item({0})'),
    (0x32, 2): (2, 'camera_mode({0}, {1})'), (0x32, 0x16): (2, 'camera_follow_path({0})'),
    (0x32, 0x17): (2, 'wait_for_camera_path({0})'),
    (0x33, 0): (2, 'stage_setup({0}, {1})'), (0x33, 2): (2, 'stage_update({0}, {1})'), (0x33, 5): (2, 'hit_walls({0}, {1}, {p})'),
    (0x33, 6): (2, 'reset_walls({0}, {1})'), (0x33, 0x14): (2, 'tint_screen({0}, {1})'),
    (0x1A, 0x34): (1, 'draw_shadows({0})'), (0x1A, 0x36): (1, 'shadow_strength({0})'), (0x1A, 0x3D): (1, 'use_floor({0})'), (0x12, 5): (1, 'draw_model({0})'),
    (0x16, 0x0C): (2, 'sound_volumes({0}, {1}, {p})'), (0x1B, 0): (0, 't19 = background()'), (0x3F, 0x22): (0, 'cmd_3f22()'), (0x3C, 1): (1, 'start_effects({0})'), (0x38, 0x16): (0, 'cmd_3816()'), (2, 8): (1, 't19 = script_object({0})'),
}


MARK = re.compile('\x01([0-9a-f]+):(\\w+)\x02([^\x03]*)\x03')
FLOATS = {(0x1A, 0x36)} | {(8, n) for n in range(16)}
METERS = {(0x1A, 0x18), (0x1A, 0x19), (0x1A, 0x0B)}  # stored as floats, 100 to the meter


def mark(at, kind, text):
    return '\x01%x:%s\x02%s\x03' % (at, kind, text)


def plain(t):
    return MARK.sub(lambda m: m[3], t)


def again(t, kind):
    """The same numbers, but kept another way: f is a decimal number, F one that is 100 to the meter."""
    def one(m):
        v = float(m[3])
        return mark(int(m[1], 16), kind, '%g' % (v / 100 if kind == 'F' else v))
    return MARK.sub(one, t)


class Reader(Script):
    def __init__(self, path):
        super().__init__(path)
        d = self.data
        self.names, self.stacked, self.boxes = {}, [], set()
        self.last = None
        for o in sorted(self.code):  # where walls are kept, and pieces of text that look like code
            if (d[o], d[o + 1]) == (9, 8):
                a, b, _ = self.pair(o)
                at = self.value(b)
                if at is not None and (a == 'stage.walls' or text_at(d, at)):
                    for x in range(at, at + 16, 4):
                        self.code.pop(x, None)
                    if a == 'stage.walls':
                        self.boxes.add(at)
        self.jumps = {}
        starts = {}
        for i, e in enumerate(self.entries):
            starts[e] = 'main' if i == 0 else 'main_%d' % i
        for o in sorted(self.code):
            k = d[o], d[o + 1]
            if k in ((1, 0x3C), (1, 2)):
                starts.setdefault(word(d, o + 4), ('thread_%04x' if k[1] == 2 else 'do_%04x') % word(d, o + 4))
            elif k == (9, 8):
                a, b, _ = self.pair(o)
                at = self.value(b)
                if at in self.code:
                    starts.setdefault(at, 'handler_%04x' % at)
            elif k[0] == 1 and (k[1] in IFS or k[1] == 0x32):
                self.jumps.setdefault(word(d, o + 4), []).append(o)
        for o in sorted(self.code):
            if (d[o], d[o + 1]) == (1, 0x50):
                what, count, table = self.switch(o)
                for i in range(count):
                    t = word(d, table + 4 * i)
                    if t in self.code:
                        base = 'on_%s' % EVENTS[i] if what == 'message[0]' and i in EVENTS else ('event_%d' % i if what == 'message[0]' else 'case_%d' % i)
                        starts.setdefault(t, base + '_%04x' % t)
        self.starts = {o: n for o, n in starts.items() if o in self.code}

    # ---- operands, the way 0x1F4340 / 0x1F4500 read them: (text, where it ends, had a number of its own)
    def read_one(self, desc, at):
        d, i = self.data, desc & 0x3F
        base = 't%d' % i if i < 0x18 else OBJECTS.get(i - 0x18, 'o%d' % (i - 0x18)) if i < 0x30 else BASES.get(i, seqdis.GLOBALS.get(i))
        if desc & 0x40 and base:
            return self.field(base, word(d, at + 4)), at + 8, True
        if desc & 0x80 and base:
            w = word(d, at + 4)
            r = w & 0xFFFF
            index = 't%d' % r if r < 0x18 else OBJECTS.get(r - 0x18, 'o%d' % (r - 0x18))
            return '%s[%s + %d]' % (base, index, struct.unpack('<h', struct.pack('<H', w >> 16))[0]), at + 8, True
        if i < 0x30:
            return base, at + 4, False
        v = number(d, word(d, at + 4))
        if i != 0x3F:
            return '%s?%s' % (base or 'g%02x' % i, v), at + 8, True
        return mark(at + 4, 'f' if v.endswith('f') else 'n', v.rstrip('f')), at + 8, True

    def one(self, desc, at):
        return self.read_one(desc, at)[:2]

    @staticmethod
    def field(base, off):
        off = off - (1 << 32) if off >> 31 else off
        known = FIELDS.get(base, {}).get(off, '')
        if known.startswith('['):
            return base + known
        return '%s.%s' % (base, FIELDS.get(base, {}).get(off, 'x%02x' % off if off >= 0 else 'm%02x' % -off))

    def pair(self, o):
        """The second one is described in the word after the first one's number, or in the command itself."""
        a, at, own = self.read_one(self.data[o + 2], o)
        b, at = self.one(self.data[at if own else o + 3], at if own else o)
        return a, b, at

    @staticmethod
    def value(t):
        try:
            return int(plain(t), 0)
        except ValueError:
            return None

    def bits(self, a, b):
        v = self.value(b)
        if v is None:
            return b
        if a.endswith('flags') or a in OBJECTS.values():
            known = BITS.get((a.split('.')[0], v))
            return known or mark(int(MARK.match(b)[1], 16), 'n', '0x%x' % (v & 0xFFFFFFFF) if v > 9 or v < 0 else str(v))
        return b

    def switch(self, o):
        what, at = self.one(self.data[o + 3], o)
        return what, word(self.data, at), at + 4

    def pushed(self):
        p, self.stacked = ', '.join(self.stacked), []
        return p

    # ---- one command: (text, where the next one starts)
    def command(self, o):
        d = self.data
        k = g, n = d[o], d[o + 1]
        if k == (1, 0):
            f = struct.unpack_from('<h', d, o + 2)[0]
            return 'wait(%s)' % mark(o + 2, 'h', str(f)), o + 4
        if k in ((0, 0), (0, 1)):
            return ('sleep_forever()' if n == 0 else 'stop_this_thread()'), o + 4
        if k == (1, 0x45):
            return 'return', o + 4
        if k in ((1, 0x46), (1, 0x47)):
            return 'if (%s) return' % self.condition('==' if n == 0x46 else '!='), o + 4
        if k == (1, 0x3C):
            return self.name(word(d, o + 4)) + '()', o + 8
        if k == (1, 2):
            return 'start_thread(%d, %s)' % (struct.unpack_from('<h', d, o + 2)[0], self.name(word(d, o + 4))), o + 8
        if k == (1, 4):
            return 'stop_thread(%d)' % struct.unpack_from('<h', d, o + 2)[0], o + 4
        if k == (3, 3):
            a, at = self.one(d[o + 3], o)
            self.stacked.append(a)
            return None, at
        if k == (4, 3) or k == (4, 0x11):
            a, b, at = self.pair(o)
            self.last = ('and' if n == 3 else 'cmp', a, self.bits(a, b) if n == 3 else b)
            return None, at
        if k == (4, 0x15):
            a, b, at = self.pair(o)
            self.last = ('val', a, '')
            return '%s = random(%s, %s)' % (a, b, self.pushed()), at
        if k in MATH:
            a, b, at = self.pair(o)
            if k in FLOATS and MARK.match(b):
                b = again(b, 'f')
            sign = MATH[k]
            self.last = ('val', a, '')
            if g == 4 and n in (4, 0x0E):
                return '%s %s%s%s' % (a, sign, '' if sign.endswith('~') else ' ', self.bits(a, b)), at
            return '%s %s %s' % (a, sign, b), at
        if k == (9, 1):
            a, b, at = self.pair(o)
            return '%s = %s' % (a, b), at
        if k == (9, 7):
            a, b, at = self.pair(o)
            return '%s = address of %s' % (a, b), at
        if k == (9, 8):
            a, b, at = self.pair(o)
            t = self.value(b)
            s = text_at(d, t) if t is not None else None
            return '%s = %s' % (a, '"%s"' % s if s else self.name(t) if t in self.starts else 'data_%04x' % t if t is not None else b), at
        if k in ((0x14, 6), (0x14, 7)):
            a, b, at = self.pair(o)
            slot, bone, *m = struct.unpack_from('<2h6i', d, at)
            flags = word(d, at + 28)
            part = {0x1000: 'part A', 0x2000: 'part B'}.get(flags & 0x3000, 'both')
            m = tuple(mark(at + 4 + 4 * i, 'cm', '%g' % (v / 100)) for i, v in enumerate(m))
            return '%s(%s, %s, %d, %s, %s, %s, %s, %s, %s, %s, %s)  // %s' % (
                ('box' if n == 6 else 'zone', a, b, slot, mark(at + 2, 'h', str(bone))) + m + (mark(at + 28, 'n', '0x%x' % flags), part)), at + 32
        if k == (0x14, 0x17):
            a, at = self.one(d[o + 3], o)
            what = {0: 'boxes_mark', 1: 'boxes_unmark', 2: 'boxes_off', 3: 'boxes_on'}.get(d[o + 2], 'boxes_%d' % d[o + 2])
            m = word(d, at)
            return '%s(%s, %s)' % (what, a, {0x1000: 'PART_A', 0x2000: 'PART_B'}.get(m, '0x%x' % m)), at + 4
        if k == (0x33, 0x15):
            a, b, at = self.pair(o)
            return '%s.walls[%d].boxes = %s' % (a, struct.unpack_from('<h', d, at)[0], b), at + 4
        if k == (0x32, 0x15):
            a, at = self.one(d[o + 3], o)
            t = word(d, at)
            return 'camera_path(%s, data_%04x)' % (a, t), at + 4
        if k == (0x32, 0x0C):
            a, b, at = self.pair(o)
            return 'camera_move(%s, %s, %d, %d)' % ((a, b) + struct.unpack_from('<2h', d, at)), at + 4
        if g == 0x32 and n in (0x0D, 0x0E, 0x12):
            a, at = self.one(d[o + 3], o)
            return 'camera_%s(%s, %s, %s, %s)' % (({0x0D: 'point_a', 0x0E: 'point_b', 0x12: 'point_c'}[n], a) + tuple(mark(at + 4 * i, 'f', '%g' % v) for i, v in enumerate(struct.unpack_from('<3f', d, at)))), at + 12
        if k == (0x32, 0x0F):
            a, at = self.one(d[o + 3], o)
            return 'camera_times(%s, %d, %d, %d, %d)' % ((a,) + struct.unpack_from('<4h', d, at)), at + 8
        if k == (0x32, 0x11):
            a, at = self.one(d[o + 3], o)
            return 'wait_for_camera(%s, 0x%x)' % (a, word(d, at)), at + 4
        if k in CALLS:
            count, text = CALLS[k]
            at, v = o + 4, []
            if count == 1:
                a, at = self.one(d[o + 3], o)
                v = [a]
            elif count == 2:
                a, b, at = self.pair(o)
                v = [a, b]
            if k == (0x12, 6):
                at += 4
            if k == (2, 6) and self.value(v[0]) in SENT:
                v[0] = SENT[self.value(v[0])]
            if k in FLOATS | METERS:
                v = [again(x, 'f' if k in FLOATS else 'F') if MARK.match(x) else x for x in v]
                self.stacked = [again(x, 'F') if MARK.match(x) else x for x in self.stacked]
            if k == (0x1B, 0):
                self.last = None
            c = self.value(v[1]) if '{rgb}' in text and len(v) > 1 else None
            rgb = mark(int(MARK.match(v[1])[1], 16), 'rgb', '#%02x%02x%02x' % (c & 255, c >> 8 & 255, c >> 16 & 255)) if c is not None else (v[1] if len(v) > 1 else '')
            text = text.format(*v, p=self.pushed() if '{p}' in text else '', rgb=rgb).replace(', )', ')')
            if text.startswith('t19 = '):
                self.last = ('val', 't19', '')
            return text, at
        if k == (0x3C, 0):
            t = next((x for x in range(o + 4, o + 16, 4) if text_at(d, x)), None)
            if t:
                return 't19 = load_effects("%s")' % text_at(d, t), self.length(o) or t + (len(text_at(d, t)) + 4 & ~3)
        if k == (0x3C, 3):
            a, at = self.one(d[o + 3], o)
            return 'place_effects(%s, data_%04x)' % (a, word(d, at)), at + 4
        if k == (0x3C, 0x0A):
            return 'stop_effects(%d, %d)' % struct.unpack_from('<2i', d, o + 4), o + 12
        if k == (0x3A, 1):
            a, at = self.one(d[o + 3], o)
            return 'play_effect(%s, %d, %d)' % ((a,) + struct.unpack_from('<2H', d, at)), self.length(o) or at + 4
        end = self.length(o) or o + 4
        rest = ' '.join('"%s"' % text_at(d, x) if text_at(d, x) and len(text_at(d, x)) > 5 else number(d, word(d, x)) for x in range(o + 4, min(end, o + 0x40), 4))
        return 'cmd_%02x%02x(%d, %d%s)' % (g, n, d[o + 2], d[o + 3], ', ' + rest if rest else ''), end

    def name(self, o):
        return self.starts.get(o, 'do_%04x' % o)

    def condition(self, sign):
        kind, a, b = self.last or ('val', 't19', '')
        if kind == 'and':
            return ('%s has %s' if sign == '!=' else '%s has no %s') % (a, b) if sign in ('==', '!=') else '(%s & %s) %s 0' % (a, b, sign)
        return '%s %s %s' % (a, sign, b if kind == 'cmp' else '0')

    # ---- blocks
    def block(self, o, end, deep, out, inside):
        """Writes the commands from o up to end; inside: labels already written as the start of a loop."""
        d = self.data
        pad = '    ' * deep
        while o < end:
            if o not in self.code:  # data between two pieces
                o = min((x for x in self.code if o < x < end), default=end)
                self.gap = True
                continue
            self.gap = False
            back = [j for j in self.jumps.get(o, []) if j >= o]
            if o not in inside and back:
                far = max(back)
                if far < end and len(self.jumps[o]) == len(back) == 1 and d[far + 1] in IFS:
                    out.append((o, pad + 'repeat {'))
                    self.block(o, far, deep + 1, out, inside | {o})
                    out.append((far, pad + '} while (%s)' % self.condition(IFS[d[far + 1]])))
                    o = far + 8
                    continue
            if self.jumps.get(o) and o not in inside and o not in self.closed and o not in self.starts:
                out.append((o, 'L_%04x:' % o))
            k = d[o], d[o + 1]
            if k[0] == 1 and k[1] in IFS:
                to, sign = word(d, o + 4), IFS[k[1]]
                if o + 8 < to <= end and to not in self.starts:
                    out.append((o, pad + 'if (%s) {' % self.condition(NOT[sign])))
                    tail = to - 8
                    other = None
                    if tail in self.code and (d[tail], d[tail + 1]) == (1, 0x32) and to < word(d, tail + 4) <= end:
                        other = word(d, tail + 4)
                    if len(self.jumps[to]) == 1:
                        self.closed.add(to)
                    self.block(o + 8, tail if other else to, deep + 1, out, inside)
                    if other:
                        out.append((to, pad + '} else {'))
                        if len(self.jumps[other]) == 1:
                            self.closed.add(other)
                        self.block(to, other, deep + 1, out, inside)
                    out.append((to, pad + '}'))
                    o = other or to
                else:
                    self.wanted.add(to)
                    out.append((o, pad + 'if (%s) goto %s' % (self.condition(sign), self.starts.get(to, 'L_%04x' % to))))
                    o += 8
                continue
            if k == (1, 0x32):
                to = word(d, o + 4)
                self.wanted.add(to)
                out.append((o, pad + 'goto ' + self.starts.get(to, 'L_%04x' % to)))
                o += 8
                continue
            if k == (1, 0x50):
                what, count, table = self.switch(o)
                out.append((o, pad + 'switch (%s) {' % what))
                for i in range(count):
                    t = word(d, table + 4 * i)
                    if t in self.code and (d[t], d[t + 1]) != (1, 0x45):
                        out.append((o, pad + '    case %d: %s()' % (i, self.name(t))))
                out.append((o, pad + '}'))
                o = table + 4 * count
                self.gap = o not in self.jumps
                if self.gap and o == end:
                    return o
                self.done.update(range(table, o, 4))
                continue
            text, after = self.command(o)
            self.done.update(range(o, max(after, o + 4), 4))
            if text:
                out.append((o, pad + text))
            o = max(after, o + 4)
        return o

    def walls(self, at):
        d, count = self.data, 0
        for o in self.code:
            if (d[o], d[o + 1]) == (4, 2) and self.pair(o)[0] == 'stage.wall_count':
                count = self.value(self.pair(o)[1]) or 0
        out = ['walls data_%04x = {   // type, health' % at]
        for i in range(count):
            r = at + 64 * i
            flags = word(d, r)
            out.append('    %2d: %s, %s' % (i, mark(r, 'type', WALLS.get(flags, '0x%x' % flags)), mark(r + 12, 'h', str(struct.unpack_from('<h', d, r + 12)[0]))))
        return out + ['}']

    def read(self):
        self.closed, self.done, self.wanted, self.gap = set(), set(), set(), False
        order = sorted(self.starts)
        parts = {}
        for i, o in enumerate(order):
            end = order[i + 1] if i + 1 < len(order) else len(self.data)
            out = []
            self.stacked, self.last = [], None
            at = self.block(o, end, 1, out, frozenset())
            if at == end and not self.gap and at in self.starts and out and not out[-1][1].strip().startswith(('return', 'goto', 'stop_this', 'sleep_for')):
                out.append((at, '    goto ' + self.name(at)))
            while len(out) > 1 and out[-1][1] == '    return':  # the end says that already
                out.pop()
            parts[o] = out
        for o in order * 2:  # better names, from what a piece does
            lines = plain('\n'.join(l for x, l in parts[o]))
            start = self.starts[o].rsplit('_', 1)[0]
            for sign, better in HINTS:
                if sign in lines and start in ('do', 'thread'):
                    better = 'thread_' * (start == 'thread') + better
                    for q in parts:
                        parts[q] = [(x, re.sub(r'\b%s\b' % self.starts[o], '%s_%04x' % (better, o), l)) for x, l in parts[q]]
                    self.starts[o] = '%s_%04x' % (better, o)
                    break
        empty = {self.starts[o] for o in order if [l for x, l in parts[o]] in (['    return'], [])}
        for o in parts:
            parts[o] = [(x, l + '   // empty' if l.strip().endswith('()') and l.split()[-1][:-2] in empty else l) for x, l in parts[o]]
        body = {o: self.shorter([l for x, l in parts[o] if not (l.startswith('L_') and int(l[2:-1], 16) not in self.wanted)]) for o in order}
        self.together(body)
        text = GUIDE.strip('\n').split('\n') + ['']
        for at in sorted(self.boxes):
            text += self.walls(at) + ['']
        for o in sorted(body, key=lambda x: (not self.starts[x].startswith('main'), not self.starts[x].startswith('on_'), x)):
            if self.starts[o] in empty:
                continue
            all_of_it = plain('\n'.join(body[o]))
            why = next((w for n, w in WHY if self.starts[o].startswith(n)), '') or next((w for n, w in WHY_IN if n in all_of_it), '') or (
                'Runs again and again, or when a message comes in.' if self.starts[o].startswith('handler') else 'Not understood yet.')
            text += (['// ' + why] if why else []) + ['%s() {' % self.starts[o]] + explained(body[o]) + ['}', '']
        self.marked = text
        return [plain(l) for l in text]

    @staticmethod
    def shorter(lines):
        """t19 = light(0), light_color(t19, ...) becomes light_color(light(0), ...)."""
        out, i = [], 0
        while i < len(lines):
            m = re.match(r'( *)(t\d+|model) = ((?:light|fog|background)\(\S*\)|stage\.\w+|match\.camera|my_data\.\w+)$', lines[i])
            if m:
                name, what, j, used = m[2], plain(m[3]), i + 1, []
                while j < len(lines):
                    l = lines[j]
                    if re.match(r' *%s = ' % name, l):
                        ok = True
                        break
                    if l.strip() == '}' and len(l) - len(l.lstrip()) < len(m[1]) or '{' in l or l.startswith('L_') or l.strip().startswith(('goto', 'if', '}')) or re.search(r'\b(do|set|make|switch|load|animate|break|play|case|thread|handler)_\w+\(\)', l):
                        ok = False
                        break
                    if re.search(r'(= |\|= )%s$' % re.escape(what), l) or re.match(r' *%s = ' % re.escape(what), l):
                        ok = False
                        break
                    used.append(j)
                    j += 1
                else:
                    ok = True
                if ok and used:
                    for q in used:
                        lines[q] = re.sub(r'\b%s\b' % name, lambda _: what, lines[q])
                    i += 1
                    continue
            m = re.match(r'( *)(message|match\.question)\[0\] = (.*)$', lines[i])
            if m and i + 3 < len(lines):  # a message: its three numbers and where it goes, on one line
                x, y = (re.match(r' *%s\[%d\] = (.*)$' % (re.escape(m[2]), n), lines[i + n]) for n in (1, 2))
                z = re.match(r' *send\((\w+)\)$', plain(lines[i + 3]))
                if x and y and z:
                    out.append(m[1] + ('send(%s, ' % z[1] if m[2] == 'message' else 'ask_match(') + '%s, %s, %s)' % (m[3], x[1], y[1]))
                    i += 4
                    continue
            out.append(re.sub(r'(background\(\))\.x(78|79|7a)\b', lambda q: q[1] + {'78': '.red', '79': '.green', '7a': '.blue'}[q[2]], lines[i]))
            i += 1
        return out

    def together(self, body):
        """A piece that is used in one place only is written there."""
        while True:
            everything = '\n'.join('\n'.join(l) for l in body.values())
            for o, lines in list(body.items()):
                name = self.starts[o]
                if name.startswith(('main', 'thread', 'handler', 'on_')) or len(re.findall(r'\b%s\b' % name, everything)) != 1:
                    continue
                if any(re.match(r' *(return|goto|L_|if .*(return|goto))', l) for l in lines) or not lines:
                    continue
                home = next(((q, i) for q in body for i, l in enumerate(body[q]) if re.search(r'(^|: | )%s\(\)$' % name, l)), None)
                if not home or home[0] == o:
                    continue
                q, i = home
                pad = body[q][i][:len(body[q][i]) - len(body[q][i].lstrip())]
                case = re.match(r' *(case \d+:)', body[q][i])
                if name.startswith('case') and len(body) and not case:
                    continue
                if case:
                    new = [pad + case[1]] + [pad + l for l in lines]
                else:
                    new = [pad + l[4:] for l in lines]
                body[q][i:i + 1] = new
                del body[o]
                break
            else:
                return


GUIDE = """
// How to read this. The game only has numbers: every name and comment here comes from seqread.py.
//   UNFINISHED: some names and comments are guesses, and some parts are not understood yet.
//   name() { ... } is a list of steps. name() anywhere else means: do that list now, then go on here.
//   The number at the end of a name (_03b4) is its place in the file, so that no two names are the same.
//   main() runs when the stage loads, the on_ ones when something happens, a thread_ runs at the same time as the rest.
//   Time is counted in frames, 60 are a second. Lengths are meters, colors #rrggbb, angles degrees.
//   A command is explained the first time it is used in each list.
//   Part A and part B: the two halves of a stage with a wall that breaks.
//   stage.scenery is what you see. bones_a and bones_b are what the walls of each part hang on, floor_a and floor_b hidden floors.
//   solid_boxes stop the fighters, wall_boxes are where a wall takes hits, arena_box is all of it. Nobody sees them.
//   flags are on/off switches: |= turns one on, &= ~ turns it off.
//   t0 to t23 are scratch paper: a number is put there and used a moment later.
//   A name with an x and a number (stage.x38), or with cmd_, is something nobody understands yet.
//   data_1234 are numbers kept at that place in the file, such as the path of a camera.
"""
# What a list of steps is for: by its name, or by something in it.
WHY = [('on_wall_was_hit', 'Something hit a wall.'), ('on_wall_broke', 'A wall broke: the fight moves to the other part.'),
       ('main', 'Starts the stage.'), ('load_stage', 'Loads the scenery, the hidden floors, the walls and all boxes.'),
       ('thread_fall_down', 'The way to the other part: freeze, switch, let the camera follow the fall, fight on.'),
       ('thread_change_part', 'At the start: sets up the part the fight begins in.'), ('thread_camera_intro', 'Picks one of the camera moves by chance.'),
       ('thread_camera_back', 'The normal camera again.'), ('thread_camera_fall', 'The camera follows the fall.'),
       ('change_part', 'Everything that differs between the two parts.'), ('switch_boxes', 'Turns on the walls of the part you are in, and off the others.'),
       ('set_part', 'The floor, the middle of the arena and the look of the part you are in.'),
       ('set_center', 'Where the middle of the arena is.'), ('set_look_of_part', 'Picks the look of the part you are in.'), ('set_look', 'Fog, background and the five lights.'),
       ('make_boxes', 'All the boxes nobody sees: the floor, the walls and where the walls take hits.'),
       ('animate_models', 'Every frame: moves everything that is animated.'), ('load_model', 'Loads the scenery.'), ('load_scenery_2', 'Loads the second map of the scenery.'), ('set_lights', 'The lights.'),
       ('fade_stage', 'Makes the stage darker or brighter, a bit each time, until it is all dark or normal.'), ('start_fade', 'The stage is told to get darker or brighter.'),
       ('no_fade', 'Forgets any fade.'), ('camera_intro', 'Picks one of the camera moves by chance.'), ('camera_', 'Moves the camera.'), ('case_', 'One of the choices of a switch.')]
WHY_IN = [('switch (message[0])', 'A message came in: does what belongs to its first number.'), ('fade_stage_', 'Runs again and again: the fade.'),
          ('stage_update(', 'Runs again and again: looks after the walls.'), ('handler_', 'Starts something that runs again and again.'),
          ('switch (message[1])', 'A message came in: does what belongs to its second number.'), ('camera_', 'Moves the camera.'), ('play_sound(', 'Plays a sound.'), ('has no IN_PART_B) goto', 'Goes on in one place in part A, and in another in part B.')]
# What a command does. "Our guess" where the game's code did not make it clear.
EXPLAIN = {
    'send': 'a message to the rest of the game, three numbers that say what. Our guess: 1 = stop, the stage changes, 2 = go on',
    'ask_match': 'asks the fight for something, three numbers. 27 and 26 belong to the fall, what they do is not clear',
    'freeze_fight': 'everything stands still for this many frames', 'start_thread': 'runs that list at the same time; the number is its place, a new one there ends the old one',
    'stop_thread': 'ends the list that runs in that place', 'stop_this_thread': 'the end of this list', 'sleep_forever': 'nothing more to do here',
    'play_sound': 'number of the sound', 'play_music': 'number of the stage', 'load_sounds': 'number of the stage, the second one is not clear', 'sound_volumes': 'our guess: how loud things are',
    'hit_walls': 'damage, then the kind of hit: 0 and 1 never break a wall, 2 and 3 can', 'reset_walls': 'makes all walls whole again',
    'stage_setup': 'empties everything about the stage', 'stage_update': 'moves the walls and counts their timers',
    'box': 'which boxes, what it hangs on, its number, the bone, one corner x y z, the other corner x y z, switches',
    'zone': 'like box, for a whole area', 'box_on': 'turns on the box with this number', 'box_off': 'turns off the box with this number',
    'boxes_on': 'turns on all boxes of that part', 'boxes_off': 'turns off all boxes of that part', 'new_boxes': 'room for this many boxes; the second number is not clear', 'boxes_ready': 'all boxes are in',
    'use_floor': 'the hidden floor the shadows fall on', 'draw_shadows': 'the shadows of the fighters', 'shadow_strength': 'our guess: 0 is none, 1 is black',
    'fog_start': 'meters from the camera where the fog starts', 'fog_end': 'meters from the camera where you see nothing but fog', 'fog_color': 'color of the fog',
    'light_kind': 'switches of this light, what each one does is not clear', 'light_color': 'color of this light, brighter is stronger', 'light_direction': 'where it shines, two angles', 'light_position': 'where it is, x y z',
    'camera_mode': '3 is the normal camera, 4 one that follows a path', 'camera_path': 'the path it takes, kept as numbers at that place in the file', 'camera_follow_path': 'one more step on the path',
    'wait_for_camera_path': 'waits until the path is done', 'camera_move': 'our guess: a move to a set place', 'camera_times': 'our guess: how long each piece of the move takes',
    'camera_point_a': 'our guess: a point of the move, x y z', 'camera_point_b': 'our guess: a point of the move, x y z', 'camera_point_c': 'our guess: a point of the move, x y z', 'wait_for_camera': 'waits until the move is done',
    'animate': 'plays the animation of this model, the second number is how fast', 'draw_model': 'brings this model up to date', 'move_model': 'puts this model at x y z, the numbers just above',
    'tint_screen': 'covers the screen with the background color, the second number is how strong', 'load_file': 'which file; 2050 is a map (.bsp), 2049 a model',
    'load_model': 'loads this model', 'find_model': 'is it loaded already? 0 is no', 'file_name': 'fills in the numbers: which stage, then the two pairs of digits. The 001 is only a placeholder',
    'load_effects': 'the effects all stages share', 'start_effects': 'turns those effects on', 'place_effects': 'where they go, kept as numbers at that place in the file', 'stop_effects': 'ends the effects from this number to that one',
    'play_effect': 'an effect with this number', 'random': 'a random number from the first up to the second, without that one', 'activate': 'starts what was just made',
    'start_script': 'starts another script of the game', 'script_object': 'what that script works with', 'session_item': 'a fighter: 0 is player 1, 1 is player 2',
}
SWITCHES = [('stage.flags |= IN_PART_B', 'you are in part B now'), ('stage.flags &= ~IN_PART_B', 'you are in part A now'), ('stage.flags |= BUSY', 'the stage is changing'),
            ('stage.flags &= ~BUSY', 'the change is done'), ('match.flags |= CHANGING_PART', 'the fight waits'), ('match.flags &= ~CHANGING_PART', 'the fight goes on'),
            ('.red = ', 'the background, 0 to 255 each'), ('stage.center.x = ', 'the middle of the arena, x y z'), ('stage.floor_height = ', 'how high the floor is'),
            ('stage.wall_count = ', 'how many walls'), ('stage.walls = ', 'the list at the top')]


def explained(lines):
    """The same lines, with a comment behind each command that is new in them."""
    out, told = [], set()
    for l in lines:
        t = plain(l)
        note, m = '', re.match(r'wait\((\d+)\)', t.strip())
        if m:
            note = '1 frame' if m[1] == '1' else '%g seconds' % round(int(m[1]) / 60, 2)
        else:
            for name in re.findall(r'\b([a-z_]+)\(', t):
                if name in EXPLAIN and name not in told:
                    told.add(name)
                    note = EXPLAIN[name]
                    break
            for sign, what in SWITCHES:
                if not note and sign in t and sign not in told:
                    told.add(sign)
                    note = what
        out.append(l if not note else l + (': ' if '//' in t else '   // ') + note)
    return out


if __name__ == '__main__':
    sys.setrecursionlimit(5000)
    reader = Reader(sys.argv[1])
    lines = reader.read()
    if len(sys.argv) > 2:
        open(sys.argv[2], 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
        missed = [o for o in reader.code if o not in reader.done and (reader.data[o], reader.data[o + 1]) not in ((1, 0x33), (1, 0x34), (1, 0x32), (1, 0x36), (1, 0x38), (1, 0x50))]
        print('%s: %d lines, %d commands, %d left out, %d without a name' % (sys.argv[1], len(lines), len(reader.code), len(missed), sum('cmd_' in l for l in lines[1:])),
              ' '.join('%x' % o for o in sorted(missed)[:8]))
    else:
        print('\n'.join(lines))
