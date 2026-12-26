"""Prints a function of the runner as short lines, close to C: python -I tools/br4/readfn.py 0x20E830 [...]

It reads the instructions in the comments of ps2xRuntime/src/runner and the game's own file for texts and jump tables.
Within a piece of code values are put together (a load can be shown later than it happens), so it is for reading only."""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')
RUNNER = os.path.join(ROOT, 'PS2Recomp', 'ps2xRuntime', 'src', 'runner')
ELF = os.path.join(ROOT, 'game', 'SLUS_207.95')
FILES = sorted((int(m[1], 16), n) for n in os.listdir(RUNNER) for m in [re.search(r'_0x([0-9a-f]+)\.cpp$', n)] if m)
STARTS = {a: n for a, n in FILES}
CALLEE = ['s%d' % i for i in range(8)] + ['fp', 'sp', 'gp', 'ra']
ARGS = ['a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3']
SIZES = {'lw': 's32', 'lwu': 'u32', 'lh': 's16', 'lhu': 'u16', 'lb': 's8', 'lbu': 'u8', 'ld': 'u64', 'lwc1': 'f32', 'lq': 'u128',
         'sw': 's32', 'sh': 's16', 'sb': 's8', 'sd': 'u64', 'swc1': 'f32', 'sq': 'u128'}
TWO = {'addu': '+', 'daddu': '+', 'add': '+', 'dadd': '+', 'subu': '-', 'dsubu': '-', 'sub': '-', 'and': '&', 'or': '|', 'xor': '^',
       'slt': '<', 'sltu': '<u', 'sllv': '<<', 'srlv': '>>', 'srav': '>>', 'dsllv': '<<', 'dsrlv': '>>', 'add.s': '+', 'sub.s': '-', 'mul.s': '*',
       'div.s': '/', 'mult': '*', 'multu': '*'}
IMM = {'addiu': '+', 'daddiu': '+', 'addi': '+', 'andi': '&', 'ori': '|', 'xori': '^', 'slti': '<', 'sltiu': '<u', 'sll': '<<', 'srl': '>>',
       'sra': '>>', 'dsll': '<<', 'dsrl': '>>', 'dsra': '>>', 'dsll32': '<<32+', 'dsrl32': '>>32+', 'dsra32': '>>32+'}


class Elf:
    def __init__(self):
        d = self.d = open(ELF, 'rb').read()
        off, num = struct.unpack_from('<I', d, 28)[0], struct.unpack_from('<H', d, 44)[0]
        self.parts = [struct.unpack_from('<8I', d, off + 32 * i) for i in range(num)]

    def at(self, a):
        for t, o, v, _, size, _, _, _ in self.parts:
            if t == 1 and v <= a < v + size:
                return o + a - v
        return None

    def word(self, a):
        o = self.at(a)
        return struct.unpack_from('<I', self.d, o)[0] if o is not None and o + 4 <= len(self.d) else None

    def text(self, a):
        o = self.at(a)
        if o is None:
            return None
        e = self.d.find(b'\0', o, o + 80)
        t = self.d[o:e]
        return t.decode('ascii') if e - o >= 2 and all(0x20 <= c < 0x7F or c in (9, 10) for c in t) else None


elf = Elf()


def start_of(a):
    return max(f for f, _ in FILES if f <= a)


def code(a):
    """[(address, instruction, [operands])]"""
    out, seen = [], set()
    for line in open(os.path.join(RUNNER, STARTS[start_of(a)]), encoding='utf-8'):
        m = re.match(r'\s*// 0x([0-9a-f]+): 0x[0-9a-f]+\s+(\S+)\s*(.*)', line)
        if not m or m[1] in seen:
            continue
        seen.add(m[1])
        pc, rest = int(m[1], 16), m[3].replace('(Delay Slot)', '').replace('$', '').strip()
        b = re.search(r'\. \+ 4 \+ \((-?0x[0-9A-Fa-f]+) << 2\)', rest)
        if b:
            rest = rest.replace(b[0], '0x%x' % (pc + 4 + int(b[1], 16) * 4))
        w = re.match(r'0x[0-9A-F]+\s+# (cvt\.w\.s)\s+(f\d+), (f\d+)', rest) if m[2] == '.word' else None
        rest = re.sub(r'\s*[/;].*', '', rest) if not w else '%s, %s' % (w[2], w[3])
        out.append((pc, w[1] if w else m[2], [x.strip() for x in rest.split(',')] if rest else []))
    return sorted(out)


def num(x):
    try:
        return int(x, 0)
    except (ValueError, TypeError):
        return None


def show(v):
    if isinstance(v, int):
        if -4096 < v < 4096:
            return str(v)
        t = elf.text(v) if 0x2C0000 <= v < 0x420000 else None
        if t and len(t) > 2:
            return '"%s"' % t.replace('\n', '\\n')
        v &= 0xFFFFFFFF
        f = struct.unpack('<f', struct.pack('<I', v))[0]
        if v > 0x30000000 and 1e-4 < abs(f) < 1e6 and abs(f * 1000 - round(f * 1000)) < 1e-2:
            return '%gf' % f
        return '0x%X' % v
    return v


def paren(v):
    s = show(v)
    return '(%s)' % s if isinstance(v, str) and ' ' in re.sub(r'\([^()]*\)|\[[^\]]*\]', '', s) else s


def is_branch(op):
    return op in ('b', 'j', 'jr', 'jal', 'jalr', 'bal') or (op[0] == 'b' and op != 'break')


class Reader:
    def __init__(self, a):
        self.start = start_of(a)
        self.code = code(a)
        self.by = {pc: i for i, (pc, _, _) in enumerate(self.code)}
        self.tables = {}
        self.blocks()
        self.live()

    def jump_table(self, i, back=14):
        """The targets of a jr that goes through a table, found from the numbers put together just before it."""
        regs, count, table = {}, None, None
        for pc, op, a in self.code[max(0, i - back):i]:
            if op == 'lui':
                regs[a[0]] = num(a[1]) << 16
            elif op == 'addiu' and a[1] in regs:
                regs[a[0]] = regs[a[1]] + num(a[2])
            elif op == 'sltiu':
                count = num(a[2])
            elif op == 'lw':
                m = re.match(r'(-?\w+)\((\w+)\)', a[1])
                if m and m[2] in regs:
                    table = regs[m[2]] + int(m[1], 0)
            elif op == 'addu':
                known = [regs[x] for x in a[1:] if x in regs]
                if len(known) == 1:
                    regs[a[0]] = known[0]
        if table is not None and count:
            out = [elf.word(table + 4 * k) for k in range(count)]
            if all(t in self.by for t in out):
                return out
        return self.jump_table(i, 24) if back < 24 else None

    def blocks(self):
        lead = {self.start}
        for i, (pc, op, a) in enumerate(self.code):
            if not is_branch(op):
                continue
            if op == 'jr' and a[0] != 'ra':
                t = self.jump_table(i)
                if t:
                    self.tables[pc] = t
                    lead.update(t)
            t = num(a[-1]) if a and op not in ('jr', 'jalr', 'jal') else None
            if t in self.by:
                lead.add(t)
            if op not in ('jal', 'jalr', 'bal'):
                lead.add(pc + 8)
        lead = sorted(x for x in lead if x in self.by)
        self.lead = lead
        self.block = {}
        for k, x in enumerate(lead):
            j = self.by[lead[k + 1]] if k + 1 < len(lead) else len(self.code)
            self.block[x] = self.code[self.by[x]:j]
        self.next = {}
        for k, x in enumerate(lead):
            after = [lead[k + 1]] if k + 1 < len(lead) else []
            b = [(pc, op, a) for pc, op, a in self.block[x] if is_branch(op) and op not in ('jal', 'jalr', 'bal')]
            if not b:
                self.next[x] = after
            else:
                pc, op, a = b[-1]
                t = num(a[-1]) if a else None
                if op == 'jr':
                    self.next[x] = list(self.tables.get(pc, []))
                elif op in ('b', 'j'):
                    self.next[x] = [t] if t in self.by else []
                else:
                    self.next[x] = after + ([t] if t in self.by else [])

    @staticmethod
    def uses(op, a):
        """(read, written) registers"""
        regs = []
        for x in a:
            m = re.match(r'^(?:-?\w+\()?([a-z]\w?|f\d+|zero)\)?$', x)
            regs.append(m[1] if m and num(x) is None else None)
        if op in ('nop', 'sync.p', 'sync', 'b', 'j', 'break'):
            return [], []
        if op == 'jal':
            return ARGS[:4], ['v0', 'v1', 'f0']
        if op == 'jalr':
            return [regs[-1]] + ARGS[:4], ['v0', 'v1', 'f0']
        if op in ('sw', 'sh', 'sb', 'sd', 'swc1', 'sq', 'sdl', 'sdr', 'mult', 'multu') and len(regs) == 2 or op[0] == 'b' or op == 'jr' or op.startswith('c.') or op == 'mtc1':
            if op == 'mtc1':
                return [regs[0]], [regs[1]]
            return [r for r in regs if r], (['hilo'] if op.startswith('mult') else ['fcc'] if op.startswith('c.') else [])
        if op in ('div', 'divu'):
            return [r for r in regs if r], ['hilo']
        if op in ('mflo', 'mfhi'):
            return ['hilo'], [regs[0]]
        extra = [regs[0]] if op in ('movn', 'movz') else []
        return [r for r in regs[1:] if r] + extra, [regs[0]] if regs and regs[0] else []

    def live(self):
        need = {x: set() for x in self.lead}
        gen, kill = {}, {}
        for x in self.lead:
            g, k = set(), set()
            for _, op, a in self.block[x]:
                r, w = self.uses(op, a)
                if op in ('jal', 'jalr'):
                    r = [q for q in r if q not in ARGS]
                g |= {q for q in r if q not in k}
                k |= set(w)
                if op == 'jr' and a[0] == 'ra':
                    g |= {'v0'} - k
            gen[x], kill[x] = g, k
        for _ in range(60):
            changed = False
            for x in reversed(self.lead):
                out = set().union(*[need[n] for n in self.next[x] if n in need]) if self.next[x] else set()
                new = gen[x] | (out - kill[x])
                if new != need[x]:
                    need[x], changed = new, True
            if not changed:
                break
        self.out = {x: set().union(*[need[n] for n in self.next[x] if n in need]) if self.next[x] else set() for x in self.lead}

    def lines(self, notes={}, lo=0, hi=1 << 32):
        cases = {}
        for pc, t in self.tables.items():
            for k, x in enumerate(t):
                cases.setdefault(x, []).append(k)
        used = {t for x in self.lead for t in self.next[x]}
        out = ['%s  (%x, %d instructions)' % (STARTS[self.start], self.start, len(self.code))]
        for x in self.lead:
            if not lo <= x < hi:
                continue
            head = '%x:' % x
            if x in cases:
                head += ' case ' + ','.join(map(str, cases[x]))
            body = self.run(x)
            if x in used or x in cases or x == self.start:
                out.append(head)
            out += ['   ' + s for s in body]
        return out

    def run(self, x):
        regs, out, args = {}, [], {}

        def get(r):
            if r in ('zero', '0'):
                return 0
            return regs.get(r, r)

        def address(t):
            m = re.match(r'(-?\w+)\((\w+)\)', t)
            base, off = get(m[2]), int(m[1], 0)
            if isinstance(base, int):
                return '[%s]' % hex((base + off) & 0xFFFFFFFF)
            m2 = re.match(r'^(.*) \+ (-?\d+|0x[0-9A-F]+)$', base) if isinstance(base, str) else None
            if m2 and '(' not in m2[1]:
                base, off = m2[1], off + int(m2[2], 0)
            return '[%s%s]' % (base, '+0x%x' % off if off > 0 else '-0x%x' % -off if off else '')

        def settle(why=None):
            """writes the register down before something it is made of changes"""
            for r in [r for r, v in regs.items() if isinstance(v, str) and r != why and re.search(r'\b%s\b' % re.escape(why), v)]:
                out.append('%s = %s' % (r, show(regs[r])))
                regs[r] = r

        def put(r, v):
            if r == 'zero':
                return
            settle(r)
            regs[r] = v
            if isinstance(v, str) and len(v) > 110:
                out.append('%s = %s' % (r, v))
                regs[r] = r

        def one(pc, op, a):
            if op in ('nop', 'sync.p', 'sync', 'ldr', 'sdr'):
                return
            if op == 'ldl':                                 # 8 bytes from any address, in two halves
                m = re.match(r'(\w+)(\(.*)', a[1])
                put(a[0], 'copy8' + address('%d%s' % (int(m[1], 0) - 7, m[2])))
                return
            if op == 'sdl':
                m = re.match(r'(\w+)(\(.*)', a[1])
                out.append('copy8%s = %s' % (address('%d%s' % (int(m[1], 0) - 7, m[2])), show(get(a[0]))))
                return
            if op in SIZES and op[0] == 'l':
                if a[1].endswith('(sp)') and a[0] in CALLEE + ['f20', 'f21', 'f22', 'f23', 'f24', 'f25'] and op in ('ld', 'lq', 'lwc1'):
                    return
                v = address(a[1])
                k = re.match(r'\[(0x[0-9a-f]+)\]$', v)
                f = elf.word(int(k[1], 16)) if k and op == 'lwc1' and 0x2FD000 <= int(k[1], 16) else None
                put(a[0], (show(f) if f is not None and show(f).endswith('f') else SIZES[op] + v) if op != 'lw' else v)
            elif op in SIZES:
                if a[1].endswith('(sp)') and op in ('sd', 'sq') or a[1].endswith('(sp)') and a[0][:2] == 'f2':
                    return
                out.append('%s%s = %s' % ('' if op == 'sw' else SIZES[op], address(a[1]), show(get(a[0]))))
            elif op == 'lui':
                put(a[0], (num(a[1]) & 0xFFFF) << 16)
            elif op in IMM and len(a) == 3:
                v, n = get(a[1]), num(a[2])
                if isinstance(v, int) and op in ('addiu', 'daddiu', 'ori', 'sll', 'andi', 'dsll'):
                    v = v + n if 'add' in op else v | n if op == 'ori' else v & n if op == 'andi' else v << n
                    put(a[0], v & 0xFFFFFFFF if v > 0xFFFFFFFF else v)
                elif n == 0 and IMM[op] in '+|<<>>':
                    put(a[0], v)
                else:
                    m = re.match(r'^(.*) >?<< (16|24|32\+0|48)$', v) if isinstance(v, str) else None
                    if m and op in ('sra', 'dsra32', 'dsra', 'srl') and str(n) in (m[2], '0' if '32' in m[2] else ''):
                        put(a[0], ('(s16)' if n == 16 else '(s8)' if n == 24 else '') + (m[1] if n else m[1].strip()))
                    else:
                        put(a[0], '%s %s %s' % (paren(v), IMM[op], show(n)))
            elif op in TWO:
                if op.startswith('mult'):
                    b, c = (a[-2], a[-1])
                    v = '%s * %s' % (paren(get(b)), paren(get(c)))
                    regs['hilo'] = v
                    if len(a) == 3:
                        put(a[0], v)
                    return
                b, c = get(a[1]), get(a[2])
                if op in ('addu', 'daddu', 'or', 'add', 'dadd') and (b == 0 or c == 0):
                    put(a[0], c if b == 0 else b)
                elif isinstance(b, int) and isinstance(c, int) and op in ('addu', 'daddu', 'or'):
                    put(a[0], b + c if op != 'or' else b | c)
                else:
                    if op in ('addu', 'daddu') and isinstance(b, int):
                        b, c = c, b
                    put(a[0], '%s %s %s' % (paren(b), TWO[op], paren(c)))
            elif op in ('div', 'divu'):
                regs['hilo'] = '%s / %s' % (paren(get(a[-2])), paren(get(a[-1])))
            elif op == 'mflo':
                put(a[0], regs.get('hilo', 'lo'))
            elif op == 'mfhi':
                put(a[0], regs.get('hilo', 'hi').replace(' / ', ' % '))
            elif op == 'nor':
                b, c = get(a[1]), get(a[2])
                put(a[0], '~' + paren(c if b == 0 else b) if 0 in (b, c) and (b == 0 or c == 0) else '~(%s | %s)' % (show(b), show(c)))
            elif op in ('mov.s', 'mtc1', 'mfc1', 'move'):
                s, d = (a[0], a[1]) if op == 'mtc1' else (a[1], a[0])
                put(d, get(s))
            elif op in ('cvt.s.w', 'cvt.w.s', 'trunc.w.s'):
                put(a[0], '%s(%s)' % ('float' if op == 'cvt.s.w' else 'int', show(get(a[1]))))
            elif op in ('neg.s', 'abs.s', 'sqrt.s'):
                put(a[0], '%s(%s)' % (op[:-2], show(get(a[-1]))))
            elif op.startswith('c.'):
                regs['fcc'] = '%s %s %s' % (paren(get(a[-2])), {'c.lt.s': '<', 'c.le.s': '<=', 'c.eq.s': '=='}.get(op, op), paren(get(a[-1])))
            elif op in ('movn', 'movz'):
                put(a[0], '(%s %s 0 ? %s : %s)' % (show(get(a[2])), '!=' if op == 'movn' else '==', show(get(a[1])), show(get(a[0]))))
            elif op == 'break':
                pass
            else:
                out.append('%s %s' % (op, ', '.join(show(get(q)) if num(q) is None and '(' not in q else q for q in a)))
                if a and a[0] in regs:
                    regs[a[0]] = a[0]

        def flush():
            for r in sorted(self.out[x]):
                if r in regs and regs[r] != r and r not in ('hilo', 'fcc', 'ra', 'sp'):
                    out.append('%s = %s' % (r, show(regs[r])))

        b = self.block[x]
        i = 0
        while i < len(b):
            pc, op, a = b[i]
            slot = b[i + 1] if i + 1 < len(b) else None
            if op in ('jal', 'jalr'):
                target = a[-1] if op == 'jal' else show(get(a[-1]))
                if slot:
                    one(*slot)
                given = [show(regs[q]) if q in regs else None for q in ARGS[:6]]
                given = given[:max([k + 1 for k, g in enumerate(given) if g is not None and g != ARGS[k]] or [0])]
                fl = [show(regs['f%d' % q]) for q in range(12, 20) if 'f%d' % q in regs and regs['f%d' % q] != 'f%d' % q]
                call = '%s(%s)' % (target.replace('func_', '').lower() if op == 'jal' else 'call ' + target,
                                   ', '.join([g if g is not None else ARGS[k] for k, g in enumerate(given)] + ['%s' % f for f in fl]))
                for q in ('v0', 'v1', 'f0'):
                    settle(q)
                rest = [self.uses(o, q) for _, o, q in b[i + 2:]]
                want = None
                for q in ('v0', 'f0'):
                    for r, w in rest:
                        if q in r:
                            want = q
                        if q in w or q in r:
                            break
                    else:
                        if q in self.out[x]:
                            want = want or q
                out.append(('%s = ' % want if want else '') + call)
                for q in ARGS + ['v0', 'v1', 't4', 't5', 't6', 't7', 't8', 't9', 'at'] + ['f%d' % n for n in range(20)]:
                    regs.pop(q, None)
                i += 2
                continue
            if is_branch(op):
                likely = op.endswith('l') and op not in ('bal',)
                if op == 'jr':
                    if a[0] == 'ra':
                        if slot:
                            one(*slot)
                        out.append('return ' + show(get('v0')) if 'v0' in regs else 'return')
                    else:
                        if slot:
                            one(*slot)
                        flush()
                        out.append('switch (%s)' % show(get(a[0])) if pc not in self.tables else 'switch, %d cases' % len(self.tables[pc]))
                elif op in ('b', 'j'):
                    if slot:
                        one(*slot)
                    flush()
                    t = a[0].replace('0x', '').replace('func_', '').lower()
                    out.append('goto ' + t)
                else:
                    o = op[:-1] if likely else op
                    if o in ('bc1t', 'bc1f'):
                        c = regs.get('fcc', 'fcc')
                        c = c if o == 'bc1t' else 'not (%s)' % c
                    else:
                        l = get(a[0])
                        r = get(a[1]) if len(a) == 3 else 0
                        s = {'beq': '==', 'bne': '!=', 'beqz': '==', 'bnez': '!=', 'blez': '<=', 'bgtz': '>', 'bltz': '<', 'bgez': '>='}.get(o, o)
                        lt = isinstance(l, str) and re.search(r' (<|<u) ', l)
                        if r == 0 and lt and s in ('==', '!='):
                            c = l if s == '!=' else 'not (%s)' % l
                        else:
                            c = '%s %s %s' % (paren(l), s, paren(r))
                    if slot and not likely:
                        one(*slot)
                    flush()
                    extra = ''
                    if slot and likely and slot[1] != 'nop':
                        n = len(out)
                        keep = dict(regs)
                        one(*slot)
                        w = self.uses(slot[1], slot[2])[1]
                        extra = ' with ' + '; '.join(out[n:] + ['%s = %s' % (q, show(regs[q])) for q in w if q in regs and q != 'ra'])
                        extra = '' if extra == ' with ' else extra
                        del out[n:]
                        regs.clear()
                        regs.update(keep)
                    out.append('if %s goto %s%s' % (c, a[-1].replace('0x', ''), extra))
                i += 2
                continue
            one(pc, op, a)
            i += 1
        if not any(is_branch(op) and op not in ('jal', 'jalr', 'bal') for _, op, _ in b):
            flush()
        return out


if __name__ == '__main__':
    for x in sys.argv[1:]:
        p = [int(v, 16) for v in x.split(':')]
        print('\n'.join(Reader(p[0]).lines({}, *p[1:])))
        print()
